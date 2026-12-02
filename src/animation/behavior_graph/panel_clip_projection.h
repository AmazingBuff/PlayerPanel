//
// Created by AmazingBuff on 2026/12/01.
//
#pragma once

#include <cstdint>
#include <string>

namespace RE
{
    class BShkbAnimationGraph;
}

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph::panel_clip_projection
{
    void install();

    [[nodiscard]] std::string standing_equip_base(RE::BShkbAnimationGraph const& source,
        int previous_weapon_type, int weapon_type, std::uint32_t actor_id, std::uint64_t request);
}
PLUGIN_NAMESPACE_END
