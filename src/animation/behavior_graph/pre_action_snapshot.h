//
// C-3B-GENCTX v1: read-only non-paused world snapshot latched on the pause edge.
// Contract: docs/diagnostics/native-query-v250-contract-20261227/README.md §2.1.
//
#pragma once

#include "animation/behavior_graph/pre_action_context_policy.h"

#include <cstdint>

namespace RE
{
    class Actor;
}

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    // Sampling entry. The first line checks NativeQueryGenericContextProbe; false means no
    // logging, locking, or cache updates. Only the player reference is collected.
    void sample_pre_action_snapshot(RE::Actor& a_source, bool a_paused, bool a_panel_open);

    // Copies the current frozen snapshot under the cache mutex and returns whether it is valid.
    // Never acquires the source graph manager lock.
    [[nodiscard]] bool copy_frozen_pre_action_snapshot(GenericContextSnapshot& a_out);

    // Consumes the current frozen pause epoch at most once. Stale epochs copied before an
    // invalidation are rejected instead of updating the post-invalidation consumer.
    [[nodiscard]] bool consume_pause_epoch(std::uint64_t a_epoch) noexcept;
    [[nodiscard]] bool try_consume_pause_epoch(std::uint64_t a_epoch) noexcept;

    // Clears the rolling/frozen snapshots, advances the cache/name-cache generation, and
    // resets the atomic pause-epoch consumer.
    void invalidate_pre_action_snapshot();
}
PLUGIN_NAMESPACE_END
