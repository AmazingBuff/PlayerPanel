//
// Created by AmazingBuff on 2026/12/06.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/world_equip_probe_policy.h"

#include <cassert>
#include <cstdio>
#include <string_view>

#ifdef NDEBUG
#error This test requires assertions.
#endif

using test_plugin::animation::behavior_graph::classify_world_equip_arm;
using test_plugin::animation::behavior_graph::world_equip_activation_in_graph;
using test_plugin::animation::behavior_graph::world_equip_contains_ci;
using test_plugin::animation::behavior_graph::world_equip_involves_weapon;
using test_plugin::animation::behavior_graph::world_equip_panel_close_changed;
using test_plugin::animation::behavior_graph::world_equip_is_mace;
using test_plugin::animation::behavior_graph::world_equip_name_is_mace_equip;
using test_plugin::animation::behavior_graph::world_equip_name_is_unequip;
using test_plugin::animation::behavior_graph::world_equip_settle_passed;
using test_plugin::animation::behavior_graph::world_equip_window_expired;
using test_plugin::animation::behavior_graph::world_equip_word_changed;
using test_plugin::animation::behavior_graph::world_equip_draw_started;
using test_plugin::animation::behavior_graph::world_equip_settle_repeat_passed;
using test_plugin::animation::behavior_graph::World_Equip_Settle_Repeat_Ms;
using test_plugin::animation::behavior_graph::World_Equip_No_Weapon;
using test_plugin::animation::behavior_graph::World_Equip_Settle_Ms;
using test_plugin::animation::behavior_graph::World_Equip_Window_Ms;
using test_plugin::animation::behavior_graph::WorldEquipArm;

namespace
{
    // The distinction this probe exists for: the panel-open arm is exactly what every earlier
    // probe already covered, so a change classified as kPanelOpen must never open a window.
    void only_a_closed_panel_arms_the_window()
    {
        assert(classify_world_equip_arm(false, true, true, 1, 4) == WorldEquipArm::kArmed);
        assert(classify_world_equip_arm(true, true, true, 1, 4) == WorldEquipArm::kPanelOpen);
    }

    // A first observation after a load has no previous hand; it can only establish the baseline.
    void an_unknown_previous_sample_only_establishes_the_baseline()
    {
        assert(classify_world_equip_arm(false, false, true, 4, 4) == WorldEquipArm::kNotArmed);
    }

    void an_unchanged_hand_is_not_a_transition()
    {
        assert(classify_world_equip_arm(false, true, false, 4, 4) == WorldEquipArm::kNotArmed);
        assert(classify_world_equip_arm(true, true, false, 4, 4) == WorldEquipArm::kNotArmed);
    }

    // A torch, a spell or an empty hand has no WEAPON_TYPE, so there is no equip branch to
    // observe. "No weapon on either side" must not be mistaken for "hand changed".
    void a_change_without_a_weapon_on_either_side_is_not_armed()
    {
        assert(classify_world_equip_arm(false, true, true, World_Equip_No_Weapon,
            World_Equip_No_Weapon) == WorldEquipArm::kNotArmed);
        assert(!world_equip_involves_weapon(World_Equip_No_Weapon, World_Equip_No_Weapon));
    }

    // Weapon <-> empty is a real transition: unequipping the mace is the unequip arm of the same
    // selector, and the window has to observe it.
    void a_weapon_on_either_side_arms_the_window()
    {
        assert(world_equip_involves_weapon(4, World_Equip_No_Weapon));
        assert(world_equip_involves_weapon(World_Equip_No_Weapon, 4));
        assert(classify_world_equip_arm(false, true, true, 4, World_Equip_No_Weapon) == WorldEquipArm::kArmed);
        assert(classify_world_equip_arm(false, true, true, World_Equip_No_Weapon, 4) == WorldEquipArm::kArmed);
    }

    void mace_is_the_projection_experiment_scope()
    {
        assert(world_equip_is_mace(4));
        assert(!world_equip_is_mace(1));
        assert(!world_equip_is_mace(World_Equip_No_Weapon));
    }

    // The clip-name test has to survive the spelling the graph actually holds, and must not read
    // "Mac_Unequip" as a mace equip.
    void mace_equip_names_are_case_insensitive_and_exclude_unequip()
    {
        assert(world_equip_name_is_mace_equip("Animations\\Mac_Equip.hkx"));
        assert(world_equip_name_is_mace_equip("animations\\mac_equip.hkx"));
        assert(world_equip_name_is_mace_equip("Mac_Equip"));
        assert(!world_equip_name_is_mace_equip("Animations\\Mac_Unequip.hkx"));
        assert(!world_equip_name_is_mace_equip("Animations\\Sword_Equip.hkx"));
        assert(!world_equip_name_is_mace_equip(""));
        assert(world_equip_name_is_unequip("Animations\\Mac_Unequip.hkx"));
        assert(!world_equip_name_is_unequip("Animations\\Mac_Equip.hkx"));
    }

    // The substring helper is the shared primitive; keep an empty needle from matching, because
    // an empty search would otherwise claim every name is a mace equip.
    void the_substring_helper_rejects_an_empty_needle()
    {
        assert(!world_equip_contains_ci("Mac_Equip", ""));
        assert(world_equip_contains_ci("Mac_Equip", "equip"));
        assert(!world_equip_contains_ci("Mac", "Mac_Equip"));
    }

    // Off-by-one guard on both window edges: the settle row lands once, at or after the settle
    // instant, and the window closes at the budget rather than one frame later. A negative
    // elapsed value (a clock read that went backwards) is treated as expired on purpose: logging
    // a settle row from a nonsensical timestamp is worse than dropping the window.
    void the_window_edges_are_pinned()
    {
        assert(world_equip_window_expired(-1));
        assert(!world_equip_window_expired(0));
        assert(!world_equip_window_expired(World_Equip_Window_Ms - 1));
        assert(world_equip_window_expired(World_Equip_Window_Ms));
        assert(!world_equip_settle_passed(World_Equip_Settle_Ms - 1));
        assert(world_equip_settle_passed(World_Equip_Settle_Ms));
        assert(World_Equip_Settle_Ms < World_Equip_Window_Ms);
    }

    // v188 fix: the panel is this mod's equipment UI, so the equip lands while it is open. The
    // only instant the world graph can be caught reconciling is the close, and that comparison is
    // against the hand captured at open - not against the frame-to-frame baseline, which has
    // already absorbed the change while the panel was up.
    void a_panel_close_compares_against_the_hand_captured_at_open()
    {
        // Opened with nothing in the right hand, closed with a mace: the panel changed equipment.
        assert(world_equip_panel_close_changed(true, World_Equip_No_Weapon, 0, 4, 0x000139B8));
        // Opened with a sword, closed with a mace: also a change.
        assert(world_equip_panel_close_changed(true, 1, 0x00012EB6, 4, 0x000139B8));
        // Same weapon both sides: nothing to observe.
        assert(!world_equip_panel_close_changed(true, 4, 0x000139B8, 4, 0x000139B8));
        // No sample landed while the panel was open: absence cannot be read as "unchanged".
        assert(!world_equip_panel_close_changed(false, 4, 0x000139B8, 4, 0x000139B8));
        // Neither side holds a weapon: no equip branch exists to observe.
        assert(!world_equip_panel_close_changed(true, World_Equip_No_Weapon, 0, World_Equip_No_Weapon, 0));
    }

    // The Equip ACTION belongs to the world's sheathed -> drawn edge; the panel only sets
    // equipped=true with drawn=false (21:16:14.952 in the first run). Draw-down must not read as
    // a draw, or a sheathe would be logged as the equip.
    void the_draw_edge_is_sheathed_to_drawn_only()
    {
        assert(world_equip_draw_started(false, true));
        assert(!world_equip_draw_started(true, false));
        assert(!world_equip_draw_started(true, true));
        assert(!world_equip_draw_started(false, false));
    }

    // Two settle snapshots. The first run picked 600 ms from a wrong assumption and sampled
    // before the world had started drawing (its variable writes landed at +1.46 s).
    void two_settle_snapshots_are_ordered()
    {
        assert(!world_equip_settle_repeat_passed(World_Equip_Settle_Ms));
        assert(world_equip_settle_repeat_passed(World_Equip_Settle_Repeat_Ms));
        assert(World_Equip_Settle_Repeat_Ms < World_Equip_Window_Ms);
    }

    void only_a_changed_word_earns_a_row()
    {
        assert(!world_equip_word_changed(4, 4));
        assert(world_equip_word_changed(-1, 4));
        assert(world_equip_word_changed(4, -1));
    }

    // An activation is attributable only when the context carried the actor's own graph. A null
    // graph must not match a null world graph: that would credit unattributed activations.
    void an_activation_needs_the_exact_world_graph()
    {
        assert(world_equip_activation_in_graph(0x1000, 0x1000));
        assert(!world_equip_activation_in_graph(0x1000, 0x2000));
        assert(!world_equip_activation_in_graph(0, 0));
        assert(!world_equip_activation_in_graph(0x1000, 0));
    }
}

int main()
{
    only_a_closed_panel_arms_the_window();
    an_unknown_previous_sample_only_establishes_the_baseline();
    an_unchanged_hand_is_not_a_transition();
    a_change_without_a_weapon_on_either_side_is_not_armed();
    a_weapon_on_either_side_arms_the_window();
    mace_is_the_projection_experiment_scope();
    mace_equip_names_are_case_insensitive_and_exclude_unequip();
    the_substring_helper_rejects_an_empty_needle();
    the_window_edges_are_pinned();
    a_panel_close_compares_against_the_hand_captured_at_open();
    the_draw_edge_is_sheathed_to_drawn_only();
    two_settle_snapshots_are_ordered();
    only_a_changed_word_earns_a_row();
    an_activation_needs_the_exact_world_graph();
    std::puts("world_equip_probe_policy_test: 14 cases passed");
    return 0;
}
