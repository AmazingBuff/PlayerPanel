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

void idle_context_and_layer_mapping_are_complete()
{
    using namespace animation;
    assert(classify_idle_right_hand(false, false, 0) == IdleRightHand::empty);
    for (std::uint32_t one_handed : { 1u, 2u, 3u, 4u })
        assert(classify_idle_right_hand(true, true, one_handed) == IdleRightHand::one_handed_weapon);
    assert(classify_idle_right_hand(true, true, 8) == IdleRightHand::staff);
    for (std::uint32_t unsupported : { 0u, 5u, 6u, 7u, 9u })
        assert(classify_idle_right_hand(true, true, unsupported) == IdleRightHand::unsupported);
    assert(classify_idle_right_hand(true, false, 0) == IdleRightHand::unsupported);

    assert(classify_idle_context(false, IdleRightHand::empty) == IdleContext::no_torch);
    assert(classify_idle_context(false, IdleRightHand::one_handed_weapon) == IdleContext::no_torch);
    assert(classify_idle_context(true, IdleRightHand::empty) == IdleContext::torch_only);
    assert(classify_idle_context(true, IdleRightHand::one_handed_weapon) == IdleContext::torch_with_one_handed);
    assert(classify_idle_context(true, IdleRightHand::staff) == IdleContext::torch_with_staff);
    assert(classify_idle_context(true, IdleRightHand::unsupported) == IdleContext::torch_with_unsupported_right);

    assert(idle_family_for_context(IdleContext::no_torch) == IdleFamily::mt_idle);
    assert(idle_family_for_context(IdleContext::torch_only) == IdleFamily::tor_idle);
    assert(idle_family_for_context(IdleContext::torch_with_unsupported_right) == IdleFamily::mt_idle);
    assert(idle_context_has_torch(IdleContext::no_torch) == false);
    assert(idle_context_has_torch(IdleContext::torch_only));
    assert(idle_context_has_torch(IdleContext::torch_with_one_handed));
    assert(idle_context_has_torch(IdleContext::torch_with_staff));
    assert(idle_context_has_torch(IdleContext::torch_with_unsupported_right));

    assert(idle_body_family_for_context(IdleContext::no_torch) == IdleFamily::mt_idle);
    assert(idle_body_family_for_context(IdleContext::torch_only) == IdleFamily::tor_idle);
    assert(idle_body_family_for_context(IdleContext::torch_with_one_handed) == IdleFamily::one_handed_idle);
    assert(idle_body_family_for_context(IdleContext::torch_with_staff) == IdleFamily::staff_idle);
    assert(idle_body_family_for_context(IdleContext::torch_with_unsupported_right) == IdleFamily::mt_idle);
    assert(idle_arm_family_for_context(IdleContext::torch_with_one_handed) == IdleFamily::torch_pose);
    assert(idle_arm_family_for_context(IdleContext::torch_with_staff) == IdleFamily::tor_idle);
    assert(idle_arm_family_for_context(IdleContext::torch_only) == IdleFamily::none);

    const auto bases = idle_body_bases(IdleContext::no_torch);
    assert(bases.size() == 1 && bases[0] == "Animations\\MT_Idle.hkx");
    const auto pure_torch = idle_body_bases(IdleContext::torch_only);
    assert(pure_torch.size() == 1 && pure_torch[0] == "Animations\\TOR_Idle.hkx");
    const auto one_handed = idle_body_bases(IdleContext::torch_with_one_handed);
    assert(one_handed.size() == 1 && one_handed[0] == "Animations\\1hm_idle.hkx");
    const auto staff = idle_body_bases(IdleContext::torch_with_staff);
    assert(staff.size() == 3 && staff[0] == "Animations\\StaffRight_Idle.hkx" &&
        staff[1] == "Animations\\Staff_Idle.hkx" && staff[2] == "Animations\\StaffLeft_Idle.hkx");
    const auto unsupported = idle_body_bases(IdleContext::torch_with_unsupported_right);
    assert(unsupported.size() == 1 && unsupported[0] == "Animations\\MT_Idle.hkx");

    assert(idle_arm_bases(IdleContext::torch_with_one_handed).size() == 1);
    assert(idle_arm_bases(IdleContext::torch_with_one_handed)[0] == "Animations\\Tor_1HMPose.hkx");
    assert(idle_arm_bases(IdleContext::torch_with_staff).size() == 1);
    assert(idle_arm_bases(IdleContext::torch_with_staff)[0] == "Animations\\TOR_Idle.hkx");
    assert(idle_arm_bases(IdleContext::torch_only).empty());
    assert(idle_arm_bases(IdleContext::no_torch).empty());
    assert(idle_arm_bases(IdleContext::torch_with_unsupported_right).empty());
}

void pure_torch_priority_is_tor_then_mt_then_base()
{
    using namespace animation;
    assert(choose_pure_torch_outcome(true, true, true, true) == PureTorchOutcome::tor_replacement);
    assert(choose_pure_torch_outcome(true, false, true, true) == PureTorchOutcome::tor_replacement);
    assert(choose_pure_torch_outcome(false, true, true, true) == PureTorchOutcome::mt_replacement);
    assert(choose_pure_torch_outcome(false, false, true, true) == PureTorchOutcome::mt_replacement);
    assert(choose_pure_torch_outcome(false, true, false, true) == PureTorchOutcome::base_tor);
    assert(choose_pure_torch_outcome(false, false, false, true) == PureTorchOutcome::base_mt);
    assert(choose_pure_torch_outcome(false, false, false, false) == PureTorchOutcome::none);

    const IdleAssetKey primary = idle_asset_key(IdleFamily::mt_idle, 70,
        "OpenAnimationReplacer\\Fire\\MT_Idle.hkx", "DefaultFemale", "mt_idle.hkx", "Fire", "Idle");
    std::vector<IdleFallbackAsset> fallbacks;
    assert(append_idle_fallback(fallbacks, IdleFamily::tor_idle, 60, "Animations\\TOR_Idle.hkx", primary));
    assert(append_idle_fallback(fallbacks, IdleFamily::mt_idle, 61, "Animations\\MT_Idle.hkx", primary));
    assert(fallbacks.size() == 2 && fallbacks[0].family == IdleFamily::tor_idle &&
        fallbacks[1].family == IdleFamily::mt_idle);
    IdleFallbackAsset next;
    assert(take_next_idle_fallback(fallbacks, next) && next.family == IdleFamily::tor_idle);
    assert(take_next_idle_fallback(fallbacks, next) && next.family == IdleFamily::mt_idle);
    assert(!take_next_idle_fallback(fallbacks, next));

    const IdleAssetKey base_tor = idle_asset_key(IdleFamily::tor_idle, 60, "Animations\\TOR_Idle.hkx");
    std::vector<IdleFallbackAsset> base_only;
    assert(!append_idle_fallback(base_only, IdleFamily::tor_idle, 60, "Animations\\TOR_Idle.hkx", base_tor));
    assert(append_idle_fallback(base_only, IdleFamily::mt_idle, 61, "Animations\\MT_Idle.hkx", base_tor));
    assert(base_only.size() == 1 && base_only[0].family == IdleFamily::mt_idle);
}

void clocks_handover_and_layer_identity_obey_boundary_rules()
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

    assert(classify_arm_transition(false, false, true) == IdleArmTransition::same);
    assert(classify_arm_transition(false, true, false) == IdleArmTransition::appear);
    assert(classify_arm_transition(true, false, false) == IdleArmTransition::disappear);
    assert(classify_arm_transition(true, true, true) == IdleArmTransition::same);
    assert(classify_arm_transition(true, true, false) == IdleArmTransition::change);
    assert(handover_blend_weight(0.0) == 0.0f);
    assert(std::abs(handover_blend_weight(0.15) - 0.5f) < 0.00001f);
    assert(handover_blend_weight(0.30) == 1.0f);
    assert(handover_blend_weight(1.00) == 1.0f);
    assert(handover_blend_weight(-1.0) == 0.0f);
    assert(handover_blend_weight(0.1, 0.0) == 1.0f);

    const IdleLayerIdentity one_handed = make_idle_layer_identity(IdleLayerRole::body,
        IdleFamily::one_handed_idle, 12, 34, 0x100, 0x200, "Animations\\1hm_idle.hkx");
    const IdleLayerIdentity same = make_idle_layer_identity(IdleLayerRole::body,
        IdleFamily::one_handed_idle, 12, 34, 0x100, 0x200, "animations/1HM_IDLE.HKX");
    assert(one_handed == same && one_handed.valid());
    assert(make_idle_layer_identity(IdleLayerRole::body, IdleFamily::one_handed_idle,
        12, 34, 0x100, 0, "Animations\\1hm_idle.hkx") == one_handed);
    assert(make_idle_layer_identity(IdleLayerRole::body, IdleFamily::one_handed_idle,
        13, 34, 0x100, 0x200, "Animations\\1hm_idle.hkx") != one_handed);
    assert(make_idle_layer_identity(IdleLayerRole::body, IdleFamily::one_handed_idle,
        12, 34, 0x101, 0x200, "Animations\\1hm_idle.hkx") != one_handed);
    assert(make_idle_layer_identity(IdleLayerRole::left_arm, IdleFamily::one_handed_idle,
        12, 34, 0x100, 0x200, "Animations\\1hm_idle.hkx") != one_handed);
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

void deferred_boundaries_survive_pending_and_multiple_crossings()
{
    using namespace animation;
    IdleBoundaryDebt debt = merge_idle_boundaries({ 2, 1 }, { 1, 1 });
    assert(debt.body == 3 && debt.arm == 2 && !debt.empty());
    IdleBoundaryDebt batch = take_next_idle_boundary_batch(debt);
    assert(batch.body == 1 && batch.arm == 1 && debt.body == 2 && debt.arm == 1);
    batch = take_next_idle_boundary_batch(debt);
    assert(batch.body == 1 && batch.arm == 1 && debt.body == 1 && debt.arm == 0);
    batch = take_next_idle_boundary_batch(debt);
    assert(batch.body == 1 && batch.arm == 0 && debt.empty());
    batch = take_next_idle_boundary_batch(debt);
    assert(batch.empty());

    const IdleBoundaryDebt pended{ 2, 1 };
    const IdleBoundaryDebt dropped = retain_idle_boundaries_after_handover(pended, false, true, true);
    assert(dropped.empty());
    const IdleBoundaryDebt body_only = retain_idle_boundaries_after_handover(pended, true, false, false);
    assert(body_only.body == 2 && body_only.arm == 0);
    const IdleBoundaryDebt arm_disappeared = retain_idle_boundaries_after_handover(pended, true, true, false);
    assert(arm_disappeared.body == 2 && arm_disappeared.arm == 0);
    const IdleBoundaryDebt arm_appeared = retain_idle_boundaries_after_handover(pended, true, false, true);
    assert(arm_appeared.body == 2 && arm_appeared.arm == 0);
    const IdleBoundaryDebt retained = retain_idle_boundaries_after_handover(pended, true, true, true);
    assert(retained.body == 2 && retained.arm == 1);
    const IdleBoundaryDebt preserved = discard_replaced_pending_boundaries(pended, false);
    assert(preserved.body == 2 && preserved.arm == 1);
    assert(discard_replaced_pending_boundaries(pended, true).empty());

    const std::uint32_t maximum = std::numeric_limits<std::uint32_t>::max();
    const IdleBoundaryDebt saturated = merge_idle_boundaries({ maximum, 0 }, { 1, 1 });
    assert(saturated.body == maximum && saturated.arm == 1);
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

void oar_observation_ranking_is_deterministic()
{
    using namespace animation;
    const auto base = []
    {
        IdleClipCandidate candidate;
        candidate.order = 5;
        candidate.family = IdleFamily::mt_idle;
        candidate.index = 101;
        candidate.base_name = "Animations\\MT_Idle.hkx";
        candidate.actual_path = "Animations\\MT_Idle.hkx";
        return candidate;
    }();
    IdleClipCandidate replacement = base;
    replacement.order = 9;
    replacement.index = 202;
    replacement.actual_path = "OpenAnimationReplacer\\A\\MT_Idle.hkx";
    replacement.replacement = true;
    assert(better_idle_candidate(replacement, base));
    assert(!better_idle_candidate(base, replacement));

    IdleClipCandidate looping = replacement;
    looping.looping = true;
    assert(better_idle_candidate(looping, replacement));

    IdleClipCandidate base_looping = base;
    base_looping.looping = true;
    base_looping.local_time = replacement.local_time;
    assert(better_idle_candidate(base_looping, replacement));

    IdleClipCandidate old_base = base;
    old_base.local_time = 9.0f;
    assert(better_idle_candidate(replacement, old_base));

    IdleClipCandidate later = looping;
    later.local_time = 1.25f;
    assert(better_idle_candidate(later, looping));

    IdleClipCandidate tie = later;
    tie.order = 7;
    assert(better_idle_candidate(tie, later));
}

void oar_identity_and_refresh_policy_preserve_only_matching_selections()
{
    using namespace animation;
    const IdleAssetKey first = idle_asset_key(IdleFamily::mt_idle, 12,
        "Data/Meshes/Actors/Character/Animations/OpenAnimationReplacer/Idle/female/MT_Idle.hkx",
        "DefaultFemale", "variant.hkx", "Idle", "Idle Mod");
    const IdleAssetKey same = idle_asset_key(IdleFamily::mt_idle, 12,
        "data\\meshes\\actors\\character\\animations\\openanimationreplacer\\idle\\female\\mt_idle.hkx",
        "DefaultFemale", "variant.hkx", "Idle", "Idle Mod");
    assert(first == same);
    assert(idle_asset_key(IdleFamily::mt_idle, 13, first.path, first.project, first.variant, first.submod, first.mod) != first);
    assert(idle_asset_key(IdleFamily::mt_idle, 12, first.path, "Other", first.variant, first.submod, first.mod) != first);

    const IdleSelectionIdentity previous{ IdleContext::torch_only, first };
    const IdleSelectionIdentity matching{ IdleContext::torch_only, same };
    const IdleSelectionIdentity different_context{ IdleContext::torch_with_unsupported_right, same };
    assert(decide_idle_refresh(false, true, previous, matching) == IdleRefreshDecision::keep);
    assert(decide_idle_refresh(true, true, previous, matching) == IdleRefreshDecision::reload_keep_time);
    assert(decide_idle_refresh(false, true, previous, different_context) == IdleRefreshDecision::replace_reset_time);
    assert(decide_idle_refresh(false, false, previous, matching) == IdleRefreshDecision::replace_reset_time);

    const IdleAssetKey fallback = idle_asset_key(IdleFamily::tor_idle, 22, "Animations\\TOR_Idle.hkx");
    const IdleAssetKey tor_primary = idle_asset_key(IdleFamily::tor_idle, 23,
        "OpenAnimationReplacer\\Torch\\TOR_Idle.hkx", "DefaultFemale", "torch.hkx", "Torch", "Idle");
    std::vector<IdleFallbackAsset> fallbacks;
    assert(append_idle_fallback(fallbacks, IdleFamily::tor_idle, 22, "Animations\\TOR_Idle.hkx", tor_primary));
    assert(!append_idle_fallback(fallbacks, IdleFamily::tor_idle, 22, "Animations\\TOR_Idle.hkx", tor_primary));
    assert(append_idle_fallback(fallbacks, IdleFamily::mt_idle, 32, "Animations\\MT_Idle.hkx", tor_primary));
    assert(fallbacks.size() == 2 && fallbacks[0].family == IdleFamily::tor_idle &&
        fallbacks[1].family == IdleFamily::mt_idle && fallbacks[0].key == fallback);
    assert(idle_selection_matches({ IdleContext::torch_only, tor_primary },
        { IdleContext::torch_only, tor_primary }, fallbacks));
    assert(idle_selection_matches({ IdleContext::torch_only, tor_primary },
        { IdleContext::torch_only, fallback }, fallbacks));
    assert(!idle_selection_matches({ IdleContext::torch_only, tor_primary },
        { IdleContext::no_torch, fallback }, fallbacks));
    assert(decide_idle_timeout(!fallbacks.empty()) == IdleTimeoutAction::retry_fallback);
    IdleFallbackAsset next;
    assert(take_next_idle_fallback(fallbacks, next) && next.family == IdleFamily::tor_idle &&
        next.key == fallback);
    assert(decide_idle_timeout(!fallbacks.empty()) == IdleTimeoutAction::retry_fallback);
    assert(take_next_idle_fallback(fallbacks, next) && next.family == IdleFamily::mt_idle);
    assert(decide_idle_timeout(!fallbacks.empty()) == IdleTimeoutAction::reset);
    assert(!take_next_idle_fallback(fallbacks, next));
}

int main()
{
    using namespace animation;
    assert(idle_match("Animations\\MT_Idle.hkx") == IdleMatch::exact);
    assert(idle_match("animations/mt_idle.HKX") == IdleMatch::exact);
    assert(idle_match("Animations/female/MT_Idle.hkx") == IdleMatch::fallback);
    assert(idle_match("Actors/Character/Animations/Male/MT_Idle.hkx") == IdleMatch::fallback);
    assert(idle_match("OpenAnimationReplacer/Animations/MT_Idle.hkx") == IdleMatch::none);
    assert(idle_match("DynamicAnimationReplacer/Animations/MT_Idle.hkx") == IdleMatch::none);
    assert(idle_match("Animations/1HM_Equip.hkx") == IdleMatch::none);
    assert(idle_match("Animations/MLh_Idle.hkx") == IdleMatch::none);
    assert(idle_match("Animations/1HM_Unequip.hkx") == IdleMatch::none);
    assert(idle_match("Animations/TOR_Idle.hkx", IdleFamily::tor_idle) == IdleMatch::exact);
    assert(idle_match("Animations/Female/Tor_Idle.HKX", IdleFamily::tor_idle) == IdleMatch::fallback);
    assert(idle_match("Animations/TOR_Idle.hkx") == IdleMatch::none);
    assert(idle_match("Animations/MT_Idle.hkx", IdleFamily::tor_idle) == IdleMatch::none);
    assert(select_idle_actual_path("OpenAnimationReplacer\\Info\\MT_Idle.hkx",
        "OpenAnimationReplacer\\Bound\\MT_Idle.hkx", "Animations\\MT_Idle.hkx") ==
        "OpenAnimationReplacer\\Info\\MT_Idle.hkx");
    assert(select_idle_actual_path({}, "OpenAnimationReplacer\\Bound\\MT_Idle.hkx",
        "Animations\\MT_Idle.hkx") == "OpenAnimationReplacer\\Bound\\MT_Idle.hkx");
    assert(select_idle_actual_path({}, {}, "Animations\\MT_Idle.hkx") == "Animations\\MT_Idle.hkx");
    assert(keep_idle(true, 5, 5));
    assert(!keep_idle(true, 5, 6));
    assert(!keep_idle(false, 5, 5));
    sheathed_weapon_nodes_follow_the_weapon_type_and_its_hand();
    scabbard_mounting_uses_the_matching_variant();
    idle_context_and_layer_mapping_are_complete();
    pure_torch_priority_is_tor_then_mt_then_base();
    clocks_handover_and_layer_identity_obey_boundary_rules();
    standing_pose_and_handover_recalibration_wait_for_pending();
    deferred_boundaries_survive_pending_and_multiple_crossings();
    panel_session_idle_time_is_continuous_and_activity_reset();
    behavior_recovery_policy_reissues_the_saved_request();
    oar_selection_state_resets_loop_and_commits_variants();
    oar_observation_ranking_is_deterministic();
    oar_identity_and_refresh_policy_preserve_only_matching_selections();
    std::cout << "MT_Idle OAR selection, torch layers, clocks, variants, refresh and sheath checks passed\n";
}
