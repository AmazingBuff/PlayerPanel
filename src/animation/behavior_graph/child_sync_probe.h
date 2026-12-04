//
// Created by AmazingBuff on 2026/12/04.
//
#pragma once

#include <cstdint>

namespace RE
{
    class hkbBehaviorGraph;
}

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    // v170: does the engine's parent->child variable sync reach weapequip inside the
    // projection's own three-update window?
    //
    // The projection writes the master graph's iRightHandType slot (var[35]). The equip
    // selector that picks Mac_Equip lives inside weapequip.hkx, whose own table has the same
    // name at var[12]. The two graphs share no explicit mapping in the hkx (the reference
    // generator carries only a behavior name), so the runtime must pair them by name and copy
    // the value across. Whether that copy happens before the selector reads var[12] is the one
    // thing no static read could settle.
    //
    // The hook sits on hkbBehaviorReferenceGenerator::UpdateSync (slot 0x19, RVA 0xACCE90) -
    // the routine that was observed loading [rcx+0x50] (the child graph pointer) and forwarding
    // into it. It records the parent slot, the child slot and both values at every sync, so a
    // run can show whether child var[12] already held 4 by the time the equip branch evaluated.
    //
    // Read-only: the hook compares and formats, never writes a graph, and forwards immediately.
    void install_child_sync_probe();

    [[nodiscard]] bool child_sync_probe_active();

    struct ChildSyncCounters
    {
        std::uint32_t syncs{ 0 };
        std::uint32_t named{ 0 };
        std::uint32_t dropped{ 0 };
    };
    [[nodiscard]] ChildSyncCounters child_sync_probe_counters();
    void reset_child_sync_probe_counters();

    // v172: read the child graph's own value for the watched words at a point the caller
    // chooses, instead of waiting for UpdateSync. The projection calls this immediately before
    // and after it dispatches WeapEquip, which answers the question the sync hook could not:
    // does the equip selector's own table already hold the value the projection wrote, or does
    // it still point at the source graph's array?
    //
    // `a_root` is the graph whose generator tree is walked to find the first
    // hkbBehaviorReferenceGenerator. Nothing is written and no reference is retained.
    void sample_child_values(RE::hkbBehaviorGraph const& a_root, const char* a_tag);
}
PLUGIN_NAMESPACE_END
