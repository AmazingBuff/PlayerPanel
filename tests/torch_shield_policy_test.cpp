#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include <string_view>
namespace Plugin { inline constexpr std::string_view Plugin_Author = "AmazingBuff"; }
#include "animation/idle_policy.h"
#include "animation/oar/ied_conditions.h"
#include "animation/oar/policy.h"
#include "animation/sequence.h"

#include <array>
#include <cassert>
#include <cmath>

#ifdef NDEBUG
#error This test requires assertions.
#endif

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

namespace
{
    using namespace test_plugin;
    enum class ComponentType : std::uint8_t { kBool, kComparison, kNumeric };
    struct Component
    {
        ComponentType type;
        std::string name;
        ComponentType GetType() const { return type; }
        std::string GetName() const { return name; }
    };
    struct Version
    {
        std::uint32_t pack() const { return oar::Ied_Condition_Version; }
    };
    struct Placement
    {
        std::array<Component, 3> components;
        std::string GetRequiredPluginName() const { return std::string(oar::Ied_Provider); }
        std::string GetName() const { return "IED_GearNodeEquippedPlacementHint"; }
        Version GetRequiredVersion() const { return {}; }
        std::uint32_t GetNumComponents() const { return 3; }
        Component const* GetComponent(std::uint32_t index) const { return &components[index]; }
    };

    void equipment_removal_preserves_query_hands_and_native_ied_boundary()
    {
        const std::array<std::uint32_t, 2> equipped{ 0x123, 0x456 };
        const std::array<std::uint32_t, 2> without_shield{ 0x123, 0 };
        const auto removal = animation::left_shield_transition(equipped, without_shield, true, false);
        assert(removal && removal->kind == animation::ActionKind::e_unequip);
        oar::PreviewState retained;
        retained.hand_override = animation::transition_hands(removal->kind, equipped);
        assert(retained.hand_override == equipped);
        const Placement hint{ { Component{ ComponentType::kBool, "Left hand" },
            Component{ ComponentType::kComparison, "Comparison" },
            Component{ ComponentType::kNumeric, "Weapon placement ID" } } };
        int native_reads = 0;
        std::string rejection;
        const bool unchanged_right = (*retained.hand_override)[0] == without_shield[0];
        assert(!oar::evaluate_ied_condition(hint, oar::Ied_Provider_Version, true,
            [&] { ++native_reads; return false; },
            [&](std::string_view reason) { rejection = reason; }, unchanged_right));
        assert(native_reads == 1 && rejection.empty());
        const bool unchanged_left = (*retained.hand_override)[1] == without_shield[1];
        assert(!oar::evaluate_ied_condition(hint, oar::Ied_Provider_Version, true,
            [&] { ++native_reads; return true; },
            [&](std::string_view reason) { rejection = reason; }, unchanged_left));
        assert(native_reads == 1 && !rejection.empty());
        retained.hand_override = animation::transition_hands(animation::ActionKind::e_unequip, without_shield);
        assert(retained.hand_override == without_shield);
        assert(!oar::finish_predicate(oar::standing_movement_direction(0.0f), false, true));
        assert(!oar::standing_movement_direction(1.0f));
        assert(panel_transition_bases(animation::WeaponForm::kOneHanded, true).front() == "Animations\\1HM_Unequip.hkx");
    }

    void weapon_removal_projects_the_sheathing_phase_only_during_the_transition()
    {
        using namespace animation;
        const auto removal = transition_preview_state(ActionKind::e_unequip, true);
        assert(oar::standing_predicate("IsWeaponDrawn", removal) == true);
        assert(removal.graph_variables.at("WeaponDrawn") == 1.0f);
        assert(removal.graph_variables.at("IsUnequipping") == 1.0f);
        assert(removal.graph_variables.at("IsEquipping") == 0.0f);

        const auto accessory = transition_preview_state(ActionKind::e_unequip, false);
        assert(!accessory.weapon_drawn && accessory.graph_variables.at("IsUnequipping") == 0.0f);
        const auto equip = transition_preview_state(ActionKind::e_equip, false);
        assert(equip.weapon_drawn && equip.graph_variables.at("IsUnequipping") == 0.0f);
        for (const bool drawn : { false, true })
        {
            const auto idle = preview_state(drawn);
            assert(idle.weapon_drawn == drawn && idle.graph_variables.at("IsUnequipping") == 0.0f);
            assert(!idle.hand_override);
        }
    }

    void torch_layers_follow_the_body_family()
    {
        using namespace animation;
        const auto form = weapon_form_from_hands(HandKind::kOneHandedWeapon, HandKind::kTorch);
        assert(form == WeaponForm::kOneHanded);
        assert(panel_idle_bases(form).front() == "Animations\\1hm_idle.hkx");
        const auto staff = weapon_form_from_hands(HandKind::kStaff, HandKind::kTorch);
        assert(staff == WeaponForm::kStaff);
        assert(panel_torch_arm_bases(form).front() == "Animations\\Tor_1HMPose.hkx");
        assert(panel_torch_arm_bases(staff).front() == "Animations\\TOR_Idle.hkx");
        for (auto supported : { form, staff })
            assert(std::ranges::count(panel_base_animation_names(), panel_torch_arm_bases(supported).front()) == 1);
        for (auto other : { WeaponForm::kNone, WeaponForm::kTorch, WeaponForm::kMagic, WeaponForm::kShield,
                 WeaponForm::kBow, WeaponForm::kCrossbow, WeaponForm::kTwoHanded, WeaponForm::kDualWield })
            assert(panel_torch_arm_bases(other).empty());

        // A left spell/scroll beside a right-hand weapon idles as its own left-arm layer.
        const auto left_spell = [](WeaponForm body) { return panel_left_arm_bases(body, false, true); };
        for (auto body : { WeaponForm::kOneHanded, WeaponForm::kStaff, WeaponForm::kMagic })
        {
            const auto bases = left_spell(body);
            assert(bases.size() == 1 && bases.front() == "Animations\\MLh_Idle.hkx");
            assert(std::ranges::count(panel_base_animation_names(), bases.front()) == 1);
        }
        for (auto body : { WeaponForm::kNone, WeaponForm::kTorch, WeaponForm::kShield, WeaponForm::kBow,
                 WeaponForm::kCrossbow, WeaponForm::kTwoHanded, WeaponForm::kDualWield })
            assert(left_spell(body).empty());
        assert(panel_left_arm_bases(WeaponForm::kStaff, true, true).front() == "Animations\\TOR_Idle.hkx");
        assert(panel_left_arm_bases(WeaponForm::kOneHanded, true, true).front() == "Animations\\Tor_1HMPose.hkx");
        assert(panel_left_arm_bases(WeaponForm::kStaff, false, false).empty());
    }

    void torch_composes_complete_left_arm_and_removes_cleanly()
    {
        const std::vector<std::pair<std::string, int>> body{
            { "NPC Root [Root]", 1 }, { "NPC Spine1 [Spn1]", 1 }, { "NPC L Thigh [LThg]", 1 },
            { "NPC R Hand [RHnd]", 1 }, { "NPC L Clavicle [LClv]", 1 }, { "NPC L UpperArm [LUar]", 1 },
            { "NPC L Forearm [LLar]", 1 }, { "NPC L Hand [LHnd]", 1 }, { "NPC L Finger11 [LF11]", 1 } };
        std::vector<std::pair<std::string, int>> torch = body;
        for (auto& entry : torch) entry.second = 2;
        std::unordered_map<std::string, int> pose;
        animation::compose_contributor(pose, std::span(body), animation::BoneMask::e_full_body);
        animation::compose_contributor(pose, std::span(std::as_const(torch)), animation::BoneMask::e_left_arm);
        assert(pose.at("NPC Root [Root]") == 1 && pose.at("NPC Spine1 [Spn1]") == 1 &&
            pose.at("NPC L Thigh [LThg]") == 1 && pose.at("NPC R Hand [RHnd]") == 1);
        assert(pose.at("NPC L Clavicle [LClv]") == 2 && pose.at("NPC L UpperArm [LUar]") == 2 &&
            pose.at("NPC L Forearm [LLar]") == 2 && pose.at("NPC L Hand [LHnd]") == 2 && pose.at("NPC L Finger11 [LF11]") == 2);
        pose.clear();
        animation::compose_contributor(pose, std::span(body), animation::BoneMask::e_full_body);
        assert(pose.at("NPC L UpperArm [LUar]") == 1 && pose.at("NPC L Hand [LHnd]") == 1);
    }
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
    equipment_removal_preserves_query_hands_and_native_ied_boundary();
    weapon_removal_projects_the_sheathing_phase_only_during_the_transition();
    torch_layers_follow_the_body_family();
    torch_composes_complete_left_arm_and_removes_cleanly();
}
