//
// Created by AmazingBuff on 2026/12/04.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/child_sync_probe_policy.h"

#include <cassert>
#include <cstdio>

#ifdef NDEBUG
#error This test requires assertions.
#endif

using test_plugin::animation::behavior_graph::ChildActivationVerdict;
using test_plugin::animation::behavior_graph::classify_child_entry;
using test_plugin::animation::behavior_graph::CloneRule;
using test_plugin::animation::behavior_graph::clone_rule_for;
using test_plugin::animation::behavior_graph::census_row_shows_instance;
using test_plugin::animation::behavior_graph::binding_can_apply;
using test_plugin::animation::behavior_graph::binding_feeds_member;
using test_plugin::animation::behavior_graph::Binding_Mode_Get;
using test_plugin::animation::behavior_graph::Binding_Mode_Set;
using test_plugin::animation::behavior_graph::classify_reference_child;
using test_plugin::animation::behavior_graph::ReferenceChildState;
using test_plugin::animation::behavior_graph::clone_state_gets_instance;
using test_plugin::animation::behavior_graph::clone_state_reaches_free_path;
using test_plugin::animation::behavior_graph::node_has_runtime_instance;
using test_plugin::animation::behavior_graph::Node_Info_Stride;
using test_plugin::animation::behavior_graph::Node_Info_Unk88_Offset;
using test_plugin::animation::behavior_graph::child_sync_index_valid;
using test_plugin::animation::behavior_graph::child_sync_is_reportable;
using test_plugin::animation::behavior_graph::classify_input_table;
using test_plugin::animation::behavior_graph::Behavior_Reference_Child_Offset;
using test_plugin::animation::behavior_graph::InputTableOwner;
using test_plugin::animation::behavior_graph::Probe_Word_Limit;
using test_plugin::animation::behavior_graph::Weapon_Type_Mace;

namespace
{
    // The child pointer offset is not a guess: UpdateSync at RVA 0xACCE90 loads [rcx+50h] and
    // tests byte [rax+42h] against the clone state. Pinning the constant keeps a later edit from
    // silently retargeting the probe at the wrong member.
    void the_child_offset_matches_the_disassembled_load()
    {
        assert(Behavior_Reference_Child_Offset == 0x50);
    }

    void a_missing_child_is_not_reportable()
    {
        assert(!child_sync_is_reportable(0, 19));
    }

    void an_unreadable_word_array_is_not_reportable()
    {
        assert(!child_sync_is_reportable(0x1000, 0));
        assert(!child_sync_is_reportable(0x1000, -1));
        assert(!child_sync_is_reportable(0x1000, Probe_Word_Limit + 1));
    }

    void a_live_child_with_words_is_reportable()
    {
        // weapequip declares 19 variables; that is the shape the probe expects to see.
        assert(child_sync_is_reportable(0x1000, 19));
        assert(child_sync_is_reportable(0x1000, 1));
        assert(child_sync_is_reportable(0x1000, Probe_Word_Limit));
    }

    // var[12] in a 19-word child is addressable; 19 and -1 are not.
    void index_bounds_are_exact()
    {
        assert(child_sync_index_valid(0, 19));
        assert(child_sync_index_valid(12, 19));
        assert(child_sync_index_valid(18, 19));
        assert(!child_sync_index_valid(19, 19));
        assert(!child_sync_index_valid(-1, 19));
        assert(!child_sync_index_valid(0, 0));
    }

    // v177: the whole path-one question reduces to which array the equip child reads. These
    // cases pin the classifier so a run's "child-reads=source/private/standalone" is decided by
    // the same rule the offline test asserts, not by a fresh reading of the log.
    void an_unactivated_child_is_unknown()
    {
        assert(classify_input_table(0, 0x1000, 0x2000) == InputTableOwner::kUnknown);
    }

    void a_child_sharing_the_source_array_reads_the_source()
    {
        assert(classify_input_table(0x2000, 0x1000, 0x2000) == InputTableOwner::kSource);
    }

    void a_child_sharing_the_private_array_reads_the_private()
    {
        assert(classify_input_table(0x1000, 0x1000, 0x2000) == InputTableOwner::kPrivate);
    }

    void a_child_with_its_own_array_is_standalone()
    {
        assert(classify_input_table(0x3000, 0x1000, 0x2000) == InputTableOwner::kStandalone);
    }

    // The source table is the fallback identity when the private one is unreadable, so a
    // private-array miss must not be mistaken for "shares source".
    void an_empty_private_table_does_not_mask_a_source_match()
    {
        assert(classify_input_table(0x2000, 0, 0x2000) == InputTableOwner::kSource);
        assert(classify_input_table(0x1000, 0, 0x2000) == InputTableOwner::kStandalone);
    }

    // Mac_Equip sits at index 4 of WeapRightReplace_ForceEquipMSG; a run that reports the child
    // holding 0 is therefore looking at the H2H branch, not at the mace branch.
    void the_mace_branch_index_is_four()
    {
        assert(Weapon_Type_Mace == 4);
    }

    // v178: 60079 gates every active-node entry on unk88 (+0x88). Zero skips the entry; non-zero
    // runs it through vtable slot 7 (Deactivate). The two outcomes are different failures, so the
    // classifier must keep them apart instead of collapsing both into "not activated".
    void a_zero_unk88_entry_is_skipped()
    {
        assert(classify_child_entry(true, false) == ChildActivationVerdict::kSkipped);
    }

    void a_nonzero_unk88_entry_is_deactivated()
    {
        assert(classify_child_entry(true, true) == ChildActivationVerdict::kDeactivated);
    }

    void a_missing_entry_has_no_verdict()
    {
        assert(classify_child_entry(false, false) == ChildActivationVerdict::kUnknown);
        assert(classify_child_entry(false, true) == ChildActivationVerdict::kUnknown);
    }

    // The offsets are what the disassembly reads; pinning them keeps a later edit from silently
    // pointing the probe at the wrong field of a 0x90-byte record.
    void the_node_info_offsets_match_the_walk()
    {
        assert(Node_Info_Unk88_Offset == 0x88);
        assert(Node_Info_Stride == 0x90);
    }

    // v179: all four cloneState consumers test for kClone. Pin which values qualify so the census
    // line and this test cannot drift apart.
    void only_kclone_gets_a_runtime_instance()
    {
        assert(!clone_state_gets_instance(0));  // kDefault
        assert(!clone_state_gets_instance(1));  // kTemplate
        assert(clone_state_gets_instance(2));   // kClone
        assert(!clone_state_gets_instance(3));  // kShareable: shares the parent's array instead
    }

    void the_free_path_accepts_clone_and_shareable()
    {
        assert(!clone_state_reaches_free_path(0));
        assert(!clone_state_reaches_free_path(1));
        assert(clone_state_reaches_free_path(2));
        assert(clone_state_reaches_free_path(3));
    }

    // nodeClone == nodeTemplate is exactly the "no instance" shape v178 observed on WeapEquipBFR.
    void a_node_sharing_its_template_has_no_instance()
    {
        assert(!node_has_runtime_instance(0x1000, 0x1000));
        assert(!node_has_runtime_instance(0, 0x1000));
        assert(!node_has_runtime_instance(0x1000, 0));
        assert(node_has_runtime_instance(0x1000, 0x2000));
    }

    // v180: the guarded clone slot clones only bound nodes. The three wrapper slots
    // (0xAB2160/0xACCE30/0xAEAF10) have no allocation path at all, so they are a third case and
    // must not be folded into "unbound".
    void bound_nodes_clone_and_unbound_nodes_share()
    {
        assert(clone_rule_for(true, false) == CloneRule::kClones);
        assert(clone_rule_for(false, false) == CloneRule::kShares);
    }

    void wrapper_slots_never_allocate()
    {
        assert(clone_rule_for(true, true) == CloneRule::kWrapper);
        assert(clone_rule_for(false, true) == CloneRule::kWrapper);
    }

    // A row where both counts are non-zero is a mixed group, not evidence either way; only a row
    // with distinct clones and no shared entries proves an instance exists for that kind. The
    // predicate takes the two presence flags, not counts, so an int cannot be passed by mistake.
    void only_a_pure_distinct_row_proves_an_instance()
    {
        assert(census_row_shows_instance(true, false));   // instances only
        assert(!census_row_shows_instance(true, true));   // mixed group
        assert(!census_row_shows_instance(false, true));  // shared only
        assert(!census_row_shows_instance(false, false)); // empty row
    }

    // v181: a reference child can be in three states, and only the last one means the graph is
    // usable for selection. A child that declares variables but owns no word array is the shape
    // v177/v178 measured on WeapEquipBFR: data loaded, value set did not.
    // v183: 0xAE5080 short-circuits on a null data before it ever reads the value set, so all
    // three conditions must hold for a binding to reach the selector member.
    // v186: only a get-mode binding for the exact variable index feeds the member. A set-mode
    // binding on the same index would push the member's value into the variable instead.
    void only_a_get_binding_feeds_the_member()
    {
        assert(binding_feeds_member(true, Binding_Mode_Get, 12, 12));
        assert(!binding_feeds_member(true, Binding_Mode_Set, 12, 12));
        assert(!binding_feeds_member(true, Binding_Mode_Get, 13, 12));
        assert(!binding_feeds_member(false, Binding_Mode_Get, 12, 12));
    }

    void a_binding_needs_a_graph_with_data_and_words()
    {
        assert(binding_can_apply(true, true, 0x1000));
        assert(!binding_can_apply(true, true, 0));    // no word array
        assert(!binding_can_apply(true, false, 0x1000));  // no data: je at 0x140ae50c1
        assert(!binding_can_apply(false, true, 0x1000));  // nodeClone is not a graph
    }

    void a_reference_child_state_follows_its_table_and_declaration()
    {
        assert(classify_reference_child(false, 0, -1) == ReferenceChildState::kMissing);
        assert(classify_reference_child(false, 0x1000, 19) == ReferenceChildState::kMissing);
        assert(classify_reference_child(true, 0, -1) == ReferenceChildState::kNoData);
        // Data present (declares 19 variables) but no word array: the shape v177/v178 measured.
        assert(classify_reference_child(true, 0, 19) == ReferenceChildState::kNoValues);
        assert(classify_reference_child(true, 0x1000, 19) == ReferenceChildState::kRunnable);
    }
}

int main()
{
    the_child_offset_matches_the_disassembled_load();
    a_missing_child_is_not_reportable();
    an_unreadable_word_array_is_not_reportable();
    a_live_child_with_words_is_reportable();
    index_bounds_are_exact();
    an_unactivated_child_is_unknown();
    a_child_sharing_the_source_array_reads_the_source();
    a_child_sharing_the_private_array_reads_the_private();
    a_child_with_its_own_array_is_standalone();
    an_empty_private_table_does_not_mask_a_source_match();
    the_mace_branch_index_is_four();
    a_zero_unk88_entry_is_skipped();
    a_nonzero_unk88_entry_is_deactivated();
    a_missing_entry_has_no_verdict();
    the_node_info_offsets_match_the_walk();
    bound_nodes_clone_and_unbound_nodes_share();
    wrapper_slots_never_allocate();
    only_a_pure_distinct_row_proves_an_instance();
    only_a_get_binding_feeds_the_member();
    a_binding_needs_a_graph_with_data_and_words();
    a_reference_child_state_follows_its_table_and_declaration();
    only_kclone_gets_a_runtime_instance();
    the_free_path_accepts_clone_and_shareable();
    a_node_sharing_its_template_has_no_instance();
    std::puts("24 child sync probe cases passed (engine-free)");
}
