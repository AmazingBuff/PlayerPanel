//
// Created by AmazingBuff on 2026/12/08.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/panel_clip_projection_ab_policy.h"

#include <cassert>
#include <cstdio>
#include <limits>
#include <string_view>

#ifdef NDEBUG
#error This test requires assertions.
#endif

using test_plugin::animation::behavior_graph::panel_clip_projection::classify_state_machine_outcome;
using test_plugin::animation::behavior_graph::panel_clip_projection::classify_substep_rollback;
using test_plugin::animation::behavior_graph::panel_clip_projection::Default_Behavior_Name;
using test_plugin::animation::behavior_graph::panel_clip_projection::equipped_write_mode_name;
using test_plugin::animation::behavior_graph::panel_clip_projection::equipped_write_value;
using test_plugin::animation::behavior_graph::panel_clip_projection::EquippedWriteMode;
using test_plugin::animation::behavior_graph::panel_clip_projection::Event_Queue_Element_Limit;
using test_plugin::animation::behavior_graph::panel_clip_projection::format_event_ids;
using test_plugin::animation::behavior_graph::panel_clip_projection::format_instance_trace;
using test_plugin::animation::behavior_graph::panel_clip_projection::format_state_trace;
using test_plugin::animation::behavior_graph::panel_clip_projection::MachineIdentitySample;
using test_plugin::animation::behavior_graph::panel_clip_projection::MT_Behavior_State_Id;
using test_plugin::animation::behavior_graph::panel_clip_projection::parse_equipped_write_mode;
using test_plugin::animation::behavior_graph::panel_clip_projection::playback_clock_trend;
using test_plugin::animation::behavior_graph::panel_clip_projection::capture_accepts_mode;
using test_plugin::animation::behavior_graph::panel_clip_projection::capture_mode_gate_name;
using test_plugin::animation::behavior_graph::panel_clip_projection::CaptureModeGate;
using test_plugin::animation::behavior_graph::panel_clip_projection::parse_capture_mode_gate;
using test_plugin::animation::behavior_graph::panel_clip_projection::parse_pipeline_shell_mode;
using test_plugin::animation::behavior_graph::panel_clip_projection::Playback_Looping;
using test_plugin::animation::behavior_graph::panel_clip_projection::Playback_Ping_Pong;
using test_plugin::animation::behavior_graph::panel_clip_projection::Playback_Single_Play;
using test_plugin::animation::behavior_graph::panel_clip_projection::Playback_User_Controlled;
using test_plugin::animation::behavior_graph::panel_clip_projection::pipeline_shell_mode_name;
using test_plugin::animation::behavior_graph::panel_clip_projection::PipelineShellMode;
using test_plugin::animation::behavior_graph::panel_clip_projection::read_event_queue_snapshot;
using test_plugin::animation::behavior_graph::panel_clip_projection::read_machine_identity_sample;
using test_plugin::animation::behavior_graph::panel_clip_projection::read_selector_index_sample;
using test_plugin::animation::behavior_graph::panel_clip_projection::read_state_machine_sample;
using test_plugin::animation::behavior_graph::panel_clip_projection::reachable_equip_source_states;
using test_plugin::animation::behavior_graph::panel_clip_projection::RollbackPath;
using test_plugin::animation::behavior_graph::panel_clip_projection::rollback_path_name;
using test_plugin::animation::behavior_graph::panel_clip_projection::is_completion_successor;
using test_plugin::animation::behavior_graph::panel_clip_projection::Magic_Equip_State_Id;
using test_plugin::animation::behavior_graph::panel_clip_projection::Magic_Unequip_State_Id;
using test_plugin::animation::behavior_graph::panel_clip_projection::Weap_Unequip_State_Id;
using test_plugin::animation::behavior_graph::panel_clip_projection::selector_selected_expected_branch;
using test_plugin::animation::behavior_graph::panel_clip_projection::snapshot_holds_event;
using test_plugin::animation::behavior_graph::panel_clip_projection::state_machine_can_reach_equip;
using test_plugin::animation::behavior_graph::panel_clip_projection::Weap_Equip_Event_Id;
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

    void mt_readied_and_unequip_can_reach_the_equip_state()
    {
        auto mt = read_state_machine_sample(true, MT_Behavior_State_Id, 0, 0, 0, 179, true, 9);
        assert(state_machine_can_reach_equip(mt));

        auto readied = read_state_machine_sample(true, 1, 0, 0, 0, 179, true, 9);
        assert(state_machine_can_reach_equip(readied));

        auto unequip = read_state_machine_sample(true, 12, 0, 0, 0, 179, true, 9);
        assert(state_machine_can_reach_equip(unequip));

        auto absent = read_state_machine_sample(false, 1, 0, 0, 0, 179, true, 9);
        assert(!state_machine_can_reach_equip(absent));

        assert(reachable_equip_source_states().size() == 3);
    }

    void outcome_distinguishes_completion_from_a_reset()
    {
        assert(classify_state_machine_outcome(false, false, false, -1) == StateMachineOutcome::e_absent);
        assert(classify_state_machine_outcome(true, false, false, 0) == StateMachineOutcome::e_never_entered);
        assert(classify_state_machine_outcome(true, true, false, 10) == StateMachineOutcome::e_held);
        assert(classify_state_machine_outcome(true, true, true, 0) == StateMachineOutcome::e_rolled_back);
        assert(classify_state_machine_outcome(true, true, true, 0, true) == StateMachineOutcome::e_settled_after_entry);
        assert(classify_state_machine_outcome(true, true, true, 1) == StateMachineOutcome::e_settled_after_entry);
        assert(classify_state_machine_outcome(true, true, true, 2) == StateMachineOutcome::e_settled_after_entry);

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

    // ---- v200: the first-step rollback path ----

    MachineIdentitySample identity(std::uintptr_t instance, std::int32_t state, bool a_found = true)
    {
        return read_machine_identity_sample(a_found, instance, instance, state,
            static_cast<std::uint16_t>(state), true, 111, 0, false, 0, false);
    }

    void equip_left_for_mt_state_is_a_revert()
    {
        // after-dispatch 10, then the first drive step commits 0 on the same machine.
        // 10's only exits go to 1, so landing on 0 is the 63602 revert.
        std::array const samples{ identity(0x1000, Weap_Equip_State_Id), identity(0x1000, 0) };
        auto verdict = classify_substep_rollback(samples);
        assert(verdict.path == RollbackPath::e_same_instance_reverted);
        assert(!verdict.completed);
        assert(verdict.exited_state == 0);
        assert(verdict.entered_index == 0);
        assert(verdict.exited_index == 1);
        assert(!verdict.queue_changed);
    }

    void equip_left_for_readied_is_a_completion()
    {
        // The sword round: request=3 completes 10 -> 1 Weap_Readied_State. Same clone, so the
        // mechanism is identical to the revert above; only the target differs.
        std::array const samples{ identity(0x1000, Weap_Equip_State_Id), identity(0x1000, 1) };
        auto verdict = classify_substep_rollback(samples);
        assert(verdict.path == RollbackPath::e_same_instance_completed);
        assert(verdict.completed);
        assert(verdict.exited_state == 1);
    }

    void unequip_left_for_mt_state_is_a_completion()
    {
        // 12 Weap_Unequip_State completes at 0 MT_Behavior_State (Unequip_Out). The same target
        // that reverts an equip completes an unequip, so the verdict must be per-domain.
        std::array const samples{ identity(0x1000, Weap_Unequip_State_Id), identity(0x1000, 0) };
        auto verdict = classify_substep_rollback(samples, Weap_Unequip_State_Id);
        assert(verdict.path == RollbackPath::e_same_instance_completed);
        assert(verdict.completed);
        assert(verdict.exited_state == 0);
    }

    void magic_domains_use_their_own_successor_states()
    {
        // 11 -> 2 Magic_Readied_State, or 1 when the left-hand MLh branch finishes.
        std::array const magic{ identity(0x1000, Magic_Equip_State_Id), identity(0x1000, 2) };
        assert(classify_substep_rollback(magic, Magic_Equip_State_Id).completed);
        std::array const magic_left{ identity(0x1000, Magic_Equip_State_Id), identity(0x1000, 1) };
        assert(classify_substep_rollback(magic_left, Magic_Equip_State_Id).completed);
        // 13 Magic_Unequip_State completes at 0.
        std::array const magic_out{ identity(0x1000, Magic_Unequip_State_Id), identity(0x1000, 0) };
        assert(classify_substep_rollback(magic_out, Magic_Unequip_State_Id).completed);
    }

    void different_instance_holding_zero_is_a_replacement()
    {
        // The active-tree walk cloned a new Default_Behavior and started it at startStateID=0.
        std::array const samples{ identity(0x1000, Weap_Equip_State_Id), identity(0x2000, 0) };
        auto verdict = classify_substep_rollback(samples);
        assert(verdict.path == RollbackPath::e_instance_replaced);
        assert(verdict.entered_index == 0);
        assert(verdict.exited_index == 1);
        // A replacement is its own mechanism, so it does not also claim a completion verdict.
        assert(!verdict.completed);
    }

    void queue_change_is_reported_separately_from_the_path()
    {
        // 63602 sets +0x243 and 63583 clears the cursor/count: the header moves while the
        // instance survives, so the queue line attributes the clear without changing the path.
        MachineIdentitySample before = read_machine_identity_sample(true, 0x1000, 0x1000, Weap_Equip_State_Id,
            static_cast<std::uint16_t>(Weap_Equip_State_Id), true, 111, 0xAABB, true, 0, false);
        MachineIdentitySample after = read_machine_identity_sample(true, 0x1000, 0x1000, 0,
            0, true, 97, 0xCCDD, true, 0xAABB, true);
        assert(after.queue_changed);
        std::array const samples{ before, after };
        auto verdict = classify_substep_rollback(samples);
        assert(verdict.path == RollbackPath::e_same_instance_reverted);
        assert(verdict.queue_changed);
    }

    void never_entered_and_held_are_distinct()
    {
        std::array const never{ identity(0x1000, 0), identity(0x1000, 0) };
        assert(classify_substep_rollback(never).path == RollbackPath::e_never_entered);

        std::array const held{ identity(0x1000, Weap_Equip_State_Id), identity(0x1000, Weap_Equip_State_Id) };
        auto verdict = classify_substep_rollback(held);
        assert(verdict.path == RollbackPath::e_held);
        assert(verdict.entered_index == 0);
        // A held run never left, so it must not report a target or a completion.
        assert(verdict.exited_state == -1);
        assert(!verdict.completed);
    }

    void absent_instance_is_its_own_path()
    {
        // The machine left the active set entirely, so the state word alone cannot say whether
        // it was written or discarded.
        std::array const samples{ identity(0x1000, Weap_Equip_State_Id), identity(0, 0, false) };
        assert(classify_substep_rollback(samples).path == RollbackPath::e_absent);
    }

    void empty_trace_reports_unknown()
    {
        assert(classify_substep_rollback(std::span<MachineIdentitySample const>{}).path == RollbackPath::e_unknown);
    }

    void trace_formats_keep_state_and_identity_aligned()
    {
        std::array const samples{ identity(0x1000, Weap_Equip_State_Id), identity(0x1000, Weap_Equip_State_Id),
            identity(0x2000, 0) };
        std::array<char, 48> states{};
        std::array<char, 48> instances{};
        const std::string_view state_text{ format_state_trace(samples, states) };
        const std::string_view instance_text{ format_instance_trace(samples, instances) };
        assert(state_text == "10>10>0");
        // One character per boundary: baseline, same pointer, replaced.
        assert(instance_text == "1=!");
    }

    // ---- v201: the event queue snapshot ----

    void queue_snapshot_reads_a_plausible_ring()
    {
        std::array const ids{ 2, 49, 75 };
        auto snapshot = read_event_queue_snapshot(true, 3, 1, 8, ids);
        assert(snapshot.found);
        assert(snapshot.readable);
        assert(!snapshot.implausible);
        assert(snapshot.count == 3);
        assert(snapshot.cursor == 1);
        assert(snapshot.capacity == 8);
        assert(snapshot.retained == 3);
        assert(!snapshot.truncated);
        assert(snapshot.ids[0] == 2);
        assert(snapshot.ids[2] == 75);
    }

    void queue_snapshot_flags_an_implausible_header()
    {
        std::array<std::int32_t, 1> const ids{ 2 };
        // Count above capacity.
        auto over = read_event_queue_snapshot(true, 99, 0, 8, ids);
        assert(over.found);
        assert(over.implausible);
        assert(!over.readable);
        // Cursor outside the ring while events are pending.
        auto outside = read_event_queue_snapshot(true, 1, 8, 8, ids);
        assert(outside.implausible);
        // Zero capacity with pending events.
        auto zero = read_event_queue_snapshot(true, 1, 0, 0, ids);
        assert(zero.implausible);
        // Negative count.
        auto negative = read_event_queue_snapshot(true, -1, 0, 8, ids);
        assert(negative.implausible);
    }

    void empty_queue_is_readable_but_holds_nothing()
    {
        auto empty = read_event_queue_snapshot(true, 0, 0, 8, std::span<std::int32_t const>{});
        assert(empty.readable);
        assert(!empty.implausible);
        assert(empty.retained == 0);
        assert(!snapshot_holds_event(empty, Weap_Equip_Event_Id));
    }

    void snapshot_holds_the_equip_event()
    {
        std::array<std::int32_t, 3> const with_equip{ 49, Weap_Equip_Event_Id, 75 };
        assert(snapshot_holds_event(read_event_queue_snapshot(true, 3, 0, 8, with_equip), Weap_Equip_Event_Id));
        std::array<std::int32_t, 2> const without{ 49, 75 };
        assert(!snapshot_holds_event(read_event_queue_snapshot(true, 2, 0, 8, without), Weap_Equip_Event_Id));
        // An implausible header never asserts a match, even if the ids happen to contain one.
        std::array<std::int32_t, 1> const suspicious{ Weap_Equip_Event_Id };
        assert(!snapshot_holds_event(read_event_queue_snapshot(true, 99, 0, 8, suspicious), Weap_Equip_Event_Id));
    }

    void queue_ids_format_in_ring_order()
    {
        std::array const ids{ 2, 49, 75 };
        std::array<char, 96> out{};
        const std::string_view text{ format_event_ids(read_event_queue_snapshot(true, 3, 0, 8, ids), out) };
        assert(text == "2,49,75");
        // An empty or unreadable ring prints nothing rather than a placeholder.
        std::array<char, 96> blank{};
        assert(format_event_ids(read_event_queue_snapshot(true, 0, 0, 8, {}), blank).empty());
        std::array<char, 96> bad{};
        assert(format_event_ids(read_event_queue_snapshot(true, 99, 0, 8, ids), bad).empty());
    }

    void queue_snapshot_reports_truncation()
    {
        std::array<std::int32_t, Event_Queue_Element_Limit + 4> many{};
        std::fill(many.begin(), many.end(), Weap_Equip_Event_Id);
        auto snapshot = read_event_queue_snapshot(true, 20, 0, 32, many);
        assert(snapshot.truncated);
        assert(snapshot.retained == Event_Queue_Element_Limit);
    }

    void path_names_are_stable_for_log_parsing()
    {
        // v205 split the old `same-instance-wrote` into the two outcomes it was hiding.
        assert(std::string_view{ rollback_path_name(RollbackPath::e_same_instance_completed) } == "same-instance-completed");
        assert(std::string_view{ rollback_path_name(RollbackPath::e_same_instance_reverted) } == "same-instance-reverted");
        assert(std::string_view{ rollback_path_name(RollbackPath::e_instance_replaced) } == "instance-replaced");
        assert(std::string_view{ rollback_path_name(RollbackPath::e_absent) } == "instance-absent");
        assert(std::string_view{ rollback_path_name(RollbackPath::e_never_entered) } == "never-entered");
        assert(std::string_view{ rollback_path_name(RollbackPath::e_held) } == "held");
    }

    void completion_successors_match_the_authored_transition_table()
    {
        // The v5 HKX dump gives exactly these exits; anything else is a revert.
        assert(is_completion_successor(Weap_Equip_State_Id, 1));
        assert(!is_completion_successor(Weap_Equip_State_Id, 0));
        assert(is_completion_successor(Magic_Equip_State_Id, 2));
        assert(is_completion_successor(Magic_Equip_State_Id, 1));
        assert(!is_completion_successor(Magic_Equip_State_Id, 0));
        assert(is_completion_successor(Weap_Unequip_State_Id, 0));
        assert(is_completion_successor(Magic_Unequip_State_Id, 0));
        // A state outside the four domains has no authored successor.
        assert(!is_completion_successor(MT_Behavior_State_Id, 0));
    }

    // ---- v202: the 63602 call shape ----

    // ---- v204: the capture mode gate ----

    void looping_gate_accepts_the_authored_equip_modes()
    {
        // The standing selectors mark dagger/axe/mace/2HC/bow MODE_LOOPING and only the
        // crossbow MODE_SINGLE_PLAY, so both must pass.
        assert(capture_accepts_mode(CaptureModeGate::e_looping, Playback_Single_Play));
        assert(capture_accepts_mode(CaptureModeGate::e_looping, Playback_Looping));
        // Neither is a form an equip action takes.
        assert(!capture_accepts_mode(CaptureModeGate::e_looping, Playback_User_Controlled));
        assert(!capture_accepts_mode(CaptureModeGate::e_looping, Playback_Ping_Pong));
        // An unknown value is not silently accepted.
        assert(!capture_accepts_mode(CaptureModeGate::e_looping, 4));
        assert(!capture_accepts_mode(CaptureModeGate::e_looping, -1));
    }

    void single_play_gate_keeps_the_old_behaviour()
    {
        assert(capture_accepts_mode(CaptureModeGate::e_single_play, Playback_Single_Play));
        assert(!capture_accepts_mode(CaptureModeGate::e_single_play, Playback_Looping));
    }

    void mode_gate_parses_and_names_stay_stable()
    {
        assert(parse_capture_mode_gate("looping") == CaptureModeGate::e_looping);
        assert(parse_capture_mode_gate("loop") == CaptureModeGate::e_looping);
        assert(parse_capture_mode_gate("") == CaptureModeGate::e_looping);
        assert(parse_capture_mode_gate("single-play") == CaptureModeGate::e_single_play);
        assert(parse_capture_mode_gate("single") == CaptureModeGate::e_single_play);
        assert(!parse_capture_mode_gate("looping2").has_value());
        assert(std::string_view{ capture_mode_gate_name(CaptureModeGate::e_looping) } == "looping");
        assert(std::string_view{ capture_mode_gate_name(CaptureModeGate::e_single_play) } == "single-play");
    }

    void playback_direction_uses_post_activation_and_live_updates()
    {
        assert(playback_clock_trend(0.0f, 0.016f, 0.050f) == "increasing");
        assert(playback_clock_trend(1.467f, 1.450f, 1.417f) == "decreasing");
        assert(playback_clock_trend(1.467f, 1.467f, 1.417f) == "decreasing");
        assert(playback_clock_trend(0.0f, 0.050f, 0.050f) == "increasing");
        assert(playback_clock_trend(0.0f, 0.0f, 0.0f) == "held");
    }

    void incomplete_or_wrapped_playback_is_inconclusive()
    {
        assert(playback_clock_trend(1.0f, 0.95f, std::nullopt) == "incomplete");
        assert(playback_clock_trend(1.0f, std::nullopt, 0.8f) == "incomplete");
        assert(playback_clock_trend(0.95f, 0.99f, 0.02f) == "nonmonotonic");
        assert(playback_clock_trend(0.5f, 0.40f, 0.45f) == "nonmonotonic");
        assert(playback_clock_trend(0.0f, std::numeric_limits<float>::quiet_NaN(), 0.05f) == "invalid");
        assert(playback_clock_trend(0.0f, 0.016f, std::numeric_limits<float>::infinity()) == "invalid");
    }

    void pipeline_shell_mode_parses_and_names_stay_stable()
    {
        assert(parse_pipeline_shell_mode("shared") == PipelineShellMode::e_shared);
        // v202 run1 made `separate` the default, so an empty key selects the working shape.
        assert(parse_pipeline_shell_mode("") == PipelineShellMode::e_separate);
        assert(parse_pipeline_shell_mode("SHARED") == PipelineShellMode::e_shared);
        assert(parse_pipeline_shell_mode("separate") == PipelineShellMode::e_separate);
        assert(parse_pipeline_shell_mode("recipe") == PipelineShellMode::e_separate);
        assert(parse_pipeline_shell_mode("two") == PipelineShellMode::e_separate);
        // A typo must not silently pick a shape mid-experiment.
        assert(!parse_pipeline_shell_mode("sep").has_value());
        assert(std::string_view{ pipeline_shell_mode_name(PipelineShellMode::e_shared) } == "shared");
        assert(std::string_view{ pipeline_shell_mode_name(PipelineShellMode::e_separate) } == "separate");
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
    mt_readied_and_unequip_can_reach_the_equip_state();
    outcome_distinguishes_completion_from_a_reset();
    selector_effective_index_tracks_a_change();
    absent_selector_reports_nothing();
    equip_left_for_mt_state_is_a_revert();
    equip_left_for_readied_is_a_completion();
    unequip_left_for_mt_state_is_a_completion();
    magic_domains_use_their_own_successor_states();
    different_instance_holding_zero_is_a_replacement();
    queue_change_is_reported_separately_from_the_path();
    never_entered_and_held_are_distinct();
    absent_instance_is_its_own_path();
    empty_trace_reports_unknown();
    trace_formats_keep_state_and_identity_aligned();
    path_names_are_stable_for_log_parsing();
    completion_successors_match_the_authored_transition_table();
    queue_snapshot_reads_a_plausible_ring();
    queue_snapshot_flags_an_implausible_header();
    empty_queue_is_readable_but_holds_nothing();
    snapshot_holds_the_equip_event();
    queue_ids_format_in_ring_order();
    queue_snapshot_reports_truncation();
    pipeline_shell_mode_parses_and_names_stay_stable();
    looping_gate_accepts_the_authored_equip_modes();
    single_play_gate_keeps_the_old_behaviour();
    mode_gate_parses_and_names_stay_stable();
    playback_direction_uses_post_activation_and_live_updates();
    incomplete_or_wrapped_playback_is_inconclusive();
    std::printf("panel clip projection A/B policy: 36 cases passed\n");
    return 0;
}
