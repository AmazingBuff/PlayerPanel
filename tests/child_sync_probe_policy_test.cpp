//
// Created by AmazingBuff on 2026/12/04.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/child_sync_probe_policy.h"

#include <cassert>
#include <cstdio>

#ifdef NDEBUG
#error This test requires assertions.
#endif

using test_plugin::animation::behavior_graph::child_sync_index_valid;
using test_plugin::animation::behavior_graph::child_sync_is_reportable;
using test_plugin::animation::behavior_graph::Behavior_Reference_Child_Offset;
using test_plugin::animation::behavior_graph::Probe_Word_Limit;

namespace
{
    // The child pointer offset is not a guess: UpdateSync at RVA 0xACCE90 loads [rcx+50h] and
    // tests byte [rax+42h] against the clone state. Pinning the constant keeps a later edit from
    // silently retargeting the probe at the wrong member.
    void the_child_offset_matches_the_disassembled_load()
    {
        assert(Behavior_Reference_Child_Offset == 0x50);
    }

    void a_missing_child_is_not_reportable()
    {
        assert(!child_sync_is_reportable(0, 19));
    }

    void an_unreadable_word_array_is_not_reportable()
    {
        assert(!child_sync_is_reportable(0x1000, 0));
        assert(!child_sync_is_reportable(0x1000, -1));
        assert(!child_sync_is_reportable(0x1000, Probe_Word_Limit + 1));
    }

    void a_live_child_with_words_is_reportable()
    {
        // weapequip declares 19 variables; that is the shape the probe expects to see.
        assert(child_sync_is_reportable(0x1000, 19));
        assert(child_sync_is_reportable(0x1000, 1));
        assert(child_sync_is_reportable(0x1000, Probe_Word_Limit));
    }

    // var[12] in a 19-word child is addressable; 19 and -1 are not.
    void index_bounds_are_exact()
    {
        assert(child_sync_index_valid(0, 19));
        assert(child_sync_index_valid(12, 19));
        assert(child_sync_index_valid(18, 19));
        assert(!child_sync_index_valid(19, 19));
        assert(!child_sync_index_valid(-1, 19));
        assert(!child_sync_index_valid(0, 0));
    }
}

int main()
{
    the_child_offset_matches_the_disassembled_load();
    a_missing_child_is_not_reportable();
    an_unreadable_word_array_is_not_reportable();
    a_live_child_with_words_is_reportable();
    index_bounds_are_exact();
    std::puts("5 child sync probe cases passed (engine-free)");
}
