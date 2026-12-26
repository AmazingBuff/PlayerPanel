#pragma once

namespace RE
{
    class PlayerCharacter;
}

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    // C-3B-WREF v1: read-only non-paused world clip tracker for independent W1/W2
    // reference sampling. Called once per post-UI frame. Never dispatches events,
    // writes variables, advances graphs, or touches panel/private-shell state.
    void sample_world_ref_probe(RE::PlayerCharacter& player);
}
PLUGIN_NAMESPACE_END
