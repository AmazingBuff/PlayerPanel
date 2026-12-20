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
// NotifyAnimationGraph or any graph setter, and never touches the player's variable table
// or animation graph manager.
//
// Stage-3A round 2 (2026-12-20) adds read-only diagnostics behind the same resource probe
// gate: a direct 32665 project-map lookup with an empty filter, a bounded read-only dump of
// the matched project's record table (once per project per session), and an opt-in synthetic
// hand-type matrix that sweeps iLeftHandType/iRightHandType 0..12 through 32628 with a
// caller-built 16-byte filter-record array. All three only read engine memory and query the
// pure-memory chain; none writes player, graph or variable state and none dispatches.
//
#include "animation/native_query_probe.h"

#include "animation/native_query_policy.h"
#include "base/util.h"
#include "animation/settings.h"

#include "RE/A/Actor.h"
#include "RE/B/BGSDefaultObjectManager.h"
#include "RE/B/BGSAction.h"
#include "RE/B/BSFixedString.h"
#include "RE/B/BShkbAnimationGraph.h"
#include "RE/C/CRC.h"
#include "RE/F/FixedStrings.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbBehaviorGraphData.h"
#include "RE/H/hkbBehaviorGraphStringData.h"
#include "RE/H/hkbVariableValueSet.h"
#include "RE/M/MagicCaster.h"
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
        ProjectSlot lookup_project_slot(std::uintptr_t a_table, std::uintptr_t a_key) noexcept
        {
            ProjectSlot slot;
            if (!a_table || !readable(reinterpret_cast<void const*>(a_table), 0x38))
            {
                slot.reason = "table-unreadable";
                return slot;
            }
            std::memcpy(&slot.bucket_count, reinterpret_cast<void const*>(a_table + 0x14), 4);
            slot.buckets = reinterpret_cast<void*>(read_slot(a_table + 0x30));
            slot.sentinel = reinterpret_cast<void*>(read_slot(a_table + 0x20));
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
                    slot.value = reinterpret_cast<void*>(read_slot(node + 0x08));
                    slot.found = slot.value != nullptr;
                    slot.reason = slot.found ? "ok" : "null-value";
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
            bool& a_truncated) noexcept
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

        // One-shot per-project, bounded read-only dump of the record table behind the
        // project map entry. Every dereference is preceded by readable(). The record
        // layout is the one 32633 walks: +0 flags (sign = inline names), +8 names array,
        // +0x10 name count, +0x18 params array, +0x28 param count, stride 0x88.
        void dump_project_records(NativeQueryProbeContext const& a_context, std::uint32_t a_requested,
            RE::BSFixedString const& a_project, ProjectSlot const& a_slot)
        {
            const char* const project_text = a_project.c_str();
            if (!project_text || project_text[0] == '\0')
                return;
            {
                static std::mutex s_mutex;
                static std::unordered_set<std::string> s_dumped;
                static std::unordered_set<std::string> s_miss_logged;
                std::lock_guard lock(s_mutex);
                if (a_slot.found)
                {
                    if (!s_dumped.insert(project_text).second)
                        return;
                    if (s_dumped.size() > 16)
                        return;
                }
                else
                {
                    if (!s_miss_logged.insert(project_text).second)
                        return;
                    if (s_miss_logged.size() > 32)
                        return;
                }
            }

            if (!a_slot.found)
            {
                logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=project-dump "
                    "project='{}' dobj={} map-hit=false value=0x0 records=0 dumped=0 truncated=false "
                    "reason={} items=[]",
                    a_context.actor_id, a_context.request, project_text, a_requested, a_slot.reason);
                return;
            }

            constexpr std::size_t RecordCap = 64;
            constexpr std::size_t RecordsBudget = 1800;
            std::string items;
            std::size_t dumped = 0;
            bool truncated = false;
            std::string_view reason = a_slot.reason;
            std::uint32_t declared = 0;
            std::uintptr_t records_data = 0;
            if (readable(a_slot.value, 0x18))
            {
                records_data = read_slot(reinterpret_cast<std::uintptr_t>(a_slot.value));
                std::uint32_t count = 0;
                std::memcpy(&count, reinterpret_cast<void const*>(reinterpret_cast<std::uintptr_t>(a_slot.value) + 0x10), 4);
                declared = count;
                const std::size_t limit = count < RecordCap ? count : RecordCap;
                for (std::size_t i = 0; i < limit; ++i)
                {
                    if (items.size() >= RecordsBudget)
                    {
                        truncated = true;
                        break;
                    }
                    const std::uintptr_t rec = records_data + i * 0x88;
                    if (!records_data || !readable(reinterpret_cast<void const*>(rec), 0x30))
                    {
                        reason = "unreadable-record";
                        break;
                    }
                    std::int32_t flags = 0;
                    std::memcpy(&flags, reinterpret_cast<void const*>(rec), 4);
                    std::uint32_t name_count = 0;
                    std::memcpy(&name_count, reinterpret_cast<void const*>(rec + 0x10), 4);
                    std::uintptr_t names_ptr = read_slot(rec + 0x08);
                    if (flags < 0)
                        names_ptr = rec + 0x08;
                    std::uint32_t param_count = 0;
                    std::memcpy(&param_count, reinterpret_cast<void const*>(rec + 0x28), 4);
                    std::uintptr_t params_ptr = read_slot(rec + 0x18);

                    std::string item;
                    bool item_truncated = false;
                    const bool inline_names = flags < 0;
                    const std::uint32_t names_cap = std::min(name_count, inline_names ? 1u : 32u);
                    if (names_cap > 0 && names_ptr &&
                        readable(reinterpret_cast<void const*>(names_ptr), names_cap * sizeof(std::uintptr_t)))
                    {
                        bool first = true;
                        for (std::uint32_t n = 0; n < names_cap; ++n)
                        {
                            std::string name;
                            bool name_truncated = false;
                            const std::uintptr_t data_ptr = read_slot(names_ptr + n * sizeof(std::uintptr_t));
                            const bool ok = read_interned_string(data_ptr, 64, name, name_truncated);
                            if (!first)
                                item += '|';
                            first = false;
                            item += ok ? name : std::string("?");
                            item_truncated = item_truncated || name_truncated;
                        }
                    }
                    else
                    {
                        item += "<unnamed>";
                    }
                    if (name_count > names_cap)
                        item_truncated = true;
                    const std::uint32_t params_cap = param_count < 16 ? param_count : 16;
                    if (params_cap > 0 && params_ptr &&
                        readable(reinterpret_cast<void const*>(params_ptr), params_cap * 0x10))
                    {
                        for (std::uint32_t p = 0; p < params_cap; ++p)
                        {
                            std::string name;
                            bool name_truncated = false;
                            const std::uintptr_t param = params_ptr + p * 0x10;
                            const std::uintptr_t param_name = read_slot(param);
                            const bool ok = read_interned_string(param_name, 64, name, name_truncated);
                            std::int32_t lo = 0;
                            std::int32_t hi = 0;
                            std::memcpy(&lo, reinterpret_cast<void const*>(param + 8), 4);
                            std::memcpy(&hi, reinterpret_cast<void const*>(param + 0x0C), 4);
                            item += fmt::format(";param={}:{}..{}", ok ? name : std::string("?"), lo, hi);
                            item_truncated = item_truncated || name_truncated;
                        }
                    }
                    if (param_count > params_cap)
                        item_truncated = true;
                    if (!items.empty())
                        items += " || ";
                    if (items.size() + item.size() > RecordsBudget)
                    {
                        truncated = true;
                        break;
                    }
                    items += item;
                    ++dumped;
                    truncated = truncated || item_truncated;
                }
                if (items.empty() && reason == "ok")
                    reason = declared == 0 ? "no-records" : "no-records-in-budget";
            }
            logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=project-dump "
                "project='{}' dobj={} map-hit={} value=0x{:x} records={} dumped={} truncated={} reason={} items=[{}]",
                a_context.actor_id, a_context.request, project_text, a_requested, a_slot.found,
                reinterpret_cast<std::uintptr_t>(a_slot.value), declared, dumped, truncated, reason, items);
        }

        // Synthetic hand-type matrix (2026-12-20). Calls 32628 with a caller-built 0x10-stride
        // filter array holding the two engine variable records iLeftHandType / iRightHandType
        // from FixedStrings, then sweeps each value 0..12 and records every hit's BSResource::ID
        // list. Every call runs against the engine's pure-memory chain only; queried/result
        // fields keep the 43625 outcome and no player or graph state is written.
        void run_hand_matrix(NativeQueryProbeContext const& a_context, std::uint32_t a_requested,
            RE::BSFixedString const& a_project, RE::BSFixedString const& a_event,
            std::uintptr_t a_table, std::uintptr_t a_project_data, std::uintptr_t a_event_data,
            bool a_queried)
        {
            RE::FixedStrings* const strings = RE::FixedStrings::GetSingleton();
            if (!strings || !readable(strings, sizeof(RE::FixedStrings)))
            {
                logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix gate admitted=false "
                    "reason=fixed-strings-missing", a_context.actor_id, a_context.request);
                return;
            }
            if (!a_table || !readable(reinterpret_cast<void const*>(a_table), 0x38) || !a_project_data ||
                !a_event_data)
            {
                logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix gate admitted=false "
                    "reason=table-or-key-missing table=0x{:x} project-data=0x{:x} event-data=0x{:x}",
                    a_context.actor_id, a_context.request, a_table, a_project_data, a_event_data);
                return;
            }
            const std::uintptr_t left_data = first_qword(&strings->iLeftHandType);
            const std::uintptr_t right_data = first_qword(&strings->iRightHandType);
            if (!left_data || !right_data || left_data == right_data ||
                !readable(reinterpret_cast<void const*>(left_data), 4) ||
                !readable(reinterpret_cast<void const*>(right_data), 4))
            {
                logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix gate admitted=false "
                    "reason=hand-name-strings-invalid left=0x{:x} right=0x{:x}",
                    a_context.actor_id, a_context.request, left_data, right_data);
                return;
            }

            const char* const event_text = a_event.c_str();
            const std::string event_key = event_text && event_text[0] ? std::string(event_text) : std::string();
            const std::string combo_key = fmt::format("{}|{}", event_key, a_requested);
            {
                static std::mutex s_mutex;
                static std::unordered_set<std::string> s_combos;
                static std::unordered_set<std::string> s_skip_logged;
                std::lock_guard lock(s_mutex);
                const nq::MatrixRunAdmission admission = nq::admit_matrix_run(
                    s_combos.find(combo_key) != s_combos.end(), s_combos.size());
                if (!admission.run)
                {
                    if (s_skip_logged.insert(combo_key).second)
                    {
                        logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix skipped "
                            "event='{}' dobj={} reason={} completed={}",
                            a_context.actor_id, a_context.request, event_key, a_requested, admission.reason,
                            s_combos.size());
                    }
                    return;
                }
                s_combos.insert(combo_key);
            }

            logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix-start "
                "event='{}' dobj={} origin-queried={} grid={}x{} range={}..{} combos={}",
                a_context.actor_id, a_context.request,
                event_key, a_requested, a_queried, nq::MatrixHandCount, nq::MatrixHandCount,
                nq::MatrixHandMin, nq::MatrixHandMax, nq::MatrixSessionComboLimit);
            {
                static std::mutex s_name_mutex;
                static bool s_name_logged = false;
                std::lock_guard lock(s_name_mutex);
                if (!s_name_logged)
                {
                    s_name_logged = true;
                    logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix-name-ptrs "
                        "left=0x{:x} right=0x{:x}", a_context.actor_id, a_context.request, left_data, right_data);
                }
            }

            std::array<FilterRecord, 2> records{};
            records[0].name = strings->iLeftHandType;
            records[0].value = nq::MatrixHandMin;
            records[1].name = strings->iRightHandType;
            records[1].value = nq::MatrixHandMin;
            std::array<std::uint64_t, 4> filter = nq::make_resource_array_header(
                reinterpret_cast<std::uint64_t>(records.data()), 2, 2);

            std::size_t tested = 0;
            std::size_t hits = 0;
            RE::BSFixedString project_copy(a_project);
            RE::BSFixedString event_copy(a_event);
            for (std::int32_t left = nq::MatrixHandMin; left <= nq::MatrixHandMax; ++left)
            {
                records[0].value = left;
                for (std::int32_t right = nq::MatrixHandMin; right <= nq::MatrixHandMax; ++right)
                {
                    records[1].value = right;
                    std::array<std::uint64_t, 4> out{};
                    init_resource_list(reinterpret_cast<void*>(reinterpret_cast<std::byte*>(out.data()) + 0x18));
                    bool hit = false;
                    try
                    {
                        hit = query_project_resources(reinterpret_cast<void*>(a_table),
                            &project_copy, &event_copy, filter.data(), out.data());
                    }
                    catch (...)
                    {
                        hit = false;
                        logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix "
                            "left={} right={} outcome=exception", a_context.actor_id, a_context.request,
                            left, right);
                    }
                    ++tested;
                    if (hit)
                    {
                        ++hits;
                        const auto* const data = reinterpret_cast<ResourceIdRecord const*>(out[1]);
                        const std::uint32_t count = static_cast<std::uint32_t>(out[3] & 0xFFFFFFFFu);
                        logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix "
                            "left={} right={} hit=true count={} ids=[{}]",
                            a_context.actor_id, a_context.request, left, right, count,
                            format_resource_ids(data, count));
                    }
                    free_resource_list(reinterpret_cast<void*>(out.data()));
                }
            }
            logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix-summary "
                "event='{}' dobj={} tested={} hits={}",
                a_context.actor_id, a_context.request, event_key, a_requested, tested, hits);
        }

        std::string_view form_name(RE::TESForm const* a_form) noexcept
        {
            if (!a_form)
                return {};
            const char* const name = a_form->GetName();
            return name ? std::string_view(name) : std::string_view{};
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

        // The 675 variables the winning IDLE trees use. Only names are read; nothing is written.
        constexpr auto Watch_Names = std::array<std::string_view, 3>{
            "bWantMountedWeaponAnims",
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

        std::int8_t hand_type(RE::Actor& a_source, bool a_left, std::uint32_t a_form_id)
        {
            if (a_form_id != 0)
                return equipped_type(RE::TESForm::LookupByID(a_form_id));
            const auto source = a_left ? RE::MagicSystem::CastingSource::kLeftHand : RE::MagicSystem::CastingSource::kRightHand;
            RE::MagicCaster* const caster = a_source.GetMagicCaster(source);
            return equipped_type(caster ? caster->currentSpell : nullptr);
        }
    }

    void probe_resource_query(NativeQueryProbeContext const& a_context, RE::Actor& a_source,
        std::uint32_t a_requested, std::string const& a_event_text,
        RE::BSFixedString const& a_event);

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

        RE::BGSDefaultObjectManager* const manager = RE::BGSDefaultObjectManager::GetSingleton();
        if (!manager || !readable(manager, sizeof(RE::BGSDefaultObjectManager)))
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=gate admitted=false reason=default-object-manager-missing",
                a_context.actor_id, a_context.request);
            return;
        }

        // Match the default object to the request's intent: equip -> 81 force-equip, unequip
        // -> 68 sheath, draw/other -> 67 draw. 82 (shield change) has no IDLE tree and is not
        // probed until a shield transition is identified; 366 is refused by the policy gate.
        std::uint32_t requested = nq::DefaultObject_ActionDraw;
        if (a_context.action_kind == 3u)
            requested = nq::DefaultObject_ActionSheath;
        else if (a_context.action_kind == 2u)
            requested = nq::DefaultObject_ActionForceEquip;

        std::int32_t dobj_id = static_cast<std::int32_t>(requested);
        const nq::DefaultObjectAdmission admission = nq::admit_default_object(static_cast<std::uint32_t>(dobj_id));
        RE::TESForm* object = nullptr;
        if (admission.admitted)
            object = manager->GetObject(static_cast<std::size_t>(requested));
        const nq::DefaultObjectGate gate = nq::gate_default_object({ static_cast<std::uint32_t>(dobj_id),
            true, object != nullptr });
        if (!gate.proceed)
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} source-generation={} phase=gate "
                "dobj={} admitted=false reason={}", a_context.actor_id, a_context.request, a_context.source_generation,
                requested, gate.reason);
            return;
        }

        RE::BSFixedString event_out;
        bool resolved = false;
        try
        {
            resolved = resolve_event(&a_source, &dobj_id, &event_out);
        }
        catch (...)
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=call dobj={} outcome=exception",
                a_context.actor_id, a_context.request, requested);
            return;
        }

        const RE::BGSAction* const action = object ? object->As<RE::BGSAction>() : nullptr;
        const std::string_view action_editor = form_editor_id(object);
        const std::string event_text = resolved ? std::string(event_out.c_str() ? event_out.c_str() : "") : std::string();
        logger::info("ANIMATION NATIVE QUERY actor={:08x} request={} source-generation={} phase=default-object "
            "dobj={} object={} object-editor='{}' action-index={} resolved={} event='{}' "
            "action={} target={} bases='{}' "
            "panel-hands=({:08x},{:08x}) previous-hands=({:08x},{:08x}) "
            "source-drawn={} projected-drawn={} hand-override={} override-hands=({:08x},{:08x})",
            a_context.actor_id, a_context.request, a_context.source_generation, requested,
            object ? object->GetFormID() : 0, action_editor,
            action ? action->index : 0xFFFFFFFFu, resolved, event_text,
            a_context.action_name, "standing", "",
            a_context.current_hands[0], a_context.current_hands[1],
            a_context.previous_hands[0], a_context.previous_hands[1],
            a_context.source_drawn, a_context.projected_drawn, a_context.hand_override,
            a_context.override_hands[0], a_context.override_hands[1]);

        if (!resolved)
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=result dobj={} outcome=unresolved "
                "event-out-discarded=true", a_context.actor_id, a_context.request, requested);
            return;
        }

        // Condition sources the engine tree reads. 597 reads the AIProcess equipment slots
        // (engine order left 0 / right 1); the values below are the panel-side classification
        // of the same equipped forms. 664 reads HighProcessData's two signed shorts and is not
        // read directly here (no validated accessor); the panel-side S0 replaced values are
        // reported separately as the 2a virtual context.
        const std::int8_t right_type = hand_type(a_source, false, a_context.current_hands[0]);
        const std::int8_t left_type = hand_type(a_source, true, a_context.current_hands[1]);
        RE::ActorState* const state = a_source.AsActorState();
        const RE::WEAPON_STATE weapon_state = state ? state->GetWeaponState() : RE::WEAPON_STATE::kSheathed;
        RE::hkbBehaviorGraph const* behavior = nullptr;
        if (a_context.graph && a_context.graph->characterInstance.behaviorGraph)
            behavior = a_context.graph->characterInstance.behaviorGraph.get();
        const GraphWords words = read_named_words(behavior);
        logger::info("ANIMATION NATIVE QUERY actor={:08x} request={} phase=condition-sources "
            "597-left={} 597-right={} 101-weapon-state={} 101-drawn={} real-drawn={} "
            "675=[{}] 664-highprocess=unread panel-old-left={} panel-old-right={}",
            a_context.actor_id, a_context.request,
            static_cast<int>(left_type), static_cast<int>(right_type),
            static_cast<int>(weapon_state), state ? state->IsWeaponDrawn() : false, Util::actor_weapon_drawn(a_source),
            format_words(words),
            static_cast<int>(hand_type(a_source, true, a_context.previous_hands[1])),
            static_cast<int>(hand_type(a_source, false, a_context.previous_hands[0])));

        // 2a/2b panel-side virtual context. 43645 takes no virtual parameter: the virtual old
        // hand types and drawn bit are evaluated on the panel side with the same policy the
        // engine conditions use; the engine's real values are the 597/101 rows above. Nothing
        // is written to the player, the graph manager or any variable.
        const std::int8_t old_right = a_context.previous_hands[0] ?
            hand_type(a_source, false, a_context.previous_hands[0]) : nq::EquippedType_Unknown;
        const std::int8_t old_left = a_context.previous_hands[1] ?
            hand_type(a_source, true, a_context.previous_hands[1]) : nq::EquippedType_Unknown;
        logger::info("ANIMATION NATIVE QUERY actor={:08x} request={} phase=virtual-context "
            "virtual-old-right={} virtual-old-left={} virtual-drawn={} "
            "empty-vs-unknown={} old-right-absent={} old-right-eq-own={} old-right-eq-0={}",
            a_context.actor_id, a_context.request,
            static_cast<int>(old_right), static_cast<int>(old_left), state ? state->IsWeaponDrawn() : false,
            old_right == nq::EquippedType_Unknown && old_left == nq::EquippedType_Unknown,
            nq::replaced_type_is_absent(old_right),
            nq::replaced_type_matches_condition(false, old_right, static_cast<double>(old_right)),
            nq::replaced_type_matches_condition(false, old_right, 0.0));

        probe_resource_query(a_context, a_source, requested, event_text, event_out);
    }

    void probe_resource_query(NativeQueryProbeContext const& a_context, RE::Actor& a_source,
        std::uint32_t a_requested, std::string const& a_event_text, RE::BSFixedString const& a_event)
    {
        if (!native_query_resource_probe())
            return;
        if (!probe_runtime_allowed())
        {
            logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=gate admitted=false reason=unsupported-runtime",
                a_context.actor_id, a_context.request);
            return;
        }
        if (a_source.GetFormID() == 0 || !a_source.IsActor())
        {
            logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=gate admitted=false reason=source-invalid",
                a_context.actor_id, a_context.request);
            return;
        }

        // The project name is the source graph's own project field. It is used only as the
        // table key; the queried event and the real left/right hand types come from 43625.
        RE::BSFixedString project;
        if (a_context.graph && a_context.graph->projectName.c_str())
            project = a_context.graph->projectName;
        const nq::ResourceQueryAdmission resource_gate = nq::admit_resource_query(
            a_requested, project.c_str() != nullptr && project.c_str()[0] != 0, 0);
        if (!resource_gate.admitted)
        {
            logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=gate admitted=false reason={}",
                a_context.actor_id, a_context.request, resource_gate.reason);
            return;
        }

        // Mirror 13106's container: 0x20 bytes, data pointer at +0x08 and count at +0x18.
        std::array<std::uint64_t, 4> list{};
        init_resource_list(reinterpret_cast<void*>(reinterpret_cast<std::byte*>(list.data()) + 0x18));
        std::int32_t dobj_id = static_cast<std::int32_t>(a_requested);
        bool queried = false;
        try
        {
            queried = resolve_resources(&a_source, const_cast<RE::BSFixedString*>(&project), &dobj_id,
                reinterpret_cast<void*>(list.data()));
        }
        catch (...)
        {
            logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=call outcome=exception",
                a_context.actor_id, a_context.request);
            free_resource_list(reinterpret_cast<void*>(list.data()));
            return;
        }

        // Data pointer is +0x08; count is the dword at +0x18; elements are 12-byte IDs.
        const auto* const data = reinterpret_cast<ResourceIdRecord const*>(list[1]);
        const std::uint32_t count = static_cast<std::uint32_t>(list[3] & 0xFFFFFFFFu);
        std::string ids;
        if (data && count > 0 && count <= 64)
        {
            for (std::uint32_t i = 0; i < count; ++i)
            {
                char const ext0 = data[i].ext[0] ? data[i].ext[0] : '?';
                char const ext1 = data[i].ext[1] ? data[i].ext[1] : '?';
                if (!ids.empty())
                    ids += '|';
                ids += fmt::format("{:08x}:{}{}:{:08x}", data[i].file, ext0, ext1, data[i].dir);
            }
        }
        logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=result project='{}' "
            "event='{}' dobj={} queried={} count={} ids=[{}]",
            a_context.actor_id, a_context.request, project.c_str(), a_event_text.c_str(),
            a_requested, queried, count, ids);
        free_resource_list(reinterpret_cast<void*>(list.data()));

        // Stage-3A round-2 read-only diagnostics. The diag row and the one-shot project
        // dump run whenever the resource probe is entered; the synthetic hand-type matrix
        // additionally requires NativeQueryMatrixProbe (default off) and runs only when the
        // 43625 query returned queried=false. Everything below is observation only: it
        // reads the resource globals, walks the project map, and (opt-in) sweeps the
        // synthetic hand-type filter through the engine's pure-memory query chain. Nothing
        // is written to the player, graph, variables or any engine global.
        {
            const std::uintptr_t table =
                read_slot(static_cast<std::uintptr_t>(REL::ID(ResourceTableGlobalID).address()));
            const std::uintptr_t data_global =
                read_slot(static_cast<std::uintptr_t>(REL::ID(ResourceDataGlobalID).address()));
            const std::uintptr_t project_data = first_qword(&project);
            const std::uintptr_t event_data = first_qword(&a_event);
            const ProjectSlot slot = lookup_project_slot(table, project_data);
            std::int32_t record_count = -1;
            void* record_ptr = nullptr;
            if (table && readable(reinterpret_cast<void const*>(table), 0x38) && project_data)
            {
                // The first-level map key is the project BSFixedString's interned _data
                // pointer, compared by identity (32665: [rdi] qword vs [rcx] qword).
                // 32665 takes the filter as a pointer in r9 and writes the record count
                // through the sixth stack argument. Non-const local copies keep the
                // current strings alive without mutating them.
                RE::BSFixedString project_copy(project);
                RE::BSFixedString event_copy(a_event);
                std::array<std::uint64_t, 4> empty_filter{};
                try
                {
                    record_ptr = find_project_record(&project_copy, &event_copy,
                        reinterpret_cast<void*>(table + 0x08), empty_filter.data(), nullptr,
                        &record_count);
                }
                catch (...)
                {
                    logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=diag outcome=exception",
                        a_context.actor_id, a_context.request);
                    record_ptr = nullptr;
                }
            }
            logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=diag "
                "project-data=0x{:016x} event-data=0x{:016x} db=0x{:x} data-global=0x{:x} "
                "map-hit={} records={} record-ptr=0x{:x} record-hit={} slot-found={} reason={} "
                "buckets=0x{:x} bucket-count={} sentinel=0x{:x}",
                a_context.actor_id, a_context.request, project_data, event_data, table, data_global,
                record_count >= 0, record_count, reinterpret_cast<std::uintptr_t>(record_ptr),
                record_ptr != nullptr, slot.found, slot.reason,
                reinterpret_cast<std::uintptr_t>(slot.buckets), slot.bucket_count,
                reinterpret_cast<std::uintptr_t>(slot.sentinel));
            if (table && project_data)
            {
                dump_project_records(a_context, a_requested, project, slot);
                if (native_query_matrix_probe())
                {
                    if (!queried)
                        run_hand_matrix(a_context, a_requested, project, a_event, table,
                            project_data, event_data, queried);
                    else
                        logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix "
                            "skipped event='{}' dobj={} reason=already-queried",
                            a_context.actor_id, a_context.request, a_event_text, a_requested);
                }
            }
            else if (native_query_matrix_probe())
            {
                logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=matrix gate admitted=false "
                    "reason=table-or-project-missing table=0x{:x} project-data=0x{:x}",
                    a_context.actor_id, a_context.request, table, project_data);
            }
        }
    }
}
PLUGIN_NAMESPACE_END
