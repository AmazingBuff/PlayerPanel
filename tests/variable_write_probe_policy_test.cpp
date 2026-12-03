//
// Created by AmazingBuff on 2026/12/03.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/variable_write_probe_policy.h"

#include <cassert>
#include <cstdio>

#ifdef NDEBUG
#error This test requires assertions.
#endif

using test_plugin::animation::behavior_graph::Variable_Write_Watch_Names;
using test_plugin::animation::behavior_graph::variable_write_name_watched;

namespace
{
    void the_selector_and_state_words_are_watched()
    {
        assert(variable_write_name_watched("iRightHandType"));
        assert(variable_write_name_watched("iRightHandEquipped"));
        assert(variable_write_name_watched("currentDefaultState"));
        assert(variable_write_name_watched("IsEquipping"));
    }

    // AE32886 is the generic int setter: everything the game touches passes through it. An
    // unfiltered hook would bury the equip transition, so an unrelated name must not match.
    void unrelated_names_are_rejected()
    {
        assert(!variable_write_name_watched("TimeDelta"));
        assert(!variable_write_name_watched("Pitch"));
        assert(!variable_write_name_watched("bVoiceReady"));
        assert(!variable_write_name_watched("iRightHandTypeX"));
        assert(!variable_write_name_watched("iRightHandTyp"));
    }

    void empty_and_null_are_rejected()
    {
        assert(!variable_write_name_watched(""));
        assert(!variable_write_name_watched(nullptr));
    }

    void the_watch_set_has_no_duplicates()
    {
        for (std::size_t i = 0; i < Variable_Write_Watch_Names.size(); ++i)
            for (std::size_t j = i + 1; j < Variable_Write_Watch_Names.size(); ++j)
                assert(Variable_Write_Watch_Names[i] != Variable_Write_Watch_Names[j]);
    }

    // The char* overload bounds its read: a name far longer than any real variable must be
    // refused rather than walked.
    void an_oversized_name_is_refused()
    {
        char buffer[128];
        for (char& c : buffer)
            c = 'a';
        buffer[127] = '\0';
        assert(!variable_write_name_watched(buffer));
    }
}

int main()
{
    the_selector_and_state_words_are_watched();
    unrelated_names_are_rejected();
    empty_and_null_are_rejected();
    the_watch_set_has_no_duplicates();
    an_oversized_name_is_refused();
    std::puts("5 variable write probe cases passed (engine-free)");
}
