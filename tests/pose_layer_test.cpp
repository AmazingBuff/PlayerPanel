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

void left_arm_mask_only_admits_left_arm_bones()
{
    for (std::string_view name : { "NPC Pelvis [Pelv]", "NPC Spine1 [Spn1]", "NPC R Hand [RHnd]",
             "NPC L Thigh [LThg]", "NPC Head [Head]" })
        assert(bone_allowed(BoneMask::e_full_body, name));

    for (std::string_view name : { "NPC L Clavicle [LClv]", "NPC L UpperArm [LUar]", "NPC L Forearm [LLar]",
             "NPC L Hand [LHnd]", "NPC L Finger11 [LF11]" })
        assert(bone_allowed(BoneMask::e_left_arm, name));

    for (std::string_view name : { "NPC R Clavicle [RClv]", "NPC R UpperArm [RUar]", "NPC R Forearm [RLar]",
             "NPC R Hand [RHnd]", "NPC R Finger11 [RF11]", "NPC L Thigh [LThg]", "NPC Spine1 [Spn1]",
             "NPC L Toe0 [LToe]" })
        assert(!bone_allowed(BoneMask::e_left_arm, name));

    assert(bone_allowed(BoneMask::e_left_hand, "NPC L Hand [LHnd]"));
    assert(bone_allowed(BoneMask::e_left_hand, "NPC L Finger11 [LF11]"));
    assert(!bone_allowed(BoneMask::e_left_hand, "NPC L Forearm [LLar]"));
    assert(bone_allowed(BoneMask::e_right_hand, "NPC R Hand [RHnd]"));
    assert(!bone_allowed(BoneMask::e_right_hand, "NPC L Hand [LHnd]"));
}

void composing_layers_preserves_body_and_removes_the_arm_layer()
{
    const std::vector<std::pair<std::string, int>> body{
        { "NPC Root [Root]", 1 },
        { "NPC Spine1 [Spn1]", 1 },
        { "NPC R Hand [RHnd]", 1 },
        { "NPC L Clavicle [LClv]", 1 },
        { "NPC L UpperArm [LUar]", 1 },
        { "NPC L Forearm [LLar]", 1 },
        { "NPC L Hand [LHnd]", 1 },
        { "NPC L Finger11 [LF11]", 1 },
    };
    std::vector<std::pair<std::string, int>> torch = body;
    for (auto& entry : torch)
        entry.second = 2;

    std::unordered_map<std::string, int> pose;
    compose_contributor(pose, body, BoneMask::e_full_body);
    compose_contributor(pose, torch, BoneMask::e_left_arm);
    assert(pose.at("NPC Root [Root]") == 1);
    assert(pose.at("NPC Spine1 [Spn1]") == 1);
    assert(pose.at("NPC R Hand [RHnd]") == 1);
    assert(pose.at("NPC L Clavicle [LClv]") == 2);
    assert(pose.at("NPC L UpperArm [LUar]") == 2);
    assert(pose.at("NPC L Forearm [LLar]") == 2);
    assert(pose.at("NPC L Hand [LHnd]") == 2);
    assert(pose.at("NPC L Finger11 [LF11]") == 2);

    pose.clear();
    compose_contributor(pose, body, BoneMask::e_full_body);
    assert(pose.at("NPC L UpperArm [LUar]") == 1);
    assert(pose.at("NPC L Hand [LHnd]") == 1);

    const std::unordered_map<std::string, int> body_map(body.begin(), body.end());
    const std::unordered_map<std::string, int> torch_map(torch.begin(), torch.end());
    std::unordered_map<std::string, int> composed;
    compose_contributor(composed, body_map, BoneMask::e_full_body);
    compose_contributor(composed, torch_map, BoneMask::e_left_arm);
    assert(composed.at("NPC R Hand [RHnd]") == 1);
    assert(composed.at("NPC L Forearm [LLar]") == 2);
}

void left_arm_coverage_requires_the_core_arm_chain()
{
    const std::array<std::string_view, 3> complete{
        "NPC L UpperArm [LUar]", "NPC L Forearm [LLar]", "NPC L Hand [LHnd]"
    };
    const std::array<std::string_view, 2> incomplete{
        "NPC L UpperArm [LUar]", "NPC L Hand [LHnd]"
    };
    assert(covers_left_arm(complete));
    assert(!covers_left_arm(incomplete));
    assert(!covers_left_arm({}));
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

void unloading_a_torch_clears_the_arm_layer_without_residue()
{
    const ScalarPose outgoing_body{
        { "NPC Pelvis [Pelv]", 2.0f },
        { "NPC Spine1 [Spn1]", 100.0f },
        { "NPC R Hand [RHnd]", 110.0f },
        { "NPC L UpperArm [LUar]", 10.0f },
        { "NPC L Forearm [LLar]", 20.0f },
        { "NPC L Hand [LHnd]", 30.0f },
        { "NPC L Finger11 [LF11]", 40.0f },
    };
    const ScalarPose incoming{
        { "NPC Pelvis [Pelv]", 2.0f },
        { "NPC Spine1 [Spn1]", 200.0f },
        { "NPC R Hand [RHnd]", 210.0f },
        { "NPC L UpperArm [LUar]", 50.0f },
    };
    ScalarPose base = outgoing_body;
    compose_contributor(base, incoming, BoneMask::e_full_body);

    ScalarPose outgoing = outgoing_body;
    outgoing["NPC L UpperArm [LUar]"] = 100.0f;
    outgoing["NPC L Forearm [LLar]"] = 200.0f;
    outgoing["NPC L Hand [LHnd]"] = 300.0f;
    outgoing["NPC L Finger11 [LF11]"] = 400.0f;

    const ScalarPose start = blend_scalar_layers(base, outgoing, incoming, 0.0f);
    assert(near(start.at("NPC L Forearm [LLar]"), 200.0f));
    assert(near(start.at("NPC L Hand [LHnd]"), 300.0f));
    assert(near(start.at("NPC L Finger11 [LF11]"), 400.0f));

    const ScalarPose middle = blend_scalar_layers(base, outgoing, incoming, 0.5f);
    assert(near(middle.at("NPC Spine1 [Spn1]"), 150.0f));
    assert(near(middle.at("NPC L UpperArm [LUar]"), 75.0f));
    assert(near(middle.at("NPC L Forearm [LLar]"), 110.0f));
    assert(near(middle.at("NPC L Hand [LHnd]"), 165.0f));
    assert(near(middle.at("NPC L Finger11 [LF11]"), 220.0f));

    const ScalarPose finish = blend_scalar_layers(base, outgoing, incoming, 1.0f);
    assert(near(finish.at("NPC Spine1 [Spn1]"), 200.0f));
    assert(near(finish.at("NPC L UpperArm [LUar]"), 50.0f));
    assert(near(finish.at("NPC L Forearm [LLar]"), 20.0f));
    assert(near(finish.at("NPC L Hand [LHnd]"), 30.0f));
    assert(near(finish.at("NPC L Finger11 [LF11]"), 40.0f));
    assert(finish.find("NPC L Forearm [LLar]") != finish.end());
    assert(near(finish.at("NPC Pelvis [Pelv]"), 2.0f));

    ScalarPose target = outgoing;
    for (auto const& [name, value] : finish)
        target[name] = value;
    for (auto const& [name, value] : incoming)
        target[name] = value;
    assert(near(target.at("NPC L Forearm [LLar]"), 20.0f));
    assert(near(target.at("NPC L Hand [LHnd]"), 30.0f));
    assert(near(target.at("NPC L Finger11 [LF11]"), 40.0f));
}

int main()
{
    left_arm_mask_only_admits_left_arm_bones();
    composing_layers_preserves_body_and_removes_the_arm_layer();
    left_arm_coverage_requires_the_core_arm_chain();
    quaternion_blend_uses_the_short_arc_and_normalizes();
    outgoing_left_arm_fades_to_base_without_incoming_arm_tracks();
    incoming_only_left_arm_enters_smoothly_from_base();
    unloading_a_torch_clears_the_arm_layer_without_residue();
    std::cout << "Pose layer composition and blend checks passed\n";
}
