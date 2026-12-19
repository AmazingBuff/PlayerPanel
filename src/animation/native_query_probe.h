//
// Native animation query stage 2: log-only probe (2026-12-19).
//
// Reads the engine's default-object event resolution (A path 43645 -> 37147 -> 24602) at
// the existing equipment request point. It only logs; it never dispatches, never writes the
// player, never advances a graph and never replaces a manager. See
// docs/diagnostics/native-query-stage1-20261219/README.md and the feasibility document.
//
#pragma once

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
        // 0 = standing idle, 1 = weapon idle, 2 = equip, 3 = unequip (panel ActionKind order).
        std::uint32_t action_kind = 0;
        const char* action_name = "unknown";
        // Panel hand slots: [0] right, [1] left (panel order, not engine order).
        std::array<std::uint32_t, 2> current_hands{};
        std::array<std::uint32_t, 2> previous_hands{};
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
