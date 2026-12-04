//
// Created by AmazingBuff on 2026/12/03.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/source_node_trace_policy.h"

#include <cassert>
#include <cstdio>
#include <vector>

#ifdef NDEBUG
#error This test requires assertions.
#endif

using test_plugin::animation::behavior_graph::SourceNodeDelta;
using test_plugin::animation::behavior_graph::SourceNodeTraceState;

namespace
{
    // A window must open on a baseline: the first sample describes the whole set, and reporting it
    // as newly added would bury the transition the trace exists to show.
    void first_sample_is_a_baseline()
    {
        SourceNodeTraceState state;
        int a = 0;
        int b = 0;
        std::vector<void const*> nodes{ &a, &b };
        SourceNodeDelta const delta = state.observe(nodes);
        assert(delta.empty());
        assert(state.primed());
    }

    void an_unchanged_set_reports_nothing()
    {
        SourceNodeTraceState state;
        int a = 0;
        int b = 0;
        std::vector<void const*> nodes{ &a, &b };
        (void)state.observe(nodes);
        assert(state.observe(nodes).empty());
    }

    // The equip transition the trace was added for: the set keeps most of its nodes and gains one.
    void a_gained_node_is_reported_once()
    {
        SourceNodeTraceState state;
        int a = 0;
        int b = 0;
        int equip = 0;
        std::vector<void const*> before{ &a, &b };
        (void)state.observe(before);

        std::vector<void const*> after{ &a, &equip, &b };
        SourceNodeDelta const delta = state.observe(after);
        assert(delta.added.size() == 1);
        assert(delta.added[0] == &equip);
        assert(delta.removed.empty());

        // The same set again is not a new activation.
        assert(state.observe(after).empty());
    }

    void a_lost_node_is_reported_once()
    {
        SourceNodeTraceState state;
        int a = 0;
        int b = 0;
        std::vector<void const*> before{ &a, &b };
        (void)state.observe(before);

        std::vector<void const*> after{ &a };
        SourceNodeDelta const delta = state.observe(after);
        assert(delta.added.empty());
        assert(delta.removed.size() == 1);
        assert(delta.removed[0] == &b);
    }

    // The engine reorders the list between updates; membership, not position, defines the delta.
    void reordering_is_not_a_change()
    {
        SourceNodeTraceState state;
        int a = 0;
        int b = 0;
        int c = 0;
        std::vector<void const*> before{ &a, &b, &c };
        (void)state.observe(before);

        std::vector<void const*> reordered{ &c, &a, &b };
        assert(state.observe(reordered).empty());
    }

    // A null entry carries no identity; counting it would manufacture a delta on every swap.
    void null_entries_are_ignored()
    {
        SourceNodeTraceState state;
        int a = 0;
        std::vector<void const*> first{ &a, nullptr };
        (void)state.observe(first);
        std::vector<void const*> second{ nullptr, &a };
        assert(state.observe(second).empty());
    }

    void simultaneous_add_and_remove_are_both_reported()
    {
        SourceNodeTraceState state;
        int keep = 0;
        int gone = 0;
        int fresh = 0;
        std::vector<void const*> before{ &keep, &gone };
        (void)state.observe(before);

        std::vector<void const*> after{ &keep, &fresh };
        SourceNodeDelta const delta = state.observe(after);
        assert(delta.added.size() == 1 && delta.added[0] == &fresh);
        assert(delta.removed.size() == 1 && delta.removed[0] == &gone);
        assert(delta.count() == 2);
    }
}

int main()
{
    first_sample_is_a_baseline();
    an_unchanged_set_reports_nothing();
    a_gained_node_is_reported_once();
    a_lost_node_is_reported_once();
    reordering_is_not_a_change();
    null_entries_are_ignored();
    simultaneous_add_and_remove_are_both_reported();
    std::puts("7 source node trace cases passed (engine-free)");
}
