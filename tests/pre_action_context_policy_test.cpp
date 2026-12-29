//
// C-3B-GENCTX v1: engine-free tests for pre_action_context_policy.h.
// Contract: docs/diagnostics/native-query-v250-contract-20261227/README.md §7.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/pre_action_context_policy.h"

#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace
{
    namespace policy = test_plugin::animation::behavior_graph;
    using Clock = std::chrono::steady_clock;
    using policy::ActiveStateMachineSnapshot;
    using policy::GenericContextSnapshot;
    using policy::PreActionCacheEvent;
    using policy::PreActionCacheState;
    using policy::PrivateStateMachineCandidate;
    using policy::StateMachineReplayAction;

    GenericContextSnapshot sample_at(std::int64_t a_milliseconds, bool a_steady,
        std::int32_t a_word = 0)
    {
        GenericContextSnapshot snapshot;
        snapshot.valid = true;
        snapshot.steady = a_steady;
        snapshot.captured_at = Clock::time_point{ std::chrono::milliseconds{ a_milliseconds } };
        snapshot.actor_form_id = 0x14;
        snapshot.graph_ptr = reinterpret_cast<void const*>(0x1000);
        snapshot.behavior_ptr = reinterpret_cast<void const*>(0x2000);
        snapshot.data_ptr = reinterpret_cast<void const*>(0x3000);
        snapshot.root_3d = reinterpret_cast<void const*>(0x4000);
        snapshot.words = { a_word };
        snapshot.variable_writable = { 1 };
        snapshot.variable_bool = { 0 };
        snapshot.hands_form = { 0x111u, 0x222u };
        return snapshot;
    }

    ActiveStateMachineSnapshot machine(void const* a_template, bool a_active,
        bool a_transitions, std::int32_t a_state_id = 0)
    {
        ActiveStateMachineSnapshot snapshot;
        snapshot.node_template = a_template;
        snapshot.current_state_id = a_state_id;
        snapshot.is_active = a_active;
        snapshot.has_active_transitions = a_transitions;
        snapshot.captured = true;
        return snapshot;
    }

    PrivateStateMachineCandidate candidate(void const* a_template, void const* a_clone,
        std::vector<std::pair<std::int32_t, std::int32_t>> a_states,
        std::uint16_t a_old_value = 0, bool a_bound = false)
    {
        PrivateStateMachineCandidate result;
        result.node_template = a_template;
        result.node_clone = a_clone;
        result.cs_var_bound = a_bound;
        result.current_state_index_and_entered = a_old_value;
        result.states = std::move(a_states);
        return result;
    }

    void cache_rolls_and_freezes_steady_then_latest()
    {
        PreActionCacheState state;
        const GenericContextSnapshot steady_one = sample_at(100, true, 11);
        assert(policy::observe_pre_action_cache(state, false, false, &steady_one) ==
            PreActionCacheEvent::e_updated);
        assert(!state.prev_paused);
        assert(state.pause_epoch == 0);
        assert(state.latest.valid && state.latest.steady && state.latest.words[0] == 11);
        assert(state.last_steady.valid && state.last_steady.words[0] == 11);
        assert(state.last_steady.captured_at == steady_one.captured_at);

        const GenericContextSnapshot moving_two = sample_at(200, false, 22);
        assert(policy::observe_pre_action_cache(state, false, false, &moving_two) ==
            PreActionCacheEvent::e_updated);
        assert(state.latest.valid && !state.latest.steady && state.latest.words[0] == 22);
        assert(state.last_steady.words[0] == 11);
        assert(state.last_steady.captured_at == steady_one.captured_at);

        assert(policy::observe_pre_action_cache(state, true, false, nullptr) ==
            PreActionCacheEvent::e_froze_from_steady);
        assert(state.prev_paused);
        assert(state.pause_epoch == 1);
        assert(state.frozen.valid && state.frozen.steady);
        assert(state.frozen.frozen_from_steady);
        assert(state.frozen.words[0] == 11);
        assert(state.frozen.captured_at == steady_one.captured_at);
        assert(state.frozen.pause_epoch == 1 && state.frozen.frozen_epoch == 1);

        const GenericContextSnapshot steady_three = sample_at(300, true, 33);
        assert(policy::observe_pre_action_cache(state, false, false, &steady_three) ==
            PreActionCacheEvent::e_updated);
        assert(!state.prev_paused);
        assert(policy::observe_pre_action_cache(state, true, false, nullptr) ==
            PreActionCacheEvent::e_froze_from_steady);
        assert(state.pause_epoch == 2);
        assert(state.frozen.words[0] == 33);
        assert(state.frozen.captured_at == steady_three.captured_at);
        assert(state.frozen.pause_epoch == 2 && state.frozen.frozen_epoch == 2);

        PreActionCacheState fallback;
        const GenericContextSnapshot moving_only = sample_at(400, false, 44);
        assert(policy::observe_pre_action_cache(fallback, false, false, &moving_only) ==
            PreActionCacheEvent::e_updated);
        assert(!fallback.last_steady.valid);
        assert(policy::observe_pre_action_cache(fallback, true, false, nullptr) ==
            PreActionCacheEvent::e_froze_from_latest);
        assert(fallback.frozen.valid && !fallback.frozen.steady);
        assert(!fallback.frozen.frozen_from_steady);
        assert(fallback.frozen.words[0] == 44);
        assert(fallback.frozen.captured_at == moving_only.captured_at);
        assert(fallback.frozen.pause_epoch == 1 && fallback.frozen.frozen_epoch == 1);

        PreActionCacheState empty;
        assert(policy::observe_pre_action_cache(empty, true, false, nullptr) ==
            PreActionCacheEvent::e_froze_missing);
        assert(empty.prev_paused && empty.pause_epoch == 1);
        assert(!empty.frozen.valid);
    }

    void cache_rejects_pauses_and_panel_open_updates()
    {
        assert(!policy::pre_action_snapshot_should_collect(true, false));
        assert(!policy::pre_action_snapshot_should_collect(false, true));
        assert(policy::pre_action_snapshot_should_collect(false, false));

        PreActionCacheState state;
        const GenericContextSnapshot initial = sample_at(100, true, 11);
        assert(policy::observe_pre_action_cache(state, false, false, &initial) ==
            PreActionCacheEvent::e_updated);

        const GenericContextSnapshot open_sample = sample_at(200, true, 22);
        assert(policy::observe_pre_action_cache(state, false, true, &open_sample) ==
            PreActionCacheEvent::e_ignored);
        assert(state.latest.words[0] == 11);
        assert(state.last_steady.words[0] == 11);
        assert(state.latest.captured_at == initial.captured_at);
        assert(!state.prev_paused && state.pause_epoch == 0);

        assert(policy::observe_pre_action_cache(state, true, true, nullptr) ==
            PreActionCacheEvent::e_froze_from_steady);
        assert(state.prev_paused && state.pause_epoch == 1);
        assert(state.frozen.words[0] == 11);
        const GenericContextSnapshot frozen_before = state.frozen;
        const GenericContextSnapshot latest_before = state.latest;
        const GenericContextSnapshot steady_before = state.last_steady;

        const GenericContextSnapshot paused_sample = sample_at(300, true, 33);
        assert(policy::observe_pre_action_cache(state, true, false, &paused_sample) ==
            PreActionCacheEvent::e_ignored);
        assert(policy::observe_pre_action_cache(state, true, true, &paused_sample) ==
            PreActionCacheEvent::e_ignored);
        assert(state.pause_epoch == 1);
        assert(state.frozen.words[0] == frozen_before.words[0]);
        assert(state.frozen.captured_at == frozen_before.captured_at);
        assert(state.latest.words[0] == latest_before.words[0]);
        assert(state.last_steady.words[0] == steady_before.words[0]);
    }

    void epoch_consumption_and_invalidation_are_one_shot()
    {
        std::uint64_t last_consumed = 0;
        assert(!policy::try_consume_pause_epoch_value(last_consumed, 0));
        assert(last_consumed == 0);
        assert(policy::try_consume_pause_epoch_value(last_consumed, 1));
        assert(!policy::try_consume_pause_epoch_value(last_consumed, 1));
        assert(!policy::try_consume_pause_epoch_value(last_consumed, 0));
        assert(policy::try_consume_pause_epoch_value(last_consumed, 2));
        assert(!policy::try_consume_pause_epoch_value(last_consumed, 1));
        assert(!policy::try_consume_pause_epoch_value(last_consumed, 2));
        assert(policy::try_consume_pause_epoch_value(last_consumed, 9));
        assert(last_consumed == 9);
        assert(policy::try_consume_pause_epoch(last_consumed, 10));
        assert(!policy::try_consume_pause_epoch(last_consumed, 10));
        assert(last_consumed == 10);

        PreActionCacheState state;
        const GenericContextSnapshot steady = sample_at(100, true, 11);
        (void)policy::observe_pre_action_cache(state, false, false, &steady);
        (void)policy::observe_pre_action_cache(state, true, false, nullptr);
        assert(state.pause_epoch == 1);
        assert(state.frozen.valid);

        policy::invalidate_pre_action_cache(state);
        assert(state.pause_epoch == 0);
        assert(!state.prev_paused);
        assert(!state.latest.valid && !state.last_steady.valid && !state.frozen.valid);
        assert(state.latest.words.empty() && state.last_steady.words.empty() && state.frozen.words.empty());

        last_consumed = 0;
        assert(policy::try_consume_pause_epoch_value(last_consumed, 1));
        GenericContextSnapshot cleared = state.frozen;
        const Clock::time_point now{ std::chrono::milliseconds{ 10000 } };
        const auto admission = policy::admit_pre_action_snapshot(cleared, now, true, 0x14,
            reinterpret_cast<void const*>(0x1000), reinterpret_cast<void const*>(0x2000),
            reinterpret_cast<void const*>(0x4000));
        assert(!admission.ok);
        assert(admission.reason == "context-cache-missing");
    }

    void admission_checks_identity_steady_and_inclusive_age()
    {
        using namespace std::chrono_literals;
        const Clock::time_point now = Clock::time_point{} + 10000ms;
        const auto graph = reinterpret_cast<void const*>(0x1111);
        const auto behavior = reinterpret_cast<void const*>(0x2222);
        const auto root = reinterpret_cast<void const*>(0x3333);
        GenericContextSnapshot snapshot;
        snapshot.valid = true;
        snapshot.steady = true;
        snapshot.frozen_from_steady = true;
        snapshot.captured_at = now;
        snapshot.actor_form_id = 0x14;
        snapshot.graph_ptr = graph;
        snapshot.behavior_ptr = behavior;
        snapshot.root_3d = root;

        auto admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph, behavior, root);
        assert(admitted.ok && admitted.reason == "ok" && admitted.age_ms == 0);

        snapshot.valid = false;
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph, behavior, root);
        assert(!admitted.ok && admitted.reason == "context-cache-missing");
        snapshot.valid = true;

        admitted = policy::admit_pre_action_snapshot(snapshot, now, false, 0x14, graph, behavior, root);
        assert(!admitted.ok && admitted.reason == "context-not-paused");

        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x15, graph, behavior, root);
        assert(!admitted.ok && admitted.reason == "context-cache-stale-identity");
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14,
            reinterpret_cast<void const*>(0x1112), behavior, root);
        assert(!admitted.ok && admitted.reason == "context-cache-stale-identity");
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph,
            reinterpret_cast<void const*>(0x2223), root);
        assert(!admitted.ok && admitted.reason == "context-cache-stale-identity");
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph, behavior,
            reinterpret_cast<void const*>(0x3334));
        assert(!admitted.ok && admitted.reason == "context-cache-stale-identity");

        snapshot.frozen_from_steady = false;
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph, behavior, root);
        assert(!admitted.ok && admitted.reason == "context-cache-not-steady");
        snapshot.frozen_from_steady = true;
        snapshot.steady = false;
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph, behavior, root);
        assert(!admitted.ok && admitted.reason == "context-cache-not-steady");
        snapshot.steady = true;

        snapshot.captured_at = now + 50ms;
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph, behavior, root);
        assert(admitted.ok && admitted.age_ms == -50);
        snapshot.captured_at = now + 50ms + 1ns;
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph, behavior, root);
        assert(!admitted.ok && admitted.reason == "context-cache-age" && admitted.age_ms == -50);

        snapshot.captured_at = now - 1501ms;
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph, behavior, root);
        assert(admitted.ok && admitted.age_ms == 1501);
        snapshot.captured_at = now - 10000ms;
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph, behavior, root);
        assert(admitted.ok && admitted.age_ms == 10000);
        snapshot.captured_at = now - 10001ms;
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph, behavior, root);
        assert(!admitted.ok && admitted.reason == "context-cache-age" && admitted.age_ms == 10001);
        snapshot.captured_at = now - 10000ms - 1ns;
        admitted = policy::admit_pre_action_snapshot(snapshot, now, true, 0x14, graph, behavior, root);
        assert(!admitted.ok && admitted.reason == "context-cache-age" && admitted.age_ms == 10000);
    }

    void steady_quality_gate_uses_transitions_and_two_named_words()
    {
        const std::array<ActiveStateMachineSnapshot, 1> quiet{ { machine(nullptr, true, false) } };
        const std::array<ActiveStateMachineSnapshot, 1> moving{ { machine(nullptr, true, true) } };
        const std::array<std::int32_t, 4> words{ 0, 0, 5, -1 };

        assert(policy::steady_snapshot_quality({}, words, false, 0, false, 1));
        assert(policy::steady_snapshot_quality(quiet, words, true, 0, true, 1));
        assert(!policy::steady_snapshot_quality(moving, words, true, 0, true, 1));
        assert(!policy::steady_snapshot_quality(quiet, words, true, 2, true, 1));
        assert(!policy::steady_snapshot_quality(quiet, words, true, 0, true, 3));
        assert(!policy::steady_snapshot_quality(quiet, words, true, 0, true, 1, true));
        assert(policy::steady_snapshot_quality(quiet, words, true, -1, true, 99));
        assert(policy::steady_snapshot_quality(quiet, words, false, 2, false, 3));
        assert(policy::steady_snapshot_quality({}, {}, true, 0, true, 5));
    }

    void current_state_id_binding_is_one_based_and_get_only()
    {
        static_assert(policy::kCurrentStateIdFieldOffset == 0x80);
        static_assert(policy::kCurrentStateIdMemberOffset == 0x81);
        static_assert(policy::kBindingModeGet == 0);
        assert(policy::is_current_state_id_get_binding(0x81u, 0));
        assert(!policy::is_current_state_id_get_binding(0x80u, 0));
        assert(!policy::is_current_state_id_get_binding(0x81u, 1));
        assert(!policy::is_current_state_id_get_binding(0x81u, 2));
        assert(!policy::is_current_state_id_get_binding(0x81u, -1));
        assert(!policy::is_current_state_id_get_binding(0x82u, 0));
        assert(!policy::is_current_state_id_get_binding(0x181u, 0));
    }

    void scalar_words_filter_normalize_and_reject_mismatches()
    {
        const std::vector<std::int32_t> words{ 0, 5, -7, 42, 0x3F800000, 123, -9 };
        const std::vector<std::int8_t> types{ 0, 0, 1, 2, 3, 4, 5 };
        const auto plan = policy::plan_scalar_word_writes(words, types, words.size());
        assert(plan.ok && plan.reason == "ok");
        assert(plan.writes.size() == 6);
        assert(plan.skipped == 1);
        assert(plan.target_word_count == words.size());
        std::vector<std::int32_t> target(words.size(), -999);
        assert(policy::apply_scalar_word_writes(plan, target));
        const std::vector<std::int32_t> expected{ 0, 1, -7, 42, 0x3F800000, 123, -999 };
        assert(target == expected);

        const std::vector<std::int8_t> odd_types{ -1, 5, 6, 7, 4, 0, 0 };
        const auto odd_plan = policy::plan_scalar_word_writes(words, odd_types, words.size());
        assert(odd_plan.ok && odd_plan.writes.size() == 3 && odd_plan.skipped == 4);

        const auto short_types = policy::plan_scalar_word_writes(words,
            std::vector<std::int8_t>{ 0, 0, 0 }, words.size());
        assert(!short_types.ok && short_types.reason == "word-count-mismatch" && short_types.writes.empty());
        const auto wrong_target = policy::plan_scalar_word_writes(words, types, words.size() - 1);
        assert(!wrong_target.ok && wrong_target.reason == "word-count-mismatch");
        const auto empty_plan = policy::plan_scalar_word_writes(
            std::span<std::int32_t const>{}, std::span<std::int8_t const>{}, 0);
        assert(!empty_plan.ok && empty_plan.reason == "word-count-mismatch");

        std::vector<std::int32_t> untouched{ 1, 2, 3, 4, 5, 6 };
        const std::vector<std::int32_t> untouched_before = untouched;
        assert(!policy::apply_scalar_word_writes(plan, untouched));
        assert(untouched == untouched_before);

        policy::ScalarWordWritePlan malformed;
        malformed.ok = true;
        malformed.target_word_count = 2;
        malformed.writes = { { 0, 7 }, { 2, 9 } };
        std::vector<std::int32_t> guarded{ 4, 5 };
        assert(!policy::apply_scalar_word_writes(malformed, guarded));
        assert(guarded[0] == 4 && guarded[1] == 5);

        GenericContextSnapshot snapshot;
        snapshot.words = words;
        snapshot.variable_writable = { 1, 1, 1, 1, 1, 1, 0 };
        snapshot.variable_bool = { 1, 1, 0, 0, 0, 0, 0 };
        const auto snapshot_plan = policy::plan_snapshot_scalar_writes(snapshot, words.size());
        assert(snapshot_plan.ok && snapshot_plan.writes.size() == 6 && snapshot_plan.skipped == 1);
        snapshot.variable_bool.pop_back();
        const auto bad_snapshot_plan = policy::plan_snapshot_scalar_writes(snapshot, words.size());
        assert(!bad_snapshot_plan.ok && bad_snapshot_plan.reason == "word-count-mismatch");

        const std::array<std::int32_t, 3> lookup_words{ 5, 0, 7 };
        const std::array<std::uint8_t, 3> writable{ 1, 1, 0 };
        const std::array<std::uint8_t, 3> is_bool{ 1, 0, 0 };
        assert(policy::scalar_word_at(lookup_words, writable, is_bool, 0) == 1);
        assert(policy::scalar_word_at(lookup_words, writable, is_bool, 1) == 0);
        assert(!policy::scalar_word_at(lookup_words, writable, is_bool, 2).has_value());
        assert(!policy::scalar_word_at(lookup_words, writable, is_bool, -1).has_value());
        assert(!policy::scalar_word_at(lookup_words, writable, is_bool, 3).has_value());
        assert(!policy::scalar_word_at(lookup_words, writable, is_bool, 96).has_value());
        const std::array<std::uint8_t, 2> short_flags{ 1, 1 };
        assert(!policy::scalar_word_at(lookup_words, short_flags, is_bool, 0).has_value());
        assert(!policy::scalar_word_at(lookup_words, writable, short_flags, 0).has_value());
    }

    void intent_dobj_covers_all_branches_and_ignores_formid_values()
    {
        using Forms = std::array<std::uint32_t, 2>;
        const std::array<std::uint32_t, 5> ids{
            1u, 0x00000014u, 0x12345678u, 0x80000001u, 0xFEABCDEFu
        };
        for (const std::uint32_t held : ids)
        {
            assert(policy::infer_intent_dobj(Forms{ held, held }, Forms{ 0u, 0u }) == 68u);
            assert(policy::infer_intent_dobj(Forms{ 0u, 0u }, Forms{ held, held }) == 67u);
            assert(policy::infer_intent_dobj(Forms{ held, held }, Forms{ 0u, held }) == 68u);
            assert(policy::infer_intent_dobj(Forms{ held, held }, Forms{ held, 0u }) == 68u);
        }
        for (const std::uint32_t held : ids)
        {
            for (const std::uint32_t other : ids)
            {
                if (held == other)
                    continue;
                assert(!policy::infer_intent_dobj(Forms{ held, held }, Forms{ 0u, other }).has_value());
                assert(!policy::infer_intent_dobj(Forms{ held, held }, Forms{ other, 0u }).has_value());
                assert(!policy::infer_intent_dobj(Forms{ held, other }, Forms{ 0u, 0u }).has_value());
                assert(!policy::infer_intent_dobj(Forms{ 0u, 0u }, Forms{ held, other }).has_value());
                assert(!policy::infer_intent_dobj(Forms{ held, held }, Forms{ other, other }).has_value());
                assert(!policy::infer_intent_dobj(Forms{ held, other }, Forms{ other, held }).has_value());
                assert(policy::infer_intent_dobj(Forms{ held, held }, Forms{ other, held }) == 67u);
                assert(policy::infer_intent_dobj(Forms{ held, held }, Forms{ held, other }) == 67u);
            }
        }

        const auto sheath_right = policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0u, 0x222u });
        const auto sheath_left = policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0x111u, 0u });
        assert(sheath_right == 68u && sheath_left == 68u);

        const auto draw_right = policy::infer_intent_dobj(Forms{ 0u, 0x222u }, Forms{ 0x111u, 0x222u });
        const auto draw_left = policy::infer_intent_dobj(Forms{ 0x111u, 0u }, Forms{ 0x111u, 0x222u });
        const auto replace_right = policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0x333u, 0x222u });
        const auto replace_left = policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0x111u, 0x333u });
        assert(draw_right == 67u && draw_left == 67u);
        assert(replace_right == 67u && replace_left == 67u);

        assert(!policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0u, 0u }).has_value());
        assert(!policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0u, 0x333u }).has_value());
        assert(!policy::infer_intent_dobj(Forms{ 0u, 0u }, Forms{ 0x111u, 0x222u }).has_value());
        assert(!policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0x333u, 0x444u }).has_value());
        assert(!policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0x111u, 0x222u }).has_value());
        assert(!policy::infer_intent_dobj(Forms{ 0u, 0u }, Forms{ 0u, 0u }).has_value());
        assert(!policy::infer_intent_dobj(Forms{ 0u, 0x222u }, Forms{ 0u, 0x222u }).has_value());
        assert(!policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0u, 0x333u }).has_value());
        assert(!policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0x333u, 0u }).has_value());
        assert(!policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0x222u, 0x111u }).has_value());
        assert(!policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0x222u, 0x333u }).has_value());
        assert(!policy::infer_intent_dobj(Forms{ 0x111u, 0x222u }, Forms{ 0x333u, 0x111u }).has_value());

        for (const std::uint32_t held : ids)
        {
            for (const std::uint32_t other : ids)
            {
                for (const std::uint32_t replacement : ids)
                {
                    if (held == replacement)
                        continue;
                    assert(policy::infer_intent_dobj(Forms{ held, other }, Forms{ 0u, other }) == 68u);
                    assert(policy::infer_intent_dobj(Forms{ other, held }, Forms{ other, 0u }) == 68u);
                    assert(policy::infer_intent_dobj(Forms{ 0u, other }, Forms{ replacement, other }) == 67u);
                    assert(policy::infer_intent_dobj(Forms{ other, 0u }, Forms{ other, replacement }) == 67u);
                    assert(policy::infer_intent_dobj(Forms{ held, other }, Forms{ replacement, other }) == 67u);
                }
            }
        }
    }

    void restore_requires_same_slot_and_continuous_source()
    {
        using Forms = policy::HandForms;
        constexpr Forms pair{ 101, 101 };
        constexpr Forms other_pair{ 102, 102 };
        constexpr Forms left{ 0, 202 };
        constexpr Forms right{ 202, 0 };
        PreActionCacheState cache{};
        auto observe = [&](Forms forms, bool steady = true, std::uint32_t actor = 1u) {
            auto sample = sample_at(100, steady);
            sample.actor_form_id = actor;
            sample.hands_form = forms;
            policy::observe_pre_action_cache(cache, false, false, &sample);
        };
        auto freeze = [&]() {
            policy::observe_pre_action_cache(cache, true, false, nullptr);
            return cache.frozen;
        };
        auto intent = [](GenericContextSnapshot const& snapshot, Forms current) {
            return policy::infer_intent_dobj(snapshot.hands_form, current, snapshot.covered_forms);
        };

        observe(pair);
        assert(!intent(freeze(), left));
        observe(left);
        observe({}, false);
        observe(pair);
        observe(pair);
        const auto first = freeze();
        assert(first.covered_forms == left);
        assert(intent(first, left) == 68u);
        assert(!intent(first, right));
        assert(!intent(first, { 0, 303 }));
        assert(!intent(first, { 303, 202 }));
        assert(intent(first, {}) == 68u);
        observe(left);
        observe(pair);
        assert(intent(freeze(), left) == 68u);
        observe(other_pair);
        assert(!intent(freeze(), left));
        observe(right);
        observe(pair);
        assert(intent(freeze(), right) == 68u);
        observe(other_pair, false);
        observe(pair);
        assert(!intent(freeze(), right));
        observe({ 303, 202 });
        observe(pair);
        assert(intent(freeze(), left) == 68u);
        observe({});
        observe(pair);
        assert(!intent(freeze(), left));
        observe({ 101, 202 });
        observe(pair);
        assert(!intent(freeze(), left));
        observe(left);
        observe(pair, true, 2);
        assert(!intent(freeze(), left));
        observe(left);
        auto changed = sample_at(200, true);
        changed.actor_form_id = 1;
        changed.graph_ptr = reinterpret_cast<void const*>(0x9999);
        changed.hands_form = pair;
        policy::observe_pre_action_cache(cache, false, false, &changed);
        assert(!intent(freeze(), left));
        observe(left);
        policy::invalidate_pre_action_cache(cache);
        observe(pair);
        assert(!intent(freeze(), left));
    }

    void replay_index_preserves_entered_bit()
    {
        static_assert(policy::make_current_state_index_and_entered(0u, 0u) == 0u);
        static_assert(policy::make_current_state_index_and_entered(0u, 1u) == 1u);
        static_assert(policy::make_current_state_index_and_entered(3u, 0xFFFEu) == 6u);
        static_assert(policy::make_current_state_index_and_entered(3u, 0xFFFFu) == 7u);
        static_assert(policy::make_current_state_index_and_entered(2047u, 1u) == 4095u);
        assert(policy::make_current_state_index_and_entered(0u, 0u) == 0u);
        assert(policy::make_current_state_index_and_entered(0u, 1u) == 1u);
        assert(policy::make_current_state_index_and_entered(1u, 0u) == 2u);
        assert(policy::make_current_state_index_and_entered(1u, 1u) == 3u);
        assert(policy::make_current_state_index_and_entered(1u, 0xFFFEu) == 2u);
        assert(policy::make_current_state_index_and_entered(1u, 0xFFFFu) == 3u);
        assert(policy::make_current_state_index_and_entered(7u, 0u) == 14u);
        assert(policy::make_current_state_index_and_entered(7u, 1u) == 15u);
    }

    void state_machine_replay_plan_covers_all_actions()
    {
        const auto t0 = reinterpret_cast<void const*>(0x100);
        const auto t1 = reinterpret_cast<void const*>(0x110);
        const auto t2 = reinterpret_cast<void const*>(0x120);
        const auto t3 = reinterpret_cast<void const*>(0x130);
        const auto t4 = reinterpret_cast<void const*>(0x140);
        const auto t5 = reinterpret_cast<void const*>(0x150);
        const auto t6 = reinterpret_cast<void const*>(0x160);
        const auto t7 = reinterpret_cast<void const*>(0x170);
        const auto t8 = reinterpret_cast<void const*>(0x180);
        const auto t9 = reinterpret_cast<void const*>(0x190);
        const auto t10 = reinterpret_cast<void const*>(0x1A0);
        const auto t11 = reinterpret_cast<void const*>(0x1B0);

        std::vector<ActiveStateMachineSnapshot> sources{
            machine(t0, false, false, 10),
            machine(t1, true, true, 11),
            machine(t2, true, false, 12),
            machine(t3, true, false, 13),
            machine(t4, true, false, 14),
            machine(t5, true, false, 15),
            machine(t6, true, false, 16),
            machine(t7, true, false, 17),
            machine(t8, true, false, 18),
            machine(t9, true, false, 19),
            machine(t10, true, false, 20),
            machine(t11, true, false, 21),
        };
        sources[4].cs_var_bound = true;

        std::vector<PrivateStateMachineCandidate> candidates;
        candidates.push_back(candidate(t0, reinterpret_cast<void const*>(0x200), { { 0, 10 } }));
        candidates.push_back(candidate(t1, reinterpret_cast<void const*>(0x210), { { 0, 11 } }));
        candidates.push_back(candidate(t3, reinterpret_cast<void const*>(0x230), { { 0, 13 } }));
        candidates.push_back(candidate(t3, reinterpret_cast<void const*>(0x231), { { 0, 13 } }));
        candidates.push_back(candidate(t4, reinterpret_cast<void const*>(0x240), { { 0, 14 } }));
        candidates.push_back(candidate(t5, reinterpret_cast<void const*>(0x250), { { 0, 15 } },
            0, true));
        candidates.push_back(candidate(t6, reinterpret_cast<void const*>(0x260), { { 0, 60 } }));
        candidates.push_back(candidate(t7, reinterpret_cast<void const*>(0x270),
            { { 0, 17 }, { 1, 17 } }));
        candidates.push_back(candidate(t8, reinterpret_cast<void const*>(0x280),
            { { 0, 80 }, { 1, 18 } }, 0xFFFEu));
        candidates.push_back(candidate(t9, reinterpret_cast<void const*>(0x290),
            { { 0, 90 }, { 1, 91 }, { 2, 19 } }, 1u));
        candidates.push_back(candidate(t10, reinterpret_cast<void const*>(0x2A0),
            { { 3, 20 }, { 4, 21 } }, 0u));
        candidates.push_back(candidate(t10, reinterpret_cast<void const*>(0x2A0),
            { { 3, 20 } }, 0u));
        candidates.push_back(candidate(t11, reinterpret_cast<void const*>(0x2B0),
            std::vector<std::pair<std::int32_t, std::int32_t>>(2049, { 0, 21 })));

        const auto plan = policy::plan_state_machine_replay(sources, candidates);
        assert(plan.size() == sources.size());
        for (std::size_t index = 0; index < plan.size(); ++index)
            assert(plan[index].source_index == index);

        assert(plan[0].action == StateMachineReplayAction::e_skipped_inactive);
        assert(!plan[0].template_matched && plan[0].target_node_clone == nullptr);
        assert(!plan[0].write_current_state_id && !plan[0].write_current_state_index_and_entered);

        assert(plan[1].action == StateMachineReplayAction::e_skipped_transition);
        assert(!plan[1].write_current_state_id);

        assert(plan[2].action == StateMachineReplayAction::e_unmatched);
        assert(!plan[2].template_matched && plan[2].matching_private_clones == 0);

        assert(plan[3].action == StateMachineReplayAction::e_ambiguous);
        assert(plan[3].template_matched && plan[3].matching_private_clones == 2);
        assert(plan[3].target_node_clone == nullptr && !plan[3].dst_found);

        assert(plan[4].action == StateMachineReplayAction::e_cs_bound);
        assert(plan[4].template_matched && plan[4].target_node_clone ==
            reinterpret_cast<void const*>(0x240));
        assert(!plan[4].write_current_state_id);

        assert(plan[5].action == StateMachineReplayAction::e_cs_bound);
        assert(plan[5].target_node_clone == reinterpret_cast<void const*>(0x250));
        assert(!plan[5].write_current_state_index_and_entered);

        assert(plan[6].action == StateMachineReplayAction::e_bad_state);
        assert(plan[6].template_matched && !plan[6].dst_found);

        assert(plan[7].action == StateMachineReplayAction::e_ambiguous);
        assert(plan[7].template_matched && plan[7].matching_private_clones == 1);

        assert(plan[8].action == StateMachineReplayAction::e_replayed);
        assert(plan[8].template_matched && plan[8].dst_found);
        assert(plan[8].target_node_clone == reinterpret_cast<void const*>(0x280));
        assert(plan[8].target_state_id == 18 && plan[8].target_state_index == 1);
        assert(plan[8].write_current_state_id && plan[8].new_current_state_id == 18);
        assert(plan[8].write_current_state_index_and_entered);
        assert(plan[8].new_current_state_index_and_entered == 2);

        assert(plan[9].action == StateMachineReplayAction::e_replayed);
        assert(plan[9].target_state_index == 2 && plan[9].new_current_state_id == 19);
        assert(plan[9].new_current_state_index_and_entered == 5);

        assert(plan[10].action == StateMachineReplayAction::e_replayed);
        assert(plan[10].matching_private_clones == 1);
        assert(plan[10].target_node_clone == reinterpret_cast<void const*>(0x2A0));
        assert(plan[10].target_state_id == 20 && plan[10].target_state_index == 3);
        assert(plan[10].new_current_state_index_and_entered == 6);

        assert(plan[11].action == StateMachineReplayAction::e_bad_state);
        assert(plan[11].template_matched && plan[11].matching_private_clones == 1);

        const auto counts = policy::summarize_state_machine_replay(plan);
        assert(counts.source == 12);
        assert(counts.replayed == 3);
        assert(counts.cs_bound == 2);
        assert(counts.unmatched == 1);
        assert(counts.ambiguous == 2);
        assert(counts.bad_state == 2);
        assert(counts.transition_skipped == 1);
        assert(counts.inactive_skipped == 1);

        assert(std::string(policy::state_machine_replay_action_name(
            StateMachineReplayAction::e_replayed)) == "replayed");
        assert(std::string(policy::state_machine_replay_action_name(
            StateMachineReplayAction::e_cs_bound)) == "cs-bound-sync");
        assert(std::string(policy::state_machine_replay_action_name(
            StateMachineReplayAction::e_unmatched)) == "not-found");
        assert(std::string(policy::state_machine_replay_action_name(
            StateMachineReplayAction::e_skipped_inactive)) == "skipped-inactive");
        assert(std::string(policy::state_machine_replay_action_name(
            StateMachineReplayAction::e_skipped_transition)) == "skipped-transition");
        assert(std::string(policy::state_machine_replay_action_name(
            StateMachineReplayAction::e_ambiguous)) == "ambiguous");
        assert(std::string(policy::state_machine_replay_action_name(
            StateMachineReplayAction::e_bad_state)) == "bad-state");
    }
}

int main()
{
    struct Case
    {
        char const* name;
        void (*run)();
    };
    const std::array<Case, 11> cases{ {
        { "cache_rolls_and_freezes_steady_then_latest", cache_rolls_and_freezes_steady_then_latest },
        { "cache_rejects_pauses_and_panel_open_updates", cache_rejects_pauses_and_panel_open_updates },
        { "epoch_consumption_and_invalidation_are_one_shot", epoch_consumption_and_invalidation_are_one_shot },
        { "admission_checks_identity_steady_and_inclusive_age", admission_checks_identity_steady_and_inclusive_age },
        { "steady_quality_gate_uses_transitions_and_two_named_words", steady_quality_gate_uses_transitions_and_two_named_words },
        { "current_state_id_binding_is_one_based_and_get_only", current_state_id_binding_is_one_based_and_get_only },
        { "scalar_words_filter_normalize_and_reject_mismatches", scalar_words_filter_normalize_and_reject_mismatches },
        { "intent_dobj_covers_all_branches_and_ignores_formid_values", intent_dobj_covers_all_branches_and_ignores_formid_values },
        { "restore_requires_same_slot_and_continuous_source", restore_requires_same_slot_and_continuous_source },
        { "replay_index_preserves_entered_bit", replay_index_preserves_entered_bit },
        { "state_machine_replay_plan_covers_all_actions", state_machine_replay_plan_covers_all_actions },
    } };

    for (Case const& item : cases)
    {
        item.run();
        std::printf("PASS %s\n", item.name);
    }
    std::printf("pre-action context policy: %zu/%zu case groups passed\n", cases.size(), cases.size());
    return 0;
}
