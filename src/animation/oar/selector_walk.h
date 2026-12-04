//
// Created by AmazingBuff on 2026/11/29.
//
#pragma once
#include <string>
#include <vector>

namespace RE
{
	class hkbBehaviorGraph;
}

PLUGIN_NAMESPACE_BEGIN
namespace oar
{
    // Serialized preview updates query the audited typed right-hand transition branches.
    // An unavailable graph or branch yields an empty list for the caller's policy fallback.
    [[nodiscard]] std::vector<std::string> selector_equip_bases(
        RE::hkbBehaviorGraph const& behavior, int weapon_type, bool unequip);

    void invalidate_selector_inventory();
}
PLUGIN_NAMESPACE_END
