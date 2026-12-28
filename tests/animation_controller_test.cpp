#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/idle_policy.h"
#include "character/weapon_mount_policy.h"
#include <cassert>
#include <iostream>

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
    assert(keep_idle(true, 5, 5));
    assert(!keep_idle(true, 5, 6));
    assert(!keep_idle(false, 5, 5));
    sheathed_weapon_nodes_follow_the_weapon_type_and_its_hand();
    scabbard_mounting_uses_the_matching_variant();
    std::cout << "MT_Idle selection, refresh and sheath checks passed\n";
}
