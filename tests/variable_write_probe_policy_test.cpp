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
using test_plugin::animation::behavior_graph::variable_write_frame_in_code;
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
    // The first game run reported frames=[0,0,0,0,0,0] for all 72 writes: the code range was
    // pinned to 0x140000000..0x141800000 while the module actually loaded near 0x7ff6..., so every
    // candidate was rejected. The range has to be the loaded module's own text segment.
    void a_relocated_frame_is_accepted()
    {
        std::uintptr_t const begin = 0x7ff65fb00000ull;
        std::uintptr_t const end = begin + 0x174da00ull;
        assert(variable_write_frame_in_code(begin + 0x7B803E, begin, end));
        assert(variable_write_frame_in_code(begin + 0x66BA85, begin, end));
        // The old hardcoded window would have rejected both.
        assert(!(begin + 0x7B803E >= 0x140000000ull && begin + 0x7B803E < 0x141800000ull));
    }

    void out_of_range_frames_are_refused()
    {
        std::uintptr_t const begin = 0x7ff65fb00000ull;
        std::uintptr_t const end = begin + 0x174da00ull;
        assert(!variable_write_frame_in_code(0, begin, end));
        assert(!variable_write_frame_in_code(begin - 1, begin, end));
        assert(!variable_write_frame_in_code(end, begin, end));
        assert(!variable_write_frame_in_code(end + 0x1000, begin, end));
        // A stack or heap address must not be mistaken for code.
        assert(!variable_write_frame_in_code(0x2675e1f20b8ull, begin, end));
    }

    void a_degenerate_range_matches_nothing()
    {
        assert(!variable_write_frame_in_code(0x1000, 0, 0x2000));
        assert(!variable_write_frame_in_code(0x1000, 0x2000, 0x2000));
        assert(!variable_write_frame_in_code(0x1000, 0x3000, 0x2000));
    }
}

int main()
{
    the_selector_and_state_words_are_watched();
    unrelated_names_are_rejected();
    empty_and_null_are_rejected();
    the_watch_set_has_no_duplicates();
    an_oversized_name_is_refused();
    a_relocated_frame_is_accepted();
    out_of_range_frames_are_refused();
    a_degenerate_range_matches_nothing();
    std::puts("8 variable write probe cases passed (engine-free)");
}
