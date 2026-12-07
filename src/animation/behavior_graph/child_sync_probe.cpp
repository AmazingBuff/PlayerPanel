//
// Created by AmazingBuff on 2026/12/04.
//
#include "animation/behavior_graph/child_sync_probe.h"

#include "animation/behavior_graph/child_sync_probe_policy.h"
#include "animation/settings.h"

#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbBindable.h"
#include "RE/H/hkbCharacter.h"
#include "RE/H/hkbContext.h"
#include "RE/H/hkbVariableBindingSet.h"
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
        // v177: iSyncIdleLocomotion and iIsInSneak added - weapequip's own startStateId bindings
        // read them, so the three tables must be compared on all three inputs, not just the type.
        constexpr std::array<std::string_view, 6> Watch_Names{
            "iRightHandType", "iRightHandEquipped", "IsEquipping", "currentDefaultState",
            "iSyncIdleLocomotion", "iIsInSneak"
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

    namespace
    {
        // v177: the reference generator whose name marks the equip subgraph. The private graph
        // and the engine's source graph each hold their own copy of this node, so callers resolve
        // it per graph instead of assuming the first one found is the right owner.
        //
        // v178: returns the activeNodes index too, because 60079 gates every entry on
        // hkbNodeInfo::unk88 (+0x88): a zero there skips the node entirely, a non-zero value
        // reaches the Deactivate call at 0x140b0fe5f. Printing the flag beside the node is the
        // only way to tell "skipped" from "actively deactivated".
        std::int32_t find_weap_equip_reference_index(RE::hkbBehaviorGraph const& a_graph)
        {
            RE::NodeList const* const list = a_graph.activeNodes;
            if (!list || !list->data() || list->size() <= 0)
                return -1;
            std::uintptr_t const reference_vtable = RE::VTABLE_hkbBehaviorReferenceGenerator[0].address();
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
                return i;
            }
            return -1;
        }

        RE::hkbNode const* find_weap_equip_reference(RE::hkbBehaviorGraph const& a_graph)
        {
            std::int32_t const index = find_weap_equip_reference_index(a_graph);
            if (index < 0)
                return nullptr;
            RE::NodeList const* const list = a_graph.activeNodes;
            return list->data()[index].nodeClone ? list->data()[index].nodeClone : list->data()[index].nodeTemplate;
        }

        // v181: every behavior-reference generator in the active set, with the child graph it
        // points at. The equip probe proved WeapEquipBFR's child has no value table; the open
        // question is whether that is unique to the equip reference or shared by every BFR.
        // MT_BehaviorBFR is the natural control: it is also a wrapper (distinct=0 in the v180
        // census) yet its child's nodes do get cloned, so its child must be a loaded graph.
        // Comparing the two separates "the loader never recursed" from "this file is special".
        struct ReferenceChildRow
        {
            std::int32_t index;
            char name[96];
            void const* reference;
            void const* child;
            std::uintptr_t child_words;
            std::int32_t child_var_count;
            std::uint8_t clone_state;
        };

        std::uintptr_t words_data_of(RE::hkbBehaviorGraph const& a_graph);

        // v183: what the binding actually reads.
        //
        // 0xAE5080 applies one binding and starts with:
        //   140ae50ac  mov  (%rdx),%rbx          ; rbx = the hkbNodeInfo record
        //   140ae50b6  mov  0x58(%rbx),%r14      ; r14 = nodeInfo->nodeClone
        //   140ae50ba  cmp  %rdi,0x88(%r14)      ; nodeClone->+0x88 (hkbBehaviorGraph::data)
        //   140ae50c1  je   0x140ae52c6          ; null data -> return without binding
        //   140ae50cb  mov  0xd8(%r14),%rax      ; rax = nodeClone->variableValueSet
        // So the variable table a selector reads is the one owned by the graph that
        // nodeInfo->nodeClone points at -- NOT the graph reachable through the BFR's +0x50.
        // v181 measured the BFR child; this measures what the binding reads, which is a
        // different object whenever nodeClone names the owning graph instead of the subgraph.
        struct NodeInfoAddressing
        {
            bool found{ false };
            std::int32_t index{ -1 };
            char name[96]{};
            void const* node_template{ nullptr };
            void const* node_clone{ nullptr };
            void const* behavior{ nullptr };
            std::uint8_t template_clone_state{ 0 };
            void const* graph_data{ nullptr };
            std::uintptr_t graph_words{ 0 };
            std::int32_t graph_vars{ -1 };
            bool equals_private_root{ false };
            bool equals_self{ false };
        };

        NodeInfoAddressing locate_selector(RE::hkbBehaviorGraph const& a_graph, std::string_view a_name)
        {
            NodeInfoAddressing out{};
            RE::NodeList const* const list = a_graph.activeNodes;
            if (!list || !list->data() || list->size() <= 0)
                return out;
            for (std::int32_t i = 0; i < list->size(); ++i)
            {
                RE::hkbNode const* const probe = list->data()[i].nodeClone ? list->data()[i].nodeClone :
                    list->data()[i].nodeTemplate;
                if (!probe)
                    continue;
                char const* const raw = probe->name.c_str();
                if (!raw)
                    continue;
                std::string_view const view{ raw };
                if (view.find(a_name) == std::string_view::npos)
                    continue;
                RE::hkbNodeInfo const& entry = list->data()[i];
                out.found = true;
                out.index = i;
                std::size_t const copied = std::min<std::size_t>(view.size(), sizeof(out.name) - 1);
                std::memcpy(out.name, raw, copied);
                out.name[copied] = '\0';
                out.node_template = entry.nodeTemplate;
                out.node_clone = entry.nodeClone;
                out.behavior = entry.behavior;
                if (entry.nodeTemplate)
                    out.template_clone_state = static_cast<std::uint8_t>(entry.nodeTemplate->cloneState.get());
                // nodeClone is read as an hkbBehaviorGraph here because that is how 0xAE5080
                // consumes it. Reading +0x88/+0xD8 off it is only meaningful under that reading,
                // which is exactly the question -- but reading them off a non-graph would be a
                // wild access, so the vtable decides first and the offsets are only touched when
                // the object really is a behavior graph.
                if (entry.nodeClone)
                {
                    auto const* const clone_bytes = static_cast<std::byte const*>(
                        static_cast<void const*>(entry.nodeClone));
                    std::uintptr_t vtable = 0;
                    std::memcpy(&vtable, clone_bytes, sizeof(vtable));
                    bool const is_graph = vtable != 0 && vtable == RE::VTABLE_hkbBehaviorGraph[0].address();
                    if (is_graph)
                    {
                        auto* const graph = static_cast<RE::hkbBehaviorGraph const*>(entry.nodeClone);
                        out.graph_data = graph->data.get();
                        out.graph_words = words_data_of(*graph);
                        out.graph_vars = graph->data && graph->data->stringData
                            ? static_cast<std::int32_t>(graph->data->stringData->variableNames.size()) : -1;
                    }
                }
                out.equals_self = entry.nodeClone == entry.nodeTemplate;
                return out;
            }
            return out;
        }

        std::int32_t collect_reference_children(RE::hkbBehaviorGraph const& a_graph, ReferenceChildRow* a_rows,
            std::int32_t a_capacity)
        {
            RE::NodeList const* const list = a_graph.activeNodes;
            if (!list || !list->data() || list->size() <= 0)
                return 0;
            std::uintptr_t const reference_vtable = RE::VTABLE_hkbBehaviorReferenceGenerator[0].address();
            std::int32_t count = 0;
            for (std::int32_t i = 0; i < list->size() && count < a_capacity; ++i)
            {
                RE::hkbNode const* const node = list->data()[i].nodeClone ? list->data()[i].nodeClone :
                    list->data()[i].nodeTemplate;
                if (!node)
                    continue;
                auto const vtable = *reinterpret_cast<std::uintptr_t const*>(node);
                if (vtable != reference_vtable)
                    continue;
                ReferenceChildRow& row = a_rows[count];
                row.index = i;
                char const* const raw = node->name.c_str();
                std::size_t const copied = raw ? std::min<std::size_t>(std::strlen(raw), sizeof(row.name) - 1) : 0;
                if (copied > 0)
                    std::memcpy(row.name, raw, copied);
                row.name[copied] = '\0';
                row.reference = node;
                auto* const child = field_at<RE::hkbBehaviorGraph*>(node, Behavior_Reference_Child_Offset);
                row.child = child;
                row.child_words = child ? words_data_of(*child) : 0;
                row.child_var_count = child && child->data && child->data->stringData
                    ? static_cast<std::int32_t>(child->data->stringData->variableNames.size()) : -1;
                row.clone_state = static_cast<std::uint8_t>(node->cloneState.get());
                ++count;
            }
            return count;
        }

        // Data pointer of the value set's word array, or 0 when the set holds no words. An
        // integer because the whole question is pointer identity across three graphs.
        std::uintptr_t words_data_of(RE::hkbBehaviorGraph const& a_graph)
        {
            using Array = RE::hkArray<RE::hkbVariableValue>;
            if (!a_graph.variableValueSet)
                return 0;
            auto const& words = *reinterpret_cast<Array const*>(
                reinterpret_cast<std::byte const*>(a_graph.variableValueSet.get()) + Probe_Word_Data_Offset);
            if (!words.data() || words.size() <= 0 || words.size() > Probe_Word_Limit)
                return 0;
            return reinterpret_cast<std::uintptr_t>(words.data());
        }

        std::int32_t index_of_name(RE::hkbBehaviorGraph const& a_graph, std::string_view a_name)
        {
            auto const* const data = a_graph.data.get();
            if (!data || !data->stringData)
                return -1;
            auto const& names = data->stringData->variableNames;
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(names.size()); ++i)
            {
                char const* const value = names[i].c_str();
                if (value && std::string_view(value) == a_name)
                    return i;
            }
            return -1;
        }

        std::int32_t word_value(RE::hkbBehaviorGraph const& a_graph, std::int32_t a_index)
        {
            using Array = RE::hkArray<RE::hkbVariableValue>;
            if (a_index < 0 || !a_graph.variableValueSet)
                return -1;
            auto const& words = *reinterpret_cast<Array const*>(
                reinterpret_cast<std::byte const*>(a_graph.variableValueSet.get()) + Probe_Word_Data_Offset);
            if (!words.data() || a_index >= words.size())
                return -1;
            return words[static_cast<std::size_t>(a_index)].i;
        }
    }

    void sample_input_tables(RE::hkbBehaviorGraph const& a_private, RE::hkbBehaviorGraph const& a_source,
        const char* a_tag)
    {
        if (!source_child_sync_probe())
            return;

        std::int32_t const ref_index = find_weap_equip_reference_index(a_private);
        RE::hkbNode const* const ref = ref_index < 0 ? nullptr :
            (a_private.activeNodes->data()[ref_index].nodeClone ? a_private.activeNodes->data()[ref_index].nodeClone :
                a_private.activeNodes->data()[ref_index].nodeTemplate);
        RE::hkbBehaviorGraph* const child = ref ?
            field_at<RE::hkbBehaviorGraph*>(ref, Behavior_Reference_Child_Offset) : nullptr;

        std::uintptr_t const private_data = words_data_of(a_private);
        std::uintptr_t const source_data = words_data_of(a_source);
        std::uintptr_t const child_data = child ? words_data_of(*child) : 0;
        void const* const child_behavior_data = child && child->data ? child->data.get() : nullptr;
        void const* const source_behavior_data = a_source.data ? a_source.data.get() : nullptr;

        // v178: the 60079 gate. Every activeNodes entry is skipped when unk88 (+0x88) is zero and
        // reaches the Deactivate call (0x140b0fe5f) when it is not. Reporting the flag beside the
        // node settles "was the equip reference skipped, or actively deactivated" without guessing
        // from the missing value array.
        if (ref_index >= 0)
        {
            RE::hkbNodeInfo const& entry = a_private.activeNodes->data()[ref_index];
            logger::info("INPUT TABLES tag={} ref-index={} unk88={} node-template={} node-clone={} behavior={} "
                "clone-state={}", a_tag, ref_index, entry.unk88 ? 1 : 0, static_cast<void const*>(entry.nodeTemplate),
                static_cast<void const*>(entry.nodeClone), static_cast<void const*>(entry.behavior),
                entry.nodeTemplate ? static_cast<int>(entry.nodeTemplate->cloneState.get()) : -1);
        }
        else
        {
            logger::info("INPUT TABLES tag={} ref-index=-1 unk88=? (equip reference not in activeNodes)", a_tag);
        }

        // The three booleans are read off pointer equality, not inferred from cloneState: that is
        // what v173 could not do when it only had an unactivated child to look at.
        InputTableOwner const owner = classify_input_table(child_data, private_data, source_data);
        char const* const owner_text = owner == InputTableOwner::kSource ? "source" :
            owner == InputTableOwner::kPrivate ? "private" :
            owner == InputTableOwner::kStandalone ? "standalone" : "unknown";
        logger::info("INPUT TABLES tag={} ref={} child={} private-words={:#x} child-words={:#x} source-words={:#x} "
            "child-reads={} child-shares-source={} child-shares-private={} child-data-is-source-data={}",
            a_tag, static_cast<void const*>(ref), static_cast<void const*>(child), private_data, child_data,
            source_data, owner_text, child_data != 0 && child_data == source_data,
            child_data != 0 && child_data == private_data,
            child_behavior_data != nullptr && child_behavior_data == source_behavior_data);

        for (std::string_view const name : Watch_Names)
        {
            std::int32_t const private_index = index_of_name(a_private, name);
            std::int32_t const source_index = index_of_name(a_source, name);
            std::int32_t const child_index = child ? index_of_name(*child, name) : -1;
            logger::info("INPUT TABLE tag={} name='{}' private-idx={} private-value={} source-idx={} source-value={} "
                "child-idx={} child-value={}", a_tag, name, private_index, word_value(a_private, private_index),
                source_index, word_value(a_source, source_index), child_index,
                child ? word_value(*child, child_index) : -1);
        }
    }

    bool child_sync_probe_active()
    {
        return state().installed.load(std::memory_order_relaxed);
    }

    namespace
    {
        // One graph's clone-state distribution. Split out so the private graph and the engine's
        // graph go through identical counting and the two lines are directly comparable.
        //
        // v180: both pointers are counted. The engine reads nodeTemplate's cloneState to decide
        // whether a clone exists at all (0xAD64C1), so the template side says what the engine
        // thought; nodeClone is the object that actually runs, so the clone side says what was
        // built. Measuring only the template (v179) conflates "never cloned" with "cloned, and the
        // template byte was left at kTemplate".
        CloneGateCensus census_graph(RE::hkbBehaviorGraph const& a_graph)
        {
            CloneGateCensus census{};
            RE::NodeList const* const list = a_graph.activeNodes;
            if (!list || !list->data() || list->size() <= 0)
                return census;
            census.total = list->size();
            for (std::int32_t i = 0; i < list->size(); ++i)
            {
                RE::hkbNodeInfo const& entry = list->data()[i];
                const bool same = entry.nodeTemplate && entry.nodeClone == entry.nodeTemplate;
                if (same)
                    ++census.shared_instance;
                else if (entry.nodeClone)
                    ++census.distinct_clone;
                else
                    ++census.clone_null;

                if (entry.nodeTemplate)
                {
                    int const state = static_cast<int>(entry.nodeTemplate->cloneState.get());
                    if (state >= 0 && state <= 3)
                        ++census.template_states[state];
                }
                if (!same && entry.nodeClone)
                {
                    int const state = static_cast<int>(entry.nodeClone->cloneState.get());
                    if (state >= 0 && state <= 3)
                        ++census.clone_states[state];
                }
            }
            return census;
        }

        void log_census(char const* a_label, char const* a_tag, CloneGateCensus const& a_census)
        {
            logger::info("CLONE GATE tag={} graph={} active={} distinct-clone={} shared-instance={} clone-null={} "
                "tmpl[default={} template={} clone={} shareable={}] inst[default={} template={} clone={} shareable={}]",
                a_tag, a_label, a_census.total, a_census.distinct_clone, a_census.shared_instance,
                a_census.clone_null, a_census.template_states[0], a_census.template_states[1],
                a_census.template_states[2], a_census.template_states[3], a_census.clone_states[0],
                a_census.clone_states[1], a_census.clone_states[2], a_census.clone_states[3]);
        }
    }

    void census_clone_gate(RE::hkbBehaviorGraph const& a_private, RE::hkbBehaviorGraph const& a_source,
        const char* a_tag, std::int32_t a_rewrite_index, std::int32_t a_rewrite_state)
    {
        if (!candidate_clone_gate_probe())
            return;

        // v179b: count the engine's own graph too. A private graph full of kTemplate entries only
        // means something next to the running world graph: if the source reports the same shape,
        // "not cloned" is normal and the failure lies elsewhere.
        log_census("source", a_tag, census_graph(a_source));

        CloneGateCensus const private_census = census_graph(a_private);
        log_census("private", a_tag, private_census);

        // v180: per-kind detail. A single total cannot say whether the split follows the engine's
        // rule ("has bindings -> clone") or something else. Grouping distinct-clone counts by the
        // node's own type shows that directly: if the bound generators are the clones and the
        // reference/pose wrappers are the shared ones, the rule holds and only those wrappers are
        // outside it.
        if (RE::NodeList const* const list = a_private.activeNodes; list && list->data() && list->size() > 0)
        {
            struct KindRow
            {
                std::string_view name;
                std::int32_t distinct;
                std::int32_t shared;
            };
            std::array<KindRow, 40> rows{};
            std::size_t row_count = 0;
            for (std::int32_t i = 0; i < list->size(); ++i)
            {
                RE::hkbNodeInfo const& entry = list->data()[i];
                RE::hkbNode const* const node = entry.nodeClone ? entry.nodeClone : entry.nodeTemplate;
                if (!node)
                    continue;
                char const* const raw = node->name.c_str();
                std::string_view key = raw ? std::string_view(raw) : std::string_view{ "<unnamed>" };
                // Names carry instance suffixes; the class prefix before the first space is the
                // stable part that identifies the node kind.
                if (auto const space = key.find(' '); space != std::string_view::npos && space > 0)
                    key = key.substr(0, space);
                std::size_t slot = row_count;
                for (std::size_t r = 0; r < row_count; ++r)
                {
                    if (rows[r].name == key)
                    {
                        slot = r;
                        break;
                    }
                }
                if (slot == row_count)
                {
                    if (row_count == rows.size())
                        continue;
                    rows[row_count++] = KindRow{ key, 0, 0 };
                }
                if (entry.nodeClone && entry.nodeTemplate && entry.nodeClone != entry.nodeTemplate)
                    ++rows[slot].distinct;
                else
                    ++rows[slot].shared;
            }
            for (std::size_t r = 0; r < row_count; ++r)
                logger::info("CLONE GATE tag={} kind='{}' distinct={} shared={}", a_tag, rows[r].name,
                    rows[r].distinct, rows[r].shared);
        }

        // The rewrite is scoped to this call: the byte is restored before returning, so an
        // experiment cannot outlive it. A kDefault byte on a shared authored template is the one
        // thing that would let a later Deactivate touch the source graph, which is why it is never
        // left in place by this function.
        if (a_rewrite_index < 0 || a_rewrite_state < 0 || !a_private.activeNodes ||
            a_rewrite_index >= a_private.activeNodes->size())
            return;
        RE::hkbNodeInfo const& target = a_private.activeNodes->data()[a_rewrite_index];
        if (!target.nodeTemplate)
            return;
        auto& slot = target.nodeTemplate->cloneState;
        short const before = static_cast<short>(slot.get());
        logger::info("CLONE GATE tag={} rewrite index={} node={} from={} to={}",
            a_tag, a_rewrite_index, static_cast<void const*>(target.nodeTemplate), before, a_rewrite_state);
        slot.set(static_cast<RE::hkbNode::CloneState>(a_rewrite_state));
        slot.set(static_cast<RE::hkbNode::CloneState>(before));
        logger::info("CLONE GATE tag={} rewrite restored index={} value={}", a_tag, a_rewrite_index, before);
    }

    void log_reference_children(RE::hkbBehaviorGraph const& a_graph, const char* a_tag)
    {
        if (!candidate_clone_gate_probe())
            return;

        std::array<ReferenceChildRow, 32> rows{};
        std::int32_t const count = collect_reference_children(a_graph, rows.data(),
            static_cast<std::int32_t>(rows.size()));
        if (count <= 0)
        {
            logger::info("REFERENCE CHILD tag={} status=no-reference-nodes", a_tag);
            return;
        }
        for (std::int32_t i = 0; i < count; ++i)
        {
            ReferenceChildRow const& row = rows[static_cast<std::size_t>(i)];
            // Three fields decide the comparison: does the child exist, does it own a word array,
            // and how many variables does its own data declare. A child with a declared variable
            // count but no word array is a graph whose data loaded and whose value set did not.
            ReferenceChildState const state = classify_reference_child(row.child != nullptr, row.child_words,
                row.child_var_count);
            char const* const state_text = state == ReferenceChildState::kRunnable ? "runnable" :
                state == ReferenceChildState::kNoValues ? "no-values" :
                state == ReferenceChildState::kNoData ? "no-data" : "missing";
            logger::info("REFERENCE CHILD tag={} index={} name='{}' ref={} clone-state={} child={} child-words={:#x} "
                "child-vars={} state={}", a_tag, row.index, row.name, row.reference, static_cast<int>(row.clone_state),
                row.child, row.child_words, row.child_var_count, state_text);
        }
    }

    void log_selector_addressing(RE::hkbBehaviorGraph const& a_private, RE::hkbBehaviorGraph const& a_source,
        char const* a_name, char const* a_tag)
    {
        if (!candidate_clone_gate_probe())
            return;

        for (auto const [label, graph] : { std::pair{ "private", &a_private }, std::pair{ "source", &a_source } })
        {
            NodeInfoAddressing const row = locate_selector(*graph, a_name);
            if (!row.found)
            {
                logger::info("SELECTOR ADDR tag={} graph={} name='{}' status=not-in-active-nodes", a_tag, label, a_name);
                continue;
            }
            // The last two fields answer the question directly: nodeClone being a real behavior
            // graph with a word array means 0xAE5080 can apply the binding; anything else means it
            // returns at 0x140ae50c1 and the selector member keeps whatever it already held.
            logger::info("SELECTOR ADDR tag={} graph={} index={} name='{}' template={} clone={} behavior={} "
                "clone-is-template={} clone-is-graph={} graph-data={} graph-words={:#x} graph-vars={} tmpl-clone-state={}",
                a_tag, label, row.index, row.name, row.node_template, row.node_clone, row.behavior,
                row.equals_self ? 1 : 0, row.graph_data ? 1 : 0, row.graph_data, row.graph_words, row.graph_vars,
                static_cast<int>(row.template_clone_state));
        }
    }

    void log_context_table(RE::hkbContext const& a_context, RE::hkbBehaviorGraph const& a_private,
        RE::hkbBehaviorGraph const& a_source, char const* a_tag)
    {
        if (!candidate_clone_gate_probe())
            return;

        RE::hkbCharacter const* const character = a_context.character;
        RE::hkbBehaviorGraph const* const bound = character ? character->behaviorGraph.get() : nullptr;
        std::uintptr_t const bound_words = bound ? words_data_of(*bound) : 0;
        int const bound_right_type = bound ? word_value(*bound, index_of_name(*bound, "iRightHandType")) : -1;

        // context.behavior is the second candidate: Update's short path restores it to null before
        // returning, so a non-null value here would mean the traversal is mid-flight.
        RE::hkbBehaviorGraph const* const ctx_behavior = a_context.behavior;

        logger::info("CONTEXT TABLE tag={} character={} ctx-behavior={} char-graph={} is-private={} is-source={} "
            "graph-words={:#x} right-type={}", a_tag, static_cast<void const*>(character),
            static_cast<void const*>(ctx_behavior), static_cast<void const*>(bound),
            bound == &a_private ? 1 : 0, bound == &a_source ? 1 : 0, bound_words, bound_right_type);
    }

    void log_selector_binding(RE::hkbBehaviorGraph const& a_graph, char const* a_name, char const* a_tag)
    {
        if (!candidate_clone_gate_probe())
            return;

        RE::NodeList const* const list = a_graph.activeNodes;
        if (!list || !list->data() || list->size() <= 0)
            return;
        for (std::int32_t i = 0; i < list->size(); ++i)
        {
            RE::hkbNode const* const node = list->data()[i].nodeClone ? list->data()[i].nodeClone :
                list->data()[i].nodeTemplate;
            if (!node)
                continue;
            char const* const raw = node->name.c_str();
            if (!raw || std::string_view{ raw }.find(a_name) == std::string_view::npos)
                continue;

            // hkbBindable sits at the head of hkbNode's inheritance, so variableBindingSet is at
            // +0x10 from the node pointer. A null here means 0xAC1660 has nothing to walk and the
            // selector member is never touched.
            auto* const bindable = static_cast<RE::hkbBindable const*>(node);
            auto const* const set = bindable->variableBindingSet.get();
            if (!set)
            {
                logger::info("SELECTOR BINDING tag={} name='{}' index={} bindings=null", a_tag, raw, i);
                continue;
            }
            logger::info("SELECTOR BINDING tag={} name='{}' index={} set={} count={} activation-binding={} "
                "needs-value-at-activation={}", a_tag, raw, i, static_cast<void const*>(set),
                static_cast<std::int32_t>(set->bindings.size()), set->indexOfActivationBinding,
                set->needsValueAtActivation ? 1 : 0);

            std::int32_t shown = 0;
            for (auto const& binding : set->bindings)
            {
                if (shown == 12)
                {
                    logger::info("SELECTOR BINDING tag={} name='{}' truncated remaining", a_tag, raw);
                    break;
                }
                // bindingMode kGet(0) means variable -> member (the direction a selector needs).
                // A kSet binding on the same index would write the member into the variable instead.
                logger::info("SELECTOR BINDING tag={} name='{}' b[{}] var={} mode={} member-offset={:#x} "
                    "array-offset={:#x} bit={} path={:#x}", a_tag, raw, shown, binding.variableIndex,
                    static_cast<int>(binding.bindingMode), binding.memberOffset, binding.arrayElementOffset,
                    static_cast<int>(binding.bitIndex), binding.bindingPath);
                ++shown;
            }
            return;
        }
        logger::info("SELECTOR BINDING tag={} name='{}' status=not-in-active-nodes", a_tag, a_name);
    }

    void log_world_selectors(RE::hkbBehaviorGraph const& a_graph, char const* a_actor_tag)
    {
        if (!candidate_clone_gate_probe())
            return;

        RE::NodeList const* const list = a_graph.activeNodes;
        if (!list || !list->data() || list->size() <= 0)
        {
            logger::info("WORLD SELECTOR actor={} status=no-active-nodes", a_actor_tag);
            return;
        }

        // Only manual selectors bound to a hand-type word can pick an equip clip. Reporting a
        // handful of lines per equip keeps the row budget flat while still naming the real path.
        constexpr std::int32_t Row_Budget = 24;
        std::int32_t rows = 0;
        for (std::int32_t i = 0; i < list->size() && rows < Row_Budget; ++i)
        {
            RE::hkbNode const* const node = list->data()[i].nodeClone ? list->data()[i].nodeClone :
                list->data()[i].nodeTemplate;
            if (!node)
                continue;
            auto* const bindable = static_cast<RE::hkbBindable const*>(node);
            auto const* const set = bindable->variableBindingSet.get();
            if (!set || set->bindings.empty())
                continue;

            // The selector's chosen child sits at +0x58 for hkbManualSelectorGenerator; reading it
            // needs the generator array at +0x48 and the count at +0x50. Anything that does not
            // match that shape is reported by binding only.
            auto const& first = set->bindings.front();
            char const* const raw = node->name.c_str();
            // hkbManualSelectorGenerator: generators (hkArray) at +0x48, selected index at +0x58.
            auto const* const generators = field_at<void* const*>(node, 0x48);
            std::int32_t const count = field_at<std::int32_t>(node, 0x50);
            std::int32_t const selected = field_at<std::int32_t>(node, 0x58);
            std::string_view picked{};
            if (generators && count > 0 && count <= 64 && selected >= 0 && selected < count)
            {
                if (void* const child = field_at<void*>(generators,
                        static_cast<std::size_t>(selected) * sizeof(void*)))
                {
                    // hkbNode::name sits at +0x38; reading it as a string pointer is the same
                    // access v184 used successfully for every selector it reported.
                    if (auto const* const name_ptr = field_at<char const*>(child, 0x38); name_ptr && *name_ptr)
                        picked = std::string_view{ name_ptr };
                }
            }
            logger::info("WORLD SELECTOR actor={} index={} name='{}' bindings={} var={} mode={} member-offset={:#x} "
                "count={} selected={} picked='{}'", a_actor_tag, i, raw ? raw : "", 
                static_cast<std::int32_t>(set->bindings.size()), first.variableIndex,
                static_cast<int>(first.bindingMode), first.memberOffset, count, selected, picked);
            ++rows;
        }
        logger::info("WORLD SELECTOR actor={} status=done rows={} active={}", a_actor_tag, rows, list->size());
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
