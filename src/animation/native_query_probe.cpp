//
// Native animation query stage 2: log-only probe (2026-12-19).
//
// Calls only the engine's event-name resolver 43645 (TESObjectREFR* source, int32_t* default
// object id, BSFixedString* out) and, for the opt-in stage-3A resource query, the engine's
// resource resolver 43625 (Actor*, project BSFixedString*, int32_t* default object id,
// BSResourceList* out). 43625 internally calls the audited pure-memory chain
// 32628 -> 32665 -> 32633 -> 32660 and writes 12-byte BSResource::ID records into a
// caller-owned container. Neither call dispatches, writes the player, advances a graph or
// replaces a manager. This file never calls 13106, 63468, 41557 (Process),
// NotifyAnimationGraph or any graph setter. Stage 3B v242 snapshots manager state
// under its update lock. Stage 3B v246 (C-3B-PRIV v1) never calls 32696 on the world graph:
// it runs engine 63595 on a query-dedicated private shell under the projection isolation
// hooks and requires the world graph snapshot to remain unchanged. It never calls 44448,
// 32693 or any graph setter.
//
// The opt-in matrix compares two hand fields against the same pair plus the
// resource table mounted parameter. All results are observational.
//
#include "animation/native_query_probe.h"

#include "animation/native_query_policy.h"
#include "animation/readable_memory.h"
#include "animation/oar/hooks.h"
#include "animation/behavior_graph/panel_clip_projection.h"
#include "animation/behavior_graph/pre_action_context_policy.h"
#include "animation/behavior_graph/pre_action_snapshot.h"
#include "animation/settings.h"

#include "RE/A/Actor.h"
#include "RE/B/BGSDefaultObjectManager.h"
#include "RE/B/BGSAction.h"
#include "RE/B/BSFixedString.h"
#include "RE/B/BSAnimationGraphManager.h"
#include "RE/B/BSCyclicBlendTransitionGenerator.h"
#include "RE/B/BShkbAnimationGraph.h"
#include "RE/B/BSFadeNode.h"
#include "RE/B/BSTArray.h"
#include "RE/H/hkbClipGenerator.h"
#include "RE/H/hkbBlendingTransitionEffect.h"
#include "RE/H/hkbStateMachine.h"
#include "RE/C/CRC.h"
#include "RE/F/FixedStrings.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbBehaviorGraphData.h"
#include "RE/H/hkbBehaviorGraphStringData.h"
#include "RE/H/hkbVariableValueSet.h"
#include "RE/S/SpellItem.h"
#include "RE/T/TESForm.h"
#include "RE/T/TESIdleForm.h"
#include "RE/T/TESObjectARMO.h"
#include "RE/T/TESObjectWEAP.h"
#include "RE/U/UI.h"

#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include <Windows.h>

#undef GetObject

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <mutex>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace logger = SKSE::log;

PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    namespace
    {
        namespace nq = native_query;
        namespace bg = behavior_graph;

        bool readable(void const* a_address, std::size_t a_size) noexcept
        {
            return memory::is_readable(a_address, a_size);
        }

        // 43645's inferred signature (stage-1 audit §4/§8.1): bool f(TESObjectREFR* source,
        // int32_t* defaultObjectId, BSFixedString* outEvent). It copies the event name into the
        // out string even when 37147 returns false; callers must trust only the bool and read
        // the out string after a true return.
        using ResolveDefaultObjectEvent = bool (*)(RE::TESObjectREFR*, std::int32_t*, RE::BSFixedString*);
        REL::Relocation<ResolveDefaultObjectEvent> const resolve_event{ REL::ID(43645) };

        // Stage-3A resource query (audited §8.1): 43625 reads the default object, resolves
        // the event through 43645, collects the real left/right graph hand types and calls
        // the pure-memory table query 32628 -> 32665 -> 32633 -> 32660. The project name
        // argument is the first-level hash key of 32665 (BSFixedString data pointer, interned
        // by the engine's FixedStrings table), so the caller passes the graph's own project
        // name. The out list is a container initialised by 68160 (count zero) whose data
        // pointer is released by 68175; its records are 12-byte BSResource::ID triples.
        using ResolveDefaultObjectResources = bool (*)(RE::Actor*, void*, std::int32_t*, void*);
        REL::Relocation<ResolveDefaultObjectResources> const resolve_resources{ REL::ID(43625) };
        using InitResourceList = void (*)(void*);
        REL::Relocation<InitResourceList> const init_resource_list{ REL::ID(68160) };
        using FreeResourceList = void (*)(void*);
        REL::Relocation<FreeResourceList> const free_resource_list{ REL::ID(68175) };

        // Stage-3A round-2 read-only diagnostics (2026-12-20). 32665 is the project map
        // lookup (hash over the project BSFixedString data pointer, bucket head inline
        // at bucketArray + bucket*0x18, chain next at +0x10 stopped at the sentinel at
        // mapBase+0x18). 32628 is the resource query wrapper: it calls 32665 with
        // mapBase = table+8 and, on a record hit, calls 32660 to fill the caller's
        // 0x20-byte list. Neither call has global side effects (audited §8).
        using FindProjectRecord = void* (*)(RE::BSFixedString*, RE::BSFixedString*, void*, void*,
            void*, std::int32_t*);
        REL::Relocation<FindProjectRecord> const find_project_record{ REL::ID(32665) };
        using QueryProjectResources = bool (*)(void*, RE::BSFixedString*, RE::BSFixedString*, void*,
            void*);
        REL::Relocation<QueryProjectResources> const query_project_resources{ REL::ID(32628) };

        // Address-library IDs for the two resource globals read by 43625, verified
        // against the AE 1.6.1170 address library and the offline id2rva map:
        // ID 401554 -> 0x3138D58 (resource table pointer passed as 32628's rcx) and
        // ID 401579 -> 0x3138E90 (second non-null guard checked before 43645). The
        // probe runtime gate keeps these entries exclusively on AE 1.6.1170.
        constexpr std::uint64_t ResourceTableGlobalID = 401554;
        constexpr std::uint64_t ResourceDataGlobalID = 401579;

        // 32633's parameter record: {BSFixedString::_data qword, lo int32, hi int32}.
        // The synthetic matrix filter uses the same 0x10 layout {name, value, pad}.
        struct FilterRecord
        {
            RE::BSFixedString name;
            std::int32_t value = 0;
            std::int32_t padding = 0;
        };
        static_assert(sizeof(RE::BSFixedString) == 8);
        static_assert(sizeof(FilterRecord) == 0x10);
        static_assert(offsetof(FilterRecord, value) == 0x08);

        struct ProjectSlot
        {
            bool found = false;
            void* value = nullptr;
            std::uintptr_t value_address = 0;
            std::uint32_t bucket_count = 0;
            void* buckets = nullptr;
            void* sentinel = nullptr;
            std::string_view reason = "not-run";
        };

        std::uintptr_t read_slot(std::uintptr_t a_address) noexcept
        {
            if (!readable(reinterpret_cast<void const*>(a_address), sizeof(std::uintptr_t)))
                return 0;
            std::uintptr_t value = 0;
            std::memcpy(&value, reinterpret_cast<void const*>(a_address), sizeof(value));
            return value;
        }

        std::uintptr_t first_qword(void const* a_object) noexcept
        {
            std::uintptr_t value = 0;
            std::memcpy(&value, a_object, sizeof(value));
            return value;
        }

        // The engine's first-level map hash (0xCC8460) is the standard CRC32 table with
        // init 0 and no final XOR, fed the 8 little-endian bytes of the key qword. It is
        // identical to CommonLib's detail::GenerateCRC32 over those bytes.
        std::uint32_t resource_key_hash(std::uintptr_t a_key) noexcept
        {
            const std::uint64_t key = static_cast<std::uint64_t>(a_key);
            return RE::detail::GenerateCRC32(
                std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(&key), sizeof(key)));
        }

        // Bounded, read-only walk of the project map. Mirrors 32665's bucket lookup and
        // chain loop exactly: the head node's next pointer must be non-null (unused buckets
        // are zeroed), then each node compares the interned key qword by identity and walks
        // the chain until the sentinel at mapBase+0x18 (= table+0x20). 32665's h[0] loop
        // stops at the sentinel, never at null.
        ProjectSlot lookup_map_slot(std::uintptr_t a_table, std::uintptr_t a_key) noexcept
        {
            ProjectSlot slot;
            if (!a_table || !readable(reinterpret_cast<void const*>(a_table), 0x30))
            {
                slot.reason = "table-unreadable";
                return slot;
            }
            std::memcpy(&slot.bucket_count, reinterpret_cast<void const*>(a_table + 0x0C), 4);
            slot.buckets = reinterpret_cast<void*>(read_slot(a_table + 0x28));
            slot.sentinel = reinterpret_cast<void*>(read_slot(a_table + 0x18));
            if (slot.bucket_count == 0 || slot.bucket_count > (1u << 20) || !slot.buckets)
            {
                slot.reason = "map-uninitialised";
                return slot;
            }
            const std::uint32_t hash = resource_key_hash(a_key);
            const std::uintptr_t bucket =
                reinterpret_cast<std::uintptr_t>(slot.buckets) +
                static_cast<std::uintptr_t>(hash & (slot.bucket_count - 1)) * 0x18;
            if (!readable(reinterpret_cast<void const*>(bucket), 0x18))
            {
                slot.reason = "bucket-unreadable";
                return slot;
            }
            std::uintptr_t node = bucket;
            if (read_slot(node + 0x10) == 0)
            {
                slot.reason = "empty-bucket";
                return slot;
            }
            for (int step = 0; step < 64; ++step)
            {
                if (!readable(reinterpret_cast<void const*>(node), 0x18))
                {
                    slot.reason = "chain-unreadable";
                    return slot;
                }
                if (read_slot(node) == a_key)
                {
                    slot.value_address = node + 8;
                    slot.found = true;
                    slot.reason = "ok";
                    return slot;
                }
                const std::uintptr_t next = read_slot(node + 0x10);
                if (next == reinterpret_cast<std::uintptr_t>(slot.sentinel))
                {
                    slot.reason = "miss";
                    return slot;
                }
                node = next;
            }
            slot.reason = "chain-limit";
            return slot;
        }

        // Reads an interned BSStringPool string from its BSFixedString _data pointer.
        // Entry layout: _left @0, _flags/_crc @8, _length @0x10; _data points at Entry+0x18,
        // so the length dword is at _data-8 (matches 0xCE C9 C0 in 32633).
        bool read_interned_string(std::uintptr_t a_data, std::size_t a_max, std::string& a_out,
            bool& a_truncated)
        {
            a_out.clear();
            a_truncated = false;
            if (!a_data || a_data < 0x18 ||
                !readable(reinterpret_cast<void const*>(a_data - 0x18), 0x18))
                return false;
            std::uint32_t length = 0;
            std::memcpy(&length, reinterpret_cast<void const*>(a_data - 8), 4);
            length &= 0xFFFFFFu;
            if (length > 4096)
                return false;
            std::size_t take = length;
            if (take > a_max)
            {
                take = a_max;
                a_truncated = true;
            }
            if (take > 0 && !readable(reinterpret_cast<void const*>(a_data), take))
                return false;
            a_out.resize(take);
            if (take > 0)
                std::memcpy(a_out.data(), reinterpret_cast<void const*>(a_data), take);
            std::size_t n = 0;
            for (char ch : a_out)
            {
                if (ch == '\0')
                    break;
                a_out[n++] = (ch >= 0x20 && ch < 0x7F) ? ch : '.';
            }
            a_out.resize(n);
            return true;
        }

        struct ResourceIdRecord
        {
            std::uint32_t file;
            char ext[4];
            std::uint32_t dir;
        };
        static_assert(sizeof(ResourceIdRecord) == 0x0C);

        std::string format_resource_ids(ResourceIdRecord const* a_data, std::uint32_t a_count)
        {
            std::string ids;
            if (!a_data || a_count == 0 || a_count > 64)
                return ids;
            for (std::uint32_t i = 0; i < a_count; ++i)
            {
                char const ext0 = a_data[i].ext[0] ? a_data[i].ext[0] : '?';
                char const ext1 = a_data[i].ext[1] ? a_data[i].ext[1] : '?';
                if (!ids.empty())
                    ids += '|';
                ids += fmt::format("{:08x}:{}{}:{:08x}", a_data[i].file, ext0, ext1, a_data[i].dir);
            }
            return ids;
        }

        // Keep this bounded even with malformed headers. One row per record avoids losing
        // Unequip and other late entries to the old combined 1800-byte budget.
        void dump_project_records(NativeQueryProbeContext const& context, RE::BSFixedString const& project,
            ProjectSlot const& slot, std::int32_t engine_count)
        {
            if (!slot.found || engine_count < 0 || !readable(slot.value, 0x18)) return;
            const auto value = reinterpret_cast<std::uintptr_t>(slot.value);
            const auto records = read_slot(value);
            std::uint32_t declared = 0;
            std::memcpy(&declared, reinterpret_cast<void const*>(value + 0x10), sizeof(declared));
            const std::size_t limit = std::min<std::size_t>(declared, nq::ProjectRecordLimit);
            constexpr std::size_t stride = 0x88;
            if (declared != static_cast<std::uint32_t>(engine_count) || !records ||
                !readable(reinterpret_cast<void const*>(records), limit * stride))
            {
                logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=project-dump "
                    "project='{}' records={} dumped=0 truncated=true reason=invalid-table",
                    context.actor_id, context.request, project.c_str(), declared);
                return;
            }
            {
                static std::mutex mutex;
                static std::unordered_set<std::string> dumped_projects;
                const auto key = fmt::format("{}|{:x}|{}", project.c_str(), records, declared);
                std::lock_guard lock(mutex);
                if (dumped_projects.size() >= 16 || !dumped_projects.insert(key).second) return;
            }
            std::size_t partial = 0;
            for (std::size_t i = 0; i < limit; ++i)
            {
                const auto rec = records + i * stride;
                std::int32_t flags = 0;
                std::uint32_t name_count = 0;
                std::uint32_t param_count = 0;
                std::uint8_t fallback = 0;
                std::memcpy(&flags, reinterpret_cast<void const*>(rec), 4);
                std::memcpy(&name_count, reinterpret_cast<void const*>(rec + 0x10), 4);
                std::memcpy(&param_count, reinterpret_cast<void const*>(rec + 0x28), 4);
                std::memcpy(&fallback, reinterpret_cast<void const*>(rec + 0x80), 1);
                const auto names = flags < 0 ? rec + 8 : read_slot(rec + 8);
                const auto params = read_slot(rec + 0x18);
                const auto names_limit = std::min(name_count, flags < 0 ? 1u : 32u);
                const auto params_limit = std::min(param_count, 16u);
                bool incomplete = names_limit != name_count || params_limit != param_count;
                auto read_name = [&](std::uintptr_t address) {
                    const auto ptr = read_slot(address);
                    std::string text;
                    bool shortened = false;
                    if (!read_interned_string(ptr, 96, text, shortened) || text.empty())
                    {
                        incomplete = true;
                        return std::string("?");
                    }
                    incomplete |= shortened;
                    return fmt::format("{}@{:x}", text, ptr);
                };

                std::string events;
                std::string ranges;
                if (names_limit && readable(reinterpret_cast<void const*>(names), names_limit * 8))
                {
                    for (std::uint32_t n = 0; n < names_limit; ++n)
                    {
                        if (n) events += '|';
                        events += read_name(names + n * 8);
                    }
                }
                else if (names_limit) incomplete = true;

                if (params_limit && readable(reinterpret_cast<void const*>(params), params_limit * 0x10))
                {
                    for (std::uint32_t p = 0; p < params_limit; ++p)
                    {
                        const auto param = params + p * 0x10;
                        std::int32_t lo = 0;
                        std::int32_t hi = 0;
                        std::memcpy(&lo, reinterpret_cast<void const*>(param + 8), 4);
                        std::memcpy(&hi, reinterpret_cast<void const*>(param + 12), 4);
                        if (p) ranges += '|';
                        ranges += fmt::format("{}:{}..{}", read_name(param), lo, hi);
                    }
                }
                else if (params_limit) incomplete = true;
                if (incomplete) ++partial;
                logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=project-record "
                    "project='{}' row={} record-ptr=0x{:x} names={} events=[{}] params={} ranges=[{}] "
                    "flag80={} truncated={}", context.actor_id, context.request, project.c_str(),
                    i, rec, name_count, events, param_count, ranges, fallback, incomplete);
            }
            logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=project-dump "
                "project='{}' records={} dumped={} partial={} truncated={} reason={}",
                context.actor_id, context.request, project.c_str(), declared, limit, partial,
                partial != 0 || limit < declared, limit < declared ? "record-cap" : partial ? "partial-row" : "ok");
        }

        // Both calls return an engine-owned allocation in the caller's header.
        struct ResourceList
        {
            std::array<std::uint64_t, 4> header{};
            ResourceList() { init_resource_list(&header[3]); }
            ResourceList(ResourceList const&) = delete;
            ResourceList& operator=(ResourceList const&) = delete;
            ~ResourceList() { free_resource_list(header.data()); }

            std::uint32_t size() const { return static_cast<std::uint32_t>(header[3]); }
            std::string ids() const
            {
                const auto* data = reinterpret_cast<ResourceIdRecord const*>(header[1]);
                if (size() == 0) return {};
                if (size() > 64) return "<over-cap>";
                if (!readable(data, size() * sizeof(ResourceIdRecord))) return "<unreadable>";
                return format_resource_ids(data, size());
            }
        };

        // 43625 always builds its own inputs. Only the separate 32628 query below
        // accepts our local filters. Never alias a BSFixedString in the live graph.
        void run_hand_matrix(NativeQueryProbeContext const& context, std::uint32_t requested,
            RE::BSFixedString project, RE::BSFixedString event, std::uintptr_t table,
            std::string_view event_source)
        {
            RE::FixedStrings* const strings = RE::FixedStrings::GetSingleton();
            if (!readable(strings, sizeof(RE::FixedStrings)) || !first_qword(&event) ||
                !first_qword(&project) || !readable(reinterpret_cast<void const*>(table), 0x38))
            {
                logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix gate admitted=false "
                    "reason=table-or-key-missing", context.actor_id, context.request);
                return;
            }

            std::array<FilterRecord, 3> records{};
            records[0].name = strings->iLeftHandType;
            records[1].name = strings->iRightHandType;
            // This is the integer resource-table key, not the b-prefixed IDLE condition.
            records[2].name = nq::MountedParameter.data();
            constexpr std::array<std::string_view, 3> keys{
                "iLeftHandType", "iRightHandType", nq::MountedParameter };
            for (std::size_t i = 0; i < records.size(); ++i)
            {
                std::string actual;
                bool shortened = false;
                if (!read_interned_string(first_qword(&records[i].name), 64, actual, shortened) ||
                    shortened || actual != keys[i])
                {
                    logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix gate admitted=false "
                        "reason=filter-key-mismatch expected='{}' actual='{}'",
                        context.actor_id, context.request, keys[i], actual);
                    return;
                }
            }

            const auto key = fmt::format("{}|{:x}|{}|{}", project.c_str(), table, event.c_str(), requested);
            bool sweep = false;
            {
                static std::mutex mutex;
                static std::unordered_set<std::string> combos;
                std::lock_guard lock(mutex);
                const auto admission = nq::admit_matrix_run(combos.contains(key), combos.size());
                if (admission.run) sweep = combos.insert(key).second;
                else if (!combos.contains(key))
                {
                    logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix skipped "
                        "event='{}' dobj={} reason={}", context.actor_id, context.request,
                        event.c_str(), requested, admission.reason);
                    return;
                }
            }

            auto query = [&](nq::FilterCase input, bool exact) {
                records[0].value = input.left;
                records[1].value = input.right;
                records[2].value = input.mounted.value_or(0);
                auto filter = nq::make_resource_array_header(
                    reinterpret_cast<std::uint64_t>(records.data()), input.size(), input.size());
                ResourceList out;
                const bool hit = query_project_resources(reinterpret_cast<void*>(table), &project, &event,
                    filter.data(), out.header.data());
                if (exact || hit)
                    logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase={} "
                        "project='{}' event='{}' event-source={} dobj={} left={} right={} fields={} "
                        "mounted={} hit={} count={} ids=[{}]", context.actor_id, context.request,
                        exact ? "segment-filter" : "matrix", project.c_str(), event.c_str(), event_source,
                        requested, input.left, input.right, input.size(), input.mounted.value_or(-1),
                        hit, out.size(), out.ids());
                return hit;
            };

            // Repeat the actual segment for each request, even when the grid was already run.
            if (nq::matrix_hand_in_range(context.graph_left) && nq::matrix_hand_in_range(context.graph_right))
            {
                for (auto input : nq::filter_pair(context.graph_left, context.graph_right))
                    query(input, true);
                query({ context.graph_left, context.graph_right, 1 }, true);
            }
            if (!sweep) return;
            logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix-start "
                "project='{}' event='{}' event-source={} dobj={} event-data=0x{:x} left-key=0x{:x} "
                "right-key=0x{:x} mounted-key=0x{:x} grid={}x{}",
                context.actor_id, context.request, project.c_str(), event.c_str(), event_source, requested,
                first_qword(&event), first_qword(&records[0].name), first_qword(&records[1].name),
                first_qword(&records[2].name), nq::MatrixHandCount, nq::MatrixHandCount);
            std::size_t hits_two = 0;
            std::size_t hits_three = 0;
            std::size_t gained = 0;
            std::size_t lost = 0;
            for (auto left = nq::MatrixHandMin; left <= nq::MatrixHandMax; ++left)
            {
                for (auto right = nq::MatrixHandMin; right <= nq::MatrixHandMax; ++right)
                {
                    const auto pair = nq::filter_pair(left, right);
                    const bool two = query(pair[0], false);
                    const bool three = query(pair[1], false);
                    hits_two += two;
                    hits_three += three;
                    gained += three && !two;
                    lost += two && !three;
                }
            }
            logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix-summary "
                "project='{}' event='{}' event-source={} dobj={} pairs={} tested={} hits-two={} hits-three={} "
                "gained={} lost={}", context.actor_id, context.request, project.c_str(), event.c_str(),
                event_source, requested, nq::MatrixCellCount, 2 * nq::MatrixCellCount,
                hits_two, hits_three, gained, lost);
        }

        std::string_view form_editor_id(RE::TESForm const* a_form) noexcept
        {
            if (!a_form)
                return {};
            const char* const id = a_form->GetFormEditorID();
            return id ? std::string_view(id) : std::string_view{};
        }

        // Engine condition value domain (597/664), matching the OAR condition adapter's
        // equipped_type mapping: 0 empty, 1..9 WEAPON_TYPE, 10 shield, 11 torch, 12..16 spell
        // school, 17 scroll, 18 light, -1 unknown. Read-only classification of the equipped
        // form; the engine's own GetEquippedItemType condition is what 43645 evaluates.
        std::int8_t equipped_type(RE::TESForm const* a_form) noexcept
        {
            if (!a_form)
                return nq::EquippedType_Empty;
            if (const RE::TESObjectWEAP* const weapon = a_form->As<RE::TESObjectWEAP>())
            {
                const int value = static_cast<int>(weapon->GetWeaponType());
                if (value < 0 || value > 9)
                    return nq::EquippedType_Unknown;
                return static_cast<std::int8_t>(value);
            }
            if (const RE::TESObjectARMO* const armor = a_form->As<RE::TESObjectARMO>(); armor && armor->IsShield())
                return nq::EquippedType_Shield;
            if (a_form->Is(RE::FormType::Light))
                return nq::EquippedType_Torch;
            if (const RE::SpellItem* const spell = a_form->As<RE::SpellItem>())
            {
                switch (spell->GetAssociatedSkill())
                {
                case RE::ActorValue::kAlteration: return 12;
                case RE::ActorValue::kIllusion: return 13;
                case RE::ActorValue::kDestruction: return 14;
                case RE::ActorValue::kConjuration: return 15;
                case RE::ActorValue::kRestoration: return 16;
                default: return nq::EquippedType_Unknown;
                }
            }
            if (a_form->Is(RE::FormType::Scroll))
                return nq::EquippedType_Scroll;
            return nq::EquippedType_Unknown;
        }

        // Keep the b-prefixed IDLE condition and the i-prefixed resource key distinct.
        constexpr auto Watch_Names = std::array<std::string_view, 4>{
            "bWantMountedWeaponAnims", nq::MountedParameter,
            "iRightHandType",
            "iLeftHandType",
        };

        struct GraphWords
        {
            std::array<std::int32_t, Watch_Names.size()> values{};
            std::array<bool, Watch_Names.size()> known{};
        };

        // Reads the source graph's behavior-graph word table by name. Missing names stay
        // unknown and are never reported as zero.
        GraphWords read_named_words(RE::hkbBehaviorGraph const* a_behavior)
        {
            GraphWords result;
            if (!a_behavior)
                return result;
            const RE::hkbBehaviorGraphData* const data = a_behavior->data.get();
            const bool has_names = data && data->stringData &&
                data->stringData->variableNames.data() && data->stringData->variableNames.size() > 0 &&
                data->stringData->variableNames.size() <= 0x8000;
            using Array = RE::hkArray<RE::hkbVariableValue>;
            RE::hkbVariableValue const* words = nullptr;
            std::int32_t word_count = 0;
            if (a_behavior->variableValueSet)
            {
                const auto& array = *reinterpret_cast<Array const*>(
                    reinterpret_cast<std::byte const*>(a_behavior->variableValueSet.get()) + 0x10);
                if (array.data() && array.size() > 0 && array.size() <= 0x8000)
                {
                    words = array.data();
                    word_count = static_cast<std::int32_t>(array.size());
                }
            }
            for (std::size_t slot = 0; slot < Watch_Names.size(); ++slot)
            {
                std::int32_t index = -1;
                if (has_names)
                {
                    for (std::int32_t i = 0; i < static_cast<std::int32_t>(data->stringData->variableNames.size()); ++i)
                    {
                        char const* const text = data->stringData->variableNames[static_cast<std::size_t>(i)].c_str();
                        if (text && std::string_view(text) == Watch_Names[slot])
                        {
                            index = i;
                            break;
                        }
                    }
                }
                const bool known = words && index >= 0 && index < word_count;
                result.known[slot] = known;
                result.values[slot] = known ? words[static_cast<std::size_t>(index)].i : 0;
            }
            return result;
        }

        std::string format_words(GraphWords const& a_words)
        {
            std::string out;
            for (std::size_t i = 0; i < Watch_Names.size(); ++i)
            {
                if (!out.empty())
                    out += ',';
                if (a_words.known[i])
                    out += fmt::format("{}={}", Watch_Names[i], a_words.values[i]);
                else
                    out += fmt::format("{}=missing", Watch_Names[i]);
            }
            return out;
        }

        bool probe_runtime_allowed()
        {
            return REL::Module::get().version() == SKSE::RUNTIME_SSE_1_6_1170;
        }

        // A zero snapshot ID is a known empty hand. A missing snapshot or failed
        // lookup is unknown. Never substitute the current caster for a previous item.
        std::int8_t hand_type(std::uint32_t id)
        {
            if (!id) return nq::EquippedType_Empty;
            const auto* form = RE::TESForm::LookupByID(id);
            return form ? equipped_type(form) : nq::EquippedType_Unknown;
        }

        // C-3B-WREF v1 (v248 contract section 3.1): GraphHandType classification for private
        // graph variable words. Never uses equipped_type / 597 codes here.
        behavior_graph::panel_clip_projection::GraphHandType graph_hand_type_of_form(std::uint32_t id) noexcept
        {
            namespace pcp = behavior_graph::panel_clip_projection;
            if (!id) return pcp::GraphHandType::e_empty;
            const RE::TESForm* const form = RE::TESForm::LookupByID(id);
            if (!form) return pcp::GraphHandType::e_unavailable;
            int weapon_type = -1;
            if (const RE::TESObjectWEAP* const weapon = form->As<RE::TESObjectWEAP>())
                weapon_type = static_cast<int>(weapon->GetWeaponType());
            const bool is_spell = form->Is(RE::FormType::Spell);
            const bool is_scroll = form->Is(RE::FormType::Scroll);
            const bool is_light = form->Is(RE::FormType::Light);
            const bool is_shield = [&]() -> bool {
                if (const RE::TESObjectARMO* const armor = form->As<RE::TESObjectARMO>())
                    return armor->IsShield();
                return false;
            }();
            return pcp::graph_hand_type_from_kind(
                weapon_type, is_spell, is_scroll, is_light, is_shield, false);
        }

        void log_context(NativeQueryProbeContext const& context, RE::Actor& source)
        {
            RE::ActorState* const state = source.AsActorState();
            const auto* graph = context.graph ? context.graph->characterInstance.behaviorGraph.get() : nullptr;
            const auto segment = nq::segment_context(context.panel_hands,
                context.hand_override ? std::optional{ context.override_hands } : std::nullopt,
                context.projected_drawn);
            const auto& previous = context.hand_override ? context.override_hands : context.previous_hands;
            const bool known = context.hand_override || context.has_previous;
            const auto old_right = known ? hand_type(previous[0]) : nq::EquippedType_Unknown;
            const auto old_left = known ? hand_type(previous[1]) : nq::EquippedType_Unknown;
            logger::info("ANIMATION NATIVE QUERY actor={:08x} request={} phase=condition-sources "
                "scope=real-actor source-hands=({:08x},{:08x}) 597-source=form-classification "
                "597-left={} 597-right={} 101-weapon-state={} 101-drawn={} real-drawn={} "
                "675=[{}] 664-highprocess=unread",
                context.actor_id, context.request, context.current_hands[0], context.current_hands[1],
                static_cast<int>(hand_type(context.current_hands[1])), static_cast<int>(hand_type(context.current_hands[0])),
                state ? static_cast<int>(state->GetWeaponState()) : -1, state && state->IsWeaponDrawn(),
                context.source_drawn, format_words(read_named_words(graph)));
            logger::info("ANIMATION NATIVE QUERY actor={:08x} request={} phase=virtual-context "
                "scope=panel resolver-input=false action={} reason={} target={} bases='{}' "
                "panel-event='{}' origin={} virtual-drawn={} source-drawn={} "
                "panel-hands=({:08x},{:08x}) virtual-hands=({:08x},{:08x}) hand-override={} "
                "virtual-old-right={} virtual-old-left={} previous-known={} "
                "virtual-597-right={} virtual-597-left={} graph-right={} graph-left={}",
                context.actor_id, context.request, context.action_name, context.reason, context.target,
                context.bases, context.panel_event, context.origin, segment.drawn, context.source_drawn,
                context.panel_hands[0], context.panel_hands[1], segment.hands[0], segment.hands[1],
                context.hand_override, static_cast<int>(old_right), static_cast<int>(old_left), known,
                static_cast<int>(hand_type(segment.hands[0])), static_cast<int>(hand_type(segment.hands[1])),
                context.graph_right, context.graph_left);
        }

        constexpr std::size_t PredictionLegacyMaxActiveNodes = 256;
        constexpr std::size_t PredictionGenericMaxActiveNodes = 4096;
        constexpr std::size_t PredictionLegacyMaxBindings = 32;
        constexpr std::size_t PredictionGenericMaxBindings = 4096;
        constexpr std::size_t PredictionLegacyMaxOarClips = 32;

        struct PredictionObservationLimits
        {
            std::size_t active_nodes;
            std::size_t bindings;
            std::size_t oar_clips;
        };

        inline constexpr PredictionObservationLimits PredictionLegacyObservationLimits{
            PredictionLegacyMaxActiveNodes, PredictionLegacyMaxBindings, PredictionLegacyMaxOarClips };
        inline constexpr PredictionObservationLimits PredictionGenericObservationLimits{
            PredictionGenericMaxActiveNodes, PredictionGenericMaxBindings, PredictionGenericMaxActiveNodes };

        struct PredictionSnapshot
        {
            nq::PredictionGate gate;
            std::uint32_t index = UINT32_MAX;
            std::uint32_t graphs = 0;
            std::string project;
            std::string_view lookup = "not-run";
            std::vector<std::uint16_t> bindings;
            bool partial = true;
        };

        void snapshot_bindings(RE::NodeList const* nodes, PredictionSnapshot& result,
            PredictionObservationLimits a_limits)
        {
            if (!readable(nodes, sizeof(*nodes)) || nodes->size() <= 0) return;
            const auto size = static_cast<std::size_t>(nodes->size());
            const auto limit = (std::min)(size, a_limits.active_nodes);
            if (limit == 0) return;
            if (!readable(nodes->data(), limit * sizeof(RE::hkbNodeInfo))) return;
            result.partial = size > limit;
            const auto clip_type = RE::VTABLE_hkbClipGenerator[0].address();
            for (std::size_t i = 0; i < limit; ++i)
            {
                auto const* node = nodes->data()[i].nodeClone;
                if (!node) continue;
                if (!readable(node, sizeof(void*))) { result.partial = true; continue; }
                if (first_qword(node) != clip_type) continue;
                auto const* clip = static_cast<RE::hkbClipGenerator const*>(node);
                if (result.bindings.size() >= a_limits.bindings || !readable(clip, sizeof(*clip)))
                {
                    result.partial = true;
                    break;
                }
                result.bindings.push_back(clip->animationBindingIndex);
            }
        }

        // Requires the caller to hold manager->GetRuntimeData().updateLock. The v242 gate log
        // and the v243 call probe share this fill so both judge the same fields.
        void fill_prediction_gate(NativeQueryProbeContext const& context, RE::Actor& source,
            RE::BSFixedString const* event, RE::BSAnimationGraphManager* a_manager,
            PredictionSnapshot& result, PredictionObservationLimits a_limits)
        {
            auto& gate = result.gate;
            auto const* root = source.Get3D(false);
            auto& runtime = a_manager->GetRuntimeData();
            result.index = runtime.activeGraph;
            result.graphs = a_manager->graphs.size();
            gate.index_valid = result.index < result.graphs && result.graphs <= 64 &&
                readable(a_manager->graphs.data(), result.graphs * sizeof(a_manager->graphs[0]));
            if (!gate.index_valid) return;
            auto const* graph = a_manager->graphs[result.index].get();
            gate.same_graph = graph == context.graph && readable(graph, sizeof(*graph)) && graph->holder == &source;
            if (!gate.same_graph) return;
            gate.third_person = root && graph->rootNode == root;
            if (!gate.third_person) return;
            auto const* behavior = graph->characterInstance.behaviorGraph.get();
            gate.active = readable(behavior, sizeof(*behavior)) && behavior->isActive;
            if (!gate.active) return;
            snapshot_bindings(behavior->activeNodes, result, a_limits);
            auto const* db = graph->projectDBData;
            bool truncated = false;
            gate.project_present = readable(db, sizeof(*db)) &&
                read_interned_string(first_qword(&graph->projectName), 128, result.project, truncated) &&
                !truncated && !result.project.empty();
            if (!gate.project_present) return;
            gate.event_resolved = event && !event->empty();
            if (!gate.event_resolved) return;
            // 63595 uses the project's event map, not the local behavior name index.
            // Its mapped value is an int32, including valid ID zero.
            auto const slot = lookup_map_slot(reinterpret_cast<std::uintptr_t>(&db->unkA0), first_qword(event));
            result.lookup = slot.reason;
            if (slot.found)
            {
                std::int32_t id;
                std::memcpy(&id, reinterpret_cast<void const*>(slot.value_address), sizeof(id));
                gate.event_id = id;
            }
        }

        void inspect_prediction_gate(NativeQueryProbeContext const& context, RE::Actor& source,
            RE::BSFixedString const* event, PredictionSnapshot& result,
            PredictionObservationLimits a_limits)
        {
            auto& gate = result.gate;
            gate.source_current = context.request && context.source_generation &&
                context.actor_id == source.GetFormID() && context.graph;
            if (!gate.source_current) return;
            RE::BSTSmartPointer<RE::BSAnimationGraphManager> manager;
            gate.manager_present = source.GetAnimationGraphManager(manager) && manager;
            if (!gate.manager_present) return;
            const RE::BSSpinLockGuard guard(manager->GetRuntimeData().updateLock);
            fill_prediction_gate(context, source, event, manager.get(), result, a_limits);
        }

        void log_prediction_gate(NativeQueryProbeContext const& context,
            RE::BSFixedString const* event, PredictionSnapshot const& snapshot)
        {
            const auto reason = nq::prediction_gate_reason(snapshot.gate);
            std::string bindings;
            for (std::size_t i = 0; i < snapshot.bindings.size(); ++i)
                bindings += fmt::format("{}{}", i ? "," : "", snapshot.bindings[i]);
            logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} phase=gate "
                "scope=real-actor active-index={} graphs={} project='{}' event='{}' panel-event='{}' "
                "event-id={} lookup={} current-bindings=[{}] partial={} mapped={} reason={} prediction-called=false",
                context.actor_id, context.request, context.source_generation, snapshot.index, snapshot.graphs,
                snapshot.project, event ? event->c_str() : "", context.panel_event,
                snapshot.gate.event_id.value_or(-1), snapshot.lookup, bindings, snapshot.partial, reason == "ok", reason);
        }

        void log_prediction_gate(NativeQueryProbeContext const& context, RE::Actor& source,
            RE::BSFixedString const* event)
        {
            PredictionSnapshot snapshot;
            inspect_prediction_gate(context, source, event, snapshot,
                PredictionLegacyObservationLimits);
            log_prediction_gate(context, event, snapshot);
        }

        // ---------------------------------------------------------------------------------
        // v243/v244 · stage-3B prediction call probe (C-3B-PRED v1 / C-3B-SCAN v1,
        // 2026-12-26).
        // One 32696 call per gate-passing equipment request, under the same update lock as
        // the v242 gate snapshot. Contract and audited boundaries:
        //   docs/diagnostics/native-query-v243-contract-20261226/README.md
        //   docs/diagnostics/native-query-v244-contract-20261226/README.md
        //   docs/diagnostics/native-query-v242-20261226/windbg-nine-segment-audit.md
        // ---------------------------------------------------------------------------------

        // 32696's out sink: 0x20-byte records [0] ptr, [8] ptr, +0x10/+0x14 f32 (raw bits),
        // +0x18 one byte (32696 writes one byte; CommonLib's UtilsClipData calls it a float).
        struct PredictionStateMachine
        {
            std::uintptr_t node = 0;
            std::int32_t current_state_id = 0;
            std::int32_t next_start_state_override = 0;
            std::int32_t random_transition_event_id = 0;
            std::uint8_t is_active = 0;
        };

        // v244 widens the random-transition-event check from live activeNodes clones to
        // the template generator trees. The offsets are the audited layouts already used
        // by oar/selector_walk.cpp; every node is read only after readable() accepts it.
        constexpr std::size_t PredictionTemplateMaxGraphs = 32;
        constexpr std::size_t PredictionTemplateMaxNodes = 262144;
        constexpr std::size_t PredictionTemplateMaxEdges = 524288;
        constexpr std::size_t PredictionTemplateMaxChildren = 32768;
        constexpr std::size_t PredictionTemplateMaxLoggedEventIDs = 32;
        constexpr std::size_t PredictionTemplateMaxLoggedOtherVtables = 32;
        constexpr std::size_t PredictionTemplateGraphRoot_Offset = 0x80;
        constexpr std::size_t PredictionTemplateGraphActiveNodes_Offset = 0x98;
        constexpr std::size_t PredictionTemplateStateMachineStates_Offset = 0x90;
        constexpr std::size_t PredictionTemplateStateInfoGenerator_Offset = 0x58;
        constexpr std::size_t PredictionTemplateManualSelectorGenerators_Offset = 0x48;
        constexpr std::size_t PredictionTemplateBlenderChildren_Offset = 0x60;
        constexpr std::size_t PredictionTemplateBlenderChildGenerator_Offset = 0x30;
        constexpr std::size_t PredictionTemplateModifierChild_Offset = 0x50;
        constexpr std::size_t PredictionTemplateBehaviorReference_Offset = 0x50;
        constexpr std::size_t PredictionTemplateCyclicGenerator_Offset = 0x50;
        constexpr std::size_t PredictionTemplateCyclicCloned_Offset = 0x90;
        constexpr std::size_t PredictionTemplateCyclicEffect_Offset = 0xA0;

        template <class T>
        T prediction_read_at(void const* a_object, std::size_t a_offset) noexcept
        {
            T value{};
            std::memcpy(&value, static_cast<unsigned char const*>(a_object) + a_offset, sizeof(T));
            return value;
        }

        // A scan-local cache of VirtualQuery-confirmed readable ranges. The update lock is
        // held while scanning, so these ranges stay valid for this single scan only.
        class PredictionScanReadableCache
        {
        public:
            PredictionScanReadableCache()
            {
                m_ranges.reserve(64);
            }

            [[nodiscard]] bool readable(void const* a_address, std::size_t a_size)
            {
                if (!a_address || a_size == 0) return false;
                const std::uintptr_t start = reinterpret_cast<std::uintptr_t>(a_address);
                if (start < memory::Minimum_User_Address ||
                    start > (std::numeric_limits<std::uintptr_t>::max)() - a_size)
                    return false;
                const std::uintptr_t end = start + a_size;
                if (contains(start, end)) return true;

                std::uintptr_t cursor = start;
                while (cursor < end)
                {
                    memory::ReadableRegion region{};
                    if (!memory::query_readable_region(cursor, region))
                        return false;
                    remember(region.begin, region.end);
                    if (region.end >= end) return true;
                    cursor = region.end;
                }
                return true;
            }

        private:
            struct Range
            {
                std::uintptr_t begin = 0;
                std::uintptr_t end = 0;
            };

            [[nodiscard]] bool contains(std::uintptr_t a_start, std::uintptr_t a_end) const noexcept
            {
                const auto found = std::upper_bound(m_ranges.begin(), m_ranges.end(), a_start,
                    [](std::uintptr_t a_value, Range const& a_range) {
                        return a_value < a_range.begin;
                    });
                if (found == m_ranges.begin()) return false;
                const auto& range = *(found - 1);
                return range.begin <= a_start && a_end <= range.end;
            }

            void remember(std::uintptr_t a_begin, std::uintptr_t a_end)
            {
                auto next = std::upper_bound(m_ranges.begin(), m_ranges.end(), a_begin,
                    [](std::uintptr_t a_value, Range const& a_range) {
                        return a_value < a_range.begin;
                    });
                if (next != m_ranges.begin())
                {
                    auto previous = next - 1;
                    if (previous->end >= a_begin)
                    {
                        a_begin = previous->begin;
                        a_end = (std::max)(a_end, previous->end);
                        next = m_ranges.erase(previous);
                    }
                }
                while (next != m_ranges.end() && next->begin <= a_end)
                {
                    a_end = (std::max)(a_end, next->end);
                    next = m_ranges.erase(next);
                }
                m_ranges.insert(next, Range{ a_begin, a_end });
            }

            std::vector<Range> m_ranges;
        };

        struct PredictionOtherVtable
        {
            std::uintptr_t vtable = 0;
            std::size_t count = 0;
        };

        enum class PredictionTruncationReason : std::uint8_t
        {
            input_missing,
            graph_limit,
            graph_unreadable,
            graph_root_missing,
            node_limit,
            node_unreadable,
            edge_limit,
            array_over_limit,
            array_unreadable,
            entry_unreadable,
            child_unreadable,
            behavior_reference_null,
            active_over_limit,
            active_unreadable,
            count
        };

        inline constexpr std::size_t PredictionTruncationReasonCount =
            static_cast<std::size_t>(PredictionTruncationReason::count);
        inline constexpr std::array<std::string_view, PredictionTruncationReasonCount>
            PredictionTruncationReasonNames{
                "input-missing", "graph-limit", "graph-unreadable", "graph-root-missing",
                "node-limit", "node-unreadable", "edge-limit", "array-over-limit",
                "array-unreadable", "entry-unreadable", "child-unreadable",
                "behavior-reference-null", "active-over-limit", "active-unreadable"
            };

        struct PredictionTruncationDetail
        {
            PredictionTruncationReason reason = PredictionTruncationReason::input_missing;
            std::uintptr_t owner = 0;
            std::uintptr_t vtable = 0;
            std::int32_t graph_index = -1;
            std::size_t offset = 0;
            std::uint64_t actual = 0;
            std::uint64_t limit = 0;
            std::uintptr_t pointer = 0;
            std::size_t bytes = 0;
        };

        enum class PredictionArrayKind : std::uint8_t
        {
            state,
            manual,
            blender,
            count
        };

        inline constexpr std::size_t PredictionArrayKindCount =
            static_cast<std::size_t>(PredictionArrayKind::count);

        struct PredictionArrayMaximum
        {
            bool sampled = false;
            std::uint64_t count = 0;
            std::uintptr_t owner = 0;
            std::uintptr_t vtable = 0;
        };

        struct PredictionTemplateScan
        {
            std::size_t graphs = 0;
            std::size_t visited = 0;
            std::size_t edges = 0;
            std::size_t state_machines = 0;
            std::size_t random_event_matches = 0;
            std::uintptr_t first_match = 0;
            std::size_t other_nodes = 0;
            bool truncated = false;
            bool random_event_ids_truncated = false;
            std::vector<std::int32_t> random_event_ids;
            std::vector<RE::hkbBehaviorGraph const*> behavior_graphs;
            std::vector<PredictionOtherVtable> other_vtables;
            bool other_vtables_truncated = false;
            std::size_t truncation_total = 0;
            std::array<std::size_t, PredictionTruncationReasonCount> truncation_counts{};
            PredictionTruncationDetail first_truncation;
            std::array<PredictionArrayMaximum, PredictionArrayKindCount> array_max{};
            std::size_t bscyclic = 0;
            std::size_t bscyclic_stable_edges = 0;
            std::size_t bscyclic_cloned_present = 0;
            std::size_t bscyclic_cloned_valid = 0;
            std::size_t bscyclic_effect_present = 0;
            std::size_t bscyclic_effect_valid = 0;
        };

        void record_prediction_truncation(PredictionTemplateScan& a_result,
            PredictionTruncationReason a_reason, std::uintptr_t a_owner, std::uintptr_t a_vtable,
            std::int32_t a_graph_index, std::size_t a_offset, std::uint64_t a_actual,
            std::uint64_t a_limit, std::uintptr_t a_pointer, std::size_t a_bytes)
        {
            const auto index = static_cast<std::size_t>(a_reason);
            if (a_result.truncation_total == 0)
            {
                a_result.first_truncation.reason = a_reason;
                a_result.first_truncation.owner = a_owner;
                a_result.first_truncation.vtable = a_vtable;
                a_result.first_truncation.graph_index = a_graph_index;
                a_result.first_truncation.offset = a_offset;
                a_result.first_truncation.actual = a_actual;
                a_result.first_truncation.limit = a_limit;
                a_result.first_truncation.pointer = a_pointer;
                a_result.first_truncation.bytes = a_bytes;
            }
            ++a_result.truncation_counts[index];
            ++a_result.truncation_total;
            a_result.truncated = true;
        }

        void update_prediction_array_max(PredictionTemplateScan& a_result, PredictionArrayKind a_kind,
            std::int32_t a_count, std::uintptr_t a_owner, std::uintptr_t a_vtable)
        {
            if (a_count < 0) return;
            auto& maximum = a_result.array_max[static_cast<std::size_t>(a_kind)];
            const auto count = static_cast<std::uint64_t>(a_count);
            if (!maximum.sampled || count > maximum.count)
            {
                maximum.sampled = true;
                maximum.count = count;
                maximum.owner = a_owner;
                maximum.vtable = a_vtable;
            }
        }

        enum class PredictionTemplateGenerator : std::uint8_t
        {
            e_state_machine,
            e_manual_selector,
            e_blender,
            e_modifier,
            e_clip,
            e_behavior_reference,
            e_bscyclic,
            e_opaque
        };

        PredictionTemplateGenerator prediction_template_generator(std::uintptr_t a_vtable) noexcept
        {
            static const std::array<std::uintptr_t, 7> s_vtables{
                RE::VTABLE_hkbStateMachine[0].address(),
                RE::VTABLE_hkbManualSelectorGenerator[0].address(),
                RE::VTABLE_hkbBlenderGenerator[0].address(),
                RE::VTABLE_hkbModifierGenerator[0].address(),
                RE::VTABLE_hkbClipGenerator[0].address(),
                RE::VTABLE_hkbBehaviorReferenceGenerator[0].address(),
                RE::VTABLE_BSCyclicBlendTransitionGenerator[0].address()
            };
            const auto found = std::ranges::find(s_vtables, a_vtable);
            if (found == s_vtables.end()) return PredictionTemplateGenerator::e_opaque;
            return static_cast<PredictionTemplateGenerator>(
                found - s_vtables.begin());
        }

        PredictionTemplateScan scan_prediction_templates(
            RE::hkbBehaviorGraph const* a_behavior, std::int32_t a_event_id,
            std::size_t a_active_node_limit)
        {
            PredictionTemplateScan result;
            PredictionScanReadableCache readable_cache;
            const std::uintptr_t graph_type = RE::VTABLE_hkbBehaviorGraph[0].address();

            const auto safe_vtable = [&](void const* a_pointer) {
                if (!a_pointer || !readable_cache.readable(a_pointer, sizeof(std::uintptr_t)))
                    return std::uintptr_t{ 0 };
                return prediction_read_at<std::uintptr_t>(a_pointer, 0);
            };

            if (!a_behavior)
            {
                record_prediction_truncation(result, PredictionTruncationReason::input_missing,
                    0, 0, -1, 0, 0, 0, 0, 0);
                return result;
            }
            const bool input_readable =
                readable_cache.readable(a_behavior, sizeof(RE::hkbBehaviorGraph));
            if (!input_readable)
            {
                record_prediction_truncation(result, PredictionTruncationReason::input_missing,
                    reinterpret_cast<std::uintptr_t>(a_behavior), safe_vtable(a_behavior), -1, 0, 0, 0,
                    reinterpret_cast<std::uintptr_t>(a_behavior), sizeof(RE::hkbBehaviorGraph));
                return result;
            }
            const std::uintptr_t input_vtable =
                prediction_read_at<std::uintptr_t>(a_behavior, 0);
            if (input_vtable != graph_type)
            {
                record_prediction_truncation(result, PredictionTruncationReason::graph_unreadable,
                    reinterpret_cast<std::uintptr_t>(a_behavior), input_vtable, -1, 0, 0, 0,
                    reinterpret_cast<std::uintptr_t>(a_behavior), sizeof(RE::hkbBehaviorGraph));
                return result;
            }

            std::unordered_set<RE::hkbBehaviorGraph const*> seen_graphs;
            std::vector<RE::hkbBehaviorGraph const*> pending_graphs;
            std::unordered_set<void const*> seen_nodes;
            std::vector<void const*> pending_nodes;
            std::set<std::int32_t> observed_event_ids;
            seen_graphs.reserve(PredictionTemplateMaxGraphs * 2);
            pending_graphs.reserve(PredictionTemplateMaxGraphs);
            pending_nodes.reserve(PredictionTemplateMaxNodes);
            result.other_vtables.reserve(PredictionTemplateMaxLoggedOtherVtables);

            const auto add_graph = [&](void const* a_pointer) {
                if (!a_pointer) return;
                auto const* graph = static_cast<RE::hkbBehaviorGraph const*>(a_pointer);
                if (seen_graphs.find(graph) != seen_graphs.end()) return;
                const auto owner = reinterpret_cast<std::uintptr_t>(graph);
                const bool object_readable =
                    readable_cache.readable(graph, sizeof(RE::hkbBehaviorGraph));
                const std::uintptr_t vtable =
                    object_readable ? prediction_read_at<std::uintptr_t>(graph, 0) : safe_vtable(graph);
                if (!object_readable || vtable != graph_type)
                {
                    record_prediction_truncation(result, PredictionTruncationReason::graph_unreadable,
                        owner, vtable, -1, 0, 0, 0, owner, sizeof(RE::hkbBehaviorGraph));
                    return;
                }
                if (pending_graphs.size() >= PredictionTemplateMaxGraphs)
                {
                    record_prediction_truncation(result, PredictionTruncationReason::graph_limit,
                        owner, vtable, -1, 0, pending_graphs.size() + 1,
                        PredictionTemplateMaxGraphs, owner, 0);
                    return;
                }
                seen_graphs.insert(graph);
                pending_graphs.push_back(graph);
            };

            const auto add_node = [&](void const* a_pointer, std::size_t a_graph_index) {
                if (!a_pointer) return true;
                if (seen_nodes.find(a_pointer) != seen_nodes.end()) return true;
                const auto owner = reinterpret_cast<std::uintptr_t>(a_pointer);
                if (!readable_cache.readable(a_pointer, sizeof(std::uintptr_t)))
                {
                    record_prediction_truncation(result, PredictionTruncationReason::node_unreadable,
                        owner, 0, static_cast<std::int32_t>(a_graph_index), 0, 0, 0, owner,
                        sizeof(std::uintptr_t));
                    return false;
                }
                const std::uintptr_t vtable = prediction_read_at<std::uintptr_t>(a_pointer, 0);
                if (seen_nodes.size() >= PredictionTemplateMaxNodes)
                {
                    record_prediction_truncation(result, PredictionTruncationReason::node_limit,
                        owner, vtable, static_cast<std::int32_t>(a_graph_index), 0,
                        seen_nodes.size() + 1, PredictionTemplateMaxNodes, owner, 0);
                    return false;
                }
                seen_nodes.insert(a_pointer);
                pending_nodes.push_back(a_pointer);
                return true;
            };

            const auto consume_edge = [&](void const* a_owner, std::uintptr_t a_vtable,
                std::size_t a_graph_index, std::size_t a_offset, std::uintptr_t a_pointer,
                std::size_t a_bytes) {
                if (result.edges >= PredictionTemplateMaxEdges)
                {
                    record_prediction_truncation(result, PredictionTruncationReason::edge_limit,
                        reinterpret_cast<std::uintptr_t>(a_owner), a_vtable,
                        static_cast<std::int32_t>(a_graph_index), a_offset, result.edges + 1,
                        PredictionTemplateMaxEdges, a_pointer, a_bytes);
                    return false;
                }
                ++result.edges;
                return true;
            };

            const auto walk_pointer_array = [&](void const* a_owner, std::uintptr_t a_vtable,
                std::size_t a_graph_index, std::size_t a_array_offset,
                std::size_t a_entry_generator_offset, PredictionArrayKind a_kind) {
                const auto owner = reinterpret_cast<std::uintptr_t>(a_owner);
                const auto header = reinterpret_cast<void const*>(owner + a_array_offset);
                if (!readable_cache.readable(header, 0x10))
                {
                    record_prediction_truncation(result, PredictionTruncationReason::array_unreadable,
                        owner, a_vtable, static_cast<std::int32_t>(a_graph_index), a_array_offset,
                        0, 0, 0, 0x10);
                    return;
                }
                std::int32_t const count =
                    prediction_read_at<std::int32_t>(a_owner, a_array_offset + sizeof(void*));
                if (count < 0)
                {
                    record_prediction_truncation(result, PredictionTruncationReason::array_unreadable,
                        owner, a_vtable, static_cast<std::int32_t>(a_graph_index), a_array_offset,
                        0, 0, 0, 0x10);
                    return;
                }
                update_prediction_array_max(result, a_kind, count, owner, a_vtable);
                if (count == 0) return;
                auto const* entries = prediction_read_at<void const* const*>(a_owner, a_array_offset);
                std::size_t const available = static_cast<std::size_t>(count);
                std::size_t const scan_count = (std::min)(available, PredictionTemplateMaxChildren);
                const bool over_limit = available > scan_count;
                if (over_limit)
                {
                    record_prediction_truncation(result, PredictionTruncationReason::array_over_limit,
                        owner, a_vtable, static_cast<std::int32_t>(a_graph_index), a_array_offset,
                        available, PredictionTemplateMaxChildren,
                        reinterpret_cast<std::uintptr_t>(entries),
                        scan_count * sizeof(void*));
                }
                if (scan_count > 0 &&
                    !readable_cache.readable(entries, scan_count * sizeof(void*)))
                {
                    if (!over_limit)
                    {
                        record_prediction_truncation(result, PredictionTruncationReason::array_unreadable,
                            owner, a_vtable, static_cast<std::int32_t>(a_graph_index), a_array_offset,
                            available, 0, reinterpret_cast<std::uintptr_t>(entries),
                            scan_count * sizeof(void*));
                    }
                    return;
                }
                for (std::size_t i = 0; i < scan_count; ++i)
                {
                    const auto slot =
                        reinterpret_cast<std::uintptr_t>(entries) + i * sizeof(void*);
                    if (!consume_edge(a_owner, a_vtable, a_graph_index, a_array_offset,
                            slot, sizeof(void*)))
                        return;
                    void const* const entry =
                        prediction_read_at<void const*>(entries, i * sizeof(void*));
                    if (!entry) continue;
                    if (a_entry_generator_offset == 0)
                    {
                        add_node(entry, a_graph_index);
                        continue;
                    }
                    const auto entry_owner = reinterpret_cast<std::uintptr_t>(entry);
                    const auto generator_field = reinterpret_cast<void const*>(
                        entry_owner + a_entry_generator_offset);
                    if (!readable_cache.readable(generator_field, sizeof(void*)))
                    {
                        record_prediction_truncation(result,
                            PredictionTruncationReason::entry_unreadable, entry_owner,
                            safe_vtable(entry), static_cast<std::int32_t>(a_graph_index),
                            a_entry_generator_offset, 0, 0, 0, sizeof(void*));
                        continue;
                    }
                    add_node(prediction_read_at<void const*>(entry, a_entry_generator_offset),
                        a_graph_index);
                }
            };

            add_graph(a_behavior);
            std::size_t next_node = 0;
            for (std::size_t graph_index = 0; graph_index < pending_graphs.size(); ++graph_index)
            {
                auto const* const graph = pending_graphs[graph_index];

                // Linked behaviour graphs are still valid 32696 inputs even when their
                // templates are absent from the main root tree. The pre-registered seed
                // set is the main graph's activeNodes table; every newly discovered graph
                // then contributes its own rootGenerator subtree.
                if (graph_index == 0)
                {
                    auto const* const active =
                        prediction_read_at<RE::NodeList const*>(graph, PredictionTemplateGraphActiveNodes_Offset);
                    if (!active)
                    {
                        record_prediction_truncation(result, PredictionTruncationReason::active_unreadable,
                            reinterpret_cast<std::uintptr_t>(graph), graph_type, 0,
                            PredictionTemplateGraphActiveNodes_Offset, 0, 0, 0, 0);
                    }
                    else if (!readable_cache.readable(active, sizeof(*active)))
                    {
                        record_prediction_truncation(result, PredictionTruncationReason::active_unreadable,
                            reinterpret_cast<std::uintptr_t>(graph), graph_type, 0,
                            PredictionTemplateGraphActiveNodes_Offset, 0, 0,
                            reinterpret_cast<std::uintptr_t>(active), sizeof(*active));
                    }
                    else
                    {
                        std::int32_t active_count = active->size();
                        if (active_count < 0)
                        {
                            record_prediction_truncation(result, PredictionTruncationReason::active_unreadable,
                                reinterpret_cast<std::uintptr_t>(graph), graph_type, 0,
                                PredictionTemplateGraphActiveNodes_Offset, 0, 0,
                                reinterpret_cast<std::uintptr_t>(active), sizeof(*active));
                        }
                        else
                        {
                            const std::size_t available = static_cast<std::size_t>(active_count);
                            const std::size_t scan_count =
                                (std::min)(available, a_active_node_limit);
                            auto const* const data = active->data();
                            const bool over_limit = available > scan_count;
                            if (over_limit)
                            {
                                record_prediction_truncation(result,
                                    PredictionTruncationReason::active_over_limit,
                                    reinterpret_cast<std::uintptr_t>(graph), graph_type, 0,
                                    PredictionTemplateGraphActiveNodes_Offset,
                                    available, a_active_node_limit,
                                    reinterpret_cast<std::uintptr_t>(data), 0);
                            }
                            if (scan_count > 0 &&
                                !readable_cache.readable(data,
                                    scan_count * sizeof(RE::hkbNodeInfo)))
                            {
                                if (!over_limit)
                                {
                                    record_prediction_truncation(result,
                                        PredictionTruncationReason::active_unreadable,
                                        reinterpret_cast<std::uintptr_t>(graph), graph_type, 0,
                                        PredictionTemplateGraphActiveNodes_Offset, available, 0,
                                        reinterpret_cast<std::uintptr_t>(data),
                                        scan_count * sizeof(RE::hkbNodeInfo));
                                }
                            }
                            else if (scan_count > 0)
                            {
                                for (std::size_t i = 0; i < scan_count; ++i)
                                    add_graph(data[i].behavior);
                            }
                        }
                    }
                }

                void const* const root =
                    prediction_read_at<void const*>(graph, PredictionTemplateGraphRoot_Offset);
                if (!root)
                {
                    record_prediction_truncation(result, PredictionTruncationReason::graph_root_missing,
                        reinterpret_cast<std::uintptr_t>(graph), graph_type,
                        static_cast<std::int32_t>(graph_index),
                        PredictionTemplateGraphRoot_Offset, 0, 0, 0, 0);
                }
                else
                {
                    add_node(root, graph_index);
                }
                while (next_node < pending_nodes.size())
                {
                    void const* const node = pending_nodes[next_node++];
                    const std::uintptr_t vtable =
                        prediction_read_at<std::uintptr_t>(node, 0);
                    const auto kind = prediction_template_generator(vtable);
                    if (kind == PredictionTemplateGenerator::e_opaque)
                    {
                        ++result.other_nodes;
                        const auto found = std::ranges::find_if(result.other_vtables,
                            [vtable](PredictionOtherVtable const& a_entry) {
                                return a_entry.vtable == vtable;
                            });
                        if (found != result.other_vtables.end())
                            ++found->count;
                        else if (result.other_vtables.size() <
                            PredictionTemplateMaxLoggedOtherVtables)
                            result.other_vtables.push_back(PredictionOtherVtable{ vtable, 1 });
                        else
                            result.other_vtables_truncated = true;
                        continue;
                    }
                    if (kind == PredictionTemplateGenerator::e_clip) continue;
                    if (kind == PredictionTemplateGenerator::e_modifier)
                    {
                        const auto field = reinterpret_cast<void const*>(
                            reinterpret_cast<std::uintptr_t>(node) +
                            PredictionTemplateModifierChild_Offset);
                        if (!consume_edge(node, vtable, graph_index,
                                PredictionTemplateModifierChild_Offset, 0, sizeof(void*)))
                            continue;
                        if (!readable_cache.readable(field, sizeof(void*)))
                        {
                            record_prediction_truncation(result,
                                PredictionTruncationReason::child_unreadable,
                                reinterpret_cast<std::uintptr_t>(node), vtable,
                                static_cast<std::int32_t>(graph_index),
                                PredictionTemplateModifierChild_Offset, 0, 0, 0, sizeof(void*));
                            continue;
                        }
                        void const* const child = prediction_read_at<void const*>(
                            node, PredictionTemplateModifierChild_Offset);
                        if (child) add_node(child, graph_index);
                        continue;
                    }
                    if (kind == PredictionTemplateGenerator::e_behavior_reference)
                    {
                        const auto field = reinterpret_cast<void const*>(
                            reinterpret_cast<std::uintptr_t>(node) +
                            PredictionTemplateBehaviorReference_Offset);
                        if (!consume_edge(node, vtable, graph_index,
                                PredictionTemplateBehaviorReference_Offset, 0, sizeof(void*)))
                            continue;
                        if (!readable_cache.readable(field, sizeof(void*)))
                        {
                            record_prediction_truncation(result,
                                PredictionTruncationReason::child_unreadable,
                                reinterpret_cast<std::uintptr_t>(node), vtable,
                                static_cast<std::int32_t>(graph_index),
                                PredictionTemplateBehaviorReference_Offset, 0, 0, 0, sizeof(void*));
                            continue;
                        }
                        void const* const referenced =
                            prediction_read_at<void const*>(node, PredictionTemplateBehaviorReference_Offset);
                        if (!referenced)
                        {
                            record_prediction_truncation(result,
                                PredictionTruncationReason::behavior_reference_null,
                                reinterpret_cast<std::uintptr_t>(node), vtable,
                                static_cast<std::int32_t>(graph_index),
                                PredictionTemplateBehaviorReference_Offset, 0, 0, 0, sizeof(void*));
                        }
                        else
                            add_graph(referenced);
                        continue;
                    }
                    if (kind == PredictionTemplateGenerator::e_state_machine)
                    {
                        ++result.state_machines;
                        const auto random_field = reinterpret_cast<void const*>(
                            reinterpret_cast<std::uintptr_t>(node) + 0x70);
                        if (!readable_cache.readable(random_field, sizeof(std::int32_t)))
                        {
                            record_prediction_truncation(result,
                                PredictionTruncationReason::array_unreadable,
                                reinterpret_cast<std::uintptr_t>(node), vtable,
                                static_cast<std::int32_t>(graph_index), 0x70, 0, 0, 0,
                                sizeof(std::int32_t));
                            continue;
                        }
                        auto const* const machine = static_cast<RE::hkbStateMachine const*>(node);
                        const std::int32_t random_event = machine->randomTransitionEventID;
                        if (random_event >= 0)
                        {
                            const auto inserted = observed_event_ids.insert(random_event).second;
                            if (inserted && observed_event_ids.size() >
                                    PredictionTemplateMaxLoggedEventIDs)
                            {
                                result.random_event_ids_truncated = true;
                                observed_event_ids.erase(--observed_event_ids.end());
                            }
                        }
                        if (random_event == a_event_id)
                        {
                            ++result.random_event_matches;
                            if (!result.first_match)
                                result.first_match = reinterpret_cast<std::uintptr_t>(node);
                        }
                        walk_pointer_array(node, vtable, graph_index,
                            PredictionTemplateStateMachineStates_Offset,
                            PredictionTemplateStateInfoGenerator_Offset, PredictionArrayKind::state);
                        continue;
                    }
                    if (kind == PredictionTemplateGenerator::e_manual_selector)
                    {
                        walk_pointer_array(node, vtable, graph_index,
                            PredictionTemplateManualSelectorGenerators_Offset, 0,
                            PredictionArrayKind::manual);
                        continue;
                    }
                    if (kind == PredictionTemplateGenerator::e_blender)
                    {
                        walk_pointer_array(node, vtable, graph_index,
                            PredictionTemplateBlenderChildren_Offset,
                            PredictionTemplateBlenderChildGenerator_Offset,
                            PredictionArrayKind::blender);
                        continue;
                    }
                    if (kind == PredictionTemplateGenerator::e_bscyclic)
                    {
                        ++result.bscyclic;
                        if (!readable_cache.readable(node,
                                sizeof(RE::BSCyclicBlendTransitionGenerator)))
                        {
                            record_prediction_truncation(result,
                                PredictionTruncationReason::child_unreadable,
                                reinterpret_cast<std::uintptr_t>(node), vtable,
                                static_cast<std::int32_t>(graph_index), 0, 0, 0, 0,
                                sizeof(RE::BSCyclicBlendTransitionGenerator));
                            continue;
                        }

                        void const* const stable_generator = prediction_read_at<void const*>(
                            node, PredictionTemplateCyclicGenerator_Offset);
                        if (stable_generator)
                        {
                            if (consume_edge(node, vtable, graph_index,
                                    PredictionTemplateCyclicGenerator_Offset,
                                    reinterpret_cast<std::uintptr_t>(stable_generator), sizeof(void*)))
                            {
                                if (!readable_cache.readable(stable_generator, sizeof(std::uintptr_t)))
                                {
                                    record_prediction_truncation(result,
                                        PredictionTruncationReason::child_unreadable,
                                        reinterpret_cast<std::uintptr_t>(node), vtable,
                                        static_cast<std::int32_t>(graph_index),
                                        PredictionTemplateCyclicGenerator_Offset, 0, 0,
                                        reinterpret_cast<std::uintptr_t>(stable_generator),
                                        sizeof(std::uintptr_t));
                                }
                                else if (add_node(stable_generator, graph_index))
                                {
                                    ++result.bscyclic_stable_edges;
                                }
                            }
                        }

                        void const* const cloned = prediction_read_at<void const*>(
                            node, PredictionTemplateCyclicCloned_Offset);
                        if (cloned)
                        {
                            ++result.bscyclic_cloned_present;
                            if (readable_cache.readable(cloned, sizeof(std::uintptr_t)) &&
                                prediction_read_at<std::uintptr_t>(cloned, 0) != 0)
                                ++result.bscyclic_cloned_valid;
                        }

                        void const* const effect = prediction_read_at<void const*>(
                            node, PredictionTemplateCyclicEffect_Offset);
                        if (effect)
                        {
                            ++result.bscyclic_effect_present;
                            if (readable_cache.readable(effect, sizeof(std::uintptr_t)) &&
                                prediction_read_at<std::uintptr_t>(effect, 0) ==
                                    RE::VTABLE_hkbBlendingTransitionEffect[0].address())
                                ++result.bscyclic_effect_valid;
                        }
                    }
                }
            }

            result.graphs = pending_graphs.size();
            result.behavior_graphs = pending_graphs;
            result.visited = seen_nodes.size();
            result.truncated = result.truncation_total > 0;
            result.random_event_ids.assign(observed_event_ids.begin(), observed_event_ids.end());
            std::ranges::sort(result.other_vtables,
                [](PredictionOtherVtable const& a_lhs, PredictionOtherVtable const& a_rhs) {
                    return a_lhs.vtable < a_rhs.vtable;
                });
            return result;
        }

        struct PredictionGraphPrng
        {
            std::uintptr_t graph = 0;
            std::uint32_t state = 0;
            bool readable = false;
        };

        struct PredictionCallState
        {
            bool graph_active = false;
            std::uintptr_t active_nodes_data = 0;
            std::int32_t active_nodes_size = 0;
            bool prng_readable = false;
            std::vector<PredictionGraphPrng> prngs;
            std::vector<PredictionStateMachine> state_machines;
            bool state_machine_inactive = false;
            bool random_transition_event = false;
            std::size_t random_transition_event_matches = 0;
            bool bindings_readable = false;
            std::vector<std::uint16_t> bindings;
            bool variable_words_readable = false;
            std::vector<std::int32_t> variable_words;
            // C-3B-SIGNOFF v1 (section 3.3): observation-only fields; deliberately NOT part
            // of same_prediction_state / prediction_state_diff circuit-breaker semantics.
            bool queue_head32_readable = false;
            std::uint64_t queue_head32_hash = 0;
            bool active_node_ids_readable = false;
            std::uint64_t active_node_ids_hash = 0;
            bool active_oar_readable = false;
            std::uint64_t active_oar_hash = 0;
        };

        bool same_prediction_state(PredictionCallState const& a_lhs, PredictionCallState const& a_rhs)
        {
            if (a_lhs.graph_active != a_rhs.graph_active ||
                a_lhs.active_nodes_data != a_rhs.active_nodes_data ||
                a_lhs.active_nodes_size != a_rhs.active_nodes_size ||
                a_lhs.prng_readable != a_rhs.prng_readable ||
                a_lhs.prngs.size() != a_rhs.prngs.size() ||
                a_lhs.state_machines.size() != a_rhs.state_machines.size() ||
                a_lhs.bindings_readable != a_rhs.bindings_readable ||
                a_lhs.bindings != a_rhs.bindings ||
                a_lhs.variable_words_readable != a_rhs.variable_words_readable ||
                a_lhs.variable_words != a_rhs.variable_words)
                return false;
            for (std::size_t i = 0; i < a_lhs.prngs.size(); ++i)
            {
                auto const& left = a_lhs.prngs[i];
                auto const& right = a_rhs.prngs[i];
                if (left.graph != right.graph || left.state != right.state ||
                    left.readable != right.readable)
                    return false;
            }
            for (std::size_t i = 0; i < a_lhs.state_machines.size(); ++i)
            {
                auto const& left = a_lhs.state_machines[i];
                auto const& right = a_rhs.state_machines[i];
                if (left.node != right.node || left.current_state_id != right.current_state_id ||
                    left.next_start_state_override != right.next_start_state_override ||
                    left.random_transition_event_id != right.random_transition_event_id ||
                    left.is_active != right.is_active)
                    return false;
            }
            return true;
        }

        std::string prediction_state_diff(PredictionCallState const& a_lhs, PredictionCallState const& a_rhs)
        {
            if (same_prediction_state(a_lhs, a_rhs)) return "none";
            std::string changed;
            const auto add = [&changed](std::string_view a_name) {
                if (!changed.empty()) changed += ',';
                changed += a_name;
            };
            if (a_lhs.graph_active != a_rhs.graph_active) add("graph-active");
            if (a_lhs.active_nodes_data != a_rhs.active_nodes_data ||
                a_lhs.active_nodes_size != a_rhs.active_nodes_size) add("active-nodes");
            bool prng_changed = a_lhs.prng_readable != a_rhs.prng_readable ||
                a_lhs.prngs.size() != a_rhs.prngs.size();
            if (!prng_changed)
            {
                for (std::size_t i = 0; i < a_lhs.prngs.size(); ++i)
                {
                    auto const& left = a_lhs.prngs[i];
                    auto const& right = a_rhs.prngs[i];
                    if (left.graph != right.graph || left.state != right.state ||
                        left.readable != right.readable)
                    {
                        prng_changed = true;
                        break;
                    }
                }
            }
            if (prng_changed) add("prng");
            if (a_lhs.state_machines.size() != a_rhs.state_machines.size()) add("state-machine-count");
            else
            {
                for (std::size_t i = 0; i < a_lhs.state_machines.size(); ++i)
                {
                    auto const& left = a_lhs.state_machines[i];
                    auto const& right = a_rhs.state_machines[i];
                    if (left.node != right.node || left.current_state_id != right.current_state_id ||
                        left.next_start_state_override != right.next_start_state_override ||
                        left.random_transition_event_id != right.random_transition_event_id ||
                        left.is_active != right.is_active)
                    {
                        add("state-machine");
                        break;
                    }
                }
            }
            if (a_lhs.bindings_readable != a_rhs.bindings_readable || a_lhs.bindings != a_rhs.bindings)
                add("bindings");
            if (a_lhs.variable_words_readable != a_rhs.variable_words_readable ||
                a_lhs.variable_words != a_rhs.variable_words)
                add("variable-words");
            return changed;
        }

        // Read-only snapshot of the fields the audited write points could touch. The
        // activeNodes scan uses the legacy 256-node or generic 4096-node bound and only reads
        // hkbStateMachine clones; v244 additionally snapshots every scanned graph's PRNG word.
        PredictionCallState capture_prediction_call_state(RE::BSAnimationGraphManager const* a_manager,
            PredictionSnapshot const& a_snapshot, std::int32_t a_event_id,
            std::vector<RE::hkbBehaviorGraph const*> const& a_scanned_graphs,
            PredictionObservationLimits a_limits)
        {
            PredictionCallState result;
            auto const* graph = a_manager->graphs[a_snapshot.index].get();
            auto const* behavior =
                graph && readable(graph, sizeof(*graph))
                    ? graph->characterInstance.behaviorGraph.get()
                    : nullptr;
            if (behavior && readable(behavior, sizeof(*behavior)))
                result.graph_active = behavior->isActive;

            const auto capture_prng = [&](RE::hkbBehaviorGraph const* a_graph) {
                if (!a_graph) return;
                const auto identity = reinterpret_cast<std::uintptr_t>(a_graph);
                if (std::ranges::any_of(result.prngs,
                        [identity](PredictionGraphPrng const& a_item) { return a_item.graph == identity; }))
                    return;
                PredictionGraphPrng entry;
                entry.graph = identity;
                if (readable(a_graph, sizeof(RE::hkbBehaviorGraph)))
                {
                    void const* const prng = reinterpret_cast<void const*>(
                        prediction_read_at<std::uintptr_t>(a_graph, 0x78));
                    if (prng && readable(prng, 8))
                    {
                        entry.state = prediction_read_at<std::uint32_t>(prng, 4);
                        entry.readable = true;
                    }
                }
                result.prngs.push_back(entry);
            };
            capture_prng(behavior);
            for (auto const* scanned : a_scanned_graphs)
                capture_prng(scanned);
            result.prng_readable = !result.prngs.empty();
            for (auto const& entry : result.prngs)
                result.prng_readable = result.prng_readable && entry.readable;

            if (!behavior || !readable(behavior, sizeof(*behavior))) return result;
            auto const* nodes = behavior->activeNodes;
            if (!readable(nodes, sizeof(*nodes))) return result;
            result.active_nodes_data = reinterpret_cast<std::uintptr_t>(nodes->data());
            result.active_nodes_size = static_cast<std::int32_t>(nodes->size());
            const auto size = nodes->size();
            if (size <= 0 || static_cast<std::size_t>(size) > a_limits.active_nodes) return result;
            if (!readable(nodes->data(), static_cast<std::size_t>(size) * sizeof(RE::hkbNodeInfo)))
                return result;
            result.active_node_ids_readable = true;
            result.active_oar_readable = true;
            const auto state_machine_type = RE::VTABLE_hkbStateMachine[0].address();
            for (std::int32_t i = 0; i < size; ++i)
            {
                auto const* node = nodes->data()[i].nodeClone;
                if (!node || !readable(node, sizeof(void*))) continue;
                if (first_qword(node) != state_machine_type) continue;
                if (!readable(node, sizeof(RE::hkbStateMachine))) continue;
                auto const* machine = static_cast<RE::hkbStateMachine const*>(node);
                PredictionStateMachine entry;
                entry.node = reinterpret_cast<std::uintptr_t>(node);
                entry.current_state_id = machine->currentStateID;
                entry.next_start_state_override = machine->nextStartStateIndexOverride;
                entry.random_transition_event_id = machine->randomTransitionEventID;
                entry.is_active = machine->isActive ? 1 : 0;
                if (!machine->isActive) result.state_machine_inactive = true;
                if (machine->randomTransitionEventID == a_event_id)
                {
                    result.random_transition_event = true;
                    ++result.random_transition_event_matches;
                }
                result.state_machines.push_back(entry);
            }

            PredictionSnapshot binding_snapshot;
            snapshot_bindings(nodes, binding_snapshot, a_limits);
            result.bindings_readable = !binding_snapshot.partial;
            result.bindings = std::move(binding_snapshot.bindings);

            if (behavior->variableValueSet)
            {
                using WordArray = RE::hkArray<RE::hkbVariableValue>;
                auto const& words = *reinterpret_cast<WordArray const*>(
                    reinterpret_cast<std::byte const*>(behavior->variableValueSet.get()) + 0x10);
                if (words.size() >= 0 && words.size() <= 0x8000 &&
                    (words.size() == 0 || readable(words.data(),
                        static_cast<std::size_t>(words.size()) * sizeof(RE::hkbVariableValue))))
                {
                    result.variable_words_readable = true;
                    result.variable_words.reserve(static_cast<std::size_t>(words.size()));
                    for (std::int32_t w = 0; w < words.size(); ++w)
                        result.variable_words.push_back(words.data()[w].i);
                }
            }

            // Observation-only read-only hashes (contract section 3.2 item 1 and section 3.3).
            auto hash_bytes = [](void const* a_data, std::size_t a_size, std::uint64_t a_hash) noexcept {
                auto const* bytes = static_cast<unsigned char const*>(a_data);
                for (std::size_t b = 0; b < a_size; ++b)
                    a_hash = (a_hash ^ bytes[b]) * 1099511628211ull;
                return a_hash;
            };
            auto hash_value = [&hash_bytes](auto const& a_value, std::uint64_t a_hash) noexcept {
                return hash_bytes(&a_value, sizeof(a_value), a_hash);
            };
            auto hash_string = [&hash_bytes, &hash_value](std::string_view a_text, std::uint64_t a_hash) noexcept {
                const std::uint64_t length = static_cast<std::uint64_t>(a_text.size());
                a_hash = hash_value(length, a_hash);
                return hash_bytes(a_text.data(), a_text.size(), a_hash);
            };

            // Same source as SourceControl::source_snapshot: graph->characterInstance.eventQueue.get().
            void const* const queue = graph->characterInstance.eventQueue.get();
            if (queue && readable(queue, 32))
            {
                std::array<unsigned char, 32> head{};
                std::memcpy(head.data(), queue, head.size());
                result.queue_head32_hash = hash_bytes(head.data(), head.size(), 14695981039346656037ull);
                result.queue_head32_readable = true;
            }

            constexpr std::uint64_t unreadable_node_marker = 0xdeadbeefcafebabeull;
            std::uint64_t ids_hash = 14695981039346656037ull;
            for (std::int32_t i = 0; i < size; ++i)
            {
                auto const* node = nodes->data()[i].nodeClone;
                const std::uintptr_t slot = static_cast<std::uintptr_t>(i);
                const std::uintptr_t node_address = reinterpret_cast<std::uintptr_t>(node);
                ids_hash = hash_value(slot, ids_hash);
                ids_hash = hash_value(node_address, ids_hash);
                if (!node || !readable(node, 0x44))
                {
                    result.active_node_ids_readable = false;
                    ids_hash = hash_value(unreadable_node_marker, ids_hash);
                }
                else
                {
                    std::uint16_t node_id = 0;
                    std::memcpy(&node_id, reinterpret_cast<std::byte const*>(node) + 0x40, sizeof(node_id));
                    ids_hash = hash_value(node_id, ids_hash);
                }
            }
            result.active_node_ids_hash = ids_hash;

            const auto clip_type = RE::VTABLE_hkbClipGenerator[0].address();
            std::size_t clip_count = 0;
            std::uint64_t oar_hash = 14695981039346656037ull;
            for (std::int32_t i = 0; i < size && clip_count < a_limits.oar_clips; ++i)
            {
                auto const* node = nodes->data()[i].nodeClone;
                if (!node || !readable(node, sizeof(void*))) continue;
                if (first_qword(node) != clip_type) continue;
                if (!readable(node, sizeof(RE::hkbClipGenerator)))
                {
                    result.active_oar_readable = false;
                    continue;
                }
                auto const* clip = static_cast<RE::hkbClipGenerator const*>(node);
                const auto info = oar::current_clip_replacement(clip);
                const std::uint16_t binding_index = clip->animationBindingIndex;
                oar_hash = hash_value(binding_index, oar_hash);
                oar_hash = hash_string(info.path, oar_hash);
                oar_hash = hash_string("|", oar_hash);
                oar_hash = hash_string(info.variant, oar_hash);
                ++clip_count;
            }
            oar_hash = hash_value(static_cast<std::uint64_t>(clip_count), oar_hash);
            result.active_oar_hash = oar_hash;
            return result;
        }

        void log_prediction_refused(NativeQueryProbeContext const& context,
            RE::BSFixedString const* event, std::int32_t a_event_id, std::string_view a_reason,
            std::string_view a_query_event = {}, std::int32_t a_query_event_id = -1,
            std::string_view a_query_source = "none", int a_trial = 0, int a_trials = 0)
        {
            if (a_trials > 0)
            {
                logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} phase=refused "
                    "scope=real-actor mode=private-shell event='{}' panel-event='{}' event-id={} reason={} "
                    "prediction-called=false query-event='{}' query-event-id={} query-source={} trial={} trials={}",
                    context.actor_id, context.request, context.source_generation, event ? event->c_str() : "",
                    context.panel_event, a_event_id, a_reason, a_query_event, a_query_event_id, a_query_source,
                    a_trial, a_trials);
                return;
            }
            logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} phase=refused "
                "scope=real-actor mode=private-shell event='{}' panel-event='{}' event-id={} reason={} "
                "prediction-called=false query-event='{}' query-event-id={} query-source={}",
                context.actor_id, context.request, context.source_generation, event ? event->c_str() : "",
                context.panel_event, a_event_id, a_reason, a_query_event, a_query_event_id, a_query_source);
        }

        std::atomic<bool> s_private_circuit_open{ false };

        std::string safe_token(std::string_view a_text)
        {
            std::string out;
            out.reserve(a_text.size());
            for (unsigned char ch : a_text)
            {
                if (out.size() >= 160) break;
                out += (ch >= 0x20 && ch < 0x7F && ch != '\'' && ch != ' ') ? static_cast<char>(ch) : '_';
            }
            return out.empty() ? "empty" : out;
        }

        void log_prediction_scan(NativeQueryProbeContext const& context,
            RE::BSFixedString const* event, std::int32_t event_id,
            std::string_view query_event, std::int32_t query_event_id,
            std::string_view query_source, std::size_t active_machine_count,
            std::size_t active_event_matches, PredictionTemplateScan const& template_scan,
            std::uint64_t scan_us, std::string const& admission_blockers,
            char const* virtual_context)
        {
            std::string random_event_ids;
            for (std::size_t i = 0; i < template_scan.random_event_ids.size(); ++i)
            {
                if (i) random_event_ids += ',';
                random_event_ids += fmt::format("{}", template_scan.random_event_ids[i]);
            }
            std::string other_vtables;
            for (std::size_t i = 0; i < template_scan.other_vtables.size(); ++i)
            {
                if (i) other_vtables += ',';
                other_vtables += fmt::format("0x{:x}:{}",
                    template_scan.other_vtables[i].vtable,
                    template_scan.other_vtables[i].count);
            }
            std::string truncation_counts = "none";
            if (template_scan.truncation_total > 0)
            {
                truncation_counts = "[";
                for (std::size_t i = 0; i < PredictionTruncationReasonCount; ++i)
                {
                    if (template_scan.truncation_counts[i] == 0) continue;
                    if (truncation_counts.size() > 1) truncation_counts += ',';
                    truncation_counts += fmt::format("{}:{}",
                        PredictionTruncationReasonNames[i], template_scan.truncation_counts[i]);
                }
                truncation_counts += ']';
            }
            const auto& first_truncation = template_scan.first_truncation;
            const std::string first_reason =
                template_scan.truncation_total > 0
                    ? std::string(PredictionTruncationReasonNames[
                          static_cast<std::size_t>(first_truncation.reason)])
                    : "none";
            const auto& state_max = template_scan.array_max[
                static_cast<std::size_t>(PredictionArrayKind::state)];
            const auto& manual_max = template_scan.array_max[
                static_cast<std::size_t>(PredictionArrayKind::manual)];
            const auto& blender_max = template_scan.array_max[
                static_cast<std::size_t>(PredictionArrayKind::blender)];
            const std::string array_max = fmt::format(
                "[state:{}@0x{:x}/0x{:x},manual:{}@0x{:x}/0x{:x},blender:{}@0x{:x}/0x{:x}]",
                state_max.count, state_max.owner, state_max.vtable,
                manual_max.count, manual_max.owner, manual_max.vtable,
                blender_max.count, blender_max.owner, blender_max.vtable);
            const std::string blockers_log =
                admission_blockers == "none" ? admission_blockers : "[" + admission_blockers + "]";
            logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} "
                "phase=scan scope=real-actor scan-only=false mode=private-shell event='{}' panel-event='{}' event-id={} "
                "query-event='{}' query-event-id={} query-source={} "
                "active-machines={} "
                "active-event-matches={} template-graphs={} template-visited={} template-edges={} "
                "template-state-machines={} template-event-matches={} template-first-match=0x{:x} "
                "template-truncated={} template-other={} template-other-vtables=[{}] "
                "template-other-vtables-truncated={} template-event-ids=[{}] "
                "template-event-ids-truncated={} scan-us={} template-truncation-total={} "
                "template-truncation-counts={} template-first-truncation-reason={} "
                "template-first-truncation-owner=0x{:x} template-first-truncation-vtable=0x{:x} "
                "template-first-truncation-graph-index={} template-first-truncation-offset=0x{:x} "
                "template-first-truncation-actual={} template-first-truncation-limit={} "
                "template-first-truncation-pointer=0x{:x} template-first-truncation-bytes={} "
                "template-array-max={} template-bscyclic={} template-bscyclic-stable-edges={} "
                "template-bscyclic-cloned={}/{} template-bscyclic-effect={}/{} "
                "admission-blockers={} virtual-context={}",
                context.actor_id, context.request, context.source_generation, event ? event->c_str() : "",
                context.panel_event, event_id, query_event, query_event_id, query_source,
                active_machine_count,
                active_event_matches,
                template_scan.graphs, template_scan.visited, template_scan.edges,
                template_scan.state_machines, template_scan.random_event_matches,
                template_scan.first_match, template_scan.truncated, template_scan.other_nodes,
                other_vtables, template_scan.other_vtables_truncated,
                random_event_ids, template_scan.random_event_ids_truncated, scan_us,
                template_scan.truncation_total, truncation_counts, first_reason,
                first_truncation.owner, first_truncation.vtable,
                first_truncation.graph_index, first_truncation.offset,
                first_truncation.actual, first_truncation.limit,
                first_truncation.pointer, first_truncation.bytes, array_max,
                template_scan.bscyclic, template_scan.bscyclic_stable_edges,
                template_scan.bscyclic_cloned_present, template_scan.bscyclic_cloned_valid,
                template_scan.bscyclic_effect_present, template_scan.bscyclic_effect_valid,
                blockers_log, virtual_context);
        }

        void probe_prediction_call_generic(NativeQueryProbeContext const& context, RE::Actor& source,
            RE::BSAnimationGraphManager* a_manager, PredictionSnapshot a_snapshot)
        {
            bg::GenericContextSnapshot frozen;
            (void)bg::copy_frozen_pre_action_snapshot(frozen);
            void const* behavior_identity = nullptr;
            if (context.graph && readable(context.graph, sizeof(*context.graph)))
                behavior_identity = context.graph->characterInstance.behaviorGraph.get();
            RE::UI* const ui = RE::UI::GetSingleton();
            const auto admission = bg::admit_pre_action_snapshot(
                frozen, std::chrono::steady_clock::now(), ui && ui->GameIsPaused(),
                context.actor_id, context.graph, behavior_identity, source.Get3D(false));
            if (!admission.ok)
            {
                logger::info("GENERIC CONTEXT NOTE actor={:08x} request={} phase=context-refused "
                    "reason={} age-ms={} epoch={}",
                    context.actor_id, context.request, admission.reason, admission.age_ms,
                    frozen.pause_epoch);
                log_prediction_refused(context, nullptr, -1, admission.reason);
                return;
            }
            const long long admitted_age_ms = admission.age_ms;

            RE::TESForm const* const right = source.GetEquippedObject(false);
            RE::TESForm const* const left = source.GetEquippedObject(true);
            const std::array<std::uint32_t, 2> current_forms{
                right ? right->GetFormID() : 0u,
                left ? left->GetFormID() : 0u,
            };
            const std::optional<std::uint32_t> intent_dobj =
                bg::infer_intent_dobj(frozen.hands_form, current_forms, frozen.covered_forms);
            if (frozen.hands_form[0] != 0 && frozen.hands_form[0] == frozen.hands_form[1])
                logger::info("GENERIC INTENT actor={:08x} request={} epoch={} pre=({:08x},{:08x}) "
                    "covered=({:08x},{:08x}) current=({:08x},{:08x}) dobj={}",
                    context.actor_id, context.request, frozen.pause_epoch,
                    frozen.hands_form[0], frozen.hands_form[1], frozen.covered_forms[0], frozen.covered_forms[1],
                    current_forms[0], current_forms[1], intent_dobj.value_or(0));
            RE::BSFixedString resolved_event;
            bool intent_resolved = false;
            std::string_view intent_refusal = "ok";
            if (!intent_dobj)
            {
                intent_refusal = "generic-intent-ambiguous";
            }
            else
            {
                std::int32_t dobj_id = static_cast<std::int32_t>(*intent_dobj);
                intent_resolved =
                    resolve_event(&source, &dobj_id, &resolved_event) && !resolved_event.empty();
                if (!intent_resolved)
                    intent_refusal = "generic-intent-unmapped";
            }

            auto& snapshot = a_snapshot;
            std::string query_event;
            std::string query_source = "intent-default-object";
            std::int32_t query_event_id = -1;
            std::size_t active_machine_count = 0;
            std::size_t active_event_matches = 0;
            PredictionTemplateScan template_scan;
            bool template_scan_ran = false;
            std::uint64_t scan_us = 0;
            std::string admission_blockers = "none";
            bool admission_ok = false;
            bool structural_gate_ok = false;
            std::string_view refusal = "ok";
            PredictionCallState before;
            RE::BSTSmartPointer<RE::BShkbAnimationGraph> graph_ptr;
            auto& runtime = a_manager->GetRuntimeData();

            {
                const RE::BSSpinLockGuard guard(runtime.updateLock);
                fill_prediction_gate(context, source,
                    intent_resolved ? &resolved_event : nullptr, a_manager, snapshot,
                    PredictionGenericObservationLimits);
                auto structural_gate = snapshot.gate;
                structural_gate.event_resolved = true;
                structural_gate.event_id = 0;
                structural_gate_ok = nq::prediction_gate_reason(structural_gate) == "ok";
                if (!structural_gate_ok)
                {
                    refusal = nq::prediction_gate_reason(snapshot.gate);
                }
                else
                {
                    graph_ptr = a_manager->graphs[snapshot.index];
                    if (!graph_ptr)
                    {
                        refusal = "graph-mismatch";
                    }
                    else
                    {
                        if (intent_resolved)
                        {
                            if (snapshot.gate.event_resolved && snapshot.gate.event_id &&
                                *snapshot.gate.event_id >= 0)
                            {
                                query_event.assign(resolved_event.c_str());
                                query_event_id = *snapshot.gate.event_id;
                            }
                            else
                            {
                                intent_refusal = "generic-intent-unmapped";
                            }
                        }

                        auto const* graph = graph_ptr.get();
                        RE::hkbBehaviorGraph* behavior = nullptr;
                        if (graph && readable(graph, sizeof(*graph)))
                            behavior = graph->characterInstance.behaviorGraph.get();
                        LARGE_INTEGER scan_frequency{}, scan_start{}, scan_stop{};
                        QueryPerformanceFrequency(&scan_frequency);
                        QueryPerformanceCounter(&scan_start);
                        template_scan = scan_prediction_templates(behavior, query_event_id,
                            PredictionGenericMaxActiveNodes);
                        QueryPerformanceCounter(&scan_stop);
                        scan_us = scan_frequency.QuadPart > 0
                            ? static_cast<std::uint64_t>(
                                  (scan_stop.QuadPart - scan_start.QuadPart) * 1000000 /
                                  scan_frequency.QuadPart)
                            : 0;
                        template_scan_ran = true;

                        before = capture_prediction_call_state(
                            a_manager, snapshot, query_event_id, template_scan.behavior_graphs,
                            PredictionGenericObservationLimits);
                        active_machine_count = before.state_machines.size();
                        active_event_matches = before.random_transition_event_matches;

                        const auto private_admission = nq::admit_private_prediction(
                            s_private_circuit_open.load(std::memory_order_relaxed),
                            snapshot.partial, before.prng_readable);
                        admission_ok = private_admission.admitted;
                        refusal = private_admission.reason;
                        admission_blockers.clear();
                        const auto add_blocker = [&](std::string_view a_name) {
                            if (!admission_blockers.empty())
                                admission_blockers += ',';
                            admission_blockers += a_name;
                        };
                        if (s_private_circuit_open.load(std::memory_order_relaxed))
                            add_blocker("circuit-open");
                        if (snapshot.partial)
                            add_blocker("baseline-partial");
                        if (!before.prng_readable)
                            add_blocker("prng-unreadable");
                        if (admission_blockers.empty())
                            admission_blockers = "none";
                        if (private_admission.admitted && intent_refusal != "ok")
                        {
                            admission_ok = false;
                            refusal = intent_refusal;
                        }
                        else if (private_admission.admitted && query_event.empty())
                        {
                            admission_ok = false;
                            refusal = "generic-intent-unmapped";
                        }
                    }
                }
            }

            RE::BSFixedString const* const event_ptr =
                intent_resolved ? &resolved_event : nullptr;
            log_prediction_gate(context, event_ptr, snapshot);
            if (!structural_gate_ok || !graph_ptr)
            {
                log_prediction_refused(context, event_ptr, -1, refusal,
                    query_event, query_event_id, query_source);
                return;
            }

            if (!admission_ok)
            {
                if (template_scan_ran)
                {
                    log_prediction_scan(context, event_ptr, query_event_id, query_event,
                        query_event_id, query_source, active_machine_count,
                        active_event_matches, template_scan, scan_us, admission_blockers,
                        "generic-snapshot");
                }
                log_prediction_refused(context, event_ptr, -1, refusal,
                    query_event, query_event_id, query_source);
                return;
            }

            if (!bg::try_consume_pause_epoch(frozen.pause_epoch))
            {
                logger::info("GENERIC CONTEXT NOTE actor={:08x} request={} source-generation={} "
                    "phase=subsequent-in-pause epoch={} pre-hands=({:08x},{:08x})",
                    context.actor_id, context.request, context.source_generation,
                    frozen.pause_epoch, frozen.hands_form[0], frozen.hands_form[1]);
                return;
            }

            if (template_scan_ran)
            {
                log_prediction_scan(context, event_ptr, query_event_id, query_event,
                    query_event_id, query_source, active_machine_count, active_event_matches,
                    template_scan, scan_us, admission_blockers, "generic-snapshot");
            }

            const int trials =
                nq::normalize_prediction_trials(animation::native_query_prediction_trials());
            logger::info("SIGNOFF WINDOW N0 actor={:08x} request={} source-generation={} trials={} "
                "query-event='{}' query-source={} phase=n0-baseline words-count={} "
                "queue-head32-readable={} queue-head32=0x{:016x} active-nodes-count={} "
                "active-bindings-count={} context-mode=generic-snapshot cache-epoch={} cache-age-ms={}",
                context.actor_id, context.request, context.source_generation, trials,
                query_event, query_source, before.variable_words.size(),
                before.queue_head32_readable ? "true" : "false", before.queue_head32_hash,
                before.active_nodes_size, before.bindings.size(), frozen.pause_epoch,
                admitted_age_ms);

            for (int trial = 1; trial <= trials; ++trial)
            {
                bg::GenericContextSnapshot gen_ctx = frozen;
                gen_ctx.log_trial = trial;
                gen_ctx.log_trials = trials;
                namespace pcp = behavior_graph::panel_clip_projection;
                pcp::PrivateShellPrediction pred = pcp::predict_on_private_shell(
                    *graph_ptr, query_event, query_event_id, context.actor_id, context.request,
                    -1, -1, frozen.hands_form, &gen_ctx);

                PredictionCallState after;
                {
                    const RE::BSSpinLockGuard guard(runtime.updateLock);
                    after = capture_prediction_call_state(
                        a_manager, snapshot, query_event_id, template_scan.behavior_graphs,
                        PredictionGenericObservationLimits);
                }

                if (!pred.called)
                {
                    if (template_scan_ran && !same_prediction_state(before, after))
                    {
                        s_private_circuit_open.store(true, std::memory_order_relaxed);
                        logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} "
                            "phase=circuit-open scope=real-actor reason=world-snapshot-changed-during-prepare changed={}",
                            context.actor_id, context.request, context.source_generation,
                            prediction_state_diff(before, after));
                    }
                    const bool contract_prefixed =
                        pred.reason.rfind("private-pre-", 0) == 0 ||
                        pred.reason.rfind("private-default-", 0) == 0 ||
                        pred.reason.rfind("private-intent-", 0) == 0 ||
                        pred.reason.rfind("private-shell-", 0) == 0 ||
                        pred.reason == "sync-bindings-failed";
                    const std::string reason = contract_prefixed
                        ? safe_token(pred.reason)
                        : "private-shell-" + safe_token(pred.reason);
                    log_prediction_refused(context, event_ptr, query_event_id, reason,
                        query_event, query_event_id, query_source, trial, trials);
                    return;
                }

                const bool world_equal = same_prediction_state(before, after);
                const bool source_control_ok = pred.source_control_ok;
                const bool equal = world_equal && source_control_ok;
                std::string changed = prediction_state_diff(before, after);
                if (!source_control_ok)
                {
                    if (changed != "none" && !changed.empty())
                        changed += ',';
                    else
                        changed.clear();
                    changed += "source-control";
                }

                logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} phase=call "
                    "scope=real-actor mode=private-shell event='{}' panel-event='{}' event-id={} "
                    "query-event='{}' query-event-id={} query-source={} "
                    "gate-reason=ok prediction-called=true returned={} count={} truncated={} "
                    "snapshot-equal={} world-snapshot-equal={} source-control-ok={} "
                    "private-prng-readable={} private-prng-changed={} elapsed-us={} virtual-context={} "
                    "pre-graph-types=({},{}) pre-equip-types=({},{}) pre-hands=({:08x},{:08x}) hand-source={} "
                    "load-us={} activate-us={} context-us={} predict-us={} index-us={} total-shell-us={} "
                    "trial={} trials={} context-mode=generic-snapshot query-intent-dobj={} "
                    "cache-epoch={} cache-age-ms={} ctx-words-written={} ctx-index-words-skipped={} "
                    "ctx-sm-src={} ctx-sm-replayed={} ctx-sm-cs-bound={} ctx-sm-unmatched={} "
                    "ctx-sm-ambiguous={} ctx-sm-badstate={} ctx-sm-transition-skip={}",
                    context.actor_id, context.request, context.source_generation,
                    event_ptr ? event_ptr->c_str() : "", context.panel_event, query_event_id,
                    query_event, query_event_id, query_source, pred.returned, pred.count,
                    pred.truncated, equal, world_equal, source_control_ok,
                    pred.private_prng_readable, pred.private_prng_changed, pred.elapsed_us,
                    pred.virtual_context_used ? "on" : "off",
                    pred.consumed_pre_right_graph_type, pred.consumed_pre_left_graph_type,
                    pred.consumed_pre_right_equip_type, pred.consumed_pre_left_equip_type,
                    pred.consumed_pre_hands[0], pred.consumed_pre_hands[1], pred.hand_source,
                    pred.load_us, pred.activate_us, pred.context_us, pred.elapsed_us,
                    pred.index_us, pred.total_shell_us, trial, trials, intent_dobj.value_or(0),
                    frozen.pause_epoch, admitted_age_ms, pred.ctx_words_written,
                    pred.ctx_index_words_skipped, pred.ctx_sm_src, pred.ctx_sm_replayed,
                    pred.ctx_sm_cs_bound, pred.ctx_sm_unmatched, pred.ctx_sm_ambiguous,
                    pred.ctx_sm_badstate, pred.ctx_sm_transition_skip);
                const bool oar_equal = before.active_oar_readable && after.active_oar_readable &&
                    before.active_oar_hash == after.active_oar_hash;
                const bool ids_equal = before.active_node_ids_readable && after.active_node_ids_readable &&
                    before.active_node_ids_hash == after.active_node_ids_hash;
                logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} phase=snapshot "
                    "scope=real-actor mode=private-shell equal={} changed={} "
                    "oar-active-paths-equal={} active-node-ids-equal={}",
                    context.actor_id, context.request, context.source_generation, equal,
                    changed.empty() ? "none" : changed,
                    oar_equal ? "true" : "false", ids_equal ? "true" : "false");
                const std::size_t logged = (std::min)(
                    pred.items.size(), static_cast<std::size_t>(nq::PredictionCallRecordLimit));
                for (std::size_t i = 0; i < logged; ++i)
                {
                    auto const& record = pred.items[i];
                    std::string base_log;
                    base_log.reserve(record.base_path.size());
                    for (char ch : record.base_path)
                    {
                        const unsigned char byte = static_cast<unsigned char>(ch);
                        if (ch != '\'' && byte >= 0x20 && byte < 0x7F)
                            base_log += ch;
                    }
                    logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} "
                        "phase=record scope=real-actor mode=private-shell seq={} name='{}' "
                        "base='{}' base-index={} base-status={} "
                        "weight=0x{:08x} f1=0x{:08x} f2=0x{:08x} f3=0x{:08x} b0=0x{:02x}",
                        context.actor_id, context.request, context.source_generation, i,
                        safe_token(record.name), base_log, record.base_index, record.base_status,
                        record.weight_bits, record.f1_bits, record.f2_bits, record.f3_bits,
                        record.flag & 0xFFu);
                }
                if (!equal)
                {
                    s_private_circuit_open.store(true, std::memory_order_relaxed);
                    logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} "
                        "phase=circuit-open scope=real-actor reason=world-snapshot-changed changed={}",
                        context.actor_id, context.request, context.source_generation,
                        changed.empty() ? "none" : changed);
                    return;
                }
            }
        }

        void probe_prediction_call(NativeQueryProbeContext const& context, RE::Actor& source,
            RE::BSFixedString const* event)
        {
            if (!native_query_prediction_probe()) return;
            if (!probe_runtime_allowed()) return;

            PredictionSnapshot snapshot;
            auto& gate = snapshot.gate;
            gate.source_current = context.request && context.source_generation &&
                context.actor_id == source.GetFormID() && context.graph;
            if (!gate.source_current)
            {
                log_prediction_refused(context, event, -1, nq::prediction_gate_reason(gate));
                return;
            }
            RE::BSTSmartPointer<RE::BSAnimationGraphManager> manager;
            gate.manager_present = source.GetAnimationGraphManager(manager) && manager;
            if (!gate.manager_present)
            {
                log_prediction_refused(context, event, -1, nq::prediction_gate_reason(gate));
                return;
            }
            if (native_query_generic_context_probe())
            {
                probe_prediction_call_generic(context, source, manager.get(), snapshot);
                return;
            }

            std::string_view refusal;
            std::int32_t event_id = -1;
            std::int32_t query_event_id = -1;
            std::string query_event;
            std::string query_source = "none";
            std::size_t active_machine_count = 0;
            std::size_t active_event_matches = 0;
            PredictionTemplateScan template_scan;
            bool template_scan_ran = false;
            std::uint64_t scan_us = 0;
            std::string admission_blockers = "none";
            bool admission_ok = false;
            PredictionCallState before;
            RE::BSTSmartPointer<RE::BShkbAnimationGraph> graph_ptr;
            auto& runtime = manager->GetRuntimeData();

            // C-3B-WREF v1 (v248 contract section 3.1): only Unequip uses the de-panelled
            // fixed-intent query and GraphHandType virtual context.
            const bool want_unequip = (context.panel_event == "Unequip") ||
                (context.action_name == "unequip") ||
                (event && *event == "Unequip");
            bool intent_unmapped = false;

            {
                const RE::BSSpinLockGuard guard(runtime.updateLock);
                fill_prediction_gate(context, source, event, manager.get(), snapshot,
                    PredictionLegacyObservationLimits);
                const auto gate_reason = nq::prediction_gate_reason(snapshot.gate);
                event_id = snapshot.gate.event_id.value_or(-1);
                refusal = gate_reason;
                if (gate_reason == "ok")
                {
                    graph_ptr = manager->graphs[snapshot.index];
                    auto const* graph = graph_ptr.get();
                    RE::hkbBehaviorGraph const* behavior = nullptr;
                    if (graph && readable(graph, sizeof(*graph)))
                        behavior = graph->characterInstance.behaviorGraph.get();

                    if (want_unequip)
                    {
                        RE::BSFixedString unequip_name("Unequip");
                        auto const* db = graph ? graph->projectDBData : nullptr;
                        bool mapped = false;
                        if (db && readable(db, sizeof(*db)))
                        {
                            const auto slot = lookup_map_slot(
                                reinterpret_cast<std::uintptr_t>(&db->unkA0),
                                first_qword(&unequip_name));
                            if (slot.found)
                            {
                                std::int32_t pid = -1;
                                std::memcpy(&pid, reinterpret_cast<void const*>(slot.value_address), sizeof(pid));
                                if (pid >= 0)
                                {
                                    query_event.assign("Unequip");
                                    query_event_id = pid;
                                    query_source = "intent-fixed-unequip";
                                    mapped = true;
                                }
                            }
                        }
                        if (!mapped)
                        {
                            query_event.assign("Unequip");
                            query_event_id = -1;
                            query_source = "intent-fixed-unequip";
                        }
                        intent_unmapped = !mapped;
                    }
                    else
                    {
                        // Prefer the panel intent event; fall back to the resolved default-object event.
                        if (!context.panel_event.empty())
                        {
                            RE::BSFixedString panel_event_name(context.panel_event);
                            auto const* db = graph->projectDBData;
                            if (db && readable(db, sizeof(*db)))
                            {
                                const auto slot = lookup_map_slot(
                                    reinterpret_cast<std::uintptr_t>(&db->unkA0),
                                    first_qword(&panel_event_name));
                                if (slot.found)
                                {
                                    std::int32_t pid = -1;
                                    std::memcpy(&pid, reinterpret_cast<void const*>(slot.value_address), sizeof(pid));
                                    if (pid >= 0)
                                    {
                                        query_event.assign(context.panel_event);
                                        query_event_id = pid;
                                        query_source = "panel-event";
                                    }
                                }
                            }
                        }
                        if (query_event.empty() && event && !event->empty() && event_id >= 0)
                        {
                            query_event.assign(event->c_str());
                            query_event_id = event_id;
                            query_source = "default-object";
                        }
                    }

                    LARGE_INTEGER scan_frequency{}, scan_start{}, scan_stop{};
                    QueryPerformanceFrequency(&scan_frequency);
                    QueryPerformanceCounter(&scan_start);
                    template_scan = scan_prediction_templates(behavior, event_id,
                        PredictionLegacyMaxActiveNodes);
                    QueryPerformanceCounter(&scan_stop);
                    scan_us = scan_frequency.QuadPart > 0 ?
                        static_cast<std::uint64_t>((scan_stop.QuadPart - scan_start.QuadPart) * 1000000 /
                            scan_frequency.QuadPart) : 0;
                    template_scan_ran = true;

                    before = capture_prediction_call_state(
                        manager.get(), snapshot, event_id, template_scan.behavior_graphs,
                        PredictionLegacyObservationLimits);
                    active_machine_count = before.state_machines.size();
                    active_event_matches = before.random_transition_event_matches;

                    const auto admission = nq::admit_private_prediction(
                        s_private_circuit_open.load(std::memory_order_relaxed), snapshot.partial, before.prng_readable);
                    admission_ok = admission.admitted;
                    refusal = admission.reason;

                    admission_blockers.clear();
                    const auto add_blocker = [&](std::string_view a_name) {
                        if (!admission_blockers.empty()) admission_blockers += ',';
                        admission_blockers += a_name;
                    };
                    if (s_private_circuit_open.load(std::memory_order_relaxed)) add_blocker("circuit-open");
                    if (snapshot.partial) add_blocker("baseline-partial");
                    if (!before.prng_readable) add_blocker("prng-unreadable");
                    if (admission_blockers.empty()) admission_blockers = "none";
                    if (intent_unmapped)
                    {
                        admission_ok = false;
                        refusal = "private-intent-event-unmapped";
                    }
                    else if (query_event.empty())
                    {
                        admission_ok = false;
                        refusal = "query-event-unavailable";
                    }
                }
            }

            if (template_scan_ran)
            {
                log_prediction_scan(context, event, event_id, query_event, query_event_id,
                    query_source, active_machine_count, active_event_matches, template_scan,
                    scan_us, admission_blockers, query_event == "Unequip" ? "enabled" : "off");
            }

            if (!admission_ok || !graph_ptr)
            {
                log_prediction_refused(context, event, event_id, refusal, query_event, query_event_id, query_source);
                return;
            }

            // Run 63595 on a fresh private shell outside manager->updateLock; world snapshots bracket it.
            // C-3B-SIGNOFF v1: N0 baseline marker once per admitted request (no prediction),
            // then trials independent private-shell runs (trials normalized to 1 or 3).
            const int trials = nq::normalize_prediction_trials(animation::native_query_prediction_trials());
            logger::info("SIGNOFF WINDOW N0 actor={:08x} request={} source-generation={} trials={} "
                "query-event='{}' query-source={} phase=n0-baseline words-count={} "
                "queue-head32-readable={} queue-head32=0x{:016x} active-nodes-count={} active-bindings-count={}",
                context.actor_id, context.request, context.source_generation, trials,
                query_event, query_source, before.variable_words.size(),
                before.queue_head32_readable ? "true" : "false", before.queue_head32_hash,
                before.active_nodes_size, before.bindings.size());
            for (int trial = 1; trial <= trials; ++trial)
            {
                // v248 contract section 3.1: Unequip virtual hand types come from pre-action
                // context.previous_hands classified as GraphHandType (never 597 codes or P override_hands).
                namespace pcp = behavior_graph::panel_clip_projection;
                std::int32_t virtual_pre_right_type = 0;
                std::int32_t virtual_pre_left_type = 0;
                std::array<std::uint32_t, 2> virtual_pre_hands{ 0, 0 };
                pcp::PrivateShellPrediction pred;
                bool pre_refusal = false;
                if (query_event == "Unequip" && query_event_id >= 0 && want_unequip)
                {
                    virtual_pre_hands = context.previous_hands;
                    if (!context.has_previous || context.previous_hands[0] == 0)
                    {
                        pred.reason = "private-pre-hand-source-missing";
                        pre_refusal = true;
                    }
                    else
                    {
                        pcp::EquipmentHands hands{ {
                            { context.previous_hands[0], graph_hand_type_of_form(context.previous_hands[0]) },
                            { context.previous_hands[1], graph_hand_type_of_form(context.previous_hands[1]) },
                        } };
                        hands = pcp::graph_hands(hands);
                        virtual_pre_right_type = static_cast<std::int32_t>(hands[pcp::Right_Hand].type);
                        virtual_pre_left_type = static_cast<std::int32_t>(hands[pcp::Left_Hand].type);
                        if (virtual_pre_right_type < 0 || virtual_pre_left_type < 0)
                        {
                            pred.reason = "private-pre-hand-unknown";
                            pre_refusal = true;
                        }
                    }
                }
                if (!pre_refusal)
                {
                    pred = pcp::predict_on_private_shell(
                        *graph_ptr, query_event, query_event_id, context.actor_id, context.request,
                        virtual_pre_right_type, virtual_pre_left_type, virtual_pre_hands);
                }

                PredictionCallState after;
                {
                    const RE::BSSpinLockGuard guard(runtime.updateLock);
                    after = capture_prediction_call_state(
                        manager.get(), snapshot, event_id, template_scan.behavior_graphs,
                        PredictionLegacyObservationLimits);
                }

                if (!pred.called)
                {
                    if (template_scan_ran && !same_prediction_state(before, after))
                    {
                        s_private_circuit_open.store(true, std::memory_order_relaxed);
                        logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} "
                            "phase=circuit-open scope=real-actor reason=world-snapshot-changed-during-prepare changed={}",
                            context.actor_id, context.request, context.source_generation,
                            prediction_state_diff(before, after));
                    }
                    const bool contract_prefixed =
                        pred.reason.rfind("private-pre-", 0) == 0 ||
                        pred.reason.rfind("private-default-", 0) == 0 ||
                        pred.reason.rfind("private-intent-", 0) == 0 ||
                        pred.reason == "sync-bindings-failed";
                    const std::string reason = contract_prefixed ? safe_token(pred.reason) : "private-shell-" + safe_token(pred.reason);
                    log_prediction_refused(context, event, event_id, reason, query_event, query_event_id, query_source, trial, trials);
                    return;
                }

                const bool world_equal = same_prediction_state(before, after);
                const bool source_control_ok = pred.source_control_ok;
                const bool equal = world_equal && source_control_ok;
                std::string changed = prediction_state_diff(before, after);
                if (!source_control_ok)
                {
                    if (changed != "none" && !changed.empty()) changed += ',';
                    else changed.clear();
                    changed += "source-control";
                }

                logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} phase=call "
                    "scope=real-actor mode=private-shell event='{}' panel-event='{}' event-id={} "
                    "query-event='{}' query-event-id={} query-source={} "
                    "gate-reason=ok prediction-called=true returned={} count={} truncated={} "
                    "snapshot-equal={} world-snapshot-equal={} source-control-ok={} "
                    "private-prng-readable={} private-prng-changed={} elapsed-us={} virtual-context={} "
                    "pre-graph-types=({},{}) pre-equip-types=({},{}) pre-hands=({:08x},{:08x}) hand-source={} "
                    "load-us={} activate-us={} context-us={} predict-us={} index-us={} total-shell-us={} trial={} trials={}",
                    context.actor_id, context.request, context.source_generation, event ? event->c_str() : "",
                    context.panel_event, event_id, query_event, query_event_id, query_source,
                    pred.returned, pred.count, pred.truncated, equal, world_equal, source_control_ok,
                    pred.private_prng_readable, pred.private_prng_changed, pred.elapsed_us,
                    pred.virtual_context_used ? "on" : "off",
                    pred.consumed_pre_right_graph_type, pred.consumed_pre_left_graph_type,
                    pred.consumed_pre_right_equip_type, pred.consumed_pre_left_equip_type,
                    pred.consumed_pre_hands[0], pred.consumed_pre_hands[1],
                    pred.hand_source, pred.load_us, pred.activate_us, pred.context_us,
                    pred.elapsed_us, pred.index_us, pred.total_shell_us, trial, trials);
                const bool oar_equal = before.active_oar_readable && after.active_oar_readable &&
                    before.active_oar_hash == after.active_oar_hash;
                const bool ids_equal = before.active_node_ids_readable && after.active_node_ids_readable &&
                    before.active_node_ids_hash == after.active_node_ids_hash;
                logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} phase=snapshot "
                    "scope=real-actor mode=private-shell equal={} changed={} "
                    "oar-active-paths-equal={} active-node-ids-equal={}",
                    context.actor_id, context.request, context.source_generation, equal,
                    changed.empty() ? "none" : changed,
                    oar_equal ? "true" : "false", ids_equal ? "true" : "false");
                const std::size_t logged = (std::min)(pred.items.size(), static_cast<std::size_t>(nq::PredictionCallRecordLimit));
                for (std::size_t i = 0; i < logged; ++i)
                {
                    auto const& record = pred.items[i];
                    std::string base_log;
                    base_log.reserve(record.base_path.size());
                    for (char ch : record.base_path)
                    {
                        const unsigned char byte = static_cast<unsigned char>(ch);
                        if (ch != '\'' && byte >= 0x20 && byte < 0x7F) base_log += ch;
                    }
                    logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} "
                        "phase=record scope=real-actor mode=private-shell seq={} name='{}' "
                        "base='{}' base-index={} base-status={} "
                        "weight=0x{:08x} f1=0x{:08x} f2=0x{:08x} f3=0x{:08x} b0=0x{:02x}",
                        context.actor_id, context.request, context.source_generation, i,
                        safe_token(record.name), base_log, record.base_index, record.base_status,
                        record.weight_bits, record.f1_bits, record.f2_bits,
                        record.f3_bits, record.flag & 0xFFu);
                }
                if (!equal)
                {
                    s_private_circuit_open.store(true, std::memory_order_relaxed);
                    logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} "
                        "phase=circuit-open scope=real-actor reason=world-snapshot-changed changed={}",
                        context.actor_id, context.request, context.source_generation,
                        changed.empty() ? "none" : changed);
                    return;
                }
            }
        }

        void probe_resource_query(NativeQueryProbeContext const& context, RE::Actor& source,
            std::uint32_t requested, RE::BSFixedString const* resolved_event)
        {
            if (!native_query_resource_probe()) return;
            RE::BSFixedString project;
            if (context.graph) project = context.graph->projectName;
            const auto admission = nq::admit_resource_query(requested, !project.empty(), 0);
            if (!admission.admitted)
            {
                logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=gate admitted=false reason={}",
                    context.actor_id, context.request, admission.reason);
                return;
            }
            if (resolved_event)
            {
                // Real-actor baseline. 43625 internally resolves the default a second time.
                ResourceList out;
                auto id = static_cast<std::int32_t>(requested);
                const bool queried = resolve_resources(&source, &project, &id, out.header.data());
                logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=result scope=real-actor "
                    "project='{}' event='{}' dobj={} queried={} count={} ids=[{}]",
                    context.actor_id, context.request, project.c_str(), resolved_event->c_str(),
                    requested, queried, out.size(), out.ids());
            }
            else
                logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=result scope=real-actor "
                    "project='{}' dobj={} skipped=unresolved", context.actor_id, context.request,
                    project.c_str(), requested);

            const auto table = read_slot(REL::ID(ResourceTableGlobalID).address());
            const auto data_global = read_slot(REL::ID(ResourceDataGlobalID).address());
            const auto project_data = first_qword(&project);
            auto slot = lookup_map_slot(table + 8, project_data);
            if (slot.found)
            {
                slot.value = reinterpret_cast<void*>(read_slot(slot.value_address));
                slot.found = slot.value != nullptr;
                if (!slot.found) slot.reason = "null-value";
            }
            if (!slot.found || !project_data || !readable(slot.value, 0x18))
            {
                logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=diag "
                    "project='{}' slot-found={} reason={} skipped=invalid-slot",
                    context.actor_id, context.request, project.c_str(), slot.found, slot.reason);
                return;
            }

            // The empty-filter diagnostic is a separate call. A miss here is not
            // evidence that the internally constructed 43625 filter also missed.
            const auto inspect = [&](RE::BSFixedString event, std::string_view event_source) {
                std::int32_t record_count = -1;
                std::array<std::uint64_t, 4> empty_filter{};
                auto* const record = find_project_record(&project, &event, reinterpret_cast<void*>(table + 8),
                    empty_filter.data(), nullptr, &record_count);
                logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=diag filter=empty "
                    "project='{}' event='{}' event-source={} dobj={} project-data=0x{:x} event-data=0x{:x} "
                    "db=0x{:x} data-global=0x{:x} map-hit={} records={} record-ptr=0x{:x} record-hit={} "
                    "slot-found={} reason={}",
                    context.actor_id, context.request, project.c_str(), event.c_str(), event_source, requested,
                    project_data, first_qword(&event), table, data_global, record_count >= 0, record_count,
                    reinterpret_cast<std::uintptr_t>(record), record != nullptr, slot.found, slot.reason);
                if (record_count <= 0) return;
                dump_project_records(context, project, slot, record_count);
                if (native_query_matrix_probe())
                    run_hand_matrix(context, requested, project, event, table, event_source);
            };
            const bool same_event = resolved_event && context.panel_event == resolved_event->c_str();
            if (resolved_event)
                inspect(*resolved_event, same_event ? "both" : "actor");
            // Also test the actual projected event on a mismatch or failed lookup.
            // This is a reference input from P, never a successful 43645 prediction.
            if (native_query_matrix_probe() && !same_event && !context.panel_event.empty())
                inspect(RE::BSFixedString(context.panel_event), "projection");
        }
    }

    void probe_equipment_request(NativeQueryProbeContext const& a_context, RE::Actor& a_source)
    {
        if (!native_query_probe())
            return;
        if (!probe_runtime_allowed())
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=gate admitted=false reason=unsupported-runtime",
                a_context.actor_id, a_context.request);
            return;
        }
        if (a_source.GetFormID() == 0 || !a_source.IsActor())
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=gate admitted=false reason=source-invalid",
                a_context.actor_id, a_context.request);
            return;
        }

        const bool generic_context =
            native_query_generic_context_probe() && native_query_prediction_probe();
        if (generic_context)
        {
            if (a_context.action_kind != ActionKind::e_equip &&
                a_context.action_kind != ActionKind::e_unequip)
            {
                logger::info("ANIMATION NATIVE QUERY actor={:08x} request={} phase=intent action={} "
                    "reason={} target={} bases='{}' source-drawn={} virtual-drawn={} skipped=no-transition",
                    a_context.actor_id, a_context.request, a_context.action_name, a_context.reason,
                    a_context.target, a_context.bases, a_context.source_drawn, a_context.projected_drawn);
                return;
            }
            try
            {
                log_context(a_context, a_source);
                probe_prediction_call(a_context, a_source, nullptr);
            }
            catch (...)
            {
                logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=call dobj=0 outcome=exception",
                    a_context.actor_id, a_context.request);
            }
            return;
        }

        const auto intent = nq::intent_default_object(a_context.action_kind, a_context.panel_event);
        if (!intent)
        {
            logger::info("ANIMATION NATIVE QUERY actor={:08x} request={} phase=intent action={} "
                "reason={} target={} bases='{}' source-drawn={} virtual-drawn={} skipped=no-transition",
                a_context.actor_id, a_context.request, a_context.action_name, a_context.reason,
                a_context.target, a_context.bases, a_context.source_drawn, a_context.projected_drawn);
            return;
        }

        const std::uint32_t requested = *intent;
        auto* const manager = RE::BGSDefaultObjectManager::GetSingleton();
        if (!readable(manager, sizeof(RE::BGSDefaultObjectManager)))
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=gate admitted=false reason=default-object-manager-missing",
                a_context.actor_id, a_context.request);
            return;
        }
        RE::TESForm* object = nullptr;
        if (nq::admit_default_object(requested).admitted)
            object = manager->GetObject(static_cast<std::size_t>(requested));
        const auto gate = nq::gate_default_object({ requested, true, object != nullptr });
        if (!gate.proceed)
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} source-generation={} phase=gate "
                "dobj={} admitted=false reason={}", a_context.actor_id, a_context.request, a_context.source_generation,
                requested, gate.reason);
            return;
        }

        try
        {
            log_context(a_context, a_source);
            RE::BSFixedString event_out;
            auto id = static_cast<std::int32_t>(requested);
            const bool resolved = resolve_event(&a_source, &id, &event_out) && !event_out.empty();
            const auto* action = object->As<RE::BGSAction>();
            const std::string_view event = resolved ? std::string_view(event_out.c_str()) : std::string_view{};
            logger::info("ANIMATION NATIVE QUERY actor={:08x} request={} source-generation={} phase=default-object "
                "scope=real-actor dobj={} object={} object-editor='{}' action-index={} resolved={} event='{}' "
                "action={} reason={} target={} bases='{}' panel-event='{}' comparison={} "
                "panel-hands=({:08x},{:08x}) previous-hands=({:08x},{:08x}) "
                "source-drawn={} projected-drawn={} hand-override={} override-hands=({:08x},{:08x})",
                a_context.actor_id, a_context.request, a_context.source_generation, requested,
                object->GetFormID(), form_editor_id(object), action ? action->index : 0xFFFFFFFFu,
                resolved, event, a_context.action_name, a_context.reason, a_context.target, a_context.bases,
                a_context.panel_event, !resolved ? "unresolved" : a_context.panel_event.empty() ? "no-reference" :
                    event == a_context.panel_event ? "match" : "mismatch",
                a_context.panel_hands[0], a_context.panel_hands[1],
                a_context.previous_hands[0], a_context.previous_hands[1],
                a_context.source_drawn, a_context.projected_drawn, a_context.hand_override,
                a_context.override_hands[0], a_context.override_hands[1]);
            if (!resolved)
                logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=result dobj={} outcome=unresolved "
                    "event-out-discarded=true", a_context.actor_id, a_context.request, requested);
            if (native_query_prediction_probe() && native_query_prediction_gate_probe())
                log_prediction_gate(a_context, a_source, resolved ? &event_out : nullptr);
            if (native_query_prediction_probe())
                probe_prediction_call(a_context, a_source, resolved ? &event_out : nullptr);
            probe_resource_query(a_context, a_source, requested, resolved ? &event_out : nullptr);
        }
        catch (...)
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=call dobj={} outcome=exception",
                a_context.actor_id, a_context.request, requested);
        }
    }
}
PLUGIN_NAMESPACE_END
