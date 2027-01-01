#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace expression
{
    using Point = std::array<float, 3>;

    struct Weights
    {
        float left = 0;
        float right = 0;

        [[nodiscard]] bool valid() const noexcept
        {
            return left >= 0 && left <= 1 && right >= 0 && right <= 1;
        }
    };

    // One test blink in seconds. Absolute time keeps evaluation independent of frame rate.
    [[nodiscard]] inline float blink_weight(double seconds) noexcept
    {
        if (!(seconds > 0 && seconds < 0.200)) return 0;
        if (seconds >= 0.070 && seconds <= 0.090) return 1;
        const double t = seconds < 0.070 ? seconds / 0.070 : (0.200 - seconds) / 0.110;
        return static_cast<float>(t * t * (3 - 2 * t));
    }

    struct Channel
    {
        std::string name;
        float change;  // target minus captured weight
        std::vector<Point> deltas;
    };

    struct Blink
    {
        std::vector<Point> left;
        std::vector<Point> right;
        std::vector<Channel> channels;

        // The capture already includes the original eyelid displacement.
        // Never feed the previous output back as the capture.
        [[nodiscard]] std::optional<std::vector<Point>> sample(std::span<const Point> capture,
            Weights original, Weights target) const
        {
            if (!original.valid() || !target.valid() || capture.empty() ||
                capture.size() != left.size() || capture.size() != right.size()) return std::nullopt;
            for (const auto& channel : channels)
                if (channel.deltas.size() != capture.size() || !std::isfinite(channel.change) ||
                    std::abs(channel.change) > 1) return std::nullopt;
            std::vector<Point> result(capture.begin(), capture.end());
            for (std::size_t i = 0; i < capture.size(); ++i)
                for (std::size_t axis = 0; axis < 3; ++axis)
                {
                    result[i][axis] += (target.left - original.left) * left[i][axis] +
                        (target.right - original.right) * right[i][axis];
                    for (const auto& channel : channels)
                        result[i][axis] += channel.change * channel.deltas[i][axis];
                    if (!std::isfinite(result[i][axis])) return std::nullopt;
                }
            return result;
        }
    };

    // Restricted to the dense, triangulated FRTRI003 expression files tested here.
    // Identity and vertex order of a live mesh must be verified by the caller.
    [[nodiscard]] inline std::optional<Blink> read_blink(std::span<const std::uint8_t> bytes,
        std::span<const std::string_view> extra_names = {})
    {
        const auto take = [&](std::size_t count) {
            if (count > bytes.size()) return std::span<const std::uint8_t>{};
            const auto part = bytes.first(count);
            bytes = bytes.subspan(count);
            return part;
        };
        const auto header = take(64);
        if (header.empty() || std::memcmp(header.data(), "FRTRI003", 8)) return std::nullopt;
        std::array<std::uint32_t, 10> fields{};
        std::memcpy(fields.data(), header.data() + 8, sizeof(fields));
        const auto [vertices, triangles, quads, labels, surfaces, uvs, flags, morphs, statics, extra] = fields;
        if (!vertices || vertices > 1'000'000 || !triangles || quads || labels || surfaces ||
            flags != 1 || morphs < 2 || morphs > 4096 || statics || extra) return std::nullopt;

        const auto faces = 12ull * triangles;
        const auto uv_bytes = uvs ? 8ull * uvs + faces : 8ull * vertices;
        if (take(12ull * vertices + faces + uv_bytes).empty()) return std::nullopt;
        Blink result;
        for (const auto name : extra_names)
        {
            if (name.empty() || name == "BlinkLeft" || name == "BlinkRight" ||
                std::ranges::any_of(result.channels, [name](const Channel& c) { return c.name == name; }))
                return std::nullopt;
            result.channels.push_back({ std::string(name), 0, {} });
        }
        for (std::uint32_t i = 0; i < morphs; ++i)
        {
            const auto length = take(4);
            if (length.empty()) return std::nullopt;
            std::uint32_t size;
            std::memcpy(&size, length.data(), 4);
            if (!size || size > 1024) return std::nullopt;
            const auto label = take(size);
            const auto scale_bytes = take(4);
            const auto packed = take(6ull * vertices);
            if (label.empty() || scale_bytes.empty() || packed.empty()) return std::nullopt;
            std::string_view name(reinterpret_cast<const char*>(label.data()), label.size());
            if (name.back() == '\0') name.remove_suffix(1);
            auto* selected = name == "BlinkLeft" ? &result.left : name == "BlinkRight" ? &result.right : nullptr;
            for (auto& channel : result.channels)
                if (name == channel.name) selected = &channel.deltas;
            if (!selected) continue;
            auto& channel = *selected;
            if (!channel.empty()) return std::nullopt;
            float scale;
            std::memcpy(&scale, scale_bytes.data(), 4);
            if (!std::isfinite(scale)) return std::nullopt;
            channel.resize(vertices);
            for (std::size_t j = 0; j < vertices; ++j)
                for (std::size_t axis = 0; axis < 3; ++axis)
                {
                    std::int16_t value;
                    std::memcpy(&value, packed.data() + 6 * j + 2 * axis, 2);
                    channel[j][axis] = scale * value;
                    if (!std::isfinite(channel[j][axis])) return std::nullopt;
                }
        }
        if (!bytes.empty() || result.left.empty() || result.right.empty()) return std::nullopt;
        for (const auto& channel : result.channels)
            if (channel.deltas.empty()) return std::nullopt;
        return result;
    }
}
PLUGIN_NAMESPACE_END
