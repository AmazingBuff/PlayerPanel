//
// Created by AmazingBuff on 2026/10/20.
//
#pragma once
#include "animation/action.h"
#include "animation/dac/event_match.h"
#include "animation/event_clock.h"
#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>
PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    enum class PanelAnimationMode : std::uint8_t { e_equipment, e_mt_idle };
    [[nodiscard]] inline std::optional<PanelAnimationMode> parse_panel_animation_mode(std::string_view value)
    {
        if (value == "equipment") return PanelAnimationMode::e_equipment;
        if (value == "mt_idle") return PanelAnimationMode::e_mt_idle;
        return std::nullopt;
    }

    [[nodiscard]] inline constexpr bool equipment_refresh_keeps_idle(PanelAnimationMode mode,
        std::uint64_t animation_source_generation, std::uint64_t current_source_generation) noexcept
    {
        return mode == PanelAnimationMode::e_mt_idle && animation_source_generation == current_source_generation;
    }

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
        PanelAnimationMode mode = PanelAnimationMode::e_equipment;
        bool operator==(IdleTarget const&) const = default;
        [[nodiscard]] bool empty() const { return form == WeaponForm::kNone; }
        [[nodiscard]] bool uses_standing_base() const { return direct || mode == PanelAnimationMode::e_mt_idle; }
        [[nodiscard]] bool drawn() const { return !uses_standing_base(); }
        [[nodiscard]] std::vector<std::string_view> bases() const
        {
            if (uses_standing_base()) return { "Animations\\MT_Idle.hkx" };
            std::vector<std::string_view> result = panel_idle_bases(form);
            if (left_primary && result.size() > 1) std::rotate(result.begin(), result.begin() + 1, result.end());
            return result;
        }
    };
    [[nodiscard]] inline IdleTarget idle_target(WeaponForm form, bool left_primary, UnarmedIdle setting,
        PanelAnimationMode mode = PanelAnimationMode::e_equipment)
    {
        // Pin the base binding even when OAR offers an equipment-dependent replacement.
        const bool direct = mode == PanelAnimationMode::e_mt_idle ||
            (form == WeaponForm::kNone && setting == UnarmedIdle::e_mt_idle);
        return { form, left_primary, direct, mode };
    }

    [[nodiscard]] inline bool needs_idle_preparation(IdleTarget const& target,
        std::optional<ActionKind> completed_transition = std::nullopt)
    {
        return !target.uses_standing_base() && (!completed_transition || *completed_transition == ActionKind::e_unequip);
    }

    [[nodiscard]] constexpr bool can_refresh_left_torch_layer(
        std::array<std::uint32_t, 2> const& previous, std::array<std::uint32_t, 2> const& current,
        bool previous_left_torch, bool current_left_torch, bool project_transitions)
    {
        return previous[0] == current[0] && previous[1] != current[1] &&
            (previous_left_torch || previous[1] == 0) && (current_left_torch || current[1] == 0) &&
            (!project_transitions || current[0] != 0 || current_left_torch);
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

    // weaponDraw releases the back mount. The animated Weapon track then carries the weapon
    // to the hand and its held idle keeps animating that same socket (the crossbow idleheld
    // clip's Weapon track is the right-hand WEAPON node; 2026-12-16 run), so no intermediate
    // hand swap is involved: the model follows `hand` at all times once the draw releases it.
    [[nodiscard]] constexpr WeaponPlacement weapon_placement_at(ActionPrototype const& current,
        std::size_t hand, double seconds, double handoff, ActionPrototype const* /*outgoing*/, float /*idle_weight*/)
    {
        if (hand >= current.handoff_hands.size()) return {};
        if (!current.handoff_hands[hand]) return {};
        if (current.kind == ActionKind::e_unequip) return { seconds >= handoff };
        if (current.kind != ActionKind::e_equip) return {};
        if (seconds < handoff) return { true };
        return { false, 0.0f };
    }

    [[nodiscard]] inline bool weapon_to_unarmed_handover(
        WeaponForm outgoing, ActionKind incoming, IdleTarget const& target) noexcept
    {
        if (target.mode != PanelAnimationMode::e_equipment || !target.empty() ||
            (incoming != ActionKind::e_standing_idle && incoming != ActionKind::e_weapon_idle))
            return false;

        switch (outgoing)
        {
        case WeaponForm::kOneHanded:
        case WeaponForm::kTwoHanded:
        case WeaponForm::kTwoHandedAxe:
        case WeaponForm::kDualWield:
        case WeaponForm::kBow:
        case WeaponForm::kCrossbow:
        case WeaponForm::kStaff:
            return true;
        default:
            return false;
        }
    }

    constexpr float Default_Handover_Blend_Seconds = 0.3f;

    [[nodiscard]] constexpr float handover_blend_seconds(float clip_blend, bool pose_needs_blend)
    {
        if (clip_blend > 0.0f) return clip_blend;
        return pose_needs_blend ? Default_Handover_Blend_Seconds : 0.0f;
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

    // A clip replayed backwards (private graph native speed < 0) fires its annotations in
    // reverse order. Draw/sheathe annotations are named for the direction they were authored
    // in; mirror them so an equip clip replayed as an unequip reports sheathe events.
    [[nodiscard]] inline std::string_view reverse_annotation_event(std::string_view event)
    {
        if (dac::event_matches("BeginWeaponDraw", event)) return "BeginWeaponSheathe";
        if (dac::event_matches("weaponDraw", event)) return "weaponSheathe";
        if (dac::event_matches("BeginWeaponSheathe", event)) return "BeginWeaponDraw";
        if (dac::event_matches("weaponSheathe", event)) return "weaponDraw";
        return event;
    }

    // Mirror an annotation list across the clip for reverse playback: the time becomes
    // duration - time and the event name follows reverse_annotation_event. The input is
    // stable-sorted; the result is stable-sorted again after the mirror (equal times keep
    // their relative order, so two events at one instant stay paired).
    [[nodiscard]] inline std::vector<Annotation> mirror_annotations(std::vector<Annotation> annotations, double duration)
    {
        for (Annotation& annotation : annotations)
        {
            annotation.time = std::max(0.0, duration - annotation.time);
            annotation.event = std::string(reverse_annotation_event(annotation.event));
        }
        std::stable_sort(annotations.begin(), annotations.end(),
            [](Annotation const& left, Annotation const& right) { return left.time < right.time; });
        return annotations;
    }

    // Sample time for a clip whose logical clock runs 0..duration. A reversed clip is
    // sampled at duration - t, so the authored first frame plays last.
    [[nodiscard]] inline double clip_sample_seconds(bool reversed, double seconds, double duration) noexcept
    {
        if (!reversed) return seconds;
        return std::clamp(duration - seconds, 0.0, duration);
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

    [[nodiscard]] constexpr std::array<bool, 2> transition_handoff_hands(ActionKind kind,
        std::array<std::uint32_t, 2> const& previous, std::array<std::uint32_t, 2> const& current) noexcept
    {
        const auto& relevant = kind == ActionKind::e_unequip ? previous : current;
        return { relevant[0] && previous[0] != current[0], relevant[1] && previous[1] != current[1] };
    }

    template <class Legacy>
    [[nodiscard]] std::vector<std::string_view> transition_base_candidates(bool projection_base_only,
        std::string_view projected_base, Legacy&& legacy)
    {
        if (!projection_base_only) return std::forward<Legacy>(legacy)();
        if (projected_base.empty()) return {};
        return { projected_base };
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
