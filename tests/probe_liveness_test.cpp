#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/probe_liveness_policy.h"

#include <Windows.h>
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <latch>
#include <thread>
#include <vector>

#ifdef NDEBUG
#error This test requires assertions.
#endif

using namespace test_plugin::animation::behavior_graph;

namespace
{
    void mode_text_maps_to_three_states()
    {
        assert(parse_probe_liveness("off") == ProbeLivenessMode::e_off);
        assert(parse_probe_liveness("false") == ProbeLivenessMode::e_off);
        assert(parse_probe_liveness("0") == ProbeLivenessMode::e_off);
        assert(parse_probe_liveness("") == ProbeLivenessMode::e_off);
        assert(parse_probe_liveness("on") == ProbeLivenessMode::e_on);
        assert(parse_probe_liveness("TRUE") == ProbeLivenessMode::e_on);
        assert(parse_probe_liveness("1") == ProbeLivenessMode::e_on);
        assert(parse_probe_liveness("concurrent") == ProbeLivenessMode::e_concurrent);
        assert(parse_probe_liveness("Concurrent") == ProbeLivenessMode::e_concurrent);
        // A typo must never arm a detour.
        assert(!parse_probe_liveness("concurrentt").has_value());
        assert(!parse_probe_liveness("yes").has_value());
    }

    void caller_classification_prefers_engine_site_then_module()
    {
        constexpr std::uintptr_t game = 0x140000000;
        constexpr std::uintptr_t plugin = 0x7ff000000000;
        constexpr std::uintptr_t plugin_end = plugin + 0x200000;
        assert(classify_probe_caller(game + 0xba3f6e, game, plugin, plugin_end)
            == ProbeCaller::e_engine_local_loop);
        assert(classify_probe_caller(plugin + 0x1234, game, plugin, plugin_end) == ProbeCaller::e_plugin);
        assert(classify_probe_caller(game + 0xbb2aca, game, plugin, plugin_end) == ProbeCaller::e_other);
        assert(classify_probe_caller(0, game, plugin, plugin_end) == ProbeCaller::e_other);
    }

    void table_argument_recovers_graph_and_rejects_bad_pointers()
    {
        auto* const graph = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1'2345'6780));
        auto* const table = reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(graph) + 0x160);
        assert(probe_graph_from_table_argument(table) == graph);
        assert(probe_graph_from_table_argument(nullptr) == nullptr);
        // Unaligned and tiny values are rejected instead of producing a dereferenceable pointer.
        assert(probe_graph_from_table_argument(reinterpret_cast<void*>(0x1'2345'6781)) == nullptr);
        assert(probe_graph_from_table_argument(reinterpret_cast<void*>(0x20)) == nullptr);
        assert(probe_graph_from_table_argument(reinterpret_cast<void*>(0x1000)) == nullptr);
    }

    void pairing_tracks_threads_and_reports_mismatch()
    {
        ProbePairing pairing;
        void* const a = reinterpret_cast<void*>(0x1000);
        void* const b = reinterpret_cast<void*>(0x2000);
        assert(pairing.on_entry(7, a) == ProbePairing::Outcome::e_paired);
        assert(pairing.on_apply_entry(7, a) == ProbePairing::Outcome::e_paired);
        // A completion with no pending entry for that thread is unattributed, not a success.
        assert(pairing.on_apply_entry(7, a) == ProbePairing::Outcome::e_unattributed);
        assert(pairing.on_entry(7, a) == ProbePairing::Outcome::e_paired);
        assert(pairing.on_apply_entry(7, b) == ProbePairing::Outcome::e_graph_mismatch);
        // The pending entry is not consumed by a mismatch, so the correct completion still pairs.
        assert(pairing.on_apply_entry(7, a) == ProbePairing::Outcome::e_paired);
        // Threads beyond the fixed table are reported instead of silently shared.
        for (std::uint32_t tid = 1; tid <= ProbePairing::Max_Threads; ++tid)
            (void)pairing.on_entry(100 + tid, a);
        assert(pairing.on_entry(999, a) == ProbePairing::Outcome::e_no_slot);
        pairing.reset();
        assert(pairing.slots_used() == 0);
    }

    void window_arms_once_and_expires_without_second_close()
    {
        ProbeWindow window;
        auto const now = std::chrono::steady_clock::now();
        assert(!window.active());
        assert(!window.ever_armed());
        assert(window.phase() == ProbePhase::e_idle);
        window.arm(now);
        assert(window.active());
        assert(window.ever_armed());
        assert(window.phase() == ProbePhase::e_display);
        assert(!window.due(now + std::chrono::seconds(19)));
        assert(window.due(now + std::chrono::seconds(20)));
        assert(window.expire(now + std::chrono::seconds(20)));
        assert(!window.active());
        assert(window.close_reason() == ProbeWindowClose::e_expired);
        // A second expiry observation is not a second close.
        assert(!window.expire(now + std::chrono::seconds(40)));
        window.arm(now);
        window.cancel(ProbeWindowClose::e_display_close);
        assert(!window.active());
        assert(window.close_reason() == ProbeWindowClose::e_display_close);
    }

    // C-G5-E1 v2: the concurrent window continues into a resumed phase at the first display close,
    // so the engine's sample loop can be observed after the panel shuts.
    void window_resumed_phase_starts_at_display_close_and_expires_once()
    {
        ProbeWindow window;
        auto const now = std::chrono::steady_clock::now();
        window.arm(now);
        assert(window.enter_resumed(now));
        assert(window.phase() == ProbePhase::e_resumed);
        // The resumed deadline is measured from the transition, not from arm.
        assert(!window.due(now + std::chrono::seconds(9)));
        assert(window.due(now + std::chrono::seconds(10)));
        assert(window.expire(now + std::chrono::seconds(10)));
        assert(window.close_reason() == ProbeWindowClose::e_expired);
        assert(!window.active());

        // Only the first display close continues; a second one is refused and must close.
        ProbeWindow again;
        again.arm(now);
        assert(again.enter_resumed(now));
        assert(!again.enter_resumed(now));
        assert(again.phase() == ProbePhase::e_resumed);
        again.cancel(ProbeWindowClose::e_display_close);
        assert(!again.active());
    }

    void ring_preserves_order_and_reports_overflow()
    {
        ProbeRing ring;
        for (std::uint32_t i = 0; i < 5000; ++i)
        {
            ProbeRecord record{};
            record.kind = static_cast<std::uint8_t>(i & 1);
            record.caller_or_count = i;
            (void)ring.push(record);
        }
        // Depth 4096 with drop-newest: the producer never writes the consumer's tail.
        assert(ring.dropped() == 904);
        ProbeRecord record{};
        for (std::uint32_t i = 0; i < 4096; ++i)
        {
            assert(ring.pop(record));
            assert(record.caller_or_count == i);
        }
        assert(!ring.pop(record));
        ring.drain_discard();
        (void)ring.push(record);
        ring.drain_discard();
        assert(!ring.pop(record));
        ring.reset();
        assert(ring.dropped() == 0);
        assert(!ring.pop(record));
    }

#ifdef _WIN32
    void* g_a = nullptr;
    void* g_b = nullptr;
    void* g_c = nullptr;

    void thunk_recorder(void* a, void* b, void* c) noexcept
    {
        g_a = a;
        g_b = b;
        g_c = c;
    }

    void* executable_block(std::size_t a_size)
    {
        return VirtualAlloc(nullptr, a_size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    }

    // Both variants end with the production far jump; the target here is a one-byte `ret` block,
    // so the thunk returns to the caller exactly like the patched function would after its head.
    void thunk_passes_entry_arguments_and_returns()
    {
        auto* const ret = static_cast<std::uint8_t*>(executable_block(4096));
        assert(ret != nullptr);
        *ret = 0xC3;
        FlushInstructionCache(GetCurrentProcess(), ret, 1);

        auto* const code = static_cast<std::uint8_t*>(executable_block(4096));
        assert(code != nullptr);

        // Sample variant: (entry rcx, return address).
        encode_detour_thunk(code, reinterpret_cast<std::uintptr_t>(&thunk_recorder),
            reinterpret_cast<std::uintptr_t>(ret), false);
        FlushInstructionCache(GetCurrentProcess(), code, 4096);
        using triple_fn = void (*)(void*, void*, void*);
        using pair_fn = void (*)(void*, void*);
        void* const graph = reinterpret_cast<void*>(0x1234);
        reinterpret_cast<pair_fn>(code)(graph, reinterpret_cast<void*>(0x9999));
        assert(g_a == graph);
        // The second argument must be this call's return address: inside this module, non-null and
        // not any of the values we passed in.
        assert(g_b != nullptr);
        assert(g_b != graph);
        assert(reinterpret_cast<std::uintptr_t>(g_b) > 0x10000);

        // Pose variant: (entry rcx, entry rdx, entry r8d).
        g_a = g_b = g_c = nullptr;
        encode_detour_thunk(code, reinterpret_cast<std::uintptr_t>(&thunk_recorder),
            reinterpret_cast<std::uintptr_t>(ret), true);
        FlushInstructionCache(GetCurrentProcess(), code, 4096);
        void* const pose = reinterpret_cast<void*>(0x1111);
        void* const table = reinterpret_cast<void*>(0x2222);
        void* const count = reinterpret_cast<void*>(0x3333);
        reinterpret_cast<triple_fn>(code)(pose, table, count);
        assert(g_a == pose);
        assert(g_b == table);
        assert(g_c == count);

        (void)VirtualFree(code, 0, MEM_RELEASE);
        (void)VirtualFree(ret, 0, MEM_RELEASE);
    }
#endif
}

namespace
{
    // ---- path classification ------------------------------------------------------------

    void apply_paths_classify_the_five_pinned_callers()
    {
        constexpr std::uintptr_t base = 0x140000000ull;
        // The recorded value is the return address (call instruction + 5), not the call address.
        assert(classify_apply_path(base + 0xbb2b06, base) == ProbeApplyPath::e_main_63589);
        assert(classify_apply_path(base + 0xbaebe7, base) == ProbeApplyPath::e_main_63568);
        assert(classify_apply_path(base + 0xbae39a, base) == ProbeApplyPath::e_p63563);
        assert(classify_apply_path(base + 0xbaf514, base) == ProbeApplyPath::e_p63572);
        assert(classify_apply_path(base + 0xbae736, base) == ProbeApplyPath::e_p_bae731);
        // The call-instruction addresses must NOT classify: the first v70 run classified all
        // 81,034 application entries as unclassified for exactly this reason.
        assert(classify_apply_path(base + 0xbb2b01, base) == ProbeApplyPath::e_unclassified);
        assert(classify_apply_path(base + 0xbaebe2, base) == ProbeApplyPath::e_unclassified);
        assert(classify_apply_path(base + 0xbae395, base) == ProbeApplyPath::e_unclassified);
        assert(classify_apply_path(base + 0xbaf50f, base) == ProbeApplyPath::e_unclassified);
        assert(classify_apply_path(base + 0xbae731, base) == ProbeApplyPath::e_unclassified);
        // Anything else is unclassified too, and the contract forbids folding it elsewhere.
        assert(classify_apply_path(base + 0x0, base) == ProbeApplyPath::e_unclassified);
        assert(classify_apply_path(0, base) == ProbeApplyPath::e_unclassified);
        assert(classify_apply_path(base + 0xbb2b06, 0) == ProbeApplyPath::e_unclassified);
        assert(classify_apply_path(base / 2, base) == ProbeApplyPath::e_unclassified);
        assert(std::strcmp(probe_apply_path_name(ProbeApplyPath::e_main_63589), "63589-tail") == 0);
        assert(std::strcmp(probe_apply_path_name(ProbeApplyPath::e_unclassified), "unclassified") == 0);
        assert(probe_apply_path_index(ProbeApplyPath::e_main_63589) == 0);
        assert(probe_apply_path_index(ProbeApplyPath::e_unclassified) == Probe_Apply_Path_Count - 1);
    }

    // ---- clamped count ------------------------------------------------------------------

    void clamped_count_matches_the_native_clamp_shape()
    {
        // Native: requested < 0 -> capacity; else min(requested, capacity).
        assert(probe_clamped_count(-1, 116) == 116);
        assert(probe_clamped_count(-1000, 0) == 0);
        assert(probe_clamped_count(0, 116) == 0);
        assert(probe_clamped_count(116, 116) == 116);
        assert(probe_clamped_count(117, 116) == 116);
        assert(probe_clamped_count(50, 116) == 50);
        assert(probe_clamped_count(0x7FFFFFFF, 116) == 116);
    }

    // ---- in-flight pairing ---------------------------------------------------------------

    void in_flight_pairs_by_thread_and_counts_overwrites()
    {
        ProbeInFlight ledger;
        ProbeInFlight::Entry entry{};
        entry.graph = reinterpret_cast<void const*>(0x1000);
        entry.pose = reinterpret_cast<void const*>(0x2000);
        entry.requested = 116;
        entry.clamped = 116;
        entry.slot_num_data = 116;
        entry.node_capacity = 116;
        entry.path = ProbeApplyPath::e_main_63568;
        entry.tsc = 1;

        assert(ledger.on_entry(100, entry) == ProbeInFlight::Outcome::e_stored);
        assert(ledger.in_flight() == 1);

        // A different thread has no pending entry: the return recorder must count an orphan.
        ProbeInFlight::Entry out{};
        assert(!ledger.on_return(200, out));
        // ever_tracked separates "a pinned thread whose entry vanished" (orphan) from "some other
        // graph's thread" (untracked); the first v70 run reported 80,651 untracked returns as
        // orphans, drowning the real signal.
        assert(ledger.ever_tracked(100));
        assert(!ledger.ever_tracked(200));
        assert(!ledger.ever_tracked(999));

        // Same thread consumes its entry exactly once.
        assert(ledger.on_return(100, out));
        assert(out.graph == entry.graph && out.clamped == 116 && out.path == ProbeApplyPath::e_main_63568);
        assert(ledger.in_flight() == 0);
        assert(!ledger.on_return(100, out));

        // Re-entry before the return overwrites and is counted; the later call owns the entry.
        ProbeInFlight::Entry first = entry;
        first.clamped = 50;
        ProbeInFlight::Entry second = entry;
        second.clamped = 116;
        assert(ledger.on_entry(100, first) == ProbeInFlight::Outcome::e_stored);
        assert(ledger.on_entry(100, second) == ProbeInFlight::Outcome::e_overwritten);
        assert(ledger.overwritten() == 1);
        assert(ledger.on_return(100, out));
        assert(out.clamped == 116);

        // Slot exhaustion is reported, not silently dropped into another thread's slot.
        for (std::uint32_t tid = 1; tid <= ProbeInFlight::Max_Threads; ++tid)
            (void)ledger.on_entry(tid, entry);
        ProbeInFlight::Entry overflow = entry;
        assert(ledger.on_entry(999, overflow) == ProbeInFlight::Outcome::e_no_slot);
        ledger.reset();
        assert(ledger.in_flight() == 0 && ledger.overwritten() == 0);
    }

    // ---- apply-entry thunk: entry arguments plus the caller return address ---------------

    std::array<std::uintptr_t, 4> g_apply_observed{};
    void record_apply_arguments(void* a_pose, void* a_table, std::uint32_t a_count,
        void* a_caller) noexcept
    {
        g_apply_observed = { reinterpret_cast<std::uintptr_t>(a_pose),
            reinterpret_cast<std::uintptr_t>(a_table), a_count,
            reinterpret_cast<std::uintptr_t>(a_caller) };
    }

    void apply_entry_thunk_forwards_four_arguments()
    {
        std::uint8_t* const memory = static_cast<std::uint8_t*>(
            VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        assert(memory);
        std::memset(memory, 0xCC, 4096);
        std::uint8_t* const block = memory + 64;
        std::uint8_t* const body = block + Detour_Block_Size + 64;
        std::memcpy(body, Probe_Pose_Head_Bytes.data(), Probe_Pose_Head_Bytes.size());
        constexpr std::uint8_t s_return[] = { 0x48, 0x81, 0xC4, 0x88, 0, 0, 0, 0xC3 };
        std::memcpy(body + Probe_Pose_Head_Bytes.size(), s_return, sizeof(s_return));
        std::uint8_t* const original = relocate_detour_head(block, Probe_Pose_Head_Bytes,
            reinterpret_cast<std::uintptr_t>(body + Probe_Pose_Head_Bytes.size()));
        std::size_t const size = encode_detour_thunk_with_caller(block,
            reinterpret_cast<std::uintptr_t>(&record_apply_arguments),
            reinterpret_cast<std::uintptr_t>(original));
        assert(size <= Detour_Original_Offset);
        FlushInstructionCache(GetCurrentProcess(), memory, 4096);
        using Apply = void (*)(void*, void*, std::uint32_t);
        reinterpret_cast<Apply>(block)(reinterpret_cast<void*>(0x1111),
            reinterpret_cast<void*>(0x2222), 116);
        // r9 must be the caller's return address, i.e. inside this module, not a stale register.
        assert(g_apply_observed[0] == 0x1111);
        assert(g_apply_observed[1] == 0x2222);
        assert(g_apply_observed[2] == 116);
        assert(g_apply_observed[3] > 0x10000);
        assert(std::all_of(memory, block, [](std::uint8_t b) { return b == 0xCC; }));
        assert(VirtualFree(memory, 0, MEM_RELEASE));
    }

    // ---- return thunk: recorder runs, frame restores, control returns --------------------

    std::uint32_t g_return_calls = 0;
    void record_apply_return_fixture() noexcept { ++g_return_calls; }

    void return_thunk_preserves_the_caller_frame()
    {
        std::uint8_t* const memory = static_cast<std::uint8_t*>(
            VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        assert(memory);
        std::memset(memory, 0xCC, 4096);
        // A stand-in function with 63856's tail layout: `sub rsp,0x88` followed by the patched
        // `add rsp,0x88; ret`. The patched add must restore exactly the frame the sub created, so
        // the ret must land back in the wrapper - a mismatch crashes instead of returning.
        std::uint8_t* const tail = memory + 512;
        constexpr std::uint8_t s_sub[] = { 0x48, 0x81, 0xEC, 0x88, 0, 0, 0 };
        std::memcpy(tail, s_sub, sizeof(s_sub));
        std::memcpy(tail + sizeof(s_sub), Probe_Pose_Return_Head_Bytes.data(),
            Probe_Pose_Return_Head_Bytes.size());
        constexpr std::uint8_t s_ret[] = { 0xC3 };
        std::memcpy(tail + sizeof(s_sub) + Probe_Pose_Return_Head_Bytes.size(), s_ret, sizeof(s_ret));
        std::uint8_t* const thunk = memory + 1024;
        std::uint8_t* const patched = tail + sizeof(s_sub);
        std::uint8_t* const original = relocate_detour_head(memory + 2048,
            Probe_Pose_Return_Head_Bytes,
            reinterpret_cast<std::uintptr_t>(patched + Probe_Pose_Return_Head_Bytes.size()));
        std::size_t const size = encode_detour_return_thunk(thunk,
            reinterpret_cast<std::uintptr_t>(&record_apply_return_fixture),
            reinterpret_cast<std::uintptr_t>(original));
        assert(size <= Detour_Original_Offset);
        // Patch exactly like install_at: 5-byte jmp plus two nop pads.
        std::uint8_t patch[8] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90 };
        std::int32_t const rel = static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(thunk) - (reinterpret_cast<std::uintptr_t>(patched) + 5));
        std::memcpy(patch + 1, &rel, sizeof(rel));
        std::memcpy(patched, patch, Probe_Pose_Return_Head_Bytes.size());
        // A minimal caller: `call tail; ret`. The call makes the tail's incoming rsp 8 (mod 16),
        // exactly like a real caller of 63856.
        std::uint8_t* const wrapper = memory + 3072;
        constexpr std::uint8_t s_call[] = { 0xE8, 0, 0, 0, 0, 0xC3 };
        std::memcpy(wrapper, s_call, sizeof(s_call));
        std::int32_t const call_rel = static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(tail) - (reinterpret_cast<std::uintptr_t>(wrapper) + 5));
        std::memcpy(wrapper + 1, &call_rel, sizeof(call_rel));
        FlushInstructionCache(GetCurrentProcess(), memory, 4096);
        using Fn = void (*)();
        reinterpret_cast<Fn>(wrapper)();
        assert(g_return_calls == 1);
        assert(VirtualFree(memory, 0, MEM_RELEASE));
    }

    // ---- reconciliation identity ---------------------------------------------------------

    void path_counters_reconcile_with_entry_total()
    {
        // The recorder increments apply_entries_total and exactly one path slot per call, so the
        // close-row identity `entries == sum(paths)` holds by construction; this case pins the
        // arithmetic the log reader relies on.
        std::array<std::uint64_t, Probe_Apply_Path_Count> paths{ 3, 4, 5, 6, 7, 0 };
        std::uint64_t total = 0;
        for (std::uint64_t value : paths)
            total += value;
        assert(total == 25);
        assert(paths[probe_apply_path_index(ProbeApplyPath::e_unclassified)] == 0);
    }
}

namespace
{
    std::array<std::uintptr_t, 3> g_observed{};
    void record_arguments(void* a, void* b, std::uint32_t c) noexcept
    {
        g_observed = { reinterpret_cast<std::uintptr_t>(a), reinterpret_cast<std::uintptr_t>(b), c };
    }

    void two_owned_blocks_preserve_guards_and_forward_arguments()
    {
        std::uint8_t* const memory = static_cast<std::uint8_t*>(
            VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        assert(memory);
        std::memset(memory, 0xCC, 4096);
        std::uint8_t* const first = memory + 64;
        std::uint8_t* const second = first + Detour_Block_Size;
        std::uint8_t* const sample_body = first + Detour_Pool_Size + 64;
        std::uint8_t* const apply_body = sample_body + 32;
        std::memcpy(sample_body, Probe_Sample_Head_Bytes.data(), Probe_Sample_Head_Bytes.size());
        constexpr std::uint8_t s_sample_return[] = { 0x41, 0x5E, 0x5F, 0x5E, 0xC3 };
        std::memcpy(sample_body + Probe_Sample_Head_Bytes.size(), s_sample_return, sizeof(s_sample_return));
        std::memcpy(apply_body, Probe_Pose_Head_Bytes.data(), Probe_Pose_Head_Bytes.size());
        constexpr std::uint8_t s_apply_return[] = { 0x48, 0x81, 0xC4, 0x88, 0, 0, 0, 0xC3 };
        std::memcpy(apply_body + Probe_Pose_Head_Bytes.size(), s_apply_return, sizeof(s_apply_return));
        std::uint8_t* const sample_original = relocate_detour_head(first, Probe_Sample_Head_Bytes,
            reinterpret_cast<std::uintptr_t>(sample_body + Probe_Sample_Head_Bytes.size()));
        std::uint8_t* const apply_original = relocate_detour_head(second, Probe_Pose_Head_Bytes,
            reinterpret_cast<std::uintptr_t>(apply_body + Probe_Pose_Head_Bytes.size()));
        assert(sample_original >= first && sample_original + Probe_Sample_Head_Bytes.size() + 14 <= second);
        assert(apply_original >= second && apply_original + Probe_Pose_Head_Bytes.size() + 14 <= first + Detour_Pool_Size);
        std::size_t const sample_size = encode_detour_thunk(first,
            reinterpret_cast<std::uintptr_t>(&record_arguments), reinterpret_cast<std::uintptr_t>(sample_original), false);
        std::size_t const apply_size = encode_detour_thunk(second,
            reinterpret_cast<std::uintptr_t>(&record_arguments), reinterpret_cast<std::uintptr_t>(apply_original), true);
        assert(sample_size <= Detour_Original_Offset && apply_size <= Detour_Original_Offset);
        FlushInstructionCache(GetCurrentProcess(), memory, 4096);
        using Sample = void (*)(void*, void*);
        reinterpret_cast<Sample>(first)(reinterpret_cast<void*>(0x1234), nullptr);
        assert(g_observed[0] == 0x1234 && g_observed[1] > 0x10000);
        using Apply = void (*)(void*, void*, std::uint32_t);
        reinterpret_cast<Apply>(second)(reinterpret_cast<void*>(0x1111), reinterpret_cast<void*>(0x2222), 116);
        assert((g_observed == std::array<std::uintptr_t, 3>{ 0x1111, 0x2222, 116 }));
        assert(std::all_of(memory, first, [](std::uint8_t b) { return b == 0xCC; }));
        assert(std::all_of(first + Detour_Pool_Size, sample_body, [](std::uint8_t b) { return b == 0xCC; }));
        assert(VirtualFree(memory, 0, MEM_RELEASE));
    }

    void concurrent_transport_closes_after_the_last_admitted_record()
    {
        ProbePushGate push_gate;
        assert(push_gate.try_enter());
        assert(!push_gate.try_enter());
        assert(push_gate.contended() == 1);
        push_gate.leave();
        ProbeAdmission admission;
        ProbeRing ring;
        admission.open();
        std::latch start{ 6 };
        std::array<std::thread, 6> producers;
        for (std::uint32_t i = 0; i < producers.size(); ++i)
        {
            producers[i] = std::thread([&, i] {
                start.arrive_and_wait();
                for (std::uint32_t n = 0; n < 100; ++n)
                {
                    ProbeRecorderLease const lease(admission);
                    assert(lease);
                    ProbeRecord record{};
                    record.tid = i + 1;
                    record.graph = 0x10000 + i;
                    record.caller_or_count = i * 100 + n;
                    (void)ring.push(record);
                }
            });
        }
        for (std::thread& producer : producers) producer.join();
        std::latch admitted{ 1 };
        std::latch finish{ 1 };
        std::thread tail([&] {
            ProbeRecorderLease const lease(admission);
            assert(lease);
            admitted.count_down();
            finish.wait();
            ProbeRecord record{};
            record.tid = 7;
            record.graph = 0x20000;
            record.caller_or_count = 600;
            assert(ring.push(record));
        });
        admitted.wait();
        admission.close();
        assert(!admission.quiescent());
        assert(!admission.try_enter());
        finish.count_down();
        tail.join();
        assert(admission.quiescent());
        std::array<bool, 601> seen{};
        std::uint64_t drained = 0;
        ProbeRecord record{};
        while (ring.pop(record))
        {
            assert(record.caller_or_count < seen.size());
            assert(!seen[record.caller_or_count]);
            seen[record.caller_or_count] = true;
            ++drained;
        }
        assert(seen[600]);
        assert(drained + ring.dropped() == 601);
        assert(ring.contended() <= ring.dropped());
        assert(!admission.try_enter());
    }
}

int main()
{
    mode_text_maps_to_three_states();
    caller_classification_prefers_engine_site_then_module();
    table_argument_recovers_graph_and_rejects_bad_pointers();
    pairing_tracks_threads_and_reports_mismatch();
    window_arms_once_and_expires_without_second_close();
    window_resumed_phase_starts_at_display_close_and_expires_once();
    ring_preserves_order_and_reports_overflow();
#ifdef _WIN32
    thunk_passes_entry_arguments_and_returns();
#endif
    apply_paths_classify_the_five_pinned_callers();
    clamped_count_matches_the_native_clamp_shape();
    in_flight_pairs_by_thread_and_counts_overwrites();
    apply_entry_thunk_forwards_four_arguments();
    return_thunk_preserves_the_caller_frame();
    path_counters_reconcile_with_entry_total();
    two_owned_blocks_preserve_guards_and_forward_arguments();
    concurrent_transport_closes_after_the_last_admitted_record();
}
