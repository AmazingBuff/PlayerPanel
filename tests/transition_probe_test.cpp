//
// C-G5-TRANS v1 engine-free policy cases (2026-11-18): fixed capacities and budget,
// name truncation, class/side/segment names and the overflow mask.
//
// Build:
//   cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\transition_probe_test.cpp
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/transition_parent_chain_policy.h"
#include "animation/behavior_graph/transition_probe.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>

using namespace test_plugin::animation::behavior_graph;

namespace
{
    void capacities_and_budget_are_the_registered_values()
    {
        static_assert(std::is_trivially_copyable_v<TransitionProbeRecord>);
        static_assert(sizeof(TransitionProbeRecord) <= Transition_Probe_Record_Budget);
        assert(Transition_Probe_Name_Length == 96);
        assert(Transition_Probe_Node_Limit == 512);
        assert(Transition_Probe_State_Machine_Capacity == 32);
        assert(Transition_Probe_Effect_Capacity == 32);
        assert(Transition_Probe_Blender_Capacity == 8);
        assert(Transition_Probe_Child_Capacity == 8);
        assert(Transition_Probe_Internal_Capacity == 8);
        assert(Transition_Probe_Source_Capacity == 2560);
        assert(Transition_Probe_Record_Budget == 16384);
        assert(Transition_Probe_Version == 3);
        assert(Transition_Probe_Magic == 0x31525054u);
    }

    void names_are_truncated_and_terminated()
    {
        char dest[Transition_Probe_Name_Length]{};
        std::string const long_name(200, 'a');
        transition_probe_copy_name(dest, long_name);
        assert(std::strlen(dest) == Transition_Probe_Name_Length - 1);
        assert(dest[Transition_Probe_Name_Length - 1] == '\0');
        assert(dest[0] == 'a');
        assert(dest[Transition_Probe_Name_Length - 2] == 'a');

        char empty[Transition_Probe_Name_Length]{};
        std::memset(empty, 'x', sizeof(empty));
        transition_probe_copy_name(empty, {});
        assert(empty[0] == '\0');
    }

    void names_are_stable()
    {
        assert(std::strcmp(transition_probe_side_name(TransitionProbeSide::candidate), "candidate") == 0);
        assert(std::strcmp(transition_probe_side_name(TransitionProbeSide::source), "source") == 0);
        assert(std::strcmp(transition_probe_segment_name(TransitionProbeSegment::equip), "equip") == 0);
        assert(std::strcmp(transition_probe_segment_name(TransitionProbeSegment::unequip), "unequip") == 0);
        assert(std::strcmp(transition_probe_segment_name(TransitionProbeSegment::window), "window") == 0);
        assert(std::strcmp(transition_probe_phase_name(TransitionProbePhase::post_update), "post-update") == 0);
        assert(std::strcmp(transition_probe_phase_name(TransitionProbePhase::pre_sample), "pre-sample") == 0);
        assert(std::strcmp(transition_probe_phase_name(TransitionProbePhase::post_sample), "post-sample") == 0);
        assert(std::strcmp(transition_probe_class_name(TransitionProbeNodeClass::clip), "clip") == 0);
        assert(std::strcmp(transition_probe_class_name(TransitionProbeNodeClass::state_machine), "state-machine") == 0);
        assert(std::strcmp(transition_probe_class_name(TransitionProbeNodeClass::blender), "blender") == 0);
        assert(std::strcmp(transition_probe_class_name(TransitionProbeNodeClass::blending_transition), "blending-transition") == 0);
        assert(std::strcmp(transition_probe_class_name(TransitionProbeNodeClass::generator_transition), "generator-transition") == 0);
        assert(std::strcmp(transition_probe_class_name(TransitionProbeNodeClass::behavior_reference), "behavior-reference") == 0);
        assert(std::strcmp(transition_probe_class_name(TransitionProbeNodeClass::modifier_generator), "modifier-generator") == 0);
        assert(std::strcmp(transition_probe_class_name(TransitionProbeNodeClass::unknown), "unknown") == 0);
    }

    void overflow_mask_covers_each_structural_cap()
    {
        TransitionProbeRecord record{};
        assert(!transition_probe_overflowed(record));

        record.flags = Transition_Probe_Flag_Unavailable;
        assert(!transition_probe_overflowed(record));
        record.flags = Transition_Probe_Flag_Name_Invalid;
        assert(!transition_probe_overflowed(record));

        for (std::uint16_t const flag : { Transition_Probe_Flag_State_Machine_Overflow,
                 Transition_Probe_Flag_Effect_Overflow, Transition_Probe_Flag_Blender_Overflow,
                 Transition_Probe_Flag_Child_Overflow, Transition_Probe_Flag_Internal_Overflow })
        {
            record.flags = flag;
            assert(transition_probe_overflowed(record));
        }
    }

    void zero_record_is_empty()
    {
        TransitionProbeRecord record{};
        assert(record.magic == 0);
        assert(record.version == 0);
        assert(record.state_machine_count == 0);
        assert(record.effect_count == 0);
        assert(record.blender_count == 0);
        assert(record.walked == 0);
        assert(record.active_nodes == 0);
    }

    void subgraph_bounds_are_the_registered_values()
    {
        assert(Transition_Subgraph_Bfr_Capacity == 8);
        assert(Transition_Subgraph_Node_Capacity == 256);
        assert(Transition_Subgraph_State_Machine_Capacity == 8);
        assert(Transition_Subgraph_Blender_Capacity == 8);
        assert(Transition_Subgraph_Child_Capacity == 8);
        assert(Transition_Subgraph_Equip_Max_Commanded == 13);
        assert(Transition_Subgraph_Unequip_Max_Commanded == 12);
    }

    void subgraph_window_is_bounded()
    {
        assert(!transition_subgraph_window_matches(TransitionProbeSegment::equip, 0));
        assert(transition_subgraph_window_matches(TransitionProbeSegment::equip, 1));
        assert(transition_subgraph_window_matches(TransitionProbeSegment::equip, 13));
        assert(!transition_subgraph_window_matches(TransitionProbeSegment::equip, 14));
        assert(!transition_subgraph_window_matches(TransitionProbeSegment::unequip, 0));
        assert(transition_subgraph_window_matches(TransitionProbeSegment::unequip, 1));
        assert(transition_subgraph_window_matches(TransitionProbeSegment::unequip, 12));
        assert(!transition_subgraph_window_matches(TransitionProbeSegment::unequip, 13));
        assert(!transition_subgraph_window_matches(TransitionProbeSegment::window, 1));
    }

    void subgraph_status_names_are_stable()
    {
        assert(std::strcmp(transition_subgraph_status_name(TransitionSubgraphStatus::ok), "ok") == 0);
        assert(std::strcmp(transition_subgraph_status_name(TransitionSubgraphStatus::unavailable), "unavailable") == 0);
        assert(std::strcmp(transition_subgraph_status_name(TransitionSubgraphStatus::unknown_behavior_class), "unknown-behavior-class") == 0);
        assert(std::strcmp(transition_subgraph_status_name(TransitionSubgraphStatus::no_active_nodes), "no-active-nodes") == 0);
        assert(std::strcmp(transition_subgraph_status_name(TransitionSubgraphStatus::invalid_array), "invalid-array") == 0);
        assert(std::strcmp(transition_subgraph_status_name(TransitionSubgraphStatus::inactive), "inactive") == 0);
    }

    void parent_chain_retains_shared_parents_and_skips_empty_slots()
    {
        // Nodes 1 and 2 both reference the seed, and node 3 references both.
        // Node 4 is a sibling with no path to the seed.
        ParentChainChildRange const ranges[] = { { -1, 0 }, { 0, 2 }, { 2, 1 }, { 3, 3 }, { -1, 0 } };
        std::int32_t const indices[] = { 0, -1, 0, 1, 2, 4 };
        ParentChainTopology const chain = trace_parent_chain(ranges, indices, 0);

        assert(chain.status == ParentChainStatus::e_ok);
        assert(chain.node_count == 4 && chain.edge_count == 4 && chain.roots == 1 && chain.empty_slots == 1);
        assert(chain.path[0] && chain.path[1] && chain.path[2] && chain.path[3] && !chain.path[4]);
        std::uint32_t slots{};
        for (std::size_t i = 0; i < chain.edge_count; ++i)
        {
            ParentChainEdge const edge = chain.edges[i];
            assert(indices[edge.slot] == edge.child);
            slots |= 1u << edge.slot;
        }
        assert(slots == ((1u << 0) | (1u << 2) | (1u << 3) | (1u << 4)));
    }

    void parent_chain_rejects_invalid_topology()
    {
        ParentChainChildRange ranges[] = { { 1, 1 }, { 0, 1 }, { 2, 2 } };
        std::int32_t const indices[] = { 0, 1, 0 };
        ParentChainTopology const invalid_range = trace_parent_chain(ranges, indices, 0);

        assert(invalid_range.status == ParentChainStatus::e_invalid_range);
        assert(invalid_range.node_count == 0 && invalid_range.edge_count == 0);

        // Fix the range, leaving a cycle between 0 and 1 and a valid root at 2.
        ranges[2].count = 1;
        ParentChainTopology const cycle = trace_parent_chain(ranges, indices, 0);
        assert(cycle.status == ParentChainStatus::e_cycle);
        assert(cycle.node_count == 3 && cycle.edge_count == 3 && cycle.roots == 1);
    }

    // v231: the branch rule. A clip counts when some chain of parents above it is selected at
    // every enclosing state machine. isActive is not an input: the v230 rule, which also demanded
    // it, rejected every captured clip in the 2026-12-13 22:39 session, and that log does not say
    // which of its two terms did so. v231 keeps the selection term alone and prints isActive.
    // v232: the 23:55 session set the flag on every machine and cut every clip off at the
    // transition effect a state machine has on the chain while it blends; the selection now takes
    // that edge as selected, and a selected clip reports how many machines its shortest selected
    // path crosses.
    void selected_branch_accepts_when_every_enclosing_machine_selects()
    {
        // Node 1 (not a machine) references the seed, machine 2 references node 1 and machine 3
        // references machine 2.
        ParentChainChildRange const ranges[] = { { -1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 }, { -1, 0 } };
        std::int32_t const indices[] = { 0, 1, 2 };
        ParentChainTopology const chain = trace_parent_chain(ranges, indices, 0);
        assert(chain.status == ParentChainStatus::e_ok && chain.edge_count == 3);

        auto const selects = [](std::size_t, std::size_t) -> std::optional<bool> { return true; };
        BranchSelection const every = select_branch(chain, 0, selects);
        assert(every.selected && !every.block);
        assert(every.depth == 3);

        // A parent that is not a state machine has nothing to satisfy and is not counted.
        auto const only_machines = [](std::size_t parent, std::size_t) -> std::optional<bool>
        { return parent == 1 ? std::nullopt : std::optional<bool>{ true }; };
        BranchSelection const machines_only = select_branch(chain, 0, only_machines);
        assert(machines_only.selected && machines_only.depth == 2);

        // No state machine encloses the seed at all.
        auto const none = [](std::size_t, std::size_t) -> std::optional<bool> { return std::nullopt; };
        BranchSelection const bare = select_branch(chain, 0, none);
        assert(bare.selected && bare.depth == 0);
    }

    void selected_branch_stops_at_the_machine_that_sits_elsewhere()
    {
        ParentChainChildRange const ranges[] = { { -1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 }, { -1, 0 } };
        std::int32_t const indices[] = { 0, 1, 2 };
        ParentChainTopology const chain = trace_parent_chain(ranges, indices, 0);
        assert(chain.status == ParentChainStatus::e_ok);

        // The inner machine agrees and the outer one sits on another state: the clip is not on a
        // selected branch, and the report names the outer machine and the child it rejected.
        auto const outer_elsewhere = [](std::size_t parent, std::size_t) -> std::optional<bool>
        { return parent == 1 ? std::nullopt : std::optional<bool>{ parent == 2 }; };
        BranchSelection const blocked = select_branch(chain, 0, outer_elsewhere);
        assert(!blocked.selected && blocked.block);
        assert(blocked.block->parent == 3 && blocked.block->child == 2);
    }

    // 0_Master.hkx references StaffRight_Equip.hkx from state 8 and from state 12 of
    // Magic_Equip_Behavior: one object, two parents. A clip the machine has left behind can be
    // the very object it holds now.
    void selected_branch_needs_one_path_of_a_shared_node()
    {
        // The seed has two parents and both are state machines.
        ParentChainChildRange const ranges[] = { { -1, 0 }, { 0, 1 }, { 1, 1 }, { -1, 0 } };
        std::int32_t const indices[] = { 0, 0 };
        ParentChainTopology const chain = trace_parent_chain(ranges, indices, 0);
        assert(chain.status == ParentChainStatus::e_ok && chain.edge_count == 2);

        auto const both = [](std::size_t, std::size_t) -> std::optional<bool> { return true; };
        BranchSelection const either = select_branch(chain, 0, both);
        // Each parent is one machine above the clip.
        assert(either.selected && either.depth == 1);

        // One selected path carries the clip although the other parent sits elsewhere: the clip
        // is one object, and the parent that holds it reads its output.
        auto const one = [](std::size_t parent, std::size_t) -> std::optional<bool> { return parent == 1; };
        BranchSelection const shared = select_branch(chain, 0, one);
        assert(shared.selected && !shared.block);
        assert(shared.depth == 1);

        // With neither parent holding it no selected path is left. Either machine may be named;
        // both were reached from the top and neither selected the clip.
        auto const neither = [](std::size_t, std::size_t) -> std::optional<bool> { return false; };
        BranchSelection const blocked = select_branch(chain, 0, neither);
        assert(!blocked.selected && blocked.block && blocked.block->child == 0);
    }

    void selected_branch_reaches_through_a_shared_ancestor()
    {
        // The sharing sits above the clip: node 1 references the seed, node 2 references node 1,
        // and machines 3 and 4 both reference node 2.
        ParentChainChildRange const ranges[] = { { -1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 }, { 3, 1 } };
        std::int32_t const indices[] = { 0, 1, 2, 2 };
        ParentChainTopology const chain = trace_parent_chain(ranges, indices, 0);
        assert(chain.status == ParentChainStatus::e_ok && chain.edge_count == 4);

        auto const one = [](std::size_t parent, std::size_t) -> std::optional<bool>
        { return parent == 3 ? std::optional<bool>{ true } : parent == 4 ? std::optional<bool>{ false } : std::nullopt; };
        BranchSelection const shared = select_branch(chain, 0, one);
        assert(shared.selected && !shared.block);
        assert(shared.depth == 1);

        auto const neither = [](std::size_t parent, std::size_t) -> std::optional<bool>
        { return parent == 3 || parent == 4 ? std::optional<bool>{ false } : std::nullopt; };
        BranchSelection const blocked = select_branch(chain, 0, neither);
        assert(!blocked.selected && blocked.block && blocked.block->child == 2);
    }

    void selected_branch_takes_the_open_one_of_two_chains()
    {
        // Machine 1 references the seed and machine 2 references machine 1; node 3 (not a
        // machine) references the seed as well and machine 4 references node 3.
        ParentChainChildRange const ranges[] = { { -1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 }, { 3, 1 } };
        std::int32_t const indices[] = { 0, 1, 0, 3 };
        ParentChainTopology const chain = trace_parent_chain(ranges, indices, 0);
        assert(chain.status == ParentChainStatus::e_ok && chain.edge_count == 4);

        // Machine 2 sits elsewhere while machine 4 holds node 3: the clip is still reached.
        auto const second_open = [](std::size_t parent, std::size_t) -> std::optional<bool>
        { return parent == 2 ? std::optional<bool>{ false }
                : parent == 1 || parent == 4 ? std::optional<bool>{ true } : std::nullopt; };
        BranchSelection const open = select_branch(chain, 0, second_open);
        assert(open.selected && open.depth == 1);

        // Machine 4 leaves as well. The blocker is a machine the top of the chain did reach, not
        // machine 1, which no open path leads to.
        auto const both_closed = [](std::size_t parent, std::size_t) -> std::optional<bool>
        { return parent == 2 || parent == 4 ? std::optional<bool>{ false }
                : parent == 1 ? std::optional<bool>{ true } : std::nullopt; };
        BranchSelection const blocked = select_branch(chain, 0, both_closed);
        assert(!blocked.selected && blocked.block);
        assert(blocked.block->parent == 2 || blocked.block->parent == 4);
    }

    // v232: one staff equip selects three clips under one composite state. The state's own clip
    // is the one whose chain crosses the fewest state machines.
    void selected_branch_depth_is_the_fewest_machines_of_the_selected_paths()
    {
        // Two chains reach the seed: 2 -> 1 -> 0 and 4 -> 3 -> 1 -> 0.
        ParentChainChildRange const ranges[] = { { -1, 0 }, { 0, 1 }, { 1, 1 }, { 1, 1 }, { 3, 1 } };
        std::int32_t const indices[] = { 0, 1, 1, 3 };
        ParentChainTopology const chain = trace_parent_chain(ranges, indices, 0);
        assert(chain.status == ParentChainStatus::e_ok && chain.edge_count == 4);

        // Every parent a machine that selects: the shorter chain wins.
        auto const all = [](std::size_t, std::size_t) -> std::optional<bool> { return true; };
        BranchSelection const shortest = select_branch(chain, 0, all);
        assert(shortest.selected && shortest.depth == 2);

        // The shorter chain closed at its top: the longer one carries the clip.
        auto const top_closed = [](std::size_t parent, std::size_t) -> std::optional<bool>
        { return parent == 2 ? std::optional<bool>{ false } : std::optional<bool>{ true }; };
        BranchSelection const longer = select_branch(chain, 0, top_closed);
        assert(longer.selected && longer.depth == 3);

        // Machines on the longer chain only: that chain crosses two, the other none.
        auto const machines_below = [](std::size_t parent, std::size_t) -> std::optional<bool>
        { return parent == 4 || parent == 3 ? std::optional<bool>{ true } : std::nullopt; };
        assert(select_branch(chain, 0, machines_below).depth == 0);
    }

    // v232: while a state machine blends, its child on the chain is the active transition and
    // the state's generator follows from that child.
    void chain_reaches_follows_edges_parent_to_child()
    {
        // 3 -> 2 -> 1 -> 0: the machine at 3 has node 2 on the chain, node 1 follows from it.
        ParentChainChildRange const ranges[] = { { -1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } };
        std::int32_t const indices[] = { 0, 1, 2 };
        ParentChainTopology const chain = trace_parent_chain(ranges, indices, 0);
        assert(chain.status == ParentChainStatus::e_ok);

        assert(chain_reaches(chain, 2, 1));
        assert(chain_reaches(chain, 3, 0));
        assert(chain_reaches(chain, 1, 1));
        // Edges run one way: the generator does not reach the transition above it.
        assert(!chain_reaches(chain, 1, 2));
        // A node outside the chain, and an index outside the active list.
        assert(!chain_reaches(chain, 5, 1));
        assert(!chain_reaches(chain, 1, chain.path.size()));

        // A cycle leaves no usable edge list, whatever the nodes reference.
        ParentChainChildRange const cyclic[] = { { 1, 1 }, { 0, 1 }, { 2, 1 } };
        std::int32_t const cyclic_indices[] = { 0, 1, 0 };
        ParentChainTopology const cycle = trace_parent_chain(cyclic, cyclic_indices, 0);
        assert(cycle.status == ParentChainStatus::e_cycle);
        assert(!chain_reaches(cycle, 0, 1));
    }

    void selected_branch_rejects_an_unusable_chain()
    {
        // A cycle between 0 and 1 leaves no root to start a selected branch from.
        ParentChainChildRange const ranges[] = { { 1, 1 }, { 0, 1 }, { 2, 1 } };
        std::int32_t const indices[] = { 0, 1, 0 };
        ParentChainTopology const cycle = trace_parent_chain(ranges, indices, 0);
        assert(cycle.status == ParentChainStatus::e_cycle);

        // Whatever the machines answer, an unusable chain selects nothing and names no machine.
        auto const selects = [](std::size_t, std::size_t) -> std::optional<bool> { return true; };
        BranchSelection const rejected = select_branch(cycle, 0, selects);
        assert(!rejected.selected && !rejected.block);
    }
}

int main()
{
    capacities_and_budget_are_the_registered_values();
    names_are_truncated_and_terminated();
    names_are_stable();
    overflow_mask_covers_each_structural_cap();
    zero_record_is_empty();
    subgraph_bounds_are_the_registered_values();
    subgraph_window_is_bounded();
    subgraph_status_names_are_stable();
    parent_chain_retains_shared_parents_and_skips_empty_slots();
    parent_chain_rejects_invalid_topology();
    selected_branch_accepts_when_every_enclosing_machine_selects();
    selected_branch_stops_at_the_machine_that_sits_elsewhere();
    selected_branch_needs_one_path_of_a_shared_node();
    selected_branch_reaches_through_a_shared_ancestor();
    selected_branch_takes_the_open_one_of_two_chains();
    selected_branch_depth_is_the_fewest_machines_of_the_selected_paths();
    chain_reaches_follows_edges_parent_to_child();
    selected_branch_rejects_an_unusable_chain();
    return 0;
}
