//
// Created by AmazingBuff on 2026/12/03.
//
#pragma once

#include <cstddef>
#include <cstdint>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    // v170: layout facts the child-sync probe depends on, kept here so they can be asserted
    // offline instead of being scattered through the hook body.
    //
    // hkbBehaviorReferenceGenerator derives from hkbGenerator -> hkbNode (0x48) -> hkbBindable
    // (0x30) -> hkReferencedObject (0x10). Its own two members follow the node tail:
    //   +0x48  behaviorName (string pointer in the file, runtime string in the graph)
    //   +0x50  behavior     (hkbBehaviorGraph*)
    // The offset is not guessed: the UpdateSync implementation at RVA 0xACCE90 loads it with
    //   mov rax, [rcx+50h] ; cmp byte [rax+42h], 2
    // where +0x42 is hkbNode::cloneState, then forwards the pointer into the child.
    inline constexpr std::size_t Behavior_Reference_Child_Offset = 0x50;
    // hkbNode::cloneState; the sync path only forwards when the child is a clone.
    inline constexpr std::size_t Behavior_Reference_Clone_State_Offset = 0x42;
    inline constexpr std::uint8_t Node_Clone_State_Clone = 2;

    // hkbVariableValueSet stores its word array behind an hkArray: data at +0x10, count at +0x18.
    inline constexpr std::size_t Probe_Word_Data_Offset = 0x10;
    inline constexpr std::size_t Probe_Word_Count_Offset = 0x18;
    // The engine's own graphs stay well under this; anything larger is a corrupt or foreign set.
    inline constexpr std::int32_t Probe_Word_Limit = 0x8000;

    // A child graph is only reportable when its pointer and its value array are both readable.
    // Keeping the predicate separate lets the test pin the refusal cases without a live graph.
    [[nodiscard]] inline bool child_sync_is_reportable(std::uintptr_t a_child, std::int32_t a_word_count) noexcept
    {
        if (a_child == 0)
            return false;
        if (a_word_count <= 0 || a_word_count > Probe_Word_Limit)
            return false;
        return true;
    }

    // True when a child index is addressable inside the observed word array.
    [[nodiscard]] inline bool child_sync_index_valid(std::int32_t a_index, std::int32_t a_word_count) noexcept
    {
        return a_index >= 0 && a_index < a_word_count && a_word_count > 0;
    }

    // v177: which table does the equip selector actually read?
    //
    // v171 established that WeapEquipBFR -> WeapEquip.hkb is copy=3 (kShareable) and that
    // UpdateSync skips the copy for that state, but it inferred "shares the source array" from
    // cloneState. The sample instants v173/v174 used always caught the child unactivated, so no
    // run ever compared the arrays. Comparing the word-array data pointers decides it directly.
    enum class InputTableOwner
    {
        kUnknown,  // the child has no readable word array yet
        kSource,   // child data == source data: the selector reads the engine graph's table
        kPrivate,  // child data == private data: the projection's writes are visible to it
        kStandalone  // child has its own array, matching neither input table
    };

    [[nodiscard]] inline InputTableOwner classify_input_table(std::uintptr_t a_child,
        std::uintptr_t a_private, std::uintptr_t a_source) noexcept
    {
        if (a_child == 0)
            return InputTableOwner::kUnknown;
        // A shared array is identified by its data pointer. An empty source table also reports 0,
        // so the private/source comparison is only reached when the child really has words.
        if (a_source != 0 && a_child == a_source)
            return InputTableOwner::kSource;
        if (a_private != 0 && a_child == a_private)
            return InputTableOwner::kPrivate;
        return InputTableOwner::kStandalone;
    }

    // The input the equip branch needs to reach: WeapRightReplace_ForceEquipMSG indices below
    // put Mac_Equip at 4, selected by iRightHandType. Kept next to the classifier so a run's
    // "child reads 0" is read against the same value the static table expects.
    inline constexpr std::int32_t Weapon_Type_Mace = 4;

    // v178: 60079 (0xB0FB70) walks the active-node list with a 0x90 stride and gates every entry
    // on hkbNodeInfo::unk88 (+0x88):
    //   140b0fe0f  cmpb $0x0,0x88(%rbp,%r15,1)
    //   140b0fe18  je     0x140b0fe75        ; zero -> skip the entry entirely
    //   140b0fe5f  call   *0x38(%r8)         ; non-zero -> reaches this Deactivate call
    // Slot 7 (0x38) is hkbGenerator::Deactivate, not Activate (slot 4). So a non-zero unk88 does
    // not "activate the child"; it puts the entry through the deactivation path. Both readings
    // matter, and they are different failures, so the probe reports the flag itself.
    inline constexpr std::size_t Node_Info_Unk88_Offset = 0x88;
    inline constexpr std::size_t Node_Info_Stride = 0x90;

    enum class ChildActivationVerdict
    {
        kSkipped,   // unk88 == 0: 60079 never touches this entry
        kDeactivated,  // unk88 != 0: the entry goes through slot 7
        kUnknown  // no entry to read
    };

    [[nodiscard]] inline ChildActivationVerdict classify_child_entry(bool a_present, bool a_unk88) noexcept
    {
        if (!a_present)
            return ChildActivationVerdict::kUnknown;
        return a_unk88 ? ChildActivationVerdict::kDeactivated : ChildActivationVerdict::kSkipped;
    }

    // v179: whether a cloneState value makes a node measurable by the clone/instance/sync chain.
    // The four instruction sites (0xAD64C1, 0xAB402A, 0xACCE90, 0xAB4261) all test for kClone,
    // and 60079's free path additionally accepts kShareable. Anything else is treated as shared
    // authored data: no instance, no value table, no variable sync.
    [[nodiscard]] inline bool clone_state_gets_instance(std::int32_t a_state) noexcept
    {
        return a_state == 2;
    }

    [[nodiscard]] inline bool clone_state_reaches_free_path(std::int32_t a_state) noexcept
    {
        return a_state == 2 || a_state == 3;
    }

    // A node whose clone pointer equals its template pointer has no runtime instance. Kept as a
    // predicate so the census line and the offline test agree on what "shared instance" means.
    [[nodiscard]] inline bool node_has_runtime_instance(std::uintptr_t a_template, std::uintptr_t a_clone) noexcept
    {
        return a_template != 0 && a_clone != 0 && a_template != a_clone;
    }

    // v180: the engine's own clone rule, read off the guarded clone slot at 0xAEBAB0:
    //   140aebabe  cmpq $0x0,0x10(%rcx)   ; hkbBindable::variableBindingSet
    //   140aebac0  jne  0x140aebad2        ; non-null -> allocate + copy
    //   140aebac0  movb $0x3,0x42(%rcx)    ; null -> mark kShareable, return self
    // 0xAF02D0 shows the same shape. So a node with bindings gets an instance and one without
    // does not; the wrappers whose slot is an unconditional 0xA882E0 tail (0xAB2160, 0xACCE30,
    // 0xAEAF10) never allocate at all.
    enum class CloneRule
    {
        kClones,     // bound node: the engine builds a separate object
        kShares,     // unbound node: marked kShareable and returned as-is
        kWrapper  // unconditional shareable stub: no allocation path exists
    };

    [[nodiscard]] inline CloneRule clone_rule_for(bool a_has_bindings, bool a_wrapper_slot) noexcept
    {
        if (a_wrapper_slot)
            return CloneRule::kWrapper;
        return a_has_bindings ? CloneRule::kClones : CloneRule::kShares;
    }

    // The census must separate "no instance exists" from "the template byte was never updated".
    // Reading only the template conflates them; this names the two shapes a row can take.
    [[nodiscard]] inline bool census_row_shows_instance(bool a_distinct_clone, bool a_shared_instance) noexcept
    {
        return a_distinct_clone && !a_shared_instance;
    }

    // v181: what state a behavior-reference child is in. The three cases are distinct failures:
    //   kMissing  - the +0x50 pointer is null (reference never resolved)
    //   kNoData   - the child has no behavior data (not loaded as a graph)
    //   kNoValues - data declares variables but no word array exists (data loaded, values did not)
    //   kRunnable - both present, so the child can hold and read its own words
    // WeapEquipBFR measured as kNoValues in v177/v178 (child-idx readable, child-words 0).
    enum class ReferenceChildState
    {
        kMissing,
        kNoData,
        kNoValues,
        kRunnable
    };

    [[nodiscard]] inline ReferenceChildState classify_reference_child(bool a_child_present,
        std::uintptr_t a_child_words, std::int32_t a_child_var_count) noexcept
    {
        if (!a_child_present)
            return ReferenceChildState::kMissing;
        if (a_child_var_count < 0)
            return ReferenceChildState::kNoData;
        if (a_child_words == 0)
            return ReferenceChildState::kNoValues;
        return ReferenceChildState::kRunnable;
    }

    // v183: whether one variable binding can be applied at all. 0xAE5080 checks, in order:
    //   0x140ae50ba  nodeClone->+0x88 (hkbBehaviorGraph::data) must be non-null
    //   0x140ae50cb  then it uses nodeClone->+0xD8 (variableValueSet)
    // A null data short-circuits before the value set is read, so "no data" and "no values" are
    // both fatal for the binding, while the selector member keeps its previous content.
    [[nodiscard]] inline bool binding_can_apply(bool a_clone_is_graph, bool a_graph_data_present,
        std::uintptr_t a_graph_words) noexcept
    {
        return a_clone_is_graph && a_graph_data_present && a_graph_words != 0;
    }

    // v186: a selector's index member only follows the variable when a get-mode binding for that
    // variable is actually attached. 0xAC1660 walks hkbBindable::variableBindingSet (+0x10); a
    // null set means the walk finds nothing, and a kSet binding writes the member into the
    // variable instead of the other way round.
    inline constexpr std::int32_t Binding_Mode_Get = 0;
    inline constexpr std::int32_t Binding_Mode_Set = 1;

    [[nodiscard]] inline bool binding_feeds_member(bool a_set_present, std::int32_t a_mode,
        std::int32_t a_variable_index, std::int32_t a_wanted_index) noexcept
    {
        return a_set_present && a_mode == Binding_Mode_Get && a_variable_index == a_wanted_index;
    }
}
PLUGIN_NAMESPACE_END
