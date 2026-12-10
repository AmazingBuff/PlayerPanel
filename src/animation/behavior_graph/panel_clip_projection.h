//
// Created by AmazingBuff on 2026/12/01.
//
#pragma once

#include "animation/behavior_graph/panel_clip_projection_ab_policy.h"

#include <array>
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
    // a_pipeline_shell selects the 63602 call shape: `shared` passes one object for both
    // arguments (the shipped form), `separate` passes an empty shell plus the target graph
    // (the signed-off independent-graph recipe).
    // a_mode_gate selects which PlaybackMode values the capture gate accepts; `looping` also
    // takes looping clips, which is what the authored standing selectors mark their equip
    // clips as (docs/diagnostics/panel-equip-ab-20261208/clip-mode-origin.md).
    [[nodiscard]] std::string standing_transition_base(RE::BShkbAnimationGraph const& source,
        std::array<std::uint32_t, 2> const& previous_hands, std::array<std::uint32_t, 2> const& current_hands,
        bool unequip, std::uint32_t actor_id, std::uint64_t request,
        EquippedWriteMode a_equipped_write = EquippedWriteMode::e_weapon_type,
        PipelineShellMode a_pipeline_shell = PipelineShellMode::e_separate,
        CaptureModeGate a_mode_gate = CaptureModeGate::e_looping);
}
PLUGIN_NAMESPACE_END
