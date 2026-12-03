//
// Created by AmazingBuff on 2026/12/03.
//
#pragma once

#include <array>
#include <cstddef>
#include <cstring>
#include <string_view>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    // v168: the words the equip path reads or writes. Only these names reach the log - AE32886 is
    // the generic int setter, so an unfiltered hook records every animation variable the game
    // touches and drowns the transition it exists to show.
    //
    // The set is deliberately the selector inputs plus the state words observed changing around a
    // real equip (world-equip-truth 2026-12-03). Names outside it are counted as filtered, not
    // dropped, so the counters distinguish "not watched" from "budget refused it".
    inline constexpr std::array<std::string_view, 10> Variable_Write_Watch_Names{
        "iRightHandType",      // selector index, 0..12
        "iRightHandEquipped",  // WEAPON_TYPE, written by the draw handler
        "iLeftHandType",       // left selector index
        "iLeftHandEquipped",   // left WEAPON_TYPE
        "iMagicEquipped",      // magic word written on spell equip
        "IsEquipping",         // event-driven modulator gate
        "IsUnequipping",       // sheathe modulator gate
        "currentDefaultState", // 0 / 10 / 1 / 12 domain word
        "bIsInMT",             // MT state machine's isActive (kGet output)
        "bAttached"            // attachment pulse
    };

    [[nodiscard]] inline bool variable_write_name_watched(std::string_view a_name) noexcept
    {
        if (a_name.empty())
            return false;
        for (std::string_view const watched : Variable_Write_Watch_Names)
            if (a_name == watched)
                return true;
        return false;
    }

    // AE32886 takes the name as a BSFixedString const&; the probe reads its char pointer, which a
    // caller may have already released. A bounded compare keeps the read inside the record the
    // caller owns and never walks past the terminator it is looking for.
    [[nodiscard]] inline bool variable_write_name_watched(char const* a_name) noexcept
    {
        if (!a_name)
            return false;
        std::size_t const size = std::strlen(a_name);
        if (size == 0 || size > 64)
            return false;
        return variable_write_name_watched(std::string_view{ a_name, size });
    }

    // v168 fix: the first game run logged frames=[0,0,0,0,0,0] for every write because the code
    // range was hardcoded to 0x140000000..0x141800000. The game is ASLR-relocated, so every real
    // return address fell outside that fixed window and was discarded. The range must come from
    // the loaded module. This predicate is the fix's testable half: a frame is inside code only
    // when it lies in [a_begin, a_end).
    [[nodiscard]] inline bool variable_write_frame_in_code(std::uintptr_t a_frame, std::uintptr_t a_begin,
        std::uintptr_t a_end) noexcept
    {
        if (a_frame == 0 || a_begin == 0 || a_end <= a_begin)
            return false;
        return a_frame >= a_begin && a_frame < a_end;
    }
}
PLUGIN_NAMESPACE_END
