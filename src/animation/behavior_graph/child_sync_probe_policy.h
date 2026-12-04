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
}
PLUGIN_NAMESPACE_END
