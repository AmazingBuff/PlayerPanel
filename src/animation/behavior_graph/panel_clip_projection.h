//
// Created by AmazingBuff on 2026/12/01.
//
#pragma once

#include "animation/behavior_graph/panel_clip_projection_ab_policy.h"
#include "animation/oar/clip_activate.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace RE
{
    class BShkbAnimationGraph;
}

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    struct GenericContextSnapshot;
}

namespace animation::behavior_graph::panel_clip_projection
{
    void install();

    // Only copied values survive scratch cleanup. A base can be unique even
    // when two distinct generators with that name have different clocks.
    struct ProjectedPlayback
    {
        std::size_t slot{};
        std::uint16_t node_id{};
        oar::clip_activate::PlaybackSample activated;
        std::optional<oar::clip_activate::PlaybackSample> first;
        std::optional<oar::clip_activate::PlaybackSample> third;
        bool retired{};

        [[nodiscard]] std::string_view trend() const noexcept
        {
            auto const local = [](oar::clip_activate::PlaybackSample const& sample) { return sample.local; };
            return playback_clock_trend(activated.local, first.transform(local), third.transform(local));
        }
    };

    // A selected node whose native playback speed is negative plays its asset backwards.
    [[nodiscard]] inline bool reversed_playback(std::optional<ProjectedPlayback> const& reading) noexcept
    {
        return reading && std::isfinite(reading->activated.speed) && reading->activated.speed < 0.0f;
    }

    struct ProjectedClip
    {
        std::string base;
        // The route names are string literals. Keep the exact inputs of this segment
        // through asynchronous loading and refresh, including the pre-removal hands.
        std::string_view event;
        EquipmentHands segment_hands{};
        std::uint64_t request{};
        std::size_t matching_nodes{};
        std::optional<ProjectedPlayback> playback;

        void consider(std::string_view name, ProjectedPlayback const& reading)
        {
            if (name != base || base.empty()) return;
            if (++matching_nodes == 1) playback = reading;
            else playback.reset();
        }
    };

    // a_equipped_write selects the iRightHandEquipped pre-write for this trial: the product
    // default (weapon type, the 4/4 group) or the source-observed value (the 4/0 group).
    // a_pipeline_shell selects the 63602 call shape: `shared` passes one object for both
    // arguments (the shipped form), `separate` passes an empty shell plus the target graph
    // (the signed-off independent-graph recipe).
    // a_mode_gate selects which PlaybackMode values the capture gate accepts; `looping` also
    // takes looping clips, which is what the authored standing selectors mark their equip
    // clips as (docs/diagnostics/panel-equip-ab-20261208/clip-mode-origin.md).
    [[nodiscard]] ProjectedClip standing_transition_clip(RE::BShkbAnimationGraph const& source,
        std::array<std::uint32_t, 2> const& previous_hands, std::array<std::uint32_t, 2> const& current_hands,
        bool unequip, std::uint32_t actor_id, std::uint64_t request,
        EquippedWriteMode a_equipped_write = EquippedWriteMode::e_weapon_type,
        PipelineShellMode a_pipeline_shell = PipelineShellMode::e_separate,
        CaptureModeGate a_mode_gate = CaptureModeGate::e_looping);

    struct PrivatePredictionItem
    {
        std::string name;
        std::uint32_t weight_bits{};
        std::uint32_t f1_bits{};
        std::uint32_t f2_bits{};
        std::uint32_t f3_bits{};
        std::uint32_t flag{};
        std::string base_path;
        int base_index{ -1 };
        std::string base_status{ "unresolved" };
    };

    struct PrivateShellPrediction
    {
        bool called{};
        bool returned{};
        std::size_t count{};
        bool truncated{};
        bool source_control_ok{};
        bool private_prng_readable{};
        bool private_prng_changed{};
        std::string reason;
        std::vector<PrivatePredictionItem> items;
        std::uint64_t elapsed_us{};
        bool virtual_context_used{};
        std::int32_t consumed_pre_right_graph_type{ 0 };
        std::int32_t consumed_pre_left_graph_type{ 0 };
        std::int32_t consumed_pre_right_equip_type{ 0 };
        std::int32_t consumed_pre_left_equip_type{ 0 };
        std::array<std::uint32_t, 2> consumed_pre_hands{ 0, 0 };
        std::string hand_source{ "none" };
        std::uint64_t load_us{ 0 };
        std::uint64_t activate_us{ 0 };
        std::uint64_t context_us{ 0 };
        std::uint64_t index_us{ 0 };
        std::uint64_t total_shell_us{ 0 };
        std::string context_mode;
        std::size_t ctx_words_written{};
        std::size_t ctx_index_words_skipped{};
        std::size_t ctx_sm_src{};
        std::size_t ctx_sm_replayed{};
        std::size_t ctx_sm_cs_bound{};
        std::size_t ctx_sm_unmatched{};
        std::size_t ctx_sm_ambiguous{};
        std::size_t ctx_sm_badstate{};
        std::size_t ctx_sm_transition_skip{};
    };

    // Runs AE 63595 on a query-dedicated private shell under the projection
    // isolation hooks. Never dispatches or updates the source graph.
    [[nodiscard]] PrivateShellPrediction predict_on_private_shell(RE::BShkbAnimationGraph const& source,
        std::string_view event_name, std::int32_t event_id, std::uint32_t actor_id, std::uint64_t request,
        std::int32_t virtual_pre_right_type, std::int32_t virtual_pre_left_type,
        std::array<std::uint32_t, 2> virtual_pre_hands = { 0, 0 },
        animation::behavior_graph::GenericContextSnapshot const* a_pre = nullptr);
}
PLUGIN_NAMESPACE_END
