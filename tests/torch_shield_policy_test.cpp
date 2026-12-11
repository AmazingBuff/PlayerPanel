//
// Created by AmazingBuff on 2026/10/22.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/idle_policy.h"
#include "animation/oar/policy.h"

#include <cassert>
#include <iostream>

void weather_flag_keeps_native_source_answer()
{
    const test_plugin::oar::PreviewState preview;
    assert(test_plugin::oar::forwards_source("CurrentWeatherHasFlag"));
    assert(!test_plugin::oar::standing_predicate("CurrentWeatherHasFlag", preview).has_value());
    assert(!test_plugin::oar::standing_value("CurrentWeatherHasFlag").has_value());
    assert(!test_plugin::oar::forwards_source("UnregisteredCondition"));
}

void left_shield_removal_keeps_weapon_and_previous_query_hands()
{
    using namespace test_plugin;
    const std::array<std::uint32_t, 2> weapon{ 0x123, 0 };
    const std::array<std::uint32_t, 2> shield{ 0x123, 0x456 };
    const auto equip = animation::left_shield_transition(weapon, shield, false, true);
    assert(equip && equip->kind == animation::ActionKind::e_equip && !equip->hand_override);
    const auto remove = animation::left_shield_transition(shield, weapon, true, false);
    assert(remove && remove->kind == animation::ActionKind::e_unequip && remove->hand_override == shield);
    assert(panel_transition_bases(animation::WeaponForm::kOneHanded,
        remove->kind == animation::ActionKind::e_unequip).front() == "Animations\\1HM_Unequip.hkx");
}

void bow_to_axe_and_torch_selects_the_axe_equip()
{
    using namespace test_plugin::animation;
    using test_plugin::panel_transition_bases;
    constexpr std::uint32_t bow = 1;
    constexpr std::uint32_t axe = 2;
    constexpr std::uint32_t torch = 3;
    const auto form_of = [](std::uint32_t id)
    {
        switch (id)
        {
        case bow: return WeaponForm::kBow;
        case axe: return WeaponForm::kOneHanded;
        case torch: return WeaponForm::kTorch;
        default: return WeaponForm::kNone;
        }
    };
    const auto equip = torch_equipment_transition({ bow, bow }, { axe, torch }, form_of);
    assert(equip.kind == ActionKind::e_equip && equip.form == WeaponForm::kOneHanded);
    assert(panel_transition_bases(equip.form, false).front() == "Animations\\1HM_Equip.hkx");
    assert(!needs_idle_preparation(idle_target(equip.form, false, Default_Unarmed_Idle), equip.kind));
    const auto unequip = torch_equipment_transition({ axe, torch }, { 0, torch }, form_of);
    assert(unequip.kind == ActionKind::e_unequip && unequip.form == WeaponForm::kOneHanded);
}

void only_a_left_torch_change_can_refresh_the_same_weapon_transition()
{
    using test_plugin::animation::can_refresh_left_torch_layer;
    for (const bool project_transitions : { false, true })
    {
        assert(can_refresh_left_torch_layer({ 2, 0 }, { 2, 3 }, false, true, project_transitions));
        assert(can_refresh_left_torch_layer({ 2, 3 }, { 2, 0 }, true, false, project_transitions));
        assert(!can_refresh_left_torch_layer({ 1, 1 }, { 2, 3 }, false, true, project_transitions));
        assert(!can_refresh_left_torch_layer({ 0, 3 }, { 2, 3 }, true, true, project_transitions));
        assert(!can_refresh_left_torch_layer({ 2, 3 }, { 2, 4 }, true, false, project_transitions));
    }
}

void projected_standalone_torch_removal_replaces_the_transition()
{
    using test_plugin::animation::can_refresh_left_torch_layer;
    assert(can_refresh_left_torch_layer({ 0, 0 }, { 0, 3 }, false, true, true));
    assert(!can_refresh_left_torch_layer({ 0, 3 }, { 0, 0 }, true, false, true));
    assert(can_refresh_left_torch_layer({ 0, 3 }, { 0, 0 }, true, false, false));
}

void arm_pose_change_gets_a_floored_handover_blend()
{
    using namespace test_plugin::animation;
    // Any left-arm raised-pose change across a handover gets the floor: the torch arm layer
    // appearing or disappearing, or the torch-only idle (raised arm baked into the body clip)
    // swapping with a non-torch idle.
    assert(handover_blend_seconds(0.0f, true) == Default_Handover_Blend_Seconds);
    // Arm-preserving handovers keep their existing zero blend.
    assert(handover_blend_seconds(0.0f, false) == 0.0f);
    // A clip-provided blend already samples the outgoing side and passes through.
    assert(handover_blend_seconds(0.25f, true) == 0.25f);
}

void one_handed_typed_base_follows_the_weapon_type()
{
    using test_plugin::one_handed_typed_base;
    // The patched graph routes axes and daggers to their own clip names (F7 world capture).
    assert(one_handed_typed_base(3, false) == std::optional<std::string_view>("Animations\\Axe_Equip.hkx"));
    assert(one_handed_typed_base(3, true) == std::optional<std::string_view>("Animations\\Axe_Unequip.hkx"));
    assert(one_handed_typed_base(2, false) == std::optional<std::string_view>("Animations\\Dag_Equip.hkx"));
    assert(one_handed_typed_base(2, true) == std::optional<std::string_view>("Animations\\Dag_Unequip.hkx"));
    // Maces keep the vanilla typed variant.
    assert(one_handed_typed_base(4, false) == std::optional<std::string_view>("Animations\\1HM_EquipMace.hkx"));
    // Swords and every other type keep the plain bases: no typed variant for them.
    assert(!one_handed_typed_base(1, false));
    assert(!one_handed_typed_base(0, true));
    assert(!one_handed_typed_base(-1, false));
}

void typed_equip_names_are_seeded_into_the_base_animation_table()
{
    // The OAR base cache resolves only the names seeded by panel_base_animation_names; v136
    // queried Axe_Equip without seeding it, so the lookup fell through to the generic base.
    const std::span<const std::string_view> names = test_plugin::panel_base_animation_names();
    for (const std::string_view typed : { std::string_view{ "Animations\\Axe_Equip.hkx" },
             std::string_view{ "Animations\\Axe_Unequip.hkx" }, std::string_view{ "Animations\\Dag_Equip.hkx" },
             std::string_view{ "Animations\\Dag_Unequip.hkx" }, std::string_view{ "Animations\\1HM_EquipMace.hkx" },
             std::string_view{ "Animations\\1HM_UnequipMace.hkx" } })
        assert(std::ranges::find(names, typed) != names.end());
}

void handoff_only_reparents_the_changed_equipment_slots()
{
    using test_plugin::animation::ActionKind;
    using test_plugin::animation::transition_handoff_hands;
    assert(transition_handoff_hands(ActionKind::e_equip, { 1, 0 }, { 1, 2 }) ==
        (std::array<bool, 2>{ false, true }));
    assert(transition_handoff_hands(ActionKind::e_unequip, { 1, 2 }, { 0, 2 }) ==
        (std::array<bool, 2>{ true, false }));
    assert(transition_handoff_hands(ActionKind::e_equip, { 1, 2 }, { 3, 3 }) ==
        (std::array<bool, 2>{ true, true }));
}

int main()
{
    weather_flag_keeps_native_source_answer();
    left_shield_removal_keeps_weapon_and_previous_query_hands();
    bow_to_axe_and_torch_selects_the_axe_equip();
    only_a_left_torch_change_can_refresh_the_same_weapon_transition();
    projected_standalone_torch_removal_replaces_the_transition();
    arm_pose_change_gets_a_floored_handover_blend();
    one_handed_typed_base_follows_the_weapon_type();
    typed_equip_names_are_seeded_into_the_base_animation_table();
    handoff_only_reparents_the_changed_equipment_slots();
    std::cout << "9 torch/shield policy cases passed (engine-free boundary)\n";
}
