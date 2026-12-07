//
// Created by AmazingBuff on 2026/12/01.
//
#pragma once

#include "animation/behavior_graph/panel_clip_projection_ab_policy.h"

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

    // a_equipped_write selects the iRightHandEquipped pre-write for this trial: the product
    // default (weapon type, the 4/4 group) or the source-observed value (the 4/0 group).
    [[nodiscard]] std::string standing_equip_base(RE::BShkbAnimationGraph const& source,
        int previous_weapon_type, int weapon_type, std::uint32_t actor_id, std::uint64_t request,
        EquippedWriteMode a_equipped_write = EquippedWriteMode::e_weapon_type);
}
PLUGIN_NAMESPACE_END
