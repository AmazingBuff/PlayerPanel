//
// Created by AmazingBuff on 2026/10/9.
//

#pragma once

#include "animation/pose.h"
#include "animation/track_mapping.h"

#include "RE/H/hkQsTransform.h"
#include "RE/H/hkaAnimationBinding.h"
#include "RE/N/NiAVObject.h"
#include "RE/N/NiMatrix3.h"
#include "RE/N/NiQuaternion.h"
#include "RE/N/NiTransform.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <xmmintrin.h>

namespace RE
{
    class BShkbAnimationGraph;
    class TESObjectREFR;
    class hkaAnimation;
}

PLUGIN_NAMESPACE_BEGIN

// One pose sample as plain numbers: Havok stores its vectors as SSE quads with no element accessor,
// and keeping the conversion in plain floats is what lets it be unit-tested without a game.
struct PoseSample
{
    float position[3];
    float quaternion[4];  // x, y, z, w
    float scale;
};

[[nodiscard]] inline PoseSample read_pose(RE::hkQsTransform const& pose)
{
    alignas(16) float translation[4];
    alignas(16) float rotation[4];
    alignas(16) float scale[4];
    _mm_store_ps(translation, pose.translation.quad);
    _mm_store_ps(rotation, pose.rotation.vec.quad);
    _mm_store_ps(scale, pose.scale.quad);

    PoseSample sample{};
    sample.position[0] = translation[0];
    sample.position[1] = translation[1];
    sample.position[2] = translation[2];
    sample.quaternion[0] = rotation[0];
    sample.quaternion[1] = rotation[1];
    sample.quaternion[2] = rotation[2];
    sample.quaternion[3] = rotation[3];
    sample.scale = scale[0];
    return sample;
}

// The rotation a unit quaternion (x, y, z, w) describes, in the convention this codebase measured
// rather than assumed: A * B applies B first, so a rotation multiplies a column vector and
// entry[row][col] is that row and column.
[[nodiscard]] inline RE::NiMatrix3 ni_matrix_from_quaternion(float x, float y, float z, float w)
{
    const float xx = x * x;
    const float yy = y * y;
    const float zz = z * z;
    const float xy = x * y;
    const float xz = x * z;
    const float yz = y * z;
    const float xw = x * w;
    const float yw = y * w;
    const float zw = z * w;

    RE::NiMatrix3 matrix;
    matrix.entry[0][0] = 1.0f - 2.0f * (yy + zz);
    matrix.entry[0][1] = 2.0f * (xy - zw);
    matrix.entry[0][2] = 2.0f * (xz + yw);
    matrix.entry[1][0] = 2.0f * (xy + zw);
    matrix.entry[1][1] = 1.0f - 2.0f * (xx + zz);
    matrix.entry[1][2] = 2.0f * (yz - xw);
    matrix.entry[2][0] = 2.0f * (xz - yw);
    matrix.entry[2][1] = 2.0f * (yz + xw);
    matrix.entry[2][2] = 1.0f - 2.0f * (xx + yy);
    return matrix;
}

[[nodiscard]] inline RE::NiTransform ni_local_from_pose(PoseSample const& sample)
{
    RE::NiTransform local;
    local.rotate = ni_matrix_from_quaternion(sample.quaternion[0], sample.quaternion[1], sample.quaternion[2], sample.quaternion[3]);
    local.translate = RE::NiPoint3{ sample.position[0], sample.position[1], sample.position[2] };
    local.scale = sample.scale;
    return local;
}

// The binding retains its animation; node references belong to the current display graph.
struct ClipPlayback
{
    RE::hkaAnimation* animation;
    RE::hkRefPtr<RE::hkaAnimationBinding> binding_owner;
    std::string name;
    float duration;
    std::vector<std::uint16_t> tracks;  // animation track indices, never skeleton bone indices
    std::vector<RE::NiAVObject*> nodes;

    [[nodiscard]] bool valid() const { return animation != nullptr && !tracks.empty() && tracks.size() == nodes.size(); }
};

using PoseBuffer = std::unordered_map<std::string, RE::NiTransform>;
using PoseNodeIndex = std::unordered_map<std::string_view, RE::NiAVObject*>;

[[nodiscard]] inline RE::NiTransform blend_panel_pose(
    RE::NiTransform const& before, RE::NiTransform const& after, float weight)
{
    if (!std::isfinite(weight))
        weight = 0.0f;
    weight = std::clamp(weight, 0.0f, 1.0f);
    if (weight <= 0.0f)
        return before;
    if (weight >= 1.0f)
        return after;

    const RE::NiQuaternion first(before.rotate);
    const RE::NiQuaternion second(after.rotate);
    const PanelQuaternion blended = blend_panel_quaternion(
        { first.x, first.y, first.z, first.w }, { second.x, second.y, second.z, second.w }, weight);
    RE::NiTransform result;
    result.rotate = ni_matrix_from_quaternion(blended.x, blended.y, blended.z, blended.w);
    result.translate = before.translate + (after.translate - before.translate) * weight;
    result.scale = before.scale + (after.scale - before.scale) * weight;
    return result;
}

[[nodiscard]] PoseBuffer sample_animation_clip(ClipPlayback const& clip, float seconds, bool loop = true);
[[nodiscard]] PoseBuffer blend_pose_buffers(
    PoseBuffer const& before, PoseBuffer const& after, float weight);
[[nodiscard]] PoseNodeIndex index_pose_nodes(RE::NiAVObject& root);
std::size_t write_pose_buffer(PoseNodeIndex const& nodes, PoseBuffer const& pose);
std::size_t write_pose_buffer(RE::NiAVObject& root, PoseBuffer const& pose);
[[nodiscard]] std::size_t apply_idle(ClipPlayback const& clip, float seconds);

enum class BindingPlaybackStatus : std::uint8_t
{
    e_unavailable,
    e_ready
};
[[nodiscard]] BindingPlaybackStatus resolve_binding_playback(RE::BShkbAnimationGraph& graph, RE::NiAVObject& copy_root,
    RE::hkaAnimationBinding* binding, std::string const& name, ClipPlayback& out,
    std::string& mapping, std::string& coverage);

PLUGIN_NAMESPACE_END
