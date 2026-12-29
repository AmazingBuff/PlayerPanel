#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/pose.h"

#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace test_plugin;

namespace
{
    constexpr float Half_Sqrt2 = 0.70710678f;
    constexpr float Pi = 3.14159265f;
    constexpr float Tolerance = 0.0001f;

    bool near(float first, float second)
    {
        return std::abs(first - second) <= Tolerance;
    }

    float quaternion_dot(PanelQuaternion first, PanelQuaternion second)
    {
        return first.x * second.x + first.y * second.y + first.z * second.z + first.w * second.w;
    }

    using ScalarPose = std::unordered_map<std::string, float>;

    float blend_scalar(float before, float after, float weight)
    {
        return before + (after - before) * weight;
    }

    ScalarPose blend_scalar_layers(ScalarPose const& base, ScalarPose const& outgoing,
        ScalarPose const& incoming, float weight)
    {
        return blend_panel_pose_layers(base, outgoing, incoming, weight, blend_scalar);
    }
}

void quaternion_blend_uses_the_short_arc_and_normalizes()
{
    const PanelQuaternion identity{ 0.0f, 0.0f, 0.0f, 1.0f };
    const PanelQuaternion quarter_turn{ 0.0f, 0.0f, Half_Sqrt2, Half_Sqrt2 };
    const PanelQuaternion opposite_hemisphere{ 0.0f, 0.0f, -Half_Sqrt2, -Half_Sqrt2 };
    const float eighth_sin = std::sin(Pi / 8.0f);
    const float eighth_cos = std::cos(Pi / 8.0f);

    const PanelQuaternion midpoint = blend_panel_quaternion(identity, quarter_turn, 0.5f);
    assert(near(midpoint.x, 0.0f));
    assert(near(midpoint.y, 0.0f));
    assert(near(midpoint.z, eighth_sin));
    assert(near(midpoint.w, eighth_cos));
    assert(near(quaternion_dot(midpoint, midpoint), 1.0f));

    const PanelQuaternion flipped_midpoint =
        blend_panel_quaternion(identity, opposite_hemisphere, 0.5f);
    assert(near(flipped_midpoint.z, eighth_sin));
    assert(near(flipped_midpoint.w, eighth_cos));

    const PanelQuaternion start = blend_panel_quaternion(identity, opposite_hemisphere, 0.0f);
    const PanelQuaternion finish = blend_panel_quaternion(identity, opposite_hemisphere, 1.0f);
    assert(start.x == identity.x && start.y == identity.y && start.z == identity.z && start.w == identity.w);
    assert(near(std::abs(quaternion_dot(finish, opposite_hemisphere)), 1.0f));

    const PanelQuaternion clamped = blend_panel_quaternion(identity, quarter_turn, 2.0f);
    assert(near(clamped.z, Half_Sqrt2) && near(clamped.w, Half_Sqrt2));
    const PanelQuaternion invalid_weight =
        blend_panel_quaternion(identity, quarter_turn, std::numeric_limits<float>::quiet_NaN());
    assert(invalid_weight.x == 0.0f && invalid_weight.y == 0.0f && invalid_weight.z == 0.0f &&
        invalid_weight.w == 1.0f);

    const PanelQuaternion scaled =
        blend_panel_quaternion({ 0.0f, 0.0f, 0.0f, 4.0f }, { 0.0f, 0.0f, 8.0f, 8.0f }, 0.5f);
    assert(near(scaled.z, eighth_sin) && near(scaled.w, eighth_cos));

    const PanelQuaternion invalid{ std::numeric_limits<float>::infinity(), 0.0f, 0.0f, 0.0f };
    const PanelQuaternion repaired =
        blend_panel_quaternion(invalid, quarter_turn, 0.5f);
    assert(near(repaired.z, eighth_sin) && near(repaired.w, eighth_cos));
}

void outgoing_left_arm_fades_to_base_without_incoming_arm_tracks()
{
    const ScalarPose base{
        { "NPC Pelvis [Pelv]", 2.0f },
        { "NPC Spine1 [Spn1]", 0.0f },
        { "NPC L Clavicle [LClv]", 10.0f },
        { "NPC L UpperArm [LUar]", 20.0f },
        { "NPC L Forearm [LLar]", 30.0f },
        { "NPC L Hand [LHnd]", 40.0f },
        { "NPC L Finger11 [LF11]", 50.0f },
    };
    ScalarPose outgoing = base;
    outgoing["NPC L UpperArm [LUar]"] = 120.0f;
    outgoing["NPC L Forearm [LLar]"] = 220.0f;
    outgoing["NPC L Hand [LHnd]"] = 320.0f;
    outgoing["NPC L Finger11 [LF11]"] = 520.0f;
    const ScalarPose incoming{
        { "NPC Spine1 [Spn1]", 100.0f },
    };

    const ScalarPose start = blend_scalar_layers(base, outgoing, incoming, 0.0f);
    assert(near(start.at("NPC L UpperArm [LUar]"), 120.0f));
    assert(near(start.at("NPC L Forearm [LLar]"), 220.0f));
    assert(near(start.at("NPC L Hand [LHnd]"), 320.0f));
    assert(near(start.at("NPC L Finger11 [LF11]"), 520.0f));
    assert(near(start.at("NPC Spine1 [Spn1]"), 0.0f));
    assert(near(start.at("NPC Pelvis [Pelv]"), 2.0f));

    const ScalarPose middle = blend_scalar_layers(base, outgoing, incoming, 0.5f);
    assert(near(middle.at("NPC L UpperArm [LUar]"), 70.0f));
    assert(near(middle.at("NPC L Forearm [LLar]"), 125.0f));
    assert(near(middle.at("NPC L Hand [LHnd]"), 180.0f));
    assert(near(middle.at("NPC L Finger11 [LF11]"), 285.0f));
    assert(near(middle.at("NPC Spine1 [Spn1]"), 50.0f));
    assert(near(middle.at("NPC Pelvis [Pelv]"), 2.0f));

    const ScalarPose finish = blend_scalar_layers(base, outgoing, incoming, 1.0f);
    for (std::string const& bone : { "NPC L Clavicle [LClv]", "NPC L UpperArm [LUar]", "NPC L Forearm [LLar]",
             "NPC L Hand [LHnd]", "NPC L Finger11 [LF11]" })
        assert(near(finish.at(bone), base.at(bone)));
    assert(near(finish.at("NPC Spine1 [Spn1]"), 100.0f));
    assert(near(finish.at("NPC Pelvis [Pelv]"), 2.0f));

    ScalarPose target = outgoing;
    for (auto const& [name, value] : finish)
        target[name] = value;
    for (auto const& [name, value] : incoming)
        target[name] = value;
    assert(near(target.at("NPC L UpperArm [LUar]"), 20.0f));
    assert(near(target.at("NPC L Forearm [LLar]"), 30.0f));
    assert(near(target.at("NPC L Hand [LHnd]"), 40.0f));
    assert(near(target.at("NPC L Finger11 [LF11]"), 50.0f));
}

void incoming_only_left_arm_enters_smoothly_from_base()
{
    const ScalarPose base{
        { "NPC Spine1 [Spn1]", 0.0f },
        { "NPC L UpperArm [LUar]", 20.0f },
        { "NPC L Forearm [LLar]", 40.0f },
        { "NPC L Finger21 [LF21]", 60.0f },
    };
    const ScalarPose outgoing{
        { "NPC Spine1 [Spn1]", 0.0f },
    };
    const ScalarPose incoming{
        { "NPC Spine1 [Spn1]", 100.0f },
        { "NPC L UpperArm [LUar]", 120.0f },
        { "NPC L Forearm [LLar]", 140.0f },
        { "NPC L Finger21 [LF21]", 160.0f },
    };

    const ScalarPose start = blend_scalar_layers(base, outgoing, incoming, 0.0f);
    assert(near(start.at("NPC L UpperArm [LUar]"), 20.0f));
    assert(near(start.at("NPC L Forearm [LLar]"), 40.0f));
    assert(near(start.at("NPC L Finger21 [LF21]"), 60.0f));
    assert(near(start.at("NPC Spine1 [Spn1]"), 0.0f));

    const ScalarPose middle = blend_scalar_layers(base, outgoing, incoming, 0.5f);
    assert(near(middle.at("NPC L UpperArm [LUar]"), 70.0f));
    assert(near(middle.at("NPC L Forearm [LLar]"), 90.0f));
    assert(near(middle.at("NPC L Finger21 [LF21]"), 110.0f));
    assert(near(middle.at("NPC Spine1 [Spn1]"), 50.0f));

    const ScalarPose finish = blend_scalar_layers(base, outgoing, incoming, 1.0f);
    assert(near(finish.at("NPC L UpperArm [LUar]"), 120.0f));
    assert(near(finish.at("NPC L Forearm [LLar]"), 140.0f));
    assert(near(finish.at("NPC L Finger21 [LF21]"), 160.0f));
    assert(near(finish.at("NPC Spine1 [Spn1]"), 100.0f));
}

int main()
{
    quaternion_blend_uses_the_short_arc_and_normalizes();
    outgoing_left_arm_fades_to_base_without_incoming_arm_tracks();
    incoming_only_left_arm_enters_smoothly_from_base();
    std::cout << "Full-body pose blend and missing-track checks passed\n";
}
