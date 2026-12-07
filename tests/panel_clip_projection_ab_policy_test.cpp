//
// Created by AmazingBuff on 2026/12/08.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/panel_clip_projection_ab_policy.h"

#include <cassert>
#include <cstdio>
#include <string_view>

#ifdef NDEBUG
#error This test requires assertions.
#endif

using test_plugin::animation::behavior_graph::panel_clip_projection::classify_state_machine_outcome;
using test_plugin::animation::behavior_graph::panel_clip_projection::Default_Behavior_Name;
using test_plugin::animation::behavior_graph::panel_clip_projection::equipped_write_mode_name;
using test_plugin::animation::behavior_graph::panel_clip_projection::equipped_write_value;
using test_plugin::animation::behavior_graph::panel_clip_projection::EquippedWriteMode;
using test_plugin::animation::behavior_graph::panel_clip_projection::MT_Behavior_State_Id;
using test_plugin::animation::behavior_graph::panel_clip_projection::parse_equipped_write_mode;
using test_plugin::animation::behavior_graph::panel_clip_projection::read_selector_index_sample;
using test_plugin::animation::behavior_graph::panel_clip_projection::read_state_machine_sample;
using test_plugin::animation::behavior_graph::panel_clip_projection::reachable_equip_source_states;
using test_plugin::animation::behavior_graph::panel_clip_projection::selector_selected_expected_branch;
using test_plugin::animation::behavior_graph::panel_clip_projection::state_machine_can_reach_equip;
using test_plugin::animation::behavior_graph::panel_clip_projection::state_machine_in_equip_state;
using test_plugin::animation::behavior_graph::panel_clip_projection::state_machine_outcome_name;
using test_plugin::animation::behavior_graph::panel_clip_projection::StateMachineOutcome;
using test_plugin::animation::behavior_graph::panel_clip_projection::Weap_Equip_State_Id;

namespace
{
    void parse_selects_the_two_groups()
    {
        assert(parse_equipped_write_mode("weapon-type") == EquippedWriteMode::e_weapon_type);
        assert(parse_equipped_write_mode("WeaponType") == EquippedWriteMode::e_weapon_type);
        assert(parse_equipped_write_mode("type") == EquippedWriteMode::e_weapon_type);
        assert(parse_equipped_write_mode("") == EquippedWriteMode::e_weapon_type);
        assert(parse_equipped_write_mode("observed") == EquippedWriteMode::e_observed);
        assert(parse_equipped_write_mode("ZERO") == EquippedWriteMode::e_observed);
    }

    void unknown_text_keeps_the_product_default()
    {
        // A typo must not silently pick a group mid-experiment; the caller logs and keeps the
        // shipped behaviour.
        assert(!parse_equipped_write_mode("observedx"));
        assert(!parse_equipped_write_mode("4/0"));
    }

    void group_names_are_stable_for_log_parsing()
    {
        assert(std::string_view{ equipped_write_mode_name(EquippedWriteMode::e_weapon_type) } == "weapon-type");
        assert(std::string_view{ equipped_write_mode_name(EquippedWriteMode::e_observed) } == "observed");
    }

    void the_two_groups_write_different_values()
    {
        // The mace is type 4 and the source is sheathed, so the groups are 4 and 0.
        assert(equipped_write_value(EquippedWriteMode::e_weapon_type, 0, 4) == 4);
        assert(equipped_write_value(EquippedWriteMode::e_observed, 0, 4) == 0);
        // `observed` follows the source rather than hardcoding 0: a drawn source would show 4.
        assert(equipped_write_value(EquippedWriteMode::e_observed, 4, 4) == 4);
        assert(equipped_write_value(EquippedWriteMode::e_weapon_type, 4, 4) == 4);
    }

    void state_machine_index_splits_off_the_entered_bit()
    {
        // Survivor-save-style packing: bit0 entered, high bits index.
        auto sample = read_state_machine_sample(true, 10, 0, 0, static_cast<std::uint16_t>((3 << 1) | 1), 179, true, 9);
        assert(sample.found);
        assert(sample.entered);
        assert(sample.state_index == 3);
        assert(sample.current_state_id == 10);
        assert(sample.sync_variable_index == 179);
        assert(sample.is_active);
        assert(sample.state_count == 9);

        auto not_entered = read_state_machine_sample(true, 0, 0, 0, static_cast<std::uint16_t>(0 << 1), 35, true, 9);
        assert(!not_entered.entered);
        assert(not_entered.state_index == 0);
    }

    void absent_sample_reports_nothing_else()
    {
        auto sample = read_state_machine_sample(false, 99, 99, 99, 0xFFFF, 99, true, 99);
        assert(!sample.found);
        assert(sample.current_state_id == 0);
        assert(sample.sync_variable_index == -1);
        assert(sample.state_count == 0);
    }

    void equip_state_is_the_documented_id()
    {
        auto in_equip = read_state_machine_sample(true, Weap_Equip_State_Id, 0, 0, 0, 179, true, 9);
        assert(state_machine_in_equip_state(in_equip));
        auto in_idle = read_state_machine_sample(true, 1, 0, 0, 0, 179, true, 9);
        assert(!state_machine_in_equip_state(in_idle));
        auto absent = read_state_machine_sample(false, Weap_Equip_State_Id, 0, 0, 0, 179, true, 9);
        assert(!state_machine_in_equip_state(absent));
    }

    void the_hkx_node_name_is_the_literal_the_contract_uses()
    {
        assert(Default_Behavior_Name == "Default_Behavior");
    }

    void only_readied_and_unequip_can_reach_the_equip_state()
    {
        // 0_Master's MT_Behavior_State carries the same WeapEquip(2) event but its target state
        // 10 is MT_Shield_State, an inner state - not this machine's Weap_Equip_State. Landing
        // in state 0 therefore cannot reach the equip subtree, which is the whole reason the
        // starting state has to be logged.
        auto mt = read_state_machine_sample(true, MT_Behavior_State_Id, 0, 0, 0, 179, true, 9);
        assert(!state_machine_can_reach_equip(mt));

        auto readied = read_state_machine_sample(true, 1, 0, 0, 0, 179, true, 9);
        assert(state_machine_can_reach_equip(readied));

        auto unequip = read_state_machine_sample(true, 12, 0, 0, 0, 179, true, 9);
        assert(state_machine_can_reach_equip(unequip));

        auto absent = read_state_machine_sample(false, 1, 0, 0, 0, 179, true, 9);
        assert(!state_machine_can_reach_equip(absent));

        assert(reachable_equip_source_states().size() == 2);
    }

    void outcome_separates_the_three_failure_shapes()
    {
        assert(classify_state_machine_outcome(false, false, false) == StateMachineOutcome::e_absent);
        assert(classify_state_machine_outcome(true, false, false) == StateMachineOutcome::e_never_entered);
        assert(classify_state_machine_outcome(true, true, false) == StateMachineOutcome::e_held);
        assert(classify_state_machine_outcome(true, true, true) == StateMachineOutcome::e_rolled_back);

        // The 2026-12-08 run: state 10 at after-dispatch, back at 0 by after-update-1. An
        // entry-only rule reported `held` for exactly this shape, so the exit must win.
        assert(classify_state_machine_outcome(true, true, true) == StateMachineOutcome::e_rolled_back);
        // Entering and staying is the only `held` case.
        assert(classify_state_machine_outcome(true, true, false) == StateMachineOutcome::e_held);

        assert(std::string_view{ state_machine_outcome_name(StateMachineOutcome::e_absent) } == "absent");
        assert(std::string_view{ state_machine_outcome_name(StateMachineOutcome::e_never_entered) } == "never-entered");
        assert(std::string_view{ state_machine_outcome_name(StateMachineOutcome::e_held) } == "held");
        assert(std::string_view{ state_machine_outcome_name(StateMachineOutcome::e_rolled_back) } == "rolled-back");
    }

    void selector_effective_index_tracks_a_change()
    {
        // First observation has no previous value, so it cannot report a change.
        auto first = read_selector_index_sample(true, 4, 4, 13, -1);
        assert(first.found);
        assert(!first.changed);
        assert(first.requested == 4);
        assert(first.effective == 4);
        assert(first.generator_count == 13);

        auto same = read_selector_index_sample(true, 4, 4, 13, 4);
        assert(!same.changed);

        // 4 -> 0 is the world's standing equip pair at both levels.
        auto moved = read_selector_index_sample(true, 4, 0, 13, 4);
        assert(moved.changed);
        assert(selector_selected_expected_branch(moved, 0));
        assert(!selector_selected_expected_branch(moved, 4));
    }

    void absent_selector_reports_nothing()
    {
        auto absent = read_selector_index_sample(false, 4, 4, 13, 4);
        assert(!absent.found);
        assert(absent.requested == -1);
        assert(absent.effective == -1);
        assert(absent.generator_count == 0);
        assert(!absent.changed);
        assert(!selector_selected_expected_branch(absent, 4));
    }
}

int main()
{
    parse_selects_the_two_groups();
    unknown_text_keeps_the_product_default();
    group_names_are_stable_for_log_parsing();
    the_two_groups_write_different_values();
    state_machine_index_splits_off_the_entered_bit();
    absent_sample_reports_nothing_else();
    equip_state_is_the_documented_id();
    the_hkx_node_name_is_the_literal_the_contract_uses();
    only_readied_and_unequip_can_reach_the_equip_state();
    outcome_separates_the_three_failure_shapes();
    selector_effective_index_tracks_a_change();
    absent_selector_reports_nothing();
    std::printf("panel clip projection A/B policy: 12 cases passed\n");
    return 0;
}
