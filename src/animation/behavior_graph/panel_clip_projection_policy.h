//
// Created by AmazingBuff on 2026/12/01.
//
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph::panel_clip_projection
{
    // These are behavior graph hand types, not TESObjectWEAP or OAR condition values.
    enum class GraphHandType : std::int32_t
    {
        e_unavailable = -1,
        e_empty = 0,
        e_sword,
        e_dagger,
        e_axe,
        e_mace,
        e_greatsword,
        e_two_hand_axe,
        e_bow,
        e_staff,
        e_magic,
        e_shield,
        e_torch,
        e_crossbow
    };

    struct EquippedHand
    {
        std::uint32_t form;
        GraphHandType type;
        bool operator==(EquippedHand const&) const = default;
    };

    using EquipmentHands = std::array<EquippedHand, 2>;
    inline constexpr std::size_t Right_Hand = 0;
    inline constexpr std::size_t Left_Hand = 1;
    inline constexpr std::int32_t Weap_Equip_State_Id = 10;
    inline constexpr std::int32_t Magic_Equip_State_Id = 11;
    inline constexpr std::int32_t Weap_Unequip_State_Id = 12;
    inline constexpr std::int32_t Magic_Unequip_State_Id = 13;

    struct ReadiedRoute
    {
        std::string_view enter;
        std::string_view finish;
        std::int32_t equip_state;
        std::int32_t ready_state;
    };

    struct EquipmentRoute
    {
        std::string_view event;
        std::int32_t outer_state;
        std::optional<GraphHandType> left_state;
        bool keep_observed_off_hand;
        std::optional<ReadiedRoute> readied{};
    };

    [[nodiscard]] inline constexpr bool occupies_both_hands(GraphHandType type) noexcept
    {
        return type == GraphHandType::e_greatsword || type == GraphHandType::e_two_hand_axe ||
            type == GraphHandType::e_bow || type == GraphHandType::e_crossbow;
    }

    [[nodiscard]] inline constexpr EquipmentHands graph_hands(EquipmentHands hands) noexcept
    {
        if (occupies_both_hands(hands[Left_Hand].type) && !occupies_both_hands(hands[Right_Hand].type))
            hands[Right_Hand] = hands[Left_Hand];
        if (occupies_both_hands(hands[Right_Hand].type))
            hands[Left_Hand] = { 0, GraphHandType::e_empty };
        return hands;
    }

    [[nodiscard]] inline constexpr bool one_hand_weapon(GraphHandType type) noexcept
    {
        return type >= GraphHandType::e_sword && type <= GraphHandType::e_mace;
    }

    [[nodiscard]] inline constexpr bool weapon_hand(GraphHandType type) noexcept
    {
        return (type >= GraphHandType::e_sword && type <= GraphHandType::e_staff) ||
            type == GraphHandType::e_crossbow;
    }

    [[nodiscard]] inline constexpr std::optional<EquipmentRoute> unequip_route(
        EquipmentHands const& previous, EquipmentHands const& current) noexcept
    {
        using Type = GraphHandType;
        const EquippedHand& right = previous[Right_Hand];
        const EquippedHand& left = previous[Left_Hand];
        const EquippedHand& next_right = current[Right_Hand];
        const EquippedHand& next_left = current[Left_Hand];
        const bool remove_right = right.form && !next_right.form;
        const bool remove_left = left.form && !next_left.form;
        if ((!remove_right && !remove_left) ||
            (next_right.form && next_right.form != right.form) || (next_left.form && next_left.form != left.form))
            return std::nullopt;

        // Generic Unequip is a sheathe event. A retained weapon or spell can require a
        // hand-specific graph event to avoid selecting the other hand's sheathe clip.
        if (remove_left && next_right.form) return std::nullopt;
        if (remove_right && ((weapon_hand(right.type) && weapon_hand(next_left.type)) ||
                (right.type == Type::e_magic && next_left.type == Type::e_magic)))
            return std::nullopt;

        if ((!right.form && remove_left && left.type == Type::e_magic) || (remove_right && right.type == Type::e_magic))
            return EquipmentRoute{ "Unequip", Magic_Unequip_State_Id, {}, false,
                ReadiedRoute{ "Magic_Equip", "Magic_Equip_Out", Magic_Equip_State_Id, 2 } };
        if ((remove_right && (weapon_hand(right.type) || right.type == Type::e_empty)) ||
            (remove_left && weapon_hand(left.type)))
            return EquipmentRoute{ "Unequip", Weap_Unequip_State_Id, {}, false,
                ReadiedRoute{ "WeapEquip", "WeapEquip_Out", Weap_Equip_State_Id, 1 } };
        if (!right.form && remove_left && left.type == Type::e_torch)
            return EquipmentRoute{ "torchUnequip", 0, Type::e_empty, false };
        if (!right.form && remove_left && left.type == Type::e_shield)
            return EquipmentRoute{ "WeapSoloEquip", 0, Type::e_empty, false };
        return std::nullopt;
    }

    [[nodiscard]] inline constexpr std::optional<EquipmentRoute> equipment_route(
        EquipmentHands const& previous, EquipmentHands const& current, bool unequip = false) noexcept
    {
        using Type = GraphHandType;
        if (previous[Right_Hand].type == Type::e_unavailable || previous[Left_Hand].type == Type::e_unavailable ||
            current[Right_Hand].type == Type::e_unavailable || current[Left_Hand].type == Type::e_unavailable)
            return std::nullopt;
        if (unequip) return unequip_route(previous, current);

        const Type right = current[Right_Hand].type;
        const Type left = current[Left_Hand].type;
        const Type previous_right = previous[Right_Hand].type;
        const bool right_changed = current[Right_Hand].form != previous[Right_Hand].form;
        const bool left_changed = current[Left_Hand].form != previous[Left_Hand].form;
        const bool incoming_right = right_changed && current[Right_Hand].form != 0;
        const bool incoming_left = left_changed && current[Left_Hand].form != 0;

        if (incoming_right && (weapon_hand(right) || right == Type::e_empty))
        {
            // The private graph always starts from currentDefaultState 0 (sheathed), so this is
            // the world's 0->1 pair, which dispatches WeapEquip. 417 belongs to the 2->1 pair
            // (magic -> draw) only; C-G6-CON v3 2.2 measured it there and nowhere else. Treating
            // a previous two-handed weapon as a magic domain sent 2HC/2HW/Bow/Staff swaps down
            // 417, where Weap_Equip_MSG is absent from the active set (v205 run: found=0) and the
            // capture had nothing to walk.
            if (previous_right == Type::e_magic)
                return EquipmentRoute{ "WeapOutRightReplaceForceEquip", Weap_Equip_State_Id, {}, false };
            const bool keep_off_hand = !left_changed && one_hand_weapon(right) &&
                (previous_right == Type::e_empty || one_hand_weapon(previous_right)) && !weapon_hand(left);
            return EquipmentRoute{ "WeapEquip", Weap_Equip_State_Id, {}, keep_off_hand };
        }

        const bool right_magic = incoming_right && right == Type::e_magic;
        const bool left_magic = incoming_left && left == Type::e_magic;
        if (right_magic || left_magic)
        {
            if (!previous[Right_Hand].form && !previous[Left_Hand].form)
                return EquipmentRoute{ "Magic_Equip", Magic_Equip_State_Id, {}, false };
            if (right_magic && left_magic)
                return EquipmentRoute{ "MagicForceEquip", Magic_Equip_State_Id, {}, false };
            return EquipmentRoute{ right_magic ? "MagicForceEquipRight" : "MagicForceEquipLeft",
                Magic_Equip_State_Id, {}, false };
        }

        if (incoming_left && (weapon_hand(left) || (left == Type::e_shield && current[Right_Hand].form)))
            return EquipmentRoute{ "WeapOutLeftReplaceForceEquip", Weap_Equip_State_Id, {}, false };
        if (incoming_left && !current[Right_Hand].form && left == Type::e_shield)
            return EquipmentRoute{ "ShdEquip", 0, Type::e_shield, false };
        if (incoming_left && !current[Right_Hand].form && left == Type::e_torch)
            return EquipmentRoute{ "torchEquip", 0, Type::e_torch, false };
        return std::nullopt;
    }

    class UniqueBase final
    {
    public:
        void consider(std::string_view name) noexcept
        {
            if (m_name.empty()) m_name = name;
            else if (name != m_name) m_ambiguous = true;
        }

        [[nodiscard]] std::string_view name() const noexcept { return m_ambiguous ? std::string_view{} : m_name; }
        [[nodiscard]] bool ambiguous() const noexcept { return m_ambiguous; }

    private:
        std::string_view m_name;
        bool m_ambiguous = false;
    };
}
PLUGIN_NAMESPACE_END
