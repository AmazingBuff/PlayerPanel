#pragma once

#include "animation/oar/comparison.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>
#include <unordered_map>

PLUGIN_NAMESPACE_BEGIN
namespace oar
{
    struct PreviewState
    {
        bool weapon_drawn = false;
        std::optional<float> idle_seconds;
        std::unordered_map<std::string, float> graph_variables;
    };

    [[nodiscard]] inline std::optional<float> preview_idle_time(PreviewState const& state) noexcept
    {
        if (!state.idle_seconds) return std::nullopt;
        const float seconds = *state.idle_seconds;
        if (!std::isfinite(seconds) || seconds < 0.0f) return std::nullopt;
        return seconds;
    }

    inline bool set_preview_idle_seconds(PreviewState& state, float seconds) noexcept
    {
        if (!std::isfinite(seconds) || seconds < 0.0f)
        {
            state.idle_seconds.reset();
            return false;
        }
        state.idle_seconds = seconds;
        return true;
    }

    inline void clear_preview_idle_seconds(PreviewState& state) noexcept
    {
        state.idle_seconds.reset();
    }

    inline void reset_preview_idle_seconds(PreviewState& state) noexcept
    {
        state.idle_seconds = 0.0f;
    }

    [[nodiscard]] inline std::optional<bool> compare_preview_idle_time(PreviewState const& state,
        float threshold, Conditions::ComparisonOperator comparison) noexcept
    {
        const std::optional<float> seconds = preview_idle_time(state);
        if (!seconds || !std::isfinite(threshold)) return std::nullopt;
        switch (comparison)
        {
        case Conditions::ComparisonOperator::kEqual: return *seconds == threshold;
        case Conditions::ComparisonOperator::kNotEqual: return *seconds != threshold;
        case Conditions::ComparisonOperator::kGreater: return *seconds > threshold;
        case Conditions::ComparisonOperator::kGreaterEqual: return *seconds >= threshold;
        case Conditions::ComparisonOperator::kLess: return *seconds < threshold;
        case Conditions::ComparisonOperator::kLessEqual: return *seconds <= threshold;
        default: return std::nullopt;
        }
    }

    [[nodiscard]] inline std::optional<bool> standing_predicate(std::string_view name, PreviewState const& state)
    {
        if (name == "IsWeaponDrawn") return state.weapon_drawn;
        constexpr std::string_view inactive[] = {
            "IsAttacking", "IsRunning", "IsSneaking", "IsSprinting", "IsInAir", "IsInCombat",
            "IsBlocking", "IsOnMount", "IsRiding", "IsRidingHasKeyword", "IsBeingRidden",
            "IsBeingRiddenBy", "IsSwimming", "IsStaggered", "IsTalking", "IsGreetingPlayer",
            "IsInScene", "IsInSpecifiedScene", "IsDoingFavor", "IsOnStairs", "MOUNT"
        };
        if (std::ranges::find(inactive, name) != std::end(inactive)) return false;
        return std::nullopt;
    }

    [[nodiscard]] inline bool standing_movement_direction(float requested)
    {
        return requested == 0.0f;
    }

    [[nodiscard]] inline std::optional<float> standing_value(std::string_view name)
    {
        constexpr std::string_view zero[] = {
            "CurrentMovementSpeed", "SubmergeLevel", "SitSleepState", "AttackState"
        };
        if (std::ranges::find(zero, name) != std::end(zero)) return 0.0f;
        return std::nullopt;
    }

    [[nodiscard]] inline bool forwards_source(std::string_view name)
    {
        constexpr std::string_view names[] = {
            "OR", "AND", "XOR", "PRESET", "TARGET", "PLAYER",
            "IsForm", "IsActorBase", "IsRace", "IsFemale", "IsChild", "IsUnique", "IsClass",
            "IsVoiceType", "IsPlayerTeammate", "IsInFaction", "FactionRank", "HasKeyword",
            "HasPerk", "HasSpell", "HasMagicEffect", "HasMagicEffectWithKeyword",
            "IsEquipped", "IsEquippedType", "IsEquippedHasKeyword", "IsEquippedPower",
            "IsEquippedShout", "IsWorn", "IsWornHasKeyword", "IsWornInSlot", "IsWornInSlotHasKeyword",
            "IsEquippedHasEnchantment", "IsEquippedHasEnchantmentWithKeyword", "HasBoundWeaponEquipped",
            "Level", "CompareValues", "Scale", "Height", "Weight", "InventoryCount", "InventoryWeight",
            "CurrentWeather", "CurrentWeatherHasFlag", "CurrentGameTime", "IsInInterior", "IsInLocation",
            "IsParentCell", "IsWorldSpace", "IsMenuOpen", "IsReplacerEnabled",
            "WindAngleDifference", "LocationHasKeyword", "LocationCleared"
        };
        return std::ranges::find(names, name) != std::end(names);
    }

    [[nodiscard]] inline bool finish_predicate(bool value, bool disabled, bool negated)
    {
        return disabled || (negated ? !value : value);
    }
}
PLUGIN_NAMESPACE_END
