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
using test_plugin::animation::behavior_graph::WorldEquipHand;
using test_plugin::animation::behavior_graph::WorldEquipItemKind;
using test_plugin::animation::behavior_graph::WorldEquipEventRow;
using test_plugin::animation::behavior_graph::world_equip_hand_name;
using test_plugin::animation::behavior_graph::world_equip_item_kind_name;
using test_plugin::animation::behavior_graph::world_equip_kind_has_equip_event;
using test_plugin::animation::behavior_graph::world_equip_kind_changed;
using test_plugin::animation::behavior_graph::world_equip_event_in_graph;
using test_plugin::animation::behavior_graph::classify_world_equip_arm_hands;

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

    // ---- 2026-12-10: left hand and the dispatched event ----

    // A shield and a torch carry no WEAPON_TYPE but do have authored equip events, so the kind
    // has to be its own axis. Folding them into "no weapon" is what made the left domain
    // invisible to the right-hand-only probe.
    void the_item_kind_is_separate_from_the_weapon_type()
    {
        assert(world_equip_kind_has_equip_event(WorldEquipItemKind::kWeapon));
        assert(world_equip_kind_has_equip_event(WorldEquipItemKind::kShield));
        assert(world_equip_kind_has_equip_event(WorldEquipItemKind::kTorch));
        assert(world_equip_kind_has_equip_event(WorldEquipItemKind::kSpell));
        // An empty hand is the absence of an equip, and "other" was never measured.
        assert(!world_equip_kind_has_equip_event(WorldEquipItemKind::kEmpty));
        assert(!world_equip_kind_has_equip_event(WorldEquipItemKind::kOther));
    }

    void a_kind_or_form_change_is_a_change()
    {
        assert(world_equip_kind_changed(WorldEquipItemKind::kEmpty, WorldEquipItemKind::kShield, 0, 0x1234));
        assert(world_equip_kind_changed(WorldEquipItemKind::kShield, WorldEquipItemKind::kShield, 0x1111, 0x2222));
        assert(!world_equip_kind_changed(WorldEquipItemKind::kShield, WorldEquipItemKind::kShield, 0x1111, 0x1111));
    }

    // The log must name the side that moved, otherwise a left-hand window reads as a right-hand
    // one and the whole run is misattributed.
    void hand_and_kind_names_are_stable_for_log_parsing()
    {
        assert(std::string_view{ world_equip_hand_name(WorldEquipHand::kRight) } == "right");
        assert(std::string_view{ world_equip_hand_name(WorldEquipHand::kLeft) } == "left");
        assert(std::string_view{ world_equip_item_kind_name(WorldEquipItemKind::kEmpty) } == "empty");
        assert(std::string_view{ world_equip_item_kind_name(WorldEquipItemKind::kWeapon) } == "weapon");
        assert(std::string_view{ world_equip_item_kind_name(WorldEquipItemKind::kShield) } == "shield");
        assert(std::string_view{ world_equip_item_kind_name(WorldEquipItemKind::kTorch) } == "torch");
        assert(std::string_view{ world_equip_item_kind_name(WorldEquipItemKind::kSpell) } == "spell");
    }

    // The event row is only attributable to the actor when the dispatch landed in that actor's
    // own graph, for the same reason activations are gated: the panel's private copy receives
    // its own dispatches and must not be counted as the world's.
    void an_event_needs_the_exact_world_graph()
    {
        WorldEquipEventRow mine{};
        mine.id = 2;
        mine.graph = 0x1000;
        assert(world_equip_event_in_graph(mine, 0x1000));
        WorldEquipEventRow foreign{};
        foreign.id = 2;
        foreign.graph = 0x2000;
        assert(!world_equip_event_in_graph(foreign, 0x1000));
        WorldEquipEventRow null_graph{};
        assert(!world_equip_event_in_graph(null_graph, 0x1000));
        assert(!world_equip_event_in_graph(null_graph, 0));
    }

    // 2026-12-11: the world arm watched the right hand only, so a torch or shield placed in the
    // left hand produced no window at all. These cases pin that a left-only change now arms, and
    // that an empty-to-empty frame still does not.
    void a_left_hand_change_arms_the_window()
    {
        // Torch placed in an otherwise empty left hand, right hand untouched.
        assert(classify_world_equip_arm_hands(false, true, false, World_Equip_No_Weapon,
            World_Equip_No_Weapon, true, WorldEquipItemKind::kEmpty,
            WorldEquipItemKind::kTorch) == WorldEquipArm::kArmed);
        // Shield removed, leaving nothing on either side.
        assert(classify_world_equip_arm_hands(false, true, false, World_Equip_No_Weapon,
            World_Equip_No_Weapon, true, WorldEquipItemKind::kShield,
            WorldEquipItemKind::kEmpty) == WorldEquipArm::kArmed);
        // Neither hand moved: no window.
        assert(classify_world_equip_arm_hands(false, true, false, World_Equip_No_Weapon,
            World_Equip_No_Weapon, false, WorldEquipItemKind::kTorch,
            WorldEquipItemKind::kTorch) == WorldEquipArm::kNotArmed);
        // A left change to "other" has no authored event to observe.
        assert(classify_world_equip_arm_hands(false, true, false, World_Equip_No_Weapon,
            World_Equip_No_Weapon, true, WorldEquipItemKind::kEmpty,
            WorldEquipItemKind::kOther) == WorldEquipArm::kNotArmed);
        // The panel still owns the frame when it is open.
        assert(classify_world_equip_arm_hands(true, true, false, World_Equip_No_Weapon,
            World_Equip_No_Weapon, true, WorldEquipItemKind::kEmpty,
            WorldEquipItemKind::kShield) == WorldEquipArm::kPanelOpen);
        // The right hand alone still arms, as before.
        assert(classify_world_equip_arm_hands(false, true, true, World_Equip_No_Weapon, 1,
            false, WorldEquipItemKind::kEmpty, WorldEquipItemKind::kEmpty) == WorldEquipArm::kArmed);
        // An unknown baseline cannot define a change.
        assert(classify_world_equip_arm_hands(false, false, true, World_Equip_No_Weapon, 1,
            true, WorldEquipItemKind::kEmpty, WorldEquipItemKind::kTorch) == WorldEquipArm::kNotArmed);
    }

    // The dispatch is stamped when it happens, not when the window closes. v206/v207 buffered
    // every row and printed them at t=6000, so a window holding several operations could only be
    // read by seq. A negative stamp means the ring was never given a window clock.
    void an_event_carries_its_own_dispatch_time()
    {
        WorldEquipEventRow row{};
        assert(row.at_ms == -1);
        row.at_ms = 173;
        assert(row.at_ms == 173);
        // Two dispatches in one window must be orderable by their stamps, not just by seq.
        WorldEquipEventRow first{};
        first.id = 2;
        first.at_ms = 16;
        WorldEquipEventRow second{};
        second.id = 416;
        second.at_ms = 1612;
        assert(first.at_ms < second.at_ms);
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
    the_item_kind_is_separate_from_the_weapon_type();
    a_kind_or_form_change_is_a_change();
    hand_and_kind_names_are_stable_for_log_parsing();
    an_event_needs_the_exact_world_graph();
    an_event_carries_its_own_dispatch_time();
    a_left_hand_change_arms_the_window();
    std::puts("world_equip_probe_policy_test: 20 cases passed");
    return 0;
}
