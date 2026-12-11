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

namespace
{
    namespace projection = test_plugin::animation::behavior_graph::panel_clip_projection;
    using projection::EquippedHand;
    using projection::EquipmentHands;
    using Type = projection::GraphHandType;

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

    void sheathed_accessories_only_project_standalone_torch_equip()
    {
        constexpr EquippedHand empty{};
        constexpr EquippedHand torch{ 1, Type::e_torch };
        constexpr EquippedHand shield{ 2, Type::e_shield };

        const auto torch_equip = projection::equipment_route({}, { empty, torch });
        assert(torch_equip && torch_equip->event == "torchEquip" && torch_equip->outer_state == 0);
        assert(torch_equip->left_state == Type::e_torch && !torch_equip->readied);
        assert(!projection::equipment_route({}, { empty, shield }));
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
            assert(!projection::equipment_route({ sword, empty }, { sword, accessory }));
            assert(!projection::equipment_route({ sword, accessory }, { sword, empty }, true));

            const auto equip_weapon = projection::equipment_route({}, { sword, accessory });
            assert(equip_weapon && equip_weapon->event == "WeapEquip");
            const auto remove_weapon = projection::equipment_route({ sword, accessory }, { empty, accessory }, true);
            assert(remove_weapon && remove_weapon->event == "Unequip" && remove_weapon->outer_state == 12);
        }
        assert(!projection::equipment_route({ sword, torch }, { sword, shield }));
        assert(!projection::equipment_route({ sword, shield }, { sword, torch }));
    }

    void unequip_routes_use_the_outgoing_hands_and_the_matching_readied_state()
    {
        constexpr EquippedHand empty{};
        constexpr EquippedHand sword{ 1, Type::e_sword };
        constexpr EquippedHand spell{ 2, Type::e_magic };
        constexpr EquippedHand other_spell{ 3, Type::e_magic };
        constexpr EquippedHand dagger{ 4, Type::e_dagger };
        constexpr EquippedHand crossbow{ 5, Type::e_crossbow };

        const auto weapon = projection::equipment_route({ sword, spell }, { empty, spell }, true);
        assert(weapon && weapon->event == "Unequip" && weapon->outer_state == 12 && weapon->readied);
        assert(weapon->readied->enter == "WeapEquip" && weapon->readied->finish == "WeapEquip_Out");
        assert(weapon->readied->equip_state == 10 && weapon->readied->ready_state == 1);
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

        assert(!projection::equipment_route({ sword, dagger }, { sword, empty }, true));
        assert(!projection::equipment_route({ sword, dagger }, { empty, dagger }, true));
        assert(!projection::equipment_route({ sword, spell }, { sword, empty }, true));
        assert(!projection::equipment_route({ spell, other_spell }, { empty, other_spell }, true));
        assert(!projection::equipment_route({ sword, empty }, { dagger, empty }, true));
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

    weapon_routes_follow_the_changed_hand_and_actual_occupancy();
    spells_use_their_authored_events();
    sheathed_accessories_only_project_standalone_torch_equip();
    mixed_accessory_changes_only_project_an_actual_weapon_change();
    unequip_routes_use_the_outgoing_hands_and_the_matching_readied_state();
    std::puts("7 panel clip projection cases passed (engine-free)");
}
