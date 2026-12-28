//
// C-3B-WREF v1: read-only non-paused world reference probe.
// Contract: docs/diagnostics/native-query-v248-contract-20261227/README.md §4.
//
#include "animation/behavior_graph/world_ref_probe.h"

#include "animation/behavior_graph/world_ref_probe_policy.h"
#include "animation/oar/hooks.h"
#include "animation/readable_memory.h"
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

        bool readable_mem(void const* ptr, std::size_t size, memory::ReadableRegionCache& cache) noexcept
        {
            return memory::is_readable(ptr, size, cache);
        }

        template <class T>
        T read_pod(void const* base, std::size_t offset) noexcept
        {
            T value{};
            std::memcpy(&value, static_cast<std::byte const*>(base) + offset, sizeof(T));
            return value;
        }

        bool read_cstr_bounded(char const* ptr, std::size_t max_len, std::string& out,
            memory::ReadableRegionCache& cache) noexcept
        {
            out.clear();
            if (!ptr || max_len == 0) return false;
            const auto addr = reinterpret_cast<std::uintptr_t>(ptr);
            if (addr < memory::Minimum_User_Address ||
                max_len > (std::numeric_limits<std::uintptr_t>::max)() - addr)
                return false;

            std::size_t offset = 0;
            while (offset < max_len)
            {
                char const* const cursor = ptr + offset;
                const std::uintptr_t cursor_addr = reinterpret_cast<std::uintptr_t>(cursor);
                memory::ReadableRegion region{};
                if (!cache.query(cursor_addr, region))
                {
                    out.clear();
                    return false;
                }
                if (region.end <= cursor_addr)
                {
                    out.clear();
                    return false;
                }
                const std::size_t take = (std::min)(
                    static_cast<std::size_t>(region.end - cursor_addr), max_len - offset);
                char const* const found = static_cast<char const*>(std::memchr(cursor, '\0', take));
                const std::size_t length =
                    found ? static_cast<std::size_t>(found - cursor) : take;
                for (std::size_t k = 0; k < length; ++k)
                {
                    const unsigned char b = static_cast<unsigned char>(cursor[k]);
                    if (b >= 0x20 && b < 0x7F && cursor[k] != '\'') out.push_back(cursor[k]);
                }
                if (found) return true;
                offset += take;
            }
            out.clear();
            return false;
        }

        void read_hk_string_ptr(void const* field_addr, std::string& out,
            memory::ReadableRegionCache& cache) noexcept
        {
            out.clear();
            if (!field_addr || !readable_mem(field_addr, sizeof(std::uintptr_t), cache)) return;
            std::uintptr_t tagged = 0;
            std::memcpy(&tagged, field_addr, sizeof(tagged));
            const char* const text = reinterpret_cast<char const*>(tagged & ~std::uintptr_t{ 1 });
            (void)read_cstr_bounded(text, 1024, out, cache);
        }

        void sanitize_log_field_in_place(std::string& value) noexcept
        {
            std::size_t write = 0;
            for (std::size_t read = 0; read < value.size(); ++read)
            {
                char const ch = value[read];
                const unsigned char b = static_cast<unsigned char>(ch);
                if (b >= 0x20 && b < 0x7F && ch != '\'') value[write++] = ch;
            }
            value.resize(write);
        }

        bool raw_cstr_equals(char const* text, std::string_view expected,
            memory::ReadableRegionCache& cache) noexcept
        {
            if (!text || reinterpret_cast<std::uintptr_t>(text) < memory::Minimum_User_Address)
                return false;
            for (std::size_t i = 0; i <= expected.size(); ++i)
            {
                if (!readable_mem(text + i, 1, cache)) return false;
                if (i == expected.size()) return text[i] == '\0';
                if (text[i] != expected[i]) return false;
            }
            return false;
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

        bool key_less_fields(std::uint16_t a_id, std::string_view a_norm,
            std::uint16_t b_id, std::string_view b_norm) noexcept
        {
            if (a_id != b_id) return a_id < b_id;
            return a_norm < b_norm;
        }

        bool keys_equal(ClipSnap const& a, ClipSnap const& b) noexcept
        {
            return a.node_id == b.node_id && a.norm == b.norm;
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
            std::vector<ClipSnap> clips; // kept sorted by key

            void finalize_order()
            {
                std::sort(clips.begin(), clips.end(), [](ClipSnap const& a, ClipSnap const& b)
                {
                    return key_less_fields(a.node_id, a.norm, b.node_id, b.norm);
                });
            }
        };

        struct VarIndices
        {
            std::uintptr_t behavior_ptr{ 0 };
            std::uintptr_t data_ptr{ 0 };
            std::uintptr_t string_data_ptr{ 0 };
            std::uintptr_t names_data_ptr{ 0 };
            std::uintptr_t infos_data_ptr{ 0 };
            std::int32_t names_count{ 0 };
            std::int32_t infos_count{ 0 };
            std::array<std::int32_t, 6> index{ -1, -1, -1, -1, -1, -1 };
            bool valid{ false };
        };

        struct BoundStringTable
        {
            std::uintptr_t names_data{ 0 };
            std::int32_t names_count{ 0 };
        };

        bool prepare_bound_string_table(void const* character, BoundStringTable& out,
            memory::ReadableRegionCache& cache) noexcept
        {
            out = {};
            if (!character) return false;
            // character + 0x50 setup -> +0x40 data -> +0x98 stringData -> +0x30 animationNames
            void const* setup = nullptr;
            if (!readable_mem(character, 0x58, cache)) return false;
            std::memcpy(&setup, reinterpret_cast<std::byte const*>(character) + 0x50, sizeof(setup));
            if (!setup || !readable_mem(setup, 0x48, cache)) return false;
            void const* data = nullptr;
            std::memcpy(&data, reinterpret_cast<std::byte const*>(setup) + 0x40, sizeof(data));
            if (!data || !readable_mem(data, 0xA0, cache)) return false;
            void const* strings = nullptr;
            std::memcpy(&strings, reinterpret_cast<std::byte const*>(data) + 0x98, sizeof(strings));
            if (!strings || !readable_mem(strings, 0x40, cache)) return false;
            std::memcpy(&out.names_data, reinterpret_cast<std::byte const*>(strings) + 0x30,
                sizeof(out.names_data));
            std::memcpy(&out.names_count, reinterpret_cast<std::byte const*>(strings) + 0x38,
                sizeof(out.names_count));
            if (!out.names_data || out.names_count <= 0 || out.names_count > 65535)
            {
                out = {};
                return false;
            }
            return true;
        }

        void bound_string_for(BoundStringTable const& table, std::uint16_t index, std::string& out,
            memory::ReadableRegionCache& cache) noexcept
        {
            out.clear();
            if (index == 0xFFFF || !table.names_data || table.names_count <= 0) return;
            if (static_cast<std::int32_t>(index) >= table.names_count) return;
            void const* entry = reinterpret_cast<void const*>(
                table.names_data + static_cast<std::uintptr_t>(index) * 8);
            read_hk_string_ptr(entry, out, cache);
        }

        void ensure_var_indices(RE::hkbBehaviorGraph const* behavior, VarIndices& cache,
            memory::ReadableRegionCache& cache_reader)
        {
            const bool had_valid_cache = cache.valid;
            cache.valid = false;
            if (!behavior || !readable_mem(behavior, sizeof(RE::hkbBehaviorGraph), cache_reader)) return;
            auto const* data = behavior->data.get();
            if (!data || !readable_mem(data, sizeof(RE::hkbBehaviorGraphData), cache_reader)) return;
            auto* const string_data = data->stringData.get();
            if (!string_data || !readable_mem(string_data, sizeof(RE::hkbCharacterStringData), cache_reader))
                return;
            auto const& names = string_data->variableNames;
            const std::int32_t names_count = names.size();
            const std::int32_t infos_count = data->variableInfos.size();
            if (names_count <= 0 || names_count > 0x8000 || infos_count < names_count ||
                !readable_mem(names.data(), static_cast<std::size_t>(names_count) * sizeof(RE::hkStringPtr),
                    cache_reader) ||
                !readable_mem(data->variableInfos.data(),
                    static_cast<std::size_t>(infos_count) * sizeof(RE::hkbVariableInfo), cache_reader))
                return;

            static constexpr std::array<std::string_view, 6> kWanted = {
                "iRightHandType", "iLeftHandType", "iRightHandEquipped",
                "iLeftHandEquipped", "currentDefaultState", "IsUnequipping"
            };
            const std::uintptr_t behavior_ptr = reinterpret_cast<std::uintptr_t>(behavior);
            const std::uintptr_t data_ptr = reinterpret_cast<std::uintptr_t>(data);
            const std::uintptr_t string_data_ptr = reinterpret_cast<std::uintptr_t>(string_data);
            const std::uintptr_t names_data_ptr = reinterpret_cast<std::uintptr_t>(names.data());
            const std::uintptr_t infos_data_ptr = reinterpret_cast<std::uintptr_t>(data->variableInfos.data());

            bool reusable = had_valid_cache && cache.behavior_ptr == behavior_ptr &&
                cache.data_ptr == data_ptr && cache.string_data_ptr == string_data_ptr &&
                cache.names_data_ptr == names_data_ptr && cache.infos_data_ptr == infos_data_ptr &&
                cache.names_count == names_count && cache.infos_count == infos_count;
            if (reusable)
            {
                for (std::size_t k = 0; k < kWanted.size(); ++k)
                {
                    const std::int32_t index = cache.index[k];
                    if (index < 0)
                    {
                        reusable = false;
                        break;
                    }
                    if (index >= names_count)
                    {
                        reusable = false;
                        break;
                    }
                    const auto type = data->variableInfos[static_cast<std::size_t>(index)].m_type.get();
                    if (type < RE::hkbVariableInfo::VARIABLE_TYPE_BOOL ||
                        type > RE::hkbVariableInfo::VARIABLE_TYPE_INT32)
                    {
                        reusable = false;
                        break;
                    }
                    if (!raw_cstr_equals(names[static_cast<std::size_t>(index)].c_str(), kWanted[k],
                            cache_reader))
                    {
                        reusable = false;
                        break;
                    }
                }
                if (reusable)
                {
                    cache.valid = true;
                    return;
                }
            }

            cache = {};
            cache.behavior_ptr = behavior_ptr;
            cache.data_ptr = data_ptr;
            cache.string_data_ptr = string_data_ptr;
            cache.names_data_ptr = names_data_ptr;
            cache.infos_data_ptr = infos_data_ptr;
            cache.names_count = names_count;
            cache.infos_count = infos_count;
            for (std::int32_t i = 0; i < names_count; ++i)
            {
                char const* const text = names[static_cast<std::size_t>(i)].c_str();
                if (!text || reinterpret_cast<std::uintptr_t>(text) < memory::Minimum_User_Address ||
                    !readable_mem(text, 1, cache_reader))
                    continue;
                const auto type = data->variableInfos[static_cast<std::size_t>(i)].m_type.get();
                if (type < RE::hkbVariableInfo::VARIABLE_TYPE_BOOL ||
                    type > RE::hkbVariableInfo::VARIABLE_TYPE_INT32)
                    continue;
                for (std::size_t k = 0; k < kWanted.size(); ++k)
                {
                    if (cache.index[k] < 0 && raw_cstr_equals(text, kWanted[k], cache_reader))
                        cache.index[k] = i;
                }
            }
            cache.valid = true;
        }

        std::int32_t read_var_word(RE::hkbBehaviorGraph const* behavior, std::int32_t index,
            memory::ReadableRegionCache& cache) noexcept
        {
            if (!behavior || index < 0 || !behavior->variableValueSet) return -1;
            using Array = RE::hkArray<RE::hkbVariableValue>;
            void const* arr_base = reinterpret_cast<std::byte const*>(behavior->variableValueSet.get()) + 0x10;
            if (!readable_mem(arr_base, sizeof(Array), cache)) return -1;
            auto const& array = *reinterpret_cast<Array const*>(arr_base);
            const std::int32_t count = static_cast<std::int32_t>(array.size());
            if (index >= count || !readable_mem(array.data() + index, sizeof(RE::hkbVariableValue), cache))
                return -1;
            return array.data()[index].i;
        }

        bool capture_world_snapshot(RE::PlayerCharacter& player, FrameSnap& out,
            std::string& project_scratch)
        {
            memory::ReadableRegionCache region_cache;
            RE::BSTSmartPointer<RE::BSAnimationGraphManager> manager;
            if (!player.GetAnimationGraphManager(manager) || !manager) return false;
            auto& runtime = manager->GetRuntimeData();
            auto const graph_count = manager->graphs.size();
            auto const active_index = runtime.activeGraph;
            if (graph_count == 0 || graph_count > 64 || active_index >= static_cast<std::size_t>(graph_count) ||
                !readable_mem(manager->graphs.data(),
                    static_cast<std::size_t>(graph_count) * sizeof(manager->graphs[0]), region_cache))
                return false;
            auto const* graph = manager->graphs[active_index].get();
            if (!graph || !readable_mem(graph, sizeof(RE::BShkbAnimationGraph), region_cache)) return false;
            if (graph->holder != &player) return false;
            auto const* behavior = graph->characterInstance.behaviorGraph.get();
            if (!behavior || !readable_mem(behavior, sizeof(RE::hkbBehaviorGraph), region_cache) ||
                !behavior->isActive)
                return false;
            char const* const project_text = graph->projectName.c_str();
            std::string& project = project_scratch;
            if (!project_text || !read_cstr_bounded(project_text, 128, project, region_cache) ||
                project.empty())
                return false;

            out.r_type = -1;
            out.l_type = -1;
            out.r_eq = -1;
            out.l_eq = -1;
            out.cds = -1;
            out.iuneq = -1;
            out.drawn = -1;
            out.wstate = -1;
            out.truncated = false;

            static VarIndices s_var_cache;
            ensure_var_indices(behavior, s_var_cache, region_cache);
            if (s_var_cache.valid)
            {
                out.r_type = read_var_word(behavior, s_var_cache.index[0], region_cache);
                out.l_type = read_var_word(behavior, s_var_cache.index[1], region_cache);
                out.r_eq = read_var_word(behavior, s_var_cache.index[2], region_cache);
                out.l_eq = read_var_word(behavior, s_var_cache.index[3], region_cache);
                out.cds = read_var_word(behavior, s_var_cache.index[4], region_cache);
                out.iuneq = read_var_word(behavior, s_var_cache.index[5], region_cache);
            }

            RE::NodeList* const nodes = behavior->activeNodes;
            if (!nodes || !readable_mem(nodes, sizeof(RE::NodeList), region_cache)) return false;
            const std::int32_t node_count = nodes->size();
            if (node_count <= 0 || node_count > 4096 || !nodes->data() ||
                !readable_mem(nodes->data(),
                    static_cast<std::size_t>(node_count) * sizeof(RE::hkbNodeInfo), region_cache))
                return false;
            const auto clip_vtable = RE::VTABLE_hkbClipGenerator[0].address();
            out.clips.reserve(kMaxClips);
            BoundStringTable bound_table;
            (void)prepare_bound_string_table(&graph->characterInstance, bound_table, region_cache);
            std::size_t clip_count = 0;
            for (std::int32_t i = 0; i < node_count; ++i)
            {
                auto const* node = nodes->data()[i].nodeClone;
                if (!node || !readable_mem(node, sizeof(void*), region_cache)) continue;
                if (*reinterpret_cast<std::uintptr_t const*>(node) != clip_vtable) continue;
                if (clip_count >= kMaxClips)
                {
                    out.truncated = true;
                    break;
                }
                auto const* clip = static_cast<RE::hkbClipGenerator const*>(node);
                if (!readable_mem(clip, 0x78, region_cache)) continue;
                ClipSnap* cs = nullptr;
                if (clip_count < out.clips.size())
                    cs = &out.clips[clip_count];
                else
                {
                    out.clips.emplace_back();
                    cs = &out.clips.back();
                }
                ++clip_count;
                cs->node_id = clip->id;
                cs->binding_index = clip->animationBindingIndex;
                cs->speed = std::isfinite(clip->playbackSpeed) ? clip->playbackSpeed : 0.0f;
                cs->local_time = std::isfinite(clip->localTime) ? clip->localTime : 0.0f;
                cs->mode = static_cast<int>(clip->mode.get());
                cs->flags = clip->flags;
                read_hk_string_ptr(reinterpret_cast<std::byte const*>(clip) + 0x38, cs->name, region_cache);
                read_hk_string_ptr(reinterpret_cast<std::byte const*>(clip) + 0x48, cs->base, region_cache);
                norm_base_into(cs->base, cs->norm);
                bound_string_for(bound_table, clip->animationBindingIndex, cs->bound, region_cache);
                oar::current_clip_replacement_fields(clip, cs->oar_path, cs->oar_variant, cs->oar_mod);
                sanitize_log_field_in_place(cs->oar_path);
                sanitize_log_field_in_place(cs->oar_variant);
                sanitize_log_field_in_place(cs->oar_mod);
            }
            out.clips.resize(clip_count);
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
            FrameSnap scratch_snapshot;
            std::string project_scratch;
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
                for (std::size_t i = 0; i < curr.clips.size(); ++i)
                {
                    const ClipSnap& c = curr.clips[i];
                    if (i > 0 && keys_equal(curr.clips[i - 1], c))
                        continue;
                    if (contains_key(prev_s, c))
                        continue;
                    changed = true;
                    enter_time_map[ClipKey{ c.node_id, c.norm }] = now;
                    emit_clip(out, "clip-enter", t_ms, curr, c, curr.truncated, []()
                    {
                        return std::string{};
                    });
                }
                for (std::size_t i = 0; i < prev_s.clips.size(); ++i)
                {
                    const ClipSnap& c = prev_s.clips[i];
                    if (i > 0 && keys_equal(prev_s.clips[i - 1], c))
                        continue;
                    if (contains_key(curr, c))
                        continue;
                    changed = true;
                    const ClipKey key{ c.node_id, c.norm };
                    std::uint64_t lived = t_ms;
                    const auto it = enter_time_map.find(key);
                    if (it != enter_time_map.end())
                    {
                        lived = static_cast<std::uint64_t>(ms_between(it->second, now));
                        enter_time_map.erase(it);
                    }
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

            static bool contains_key(FrameSnap const& s, ClipSnap const& key) noexcept
            {
                const std::string_view norm(key.norm);
                std::size_t first = 0;
                std::size_t last = s.clips.size();
                while (first < last)
                {
                    const std::size_t middle = first + (last - first) / 2;
                    const ClipSnap& candidate = s.clips[middle];
                    if (key_less_fields(candidate.node_id, candidate.norm, key.node_id, norm))
                        first = middle + 1;
                    else
                        last = middle;
                }
                return first < s.clips.size() && s.clips[first].node_id == key.node_id &&
                    s.clips[first].norm == norm;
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

        FrameSnap& curr = t.scratch_snapshot;
        if (!capture_world_snapshot(player, curr, t.project_scratch))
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
            std::swap(t.prev_snapshot, curr);
        }
        else if (t.prev_snapshot.iuneq == 0 && curr.iuneq > 0)
        {
            t.open_segment(lines, "is-unequipping-rise", t.prev_snapshot, now);
            t.was_paused = false;
            t.diff_frame(lines, t.prev_snapshot, curr, now);
            std::swap(t.prev_snapshot, curr);
        }
        else
        {
            t.diff_frame(lines, t.prev_snapshot, curr, now);
            std::swap(t.prev_snapshot, curr);
        }

        for (std::string const& line : lines)
            logger::info("{}", line);
    }
}
PLUGIN_NAMESPACE_END
