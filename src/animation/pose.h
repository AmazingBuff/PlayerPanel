//
// Created by AmazingBuff on 2026/10/16.
//

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

PLUGIN_NAMESPACE_BEGIN

enum class BoneMask : std::uint8_t
{
    e_full_body,
    e_left_hand,
    e_right_hand,
    e_left_arm
};

[[nodiscard]] inline bool bone_allowed(BoneMask mask, std::string_view name)
{
    if (mask == BoneMask::e_full_body)
        return true;
    const std::string_view side = mask == BoneMask::e_left_hand || mask == BoneMask::e_left_arm ? "NPC L " : "NPC R ";
    return name.starts_with(side) &&
        (name.find("Finger") != std::string_view::npos || name.find("Hand") != std::string_view::npos ||
            (mask == BoneMask::e_left_arm &&
                (name.find("Clavicle") != std::string_view::npos || name.find("UpperArm") != std::string_view::npos ||
                    name.find("Forearm") != std::string_view::npos)));
}

template <class T, class Contributor>
void compose_contributor(std::unordered_map<std::string, T>& pose,
    Contributor const& contributor, BoneMask mask)
{
    for (auto const& [name, value] : contributor)
        if (bone_allowed(mask, name))
            pose.insert_or_assign(name, value);
}

template <class T, class Blend>
[[nodiscard]] std::unordered_map<std::string, T> blend_panel_pose_layers(
    std::unordered_map<std::string, T> const& base,
    std::unordered_map<std::string, T> const& outgoing,
    std::unordered_map<std::string, T> const& incoming, float weight, Blend&& blend)
{
    if (!std::isfinite(weight))
        weight = 0.0f;
    weight = std::clamp(weight, 0.0f, 1.0f);

    std::unordered_map<std::string, T> result = base;
    result.reserve(base.size() + outgoing.size() + incoming.size());
    if (weight <= 0.0f)
    {
        for (auto const& [name, value] : outgoing)
            result.insert_or_assign(name, value);
        return result;
    }
    if (weight >= 1.0f)
    {
        for (auto const& [name, value] : incoming)
            result.insert_or_assign(name, value);
        return result;
    }

    for (auto const& [name, value] : outgoing)
    {
        if (auto const target = incoming.find(name); target != incoming.end())
            result.insert_or_assign(name, blend(value, target->second, weight));
        else if (auto const neutral = base.find(name); neutral != base.end())
            result.insert_or_assign(name, blend(value, neutral->second, weight));
        else
            result.erase(name);
    }
    for (auto const& [name, value] : incoming)
    {
        if (outgoing.contains(name))
            continue;
        if (auto const neutral = base.find(name); neutral != base.end())
            result.insert_or_assign(name, blend(neutral->second, value, weight));
        else
            result.erase(name);
    }
    return result;
}

struct PanelQuaternion
{
    float x;
    float y;
    float z;
    float w;
};

[[nodiscard]] inline PanelQuaternion normalized_panel_quaternion(PanelQuaternion quaternion)
{
    const bool finite = std::isfinite(quaternion.x) && std::isfinite(quaternion.y) &&
        std::isfinite(quaternion.z) && std::isfinite(quaternion.w);
    const float length_squared = finite ? quaternion.x * quaternion.x + quaternion.y * quaternion.y +
            quaternion.z * quaternion.z + quaternion.w * quaternion.w : 0.0f;
    if (!finite || length_squared <= 0.000001f)
        return { 0.0f, 0.0f, 0.0f, 1.0f };
    const float inverse_length = 1.0f / std::sqrt(length_squared);
    return { quaternion.x * inverse_length, quaternion.y * inverse_length, quaternion.z * inverse_length,
        quaternion.w * inverse_length };
}

// Normalized linear interpolation along the short arc: choose the equivalent destination
// hemisphere first, then normalize the interpolated quaternion.
[[nodiscard]] inline PanelQuaternion blend_panel_quaternion(
    PanelQuaternion before, PanelQuaternion after, float weight)
{
    before = normalized_panel_quaternion(before);
    after = normalized_panel_quaternion(after);
    if (!std::isfinite(weight))
        weight = 0.0f;
    weight = std::clamp(weight, 0.0f, 1.0f);
    if (weight <= 0.0f)
        return before;
    if (weight >= 1.0f)
        return after;

    float dot = before.x * after.x + before.y * after.y + before.z * after.z + before.w * after.w;
    if (dot < 0.0f)
    {
        after.x = -after.x;
        after.y = -after.y;
        after.z = -after.z;
        after.w = -after.w;
    }
    const PanelQuaternion blended{
        before.x + (after.x - before.x) * weight,
        before.y + (after.y - before.y) * weight,
        before.z + (after.z - before.z) * weight,
        before.w + (after.w - before.w) * weight,
    };
    return normalized_panel_quaternion(blended);
}

class EquipmentRefreshGate
{
public:
    void reset(std::uint64_t revision)
    {
        m_revision = revision;
        m_signature = 0;
        m_quiet = 0;
        m_pending = false;
    }
    void retry() { m_pending = true; m_quiet = 0; }
    [[nodiscard]] bool needs_sample(std::uint64_t revision) const { return m_pending || revision != m_revision; }
    [[nodiscard]] bool sample(std::uint64_t revision, std::uint64_t signature)
    {
        if (revision != m_revision)
        {
            m_revision = revision;
            retry();
        }
        if (!m_pending)
            return false;
        m_quiet = signature == m_signature ? m_quiet + 1 : 1;
        m_signature = signature;
        if (m_quiet < 4)
            return false;
        m_pending = false;
        return true;
    }
private:
    std::uint64_t m_revision = 0;
    std::uint64_t m_signature = 0;
    std::uint32_t m_quiet = 0;
    bool m_pending = false;
};

[[nodiscard]] inline bool covers_standing_body(std::span<std::string_view const> bones)
{
    for (std::string_view required : { "NPC Pelvis [Pelv]", "NPC Spine1 [Spn1]", "NPC Head [Head]",
             "NPC L Thigh [LThg]", "NPC R Thigh [RThg]", "NPC L Calf [LClf]", "NPC R Calf [RClf]" })
        if (std::ranges::find(bones, required) == bones.end())
            return false;
    return true;
}

[[nodiscard]] inline bool covers_left_arm(std::span<std::string_view const> bones)
{
    for (std::string_view required : { "NPC L UpperArm [LUar]", "NPC L Forearm [LLar]", "NPC L Hand [LHnd]" })
        if (std::ranges::find(bones, required) == bones.end())
            return false;
    return true;
}

PLUGIN_NAMESPACE_END
