//
// Created by AmazingBuff on 2026/12/01.
//
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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

    // C-3B-WREF v1 (v248 contract section 3.1): pure classification of a single hand item
    // into GraphHandType (the behavior graph code table, NOT the 597 IDLE condition codes).
    // Callers pass weapon_type = TESObjectWEAP::WeaponTypes integer (kOneHandSword=1..kStaff=8,
    // kCrossbow=9) for weapons, or -1 otherwise; is_empty for FormID == 0.
    [[nodiscard]] inline constexpr GraphHandType graph_hand_type_from_kind(
        int weapon_type, bool is_spell, bool is_scroll, bool is_light, bool is_shield,
        bool is_empty = false) noexcept
    {
        if (is_empty) return GraphHandType::e_empty;
        if (weapon_type >= 1 && weapon_type <= 8)
            return static_cast<GraphHandType>(weapon_type);
        if (weapon_type == 9)
            return GraphHandType::e_crossbow;
        if (is_spell || is_scroll) return GraphHandType::e_magic;
        if (is_light) return GraphHandType::e_torch;
        if (is_shield) return GraphHandType::e_shield;
        return GraphHandType::e_unavailable;
    }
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
        // v219: a one-handed staff is not a weapon-domain hand. The 2026-12-13 world run showed
        // it entering Magic_Equip_State (0->11->2) and Magic_Unequip_State (13->0), activating
        // StaffRight_Equip.hkx and MRh_and_MLh_Unequip.hkx. Routing it through the weapon domain
        // picked the Weap_Unequip_State Staff_UnequipState node, whose only clip is Stf_Equip.hkx
        // - the same asset as the equip, which is why both directions looked identical.
        return (type >= GraphHandType::e_sword && type < GraphHandType::e_staff) ||
            type == GraphHandType::e_crossbow;
    }

    // The magic domain: spells and one-handed staffs. The graph keeps them in the same pair of
    // states, so route selection, the readied prime and the outer state all come from here.
    [[nodiscard]] inline constexpr bool magic_hand(GraphHandType type) noexcept
    {
        return type == GraphHandType::e_magic || type == GraphHandType::e_staff;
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

        if ((!right.form && remove_left && magic_hand(left.type)) || (remove_right && magic_hand(right.type)))
            return EquipmentRoute{ "Unequip", Magic_Unequip_State_Id, {}, false,
                ReadiedRoute{ "Magic_Equip", "Magic_Equip_Out", Magic_Equip_State_Id, 2 } };

        // Removing the right-hand weapon while the left hand keeps any item (spell, shield,
        // torch, another weapon, scroll) still sheathes the outgoing weapon. The private graph
        // starts sheathed, so the Unequip state needs the readied prime; the controller then
        // selects the retained left item's idle from the new hands. The earlier WeapEquip
        // fallback for retained left items played the equip clip instead.
        if ((remove_right && (weapon_hand(right.type) || right.type == Type::e_empty)) ||
            (remove_left && weapon_hand(left.type)))
            return EquipmentRoute{ "Unequip", Weap_Unequip_State_Id, {}, false,
                ReadiedRoute{ "WeapEquip", "WeapEquip_Out", Weap_Equip_State_Id, 1 } };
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
            if (magic_hand(previous_right))
                return EquipmentRoute{ "WeapOutRightReplaceForceEquip", Weap_Equip_State_Id, {}, false };
            const bool keep_off_hand = !left_changed && one_hand_weapon(right) &&
                (previous_right == Type::e_empty || one_hand_weapon(previous_right)) && !weapon_hand(left);
            return EquipmentRoute{ "WeapEquip", Weap_Equip_State_Id, {}, keep_off_hand };
        }

        const bool right_magic = incoming_right && magic_hand(right);
        const bool left_magic = incoming_left && magic_hand(left);
        if (right_magic || left_magic)
        {
            // v220: a staff replacing a melee weapon still uses Magic_Equip. The private graph
            // starts at currentDefaultState 0 (sheathed), and the 2026-12-13 v219 run dispatched
            // MagicForceEquipRight(476) because the *game* held a sword; 476 belongs to the drawn
            // (bIsInMT=0) context, and the walk then captured both MRh_and_MLh_ForceEquip.hkx and
            // MLh_Idle.hkx, so UniqueBase returned ambiguous-base and the transition fell to the
            // idle. The world side measured 0->11->2 (Magic_Equip) for that same sword->staff
            // change. Only a staff is re-routed here: no measurement covers a spell replacing a
            // melee weapon, so that path keeps its previous event.
            if (!previous[Right_Hand].form && !previous[Left_Hand].form)
                return EquipmentRoute{ "Magic_Equip", Magic_Equip_State_Id, {}, false };
            if (right_magic && left_magic)
                return EquipmentRoute{ "MagicForceEquip", Magic_Equip_State_Id, {}, false };
            if (right == Type::e_staff && !magic_hand(previous[Right_Hand].type))
                return EquipmentRoute{ "Magic_Equip", Magic_Equip_State_Id, {}, false };
            if (left == Type::e_staff && !magic_hand(previous[Left_Hand].type))
                return EquipmentRoute{ "Magic_Equip", Magic_Equip_State_Id, {}, false };
            return EquipmentRoute{ right_magic ? "MagicForceEquipRight" : "MagicForceEquipLeft",
                Magic_Equip_State_Id, {}, false };
        }

        // v215: the sheathed context dispatches no accessory event of its own (v213 measured
        // none for shield equip or any removal), but the private graph still has authored clips
        // for them. WeapEquip.hkb's left child (WeapLeftReplace_ForceEquipRoot) selects on
        // iLeftHandType and its states 1HMForceEquip_Shield (10) and 1HMForceEquip_Torch (11)
        // both play Shd_Equip_1HMOut.hkx. WeapOutLeftReplaceForceEquip reaches that child from
        // Default_State and is an unconditional wildcard there, so it is the event that can
        // carry a shield or a supported torch into Weap_Equip_State. A standalone torch with an
        // empty right hand keeps torchEquip, the one event v213 measured sheathed.
        if (incoming_left && !current[Right_Hand].form && left == Type::e_torch)
            return EquipmentRoute{ "torchEquip", 0, Type::e_torch, false };
        if (incoming_left && (weapon_hand(left) || left == Type::e_shield || left == Type::e_torch))
            return EquipmentRoute{ "WeapOutLeftReplaceForceEquip", Weap_Equip_State_Id, {}, false };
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

    // v247 (C-3B-PRIV-CTX v1, contract section 4): canonical key for template clip
    // animationName paths. Case-insensitive, '\\' and '/' treated identically.
    [[nodiscard]] inline std::string canonical_clip_path_lower(std::string_view raw)
    {
        std::string out(raw);
        for (char& ch : out)
        {
            if (ch == '/') ch = '\\';
            else if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        }
        return out;
    }

    struct ClipBaseSummary
    {
        std::string base_path;
        int base_index{ -1 };
        std::string base_status{ "unresolved" };
    };

    // Deduplicates (animationName, animationBindingIndex) template candidates by canonical
    // path, keeping the first original-casing path and binding index for each canonical path.
    // 1 distinct path -> unique (original path); >=2 -> ambiguous (';'-joined up to 4 original
    // paths, first binding index); 0 -> unresolved (empty path, index -1).
    [[nodiscard]] inline ClipBaseSummary summarize_clip_base(
        std::vector<std::pair<std::string, std::uint16_t>> const& candidates)
    {
        std::vector<std::pair<std::string, std::uint16_t>> distinct;
        std::vector<std::string> keys;
        for (auto const& [raw, index] : candidates)
        {
            if (raw.empty()) continue;
            const std::string key = canonical_clip_path_lower(raw);
            if (key.empty() || std::ranges::find(keys, key) != keys.end()) continue;
            keys.push_back(key);
            distinct.emplace_back(raw, index);
        }

        ClipBaseSummary summary;
        if (distinct.empty()) return summary;
        summary.base_index = static_cast<int>(distinct.front().second);
        if (distinct.size() == 1)
        {
            summary.base_path = distinct.front().first;
            summary.base_status = "unique";
            return summary;
        }
        summary.base_status = "ambiguous";
        const std::size_t shown = (std::min)(distinct.size(), std::size_t{ 4 });
        for (std::size_t i = 0; i < shown; ++i)
        {
            if (i) summary.base_path += ';';
            summary.base_path += distinct[i].first;
        }
        return summary;
    }
}
PLUGIN_NAMESPACE_END
