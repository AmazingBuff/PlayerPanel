//
// Created by AmazingBuff on 2026/12/01.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/panel_clip_projection_policy.h"

#include <cassert>
#include <cstdio>

#ifdef NDEBUG
#error This test requires assertions.
#endif

int main()
{
    using test_plugin::animation::behavior_graph::panel_clip_projection::UniqueBase;
    UniqueBase repeated;
    repeated.consider("Animations\\AuthoredA.hkx");
    repeated.consider("Animations\\AuthoredA.hkx");
    assert(repeated.name() == "Animations\\AuthoredA.hkx");

    UniqueBase multiple;
    multiple.consider("Animations\\AuthoredA.hkx");
    multiple.consider("Animations\\AuthoredB.hkx");
    multiple.consider("Animations\\AuthoredA.hkx");
    assert(multiple.name().empty() && multiple.ambiguous());

    std::puts("2 panel clip projection cases passed (engine-free)");
}
