//
// C-3B-WREF v1: read-only non-paused world reference probe.
// Contract: docs/diagnostics/native-query-v248-contract-20261227/README.md §4.
//
#include "animation/behavior_graph/world_ref_probe.h"

#include "animation/behavior_graph/world_ref_probe_policy.h"
#include "animation/oar/hooks.h"
#include "animation/settings.h"
#include "base/util.h"

#include "RE/A/Actor.h"
#include "RE/B/BSAnimationGraphManager.h"
#include "RE/B/BShkbAnimationGraph.h"
#include "RE/B/BSTArray.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbBehaviorGraphData.h"
#include "RE/H/hkbBehaviorGraphStringData.h"
#include "RE/H/hkbCharacter.h"
#include "RE/H/hkbCharacterStringData.h"
#include "RE/H/hkbClipGenerator.h"
#include "RE/H/hkbNodeInfo.h"
#include "RE/H/hkbStateMachine.h"
#include "RE/H/hkbVariableInfo.h"
#include "RE/H/hkbVariableValueSet.h"
#include "RE/P/PlayerCharacter.h"
#include "RE/B/BSFixedString.h"
#include "RE/U/UI.h"
#include "RE/A/ActorState.h"
#include "SKSE/SKSE.h"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace logger = SKSE::log;
namespace animation::behavior_graph
{
    namespace
    {
        using Clock = std::chrono::steady_clock;
        using namespace world_ref_probe_policy;

        constexpr std::size_t kMaxClips = 128;
        constexpr std::uint64_t kSegmentBudget = 600;
        constexpr std::uint64_t kGlobalBudget = 20000;

        bool readable_mem(void const* ptr, std::size_t size) noexcept
        {
            if (!ptr || size == 0) return false;
            const auto addr = reinterpret_cast<std::uintptr_t>(ptr);
            if (addr < 0x10000 || addr > (std::numeric_limits<std::uintptr_t>::max)() - size)
                return false;
            const auto end = addr + size;
            std::uintptr_t cursor = addr;
            while (cursor < end)
            {
                MEMORY_BASIC_INFORMATION mbi{};
                if (VirtualQuery(reinterpret_cast<void const*>(cursor), &mbi, sizeof(mbi)) == 0)
                    return false;
                if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
                    return false;
                const auto region_end = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
                if (region_end <= cursor) return false;
                cursor = (std::min)(region_end, end);
            }
            return true;
        }

        template <class T>
        T read_pod(void const* base, std::size_t offset) noexcept
        {
            T value{};
            std::memcpy(&value, static_cast<std::byte const*>(base) + offset, sizeof(T));
            return value;
        }

        bool read_cstr_bounded(char const* ptr, std::size_t max_len, std::string& out) noexcept
        {
            out.clear();
            if (!ptr || reinterpret_cast<std::uintptr_t>(ptr) < 0x10000) return false;
            for (std::size_t i = 0; i < max_len; ++i)
            {
                if (!readable_mem(ptr + i, 1)) return false;
                if (ptr[i] == '\0')
                {
                    for (std::size_t k = 0; k < i; ++k)
                    {
                        const unsigned char b = static_cast<unsigned char>(ptr[k]);
                        if (b >= 0x20 && b < 0x7F && ptr[k] != '\'') out.push_back(ptr[k]);
                    }
                    return true;
                }
            }
            return false;
        }

        std::string read_hk_string_ptr(void const* field_addr) noexcept
        {
            if (!field_addr || !readable_mem(field_addr, sizeof(std::uintptr_t))) return {};
            const auto tagged = *reinterpret_cast<std::uintptr_t const*>(field_addr);
            const char* const text = reinterpret_cast<char const*>(tagged & ~std::uintptr_t{ 1 });
            std::string result;
            read_cstr_bounded(text, 1024, result);
            return result;
        }

        struct ClipSnap
        {
            std::uint16_t node_id{ 0 };
            std::string name;
            std::string base;
            std::string norm;
            std::uint16_t binding_index{ 0 };
            float speed{ 0.0f };
            float local_time{ 0.0f };
            int mode{ 0 };
            std::uint8_t flags{ 0 };
            std::string bound;
            std::string oar_path;
            std::string oar_variant;
            std::string oar_mod;
        };

        using ClipKey = std::pair<std::uint16_t, std::string>;

        ClipKey key_of(ClipSnap const& c)
        {
            return { c.node_id, c.norm };
        }

        struct FrameSnap
        {
            std::int32_t r_type{ -1 };
            std::int32_t l_type{ -1 };
            std::int32_t r_eq{ -1 };
            std::int32_t l_eq{ -1 };
            std::int32_t cds{ -1 };
            std::int32_t iuneq{ -1 };
            std::int32_t drawn{ -1 };
            std::int32_t wstate{ -1 };
            bool truncated{ false };
            std::vector<ClipSnap> clips; // kept sorted by key in map
            std::map<ClipKey, std::size_t> index_by_key;

            void finalize_order()
            {
                std::sort(clips.begin(), clips.end(), [](ClipSnap const& a, ClipSnap const& b)
                {
                    return key_of(a) < key_of(b);
                });
                index_by_key.clear();
                for (std::size_t i = 0; i < clips.size(); ++i)
                    index_by_key[key_of(clips[i])] = i;
            }

            ClipSnap const* find(ClipKey const& k) const
            {
                const auto it = index_by_key.find(k);
                return it == index_by_key.end() ? nullptr : &clips[it->second];
            }
        };

        struct VarIndices
        {
            std::uintptr_t string_data_ptr{ 0 };
            std::int32_t names_count{ 0 };
            std::int32_t infos_count{ 0 };
            std::array<std::int32_t, 6> index{ -1, -1, -1, -1, -1, -1 };
            bool valid{ false };
        };

        std::string bound_string_for(void const* character, std::uint16_t index) noexcept
        {
            if (!character || index == 0xFFFF) return {};
            // character + 0x50 setup -> +0x40 data -> +0x98 stringData -> +0x30 animationNames
            void const* setup = nullptr;
            if (!readable_mem(character, 0x58)) return {};
            std::memcpy(&setup, reinterpret_cast<std::byte const*>(character) + 0x50, sizeof(setup));
            if (!setup || !readable_mem(setup, 0x48)) return {};
            void const* data = nullptr;
            std::memcpy(&data, reinterpret_cast<std::byte const*>(setup) + 0x40, sizeof(data));
            if (!data || !readable_mem(data, 0xA0)) return {};
            void const* strings = nullptr;
            std::memcpy(&strings, reinterpret_cast<std::byte const*>(data) + 0x98, sizeof(strings));
            if (!strings || !readable_mem(strings, 0x40)) return {};
            std::uintptr_t names_data = 0;
            std::int32_t names_count = 0;
            std::memcpy(&names_data, reinterpret_cast<std::byte const*>(strings) + 0x30, sizeof(names_data));
            std::memcpy(&names_count, reinterpret_cast<std::byte const*>(strings) + 0x38, sizeof(names_count));
            if (!names_data || names_count <= 0 || names_count > 65535) return {};
            if (static_cast<std::int32_t>(index) >= names_count) return {};
            void const* entry = reinterpret_cast<void const*>(names_data + static_cast<std::uintptr_t>(index) * 8);
            return read_hk_string_ptr(entry);
        }

        void ensure_var_indices(RE::hkbBehaviorGraph const* behavior, VarIndices& cache)
        {
            cache.valid = false;
            if (!behavior || !readable_mem(behavior, sizeof(RE::hkbBehaviorGraph))) return;
            auto const* data = behavior->data.get();
            if (!data || !readable_mem(data, sizeof(RE::hkbBehaviorGraphData))) return;
            auto* const string_data = data->stringData.get();
            if (!string_data || !readable_mem(string_data, sizeof(RE::hkbCharacterStringData))) return;
            auto const& names = string_data->variableNames;
            const std::int32_t names_count = names.size();
            const std::int32_t infos_count = data->variableInfos.size();
            if (names_count <= 0 || names_count > 0x8000 || infos_count < names_count ||
                !readable_mem(names.data(), static_cast<std::size_t>(names_count) * sizeof(RE::hkStringPtr)) ||
                !readable_mem(data->variableInfos.data(), static_cast<std::size_t>(infos_count) * sizeof(RE::hkbVariableInfo)))
                return;
            if (!cache.valid || cache.string_data_ptr != reinterpret_cast<std::uintptr_t>(string_data) ||
                cache.names_count != names_count || cache.infos_count != infos_count)
            {
                static constexpr std::array<std::string_view, 6> kWanted = {
                    "iRightHandType", "iLeftHandType", "iRightHandEquipped",
                    "iLeftHandEquipped", "currentDefaultState", "IsUnequipping"
                };
                cache.index = { -1, -1, -1, -1, -1, -1 };
                for (std::int32_t i = 0; i < names_count; ++i)
                {
                    char const* const text = names[static_cast<std::size_t>(i)].c_str();
                    if (!text || reinterpret_cast<std::uintptr_t>(text) < 0x10000 ||
                        !readable_mem(text, 1))
                        continue;
                    const auto type = data->variableInfos[static_cast<std::size_t>(i)].m_type.get();
                    if (type < RE::hkbVariableInfo::VARIABLE_TYPE_BOOL ||
                        type > RE::hkbVariableInfo::VARIABLE_TYPE_INT32)
                        continue;
                    std::string_view sv(text);
                    for (std::size_t k = 0; k < kWanted.size(); ++k)
                    {
                        if (cache.index[k] < 0 && sv == kWanted[k])
                            cache.index[k] = i;
                    }
                }
                cache.string_data_ptr = reinterpret_cast<std::uintptr_t>(string_data);
                cache.names_count = names_count;
                cache.infos_count = infos_count;
                cache.valid = true;
            }
        }

        std::int32_t read_var_word(RE::hkbBehaviorGraph const* behavior, std::int32_t index) noexcept
        {
            if (!behavior || index < 0 || !behavior->variableValueSet) return -1;
            using Array = RE::hkArray<RE::hkbVariableValue>;
            void const* arr_base = reinterpret_cast<std::byte const*>(behavior->variableValueSet.get()) + 0x10;
            if (!readable_mem(arr_base, sizeof(Array))) return -1;
            auto const& array = *reinterpret_cast<Array const*>(arr_base);
            const std::int32_t count = static_cast<std::int32_t>(array.size());
            if (index >= count || !readable_mem(array.data() + index, sizeof(RE::hkbVariableValue))) return -1;
            return array.data()[index].i;
        }

        bool capture_world_snapshot(RE::PlayerCharacter& player, FrameSnap& out)
        {
            RE::BSTSmartPointer<RE::BSAnimationGraphManager> manager;
            if (!player.GetAnimationGraphManager(manager) || !manager) return false;
            auto& runtime = manager->GetRuntimeData();
            auto const graph_count = manager->graphs.size();
            auto const active_index = runtime.activeGraph;
            if (graph_count == 0 || graph_count > 64 || active_index >= static_cast<std::size_t>(graph_count) ||
                !readable_mem(manager->graphs.data(), static_cast<std::size_t>(graph_count) * sizeof(manager->graphs[0])))
                return false;
            auto const* graph = manager->graphs[active_index].get();
            if (!graph || !readable_mem(graph, sizeof(RE::BShkbAnimationGraph))) return false;
            if (graph->holder != &player) return false;
            auto const* behavior = graph->characterInstance.behaviorGraph.get();
            if (!behavior || !readable_mem(behavior, sizeof(RE::hkbBehaviorGraph)) || !behavior->isActive)
                return false;
            char const* const project_text = graph->projectName.c_str();
            std::string project;
            if (!project_text || !read_cstr_bounded(project_text, 128, project) || project.empty())
                return false;

            static VarIndices s_var_cache;
            ensure_var_indices(behavior, s_var_cache);
            if (s_var_cache.valid)
            {
                out.r_type = read_var_word(behavior, s_var_cache.index[0]);
                out.l_type = read_var_word(behavior, s_var_cache.index[1]);
                out.r_eq = read_var_word(behavior, s_var_cache.index[2]);
                out.l_eq = read_var_word(behavior, s_var_cache.index[3]);
                out.cds = read_var_word(behavior, s_var_cache.index[4]);
                out.iuneq = read_var_word(behavior, s_var_cache.index[5]);
            }

            RE::NodeList* const nodes = behavior->activeNodes;
            if (!nodes || !readable_mem(nodes, sizeof(RE::NodeList))) return false;
            const std::int32_t node_count = nodes->size();
            if (node_count <= 0 || node_count > 4096 || !nodes->data() ||
                !readable_mem(nodes->data(), static_cast<std::size_t>(node_count) * sizeof(RE::hkbNodeInfo)))
                return false;
            const auto clip_vtable = RE::VTABLE_hkbClipGenerator[0].address();
            out.clips.clear();
            out.clips.reserve(kMaxClips);
            out.truncated = false;
            for (std::int32_t i = 0; i < node_count; ++i)
            {
                auto const* node = nodes->data()[i].nodeClone;
                if (!node || !readable_mem(node, sizeof(void*))) continue;
                if (*reinterpret_cast<std::uintptr_t const*>(node) != clip_vtable) continue;
                if (out.clips.size() >= kMaxClips)
                {
                    out.truncated = true;
                    break;
                }
                auto const* clip = static_cast<RE::hkbClipGenerator const*>(node);
                if (!readable_mem(clip, 0x78)) continue;
                ClipSnap cs;
                cs.node_id = clip->id;
                cs.binding_index = clip->animationBindingIndex;
                cs.speed = std::isfinite(clip->playbackSpeed) ? clip->playbackSpeed : 0.0f;
                cs.local_time = std::isfinite(clip->localTime) ? clip->localTime : 0.0f;
                cs.mode = static_cast<int>(clip->mode.get());
                cs.flags = clip->flags;
                cs.name = clean_log_field(read_hk_string_ptr(reinterpret_cast<std::byte const*>(clip) + 0x38));
                cs.base = clean_log_field(read_hk_string_ptr(reinterpret_cast<std::byte const*>(clip) + 0x48));
                cs.norm = norm_base(cs.base);
                cs.bound = clean_log_field(bound_string_for(&graph->characterInstance, clip->animationBindingIndex));
                const oar::ClipReplacementInfo rep = oar::current_clip_replacement(clip);
                cs.oar_path = clean_log_field(rep.path);
                cs.oar_variant = clean_log_field(rep.variant);
                cs.oar_mod = clean_log_field(rep.mod);
                out.clips.push_back(std::move(cs));
            }
            out.finalize_order();
            return true;
        }

        struct Tracker
        {
            bool initialized{ false };
            bool was_paused{ true };
            bool in_segment{ false };
            bool dormant{ false };
            bool emitted_budget_exhausted{ false };
            std::uint64_t segment_id{ 0 };
            std::uint64_t next_seq{ 0 };
            std::uint64_t segment_lines{ 0 };
            std::uint64_t global_lines{ 0 };
            std::string current_trigger{ "pause-resume" };
            Clock::time_point segment_start_time{};
            Clock::time_point last_change_time{};
            int unchanged_frames{ 0 };
            bool idle_emitted{ false };
            FrameSnap prev_snapshot;
            std::map<ClipKey, Clock::time_point> enter_time_map;

            template <class F>
            void emit(std::vector<std::string>& out, F&& build)
            {
                if (dormant)
                    return;
                if (global_lines >= kGlobalBudget)
                {
                    if (!emitted_budget_exhausted)
                    {
                        emitted_budget_exhausted = true;
                        dormant = true;
                        const std::string line = fmt::format(
                            "WORLD REF PROBE actor={:08x} segment={} seq={} phase=budget-exhausted t-ms=0 "
                            "trigger-source={} r-type={} l-type={} r-eq={} l-eq={} cds={} iuneq={} drawn={} wstate={} paused=0",
                            prev_actor_id, segment_id, next_seq + 1, current_trigger, prev_snapshot.r_type, prev_snapshot.l_type,
                            prev_snapshot.r_eq, prev_snapshot.l_eq, prev_snapshot.cds, prev_snapshot.iuneq,
                            prev_snapshot.drawn, prev_snapshot.wstate);
                        ++next_seq;
                        ++global_lines;
                        out.push_back(line);
                    }
                    return;
                }
                if (segment_lines >= kSegmentBudget)
                {
                    if (segment_lines == kSegmentBudget)
                    {
                        segment_lines = kSegmentBudget + 1;
                        const std::string line = fmt::format(
                            "WORLD REF PROBE actor={:08x} segment={} seq={} phase=budget-stop t-ms=0 "
                            "trigger-source={} r-type={} l-type={} r-eq={} l-eq={} cds={} iuneq={} drawn={} wstate={} paused=0",
                            prev_actor_id, segment_id, next_seq + 1, current_trigger, prev_snapshot.r_type,
                            prev_snapshot.l_type, prev_snapshot.r_eq, prev_snapshot.l_eq, prev_snapshot.cds,
                            prev_snapshot.iuneq, prev_snapshot.drawn, prev_snapshot.wstate);
                        ++next_seq;
                        ++global_lines;
                        ++segment_lines;
                        out.push_back(std::move(line));
                    }
                    return;
                }
                const std::uint64_t seq_val = ++next_seq;
                ++global_lines;
                ++segment_lines;
                out.push_back(build(seq_val, prev_actor_id));
            }

            std::uint32_t prev_actor_id{ 0 };

            static std::int64_t ms_between(Clock::time_point a, Clock::time_point b) noexcept
            {
                const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(b - a).count();
                return ms > 0 ? ms : 0;
            }

            static std::string common_scalars(FrameSnap const& s, std::string const& trig)
            {
                return fmt::format("trigger-source={} r-type={} l-type={} r-eq={} l-eq={} cds={} iuneq={} drawn={} wstate={} paused=0",
                    trig, s.r_type, s.l_type, s.r_eq, s.l_eq, s.cds, s.iuneq, s.drawn, s.wstate);
            }

            static std::string clip_fields(ClipSnap const& c, bool truncated)
            {
                return fmt::format(
                    "name='{}' base='{}' binding-index={} speed={:.4f} local-time={:.4f} mode={} flags=0x{:02x} "
                    "bound='{}' oar-path='{}' oar-variant='{}' oar-mod='{}' truncated={}",
                    c.name, c.base, c.binding_index, c.speed, c.local_time, c.mode, c.flags,
                    c.bound, c.oar_path, c.oar_variant, c.oar_mod, truncated ? "true" : "false");
            }

            template <class F>
            void emit_scalars(std::vector<std::string>& out, char const* phase, std::uint64_t t_ms,
                FrameSnap const& s, F&& extra)
            {
                emit(out, [&, phase, t_ms](std::uint64_t seq_val, std::uint32_t actor_id) -> std::string
                {
                    std::string line = fmt::format("WORLD REF PROBE actor={:08x} segment={} seq={} phase={} t-ms={} {}",
                        actor_id, segment_id, seq_val, phase, t_ms, common_scalars(s, current_trigger));
                    const std::string ex = extra();
                    if (!ex.empty()) line += " " + ex;
                    return line;
                });
            }

            template <class F>
            void emit_clip(std::vector<std::string>& out, char const* phase, std::uint64_t t_ms,
                FrameSnap const& s, ClipSnap const& c, bool truncated, F&& tail)
            {
                emit(out, [&, phase, t_ms](std::uint64_t seq_val, std::uint32_t actor_id) -> std::string
                {
                    std::string line = fmt::format("WORLD REF PROBE actor={:08x} segment={} seq={} phase={} t-ms={} {} ",
                        actor_id, segment_id, seq_val, phase, t_ms, common_scalars(s, current_trigger));
                    line += clip_fields(c, truncated);
                    const std::string extra = tail();
                    if (!extra.empty()) line += " " + extra;
                    return line;
                });
            }

            void open_segment(std::vector<std::string>& out, char const* trigger, FrameSnap const& start_snap, Clock::time_point now)
            {
                ++segment_id;
                segment_lines = 0;
                in_segment = true;
                current_trigger = trigger;
                idle_emitted = false;
                unchanged_frames = 0;
                enter_time_map.clear();
                segment_start_time = now;
                last_change_time = now;

                emit_scalars(out, "segment-start", 0, start_snap, []()
                {
                    return std::string{};
                });
                for (ClipSnap const& c : start_snap.clips)
                {
                    const ClipKey k = key_of(c);
                    enter_time_map[k] = segment_start_time;
                    emit_clip(out, "pre-clip", 0, start_snap, c, start_snap.truncated, []()
                    {
                        return std::string{};
                    });
                }
            }

            void diff_frame(std::vector<std::string>& out, FrameSnap const& prev_s, FrameSnap const& curr, Clock::time_point now)
            {
                const std::uint64_t t_ms = static_cast<std::uint64_t>(ms_between(segment_start_time, now));
                bool changed = false;
                for (auto const& [k, c] : index_map(curr))
                {
                    if (prev_s.index_by_key.contains(k))
                        continue;
                    changed = true;
                    enter_time_map[k] = now;
                    emit_clip(out, "clip-enter", t_ms, curr, c, curr.truncated, []()
                    {
                        return std::string{};
                    });
                }
                for (auto const& [k, c] : index_map(prev_s))
                {
                    if (curr.index_by_key.contains(k))
                        continue;
                    changed = true;
                    std::uint64_t lived = t_ms;
                    if (auto const it = enter_time_map.find(k); it != enter_time_map.end())
                        lived = static_cast<std::uint64_t>(ms_between(it->second, now));
                    enter_time_map.erase(k);
                    emit_clip(out, "clip-exit", t_ms, prev_s, c, prev_s.truncated, [lived]()
                    {
                        return fmt::format("lived-ms={}", lived);
                    });
                }
                if (changed)
                {
                    last_change_time = now;
                    unchanged_frames = 0;
                    idle_emitted = false;
                }
                else
                {
                    ++unchanged_frames;
                    if (!idle_emitted && ms_between(last_change_time, now) >= 750 && unchanged_frames >= 30)
                    {
                        for (ClipSnap const& c : curr.clips)
                        {
                            emit_clip(out, "idle-stable", t_ms, curr, c, curr.truncated, []()
                            {
                                return std::string{};
                            });
                        }
                        idle_emitted = true;
                    }
                }
            }

            static std::map<ClipKey, ClipSnap> index_map(FrameSnap const& s)
            {
                std::map<ClipKey, ClipSnap> m;
                for (ClipSnap const& c : s.clips) m.emplace(key_of(c), c);
                return m;
            }
        };

        Tracker& tracker()
        {
            static Tracker s_tracker;
            return s_tracker;
        }
    }

    void sample_world_ref_probe(RE::PlayerCharacter& player)
    {
        if (!animation::native_query_world_ref_probe())
            return;
        auto* const ui = RE::UI::GetSingleton();
        auto& t = tracker();
        if (!ui || ui->GameIsPaused())
        {
            t.was_paused = true;
            return;
        }

        FrameSnap curr;
        if (!capture_world_snapshot(player, curr))
        {
            t.was_paused = true;
            return;
        }
        curr.drawn = Util::actor_weapon_drawn(player) ? 1 : 0;
        curr.wstate = player.AsActorState() ? static_cast<int>(player.AsActorState()->GetWeaponState()) : -1;
        t.prev_actor_id = player.GetFormID();

        const auto now = Clock::now();
        std::vector<std::string> lines;
        if (!t.in_segment || t.was_paused || !t.initialized)
        {
            t.open_segment(lines, "pause-resume", curr, now);
            t.was_paused = false;
            t.initialized = true;
            t.prev_snapshot = std::move(curr);
        }
        else if (t.prev_snapshot.iuneq == 0 && curr.iuneq > 0)
        {
            const FrameSnap pre_edge = t.prev_snapshot;
            t.open_segment(lines, "is-unequipping-rise", pre_edge, now);
            t.was_paused = false;
            t.diff_frame(lines, pre_edge, curr, now);
            t.prev_snapshot = std::move(curr);
        }
        else
        {
            t.diff_frame(lines, t.prev_snapshot, curr, now);
            t.prev_snapshot = std::move(curr);
        }

        for (std::string const& line : lines)
            logger::info("{}", line);
    }
}
PLUGIN_NAMESPACE_END
