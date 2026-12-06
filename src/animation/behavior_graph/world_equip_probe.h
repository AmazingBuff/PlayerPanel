//
// Created by AmazingBuff on 2026/12/06.
//
#pragma once

namespace RE
{
    class Actor;
}

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    // v188: the world-side equip baseline for normal play.
    //
    // Why this exists: `SceneGraph::update_monitor` returns at scene_graph.cpp:345 when the panel
    // is closed, so AnimationController - and every selector/binding probe hung off its request
    // path - only ever runs while the panel is open. The 2026-12-06 run therefore proves what the
    // panel's display layer did, not what the world graph does when the player equips a mace.
    //
    // The probe runs from the post-UI frame hook, which fires whether or not the panel is open.
    // It polls the right-hand weapon identity once per frame; a WEAPON_TYPE change with the panel
    // closed opens a bounded window that records, from the actor's OWN behaviour graph:
    //   - the watched selector/state words every time one changes (first sample reports all),
    //   - every clip activation in that graph, in order, with the clip's authored name,
    //   - at the settle instant, every manual selector's bound variable, chosen index and the
    //     child it resolved to.
    // Read-only. It writes no graph, dispatches no event, installs no detour and retains no
    // pointer beyond the window.
    void install_world_equip_probe();

    // Samples once per post-UI frame. A no-op unless [Experiment] WorldEquipProbe is on.
    void sample_world_equip(RE::Actor& a_actor);

    // True when the key is on. Exposed so a caller can skip argument setup.
    [[nodiscard]] bool world_equip_probe_enabled();
}
PLUGIN_NAMESPACE_END
