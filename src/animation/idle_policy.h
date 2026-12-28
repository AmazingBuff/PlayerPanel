#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cctype>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    enum class IdleContext
    {
        no_torch,
        torch_only,
        torch_with_one_handed,
        torch_with_staff,
        torch_with_unsupported_right
    };

    enum class IdleRightHand
    {
        empty,
        one_handed_weapon,
        staff,
        unsupported
    };

    enum class IdleFamily
    {
        none,
        mt_idle,
        tor_idle,
        one_handed_idle,
        staff_idle,
        torch_pose
    };

    enum class IdleLayerRole
    {
        body,
        left_arm
    };

    enum class PureTorchOutcome
    {
        none,
        tor_replacement,
        mt_replacement,
        base_tor,
        base_mt
    };

    enum class IdleArmTransition
    {
        same,
        appear,
        disappear,
        change
    };

    struct IdleLayerIdentity
    {
        IdleLayerRole role = IdleLayerRole::body;
        IdleFamily family = IdleFamily::none;
        std::uint16_t base_index = 0xFFFF;
        std::uint16_t index = 0xFFFF;
        std::uint64_t replacement_key = 0;
        std::uint64_t clip_key = 0;
        std::string path;

        [[nodiscard]] bool operator==(IdleLayerIdentity const& other) const noexcept
        {
            return role == other.role && family == other.family && base_index == other.base_index &&
                index == other.index && replacement_key == other.replacement_key && path == other.path;
        }

        [[nodiscard]] bool valid() const noexcept
        {
            return family != IdleFamily::none && index != 0xFFFF && !path.empty();
        }
    };

    struct IdleClockAdvance
    {
        double seconds = 0.0;
        bool crossed = false;
        std::uint32_t crossings = 0;
    };

    struct IdleBoundaryDebt
    {
        std::uint32_t body = 0;
        std::uint32_t arm = 0;

        [[nodiscard]] constexpr bool empty() const noexcept { return body == 0 && arm == 0; }
    };

    struct IdleTimeSignals
    {
        bool moving = false;
        bool attacking = false;
        bool blocking = false;
        bool casting = false;
        bool using_staff = false;
        bool shouting = false;
    };

    constexpr bool idle_time_resets(IdleTimeSignals const& signals) noexcept
    {
        return signals.moving || signals.attacking || signals.blocking || signals.casting ||
            signals.using_staff || signals.shouting;
    }

    enum class IdleStandingPoseStatus
    {
        ready,
        root_mismatch,
        pending,
        no_active
    };

    enum class IdleRecoveryAction
    {
        wait,
        reissue
    };

    class IdleTimingPolicy
    {
    public:
        void reset_phase() noexcept { m_first_sample = true; }

        [[nodiscard]] double sample(double elapsed) noexcept
        {
            if (!std::isfinite(elapsed) || elapsed <= 0.0)
                elapsed = 0.0;
            if (m_first_sample)
            {
                m_first_sample = false;
                return 0.0;
            }
            return std::clamp(elapsed, 0.0, 0.1);
        }

    private:
        bool m_first_sample = true;
    };

    enum class IdleAssetOrigin
    {
        base_table,
        active_base,
        oar_replacement
    };

    struct IdleAssetKey
    {
        IdleFamily family = IdleFamily::none;
        std::uint16_t index = 0xFFFF;
        std::string path;
        std::string project;
        std::string variant;
        std::string submod;
        std::string mod;

        bool operator==(IdleAssetKey const&) const = default;

        [[nodiscard]] bool valid() const noexcept
        {
            return family != IdleFamily::none && index != 0xFFFF && !path.empty();
        }
    };

    struct IdleSelectionIdentity
    {
        IdleContext context = IdleContext::no_torch;
        IdleAssetKey asset;

        bool operator==(IdleSelectionIdentity const&) const = default;

        [[nodiscard]] bool valid() const noexcept { return asset.valid(); }
    };

    struct IdleClipCandidate
    {
        std::uint64_t order = 0;
        IdleFamily family = IdleFamily::none;
        std::uint16_t index = 0xFFFF;
        std::string base_name;
        std::string actual_path;
        std::string project;
        std::string variant;
        std::string submod;
        std::string mod;
        bool replacement = false;
        bool looping = false;
        float local_time = 0.0f;
    };

    struct IdleFallbackAsset
    {
        IdleFamily family = IdleFamily::mt_idle;
        std::uint16_t index = 0xFFFF;
        std::string path;
        IdleAssetKey key;
    };

    enum class IdleRefreshDecision
    {
        keep,
        reload_keep_time,
        replace_reset_time
    };

    enum class IdleTimeoutAction
    {
        retry_fallback,
        reset
    };

    inline std::string normalized_path(std::string_view name)
    {
        std::string path(name);
        for (char& c : path)
            c = c == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return path;
    }

    enum class IdleMatch { none, fallback, exact };

    inline char const* idle_context_name(IdleContext context)
    {
        switch (context)
        {
        case IdleContext::no_torch: return "no-torch";
        case IdleContext::torch_only: return "torch-only";
        case IdleContext::torch_with_one_handed: return "torch-with-one-handed";
        case IdleContext::torch_with_staff: return "torch-with-staff";
        case IdleContext::torch_with_unsupported_right: return "torch-with-unsupported-right";
        }
        return "unknown";
    }

    inline char const* idle_right_hand_name(IdleRightHand right)
    {
        switch (right)
        {
        case IdleRightHand::empty: return "empty";
        case IdleRightHand::one_handed_weapon: return "one-handed";
        case IdleRightHand::staff: return "staff";
        case IdleRightHand::unsupported: return "unsupported";
        }
        return "unknown";
    }

    inline char const* idle_layer_role_name(IdleLayerRole role)
    {
        return role == IdleLayerRole::left_arm ? "left-arm" : "body";
    }

    inline char const* pure_torch_outcome_name(PureTorchOutcome outcome)
    {
        switch (outcome)
        {
        case PureTorchOutcome::tor_replacement: return "tor-replacement";
        case PureTorchOutcome::mt_replacement: return "mt-replacement";
        case PureTorchOutcome::base_tor: return "base-tor";
        case PureTorchOutcome::base_mt: return "base-mt";
        case PureTorchOutcome::none: return "none";
        }
        return "none";
    }

    inline char const* idle_arm_transition_name(IdleArmTransition transition)
    {
        switch (transition)
        {
        case IdleArmTransition::same: return "same";
        case IdleArmTransition::appear: return "appear";
        case IdleArmTransition::disappear: return "disappear";
        case IdleArmTransition::change: return "change";
        }
        return "same";
    }

    inline char const* idle_family_name(IdleFamily family)
    {
        switch (family)
        {
        case IdleFamily::mt_idle: return "MT_Idle";
        case IdleFamily::tor_idle: return "TOR_Idle";
        case IdleFamily::one_handed_idle: return "1HM_Idle";
        case IdleFamily::staff_idle: return "Staff_Idle";
        case IdleFamily::torch_pose: return "Tor_1HMPose";
        case IdleFamily::none: return "none";
        }
        return "none";
    }

    inline char const* idle_origin_name(IdleAssetOrigin origin)
    {
        switch (origin)
        {
        case IdleAssetOrigin::base_table: return "base-table";
        case IdleAssetOrigin::active_base: return "active-base";
        case IdleAssetOrigin::oar_replacement: return "oar-replacement";
        }
        return "unknown";
    }

    inline constexpr IdleRightHand classify_idle_right_hand(bool occupied, bool weapon, std::uint32_t weapon_type)
    {
        if (!occupied) return IdleRightHand::empty;
        if (!weapon) return IdleRightHand::unsupported;
        switch (weapon_type)
        {
        case 1:
        case 2:
        case 3:
        case 4: return IdleRightHand::one_handed_weapon;
        case 8: return IdleRightHand::staff;
        default: return IdleRightHand::unsupported;
        }
    }

    inline constexpr IdleContext classify_idle_context(bool left_torch, IdleRightHand right)
    {
        if (!left_torch) return IdleContext::no_torch;
        switch (right)
        {
        case IdleRightHand::empty: return IdleContext::torch_only;
        case IdleRightHand::one_handed_weapon: return IdleContext::torch_with_one_handed;
        case IdleRightHand::staff: return IdleContext::torch_with_staff;
        case IdleRightHand::unsupported: return IdleContext::torch_with_unsupported_right;
        }
        return IdleContext::torch_with_unsupported_right;
    }

    inline IdleFamily idle_family_for_context(IdleContext context)
    {
        return context == IdleContext::torch_only ? IdleFamily::tor_idle : IdleFamily::mt_idle;
    }

    [[nodiscard]] inline bool idle_context_has_torch(IdleContext context)
    {
        return context != IdleContext::no_torch;
    }

    [[nodiscard]] inline bool idle_context_has_left_arm(IdleContext context)
    {
        return context == IdleContext::torch_with_one_handed || context == IdleContext::torch_with_staff;
    }

    [[nodiscard]] inline std::span<std::string_view const> idle_body_bases(IdleContext context)
    {
        static constexpr std::array<std::string_view, 1> s_mt{ "Animations\\MT_Idle.hkx" };
        static constexpr std::array<std::string_view, 1> s_tor{ "Animations\\TOR_Idle.hkx" };
        static constexpr std::array<std::string_view, 1> s_one_handed{ "Animations\\1hm_idle.hkx" };
        static constexpr std::array<std::string_view, 3> s_staff{
            "Animations\\StaffRight_Idle.hkx", "Animations\\Staff_Idle.hkx", "Animations\\StaffLeft_Idle.hkx"
        };
        switch (context)
        {
        case IdleContext::torch_only: return s_tor;
        case IdleContext::torch_with_one_handed: return s_one_handed;
        case IdleContext::torch_with_staff: return s_staff;
        case IdleContext::no_torch:
        case IdleContext::torch_with_unsupported_right: return s_mt;
        }
        return s_mt;
    }

    [[nodiscard]] inline std::span<std::string_view const> idle_arm_bases(IdleContext context)
    {
        static constexpr std::array<std::string_view, 0> s_none{};
        static constexpr std::array<std::string_view, 1> s_one_handed{ "Animations\\Tor_1HMPose.hkx" };
        static constexpr std::array<std::string_view, 1> s_staff{ "Animations\\TOR_Idle.hkx" };
        if (context == IdleContext::torch_with_one_handed) return s_one_handed;
        if (context == IdleContext::torch_with_staff) return s_staff;
        return s_none;
    }

    inline constexpr PureTorchOutcome choose_pure_torch_outcome(bool tor_replacement_usable, bool tor_base_available,
        bool mt_replacement_usable, bool mt_base_available)
    {
        if (tor_replacement_usable) return PureTorchOutcome::tor_replacement;
        if (mt_replacement_usable) return PureTorchOutcome::mt_replacement;
        if (tor_base_available) return PureTorchOutcome::base_tor;
        if (mt_base_available) return PureTorchOutcome::base_mt;
        return PureTorchOutcome::none;
    }

    inline constexpr IdleFamily idle_body_family_for_context(IdleContext context)
    {
        switch (context)
        {
        case IdleContext::torch_only: return IdleFamily::tor_idle;
        case IdleContext::torch_with_one_handed: return IdleFamily::one_handed_idle;
        case IdleContext::torch_with_staff: return IdleFamily::staff_idle;
        case IdleContext::no_torch:
        case IdleContext::torch_with_unsupported_right: return IdleFamily::mt_idle;
        }
        return IdleFamily::mt_idle;
    }

    inline constexpr IdleFamily idle_arm_family_for_context(IdleContext context)
    {
        if (context == IdleContext::torch_with_one_handed) return IdleFamily::torch_pose;
        if (context == IdleContext::torch_with_staff) return IdleFamily::tor_idle;
        return IdleFamily::none;
    }

    [[nodiscard]] inline IdleLayerIdentity make_idle_layer_identity(IdleLayerRole role, IdleFamily family,
        std::uint16_t base_index, std::uint16_t index, std::uint64_t replacement_key, std::uint64_t clip_key,
        std::string_view path)
    {
        return { role, family, base_index, index, replacement_key, clip_key, normalized_path(path) };
    }

    inline IdleClockAdvance advance_idle_clock(double seconds, double delta, double duration)
    {
        if (!std::isfinite(seconds) || !std::isfinite(delta) || !std::isfinite(duration))
            return {};
        const double length = std::max(0.05, duration);
        const double elapsed = std::clamp(delta, 0.0, 0.1);
        const double total = std::max(0.0, seconds) + elapsed;
        if (total < length)
            return { total, false, 0 };
        const double wraps = std::floor(total / length);
        return { std::fmod(total, length), true,
            wraps > static_cast<double>(UINT32_MAX) ? UINT32_MAX : static_cast<std::uint32_t>(wraps) };
    }

    constexpr std::uint32_t add_idle_boundary_count(std::uint32_t current, std::uint32_t added) noexcept
    {
        if (added > std::numeric_limits<std::uint32_t>::max() - current)
            return std::numeric_limits<std::uint32_t>::max();
        return current + added;
    }

    constexpr IdleBoundaryDebt merge_idle_boundaries(IdleBoundaryDebt first, IdleBoundaryDebt second) noexcept
    {
        return { add_idle_boundary_count(first.body, second.body),
            add_idle_boundary_count(first.arm, second.arm) };
    }

    constexpr IdleBoundaryDebt take_next_idle_boundary_batch(IdleBoundaryDebt& debt) noexcept
    {
        const IdleBoundaryDebt batch{ debt.body > 0 ? 1u : 0u, debt.arm > 0 ? 1u : 0u };
        if (debt.body > 0)
            --debt.body;
        if (debt.arm > 0)
            --debt.arm;
        return batch;
    }

    constexpr IdleBoundaryDebt retain_idle_boundaries_after_handover(IdleBoundaryDebt debt,
        bool same_context, bool previous_arm, bool next_arm) noexcept
    {
        if (!same_context)
            return {};
        return { debt.body, previous_arm && next_arm ? debt.arm : 0u };
    }

    constexpr IdleBoundaryDebt discard_replaced_pending_boundaries(IdleBoundaryDebt debt,
        bool pending_replaced) noexcept
    {
        return pending_replaced ? IdleBoundaryDebt{} : debt;
    }

    constexpr IdleStandingPoseStatus standing_pose_status(bool root_matches, bool pending, bool active_ready) noexcept
    {
        if (!root_matches)
            return IdleStandingPoseStatus::root_mismatch;
        if (pending)
            return IdleStandingPoseStatus::pending;
        return active_ready ? IdleStandingPoseStatus::ready : IdleStandingPoseStatus::no_active;
    }

    constexpr double Standing_Pose_Sample_Seconds = 0.0;

    constexpr IdleRecoveryAction decide_idle_recovery(bool recovery_pending, bool source_available,
        bool current_behavior_available, bool request_valid, bool retry_due) noexcept
    {
        if (!recovery_pending || !source_available || !current_behavior_available || !request_valid || !retry_due)
            return IdleRecoveryAction::wait;
        return IdleRecoveryAction::reissue;
    }

    constexpr bool idle_handover_requires_recalibration(bool had_previous_active, bool context_changed,
        bool body_identity_changed, bool fallback_occurred) noexcept
    {
        return fallback_occurred || (had_previous_active && (context_changed || body_identity_changed));
    }

    inline double reset_idle_time_for_reference(double current, bool had_previous_reference,
        bool same_reference) noexcept
    {
        if (!std::isfinite(current) || current < 0.0)
            current = 0.0;
        return had_previous_reference && !same_reference ? 0.0 : current;
    }

    inline constexpr std::string_view Panel_Session_Idle_Clock = "panel-session";

    // The detached panel renders while the UI is paused, so it advances on panel frames.
    // This is explicitly panel-session IdleTime, not OAR's world-clock timer.
    inline double advance_panel_session_idle_seconds(double current, double delta,
        IdleTimeSignals const& signals) noexcept
    {
        if (!std::isfinite(current) || current < 0.0)
            current = 0.0;
        if (idle_time_resets(signals))
            return 0.0;
        if (!std::isfinite(delta) || delta <= 0.0)
            return current;
        return current + std::clamp(delta, 0.0, 0.1);
    }

    inline float idle_preview_seconds(double seconds) noexcept
    {
        if (!std::isfinite(seconds) || seconds <= 0.0)
            return 0.0f;
        return static_cast<float>(std::min(seconds, static_cast<double>(std::numeric_limits<float>::max())));
    }

    inline IdleArmTransition classify_arm_transition(bool previous_has_arm, bool next_has_arm,
        bool same_identity)
    {
        if (!previous_has_arm || !next_has_arm)
            return previous_has_arm == next_has_arm ? IdleArmTransition::same :
                (next_has_arm ? IdleArmTransition::appear : IdleArmTransition::disappear);
        return same_identity ? IdleArmTransition::same : IdleArmTransition::change;
    }

    inline float handover_blend_weight(double elapsed, double duration = 0.3)
    {
        if (!std::isfinite(elapsed) || !std::isfinite(duration) || duration <= 0.0)
            return 1.0f;
        return static_cast<float>(std::clamp(elapsed / duration, 0.0, 1.0));
    }

    inline std::string_view idle_base_name(IdleFamily family)
    {
        if (family == IdleFamily::tor_idle) return "tor_idle.hkx";
        return family == IdleFamily::mt_idle ? "mt_idle.hkx" : std::string_view{};
    }

    inline IdleMatch idle_match(std::string_view name, IdleFamily family = IdleFamily::mt_idle)
    {
        if (name.empty() || name.size() >= 1024) return IdleMatch::none;
        const auto path = normalized_path(name);
        if (path.contains("openanimationreplacer") || path.contains("dynamicanimationreplacer"))
            return IdleMatch::none;
        const std::string_view base_name = idle_base_name(family);
        if (base_name.empty()) return IdleMatch::none;
        const std::string exact = "animations\\" + std::string(base_name);
        if (path == exact) return IdleMatch::exact;
        const std::string male = "animations\\male\\" + std::string(base_name);
        const std::string female = "animations\\female\\" + std::string(base_name);
        for (std::string_view base : { std::string_view{ exact }, std::string_view{ male }, std::string_view{ female } })
            if (path == base || (path.ends_with(base) && path[path.size() - base.size() - 1] == '\\'))
                return IdleMatch::fallback;
        return IdleMatch::none;
    }

    inline std::string select_idle_actual_path(std::string_view info_path, std::string_view bound_path,
        std::string_view base_name)
    {
        if (!info_path.empty()) return std::string(info_path);
        if (!bound_path.empty()) return std::string(bound_path);
        return std::string(base_name);
    }

    inline bool better_idle_candidate(IdleClipCandidate const& candidate, IdleClipCandidate const& current)
    {
        if (candidate.looping != current.looping) return candidate.looping;
        if (candidate.replacement != current.replacement) return candidate.replacement;
        const float candidate_time = std::isfinite(candidate.local_time) ? candidate.local_time : 0.0f;
        const float current_time = std::isfinite(current.local_time) ? current.local_time : 0.0f;
        if (candidate_time != current_time) return candidate_time > current_time;
        return candidate.order < current.order;
    }

    inline IdleAssetKey idle_asset_key(IdleFamily family, std::uint16_t index, std::string_view path,
        std::string_view project = {}, std::string_view variant = {}, std::string_view submod = {}, std::string_view mod = {})
    {
        return {
            .family = family,
            .index = index,
            .path = normalized_path(path),
            .project = std::string(project),
            .variant = std::string(variant),
            .submod = std::string(submod),
            .mod = std::string(mod),
        };
    }

    inline IdleAssetKey idle_asset_key(IdleClipCandidate const& candidate)
    {
        return idle_asset_key(candidate.family, candidate.index, candidate.actual_path,
            candidate.project, candidate.variant, candidate.submod, candidate.mod);
    }

    inline bool append_idle_fallback(std::vector<IdleFallbackAsset>& fallbacks, IdleFamily family,
        std::uint16_t index, std::string_view path, IdleAssetKey const& primary)
    {
        IdleAssetKey key = idle_asset_key(family, index, path);
        if (!key.valid() || key == primary ||
            std::ranges::any_of(fallbacks, [&](IdleFallbackAsset const& fallback)
            {
                return fallback.key == key;
            }))
            return false;
        fallbacks.push_back({ family, index, std::string(path), std::move(key) });
        return true;
    }

    constexpr IdleTimeoutAction decide_idle_timeout(bool has_fallback)
    {
        return has_fallback ? IdleTimeoutAction::retry_fallback : IdleTimeoutAction::reset;
    }

    inline bool take_next_idle_fallback(std::vector<IdleFallbackAsset>& fallbacks, IdleFallbackAsset& next)
    {
        if (fallbacks.empty()) return false;
        next = std::move(fallbacks.front());
        fallbacks.erase(fallbacks.begin());
        return true;
    }

    constexpr bool same_idle_selection(IdleSelectionIdentity const& first, IdleSelectionIdentity const& second)
    {
        return first == second;
    }

    inline bool idle_selection_matches(IdleSelectionIdentity const& expected, IdleSelectionIdentity const& current,
        std::span<IdleFallbackAsset const> fallbacks)
    {
        if (expected.context != current.context) return false;
        if (expected.asset == current.asset) return true;
        return std::ranges::any_of(fallbacks, [&](IdleFallbackAsset const& fallback)
        {
            return fallback.key == current.asset;
        });
    }

    constexpr IdleRefreshDecision decide_idle_refresh(bool graph_changed, bool have_previous,
        IdleSelectionIdentity const& previous, IdleSelectionIdentity const& current)
    {
        if (!have_previous || !same_idle_selection(previous, current))
            return IdleRefreshDecision::replace_reset_time;
        return graph_changed ? IdleRefreshDecision::reload_keep_time : IdleRefreshDecision::keep;
    }

    constexpr bool keep_idle(bool requested, std::uint64_t bound, std::uint64_t current)
    {
        return requested && bound == current;
    }
}
PLUGIN_NAMESPACE_END
