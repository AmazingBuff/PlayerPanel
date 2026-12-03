//
// Created by AmazingBuff on 2026/12/03.
//
#include "animation/behavior_graph/variable_write_probe.h"

#include "animation/behavior_graph/variable_write_probe_policy.h"
#include "animation/settings.h"

#include "RE/B/BSFixedString.h"
#include "REL/Relocation.h"

#include <Windows.h>
#include <detours/detours.h>
#include <intrin.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    namespace
    {
        // AE32886: IAnimationGraphManagerHolder::SetGraphVariableInt. Prologue
        //   44 89 44 24 18   mov [rsp+18h], r8d
        //   48 83 ec 28      sub rsp, 28h
        // Both instructions are RIP-independent and end exactly at +9, so the patch covers the
        // whole verified head with no partially displaced instruction.
        constexpr std::uintptr_t Set_Graph_Variable_Int_Rva = 0x54B7B0;
        constexpr std::array<std::uint8_t, 9> Set_Graph_Variable_Int_Head{
            0x44, 0x89, 0x44, 0x24, 0x18, 0x48, 0x83, 0xEC, 0x28
        };

        // The signature keeps r8d (the value) as a plain int; the name is the second argument and
        // the graph-manager holder is `this`.
        using SetGraphVariableInt = void (*)(void* a_holder, RE::BSFixedString const& a_name, std::int32_t a_value);

        // The return-address chain is captured shallow on purpose: the reader has to decide
        // between "the draw handler wrote it" (0x7B803E) and "the item-equipped path cleared it"
        // (0x66BA85), and both are one frame above the setter. Deeper frames add noise without
        // answering that question.
        constexpr std::size_t Stack_Frames = 6;
        constexpr std::uint32_t Line_Budget = 4000;

        struct Record
        {
            std::uint64_t tsc;
            std::int32_t value;
            void* holder;
            std::array<void*, Stack_Frames> frames;
            std::array<char, 64> name;
        };

        struct State
        {
            std::atomic<bool> installed{ false };
            std::atomic<bool> attempted{ false };
            std::atomic<std::uint32_t> seen{ 0 };
            std::atomic<std::uint32_t> matched{ 0 };
            std::atomic<std::uint32_t> dropped{ 0 };
            std::atomic<std::uint32_t> lines{ 0 };
            SetGraphVariableInt original{ nullptr };
        };

        State& state()
        {
            static State s_state;
            return s_state;
        }

        std::uint64_t tsc_now() noexcept
        {
            return static_cast<std::uint64_t>(__rdtsc());
        }

        // Walks the current stack for up to Stack_Frames return addresses. Walking is safe here
        // because the detour runs on the game thread under the engine's own frame; the walk is
        // bounded, never dereferences a candidate address, and stops at the first slot that is
        // not a plausible code pointer. The reader only needs the two call sites the 2026-12-03
        // disassembly named (draw handler 0x7B803E, item-equipped 0x66BA85), both one frame up.
        // v168 fix: the first run logged frames=[0,0,0,0,0,0] for every write. Two mistakes.
        // The filter was hardcoded to 0x140000000..0x141800000, but the game is ASLR-relocated -
        // the install line shows the setter at 0x7ff6b001b7b0 - so every candidate was rejected.
        // And _AddressOfReturnAddress() points at this function's own incoming return slot, so the
        // scan has to start one slot above it to reach the hoisted frame's caller.
        //
        // The range now comes from the loaded module, and the scan starts at the detour's direct
        // caller. Only two call sites matter (draw handler 0x7B803E, item-equipped 0x66BA85), both
        // one frame above the setter, so a shallow, bounded walk is enough and never dereferences
        // a candidate.
        void capture_stack(std::array<void*, Stack_Frames>& a_frames) noexcept
        {
            auto const& module = REL::Module::get();
            // REL::Segment::Name::textx is the executable code segment (the enum is unscoped and
            // the member is named textx, not text).
            std::uintptr_t const text = module.segment(REL::Segment::textx).address();
            std::size_t const text_size = module.segment(REL::Segment::textx).size();
            std::uintptr_t const text_end = text + text_size;
            auto const in_module = [text, text_end](void const* a_candidate)
            {
                auto const value = reinterpret_cast<std::uintptr_t>(a_candidate);
                return value >= text && value < text_end;
            };

            std::size_t found = 0;
            // The immediate caller is exact and always present.
            void* const caller = _ReturnAddress();
            if (in_module(caller))
                a_frames[found++] = caller;

            // Then walk the stack for the frames above it. The walk is bounded and each candidate
            // is range-checked before it is recorded, so a garbage slot is skipped rather than
            // followed.
            void* const* const stack = static_cast<void* const*>(_AddressOfReturnAddress());
            for (std::size_t i = 1; i < 96 && found < Stack_Frames; ++i)
            {
                void* const candidate = stack[i];
                if (!in_module(candidate))
                    continue;
                a_frames[found++] = candidate;
            }
        }

        // The detour runs on the game thread inside the setter. It copies the name, the value and
        // the caller chain into a local record and formats only when the name is watched; nothing
        // here allocates or calls back into the engine.
        void record_write(void* a_holder, RE::BSFixedString const& a_name, std::int32_t a_value)
        {
            State& s = state();
            (void)s.seen.fetch_add(1, std::memory_order_relaxed);

            char const* const raw = a_name.c_str();
            if (!raw || !variable_write_name_watched(raw))
                return;

            if (s.lines.load(std::memory_order_relaxed) >= Line_Budget)
            {
                (void)s.dropped.fetch_add(1, std::memory_order_relaxed);
                return;
            }
            (void)s.lines.fetch_add(1, std::memory_order_relaxed);
            (void)s.matched.fetch_add(1, std::memory_order_relaxed);

            Record record{};
            record.tsc = tsc_now();
            record.value = a_value;
            record.holder = a_holder;
            capture_stack(record.frames);

            std::size_t const length = std::strlen(raw);
            std::size_t const copied = length < record.name.size() - 1 ? length : record.name.size() - 1;
            std::memcpy(record.name.data(), raw, copied);
            record.name[copied] = '\0';

            // Relative offsets, not absolute addresses: the reader compares against the static
            // call sites the 2026-12-03 disassembly named, and an ASLR-relocated absolute address
            // cannot be eyeballed against them.
            std::uintptr_t const base = REL::Module::get().base();
            const auto offset_of = [base](void* a_frame) -> std::uintptr_t
            {
                auto const value = reinterpret_cast<std::uintptr_t>(a_frame);
                return value ? value - base : 0;
            };
            logger::info("VARIABLE WRITE tsc={} holder={} name='{}' value={} "
                "frames-rva=[{:#x},{:#x},{:#x},{:#x},{:#x},{:#x}]",
                record.tsc, record.holder, record.name.data(), record.value,
                offset_of(record.frames[0]), offset_of(record.frames[1]), offset_of(record.frames[2]),
                offset_of(record.frames[3]), offset_of(record.frames[4]), offset_of(record.frames[5]));
        }

        void set_graph_variable_int_hook(void* a_holder, RE::BSFixedString const& a_name, std::int32_t a_value)
        {
            record_write(a_holder, a_name, a_value);
            state().original(a_holder, a_name, a_value);
        }
    }

    void install_variable_write_probe()
    {
        State& s = state();
        bool expected = false;
        if (!s.attempted.compare_exchange_strong(expected, true))
            return;
        if (!source_variable_write_probe())
        {
            logger::info("VARIABLE WRITE probe=off");
            return;
        }

        std::uintptr_t const address = REL::Module::get().base() + Set_Graph_Variable_Int_Rva;
        auto const* const head = reinterpret_cast<std::uint8_t const*>(address);
        if (std::memcmp(head, Set_Graph_Variable_Int_Head.data(), Set_Graph_Variable_Int_Head.size()) != 0)
        {
            s.installed.store(false);
            logger::warn("VARIABLE WRITE probe=unavailable reason=head-mismatch address={:#x}", address);
            return;
        }

        s.original = reinterpret_cast<SetGraphVariableInt>(address);
        LONG result = DetourTransactionBegin();
        if (result == NO_ERROR) result = DetourUpdateThread(GetCurrentThread());
        if (result == NO_ERROR) result = DetourAttach(reinterpret_cast<PVOID*>(&s.original),
            reinterpret_cast<PVOID>(&set_graph_variable_int_hook));
        if (result == NO_ERROR) result = DetourTransactionCommit();
        else DetourTransactionAbort();
        if (result != NO_ERROR)
        {
            s.installed.store(false);
            logger::warn("VARIABLE WRITE probe=unavailable reason=detour code={}", result);
            return;
        }
        logger::info("VARIABLE WRITE probe=installed address={:#x} watched={}",
            address, Variable_Write_Watch_Names.size());
    }

    bool variable_write_probe_active()
    {
        return state().installed.load(std::memory_order_relaxed);
    }

    VariableWriteCounters variable_write_probe_counters()
    {
        State const& s = state();
        return { s.seen.load(std::memory_order_relaxed), s.matched.load(std::memory_order_relaxed),
            s.dropped.load(std::memory_order_relaxed) };
    }

    void reset_variable_write_probe_counters()
    {
        State& s = state();
        s.seen.store(0, std::memory_order_relaxed);
        s.matched.store(0, std::memory_order_relaxed);
        s.dropped.store(0, std::memory_order_relaxed);
        s.lines.store(0, std::memory_order_relaxed);
    }

    bool variable_write_probe_watches(const char* a_name) noexcept
    {
        return variable_write_name_watched(a_name);
    }
}
PLUGIN_NAMESPACE_END
