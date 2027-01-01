#pragma once

#include "blink.h"
#include <random>

PLUGIN_NAMESPACE_BEGIN
namespace expression
{
    // Signed gaze: positive means look right / up. Only one direction per axis is active.
    struct FacePose
    {
        Weights lids{};
        float horizontal = 0;
        float vertical = 0;
        float smile = 0;

        [[nodiscard]] bool valid() const noexcept
        {
            return lids.valid() && std::abs(horizontal) <= 1 && std::abs(vertical) <= 1 &&
                smile >= 0 && smile <= 1;
        }

        [[nodiscard]] float weight(std::string_view name) const noexcept
        {
            if (name == "LookLeft") return std::max(-horizontal, 0.0f);
            if (name == "LookRight") return std::max(horizontal, 0.0f);
            if (name == "LookDown") return std::max(-vertical, 0.0f);
            if (name == "LookUp") return std::max(vertical, 0.0f);
            if (name == "MoodHappy") return smile;
            return 0;
        }
    };

    class Timeline
    {
    public:
        explicit Timeline(std::uint32_t seed) : m_seed(seed) {}

        // Use elapsed visible panel time, independent of the looping body clip.
        // A display session keeps its seed and elapsed time across mesh replacements.
        [[nodiscard]] FacePose at(double seconds) const noexcept
        {
            if (!(seconds > 0) || !std::isfinite(seconds)) return {};
            const auto blink = window(seconds, 4.0, 1);
            const float closed = blink_weight(blink.phase - (0.65 + 2.7 * blink.random[0]));

            const auto gaze = window(seconds, 2.0, 2);
            const auto prior = window(seconds - 2.0, 2.0, 2);
            const float shift = smooth((gaze.phase - 0.25 - gaze.random[0]) / 0.18);
            const auto direction = [](const Window& w, std::size_t axis) {
                // Occasional return to center, with both axes moving together.
                return w.random[3] < 0.25f ? 0.0f : 2 * w.random[axis] - 1;
            };
            const auto look = [&](std::size_t axis) {
                return std::lerp(direction(prior, axis), direction(gaze, axis), shift);
            };

            const auto mood = window(seconds, 9.0, 3);
            const double t = mood.phase - (1.0 + 2.0 * mood.random[0]);
            const float smile = (0.10f + 0.12f * mood.random[1]) * smooth(t / 1.4) *
                smooth((5.0 - t) / 1.8);
            return { { closed, closed }, 0.23f * look(1), 0.13f * look(2), smile };
        }

    private:
        struct Window
        {
            double phase{};
            std::array<float, 4> random{};
        };

        [[nodiscard]] static float smooth(double t) noexcept
        {
            t = std::clamp(t, 0.0, 1.0);
            return static_cast<float>(t * t * (3 - 2 * t));
        }

        // Key each interval independently so repeated draws and skipped frames
        // do not advance an RNG or change later events.
        [[nodiscard]] Window window(double seconds, double period, std::uint32_t track) const noexcept
        {
            if (seconds < 0) return {};
            const auto index = static_cast<std::uint32_t>(std::fmod(std::floor(seconds / period), 4294967296.0));
            std::mt19937 rng(m_seed + index * 2654435761u + track * 2246822519u);
            Window result{ std::fmod(seconds, period), {} };
            for (float& value : result.random)
                value = static_cast<float>(rng()) / static_cast<float>(rng.max());
            return result;
        }

        std::uint32_t m_seed;
    };

    // Each part has its own decoded channels, but receives the same target pose.
    // Subtract the captured weights only where their values are known.
    [[nodiscard]] inline std::optional<std::vector<Point>> sample_face(Blink& part,
        std::span<const Point> vertices, const FacePose& original, const FacePose& target)
    {
        if (!original.valid() || !target.valid()) return std::nullopt;
        for (auto& channel : part.channels)
            channel.change = target.weight(channel.name) - original.weight(channel.name);
        return part.sample(vertices, original.lids, target.lids);
    }
}
PLUGIN_NAMESPACE_END
