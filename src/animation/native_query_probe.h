//
// Native animation query stage 2: log-only probe (2026-12-19).
//
// Reads the engine's default-object event resolution (A path 43645 -> 37147 -> 24602) at
// the existing equipment request point. It only logs; it never dispatches, never writes the
// player, never advances a graph and never replaces a manager. See
// docs/diagnostics/native-query-stage1-20261219/README.md and the feasibility document.
//
#pragma once

#include "animation/action.h"
#include <array>
#include <cstdint>
#include <optional>

namespace RE
{
    class Actor;
    class BShkbAnimationGraph;
}

PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    struct NativeQueryProbeContext
    {
        std::uint32_t actor_id = 0;
        std::uint64_t request = 0;
        std::uint64_t source_generation = 0;
        ActionKind action_kind = ActionKind::e_standing_idle;
        std::string_view action_name;
        std::string_view reason;
        std::string_view target;
        std::string_view bases;
        std::string_view panel_event;
        std::uint64_t origin = 0;
        std::int32_t graph_left = -1;
        std::int32_t graph_right = -1;
        // Panel hand slots: [0] right, [1] left (panel order, not engine order).
        std::array<std::uint32_t, 2> current_hands{};
        std::array<std::uint32_t, 2> panel_hands{};
        std::array<std::uint32_t, 2> previous_hands{};
        bool has_previous = false;
        bool source_drawn = false;
        bool projected_drawn = false;
        bool hand_override = false;
        std::array<std::uint32_t, 2> override_hands{};
        RE::BShkbAnimationGraph const* graph = nullptr;
    };

    // Emits the stage-2 probe rows for one equipment request. No-op unless NativeQueryProbe
    // is on and the runtime is AE 1.6.1170. Never throws out of the caller.
    void probe_equipment_request(NativeQueryProbeContext const& a_context, RE::Actor& a_source);
}
PLUGIN_NAMESPACE_END
