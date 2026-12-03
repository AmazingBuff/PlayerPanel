//
// Created by AmazingBuff on 2026/12/04.
//
#include "animation/behavior_graph/child_sync_probe.h"

#include "animation/behavior_graph/child_sync_probe_policy.h"
#include "animation/settings.h"

#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbVariableValueSet.h"
#include "REL/Relocation.h"

#include <Windows.h>
#include <detours/detours.h>
#include <intrin.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    namespace
    {
        // hkbBehaviorReferenceGenerator::UpdateSync, vtable slot 0x19.
        // Prologue: mov [rsp+8], rbx ; push rdi ; sub rsp, 20h  (RIP-independent, ends at +5).
        constexpr std::uintptr_t Reference_Update_Sync_Rva = 0xACCE90;
        constexpr std::array<std::uint8_t, 5> Reference_Update_Sync_Head{ 0x48, 0x89, 0x5C, 0x24, 0x08 };

        // The words worth reporting: the selector input the whole question is about, plus the
        // two state words that moved alongside it in the 2026-12-03 world capture.
        constexpr std::array<std::string_view, 4> Watch_Names{
            "iRightHandType", "iRightHandEquipped", "IsEquipping", "currentDefaultState"
        };

        constexpr std::uint32_t Line_Budget = 3000;

        using UpdateSync = void (*)(void* a_reference, void* a_context, void* a_arg);

        struct State
        {
            std::atomic<bool> installed{ false };
            std::atomic<bool> attempted{ false };
            std::atomic<std::uint32_t> syncs{ 0 };
            std::atomic<std::uint32_t> named{ 0 };
            std::atomic<std::uint32_t> dropped{ 0 };
            std::atomic<std::uint32_t> lines{ 0 };
            std::atomic<bool> null_logged{ false };
            std::atomic<std::uint32_t> shareable_logged{ 0 };
            // Fixed-capacity dedup: the hook must not allocate on the game thread.
            std::array<void*, 64> shareable_seen{};
            std::atomic<bool> shareable_lock{ false };
            std::uint32_t shareable_count{ 0 };
            UpdateSync original{ nullptr };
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

        template <class T>
        T field_at(void const* a_base, std::size_t a_offset) noexcept
        {
            T value;
            std::memcpy(&value, static_cast<std::byte const*>(a_base) + a_offset, sizeof(value));
            return value;
        }

        char const* word_names(RE::hkbBehaviorGraph const& a_graph, std::int32_t a_index)
        {
            auto const* const data = a_graph.data.get();
            if (!data || !data->stringData)
                return nullptr;
            auto const& names = data->stringData->variableNames;
            if (a_index < 0 || a_index >= names.size())
                return nullptr;
            char const* const value = names[a_index].c_str();
            return value;
        }

        // Both sides are read with the same layout the projection already trusts: the word array
        // is an hkArray at +0x10 (data) / +0x18 (count) inside hkbVariableValueSet. The projection
        // adds that offset to the value set and reinterprets it; doing the same here keeps the
        // const-qualification intact, where copying the member out through field_at would not.
        std::span<RE::hkbVariableValue const> probe_words(RE::hkbVariableValueSet const& a_set)
        {
            using Array = RE::hkArray<RE::hkbVariableValue>;
            auto const& words = *reinterpret_cast<Array const*>(
                reinterpret_cast<std::byte const*>(&a_set) + Probe_Word_Data_Offset);
            if (!words.data() || words.size() <= 0 || words.size() > Probe_Word_Limit)
                return {};
            return { words.data(), static_cast<std::size_t>(words.size()) };
        }

        void record_sync(void* a_reference)
        {
            State& s = state();
            (void)s.syncs.fetch_add(1, std::memory_order_relaxed);

            if (!a_reference || !source_child_sync_probe())
                return;

            auto* const child = field_at<RE::hkbBehaviorGraph*>(a_reference, Behavior_Reference_Child_Offset);
            if (!child)
            {
                // Once per run is enough for a structural fact.
                if (!s.null_logged.exchange(true, std::memory_order_relaxed))
                    logger::info("CHILD SYNC tsc={} ref={} child=null (further occurrences suppressed)",
                        tsc_now(), a_reference);
                return;
            }
            // v170 game run: the sync body itself only forwards when the child is a clone
            // (cmp byte [rax+42h], 2 / jne skip). WeapEquipBFR is copy=3 (kShareable), so a
            // shareable child never reaches the copy path - its values are simply shared. Log the
            // copy state so a run can tell "not a clone, nothing to copy" from "clone, copied".
            std::uint8_t const copy_state = field_at<std::uint8_t>(child, Behavior_Reference_Clone_State_Offset);
            if (copy_state != Node_Clone_State_Clone)
            {
                // A shareable child shares its value array, so there is nothing to copy and the
                // engine skips this path. Report each distinct ref once; repeating it every frame
                // would bury the actual clone syncs.
                // Single-writer guard: the dedup table is plain memory (no allocation in the
                // hook), so a second thread must not touch it concurrently.
                bool expected = false;
                if (s.shareable_lock.compare_exchange_strong(expected, true, std::memory_order_acquire))
                {
                    bool seen = false;
                    for (std::uint32_t i = 0; i < s.shareable_count; ++i)
                        if (s.shareable_seen[i] == a_reference) { seen = true; break; }
                    if (!seen && s.shareable_count < s.shareable_seen.size())
                    {
                        s.shareable_seen[s.shareable_count++] = a_reference;
                        logger::info("CHILD SYNC tsc={} ref={} child={} copy-state={} skipped=not-a-clone",
                            tsc_now(), a_reference, static_cast<void const*>(child), copy_state);
                    }
                    s.shareable_lock.store(false, std::memory_order_release);
                }
                return;
            }
            RE::hkbVariableValueSet const* const child_set =
                static_cast<RE::hkbVariableValueSet const*>(child->variableValueSet.get());
            if (!child_set)
                return;
            const std::span<RE::hkbVariableValue const> child_words = probe_words(*child_set);
            if (!child_sync_is_reportable(reinterpret_cast<std::uintptr_t>(child),
                static_cast<std::int32_t>(child_words.size())))
                return;

            if (s.lines.load(std::memory_order_relaxed) >= Line_Budget)
            {
                (void)s.dropped.fetch_add(1, std::memory_order_relaxed);
                return;
            }
            (void)s.lines.fetch_add(1, std::memory_order_relaxed);
            (void)s.named.fetch_add(1, std::memory_order_relaxed);

            // Report every watched name that this child actually declares, with both its own
            // value and the parent slot of the same name. The parent matters because that is the
            // one the projection writes.
            for (std::string_view const name : Watch_Names)
            {
                std::int32_t child_index = -1;
                for (std::int32_t i = 0; i < static_cast<std::int32_t>(child_words.size()); ++i)
                {
                    char const* const observed = word_names(*child, i);
                    if (observed && std::string_view(observed) == name)
                    {
                        child_index = i;
                        break;
                    }
                }
                if (!child_sync_index_valid(child_index, static_cast<std::int32_t>(child_words.size())))
                    continue;
                logger::info("CHILD SYNC tsc={} ref={} child={} name='{}' child-index={} child-value={}",
                    tsc_now(), a_reference, static_cast<void const*>(child), name, child_index,
                    child_words[static_cast<std::size_t>(child_index)].i);
            }
        }

        void update_sync_hook(void* a_reference, void* a_context, void* a_arg)
        {
            record_sync(a_reference);
            state().original(a_reference, a_context, a_arg);
        }
    }

    void install_child_sync_probe()
    {
        State& s = state();
        bool expected = false;
        if (!s.attempted.compare_exchange_strong(expected, true))
            return;
        if (!source_child_sync_probe())
        {
            logger::info("CHILD SYNC probe=off");
            return;
        }

        std::uintptr_t const address = REL::Module::get().base() + Reference_Update_Sync_Rva;
        auto const* const head = reinterpret_cast<std::uint8_t const*>(address);
        if (std::memcmp(head, Reference_Update_Sync_Head.data(), Reference_Update_Sync_Head.size()) != 0)
        {
            logger::warn("CHILD SYNC probe=unavailable reason=head-mismatch address={:#x}", address);
            return;
        }

        s.original = reinterpret_cast<UpdateSync>(address);
        LONG result = DetourTransactionBegin();
        if (result == NO_ERROR) result = DetourUpdateThread(GetCurrentThread());
        if (result == NO_ERROR)
            result = DetourAttach(reinterpret_cast<PVOID*>(&s.original), reinterpret_cast<PVOID>(&update_sync_hook));
        if (result == NO_ERROR) result = DetourTransactionCommit();
        else DetourTransactionAbort();
        if (result != NO_ERROR)
        {
            logger::warn("CHILD SYNC probe=unavailable reason=detour code={}", result);
            return;
        }
        s.installed.store(true, std::memory_order_relaxed);
        logger::info("CHILD SYNC probe=installed address={:#x} child-offset={:#x} watched={}",
            address, Behavior_Reference_Child_Offset, Watch_Names.size());
    }


    void sample_child_values(RE::hkbBehaviorGraph const& a_root, const char* a_tag)
    {
        if (!source_child_sync_probe())
            return;

        // Find the reference generator among the graph's active nodes rather than walking the
        // authored tree: the equip path has already activated the WeapEquip chain by the time the
        // projection dispatches, so the BFR is in the active list and the walk would only re-derive
        // what is already there. The node's vtable identifies it without a name lookup.
        RE::NodeList const* const list = a_root.activeNodes;
        if (!list || !list->data() || list->size() <= 0)
        {
            logger::info("CHILD SAMPLE tag={} status=no-active-nodes", a_tag);
            return;
        }
        // v172 first run: picking the first reference generator by vtable returned a different
        // node on each side of the dispatch, so the sample described the wrong object. Match the
        // authoring name instead - the whole question is about the WeapEquip reference, and the
        // graph keeps that name on the node.
        std::uintptr_t const reference_vtable = RE::VTABLE_hkbBehaviorReferenceGenerator[0].address();
        void const* found = nullptr;
        std::string_view found_name;
        for (std::int32_t i = 0; i < list->size(); ++i)
        {
            RE::hkbNode const* const node = list->data()[i].nodeClone ? list->data()[i].nodeClone :
                list->data()[i].nodeTemplate;
            if (!node)
                continue;
            auto const vtable = *reinterpret_cast<std::uintptr_t const*>(node);
            if (vtable != reference_vtable)
                continue;
            char const* const name = node->name.c_str();
            std::string_view const view = name ? std::string_view(name) : std::string_view{};
            if (view.find("WeapEquip") == std::string_view::npos)
                continue;
            found = node;
            found_name = view;
            break;
        }
        if (!found)
        {
            logger::info("CHILD SAMPLE tag={} status=no-reference-node active={}", a_tag, list->size());
            return;
        }

        logger::info("CHILD SAMPLE tag={} ref={} ref-name='{}'", a_tag, found, found_name);
        RE::hkbBehaviorGraph* const child =
            field_at<RE::hkbBehaviorGraph*>(found, Behavior_Reference_Child_Offset);
        // v172 second run: reading +0x42 on the child reported 0 where the sync hook reported 3
        // for the same offset, so the byte is not a reliable discriminator across object types.
        // The authoritative fact is whether the object has a value array at all: an inactive
        // reference target has none, and that is what the first run actually captured.
        if (!child || !child->variableValueSet)
        {
            logger::info("CHILD SAMPLE tag={} status=child-unavailable ref={} child={} values=null",
                a_tag, found, static_cast<void const*>(child));
            return;
        }
        // v172 first run: both samples reported child-unavailable with copy-state=0, which is
        // impossible for a real hkbBehaviorGraph (its cloneState lives at +0x42 through hkbNode).
        // Log the object's own vtable and the raw +0xD8 field so the next run can tell "wrong
        // object" from "right object with no value array yet".
        auto const child_vtable = *reinterpret_cast<std::uintptr_t const*>(child);
        auto const raw_values = field_at<void*>(child, 0xD8);
        auto const raw_data = field_at<void*>(child, 0x88);
        logger::info("CHILD SAMPLE tag={} child={} vtable={:#x} data={} values={}",
            a_tag, static_cast<void const*>(child), child_vtable, raw_data, raw_values);
        const std::span<RE::hkbVariableValue const> child_words =
            probe_words(*static_cast<RE::hkbVariableValueSet const*>(child->variableValueSet.get()));
        if (child_words.empty())
        {
            logger::info("CHILD SAMPLE tag={} status=words-unavailable child={}",
                a_tag, static_cast<void const*>(child));
            return;
        }

        for (std::string_view const name : Watch_Names)
        {
            std::int32_t index = -1;
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(child_words.size()); ++i)
            {
                char const* const observed = word_names(*child, i);
                if (observed && std::string_view(observed) == name) { index = i; break; }
            }
            if (!child_sync_index_valid(index, static_cast<std::int32_t>(child_words.size())))
                continue;
            logger::info("CHILD SAMPLE tag={} child={} words={} name='{}' child-index={} child-value={}",
                a_tag, static_cast<void const*>(child), child_words.size(), name, index,
                child_words[static_cast<std::size_t>(index)].i);
        }
    }

    bool child_sync_probe_active()
    {
        return state().installed.load(std::memory_order_relaxed);
    }

    ChildSyncCounters child_sync_probe_counters()
    {
        State const& s = state();
        return { s.syncs.load(std::memory_order_relaxed), s.named.load(std::memory_order_relaxed),
            s.dropped.load(std::memory_order_relaxed) };
    }

    void reset_child_sync_probe_counters()
    {
        State& s = state();
        s.syncs.store(0, std::memory_order_relaxed);
        s.named.store(0, std::memory_order_relaxed);
        s.dropped.store(0, std::memory_order_relaxed);
        s.lines.store(0, std::memory_order_relaxed);
    }
}
PLUGIN_NAMESPACE_END
