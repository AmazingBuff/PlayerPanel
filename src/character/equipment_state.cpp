//
// Created by AmazingBuff on 2026/10/19.
//
#include "character/equipment_state.h"
#include "RE/A/Actor.h"
#include "RE/T/TESObjectWEAP.h"
PLUGIN_NAMESPACE_BEGIN
namespace
{
[[nodiscard]] inline bool hand_weapon_occupies_both_hands(RE::TESBoundObject* a_object)
{
    const RE::TESObjectWEAP* const weapon = a_object ? a_object->As<RE::TESObjectWEAP>() : nullptr;
    if (!weapon)
        return false;
    switch (weapon->GetWeaponType())
    {
    case RE::WEAPON_TYPE::kTwoHandSword:
    case RE::WEAPON_TYPE::kTwoHandAxe:
    case RE::WEAPON_TYPE::kBow:
    case RE::WEAPON_TYPE::kCrossbow:
        return true;
    default:
        return false;
    }
}

// The source's both-hands weapon, if either hand entry reports one: the caller normalises the pair
// with it (and uses it for the two rules above) so a flip between entries is not read as a change.
[[nodiscard]] inline RE::TESBoundObject* hand_two_handed_weapon(RE::TESBoundObject* a_right,
    RE::TESBoundObject* a_left)
{
    if (hand_weapon_occupies_both_hands(a_right))
        return a_right;
    return hand_weapon_occupies_both_hands(a_left) ? a_left : nullptr;
}

}
std::array<RE::FormID, 2> equipment_hand_ids(RE::Actor& actor)
{
    RE::TESForm* const right = actor.GetEquippedObject(false);
    RE::TESForm* const left = actor.GetEquippedObject(true);
    RE::TESBoundObject* const both = hand_two_handed_weapon(right ? right->As<RE::TESObjectWEAP>() : nullptr,
        left ? left->As<RE::TESObjectWEAP>() : nullptr);
    if (both)
        return { both->GetFormID(), both->GetFormID() };
    return { right ? right->GetFormID() : 0, left ? left->GetFormID() : 0 };
}
PLUGIN_NAMESPACE_END
