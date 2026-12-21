#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/probe_liveness_policy.h"
#include "animation/behavior_graph/source_timeline_policy.h"
#include "animation/behavior_graph/source_timeline_probe_policy.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

#ifdef NDEBUG
#error This test requires assertions.
#endif

using namespace test_plugin::animation::behavior_graph;

void exhausted_window_and_two_rearms_start_independent_baselines()
{
    std::chrono::steady_clock::time_point const start{};
    SourceTimelineIdentity const source{ 1, 2, 3, 4, 5, 6, 463 };
    SourceTimelineWindow window;
    window.arm(start);
    assert(window.observe_source(source) == SourceTimelineSample::e_baseline);
    assert(window.observe_source(source) == SourceTimelineSample::e_compare);
    for (std::uint32_t line = 0; line < Source_Timeline_Line_Budget; ++line)
        assert(window.take_line());
    assert(!window.take_line() && window.exhausted());
    assert(window.lines() == 800 && !window.take_line());

    window.arm(start + std::chrono::seconds(5));
    assert(window.active() && !window.exhausted() && window.lines() == 0);
    assert(window.observe_source(source) == SourceTimelineSample::e_baseline);
    assert(window.observe_source(source) == SourceTimelineSample::e_compare);
    for (std::uint32_t line = 0; line < Source_Timeline_Line_Budget; ++line)
        assert(window.take_line());
    assert(!window.take_line() && window.exhausted());

    window.arm(start + std::chrono::seconds(10));
    assert(!window.exhausted() && window.lines() == 0);
    assert(window.observe_source(source) == SourceTimelineSample::e_baseline);
    for (std::uint32_t line = 0; line < Source_Timeline_Line_Budget; ++line)
        assert(window.take_line());
    assert(!window.take_line() && window.lines() == 800);
    assert(!window.expire(start + std::chrono::seconds(29)));
    assert(window.expire(start + std::chrono::seconds(30)) && !window.active());
}

void replaced_lost_and_invalidated_sources_require_explicit_new_windows()
{
    std::chrono::steady_clock::time_point const start{};
    SourceTimelineIdentity const source{ 1, 2, 3, 4, 5, 6, 463 };
    SourceTimelineIdentity const replaced{ 1, 7, 8, 9, 10, 11, 463 };
    SourceTimelineIdentity const moved_storage{ 1, 7, 8, 9, 10, 12, 463 };
    SourceTimelineRequests requests;
    SourceTimelineWindow window;

    requests.arm();
    requests.invalidate();
    requests.arm();
    assert(requests.take() == SourceTimelineIntent::e_invalidate);
    window.cancel();
    assert(requests.take() == SourceTimelineIntent::e_none);
    assert(window.observe_source(source) == SourceTimelineSample::e_aborted);

    requests.arm();
    assert(requests.take() == SourceTimelineIntent::e_arm);
    window.arm(start);
    assert(window.observe_source(source) == SourceTimelineSample::e_baseline);
    assert(window.observe_source(replaced) == SourceTimelineSample::e_aborted);
    assert(!window.active());
    assert(window.observe_source(replaced) == SourceTimelineSample::e_aborted);

    window.arm(start + std::chrono::seconds(1));
    assert(window.observe_source(replaced) == SourceTimelineSample::e_baseline);
    assert(window.observe_source(moved_storage) == SourceTimelineSample::e_aborted);
    assert(window.observe_source(moved_storage) == SourceTimelineSample::e_aborted);

    window.arm(start + std::chrono::seconds(2));
    assert(window.observe_source(moved_storage) == SourceTimelineSample::e_baseline);
    window.cancel(); // The sampler reports unavailable graph/data/storage through this path.
    assert(window.observe_source(moved_storage) == SourceTimelineSample::e_aborted);

    window.arm(start + std::chrono::seconds(3));
    assert(!window.expire(start + std::chrono::seconds(22)));
    assert(window.expire(start + std::chrono::seconds(23)));
    assert(window.observe_source(source) == SourceTimelineSample::e_aborted);

    window.arm(start + std::chrono::seconds(30));
    assert(window.observe_source(source) == SourceTimelineSample::e_baseline);
    requests.invalidate();
    assert(requests.take() == SourceTimelineIntent::e_invalidate);
    window.cancel();
    assert(!window.active() && requests.take() == SourceTimelineIntent::e_none);
    assert(window.observe_source(source) == SourceTimelineSample::e_aborted);
}

namespace
{
    void clock_samples_follow_the_declared_stride()
    {
        assert(source_clock_sample_due(0));
        assert(source_clock_sample_due(10));
        assert(source_clock_sample_due(120));
        assert(!source_clock_sample_due(1));
        assert(!source_clock_sample_due(9));
        assert(!source_clock_sample_due(11));
    }

    void snapshots_stop_at_the_declared_limit_and_count_the_overflow()
    {
        SourceCaptureBudget budget;
        for (std::uint32_t i = 0; i < Source_Pose_Snapshot_Limit; ++i)
            assert(budget.take_snapshot(1));
        assert(budget.snapshots() == Source_Pose_Snapshot_Limit);
        assert(!budget.take_snapshot(1));
        assert(budget.snapshot_dropped() == 1);
        assert(budget.snapshots() == Source_Pose_Snapshot_Limit);
        budget.reset();
        assert(budget.snapshots() == 0);
        assert(budget.clock_dropped() == 0);
    }

    void the_line_budget_refuses_rather_than_truncates()
    {
        SourceCaptureBudget budget;
        // A snapshot that would overflow the line budget is refused and both counters move.
        assert(!budget.take_snapshot(Source_Capture_Line_Budget + 1));
        assert(budget.snapshot_dropped() == 1);
        assert(budget.line_dropped() == 1);
        assert(budget.lines() == 0);
        // A clock row that fits is accepted and only the drop paths move on failure.
        assert(budget.take_clock(1));
        assert(budget.clocks() == 1);
        assert(budget.lines() == 1);
        SourceCaptureBudget full;
        for (std::uint32_t i = 0; i < Source_Clock_Sample_Limit; ++i)
            assert(full.take_clock(1));
        assert(!full.take_clock(1));
        assert(full.clock_dropped() == 1);
    }

    void the_four_currentDefaultState_edges_anchor_a_snapshot()
    {
        // C-G5-E4 v2: the 2026-11-10 run took eight snapshots because any change of the six
        // equipment-chain variables anchored. Only the two command edges do now, matching the two
        // inputs of the E3 ledger; everything else is confirmation.
        assert(source_settle_is_anchor("currentDefaultState", 0, 10));
        assert(source_settle_is_anchor("currentDefaultState", 10, 1));
        assert(source_settle_is_anchor("currentDefaultState", 1, 12));
        assert(source_settle_is_anchor("currentDefaultState", 12, 0));
        assert(source_settle_is_anchor("CURRENTDEFAULTSTATE", 10, 1));
        // Not anchors: unrelated edges of the same variable.
        assert(!source_settle_is_anchor("currentDefaultState", 0, 1));
        assert(!source_settle_is_anchor("currentDefaultState", 10, 12));
        assert(!source_settle_is_anchor("currentDefaultState", 1, 0));
        assert(!source_settle_is_anchor("currentDefaultState", 12, 10));
        // Other equipment variables confirm, never anchor.
        assert(!source_settle_is_anchor("iState", 0, 9));
        assert(!source_settle_is_anchor("iRightHandEquipped", 0, 1));
        assert(!source_settle_is_anchor("IsEquipping", 0, 1));
        assert(!source_settle_is_anchor("bEquipUnequip", 0, 1));
        // Per-frame scalars and empty names never anchor.
        assert(!source_settle_is_anchor("TimeDelta", 0, 1));
        assert(!source_settle_is_anchor("", 0, 10));
    }

    void the_declared_limits_match_the_contract()
    {
        // These constants are the pre-registered budget of C-G5-E4 section 3.
        assert(Source_Pose_Snapshot_Limit == 8);
        assert(Source_Clock_Sample_Stride == 10);
        assert(Source_Clock_Sample_Limit == 120);
        assert(Source_Capture_Line_Budget == 1500);
        assert(Source_Capture_Max_Clips == 8);
        assert(Source_Capture_Max_Tracks == 116);
    }
}

namespace
{
    void exact_probe_names()
    {
        assert(Source_Timeline_Probe_Names.size() == 4);
        assert(Source_Timeline_Probe_Names[0] == "iRightHandType");
        assert(Source_Timeline_Probe_Names[1] == "iLeftHandType");
        assert(Source_Timeline_Probe_Names[2] == "Is1HM");
        assert(Source_Timeline_Probe_Names[3] == "i1HMState");
    }

    void names_are_unique()
    {
        for (std::size_t i = 0; i < Source_Timeline_Probe_Names.size(); ++i)
            for (std::size_t j = i + 1; j < Source_Timeline_Probe_Names.size(); ++j)
                assert(Source_Timeline_Probe_Names[i] != Source_Timeline_Probe_Names[j]);
    }
}

namespace
{
    void timeline_setting_is_tri_state_and_rejects_typos()
    {
        assert(parse_source_timeline("concurrent") == SourceTimelineMode::e_concurrent);
        assert(parse_source_timeline("Concurrent") == SourceTimelineMode::e_concurrent);
        assert(parse_source_timeline("on") == SourceTimelineMode::e_on);
        assert(parse_source_timeline("TRUE") == SourceTimelineMode::e_on);
        assert(parse_source_timeline("1") == SourceTimelineMode::e_on);
        assert(parse_source_timeline("off") == SourceTimelineMode::e_off);
        assert(parse_source_timeline("false") == SourceTimelineMode::e_off);
        assert(parse_source_timeline("") == SourceTimelineMode::e_off);
        // A typo must not arm a window: nullopt, never a silent fallback to a live state.
        assert(!parse_source_timeline("concurren").has_value());
        assert(!parse_source_timeline("on ").has_value());
        assert(!parse_source_timeline("yes").has_value());
    }

    void pairing_takes_the_first_step_at_or_after_each_settle_without_reuse()
    {
        // Each settle pairs with the first step at or after it; a step is consumed once, so the
        // second settle at 20 takes 30 rather than borrowing the step the first one already used.
        std::uint64_t const settles[] = { 10, 20, 20, 95 };
        std::uint64_t const steps[] = { 5, 20, 30, 40, 100 };
        ProbeSettlePairing const pairing = probe_pair_settles(settles, 4, steps, 5);
        assert(pairing.settles == 4);
        assert(pairing.paired == 4);
        assert(pairing.unpaired == 0);

        // A settle after the last step stays missing instead of snapping to a neighbour.
        std::uint64_t const late[] = { 10, 150 };
        std::uint64_t const one_step[] = { 20 };
        ProbeSettlePairing const partial = probe_pair_settles(late, 2, one_step, 1);
        assert(partial.paired == 1);
        assert(partial.unpaired == 1);

        // Empty inputs and a missing step timeline are counted, never guessed.
        ProbeSettlePairing const empty = probe_pair_settles(nullptr, 0, nullptr, 0);
        assert(empty.settles == 0 && empty.paired == 0 && empty.unpaired == 0);
        std::uint64_t const only_settle[] = { 1 };
        ProbeSettlePairing const no_steps = probe_pair_settles(only_settle, 1, nullptr, 0);
        assert(no_steps.paired == 0 && no_steps.unpaired == 1);
    }

    void push_gate_spins_then_counts_one_contention()
    {
        ProbePushGate gate;
        assert(gate.try_enter());
        // Same thread cannot re-enter: the bounded spin exhausts and the failure is counted once,
        // not once per pause attempt.
        assert(!gate.try_enter());
        assert(gate.contended() == 1);
        gate.leave();
        assert(gate.try_enter());
        gate.leave();
        assert(gate.contended() == 1);
        gate.reset();
        assert(gate.contended() == 0);
    }

    void settle_ring_keeps_order_and_counts_overflow()
    {
        SourceSettleRing ring;
        assert(ring.size() == 0);
        for (std::uint64_t i = 0; i < Source_Timeline_Settle_Ring; ++i)
            assert(ring.push(i * 10));
        assert(ring.size() == Source_Timeline_Settle_Ring);
        assert(!ring.push(999));
        assert(ring.dropped() == 1);
        for (std::uint64_t i = 0; i < Source_Timeline_Settle_Ring; ++i)
        {
            std::uint64_t value = 0;
            assert(ring.pop(value));
            assert(value == i * 10);
        }
        std::uint64_t empty = 0;
        assert(!ring.pop(empty));
        assert(ring.push(7));
        assert(ring.size() == 1);
        ring.reset();
        assert(ring.size() == 0);
        assert(ring.dropped() == 0);
    }

    void graph_selector_matches_by_project_name_and_reports_no_pick()
    {
        // C-G5-E3 v2 §八: one actor can own two managed graphs (463/36 and 652/106 on 2026-11-10).
        // The selector must pick by project name, ignore case, and never silently fall back to a
        // different graph when the name does not match.
        std::string_view const names[] = { "DefaultFemale", "DefaultFemaleAlternate" };
        assert(source_timeline_pick(names, 2, "DefaultFemale") == 0);
        assert(source_timeline_pick(names, 2, "defaultfemalealternate") == 1);
        assert(source_timeline_pick(names, 2, "DEFFAULTFEMALE") == Source_Timeline_No_Pick);
        assert(source_timeline_pick(names, 2, "") == Source_Timeline_No_Pick);
        assert(source_timeline_pick(names, 0, "DefaultFemale") == Source_Timeline_No_Pick);
        assert(source_timeline_pick(nullptr, 2, "DefaultFemale") == Source_Timeline_No_Pick);
        // Exact length matters: a prefix is not a match.
        assert(source_timeline_pick(names, 2, "Default") == Source_Timeline_No_Pick);
        assert(source_timeline_name_matches("DefaultFemale", "defaultfemale"));
        assert(!source_timeline_name_matches("DefaultFemale", "DefaultFemale "));
    }

    void first_person_filter_matches_both_spellings_case_insensitively()
    {
        // C-G5-E3 v3: the census showed `FirstPerson` 463/36 and `DefaultFemale` 652/106 on the
        // same actor, while every historical filter matched only the lowercase "1stperson" - so the
        // first-person graph slipped through and the source instruments watched it.
        assert(source_graph_is_first_person("FirstPerson"));
        assert(source_graph_is_first_person("firstperson"));
        assert(source_graph_is_first_person("FIRSTPERSON"));
        assert(source_graph_is_first_person("1stperson"));
        assert(source_graph_is_first_person("DefaultFemale_FirstPerson"));
        assert(!source_graph_is_first_person("DefaultFemale"));
        assert(!source_graph_is_first_person(""));
        assert(!source_graph_is_first_person("First"));
        assert(!source_graph_is_first_person("person"));
    }
}

int main()
{
    exhausted_window_and_two_rearms_start_independent_baselines();
    replaced_lost_and_invalidated_sources_require_explicit_new_windows();
    clock_samples_follow_the_declared_stride();
    snapshots_stop_at_the_declared_limit_and_count_the_overflow();
    the_line_budget_refuses_rather_than_truncates();
    the_four_currentDefaultState_edges_anchor_a_snapshot();
    the_declared_limits_match_the_contract();
    exact_probe_names();
    names_are_unique();
    timeline_setting_is_tri_state_and_rejects_typos();
    pairing_takes_the_first_step_at_or_after_each_settle_without_reuse();
    push_gate_spins_then_counts_one_contention();
    settle_ring_keeps_order_and_counts_overflow();
    graph_selector_matches_by_project_name_and_reports_no_pick();
    first_person_filter_matches_both_spellings_case_insensitively();
}
