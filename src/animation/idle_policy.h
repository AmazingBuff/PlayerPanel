#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cctype>
#include <limits>
#include <string>
#include <string_view>

PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    enum class IdleFamily { mt_idle, tor_idle };

    constexpr IdleFamily idle_family(bool left_torch) noexcept
    {
        return left_torch ? IdleFamily::tor_idle : IdleFamily::mt_idle;
    }

    constexpr std::string_view idle_base(IdleFamily family) noexcept
    {
        return family == IdleFamily::tor_idle ? "Animations\\TOR_Idle.hkx" : "Animations\\MT_Idle.hkx";
    }

    struct IdleClockAdvance
    {
        double seconds = 0.0;
        bool crossed = false;
        std::uint32_t crossings = 0;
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

    inline std::string normalized_path(std::string_view name)
    {
        std::string path(name);
        for (char& c : path)
            c = c == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return path;
    }

    template <class Selection>
    [[nodiscard]] bool same_idle(IdleFamily a, const Selection& current, IdleFamily b, const Selection& next)
    {
        return a == b && current.base_index == next.base_index && current.index == next.index &&
            current.replacement_key == next.replacement_key &&
            normalized_path(current.name) == normalized_path(next.name);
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

    // Count loops of the visible target while a replacement loads. Loops of a
    // superseded torch state must never advance the new state's OAR variants.
    constexpr std::uint32_t pending_loops(IdleFamily playing, IdleFamily requested,
        std::uint32_t deferred, std::uint32_t crossed) noexcept
    {
        return playing == requested ? add_idle_boundary_count(deferred, crossed) : 0;
    }

    // Stop when asynchronous loading starts. The next frame resumes with the
    // remaining count only if the same torch state is still requested.
    template <class Query>
    void consume_idle_loops(std::uint32_t& deferred, Query&& query)
    {
        while (deferred)
        {
            --deferred;
            if (!query()) break;
        }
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

    inline float handover_blend_weight(double elapsed, double duration = 0.3)
    {
        if (!std::isfinite(elapsed) || !std::isfinite(duration) || duration <= 0.0)
            return 1.0f;
        return static_cast<float>(std::clamp(elapsed / duration, 0.0, 1.0));
    }

    constexpr bool keep_idle(bool requested, std::uint64_t bound, std::uint64_t current)
    {
        return requested && bound == current;
    }
}
PLUGIN_NAMESPACE_END
