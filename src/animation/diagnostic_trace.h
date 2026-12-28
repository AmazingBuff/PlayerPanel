//
// Created by AmazingBuff on 2026/10/22.
//
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    inline constexpr std::array<std::string_view, 15> Trace_Body_Nodes{
        "NPC Root [Root]", "NPC COM [COM ]", "NPC Pelvis [Pelv]", "NPC Spine2 [Spn2]",
        "NPC Head [Head]", "NPC L Foot [Lft ]", "NPC R Foot [Rft ]",
        "NPC L Clavicle [LClv]", "NPC R Clavicle [RClv]", "NPC L UpperArm [LUar]", "NPC R UpperArm [RUar]",
        "NPC L Forearm [LLar]", "NPC R Forearm [RLar]", "NPC L Hand [LHnd]", "NPC R Hand [RHnd]"
    };
}
PLUGIN_NAMESPACE_END
