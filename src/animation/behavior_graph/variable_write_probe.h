//
// Created by AmazingBuff on 2026/12/03.
//
#pragma once

#include "RE/B/BSFixedString.h"

#include <cstdint>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    // v168: who writes the words the equip selector reads.
    //
    // The source graph plainly ends up at iRightHandType=4 for a mace, and the selector then
    // resolves Mac_Equip. What has never been observed is the writer: the 2026-10-31 probe hooked
    // BShkbAnimationGraph::SetGraphVariableBool/Int (REL 63607/63609), saw zero calls in both equip
    // anchors, and itself proposed the manager-level AE32886 as the real path. AE32886 has not been
    // instrumented since. This probe hooks that entry and records the variable name, the written
    // value and the return addresses above it, so "who wrote 4" becomes a stack instead of an
    // inference from disassembly.
    //
    // Read-only by construction: the detour copies a fixed record and forwards immediately. It
    // never writes a variable, never calls an engine function and never allocates on the game
    // thread.
    void install_variable_write_probe();

    // True when the probe is enabled and its detour is live. Every caller checks this before
    // touching any state, so an off configuration costs one bool read.
    [[nodiscard]] bool variable_write_probe_active();

    // Bounded counters for the window-closed row, so a reader can tell "no writes" from
    // "writes happened but were filtered".
    struct VariableWriteCounters
    {
        std::uint32_t seen{ 0 };
        std::uint32_t matched{ 0 };
        std::uint32_t dropped{ 0 };
    };
    [[nodiscard]] VariableWriteCounters variable_write_probe_counters();
    void reset_variable_write_probe_counters();

    // Compares an observed variable name against the watched set. Exposed for the engine-free
    // test: the probe must not depend on game state to answer "is this a name I care about".
    [[nodiscard]] bool variable_write_probe_watches(const char* a_name) noexcept;
}
PLUGIN_NAMESPACE_END
