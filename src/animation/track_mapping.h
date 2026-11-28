//
// Created by AmazingBuff on 2026/11/27.
//
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

PLUGIN_NAMESPACE_BEGIN

struct AnimationTrackBinding
{
    std::uint16_t track;
    std::uint16_t bone;
};

// hkaSplineCompressedAnimation per-track component flags (one 4-byte mask per track per block;
// validated offline in docs/diagnostics/equip-track-overflow-20261126 §五之二). Each component
// packs three axis bits: 0x10 << i marks a dynamic axis, 0x01 << i a static constant. A zero
// byte means the component carries only the format default (identity rotation / zero
// translation / unit scale).
struct TrackComponentMask
{
    std::uint8_t position;
    std::uint8_t rotation;
    std::uint8_t scale;
};

[[nodiscard]] constexpr bool carries_transform(TrackComponentMask const& mask)
{
    return (mask.position | mask.rotation) != 0;
}

[[nodiscard]] constexpr bool has_unmapped_track_overflow(
    std::span<std::int16_t const> table, std::size_t track_count, std::size_t bone_count)
{
    return table.empty() && track_count > bone_count;
}

// Resolves the identity mapping for an empty-table animation whose track count exceeds the
// skeleton bone count. The Gunslicer packs expand per-component scale into extra tracks appended
// after the transform prefix (rotation stops at track 96 in the measured assets), so the raw
// min(track, bone) truncation wrote scale-section data as bones 97+ and threw wrong matrices at
// the attachment nodes. Keep only the leading transform tracks, skip the scale-only tail, and
// refuse any unknown layout: a transform track past the bone count, a transform track after the
// first skipped one, or an all-scale file all return nullopt so the caller keeps the
// unmapped-track-overflow fallback.
[[nodiscard]] inline std::optional<std::vector<AnimationTrackBinding>> resolve_unmapped_overflow_tracks(
    std::span<TrackComponentMask const> masks, std::size_t bone_count)
{
    std::size_t prefix = 0;
    while (prefix < masks.size() && carries_transform(masks[prefix]))
        ++prefix;
    if (prefix == 0 || prefix > bone_count)
        return std::nullopt;
    for (std::size_t track = prefix; track < masks.size(); ++track)
        if (carries_transform(masks[track]))
            return std::nullopt;
    std::vector<AnimationTrackBinding> bindings;
    bindings.reserve(prefix);
    for (std::size_t track = 0; track < prefix; ++track)
        bindings.push_back({ static_cast<std::uint16_t>(track), static_cast<std::uint16_t>(track) });
    return bindings;
}

[[nodiscard]] inline std::vector<AnimationTrackBinding> resolve_animation_tracks(
    std::span<std::int16_t const> table, std::size_t track_count, std::size_t bone_count)
{
    if (has_unmapped_track_overflow(table, track_count, bone_count))
        return {};

    const std::size_t count = table.empty() ? track_count : std::min(track_count, table.size());
    std::vector<AnimationTrackBinding> bindings;
    bindings.reserve(count);
    for (std::size_t track = 0; track < count; ++track)
    {
        const std::int32_t bone = table.empty() ? static_cast<std::int32_t>(track) : table[track];
        if (bone < 0 || static_cast<std::size_t>(bone) >= bone_count)
            continue;
        bindings.push_back({ static_cast<std::uint16_t>(track), static_cast<std::uint16_t>(bone) });
    }
    return bindings;
}

PLUGIN_NAMESPACE_END
