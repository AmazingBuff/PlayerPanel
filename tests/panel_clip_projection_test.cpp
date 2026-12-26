//
// Created by AmazingBuff on 2026/12/01.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/panel_clip_projection.h"

#include <cassert>
#include <cstdint>
#include <cstdio>

#ifdef NDEBUG
#error This test requires assertions.
#endif

namespace
{
    namespace projection = test_plugin::animation::behavior_graph::panel_clip_projection;
    using projection::EquippedHand;
    using projection::EquipmentHands;
    using Type = projection::GraphHandType;

    void selected_playback_survives_cleanup_and_proposal_copy()
    {
        projection::ProjectedClip queued;
        {
            projection::ProjectedClip capture;
            capture.base = "Animations\\Example.hkx";
            capture.request = 23;
            capture.event = "Unequip";
            capture.segment_hands = { EquippedHand{ 12, Type::e_sword }, EquippedHand{ 34, Type::e_magic } };
            projection::ProjectedPlayback reading{};
            reading.slot = 2;
            reading.node_id = 31;
            reading.activated.speed = -1.0f;
            reading.activated.local = 1.4f;
            reading.activated.triggers[0] = { 50, 0.0f, false, false, false };
            reading.activated.copied = 1;
            reading.first.emplace().local = 1.38f;
            reading.third.emplace().local = 1.35f;
            capture.consider("Animations\\Other.hkx", reading);
            assert(!capture.playback && !capture.matching_nodes);
            capture.consider(capture.base, reading);
            queued = capture;
            capture.playback->activated.triggers[0].event_id = 0;
        }
        assert(queued.request == 23 && queued.base == "Animations\\Example.hkx");
        assert(queued.event == "Unequip");
        assert(queued.segment_hands[projection::Left_Hand].type == Type::e_magic);
        assert(queued.segment_hands[projection::Right_Hand].type == Type::e_sword);
        assert(queued.matching_nodes == 1 && queued.playback);
        assert(queued.playback->node_id == 31 && queued.playback->slot == 2);
        assert(queued.playback->activated.triggers[0].event_id == 50);
        assert(queued.playback->trend() == "decreasing");
    }

    void same_name_never_chooses_a_clock_by_iteration_order()
    {
        projection::ProjectedClip clip;
        clip.base = "Animations\\Same.hkx";
        projection::ProjectedPlayback reading{};
        reading.retired = true;
        clip.consider(clip.base, reading);
        assert(clip.playback->retired && clip.playback->trend() == "incomplete");
        reading.slot = 1;
        reading.activated.speed = -1.0f;
        clip.consider(clip.base, reading);
        clip.consider(clip.base, reading);
        assert(clip.matching_nodes == 3 && !clip.playback && !clip.base.empty());
    }

    void weapon_routes_follow_the_changed_hand_and_actual_occupancy()
    {
        constexpr EquippedHand empty{};
        constexpr EquippedHand sword{ 1, Type::e_sword };
        constexpr EquippedHand mace{ 2, Type::e_mace };
        constexpr EquippedHand crossbow{ 3, Type::e_crossbow };
        constexpr EquippedHand spell{ 4, Type::e_magic };
        constexpr EquipmentHands unarmed{};

        const auto right = projection::equipment_route({ empty, spell }, { mace, spell });
        assert(right && right->event == "WeapEquip" && right->keep_observed_off_hand);

        const auto left = projection::equipment_route({ sword, empty }, { sword, mace });
        assert(left && left->event == "WeapOutLeftReplaceForceEquip" && !left->keep_observed_off_hand);

        const auto both_hands = projection::graph_hands({ crossbow, crossbow });
        assert(both_hands[0] == crossbow && both_hands[1] == empty);
        assert(projection::graph_hands({ empty, crossbow }) == both_hands);
        assert(projection::graph_hands({ sword, sword }) == (EquipmentHands{ sword, sword }));
        assert(static_cast<int>(both_hands[0].type) == 12);
        const auto crossbow_equip = projection::equipment_route(unarmed, both_hands);
        assert(crossbow_equip && crossbow_equip->event == "WeapEquip" && !crossbow_equip->keep_observed_off_hand);
        // A two-handed previous weapon is still the 0->1 pair from the private graph's sheathed
        // start, so it dispatches WeapEquip. 417 is measured only on the 2->1 (magic) pair, and
        // routing here sent the swap where Weap_Equip_MSG is not active (v205 run: found=0).
        const auto from_crossbow = projection::equipment_route(both_hands, { sword, mace });
        assert(from_crossbow && from_crossbow->event == "WeapEquip");
        const auto two_hand_swap = projection::equipment_route(
            EquipmentHands{ EquippedHand{ 5, Type::e_greatsword }, empty },
            EquipmentHands{ EquippedHand{ 6, Type::e_two_hand_axe }, empty });
        assert(two_hand_swap && two_hand_swap->event == "WeapEquip");
        // Magic is the one domain 417 belongs to.
        const auto from_magic = projection::equipment_route({ spell, empty }, { mace, empty });
        assert(from_magic && from_magic->event == "WeapOutRightReplaceForceEquip");
    }

    void spells_use_their_authored_events()
    {
        constexpr EquippedHand empty{};
        constexpr EquippedHand sword{ 1, Type::e_sword };
        constexpr EquippedHand spell{ 2, Type::e_magic };
        constexpr EquippedHand other_spell{ 3, Type::e_magic };
        constexpr EquippedHand unknown{ 4, Type::e_unavailable };

        const auto initial_spell = projection::equipment_route({}, { empty, spell });
        assert(initial_spell && initial_spell->event == "Magic_Equip" && initial_spell->outer_state == 11);
        const auto left_spell = projection::equipment_route({ sword, empty }, { sword, spell });
        assert(left_spell && left_spell->event == "MagicForceEquipLeft");
        const auto right_spell = projection::equipment_route({ sword, spell }, { other_spell, spell });
        assert(right_spell && right_spell->event == "MagicForceEquipRight");
        const auto replace_spell = projection::equipment_route({ spell, empty }, { sword, empty });
        assert(replace_spell && replace_spell->event == "WeapOutRightReplaceForceEquip");
        assert(!projection::equipment_route({ sword, empty }, {}));
        assert(!projection::equipment_route({}, { unknown, empty }));
    }

    void staffs_use_the_magic_domain()
    {
        // v219: the 2026-12-13 world run put a one-handed staff in Magic_Equip_State (0->11->2,
        // StaffRight_Equip.hkx) and Magic_Unequip_State (13->0, MRh_and_MLh_Unequip.hkx). The
        // weapon domain's Staff_UnequipState node holds Stf_Equip.hkx, which is why routing it
        // there made both directions play the equip clip.
        constexpr EquippedHand empty{};
        constexpr EquippedHand sword{ 1, Type::e_sword };
        constexpr EquippedHand staff{ 2, Type::e_staff };
        constexpr EquippedHand other_staff{ 3, Type::e_staff };

        const auto equip = projection::equipment_route({}, { staff, empty });
        assert(equip && equip->event == "Magic_Equip" && equip->outer_state == projection::Magic_Equip_State_Id);

        // v220: a staff replacing a melee weapon must use Magic_Equip. The private graph starts
        // sheathed, and the Force* variants belong to the drawn context; the v219 run dispatched
        // MagicForceEquipRight(476) here and the walk captured two different clips, so
        // UniqueBase returned ambiguous-base and the transition fell to the idle.
        const auto from_sword = projection::equipment_route({ sword, empty }, { staff, empty });
        assert(from_sword && from_sword->event == "Magic_Equip");
        assert(from_sword->outer_state == projection::Magic_Equip_State_Id);
        const auto from_mace = projection::equipment_route({ EquippedHand{ 4, Type::e_mace }, empty }, { staff, empty });
        assert(from_mace && from_mace->event == "Magic_Equip");

        const auto unequip = projection::equipment_route({ staff, empty }, {}, true);
        assert(unequip && unequip->event == "Unequip");
        assert(unequip->outer_state == projection::Magic_Unequip_State_Id);
        assert(unequip->readied);
        assert(unequip->readied->enter == "Magic_Equip" && unequip->readied->finish == "Magic_Equip_Out");
        assert(unequip->readied->equip_state == 11 && unequip->readied->ready_state == 2);

        // A staff replacing a staff keeps the replacement variant. Both events enter state 11, and
        // no world run has measured this exact swap, so the existing routing is unchanged.
        const auto swap = projection::equipment_route({ staff, empty }, { other_staff, empty });
        assert(swap && swap->event == "MagicForceEquipRight");

        // The domain predicates agree.
        assert(!projection::weapon_hand(Type::e_staff));
        assert(projection::magic_hand(Type::e_staff));
        assert(projection::magic_hand(Type::e_magic));
        assert(!projection::magic_hand(Type::e_sword));
        assert(projection::weapon_hand(Type::e_sword));
        assert(projection::weapon_hand(Type::e_crossbow));
    }

    void sheathed_accessories_use_the_left_child_that_holds_their_clips()
    {
        constexpr EquippedHand empty{};
        constexpr EquippedHand torch{ 1, Type::e_torch };
        constexpr EquippedHand shield{ 2, Type::e_shield };

        // A standalone torch keeps the one event measured in the sheathed context.
        const auto torch_equip = projection::equipment_route({}, { empty, torch });
        assert(torch_equip && torch_equip->event == "torchEquip" && torch_equip->outer_state == 0);
        assert(torch_equip->left_state == Type::e_torch && !torch_equip->readied);

        // The left child of WeapEquip.hkb has 1HMForceEquip_Shield(10) and
        // 1HMForceEquip_Torch(11) under iLeftHandType; WeapOutLeftReplaceForceEquip is the
        // unconditional Default_State wildcard that reaches it, so a shield equip and a torch
        // equip beside a right-hand weapon both route through it instead of falling to idle.
        const auto shield_equip = projection::equipment_route({}, { empty, shield });
        assert(shield_equip && shield_equip->event == "WeapOutLeftReplaceForceEquip");
        assert(shield_equip->outer_state == projection::Weap_Equip_State_Id);
        const auto torch_beside_weapon =
            projection::equipment_route({ EquippedHand{ 9, Type::e_sword }, empty },
                { EquippedHand{ 9, Type::e_sword }, torch });
        assert(torch_beside_weapon && torch_beside_weapon->event == "WeapOutLeftReplaceForceEquip");

        // Removals still have no measured sheathed event, so they stay on the idle fallback.
        assert(!projection::equipment_route({ empty, shield }, {}, true));
        assert(!projection::equipment_route({ empty, torch }, {}, true));
    }

    void mixed_accessory_changes_only_project_an_actual_weapon_change()
    {
        constexpr EquippedHand empty{};
        constexpr EquippedHand sword{ 1, Type::e_sword };
        constexpr EquippedHand torch{ 2, Type::e_torch };
        constexpr EquippedHand shield{ 3, Type::e_shield };

        for (const EquippedHand accessory : { torch, shield })
        {
            // A left accessory change beside an unchanged right weapon is a left-child equip,
            // not a right-hand transition.
            const auto equip_accessory = projection::equipment_route({ sword, empty }, { sword, accessory });
            assert(equip_accessory && equip_accessory->event == "WeapOutLeftReplaceForceEquip");
            assert(!projection::equipment_route({ sword, accessory }, { sword, empty }, true));

            const auto equip_weapon = projection::equipment_route({}, { sword, accessory });
            assert(equip_weapon && equip_weapon->event == "WeapEquip");
            // Removing the right weapon while the accessory stays sheathes the outgoing weapon,
            // then hands over to the retained accessory's idle.
            const auto remove_weapon = projection::equipment_route({ sword, accessory }, { empty, accessory }, true);
            assert(remove_weapon && remove_weapon->event == "Unequip" && remove_weapon->outer_state == 12);
            assert(remove_weapon->readied && !remove_weapon->left_state);
        }
        // Swapping one accessory for the other keeps the right weapon and is still a left equip.
        const auto swap = projection::equipment_route({ sword, torch }, { sword, shield });
        assert(swap && swap->event == "WeapOutLeftReplaceForceEquip");
        const auto reverse_swap = projection::equipment_route({ sword, shield }, { sword, torch });
        assert(reverse_swap && reverse_swap->event == "WeapOutLeftReplaceForceEquip");
    }

    void removing_one_handed_weapons_keeps_the_left_spell_for_idle()
    {
        constexpr EquippedHand empty{};
        constexpr EquippedHand spell{ 0x00043324, Type::e_magic };
        constexpr EquippedHand sword{ 0x560C2A4C, Type::e_sword };
        constexpr EquippedHand axe{ 0x000E3C16, Type::e_axe };
        for (const auto weapon : { sword, axe, EquippedHand{ 3, Type::e_dagger }, EquippedHand{ 4, Type::e_mace } })
        {
            const auto route = projection::equipment_route({ weapon, spell }, { empty, spell }, true);
            assert(route && route->event == "Unequip" && route->outer_state == 12);
            assert(route->readied && !route->left_state && !route->keep_observed_off_hand);
            assert(route->readied->enter == "WeapEquip" && route->readied->finish == "WeapEquip_Out");
            assert(route->readied->equip_state == 10 && route->readied->ready_state == 1);
        }

        constexpr EquippedHand staff{ 5, Type::e_staff };
        const auto remove_staff = projection::equipment_route({ staff, spell }, { empty, spell }, true);
        assert(remove_staff && remove_staff->outer_state == 13 && remove_staff->readied);
        assert(remove_staff->readied->ready_state == 2);
        // A retained staff or scroll is still a retained left item: sheathe the right weapon.
        const auto retain_staff = projection::equipment_route({ sword, staff }, { empty, staff }, true);
        assert(retain_staff && retain_staff->event == "Unequip" && retain_staff->outer_state == 12);
        assert(retain_staff->readied);
        constexpr EquippedHand scroll{ 7, Type::e_magic };
        const auto retain_scroll = projection::equipment_route({ sword, scroll }, { empty, scroll }, true);
        assert(retain_scroll && retain_scroll->event == "Unequip" && retain_scroll->outer_state == 12);
        assert(retain_scroll->readied);
        constexpr EquippedHand other_spell{ 6, Type::e_magic };
        assert(!projection::equipment_route({ sword, spell }, { empty, other_spell }, true));
    }

    void unequip_routes_use_the_outgoing_hands_and_the_matching_readied_state()
    {
        constexpr EquippedHand empty{};
        constexpr EquippedHand sword{ 1, Type::e_sword };
        constexpr EquippedHand spell{ 2, Type::e_magic };
        constexpr EquippedHand other_spell{ 3, Type::e_magic };
        constexpr EquippedHand dagger{ 4, Type::e_dagger };
        constexpr EquippedHand crossbow{ 5, Type::e_crossbow };

        const auto weapon = projection::equipment_route({ sword, empty }, {}, true);
        assert(weapon && weapon->event == "Unequip" && weapon->outer_state == 12 && weapon->readied);
        const auto left_weapon = projection::equipment_route({ empty, dagger }, {}, true);
        assert(left_weapon && left_weapon->outer_state == 12);
        const auto two_handed = projection::equipment_route(projection::graph_hands({ crossbow, crossbow }), {}, true);
        assert(two_handed && two_handed->outer_state == 12);

        const auto magic = projection::equipment_route({ empty, spell }, {}, true);
        assert(magic && magic->event == "Unequip" && magic->outer_state == 13 && magic->readied);
        assert(magic->readied->enter == "Magic_Equip" && magic->readied->finish == "Magic_Equip_Out");
        assert(magic->readied->equip_state == 11 && magic->readied->ready_state == 2);
        const auto right_magic = projection::equipment_route({ spell, empty }, {}, true);
        assert(right_magic && right_magic->outer_state == 13);
        const auto both_spells = projection::equipment_route({ spell, other_spell }, {}, true);
        assert(both_spells && both_spells->outer_state == 13);

        // Removing the left hand while the right stays keeps the idle fallback: the world drops
        // the left model and returns to the standalone right weapon idle.
        assert(!projection::equipment_route({ sword, dagger }, { sword, empty }, true));
        assert(!projection::equipment_route({ sword, spell }, { sword, empty }, true));
        assert(!projection::equipment_route({ sword, empty }, { dagger, empty }, true));

        // Removing the right weapon of a dual wield still sheathes the outgoing right weapon.
        const auto right_weapon_left_dagger = projection::equipment_route({ sword, dagger }, { empty, dagger }, true);
        assert(right_weapon_left_dagger && right_weapon_left_dagger->event == "Unequip");
        assert(right_weapon_left_dagger->outer_state == 12 && right_weapon_left_dagger->readied);
        const auto dual_swords = projection::equipment_route({ sword, sword }, { empty, sword }, true);
        assert(dual_swords && dual_swords->event == "Unequip" && dual_swords->outer_state == 12);
    }
}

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

    // v247 contract section 4: clip base path canonicalization and summary states.
    using test_plugin::animation::behavior_graph::panel_clip_projection::canonical_clip_path_lower;
    using test_plugin::animation::behavior_graph::panel_clip_projection::summarize_clip_base;
    assert(canonical_clip_path_lower("Animations/1HM_Equip.hkx") == "animations\\1hm_equip.hkx");
    assert(canonical_clip_path_lower("ANIMATIONS\\SHD_EQUIP_1HMOUT.HKX") == "animations\\shd_equip_1hmout.hkx");

    const auto unresolved = summarize_clip_base({});
    assert(unresolved.base_status == "unresolved" && unresolved.base_path.empty() && unresolved.base_index == -1);

    const auto unique = summarize_clip_base({
        { "Animations\\1HM_Unequip.hkx", std::uint16_t{ 75 } },
        { "animations/1hm_unequip.hkx", std::uint16_t{ 9001 } },
    });
    assert(unique.base_status == "unique" && unique.base_path == "Animations\\1HM_Unequip.hkx" && unique.base_index == 75);

    const auto ambiguous = summarize_clip_base({
        { "Animations\\A.hkx", std::uint16_t{ 22 } },
        { "animations\\b.hkx", std::uint16_t{ 33 } },
        { "Animations\\C.hkx", std::uint16_t{ 44 } },
        { "Animations\\D.hkx", std::uint16_t{ 55 } },
        { "Animations\\E.hkx", std::uint16_t{ 66 } },
        { "animations/a.hkx", std::uint16_t{ 77 } },
    });
    assert(ambiguous.base_status == "ambiguous" && ambiguous.base_index == 22);
    assert(ambiguous.base_path == "Animations\\A.hkx;animations\\b.hkx;Animations\\C.hkx;Animations\\D.hkx");

    // v248 contract section 3.1: pure GraphHandType mapping (never the 597 IDLE codes).
    using test_plugin::animation::behavior_graph::panel_clip_projection::graph_hand_type_from_kind;
    using test_plugin::animation::behavior_graph::panel_clip_projection::graph_hands;
    using test_plugin::animation::behavior_graph::panel_clip_projection::Left_Hand;
    using test_plugin::animation::behavior_graph::panel_clip_projection::Right_Hand;
    assert(graph_hand_type_from_kind(1, false, false, false, false) == Type::e_sword);
    assert(graph_hand_type_from_kind(2, false, false, false, false) == Type::e_dagger);
    assert(graph_hand_type_from_kind(3, false, false, false, false) == Type::e_axe);
    assert(graph_hand_type_from_kind(4, false, false, false, false) == Type::e_mace);
    assert(graph_hand_type_from_kind(5, false, false, false, false) == Type::e_greatsword);
    assert(graph_hand_type_from_kind(6, false, false, false, false) == Type::e_two_hand_axe);
    assert(graph_hand_type_from_kind(7, false, false, false, false) == Type::e_bow);
    assert(graph_hand_type_from_kind(8, false, false, false, false) == Type::e_staff);
    assert(graph_hand_type_from_kind(9, false, false, false, false) == Type::e_crossbow);
    const auto magic_graph = graph_hand_type_from_kind(-1, true, false, false, false);
    assert(magic_graph == Type::e_magic);
    assert(static_cast<int>(magic_graph) == 9); // GraphHandType magic is 9, not 597 school codes 12..16
    assert(graph_hand_type_from_kind(-1, false, true, false, false) == Type::e_magic);
    assert(graph_hand_type_from_kind(-1, false, false, true, false) == Type::e_torch);
    assert(static_cast<int>(graph_hand_type_from_kind(-1, false, false, false, true)) == 10);
    assert(graph_hand_type_from_kind(-1, false, false, false, false) == Type::e_unavailable);
    assert(graph_hand_type_from_kind(-1, true, false, false, false, true) == Type::e_empty);
    assert(static_cast<int>(Type::e_unavailable) < 0);

    // Two-hand occupancy normalization with graph codes: greatsword (5) clears left hand.
    const auto two_hand_normalized = graph_hands({ {
        { 100, graph_hand_type_from_kind(5, false, false, false, false) },
        { 200, graph_hand_type_from_kind(-1, true, false, false, false) },
    } });
    assert(two_hand_normalized[Right_Hand].type == Type::e_greatsword);
    assert(two_hand_normalized[Left_Hand].type == Type::e_empty);
    // Single sword (1) + spell (9) stays 1 / 9.
    const auto sword_spell = graph_hands({ {
        { 100, graph_hand_type_from_kind(1, false, false, false, false) },
        { 200, graph_hand_type_from_kind(-1, true, false, false, false) },
    } });
    assert(sword_spell[Right_Hand].type == Type::e_sword);
    assert(sword_spell[Left_Hand].type == Type::e_magic);

    weapon_routes_follow_the_changed_hand_and_actual_occupancy();
    spells_use_their_authored_events();
    staffs_use_the_magic_domain();
    sheathed_accessories_use_the_left_child_that_holds_their_clips();
    mixed_accessory_changes_only_project_an_actual_weapon_change();
    removing_one_handed_weapons_keeps_the_left_spell_for_idle();
    unequip_routes_use_the_outgoing_hands_and_the_matching_readied_state();
    selected_playback_survives_cleanup_and_proposal_copy();
    same_name_never_chooses_a_clock_by_iteration_order();
    std::puts("11 panel clip projection cases passed (engine-free)");
}
