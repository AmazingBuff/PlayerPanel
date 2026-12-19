//
// Created by AmazingBuff on 2026/10/20.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/idle_policy.h"
#include "animation/dac/idle_goal.h"
#include "animation/dac/session_core.h"
#include "character/weapon_mount_policy.h"
#include <array>
#include <cassert>
#include <iostream>
using namespace test_plugin;
namespace
{
    struct FakeActor
    {
        std::vector<dac::EffectValue> effects;
        int equipment = 7;
        bool drawn = false;
        std::string world_clip = "1HM_Equip";
        void native_loop()
        {
            std::erase_if(effects, [](dac::EffectValue const& effect) { return effect.spell == 1; });
            effects.push_back({ .spell = 2, .effect = 22 });
        }
        bool ready() const
        {
            return std::ranges::any_of(effects, [](dac::EffectValue const& effect) { return effect.effect == 22; }) &&
                std::ranges::none_of(effects, [](dac::EffectValue const& effect) { return effect.effect == 11; });
        }
        void restore(dac::Restoration const& restoration)
        {
            std::erase_if(effects, [&](dac::EffectValue const& effect)
            { return std::ranges::find(restoration.spells, effect.spell) != restoration.spells.end(); });
            effects.insert(effects.end(), restoration.baseline.begin(), restoration.baseline.end());
        }
    };
}
void default_equipment_idle_waits_for_native_goal_and_keeps_entry_snapshot()
{
    const auto setting = animation::parse_unarmed_idle("non_combat_loop").value();
    const auto target = animation::idle_target(animation::weapon_form_from_hands(
        animation::HandKind::kOneHandedWeapon, animation::HandKind::kShield), false, setting);
    FakeActor actor{{{.spell = 1, .effect = 11, .elapsed = 4.5f}}};
    const auto baseline = actor.effects;
    assert(!target.direct && target.drawn() && target.form == animation::WeaponForm::kOneHanded);
    assert(target.bases().front() == "Animations\\1hm_idle.hkx");
    // Vanilla animation-name spellings (OAR "original animation" table): the first backend
    // round invented bow_idle/crossbow_idle/MT_IdleTorch/dw1hm_idle names, which the engine
    // table does not contain, so those families produced no proposal and no panel.
    assert(panel_idle_bases(animation::WeaponForm::kBow).front() == "Animations\\Bow_IdleHeld.hkx");
    assert(panel_idle_bases(animation::WeaponForm::kCrossbow).front() == "Animations\\DLC01\\CrossBow_IdleHeld.hkx");
    assert(panel_idle_bases(animation::WeaponForm::kTorch).front() == "Animations\\TOR_Idle.hkx");
    assert(panel_transition_bases(animation::WeaponForm::kTorch, false).empty());
    // A right one-handed weapon retains its body idle beside a separately sampled left torch.
    assert(animation::weapon_form_from_hands(
        animation::HandKind::kOneHandedWeapon, animation::HandKind::kTorch) == animation::WeaponForm::kOneHanded);
    assert(animation::weapon_form_from_hands(
        animation::HandKind::kTorch, animation::HandKind::kOneHandedWeapon) == animation::WeaponForm::kTorch);
    assert(animation::weapon_form_from_hands(
        animation::HandKind::kOneHandedWeapon, animation::HandKind::kSpell) == animation::WeaponForm::kOneHanded);
    assert(panel_idle_bases(animation::WeaponForm::kDualWield).front() == "Animations\\DW1HM1HMIdle.hkx");
    assert(panel_transition_bases(animation::WeaponForm::kOneHanded, false).front() == "Animations\\1HM_Equip.hkx");
    assert(panel_transition_bases(animation::WeaponForm::kBow, true).front() == "Animations\\Bow_Unequip.hkx");
    dac::SessionCore session;
    dac::IdlePreparation goal;
    session.request(1);
    session.begin(actor.effects);
    const auto old = session.ticket();
    assert(goal.start(1, false) == dac::IdleWork::e_dispatch);
    assert(goal.status(1) == dac::IdleReadiness::e_pending && !actor.ready());
    session.request(2);
    assert(goal.start(2, false) == dac::IdleWork::e_dispatch && !session.accepts(old));
    goal.finish(1, true);
    assert(goal.status(2) == dac::IdleReadiness::e_pending);
    session.touch({1, 2});
    actor.native_loop();
    goal.finish(2, actor.ready());
    assert(goal.status(2) == dac::IdleReadiness::e_ready);
    const auto empty = animation::idle_target(animation::WeaponForm::kNone, false, setting);
    assert(empty.empty() && !empty.direct && empty.drawn() && empty.bases().front() == "Animations\\H2H_Idle.hkx");
    session.begin(actor.effects);
    session.request(3);
    assert(goal.start(3, true) == dac::IdleWork::e_observe && goal.status(3) == dac::IdleReadiness::e_pending);
    goal.finish(3, actor.ready());
    assert(goal.status(3) == dac::IdleReadiness::e_ready);
    goal.finish(3, false);
    assert(goal.status(3) == dac::IdleReadiness::e_failed);
    actor.restore(*session.close());
    assert(actor.effects == baseline && actor.equipment == 7 && !actor.drawn && actor.world_clip == "1HM_Equip");
}
void direct_empty_idle_rejects_old_preparation_after_request_and_close()
{
    const auto setting = animation::parse_unarmed_idle("mt_idle").value();
    const auto target = animation::idle_target(animation::WeaponForm::kNone, false, setting);
    assert(target.direct && !target.drawn());
    assert(!animation::parse_unarmed_idle("unknown"));
    dac::SessionCore session;
    dac::IdlePreparation goal;
    FakeActor actor{{{.spell = 1, .effect = 11}}};
    session.request(1); session.begin(actor.effects);
    const auto queued = session.ticket();
    assert(goal.start(1, false) == dac::IdleWork::e_dispatch);
    session.request(2);
    int native_calls = 0;
    if (session.accepts(queued)) { ++native_calls; actor.native_loop(); }
    const std::string visible(target.bases().front());
    const std::string calibration = "Animations\\MT_Idle.hkx";
    assert(visible == calibration && native_calls == 0 && actor.effects.front().effect == 11);
    (void)session.close();
    assert(!session.accepts(queued));
    if (session.accepts(queued)) { ++native_calls; actor.native_loop(); }
    assert(native_calls == 0 && target.direct);
}
void idle_preparation_follows_the_completed_transition()
{
    using namespace animation;
    const auto empty = idle_target(WeaponForm::kNone, false, UnarmedIdle::e_non_combat_loop);
    const auto armed = idle_target(WeaponForm::kOneHanded, false, UnarmedIdle::e_non_combat_loop);
    const auto direct = idle_target(WeaponForm::kNone, false, UnarmedIdle::e_mt_idle);
    assert(needs_idle_preparation(empty));
    assert(needs_idle_preparation(armed));
    assert(needs_idle_preparation(empty, ActionKind::e_unequip));
    assert(needs_idle_preparation(armed, ActionKind::e_unequip));
    assert(!needs_idle_preparation(armed, ActionKind::e_equip));
    assert(!needs_idle_preparation(armed, ActionKind::e_weapon_idle));
    assert(!needs_idle_preparation(direct));
    assert(!needs_idle_preparation(direct, ActionKind::e_unequip));
}
void sword_removal_hands_off_only_the_right_model_then_selects_left_magic_idle()
{
    using namespace animation;
    constexpr std::array<std::uint32_t, 2> previous{ 0x560C2A4C, 0x00043324 };
    constexpr std::array<std::uint32_t, 2> current{ 0, previous[1] };
    constexpr auto kind = ActionKind::e_unequip;
    assert(transition_hands(kind, previous) == previous);
    constexpr auto hands = transition_handoff_hands(kind, previous, current);
    constexpr ActionPrototype action{ kind, WeaponForm::kOneHanded, false, hands, true };
    const std::array annotations{ Annotation{ 0.033, "BeginWeaponSheathe" }, Annotation{ 0.933, "weaponSheathe" } };
    const auto handoff = weapon_handoff(kind, annotations, 1.6);
    assert(handoff.source == "weaponSheathe" && handoff.seconds == annotations[1].time);
    assert(!weapon_placement_at(action, 0, 0.9, handoff.seconds, nullptr, 1).sheathed);
    assert(weapon_placement_at(action, 0, 1.0, handoff.seconds, nullptr, 1).sheathed);
    assert(!weapon_placement_at(action, 1, 1.0, handoff.seconds, nullptr, 1).sheathed);
    const auto target = idle_target(weapon_form_from_hands(HandKind::kEmpty, HandKind::kSpell),
        true, Default_Unarmed_Idle);
    assert(needs_idle_preparation(target, kind));
    assert(target.bases().front() == "Animations\\MLh_Idle.hkx");
}
void retained_left_items_select_their_own_idle_after_the_right_weapon_is_removed()
{
    using namespace animation;
    const auto shield = idle_target(weapon_form_from_hands(HandKind::kEmpty, HandKind::kShield),
        false, Default_Unarmed_Idle);
    assert(shield.form == WeaponForm::kShield);
    assert(shield.bases().front() == "Animations\\1hm_idle.hkx");
    const auto torch = idle_target(weapon_form_from_hands(HandKind::kEmpty, HandKind::kTorch),
        false, Default_Unarmed_Idle);
    assert(torch.form == WeaponForm::kTorch);
    assert(torch.bases().front() == "Animations\\TOR_Idle.hkx");
    const auto dagger = idle_target(weapon_form_from_hands(HandKind::kEmpty, HandKind::kOneHandedWeapon),
        false, Default_Unarmed_Idle);
    assert(dagger.form == WeaponForm::kOneHanded);
    assert(dagger.bases().front() == "Animations\\1hm_idle.hkx");
    const auto staff = idle_target(weapon_form_from_hands(HandKind::kEmpty, HandKind::kStaff),
        true, Default_Unarmed_Idle);
    assert(staff.form == WeaponForm::kStaff);
    const auto left_bases = staff.bases();
    assert(left_bases.front() == "Animations\\Staff_Idle.hkx");
    assert(left_bases.at(1) == "Animations\\StaffLeft_Idle.hkx");
    assert(left_bases.back() == "Animations\\StaffRight_Idle.hkx");
    assert(std::ranges::contains(panel_base_animation_names(), left_bases.front()));
    const auto right_staff = idle_target(WeaponForm::kStaff, false, Default_Unarmed_Idle);
    assert(right_staff.bases().front() == "Animations\\StaffRight_Idle.hkx");
    // A right staff with a left spell keeps StaffRight_Idle as the body and MLh_Idle as the left arm.
    assert(weapon_form_from_hands(HandKind::kStaff, HandKind::kSpell) == WeaponForm::kStaff);
    const auto staff_spell_arm = panel_left_arm_bases(WeaponForm::kStaff, false, true);
    assert(staff_spell_arm.size() == 1 && staff_spell_arm.front() == "Animations\\MLh_Idle.hkx");
    assert(idle_target(WeaponForm::kStaff, false, Default_Unarmed_Idle).bases().front() ==
        "Animations\\StaffRight_Idle.hkx");
    assert(panel_left_arm_bases(WeaponForm::kStaff, false, false).empty());
    assert(panel_left_arm_bases(WeaponForm::kOneHanded, false, true).front() == "Animations\\MLh_Idle.hkx");
}
void projected_transitions_never_query_legacy_candidates()
{
    using animation::transition_base_candidates;
    constexpr std::string_view graph_base = "Animations\\DLC01\\CrossBow_Equip.hkx";
    constexpr std::string_view legacy_base = "Animations\\DLC01\\CrossBow_Unequip.hkx";
    unsigned legacy_queries = 0;
    const auto legacy = [&]()
    {
        ++legacy_queries;
        return std::vector<std::string_view>{ legacy_base };
    };

    assert(transition_base_candidates(true, {}, legacy).empty());
    assert(transition_base_candidates(true, graph_base, legacy) == std::vector<std::string_view>{ graph_base });
    assert(legacy_queries == 0);
    assert(transition_base_candidates(false, {}, legacy) == std::vector<std::string_view>{ legacy_base });
    assert(legacy_queries == 1);
}

void mt_idle_mode_keeps_the_same_standing_loop_for_equipment_changes()
{
    using namespace animation;
    const PanelAnimationMode mode = parse_panel_animation_mode("mt_idle").value();
    assert(parse_panel_animation_mode("equipment") == PanelAnimationMode::e_equipment);
    assert(!parse_panel_animation_mode("static_mt_idle"));
    for (const WeaponForm form : { WeaponForm::kNone, WeaponForm::kOneHanded, WeaponForm::kDualWield,
            WeaponForm::kTwoHanded, WeaponForm::kTwoHandedAxe, WeaponForm::kBow, WeaponForm::kCrossbow, WeaponForm::kMagic,
            WeaponForm::kStaff, WeaponForm::kShield, WeaponForm::kTorch })
    {
        const IdleTarget target = idle_target(form, false, UnarmedIdle::e_non_combat_loop, mode);
        assert(target.form == form && target.uses_standing_base() && !target.direct && !target.drawn());
        assert(!needs_idle_preparation(target));
        const auto bases = target.bases();
        assert(bases.size() == 1 && bases.front() == "Animations\\MT_Idle.hkx");
    }
    const auto unarmed = idle_target(WeaponForm::kNone, false, UnarmedIdle::e_mt_idle, mode);
    assert(unarmed.uses_standing_base() && !unarmed.direct && !unarmed.drawn());
    assert(!idle_target(WeaponForm::kOneHanded, false, UnarmedIdle::e_mt_idle).direct);
    assert(equipment_refresh_keeps_idle(mode, 2, 2));
    assert(!equipment_refresh_keeps_idle(mode, 2, 3));
    assert(!equipment_refresh_keeps_idle(PanelAnimationMode::e_equipment, 2, 2));
}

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

void crossbow_draw_follows_the_weapon_track_until_held_idle()
{
    using namespace animation;
    constexpr ActionPrototype draw{ ActionKind::e_equip, WeaponForm::kCrossbow, false };
    constexpr ActionPrototype held{ ActionKind::e_weapon_idle, WeaponForm::kCrossbow, true };
    const std::array markers{ Annotation{ 0.37, "weaponDraw" } };
    const WeaponHandoff handoff = weapon_handoff(draw.kind, markers, 1.6);
    for (std::size_t hand : { 0u, 1u })
    {
        const auto before = weapon_placement_at(draw, hand, 0.36, handoff.seconds, nullptr, 1.0f);
        assert(before.sheathed && before.draw_weight == 0.0f);
        const auto released = weapon_placement_at(draw, hand, 0.37, handoff.seconds, nullptr, 1.0f);
        assert(!released.sheathed && released.draw_weight == 0.0f);
        assert(weapon_placement_at(draw, hand, 1.6, handoff.seconds, nullptr, 1.0f).draw_weight == 0.0f);
        // v235: the held idle keeps the same hand node as the equip; the v233b WEAPON->SHIELD
        // handoff blend is gone because it flipped the model at the end of the equip.
        assert(weapon_placement_at(held, hand, 0, 0, &draw, 0.0f).draw_weight == 0.0f);
        assert(weapon_placement_at(held, hand, 0, 0, &draw, 0.25f).draw_weight == 0.0f);
        assert(weapon_placement_at(held, hand, 0, 0, &draw, 1.0f).draw_weight == 0.0f);
        assert(weapon_placement_at(held, hand, 0, 0, nullptr, 1.0f).draw_weight == 0.0f);
    }
}

void draw_transfer_excludes_bows_interrupts_and_unequips()
{
    using namespace animation;
    constexpr ActionPrototype draw{ ActionKind::e_equip, WeaponForm::kCrossbow, false, { true, false } };
    constexpr ActionPrototype bow{ ActionKind::e_equip, WeaponForm::kBow, false };
    constexpr ActionPrototype remove{ ActionKind::e_unequip, WeaponForm::kCrossbow, false };
    constexpr ActionPrototype held{ ActionKind::e_weapon_idle, WeaponForm::kCrossbow, true };
    assert(weapon_placement_at(draw, 1, 0.9, 0.5, nullptr, 1).draw_weight == 0);
    assert(weapon_placement_at(held, 1, 0, 0, &draw, 0.1f).draw_weight == 0);
    assert(weapon_placement_at(bow, 0, 0.1, 0.5, &draw, 0.2f).sheathed);
    const auto drawn = weapon_placement_at(bow, 0, 0.6, 0.5, &draw, 0.2f);
    assert(!drawn.sheathed && drawn.draw_weight == 0.0f);
    const auto removing = weapon_placement_at(remove, 0, 0.4, 0.7, &draw, 0.1f);
    assert(!removing.sheathed && removing.draw_weight == 0.0f);
    assert(weapon_placement_at(remove, 0, 0.7, 0.7, &draw, 0.5f).sheathed);
}

void reversed_transition_mirrors_its_annotations_and_samples()
{
    using namespace animation;
    // 2026-12-16 run: CrossBow_Unequip activates CrossBow_Equip.hkx with native speed -1.
    // The authored equip clip carries BeginWeaponDraw@0.000 and weaponDraw@0.533; replayed
    // backwards the same annotations fire as sheathe events at mirrored times.
    const std::array markers{ Annotation{ 0.0, "BeginWeaponDraw" }, Annotation{ 0.533, "weaponDraw" },
        Annotation{ 1.0, "FootScuffLeft" }, Annotation{ 1.167, "FootScuffRight" } };
    const double duration = 1.4667;
    const auto mirrored = mirror_annotations(std::vector<Annotation>{ markers.begin(), markers.end() }, duration);
    assert(mirrored.size() == 4);
    assert(mirrored[0].event == "FootScuffRight" && std::abs(mirrored[0].time - (duration - 1.167)) < 1e-9);
    assert(mirrored[1].event == "FootScuffLeft" && std::abs(mirrored[1].time - (duration - 1.0)) < 1e-9);
    assert(mirrored[2].event == "weaponSheathe" && std::abs(mirrored[2].time - (duration - 0.533)) < 1e-9);
    assert(mirrored[3].event == "BeginWeaponSheathe" && std::abs(mirrored[3].time - duration) < 1e-9);
    const WeaponHandoff handoff = weapon_handoff(ActionKind::e_unequip, mirrored, duration);
    assert(handoff.source == "weaponSheathe" && std::abs(handoff.seconds - (duration - 0.533)) < 1e-9);
    // The equip direction is unchanged.
    const WeaponHandoff equip = weapon_handoff(ActionKind::e_equip, markers, duration);
    assert(equip.source == "weaponDraw" && std::abs(equip.seconds - 0.533) < 1e-9);
    // Sampling: a reversed clip starts at the authored end and runs to its start.
    assert(clip_sample_seconds(false, 0.25, duration) == 0.25);
    assert(std::abs(clip_sample_seconds(true, 0.25, duration) - (duration - 0.25)) < 1e-9);
    assert(clip_sample_seconds(true, 0.0, duration) == duration);
    assert(clip_sample_seconds(true, duration, duration) == 0.0);
    // A reversed equip/unequip placement still releases the sheath at the mirrored handoff.
    // (unequip: sheathed once the mirrored weaponSheathe time is reached)
    constexpr ActionPrototype remove{ ActionKind::e_unequip, WeaponForm::kCrossbow, false };
    assert(!weapon_placement_at(remove, 0, handoff.seconds - 0.01, handoff.seconds, nullptr, 1.0f).sheathed);
    assert(weapon_placement_at(remove, 0, handoff.seconds + 0.01, handoff.seconds, nullptr, 1.0f).sheathed);
    assert(reverse_annotation_event("weaponDraw") == "weaponSheathe");
    assert(reverse_annotation_event("BeginWeaponDraw") == "BeginWeaponSheathe");
    assert(reverse_annotation_event("WeaponSheathe") == "weaponDraw");
    assert(reverse_annotation_event("FootScuffLeft") == "FootScuffLeft");
}

void weapon_removal_uses_a_short_blend_into_unarmed_idle(){
    using namespace animation;
    const auto unarmed = idle_target(WeaponForm::kNone, false, UnarmedIdle::e_non_combat_loop);
    const auto direct_unarmed = idle_target(WeaponForm::kNone, false, UnarmedIdle::e_mt_idle);
    const auto armed = idle_target(WeaponForm::kOneHanded, false, UnarmedIdle::e_non_combat_loop);
    const auto mt_idle = idle_target(WeaponForm::kNone, false, UnarmedIdle::e_non_combat_loop, PanelAnimationMode::e_mt_idle);

    const bool weapon_to_idle = weapon_to_unarmed_handover(WeaponForm::kOneHanded, ActionKind::e_weapon_idle, unarmed);
    assert(handover_blend_seconds(0.0f, weapon_to_idle) == Default_Handover_Blend_Seconds);
    assert(handover_blend_seconds(0.15f, weapon_to_idle) == 0.15f);
    assert(weapon_to_unarmed_handover(WeaponForm::kCrossbow, ActionKind::e_standing_idle, direct_unarmed));
    assert(!weapon_to_unarmed_handover(WeaponForm::kOneHanded, ActionKind::e_unequip, unarmed));
    assert(!weapon_to_unarmed_handover(WeaponForm::kOneHanded, ActionKind::e_weapon_idle, armed));
    assert(!weapon_to_unarmed_handover(WeaponForm::kNone, ActionKind::e_weapon_idle, unarmed));
    assert(!weapon_to_unarmed_handover(WeaponForm::kOneHanded, ActionKind::e_standing_idle, mt_idle));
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

int main()
{
    default_equipment_idle_waits_for_native_goal_and_keeps_entry_snapshot();
    direct_empty_idle_rejects_old_preparation_after_request_and_close();
    idle_preparation_follows_the_completed_transition();
    sword_removal_hands_off_only_the_right_model_then_selects_left_magic_idle();
    retained_left_items_select_their_own_idle_after_the_right_weapon_is_removed();
    projected_transitions_never_query_legacy_candidates();
    mt_idle_mode_keeps_the_same_standing_loop_for_equipment_changes();
    sheathed_weapon_nodes_follow_the_weapon_type_and_its_hand();
    crossbow_draw_follows_the_weapon_track_until_held_idle();
    draw_transfer_excludes_bows_interrupts_and_unequips();
    reversed_transition_mirrors_its_annotations_and_samples();
    weapon_removal_uses_a_short_blend_into_unarmed_idle();
    scabbard_mounting_uses_the_matching_variant();
    std::cout << "13 panel idle policy/native preparation cases passed\n";
}
