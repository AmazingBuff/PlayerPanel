//
// Created by AmazingBuff on 2026/12/06.
//
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    // v188: the world-side equip baseline.
    //
    // Every probe since v170 measured the projection. `SceneGraph::update_monitor` returns early
    // when the panel is closed (scene_graph.cpp:345), so AnimationController - and with it
    // selector_equip_bases - never runs in normal play. What the world graph does on an equip in
    // normal play is therefore unobserved, and the 2026-12-06 log cannot answer it: the recorded
    // equip landed at 00:20:17, after `Panel menu opening=true` at 00:20:15.
    //
    // This probe watches normal play instead. Once per frame it compares the right-hand weapon
    // type and FormID; a change while the panel is closed opens a bounded window that logs the
    // world graph's selector inputs, every clip activation in that graph, and the manual
    // selectors' chosen children. Read-only: nothing is written and no event is dispatched.

    enum class WorldEquipArm : std::uint8_t
    {
        kNotArmed,   // no right-hand change, or the change carries no weapon on either side
        kArmed,      // right hand changed while the panel was closed
        kPanelOpen   // right hand changed, but the panel owns the frame
    };

    // Right hand holds no weapon: no WEAPON_TYPE exists for the transition (a spell, a torch or
    // an empty hand). Kept distinct from 0 so "unarmed" and "unknown" never compare equal.
    inline constexpr std::int32_t World_Equip_No_Weapon = -1;

    [[nodiscard]] inline bool world_equip_involves_weapon(std::int32_t a_previous,
        std::int32_t a_current) noexcept
    {
        return a_previous >= 0 || a_current >= 0;
    }

    // v188 fix: the panel IS this mod's equipment UI.
    //
    // The first run's whole log held two WORLD EQUIP rows: `probe=installed` and one `baseline`.
    // The player opened the panel at 21:16:13.900, equipped at 21:16:14.924, closed at
    // 21:16:17.888 - so the single equip landed in the kPanelOpen arm by design and no window
    // ever opened. Polling the hand for a change can never see that workflow: by the time the
    // panel is gone, the hand has already been different for seconds.
    //
    // The observable event is the panel close itself. The world graph has to reconcile from
    // whatever the panel left behind, and in that run the reconciliation is visible: seven
    // VARIABLE WRITE rows (iRightHandType=4, iRightHandEquipped=4) landed at 21:16:19.344, 1.46 s
    // after the close. This predicate names that comparison against the state captured when the
    // panel opened, not against the frame-to-frame baseline.
    [[nodiscard]] inline bool world_equip_panel_close_changed(bool a_pre_panel_known,
        std::int32_t a_pre_type, std::uint32_t a_pre_weapon,
        std::int32_t a_now_type, std::uint32_t a_now_weapon) noexcept
    {
        if (!a_pre_panel_known)
            return false;
        if (a_pre_type == a_now_type && a_pre_weapon == a_now_weapon)
            return false;
        return world_equip_involves_weapon(a_pre_type, a_now_type);
    }

    // The panel is paused UI: an equip performed there belongs to the projection, not to normal
    // play. An unknown previous state (first observation after a load) cannot define a change,
    // so that frame is always consumed as the baseline.
    [[nodiscard]] inline WorldEquipArm classify_world_equip_arm(bool a_panel_open,
        bool a_previous_known, bool a_hand_changed, std::int32_t a_previous_type,
        std::int32_t a_current_type) noexcept
    {
        if (!a_previous_known || !a_hand_changed)
            return WorldEquipArm::kNotArmed;
        if (!world_equip_involves_weapon(a_previous_type, a_current_type))
            return WorldEquipArm::kNotArmed;
        return a_panel_open ? WorldEquipArm::kPanelOpen : WorldEquipArm::kArmed;
    }

    // WEAPON_TYPE::kOneHandMace. The projection experiment is scoped to this code, so the world
    // window marks whether the change even concerned one.
    [[nodiscard]] inline bool world_equip_is_mace(std::int32_t a_type) noexcept
    {
        return a_type == 4;
    }

    [[nodiscard]] inline bool world_equip_contains_ci(std::string_view a_hay,
        std::string_view a_needle) noexcept
    {
        if (a_needle.empty() || a_hay.size() < a_needle.size())
            return false;
        const auto lower = [](char a_c) {
            return a_c >= 'A' && a_c <= 'Z' ? static_cast<char>(a_c - 'A' + 'a') : a_c;
        };
        for (std::size_t i = 0; i + a_needle.size() <= a_hay.size(); ++i)
        {
            std::size_t j = 0;
            for (; j < a_needle.size(); ++j)
                if (lower(a_hay[i + j]) != lower(a_needle[j]))
                    break;
            if (j == a_needle.size())
                return true;
        }
        return false;
    }

    // Clip names are compared in the spelling the graph holds. "Mac_Unequip" must not read as a
    // mace equip, so the unequip spelling is rejected before the equip spelling is searched.
    [[nodiscard]] inline bool world_equip_name_is_unequip(std::string_view a_name) noexcept
    {
        return world_equip_contains_ci(a_name, "unequip");
    }

    [[nodiscard]] inline bool world_equip_name_is_mace_equip(std::string_view a_name) noexcept
    {
        if (a_name.empty() || world_equip_name_is_unequip(a_name))
            return false;
        return world_equip_contains_ci(a_name, "mac_equip");
    }

    // The window has to cover the world's draw, not the panel's inventory edit.
    //
    // 2026-12-06 first run, corrected: the panel only puts the weapon in the hand
    // (`equipped=true`, `drawn=false` at 21:16:14.952). The Equip action itself plays when the
    // world side draws after the panel closes - the `iRightHandType=4` /
    // `iRightHandEquipped=4` writes landed at 21:16:19.344, which is 1.46 s AFTER
    // `Panel menu opening=false` at 21:16:17.888. A 600 ms settle would have sampled before the
    // selector had even run.
    inline constexpr std::int64_t World_Equip_Window_Ms = 6000;
    // The settle snapshot is the first instant the selector has committed. A second row at
    // Settle_Repeat_Ms covers a late commit: the observed draws take just over a second, so
    // 2200 ms lands after the clip has entered and before the idle handoff completes.
    inline constexpr std::int64_t World_Equip_Settle_Ms = 1200;
    inline constexpr std::int64_t World_Equip_Settle_Repeat_Ms = 2200;
    inline constexpr std::uint32_t World_Equip_Line_Budget = 2400;

    [[nodiscard]] inline bool world_equip_window_expired(std::int64_t a_elapsed_ms) noexcept
    {
        return a_elapsed_ms < 0 || a_elapsed_ms >= World_Equip_Window_Ms;
    }

    [[nodiscard]] inline bool world_equip_settle_passed(std::int64_t a_elapsed_ms) noexcept
    {
        return a_elapsed_ms >= World_Equip_Settle_Ms;
    }

    // The second settle row. A single snapshot can only show one instant, and the first run
    // proved that instant was chosen from a wrong assumption (600 ms sampled before the world
    // had even started drawing). Two rows let the reader see whether the selector committed
    // early or late without guessing the timing again.
    [[nodiscard]] inline bool world_equip_settle_repeat_passed(std::int64_t a_elapsed_ms) noexcept
    {
        return a_elapsed_ms >= World_Equip_Settle_Repeat_Ms;
    }

    // Sheathed -> drawn on the world side. This is the transition the Equip ACTION belongs to;
    // the panel only ever did the equipped=true part (`drawn=false` in the 2026-12-06 log).
    [[nodiscard]] inline bool world_equip_draw_started(bool a_previous_drawn, bool a_current_drawn) noexcept
    {
        return !a_previous_drawn && a_current_drawn;
    }

    // One word is only worth a row when it moved. The first sample of a window is compared
    // against -1, so every declared word reports once and the transition's own writes follow.
    [[nodiscard]] inline bool world_equip_word_changed(std::int32_t a_previous,
        std::int32_t a_current) noexcept
    {
        return a_previous != a_current;
    }

    // An activation is only attributable to this actor when the graph the context carried is the
    // actor's own world graph. Engine subgraph nodes are flattened into the owning graph's active
    // set (v180/v181 measured Mac_Equip and Weap_Equip_MSG there), so the context behaviour of a
    // nested clip still names the root graph. A mismatch is counted, never silently dropped.
    [[nodiscard]] inline bool world_equip_activation_in_graph(std::uintptr_t a_activation_graph,
        std::uintptr_t a_world_graph) noexcept
    {
        return a_activation_graph != 0 && a_activation_graph == a_world_graph;
    }
}
PLUGIN_NAMESPACE_END
