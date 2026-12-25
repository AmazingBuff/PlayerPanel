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
// NotifyAnimationGraph or any graph setter. Stage 3B snapshots manager state
// under its update lock and never calls the prospective traversal.
//
// The opt-in matrix compares two hand fields against the same pair plus the
// resource table mounted parameter. All results are observational.
//
#include "animation/native_query_probe.h"

#include "animation/native_query_policy.h"
#include "animation/settings.h"

#include "RE/A/Actor.h"
#include "RE/B/BGSDefaultObjectManager.h"
#include "RE/B/BGSAction.h"
#include "RE/B/BSFixedString.h"
#include "RE/B/BSAnimationGraphManager.h"
#include "RE/B/BShkbAnimationGraph.h"
#include "RE/B/BSFadeNode.h"
#include "RE/H/hkbClipGenerator.h"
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

#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include <Windows.h>

#undef GetObject

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <mutex>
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

        bool readable(void const* a_address, std::size_t a_size) noexcept
        {
            if (!a_address || a_size == 0)
                return false;
            const std::uintptr_t start = reinterpret_cast<std::uintptr_t>(a_address);
            if (start > (std::numeric_limits<std::uintptr_t>::max)() - a_size)
                return false;
            const std::uintptr_t end = start + a_size;
            std::uintptr_t cursor = start;
            while (cursor < end)
            {
                MEMORY_BASIC_INFORMATION info{};
                if (!VirtualQuery(reinterpret_cast<void const*>(cursor), &info, sizeof(info)) ||
                    info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0)
                    return false;
                const std::uintptr_t next = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
                if (next <= cursor)
                    return false;
                cursor = next < end ? next : end;
            }
            return true;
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

        struct PredictionSnapshot
        {
            nq::PredictionGate gate;
            std::uint32_t index = UINT32_MAX;
            std::uint32_t graphs = 0;
            std::string project;
            std::string_view lookup = "not-run";
            std::array<std::uint16_t, 32> bindings{};
            std::size_t count = 0;
            bool partial = true;
        };

        void snapshot_bindings(RE::NodeList const* nodes, PredictionSnapshot& result)
        {
            if (!readable(nodes, sizeof(*nodes)) || nodes->size() <= 0) return;
            const auto size = static_cast<std::size_t>(nodes->size());
            const auto limit = std::min<std::size_t>(size, 256);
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
                if (result.count == result.bindings.size() || !readable(clip, sizeof(*clip)))
                {
                    result.partial = true;
                    break;
                }
                result.bindings[result.count++] = clip->animationBindingIndex;
            }
        }

        void inspect_prediction_gate(NativeQueryProbeContext const& context, RE::Actor& source,
            RE::BSFixedString const* event, PredictionSnapshot& result)
        {
            auto& gate = result.gate;
            gate.source_current = context.request && context.source_generation &&
                context.actor_id == source.GetFormID() && context.graph;
            if (!gate.source_current) return;
            RE::BSTSmartPointer<RE::BSAnimationGraphManager> manager;
            gate.manager_present = source.GetAnimationGraphManager(manager) && manager;
            if (!gate.manager_present) return;
            auto const* root = source.Get3D(false);
            auto& runtime = manager->GetRuntimeData();
            const RE::BSSpinLockGuard guard(runtime.updateLock);
            result.index = runtime.activeGraph;
            result.graphs = manager->graphs.size();
            gate.index_valid = result.index < result.graphs && result.graphs <= 64 &&
                readable(manager->graphs.data(), result.graphs * sizeof(manager->graphs[0]));
            if (!gate.index_valid) return;
            auto const* graph = manager->graphs[result.index].get();
            gate.same_graph = graph == context.graph && readable(graph, sizeof(*graph)) && graph->holder == &source;
            if (!gate.same_graph) return;
            gate.third_person = root && graph->rootNode == root;
            if (!gate.third_person) return;
            auto const* behavior = graph->characterInstance.behaviorGraph.get();
            gate.active = readable(behavior, sizeof(*behavior)) && behavior->isActive;
            if (!gate.active) return;
            snapshot_bindings(behavior->activeNodes, result);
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

        void log_prediction_gate(NativeQueryProbeContext const& context, RE::Actor& source,
            RE::BSFixedString const* event)
        {
            PredictionSnapshot snapshot;
            inspect_prediction_gate(context, source, event, snapshot);
            const auto reason = nq::prediction_gate_reason(snapshot.gate);
            std::string bindings;
            for (std::size_t i = 0; i < snapshot.count; ++i)
                bindings += fmt::format("{}{}", i ? "," : "", snapshot.bindings[i]);
            logger::info("ANIMATION NATIVE PREDICTION actor={:08x} request={} source-generation={} phase=gate "
                "scope=real-actor active-index={} graphs={} project='{}' event='{}' panel-event='{}' "
                "event-id={} lookup={} current-bindings=[{}] partial={} mapped={} reason={} prediction-called=false",
                context.actor_id, context.request, context.source_generation, snapshot.index, snapshot.graphs,
                snapshot.project, event ? event->c_str() : "", context.panel_event,
                snapshot.gate.event_id.value_or(-1), snapshot.lookup, bindings, snapshot.partial, reason == "ok", reason);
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
            if (native_query_prediction_gate_probe())
                log_prediction_gate(a_context, a_source, resolved ? &event_out : nullptr);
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
