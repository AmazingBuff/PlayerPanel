#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/idle_policy.h"
#include "animation/oar/policy.h"
#include "animation/oar/selection.h"
#include "character/weapon_mount_policy.h"
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <optional>
#include <string_view>
#include <vector>

using namespace test_plugin;

void sheathed_weapon_nodes_follow_the_weapon_type_and_its_hand()
{
    assert(weapon_sheath_nodes(1, false).primary == "WeaponSword");
    assert(weapon_sheath_nodes(1, true).primary == "WeaponSwordLeft");
    assert(weapon_sheath_nodes(2, true).primary == "WeaponDaggerLeft");
    assert(weapon_sheath_nodes(5, true).primary == "WeaponBack");
    assert(weapon_sheath_nodes(6, false).alternate == "WeaponBackAxeMace");
    assert(weapon_sheath_nodes(8, true).primary == "WeaponStaffLeft");
    // v216: the crossbow scabbard node must be the primary candidate. The list is walked
    // primary-then-alternate, so a present WeaponBow used to swallow the crossbow model.
    assert(weapon_sheath_nodes(9, false).primary == "WeaponCrossBow");
    assert(weapon_sheath_nodes(9, false).alternate == "WeaponBow");
    assert(weapon_sheath_nodes(9, true).primary == "WeaponCrossBow");
    assert(weapon_sheath_nodes(10, false).primary.empty());
}

void scabbard_mounting_uses_the_matching_variant()
{
    assert(is_weapon_scabbard_node("Scb"));
    assert(is_weapon_scabbard_node("ScbLeft"));
    assert(!is_weapon_scabbard_node("WeaponSword"));
    assert(weapon_scabbard_name(false, true) == "Scb");
    assert(weapon_scabbard_name(true, true) == "ScbLeft");
    assert(weapon_scabbard_name(true, false) == "Scb");
}

void torch_alone_selects_the_full_body_base()
{
    using namespace animation;
    // Right-hand equipment is deliberately absent from the decision.
    assert(idle_base(idle_family(false)) == "Animations\\MT_Idle.hkx");
    assert(idle_base(idle_family(true)) == "Animations\\TOR_Idle.hkx");

    const auto mt = idle_family(false);
    const auto tor = idle_family(true);
    assert(pending_loops(mt, mt, 2, 1) == 3);
    assert(pending_loops(tor, tor, 1, 2) == 3);
    assert(pending_loops(mt, tor, 2, 1) == 0);
    assert(pending_loops(tor, mt, 1, 2) == 0);
    assert(pending_loops(mt, mt, UINT32_MAX, 1) == UINT32_MAX);

    // Two complete loops, followed by a pending replacement and a torch change.
    std::uint32_t due = 0;
    unsigned queries = 0;
    auto requery = [&] { ++queries; return true; };
    for (int tick = 0; tick < 8; ++tick)
    {
        const auto clock = advance_idle_clock((tick % 4) * 0.0625, 0.0625, 0.25);
        due = pending_loops(mt, mt, due, clock.crossings);
        consume_idle_loops(due, requery);
        assert(queries == static_cast<unsigned>((tick + 1) / 4));
    }
    due = pending_loops(tor, tor, 1, 2);
    consume_idle_loops(due, [&] { ++queries; return false; });
    assert(due == 2 && queries == 3);
    consume_idle_loops(due, requery);
    assert(due == 0 && queries == 5);
    due = pending_loops(tor, mt, 2, 1);
    consume_idle_loops(due, requery);
    assert(queries == 5);
}

void clocks_handover_and_clip_identity_obey_boundary_rules()
{
    using namespace animation;
    const IdleClockAdvance before = advance_idle_clock(0.90, 0.05, 1.0);
    assert(!before.crossed && before.crossings == 0 && std::abs(before.seconds - 0.95) < 0.000001);
    const IdleClockAdvance exact = advance_idle_clock(0.90, 0.10, 1.0);
    assert(exact.crossed && exact.crossings == 1 && exact.seconds < 0.000001);
    const IdleClockAdvance wrapped = advance_idle_clock(0.95, 0.10, 1.0);
    assert(wrapped.crossed && wrapped.crossings == 1 && std::abs(wrapped.seconds - 0.05) < 0.000001);
    const IdleClockAdvance multi = advance_idle_clock(2.50, 0.10, 1.0);
    assert(multi.crossed && multi.crossings == 2 && std::abs(multi.seconds - 0.60) < 0.000001);
    const IdleClockAdvance clamped_delta = advance_idle_clock(0.95, 5.0, 1.0);
    assert(clamped_delta.crossed && clamped_delta.crossings == 1 &&
        std::abs(clamped_delta.seconds - 0.05) < 0.000001);
    const IdleClockAdvance min_duration = advance_idle_clock(0.04, 0.02, 0.01);
    assert(min_duration.crossed && std::abs(min_duration.seconds - 0.01) < 0.000001);
    assert(!advance_idle_clock(std::numeric_limits<double>::quiet_NaN(), 0.1, 1.0).crossed);
    assert(!advance_idle_clock(0.0, -1.0, 1.0).crossed);

    assert(handover_blend_weight(0.0) == 0.0f);
    assert(std::abs(handover_blend_weight(0.15) - 0.5f) < 0.00001f);
    assert(handover_blend_weight(0.30) == 1.0f);
    assert(handover_blend_weight(1.00) == 1.0f);
    assert(handover_blend_weight(-1.0) == 0.0f);
    assert(handover_blend_weight(0.1, 0.0) == 1.0f);

    struct Selection
    {
        int base_index;
        int index;
        int replacement_key;
        std::string_view name;
    };
    const Selection active{ 12, 34, 100, "Animations\\TOR_Idle.hkx" };
    Selection next{ 12, 34, 100, "animations/tor_idle.HKX" };
    constexpr auto tor = IdleFamily::tor_idle;
    assert(same_idle(tor, active, tor, next));
    assert(!same_idle(tor, active, IdleFamily::mt_idle, next));
    next.index++;
    assert(!same_idle(tor, active, tor, next));
    next = active;
    next.base_index++;
    assert(!same_idle(tor, active, tor, next));
    next = active;
    next.replacement_key++;
    assert(!same_idle(tor, active, tor, next));
    next = active;
    next.name = "other";
    assert(!same_idle(tor, active, tor, next));
}

void standing_pose_and_handover_recalibration_wait_for_pending()
{
    using namespace animation;
    assert(Standing_Pose_Sample_Seconds == 0.0);
    assert(standing_pose_status(false, false, true) == IdleStandingPoseStatus::root_mismatch);
    assert(standing_pose_status(true, true, true) == IdleStandingPoseStatus::pending);
    assert(standing_pose_status(true, false, false) == IdleStandingPoseStatus::no_active);
    assert(standing_pose_status(true, false, true) == IdleStandingPoseStatus::ready);
    assert(!idle_handover_requires_recalibration(false, false, false, false));
    assert(!idle_handover_requires_recalibration(true, false, false, false));
    assert(idle_handover_requires_recalibration(true, true, false, false));
    assert(idle_handover_requires_recalibration(true, false, true, false));
    assert(idle_handover_requires_recalibration(false, false, false, true));
    assert(idle_handover_requires_recalibration(true, false, false, true));
}

void panel_session_idle_time_is_continuous_and_activity_reset()
{
    using namespace animation;
    assert(Panel_Session_Idle_Clock == "panel-session");
    IdleTimingPolicy timing;
    assert(timing.sample(5.0) == 0.0);
    assert(std::abs(timing.sample(0.25) - 0.1) < 0.000001);
    assert(timing.sample(-1.0) == 0.0);
    assert(timing.sample(std::numeric_limits<double>::quiet_NaN()) == 0.0);
    timing.reset_phase();
    assert(timing.sample(2.0) == 0.0);
    assert(std::abs(timing.sample(0.05) - 0.05) < 0.000001);
    timing.reset_phase();
    assert(timing.sample(-5.0) == 0.0);
    assert(std::abs(timing.sample(0.025) - 0.025) < 0.000001);

    IdleTimeSignals signals;
    double idle = 0.0;
    idle = advance_panel_session_idle_seconds(idle, 0.05, signals);
    assert(std::abs(idle - 0.05) < 0.000001);
    idle = advance_panel_session_idle_seconds(idle, 0.30, signals);
    assert(std::abs(idle - 0.15) < 0.000001);
    idle = advance_panel_session_idle_seconds(idle, -1.0, signals);
    assert(std::abs(idle - 0.15) < 0.000001);
    idle = advance_panel_session_idle_seconds(idle, std::numeric_limits<double>::quiet_NaN(), signals);
    assert(std::abs(idle - 0.15) < 0.000001);
    assert(std::abs(advance_panel_session_idle_seconds(std::numeric_limits<double>::quiet_NaN(), 0.1, signals) -
        0.1) < 0.000001);
    const auto assert_reset = [](IdleTimeSignals reset_signals)
    {
        assert(idle_time_resets(reset_signals));
        assert(advance_panel_session_idle_seconds(12.5, 0.1, reset_signals) == 0.0);
        assert(advance_panel_session_idle_seconds(12.5, -1.0, reset_signals) == 0.0);
    };
    assert_reset({ .moving = true });
    assert_reset({ .attacking = true });
    assert_reset({ .blocking = true });
    assert_reset({ .casting = true });
    assert_reset({ .using_staff = true });
    assert_reset({ .shouting = true });
    assert(reset_idle_time_for_reference(12.5, true, true) == 12.5);
    assert(reset_idle_time_for_reference(12.5, false, false) == 12.5);
    assert(reset_idle_time_for_reference(12.5, true, false) == 0.0);
    assert(reset_idle_time_for_reference(std::numeric_limits<double>::quiet_NaN(), true, true) == 0.0);
    assert(idle_preview_seconds(-1.0) == 0.0f);
    assert(idle_preview_seconds(std::numeric_limits<double>::infinity()) == 0.0f);
    assert(std::abs(idle_preview_seconds(12.5) - 12.5f) < 0.0001f);

    oar::PreviewState preview;
    assert(!oar::preview_idle_time(preview));
    assert(oar::set_preview_idle_seconds(preview, idle_preview_seconds(3.25)));
    assert(oar::preview_idle_time(preview) == std::optional<float>{ 3.25f });
    oar::reset_preview_idle_seconds(preview);
    assert(oar::preview_idle_time(preview) == std::optional<float>{ 0.0f });
    oar::clear_preview_idle_seconds(preview);
    assert(!oar::preview_idle_time(preview));
}

void behavior_recovery_policy_reissues_the_saved_request()
{
    using namespace animation;
    assert(decide_idle_recovery(true, true, true, true, true) == IdleRecoveryAction::reissue);
    assert(decide_idle_recovery(false, true, true, true, true) == IdleRecoveryAction::wait);
    assert(decide_idle_recovery(true, false, true, true, true) == IdleRecoveryAction::wait);
    assert(decide_idle_recovery(true, true, false, true, true) == IdleRecoveryAction::wait);
    assert(decide_idle_recovery(true, true, true, false, true) == IdleRecoveryAction::wait);
    assert(decide_idle_recovery(true, true, true, true, false) == IdleRecoveryAction::wait);
}

void oar_selection_state_resets_loop_and_commits_variants()
{
    using namespace test_plugin::oar;
    SelectionState conditions(42);
    const StateKey random_key{ DataScope::e_local, 11, 13 };
    const auto first = conditions.random(random_key, 99, 111, true, 0.0f, 1.0f);
    const auto again = conditions.random(random_key, 99, 222, true, 0.0f, 1.0f);
    assert(first && again && *first == *again);
    conditions.loop(333);
    assert(conditions.random(random_key, 99, 111, true, 0.0f, 1.0f) == first);
    conditions.loop(111);
    const auto after_loop = conditions.random(random_key, 99, 111, true, 0.0f, 1.0f);
    assert(after_loop && *after_loop != *first);

    const StateKey persistent_key{ DataScope::e_local, 12, 14 };
    const auto persistent = conditions.random(persistent_key, 98, 444, false, 0.0f, 1.0f);
    conditions.loop(444);
    assert(persistent && conditions.random(persistent_key, 98, 444, false, 0.0f, 1.0f) == persistent);

    VariantOptions sequence;
    sequence.key = { DataScope::e_local, 555, 777 };
    sequence.sequential = true;
    sequence.reset_on_loop = false;
    sequence.sequence = {
        { 10, false, "OpenAnimationReplacer\\A\\idle.hkx" },
        { 20, true, "OpenAnimationReplacer\\A\\once.hkx" },
        { 30, true, "OpenAnimationReplacer\\A\\twice.hkx" },
    };
    const auto first_pick = conditions.variant(sequence, 555);
    assert(first_pick && first_pick->index == 10 && first_pick->position == 0);
    conditions.commit(sequence, *first_pick, 555);
    const auto second_pick = conditions.variant(sequence, 555);
    assert(second_pick && second_pick->index == 20 && second_pick->position == 1);
    conditions.commit(sequence, *second_pick, 555);
    conditions.loop(555);
    const auto third_pick = conditions.variant(sequence, 555);
    assert(third_pick && third_pick->index == 30 && third_pick->position == 2);
    conditions.commit(sequence, *third_pick, 555);
    const auto wrapped_pick = conditions.variant(sequence, 555);
    assert(wrapped_pick && wrapped_pick->index == 10 && wrapped_pick->position == 0);

    VariantOptions random;
    random.key = { DataScope::e_replacer_mod, 888, 0 };
    random.random = { 100, 101, 102, 103 };
    random.random_paths = { "a", "b", "c", "d" };
    random.cumulative = { 0.25f, 0.50f, 0.75f, 1.0f };
    random.reset_on_loop = true;
    const auto random_first = conditions.variant(random, 888);
    assert(random_first);
    conditions.commit(random, *random_first, 888);
    conditions.loop(888);
    const auto random_second = conditions.variant(random, 888);
    assert(random_second && random_second->index != random_first->index);

    random.reset_on_loop = false;
    const StateKey keep_key{ DataScope::e_replacer_mod, 889, 0 };
    random.key = keep_key;
    const auto kept_first = conditions.variant(random, 889);
    assert(kept_first);
    conditions.commit(random, *kept_first, 889);
    conditions.loop(889);
    const auto kept_second = conditions.variant(random, 889);
    assert(kept_second && kept_second->index == kept_first->index);
}

int main()
{
    using namespace animation;
    assert(keep_idle(true, 5, 5));
    assert(!keep_idle(true, 5, 6));
    assert(!keep_idle(false, 5, 5));
    sheathed_weapon_nodes_follow_the_weapon_type_and_its_hand();
    scabbard_mounting_uses_the_matching_variant();
    torch_alone_selects_the_full_body_base();
    clocks_handover_and_clip_identity_obey_boundary_rules();
    standing_pose_and_handover_recalibration_wait_for_pending();
    panel_session_idle_time_is_continuous_and_activity_reset();
    behavior_recovery_policy_reissues_the_saved_request();
    oar_selection_state_resets_loop_and_commits_variants();
    std::cout << "MT_Idle OAR selection, torch switching, clocks, variants, refresh and sheath checks passed\n";
}
