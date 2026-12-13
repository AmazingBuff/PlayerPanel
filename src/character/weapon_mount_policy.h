//
// Created by AmazingBuff on 2026/12/10.
//
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

PLUGIN_NAMESPACE_BEGIN
inline constexpr std::string_view Scabbard_Node = "Scb";
inline constexpr std::string_view Left_Scabbard_Node = "ScbLeft";

[[nodiscard]] inline constexpr bool is_weapon_scabbard_node(std::string_view name) noexcept
{
    return name == Scabbard_Node || name == Left_Scabbard_Node;
}

[[nodiscard]] inline constexpr std::string_view weapon_scabbard_name(bool left, bool has_left_scabbard) noexcept
{
    return left && has_left_scabbard ? Left_Scabbard_Node : Scabbard_Node;
}

struct WeaponSheathNodes
{
    std::string_view primary;
    std::string_view alternate;
};

[[nodiscard]] inline constexpr WeaponSheathNodes weapon_sheath_nodes(std::uint32_t weapon_type, bool left) noexcept
{
    // TESObjectWEAP types, including the nodes shared by the vanilla two-handed and ranged rigs.
    constexpr std::array<std::array<std::string_view, 2>, 10> nodes{ {
        { "", "" },
        { "WeaponSword", "WeaponSwordLeft" },
        { "WeaponDagger", "WeaponDaggerLeft" },
        { "WeaponAxe", "WeaponAxeLeft" },
        { "WeaponMace", "WeaponMaceLeft" },
        { "WeaponBack", "WeaponBack" },
        { "WeaponBack", "WeaponBack" },
        { "WeaponBow", "WeaponBow" },
        { "WeaponStaff", "WeaponStaffLeft" },
        // v216: crossbows have their own scabbard node. The candidate list is walked
        // primary-then-alternate, so keeping WeaponBow first meant a present WeaponBow won and
        // the model rode the back instead of the crossbow mount.
        { "WeaponCrossBow", "WeaponCrossBow" }
    } };
    if (weapon_type >= nodes.size()) return {};
    const std::string_view alternate = weapon_type == 6 ? "WeaponBackAxeMace" :
        weapon_type == 9 ? "WeaponBow" : "";
    return { nodes[weapon_type][left ? 1 : 0], alternate };
}
PLUGIN_NAMESPACE_END
