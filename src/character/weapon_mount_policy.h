//
// Created by AmazingBuff on 2026/12/10.
//
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

PLUGIN_NAMESPACE_BEGIN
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
        { "WeaponBow", "WeaponBow" }
    } };
    if (weapon_type >= nodes.size()) return {};
    const std::string_view alternate = weapon_type == 6 ? "WeaponBackAxeMace" :
        weapon_type == 9 ? "WeaponCrossBow" : "";
    return { nodes[weapon_type][left ? 1 : 0], alternate };
}
PLUGIN_NAMESPACE_END
