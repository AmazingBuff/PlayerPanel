#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/display_state_policy.h"
#include "animation/behavior_graph/display_step_clock.h"
#include "animation/behavior_graph/drive_step_policy.h"
#include "animation/behavior_graph/generation_entry_policy.h"
#include "animation/behavior_graph/graph_observation_policy.h"
#include "animation/behavior_graph/pose_motion_policy.h"

#include <array>
#include <cassert>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef NDEBUG
#error This test requires assertions.
#endif

void native_entry_requires_private_active_storage()
{
    using test_plugin::animation::behavior_graph::GenerationEntryStatus;
    using test_plugin::animation::behavior_graph::GenerationEntryView;
    using test_plugin::animation::behavior_graph::generation_entry_status;
    const GenerationEntryView source{ true, 97, 652, 116, 1, 1, 2, 3, 4, 5, 6, { 7, 8 }, { 9, 10 } };
    const GenerationEntryView independent{ true, 97, 652, 116, 11, 11, 12, 13, 14, 15, 16, { 17, 18 }, { 19, 20 } };
    struct Row
    {
        GenerationEntryView view;
        GenerationEntryStatus expected;
    };
    std::vector<Row> rows{ { independent, GenerationEntryStatus::e_ready } };
    GenerationEntryView altered = independent;
    altered.outer_behavior = 0;
    rows.push_back({ altered, GenerationEntryStatus::e_behavior_missing });
    altered = independent; altered.character_behavior = 21;
    rows.push_back({ altered, GenerationEntryStatus::e_behavior_mismatch });
    altered = independent; altered.outer_behavior = 1; altered.character_behavior = 1;
    rows.push_back({ altered, GenerationEntryStatus::e_behavior_alias });
    altered = independent; altered.active = false;
    rows.push_back({ altered, GenerationEntryStatus::e_inactive });
    for (std::uintptr_t GenerationEntryView::* field : {
        &GenerationEntryView::active_nodes, &GenerationEntryView::active_data,
        &GenerationEntryView::variable_values, &GenerationEntryView::variable_data, &GenerationEntryView::pose })
    {
        altered = independent; altered.*field = 0;
        rows.push_back({ altered, GenerationEntryStatus::e_runtime_storage_missing });
        altered = independent; altered.*field = source.*field;
        rows.push_back({ altered, GenerationEntryStatus::e_runtime_storage_alias });
    }
    altered = independent; altered.pose_count = 0;
    rows.push_back({ altered, GenerationEntryStatus::e_runtime_storage_missing });
    altered = independent; altered.outputs[0] = 0;
    rows.push_back({ altered, GenerationEntryStatus::e_output_missing });
    altered = independent; altered.elements[1] = 0;
    rows.push_back({ altered, GenerationEntryStatus::e_output_missing });
    altered = independent; altered.outputs[0] = source.outputs[1];
    rows.push_back({ altered, GenerationEntryStatus::e_output_alias });
    altered = independent; altered.elements[1] = source.elements[0];
    rows.push_back({ altered, GenerationEntryStatus::e_output_alias });
    altered = independent; altered.outputs[0] = altered.outputs[1];
    rows.push_back({ altered, GenerationEntryStatus::e_output_alias });
    altered = independent; altered.elements[0] = altered.elements[1];
    rows.push_back({ altered, GenerationEntryStatus::e_output_alias });
    for (Row const& row : rows) assert(generation_entry_status(row.view, source) == row.expected);
}

namespace
{
    using test_plugin::animation::behavior_graph::EyePoint;
    using test_plugin::animation::behavior_graph::FrameStage;
    using test_plugin::animation::behavior_graph::drive_graph_step;
    using test_plugin::animation::behavior_graph::observation_scalar;
    using test_plugin::animation::behavior_graph::observe_graph_activity;
    using test_plugin::animation::behavior_graph::observe_output_slot;

    struct Behavior
    {
        bool isActive;
        bool updateActiveNodes;
    };

    struct Character
    {
        Behavior* behaviorGraph;
        std::int32_t numPoseLocal;
    };

    struct Graph
    {
        std::array<std::byte, 0x130> outer;
        Behavior* behaviorGraph;
        Character characterInstance;
        void* physicsWorld;
        std::uint16_t numAnimBones;
        float clip_time;
        float pose;
    };

    void a_display_step_advances_pose_and_restores_its_borrowed_world()
    {
        Behavior behavior{ true, false };
        int source_world = 0;
        int previous_world = 0;
        Graph source{};
        source.physicsWorld = &source_world;
        Graph candidate{};
        candidate.behaviorGraph = &behavior;
        candidate.characterInstance = Character{ &behavior, 116 };
        candidate.physicsWorld = &previous_world;
        EyePoint const eye{ 0.0F, 0.0F, 0.0F };

        const auto pipeline = [](Graph& graph) { graph.numAnimBones = 0; };
        const auto update = [&](Graph& graph, void const* record) {
            assert(graph.physicsWorld == source.physicsWorld);
            assert(graph.characterInstance.behaviorGraph->updateActiveNodes);
            assert(observation_scalar<EyePoint const*>(record, 0x18) == &eye);
            assert(observation_scalar<std::uint8_t>(record, 0x2A) == 0);
            assert(observation_scalar<std::uint8_t>(record, 0x2B) == 1);
            assert(observation_scalar<std::uint8_t>(record, 0x2C) == 1);
            assert(observation_scalar<std::uint8_t>(record, 0x2D) == 0);
            assert(observation_scalar<std::uint8_t>(record, 0x2E) == 1);
            graph.clip_time += observation_scalar<float>(record, 0);
            graph.characterInstance.behaviorGraph->updateActiveNodes = false;
        };
        const auto generate = [](Graph& graph) {
            assert(graph.numAnimBones == graph.characterInstance.numPoseLocal);
            graph.pose = std::sin(graph.clip_time);
        };
        const auto observe = [](FrameStage) {};

        drive_graph_step(candidate, source, 1.0F / 60.0F, &eye, pipeline, update, generate, observe);
        assert(candidate.pose > 0.0F);
        assert(candidate.physicsWorld == &previous_world);
        assert(source.clip_time == 0.0F && source.pose == 0.0F);
    }

    void eye_point_uses_the_candidate_root()
    {
        using test_plugin::animation::behavior_graph::Eye_Offset_Z;
        using test_plugin::animation::behavior_graph::EyePoint;
        using test_plugin::animation::behavior_graph::make_eye_point;

        const EyePoint zero = make_eye_point(std::nullopt);
        assert(zero.x == 0.0F && zero.y == 0.0F && zero.z == 0.0F);

        const EyePoint shifted = make_eye_point(std::array<float, 3>{ 1.5F, -2.0F, 3.0F });
        assert(shifted.x == 1.5F && shifted.y == -2.0F && shifted.z == 3.0F + Eye_Offset_Z);
    }

    void observations_follow_behavior_and_output_element_objects()
    {
        Behavior behavior{ true, true };
        Graph graph{};
        graph.outer[0x12C] = std::byte{ 17 };
        graph.outer[0x12E] = std::byte{ 0 };
        graph.behaviorGraph = &behavior;
        const auto activity = observe_graph_activity(graph);
        assert(activity.active && activity.update_active_nodes);

        std::array<std::byte, 0x40> output{};
        std::array<std::byte, 0x40> element{};
        void const* const element_pointer = element.data();
        std::uint16_t const invalid_num_data = 62016;
        std::uint32_t const tracks = 21;
        std::uint16_t const bones = 116;
        float const fraction = 1.0F;
        std::memcpy(output.data(), &element_pointer, sizeof(element_pointer));
        std::memcpy(output.data() + 0x32, &invalid_num_data, sizeof(invalid_num_data));
        std::memcpy(element.data() + 0x4, &tracks, sizeof(tracks));
        std::memcpy(element.data() + 0x32, &bones, sizeof(bones));
        std::memcpy(element.data() + 0x38, &fraction, sizeof(fraction));
        const auto slot = observe_output_slot(output.data());
        assert(slot && slot->element == element_pointer);
        assert(slot->num_tracks == tracks && slot->num_data == bones && slot->on_fraction == fraction);
    }
}

using test_plugin::animation::behavior_graph::DisplayStepClock;
using test_plugin::animation::behavior_graph::Display_Max_Steps;

void thirty_fps_advances_120_steps_over_two_elapsed_seconds()
{
    std::chrono::steady_clock::time_point const start{};
    DisplayStepClock clock;
    assert(clock.advance(start) == 0);
    std::uint32_t total = 0;
    for (std::uint32_t frame = 1; frame <= 60; ++frame)
    {
        std::chrono::nanoseconds const elapsed(2'000'000'000LL * frame / 60);
        std::uint32_t const due = clock.advance(start +
            std::chrono::duration_cast<std::chrono::steady_clock::duration>(elapsed));
        assert(due <= Display_Max_Steps);
        total += due;
    }
    assert(total == 120);
}

void high_fps_waits_and_resets_drop_hidden_time_with_bounded_stall_catchup()
{
    std::chrono::steady_clock::time_point const start{};
    DisplayStepClock clock;
    assert(clock.advance(start) == 0);
    std::uint32_t total = 0;
    std::uint32_t waits = 0;
    for (std::uint32_t frame = 1; frame <= 240; ++frame)
    {
        std::chrono::nanoseconds const elapsed(2'000'000'000LL * frame / 240);
        std::uint32_t const due = clock.advance(start +
            std::chrono::duration_cast<std::chrono::steady_clock::duration>(elapsed));
        assert(due <= Display_Max_Steps);
        total += due;
        waits += due == 0 ? 1u : 0u;
    }
    assert(total == 120 && waits > 0);

    clock.reset();
    assert(clock.advance(start + std::chrono::seconds(30)) == 0);
    assert(clock.advance(start + std::chrono::seconds(30) + std::chrono::milliseconds(8)) == 0);
    assert(clock.advance(start + std::chrono::seconds(35)) == 6);
    assert(clock.advance(start + std::chrono::seconds(35) + std::chrono::milliseconds(8)) == 0);
    assert(clock.advance(start + std::chrono::seconds(35) + std::chrono::milliseconds(9)) == 1);

    clock.reset();
    assert(clock.advance(start + std::chrono::seconds(60)) == 0);
    assert(clock.advance(start + std::chrono::seconds(60) + std::chrono::milliseconds(17)) == 1);
}

namespace
{
    using test_plugin::animation::behavior_graph::DisplaySourceIdentity;
    using test_plugin::animation::behavior_graph::DisplayWindow;
    using test_plugin::animation::behavior_graph::DisplaySourceRejection;
    using test_plugin::animation::behavior_graph::PoseSample;

    void shadow_is_exclusive_with_display_and_recorders()
    {
        using test_plugin::animation::behavior_graph::shadow_eligible;
        assert(shadow_eligible(true, true, false, true, false, false));
        assert(!shadow_eligible(false, true, false, true, false, false));
        assert(!shadow_eligible(true, false, false, true, false, false));
        assert(!shadow_eligible(true, true, true, true, false, false));
        assert(!shadow_eligible(true, true, false, false, false, false));
        assert(!shadow_eligible(true, true, false, true, true, false));
        assert(!shadow_eligible(true, true, false, true, false, true));
    }

    void shadow_budget_counts_native_steps_and_keeps_burst_checkpoints()
    {
        using namespace test_plugin::animation::behavior_graph;
        assert(!shadow_checkpoint(0, 0));
        assert(shadow_checkpoint(0, 3));
        assert(!shadow_checkpoint(3, 9));
        assert(shadow_checkpoint(28, 34));
        assert(!shadow_checkpoint(30, 30));
        assert(shadow_checkpoint(59, 60) && shadow_checkpoint(86, 92));
        assert(shadow_due(0, 6) == 6 && shadow_due(118, 6) == 2);
        assert(shadow_checkpoint(118, 120));
        assert(!shadow_checkpoint(120, 121));
        assert(shadow_due(120, 6) == 0 && shadow_due(121, 6) == 0);
    }

    void source_sessions_do_not_reuse_stale_views_or_partial_measurements()
    {
        DisplaySourceIdentity retained{ 0x14, 1, 0x1000, 0x20 };
        DisplayWindow window;
        assert(window.bind(retained, 1));
        assert(window.accepts(retained));
        DisplaySourceIdentity replaced = retained;
        replaced.graph = 0x2000;
        assert(window.bind(replaced, 2));
        assert(!window.accepts(retained));
        assert(window.rejection(retained, replaced.graph) == DisplaySourceRejection::e_graph_mismatch);
        replaced = retained;
        ++replaced.generation;
        assert(window.bind(replaced, 3));
        assert(!window.accepts(retained));
        assert(window.rejection(retained, replaced.graph) == DisplaySourceRejection::e_generation_mismatch);

        replaced = retained;
        ++replaced.actor_id;
        assert(window.bind(replaced, 3));
        assert(window.rejection(retained, replaced.graph) == DisplaySourceRejection::e_actor_mismatch);
        replaced = retained;
        ++replaced.owner;
        assert(window.bind(replaced, 3));
        assert(window.rejection(retained, replaced.graph) == DisplaySourceRejection::e_owner_mismatch);

        assert(window.bind(retained, 4));
        assert(window.rejection(retained, 0x2000) == DisplaySourceRejection::e_call_graph_mismatch);
        assert(window.rejection(retained, retained.graph) == DisplaySourceRejection::e_none);
        for (int i = 0; i < 60; ++i) window.advanced();
        assert(window.steps() == 60);
        window.end();
        assert(!window.accepts(retained));
        assert(window.bind(retained, 5));
        assert(window.steps() == 0 && window.accepts(retained));
        for (int i = 0; i < 60; ++i) window.advanced();
        assert(window.steps() == 60);
        window.retarget();
        assert(window.steps() == 0 && window.view() == 1 && window.accepts(retained));

        assert(test_plugin::animation::behavior_graph::invalidate_display_source(retained, 0x20));
        assert(!window.accepts(retained));
        // Even an allocator reusing the former owner's address cannot revive its cleared view.
        assert(window.bind(DisplaySourceIdentity{ 0x14, 1, 0x1000, 0x20 }, 1));
        assert(!window.accepts(retained));
        assert(window.rejection(retained, 0x1000) == DisplaySourceRejection::e_unbound_retained);
        assert(window.reject());
        assert(window.rejection(retained, 0x1000) == DisplaySourceRejection::e_inactive_view);
        assert(!window.reject() && !window.take_row());
    }

    void candidate_motion_and_applied_coverage_do_not_overstate_visible_motion()
    {
        PoseSample pose{ { 0.0F, 0.0F, 0.0F }, { 0.0F, 0.0F, 0.0F, 1.0F }, { 1.0F, 1.0F, 1.0F } };
        std::vector<PoseSample> previous{ pose };
        std::size_t raw_changed = 0;
        std::size_t semantic_changed = 0;
        for (int frame = 1; frame < 120; ++frame)
        {
            pose.rotation[3] = -previous[0].rotation[3];
            pose.scale[0] += 3.0F;
            pose.scale[1] += 1.0F;
            pose.scale[2] += 2.0F;
            std::vector<PoseSample> const current{ pose };
            raw_changed += test_plugin::animation::behavior_graph::compare_pose(current, previous).moved > 0 ? 1u : 0u;
            const auto semantic = test_plugin::animation::behavior_graph::compare_display_motion(current, previous);
            assert(semantic.valid);
            semantic_changed += semantic.moved > 0 ? 1u : 0u;
            previous = current;
        }
        assert(raw_changed == 119 && semantic_changed == 0);
        pose.translation[0] += 1.0e-4F;
        assert(test_plugin::animation::behavior_graph::compare_display_motion({ pose }, previous).moved == 1);
        previous = { pose };
        pose.rotation = { 0.0F, 0.0F, std::sin(1.0e-5F), std::cos(1.0e-5F) };
        assert(test_plugin::animation::behavior_graph::compare_display_motion({ pose }, previous).moved == 1);

        struct Transform { float rotate; float translate; float scale; };
        struct Node { Transform local; };
        Node root{ { 9.0F, 8.0F, 0.35F } };
        Node hand{ { 0.0F, 0.0F, 0.85F } };
        std::unordered_map<std::string, Node*> const nodes{ { "Hand", &hand } };
        std::vector<std::pair<std::string, Transform>> const named_pose{
            { "SceneRoot", { 1.0F, 2.0F, 2.0F } }, { "Hand", { 3.0F, 4.0F, 13.358952F } },
            { "MissingBone", {} }, { "Missing2", {} }, { "Missing3", {} }, { "Missing4", {} },
            { "Missing5", {} }, { "Missing6", {} }, { "Missing7", {} }
        };
        const auto coverage = test_plugin::animation::behavior_graph::apply_named_display_pose(named_pose, nodes, "SceneRoot");
        assert(coverage.requested == 9 && coverage.applied == 1 && coverage.missing == 7 && coverage.skipped_root == 1);
        assert(coverage.requested == coverage.applied + coverage.missing + coverage.skipped_root);
        assert(coverage.missing_name_count == 7);
        for (std::size_t i = 0; i < coverage.missing_name_count; ++i)
            assert(coverage.missing_names[i] == named_pose[i + 2].first);
        assert(hand.local.rotate == 3.0F && hand.local.translate == 4.0F && hand.local.scale == 0.85F);
        assert(root.local.rotate == 9.0F && root.local.translate == 8.0F && root.local.scale == 0.35F);
    }
}

int main()
{
    native_entry_requires_private_active_storage();
    a_display_step_advances_pose_and_restores_its_borrowed_world();
    eye_point_uses_the_candidate_root();
    observations_follow_behavior_and_output_element_objects();
    thirty_fps_advances_120_steps_over_two_elapsed_seconds();
    high_fps_waits_and_resets_drop_hidden_time_with_bounded_stall_catchup();
    source_sessions_do_not_reuse_stale_views_or_partial_measurements();
    candidate_motion_and_applied_coverage_do_not_overstate_visible_motion();
    shadow_is_exclusive_with_display_and_recorders();
    shadow_budget_counts_native_steps_and_keeps_burst_checkpoints();
}
