//
// Created by AmazingBuff on 2026/10/20.
//
#pragma once
#include "animation/action.h"
#include "animation/dac/event_match.h"
#include "animation/event_clock.h"
#include <array>
#include <optional>
#include <utility>
PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    enum class UnarmedIdle : std::uint8_t { e_non_combat_loop, e_mt_idle };
    inline constexpr UnarmedIdle Default_Unarmed_Idle = UnarmedIdle::e_non_combat_loop;
    [[nodiscard]] inline std::optional<UnarmedIdle> parse_unarmed_idle(std::string_view value)
    {
        if (value == "non_combat_loop") return UnarmedIdle::e_non_combat_loop;
        if (value == "mt_idle") return UnarmedIdle::e_mt_idle;
        return std::nullopt;
    }
    struct IdleTarget
    {
        WeaponForm form;
        bool left_primary;
        bool direct;
        bool operator==(IdleTarget const&) const = default;
        [[nodiscard]] bool empty() const { return form == WeaponForm::kNone; }
        [[nodiscard]] bool drawn() const { return !direct; }
        [[nodiscard]] std::vector<std::string_view> bases() const
        {
            if (direct) return { "Animations\\MT_Idle.hkx" };
            std::vector<std::string_view> result = panel_idle_bases(form);
            if (left_primary && result.size() > 1) std::swap(result[0], result[1]);
            return result;
        }
    };
    [[nodiscard]] inline IdleTarget idle_target(WeaponForm form, bool left_primary, UnarmedIdle setting)
    { return { form, left_primary, form == WeaponForm::kNone && setting == UnarmedIdle::e_mt_idle }; }

    [[nodiscard]] inline bool needs_idle_preparation(IdleTarget const& target,
        std::optional<ActionKind> completed_transition = std::nullopt)
    {
        return !target.direct && (!completed_transition || *completed_transition == ActionKind::e_unequip);
    }

    // The patched 0_master graph routes one-handed equips per weapon type: the Smooth patch
    // added Axe_Equip/Axe_Unequip and Dag_Equip/Dag_Unequip clip names (captured live by the F7
    // source timeline during a real world draw — see docs/build.md v136), while maces keep the
    // vanilla typed 1HM_EquipMace name. Querying these actual graph bases first makes the panel
    // resolve the same OAR replacement the world resolves; a missing name falls through to the
    // generic bases, so unpatched graphs keep working.
    [[nodiscard]] constexpr std::optional<std::string_view> one_handed_typed_base(int weapon_type, bool unequip)
    {
        switch (weapon_type)
        {
        case 2:  // RE::WEAPON_TYPE::kOneHandDagger
            return unequip ? std::optional<std::string_view>("Animations\\Dag_Unequip.hkx")
                           : std::optional<std::string_view>("Animations\\Dag_Equip.hkx");
        case 3:  // RE::WEAPON_TYPE::kOneHandAxe
            return unequip ? std::optional<std::string_view>("Animations\\Axe_Unequip.hkx")
                           : std::optional<std::string_view>("Animations\\Axe_Equip.hkx");
        case 4:  // RE::WEAPON_TYPE::kOneHandMace
            return unequip ? std::optional<std::string_view>("Animations\\1HM_UnequipMace.hkx")
                           : std::optional<std::string_view>("Animations\\1HM_EquipMace.hkx");
        default:
            return std::nullopt;
        }
    }

    [[nodiscard]] constexpr bool left_torch_only_changed(
        std::array<std::uint32_t, 2> const& previous, std::array<std::uint32_t, 2> const& current,
        bool previous_left_torch, bool current_left_torch)
    {
        return previous[0] == current[0] && previous[1] != current[1] &&
            (previous_left_torch || previous[1] == 0) && (current_left_torch || current[1] == 0);
    }

    template <class FormOf>
    [[nodiscard]] ActionPrototype torch_equipment_transition(std::array<std::uint32_t, 2> const& previous,
        std::array<std::uint32_t, 2> const& current, FormOf&& form_of)
    {
        WeaponForm removed = WeaponForm::kNone;
        for (std::size_t hand = 0; hand < previous.size(); ++hand)
        {
            if (previous[hand] == current[hand]) continue;
            const WeaponForm equipped = form_of(current[hand]);
            if (equipped != WeaponForm::kNone && equipped != WeaponForm::kTorch)
                return { ActionKind::e_equip, equipped, false };
            const WeaponForm old = form_of(previous[hand]);
            if (removed == WeaponForm::kNone && old != WeaponForm::kTorch)
                removed = old;
        }
        return { ActionKind::e_unequip, removed, false };
    }

    struct WeaponHandoff
    {
        double seconds;
        std::string_view source;
    };

    // A handover that changes the left arm's raised pose must stay visible: the raised-arm pose
    // lives in the torch arm layer (one-handed weapon + torch) or baked into the torch-only idle
    // body clip (tor_idle), and the clip's own blend time is often zero for vanilla-base
    // selections. Floor such handovers at the same 0.3 s the OAR replacements use so the left arm
    // lowers or lifts through the blend instead of snapping on the switch frame. A positive clip
    // blend already samples the outgoing side, so it passes through unchanged.
    constexpr float Arm_Layer_Blend_Seconds = 0.3f;

    [[nodiscard]] constexpr float handover_blend_seconds(float clip_blend, bool arm_pose_changed)
    {
        if (clip_blend > 0.0f) return clip_blend;
        return arm_pose_changed ? Arm_Layer_Blend_Seconds : 0.0f;
    }

    [[nodiscard]] inline WeaponHandoff weapon_handoff(ActionKind action, std::span<Annotation const> annotations,
        double duration)
    {
        if (action == ActionKind::e_equip || action == ActionKind::e_unequip)
        {
            const bool unequip = action == ActionKind::e_unequip;
            const std::string_view event = unequip ? "weaponSheathe" : "weaponDraw";
            for (Annotation const& annotation : annotations)
                if (dac::event_matches(event, annotation.event))
                    return { annotation.time, event };
            if (unequip) return { duration, "duration-end" };
        }
        return { duration * 0.5, "duration-midpoint" };
    }

    struct ShieldTransition
    {
        ActionKind kind;
        std::optional<std::array<std::uint32_t, 2>> hand_override;
    };
    [[nodiscard]] inline std::optional<std::array<std::uint32_t, 2>> transition_hands(
        ActionKind kind, std::array<std::uint32_t, 2> const& previous)
    {
        return kind == ActionKind::e_unequip ? std::optional(previous) : std::nullopt;
    }
    [[nodiscard]] inline std::optional<ShieldTransition> left_shield_transition(
        std::array<std::uint32_t, 2> const& previous, std::array<std::uint32_t, 2> const& current,
        bool previous_left_shield, bool current_left_shield)
    {
        if (previous[0] == 0 || previous[0] != current[0] || previous[1] == current[1]) return std::nullopt;
        if (previous_left_shield && current[1] == 0) return ShieldTransition{ ActionKind::e_unequip, previous };
        if (current_left_shield && previous[1] == 0) return ShieldTransition{ ActionKind::e_equip, std::nullopt };
        return std::nullopt;
    }
}
PLUGIN_NAMESPACE_END
