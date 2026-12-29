//
// C-3B-GENCTX v1: engine-free policy for pre-action snapshots and generic context replay.
// Contract: docs/diagnostics/native-query-v250-contract-20261227/README.md §2.1, §2.3, §7.
//
#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    // CommonLibSSE layout facts (RE/H/hkbStateMachine.h and RE/H/hkbVariableBindingSet.h).
    // SyncBindings stores memberOffsets one-based, so currentStateID at +0x80 is bound as 0x81.
    inline constexpr std::size_t kCurrentStateIdFieldOffset = 0x80;
    inline constexpr std::uint32_t kCurrentStateIdMemberOffset = 0x81;
    inline constexpr std::int8_t kBindingModeGet = 0;
    static_assert(kCurrentStateIdMemberOffset == kCurrentStateIdFieldOffset + 1);

    inline constexpr std::size_t kMaxActiveStateMachines = 256;
    inline constexpr std::int32_t kMaxActiveNodes = 4096;
    inline constexpr std::int32_t kMaxPrivateStates = 2048;
    inline constexpr long long kMinSnapshotAgeMs = -50;
    inline constexpr long long kMaxSnapshotAgeMs = 10000;

    inline constexpr std::uint32_t kIntentActionDraw = 67;
    inline constexpr std::uint32_t kIntentActionSheath = 68;

    struct ActiveStateMachineSnapshot
    {
        void const* node_template{ nullptr };  // pairing key shared by source and private shell
        std::int32_t current_state_id{ 0 };
        bool is_active{ false };
        bool has_active_transitions{ false };
        bool cs_var_bound{ false };
        std::uint8_t start_state_mode{ 0 };
        std::int32_t sync_variable_index{ -1 };
        std::string name;
        bool captured{ false };       // all fields above were read from a readable machine
        std::int32_t state_count{ 0 };
    };

    struct GenericContextSnapshot
    {
        bool valid{ false };
        bool steady{ false };
        bool frozen_from_steady{ false };
        std::uint64_t pause_epoch{ 0 };   // on frozen: epoch that produced this freeze
        std::uint64_t frozen_epoch{ 0 };  // on frozen: same value as pause_epoch
        std::chrono::steady_clock::time_point captured_at{};

        std::uint32_t actor_form_id{ 0 };
        void const* graph_ptr{ nullptr };
        void const* behavior_ptr{ nullptr };
        void const* data_ptr{ nullptr };
        void const* root_3d{ nullptr };

        std::vector<std::int32_t> words;
        std::vector<std::uint8_t> variable_writable;  // m_type 0..4
        std::vector<std::uint8_t> variable_bool;      // m_type == BOOL(0)
        std::vector<ActiveStateMachineSnapshot> active_sms;
        std::array<std::uint32_t, 2> hands_form{ 0, 0 };  // (right, left)
        // Metadata only. Never replayed into graph words or state machines.
        std::array<std::uint32_t, 2> covered_forms{};

        std::int32_t log_trial{ 0 };
        std::int32_t log_trials{ 0 };

        std::int32_t active_nodes_count{ 0 };
        std::int32_t exact_state_machine_count{ 0 };
        bool state_machine_overflow{ false };
    };

    struct SnapshotAdmission
    {
        bool ok{ false };
        std::string reason;
        long long age_ms{ 0 };
    };

    [[nodiscard]] inline SnapshotAdmission admit_pre_action_snapshot(GenericContextSnapshot const& a_snapshot,
        std::chrono::steady_clock::time_point a_now, bool a_paused, std::uint32_t a_actor_id,
        void const* a_graph_ptr, void const* a_behavior_ptr, void const* a_root_3d)
    {
        const auto elapsed = a_now - a_snapshot.captured_at;
        const long long age_ms = static_cast<long long>(
            std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
        auto const refused = [&age_ms](char const* a_reason)
        {
            return SnapshotAdmission{ false, a_reason, age_ms };
        };

        if (!a_snapshot.valid)
            return refused("context-cache-missing");
        if (!a_paused)
            return refused("context-not-paused");
        if (a_snapshot.actor_form_id != a_actor_id || a_snapshot.graph_ptr != a_graph_ptr ||
            a_snapshot.behavior_ptr != a_behavior_ptr || a_snapshot.root_3d != a_root_3d)
            return refused("context-cache-stale-identity");
        if (!a_snapshot.frozen_from_steady || !a_snapshot.steady)
            return refused("context-cache-not-steady");
        if (elapsed < std::chrono::milliseconds{ kMinSnapshotAgeMs } ||
            elapsed > std::chrono::milliseconds{ kMaxSnapshotAgeMs })
            return refused("context-cache-age");
        return SnapshotAdmission{ true, "ok", age_ms };
    }

    struct PreActionCacheState
    {
        GenericContextSnapshot latest;
        GenericContextSnapshot last_steady;
        GenericContextSnapshot frozen;
        bool prev_paused{ false };
        std::uint64_t pause_epoch{ 0 };
    };

    enum class PreActionCacheEvent : std::uint8_t
    {
        e_ignored,
        e_updated,
        e_froze_from_steady,
        e_froze_from_latest,
        e_froze_missing
    };

    [[nodiscard]] constexpr bool pre_action_snapshot_should_collect(bool a_paused, bool a_panel_open) noexcept
    {
        return !a_paused && !a_panel_open;
    }

    using HandForms = std::array<std::uint32_t, 2>;

    [[nodiscard]] inline bool same_snapshot_source(GenericContextSnapshot const& previous,
        GenericContextSnapshot const& current) noexcept
    {
        return previous.actor_form_id == current.actor_form_id && previous.graph_ptr == current.graph_ptr &&
            previous.behavior_ptr == current.behavior_ptr && previous.data_ptr == current.data_ptr &&
            previous.root_3d == current.root_3d;
    }

    // The last steady asymmetric pair is evidence only for the immediately
    // following symmetric occupancy. A different symmetric pair breaks the chain.
    [[nodiscard]] inline HandForms covered_before_pair(GenericContextSnapshot const& previous,
        GenericContextSnapshot const& current) noexcept
    {
        const auto& hands = current.hands_form;
        if (!previous.valid || !previous.steady || !current.steady ||
            hands[0] == 0 || hands[0] != hands[1] || !same_snapshot_source(previous, current))
            return {};
        const auto& old = previous.hands_form;
        if (old == hands) return previous.covered_forms;
        if (old[0] == old[1] || old[0] == hands[0] || old[1] == hands[0]) return {};
        return old;
    }

    inline PreActionCacheEvent observe_pre_action_cache(PreActionCacheState& a_state, bool a_paused,
        bool a_panel_open, GenericContextSnapshot const* a_sample)
    {
        if (a_paused)
        {
            if (a_state.prev_paused)
                return PreActionCacheEvent::e_ignored;

            ++a_state.pause_epoch;
            a_state.prev_paused = true;
            if (a_state.last_steady.valid)
            {
                a_state.frozen = a_state.last_steady;
                a_state.frozen.valid = true;
                a_state.frozen.frozen_from_steady = true;
                a_state.frozen.pause_epoch = a_state.pause_epoch;
                a_state.frozen.frozen_epoch = a_state.pause_epoch;
                return PreActionCacheEvent::e_froze_from_steady;
            }
            if (a_state.latest.valid)
            {
                a_state.frozen = a_state.latest;
                a_state.frozen.valid = true;
                a_state.frozen.frozen_from_steady = false;
                a_state.frozen.pause_epoch = a_state.pause_epoch;
                a_state.frozen.frozen_epoch = a_state.pause_epoch;
                return PreActionCacheEvent::e_froze_from_latest;
            }
            a_state.frozen = {};
            a_state.frozen.pause_epoch = a_state.pause_epoch;
            a_state.frozen.frozen_epoch = a_state.pause_epoch;
            return PreActionCacheEvent::e_froze_missing;
        }

        a_state.prev_paused = false;
        if (a_panel_open || !a_sample || !a_sample->valid)
            return PreActionCacheEvent::e_ignored;

        if (a_state.last_steady.valid && !same_snapshot_source(a_state.last_steady, *a_sample))
            a_state.last_steady = {};
        // A transient departure from an established pair also invalidates its
        // restoration evidence, even if no new steady frame followed it yet.
        if (a_state.last_steady.hands_form != a_sample->hands_form)
            a_state.last_steady.covered_forms = {};
        a_state.latest = *a_sample;
        a_state.latest.covered_forms = covered_before_pair(a_state.last_steady, *a_sample);
        a_state.latest.valid = true;
        a_state.latest.frozen_from_steady = false;
        if (a_sample->steady)
        {
            a_state.last_steady = a_state.latest;
            a_state.last_steady.valid = true;
            a_state.last_steady.frozen_from_steady = false;
        }
        return PreActionCacheEvent::e_updated;
    }

    inline void invalidate_pre_action_cache(PreActionCacheState& a_state) noexcept
    {
        a_state = PreActionCacheState{};
    }

    [[nodiscard]] inline bool try_consume_pause_epoch_value(std::uint64_t& a_last_predicted_epoch,
        std::uint64_t a_pause_epoch) noexcept
    {
        if (a_pause_epoch <= a_last_predicted_epoch)
            return false;
        a_last_predicted_epoch = a_pause_epoch;
        return true;
    }

    [[nodiscard]] inline bool try_consume_pause_epoch(std::uint64_t& a_last_predicted_epoch,
        std::uint64_t a_pause_epoch) noexcept
    {
        return try_consume_pause_epoch_value(a_last_predicted_epoch, a_pause_epoch);
    }

    [[nodiscard]] inline bool is_current_state_id_get_binding(std::uint32_t a_member_offset,
        std::int8_t a_binding_mode) noexcept
    {
        return a_member_offset == kCurrentStateIdMemberOffset &&
            a_binding_mode == kBindingModeGet;
    }

    // Infers ActionDraw/ActionSheath from the zero/equality structure of the two hand-form
    // slots. Besides a single-hand transition that leaves the other slot fixed, a symmetric
    // occupied pair clearing to empty sheathes and an empty pair filling symmetrically draws.
    // A displaced item returning to its own slot also ends the paired occupancy.
    // Without that history other multi-slot changes stay ambiguous.
    [[nodiscard]] inline std::optional<std::uint32_t> infer_intent_dobj(
        HandForms const& a_pre, HandForms const& a_cur, HandForms const& covered = {}) noexcept
    {
        const bool pre_symmetric = a_pre[0] == a_pre[1] && a_pre[0] != 0;
        const bool cur_empty = a_cur[0] == 0 && a_cur[1] == 0;
        if (pre_symmetric && cur_empty)
            return std::optional<std::uint32_t>{ kIntentActionSheath };

        if (pre_symmetric && ((a_cur[0] == 0) != (a_cur[1] == 0)))
        {
            const std::size_t restored = a_cur[0] ? 0 : 1;
            if (covered[0] != covered[1] && covered[0] != a_pre[0] && covered[1] != a_pre[0] &&
                covered[restored] == a_cur[restored])
                return kIntentActionSheath;
        }

        const bool pre_empty = a_pre[0] == 0 && a_pre[1] == 0;
        const bool cur_symmetric = a_cur[0] == a_cur[1] && a_cur[0] != 0;
        if (pre_empty && cur_symmetric)
            return std::optional<std::uint32_t>{ kIntentActionDraw };

        bool one_draw = false;
        bool one_sheath = false;
        for (std::size_t hand = 0; hand < 2; ++hand)
        {
            const std::size_t other = 1 - hand;
            if (a_pre[other] != a_cur[other])
                continue;
            if (a_pre[hand] != 0 && a_cur[hand] == 0)
                one_sheath = true;
            else if (a_cur[hand] != 0 && a_cur[hand] != a_pre[hand])
                one_draw = true;
        }
        if (one_draw == one_sheath)
            return std::nullopt;
        return one_sheath ? std::optional<std::uint32_t>{ kIntentActionSheath } :
                            std::optional<std::uint32_t>{ kIntentActionDraw };
    }

    [[nodiscard]] inline bool steady_snapshot_quality(std::span<ActiveStateMachineSnapshot const> a_active_sms,
        std::span<std::int32_t const> a_words, bool a_has_is_equipping, std::int32_t a_is_equipping_index,
        bool a_has_is_unequipping, std::int32_t a_is_unequipping_index,
        bool a_state_machine_overflow = false) noexcept
    {
        if (a_state_machine_overflow)
            return false;
        for (ActiveStateMachineSnapshot const& machine : a_active_sms)
        {
            if (machine.has_active_transitions)
                return false;
        }
        auto const nonzero_word = [a_words](bool a_present, std::int32_t a_index) noexcept
        {
            if (!a_present || a_index < 0 || static_cast<std::size_t>(a_index) >= a_words.size())
                return false;
            return a_words[static_cast<std::size_t>(a_index)] != 0;
        };
        return !nonzero_word(a_has_is_equipping, a_is_equipping_index) &&
            !nonzero_word(a_has_is_unequipping, a_is_unequipping_index);
    }

    struct ScalarWordWrite
    {
        std::size_t index{ 0 };
        std::int32_t value{ 0 };
    };

    struct ScalarWordWritePlan
    {
        bool ok{ false };
        std::string reason;
        std::vector<ScalarWordWrite> writes;
        std::size_t skipped{ 0 };
        std::size_t target_word_count{ 0 };
    };

    [[nodiscard]] inline ScalarWordWritePlan plan_scalar_word_writes(
        std::span<std::int32_t const> a_source_words, std::span<std::int8_t const> a_variable_types,
        std::size_t a_target_word_count)
    {
        ScalarWordWritePlan plan;
        if (a_source_words.empty() || a_source_words.size() != a_variable_types.size() ||
            a_target_word_count != a_source_words.size())
        {
            plan.reason = "word-count-mismatch";
            return plan;
        }

        plan.ok = true;
        plan.reason = "ok";
        plan.target_word_count = a_target_word_count;
        plan.writes.reserve(a_source_words.size());
        for (std::size_t index = 0; index < a_source_words.size(); ++index)
        {
            const int type = static_cast<int>(a_variable_types[index]);
            if (type < 0 || type > 4)
            {
                ++plan.skipped;
                continue;
            }
            std::int32_t value = a_source_words[index];
            if (type == 0)
                value = value != 0 ? 1 : 0;
            plan.writes.push_back(ScalarWordWrite{ index, value });
        }
        return plan;
    }

    [[nodiscard]] inline ScalarWordWritePlan plan_snapshot_scalar_writes(
        GenericContextSnapshot const& a_snapshot, std::size_t a_target_word_count)
    {
        ScalarWordWritePlan plan;
        if (a_snapshot.words.empty() || a_snapshot.variable_writable.size() != a_snapshot.words.size() ||
            a_snapshot.variable_bool.size() != a_snapshot.words.size() ||
            a_target_word_count != a_snapshot.words.size())
        {
            plan.reason = "word-count-mismatch";
            return plan;
        }

        plan.ok = true;
        plan.reason = "ok";
        plan.target_word_count = a_target_word_count;
        plan.writes.reserve(a_snapshot.words.size());
        for (std::size_t index = 0; index < a_snapshot.words.size(); ++index)
        {
            if (!a_snapshot.variable_writable[index])
            {
                ++plan.skipped;
                continue;
            }
            std::int32_t value = a_snapshot.words[index];
            if (a_snapshot.variable_bool[index])
                value = value != 0 ? 1 : 0;
            plan.writes.push_back(ScalarWordWrite{ index, value });
        }
        return plan;
    }

    [[nodiscard]] inline bool apply_scalar_word_writes(ScalarWordWritePlan const& a_plan,
        std::span<std::int32_t> a_target_words) noexcept
    {
        if (!a_plan.ok || a_target_words.size() != a_plan.target_word_count)
            return false;
        for (ScalarWordWrite const& write : a_plan.writes)
        {
            if (write.index >= a_target_words.size())
                return false;
        }
        for (ScalarWordWrite const& write : a_plan.writes)
            a_target_words[write.index] = write.value;
        return true;
    }

    [[nodiscard]] inline std::optional<std::int32_t> scalar_word_at(std::span<std::int32_t const> a_words,
        std::span<std::uint8_t const> a_variable_writable, std::span<std::uint8_t const> a_variable_bool,
        std::ptrdiff_t a_index) noexcept
    {
        if (a_words.size() != a_variable_writable.size() || a_words.size() != a_variable_bool.size())
            return std::nullopt;
        if (a_index < 0 || static_cast<std::size_t>(a_index) >= a_words.size())
            return std::nullopt;
        const std::size_t index = static_cast<std::size_t>(a_index);
        if (!a_variable_writable[index])
            return std::nullopt;
        const std::int32_t value = a_words[index];
        return a_variable_bool[index] ? (value != 0 ? 1 : 0) : value;
    }

    enum class StateMachineReplayAction : std::uint8_t
    {
        e_unmatched,
        e_skipped_inactive,
        e_skipped_transition,
        e_ambiguous,
        e_cs_bound,
        e_bad_state,
        e_replayed
    };

    [[nodiscard]] constexpr char const* state_machine_replay_action_name(
        StateMachineReplayAction a_action) noexcept
    {
        switch (a_action)
        {
        case StateMachineReplayAction::e_unmatched: return "not-found";
        case StateMachineReplayAction::e_skipped_inactive: return "skipped-inactive";
        case StateMachineReplayAction::e_skipped_transition: return "skipped-transition";
        case StateMachineReplayAction::e_ambiguous: return "ambiguous";
        case StateMachineReplayAction::e_cs_bound: return "cs-bound-sync";
        case StateMachineReplayAction::e_bad_state: return "bad-state";
        case StateMachineReplayAction::e_replayed: return "replayed";
        }
        return "unknown";
    }

    struct PrivateStateMachineCandidate
    {
        void const* node_template{ nullptr };
        void const* node_clone{ nullptr };
        bool cs_var_bound{ false };
        std::uint16_t current_state_index_and_entered{ 0 };
        std::vector<std::pair<std::int32_t, std::int32_t>> states;  // (idx, stateID)
    };

    struct StateMachineReplayPlanItem
    {
        std::size_t source_index{ 0 };
        StateMachineReplayAction action{ StateMachineReplayAction::e_unmatched };
        bool template_matched{ false };  // at least one distinct private nodeClone matched
        bool dst_found{ false };         // exactly one stateID in that clone matched
        std::size_t matching_private_clones{ 0 };
        void const* node_template{ nullptr };
        void const* target_node_clone{ nullptr };
        std::int32_t source_state_id{ 0 };
        std::int32_t target_state_id{ -1 };
        std::int32_t target_state_index{ -1 };
        bool write_current_state_id{ false };
        bool write_current_state_index_and_entered{ false };
        std::int32_t new_current_state_id{ 0 };
        std::uint16_t new_current_state_index_and_entered{ 0 };
    };

    [[nodiscard]] constexpr std::uint16_t make_current_state_index_and_entered(
        std::uint32_t a_state_index, std::uint16_t a_old_value) noexcept
    {
        return static_cast<std::uint16_t>((a_state_index << 1) | (a_old_value & 1u));
    }

    [[nodiscard]] inline std::vector<StateMachineReplayPlanItem> plan_state_machine_replay(
        std::span<ActiveStateMachineSnapshot const> a_source_sms,
        std::span<PrivateStateMachineCandidate const> a_private_candidates)
    {
        std::vector<StateMachineReplayPlanItem> plan;
        plan.reserve(a_source_sms.size());
        for (std::size_t source_index = 0; source_index < a_source_sms.size(); ++source_index)
        {
            ActiveStateMachineSnapshot const& source = a_source_sms[source_index];
            StateMachineReplayPlanItem item;
            item.source_index = source_index;
            item.node_template = source.node_template;
            item.source_state_id = source.current_state_id;

            if (!source.is_active)
            {
                item.action = StateMachineReplayAction::e_skipped_inactive;
                plan.push_back(std::move(item));
                continue;
            }
            if (source.has_active_transitions)
            {
                item.action = StateMachineReplayAction::e_skipped_transition;
                plan.push_back(std::move(item));
                continue;
            }

            PrivateStateMachineCandidate const* matched = nullptr;
            std::vector<void const*> seen_clones;
            for (PrivateStateMachineCandidate const& candidate : a_private_candidates)
            {
                if (!source.node_template || candidate.node_template != source.node_template ||
                    !candidate.node_clone)
                    continue;
                bool seen = false;
                for (void const* clone : seen_clones)
                {
                    if (clone == candidate.node_clone)
                    {
                        seen = true;
                        break;
                    }
                }
                if (seen)
                    continue;
                seen_clones.push_back(candidate.node_clone);
                if (!matched)
                    matched = &candidate;
            }
            item.matching_private_clones = seen_clones.size();
            item.template_matched = !seen_clones.empty();
            if (seen_clones.empty())
            {
                item.action = StateMachineReplayAction::e_unmatched;
                plan.push_back(std::move(item));
                continue;
            }
            if (seen_clones.size() > 1)
            {
                item.action = StateMachineReplayAction::e_ambiguous;
                plan.push_back(std::move(item));
                continue;
            }

            item.target_node_clone = matched->node_clone;
            if (source.cs_var_bound || matched->cs_var_bound)
            {
                item.action = StateMachineReplayAction::e_cs_bound;
                plan.push_back(std::move(item));
                continue;
            }
            if (matched->states.empty() ||
                matched->states.size() > static_cast<std::size_t>(kMaxPrivateStates))
            {
                item.action = StateMachineReplayAction::e_bad_state;
                plan.push_back(std::move(item));
                continue;
            }

            std::size_t state_matches = 0;
            std::int32_t matched_state_index = -1;
            for (std::pair<std::int32_t, std::int32_t> const& state : matched->states)
            {
                if (state.second != source.current_state_id)
                    continue;
                if (state.first < 0 || state.first >= kMaxPrivateStates)
                    continue;
                ++state_matches;
                matched_state_index = state.first;
            }
            if (state_matches == 0)
            {
                item.action = StateMachineReplayAction::e_bad_state;
                plan.push_back(std::move(item));
                continue;
            }
            if (state_matches > 1)
            {
                item.action = StateMachineReplayAction::e_ambiguous;
                plan.push_back(std::move(item));
                continue;
            }

            item.action = StateMachineReplayAction::e_replayed;
            item.dst_found = true;
            item.target_state_id = source.current_state_id;
            item.target_state_index = matched_state_index;
            item.write_current_state_id = true;
            item.write_current_state_index_and_entered = true;
            item.new_current_state_id = source.current_state_id;
            item.new_current_state_index_and_entered = make_current_state_index_and_entered(
                static_cast<std::uint32_t>(matched_state_index), matched->current_state_index_and_entered);
            plan.push_back(std::move(item));
        }
        return plan;
    }

    struct StateMachineReplayCounts
    {
        std::size_t source{ 0 };
        std::size_t replayed{ 0 };
        std::size_t cs_bound{ 0 };
        std::size_t unmatched{ 0 };
        std::size_t ambiguous{ 0 };
        std::size_t bad_state{ 0 };
        std::size_t transition_skipped{ 0 };
        std::size_t inactive_skipped{ 0 };
    };

    [[nodiscard]] inline StateMachineReplayCounts summarize_state_machine_replay(
        std::span<StateMachineReplayPlanItem const> a_plan) noexcept
    {
        StateMachineReplayCounts counts;
        counts.source = a_plan.size();
        for (StateMachineReplayPlanItem const& item : a_plan)
        {
            switch (item.action)
            {
            case StateMachineReplayAction::e_replayed: ++counts.replayed; break;
            case StateMachineReplayAction::e_cs_bound: ++counts.cs_bound; break;
            case StateMachineReplayAction::e_unmatched: ++counts.unmatched; break;
            case StateMachineReplayAction::e_ambiguous: ++counts.ambiguous; break;
            case StateMachineReplayAction::e_bad_state: ++counts.bad_state; break;
            case StateMachineReplayAction::e_skipped_transition: ++counts.transition_skipped; break;
            case StateMachineReplayAction::e_skipped_inactive: ++counts.inactive_skipped; break;
            }
        }
        return counts;
    }
}
PLUGIN_NAMESPACE_END
