//
// Created by AmazingBuff on 2026/12/08.
//
#pragma once

#include "animation/behavior_graph/panel_clip_projection_policy.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph::panel_clip_projection
{
    // The 2026-12-07 retest contract asks for two isolated-graph runs that differ only in the
    // pre-written `iRightHandEquipped`. The world reaches the standing equip subtree with
    // 4/0 during a normal draw (v196: iRightHandType=4 already in place, iRightHandEquipped
    // still 0 when Mac_Equip activates, the draw handler writes 4 about 507 ms later), while
    // the projection writes 4/4 before dispatch. The static substitution says both produce
    // Weap_Equip_MSG[4] -> MacEquipMSG[0] -> Mac_Equip, so the A/B has to be run to find out
    // whether the early write changes anything at run time.
    enum class EquippedWriteMode : std::uint8_t
    {
        // Product default: iRightHandEquipped carries the weapon type, matching the state the
        // projection has shipped since v165. This is the "4/4" group.
        e_weapon_type,
        // The "4/0" group: iRightHandEquipped keeps whatever the source graph already holds.
        // On a sheathed source that is 0, which reproduces the pre-draw world values.
        e_observed
    };

    // Unknown text yields nullopt so a typo cannot silently pick a group mid-experiment; the
    // caller logs the observed string and keeps the product default.
    [[nodiscard]] inline std::optional<EquippedWriteMode> parse_equipped_write_mode(std::string_view a_text) noexcept
    {
        auto equal_ci = [](std::string_view a_left, std::string_view a_right) {
            if (a_left.size() != a_right.size()) return false;
            for (std::size_t i = 0; i < a_left.size(); ++i)
            {
                char const l = a_left[i] >= 'A' && a_left[i] <= 'Z' ? static_cast<char>(a_left[i] - 'A' + 'a') : a_left[i];
                if (l != a_right[i]) return false;
            }
            return true;
        };
        // `zero` is accepted as a spelling of the observed group because the group is defined by
        // the source's pre-draw value, which the test contract pins to 0. If a run starts with a
        // non-zero source word the log shows `observed` and the run is not a clean 4/0 group.
        if (equal_ci(a_text, "observed") || equal_ci(a_text, "zero") || equal_ci(a_text, "0"))
            return EquippedWriteMode::e_observed;
        if (equal_ci(a_text, "weapon-type") || equal_ci(a_text, "weapontype") || equal_ci(a_text, "type") ||
            equal_ci(a_text, "1") || a_text.empty())
            return EquippedWriteMode::e_weapon_type;
        return std::nullopt;
    }

    [[nodiscard]] inline char const* equipped_write_mode_name(EquippedWriteMode a_mode) noexcept
    {
        switch (a_mode)
        {
        case EquippedWriteMode::e_observed: return "observed";
        case EquippedWriteMode::e_weapon_type: return "weapon-type";
        }
        return "weapon-type";
    }

    // The value to write into iRightHandEquipped for this trial. `a_observed` is the source
    // graph's own word at setup time, already narrowed by the caller for bool variables.
    [[nodiscard]] inline std::int32_t equipped_write_value(EquippedWriteMode a_mode, std::int32_t a_observed,
        std::int32_t a_weapon_type) noexcept
    {
        return a_mode == EquippedWriteMode::e_observed ? a_observed : a_weapon_type;
    }

    // The nine-state machine in 0_master is titled Default_State in the HKX dump and appears as
    // Default_Behavior at run time. The retest contract names it as the instance to sample, so
    // the lookup is a literal name match and nothing else.
    inline constexpr std::string_view Default_Behavior_Name = "Default_Behavior";

    // One sample of the state machine that owns the equip transition. +0x80 is currentStateID,
    // +0x102 packs the state index with the entered bit, and +0x7C is the sync variable index
    // the engine resolves against the character's root graph before writing the synced word.
    struct StateMachineSample
    {
        bool found{ false };
        std::int32_t current_state_id{ 0 };
        std::int32_t start_state_id{ 0 };
        std::int32_t previous_state_id{ 0 };
        std::int32_t state_index{ 0 };
        bool entered{ false };
        std::int32_t sync_variable_index{ -1 };
        bool is_active{ false };
        std::int32_t state_count{ 0 };
    };

    // Mirror of the native layout. Reading through CommonLibSSE would be equivalent; this stays a
    // free function so the contract that the sentinel state 10 is Weap_Equip_State can be tested
    // without an engine instance.
    [[nodiscard]] inline StateMachineSample read_state_machine_sample(bool a_found, std::int32_t a_current_state_id,
        std::int32_t a_start_state_id, std::int32_t a_previous_state_id, std::uint16_t a_index_and_entered,
        std::int32_t a_sync_variable_index, bool a_is_active, std::int32_t a_state_count) noexcept
    {
        StateMachineSample sample{};
        sample.found = a_found;
        if (!a_found) return sample;
        sample.current_state_id = a_current_state_id;
        sample.start_state_id = a_start_state_id;
        sample.previous_state_id = a_previous_state_id;
        // bit0 is the "entered" flag; the state index is the remaining high bits.
        sample.entered = (a_index_and_entered & 0x1u) != 0;
        sample.state_index = static_cast<std::int32_t>(a_index_and_entered >> 1);
        sample.sync_variable_index = a_sync_variable_index;
        sample.is_active = a_is_active;
        sample.state_count = a_state_count;
        return sample;
    }

    // The equip branch lives at state 10 of the nine-state machine. Distinguishing "the private
    // graph never entered it" from "it entered and rolled back on the first update" is the whole
    // point of sampling this word at every checkpoint.
    [[nodiscard]] inline bool state_machine_in_equip_state(StateMachineSample const& a_sample) noexcept
    {
        return a_sample.found && a_sample.current_state_id == Weap_Equip_State_Id;
    }

    inline constexpr std::int32_t MT_Behavior_State_Id = 0;
    inline constexpr std::array<std::int32_t, 3> Reachable_Equip_Source_States{ MT_Behavior_State_Id, 1, 12 };

    [[nodiscard]] inline std::span<std::int32_t const> reachable_equip_source_states() noexcept
    {
        return Reachable_Equip_Source_States;
    }

    [[nodiscard]] inline bool state_machine_can_reach_equip(StateMachineSample const& a_sample) noexcept
    {
        return a_sample.found &&
            std::ranges::find(Reachable_Equip_Source_States, a_sample.current_state_id) !=
                Reachable_Equip_Source_States.end();
    }

    // Journal of what the state word did across the checkpoints, so a single line can say whether
    // the transition held, rolled back, or never fired.
    enum class StateMachineOutcome : std::uint8_t
    {
        e_absent,
        e_never_entered,
        e_held,
        e_rolled_back,
        e_settled_after_entry
    };

    // a_entered_equip: the machine was seen in Weap_Equip_State at some checkpoint.
    // a_left_equip: after entering, a later checkpoint saw it outside that state. Tracking the
    // exit separately is required: the 2026-12-08 run reached state 10 at after-dispatch and was
    // back at 0 at after-update-1, and an entry-only rule reported `held` for it.
    [[nodiscard]] inline StateMachineOutcome classify_state_machine_outcome(bool a_found, bool a_entered_equip,
        bool a_left_equip, std::int32_t a_last_state, bool unequip = false) noexcept
    {
        if (!a_found) return StateMachineOutcome::e_absent;
        if (!a_entered_equip) return StateMachineOutcome::e_never_entered;
        if (!a_left_equip) return StateMachineOutcome::e_held;
        return a_last_state == MT_Behavior_State_Id && !unequip ? StateMachineOutcome::e_rolled_back :
            StateMachineOutcome::e_settled_after_entry;
    }

    [[nodiscard]] inline char const* state_machine_outcome_name(StateMachineOutcome a_outcome) noexcept
    {
        switch (a_outcome)
        {
        case StateMachineOutcome::e_absent: return "absent";
        case StateMachineOutcome::e_never_entered: return "never-entered";
        case StateMachineOutcome::e_held: return "held";
        case StateMachineOutcome::e_rolled_back: return "rolled-back";
        case StateMachineOutcome::e_settled_after_entry: return "settled-after-entry";
        }
        return "absent";
    }

    // hkbManualSelectorGenerator carries the requested index at +0x58 and the effective index at
    // +0x59. The binding member offset is 0x59 (one-based -> byte at +0x58), which is why reading
    // an int32 at +0x58 returned a two-byte splice (1028 in the old mace probe).
    struct SelectorIndexSample
    {
        bool found{ false };
        std::int32_t requested{ -1 };
        std::int32_t effective{ -1 };
        std::int32_t generator_count{ 0 };
        // Whether the effective index points at a different generator than it did before. The
        // A/B signal that matters: a selector only asks for an active-node rebuild when it does.
        bool changed{ false };
    };

    [[nodiscard]] inline SelectorIndexSample read_selector_index_sample(bool a_found, std::int32_t a_requested,
        std::int32_t a_effective, std::int32_t a_generator_count, std::int32_t a_previous_effective) noexcept
    {
        SelectorIndexSample sample{};
        sample.found = a_found;
        if (!a_found) return sample;
        sample.requested = a_requested;
        sample.effective = a_effective;
        sample.generator_count = a_generator_count;
        sample.changed = a_previous_effective >= 0 && a_effective != a_previous_effective;
        return sample;
    }

    // The retest table asks for the effective index pair at both selector levels. A single line
    // per level keeps the A/B diff readable instead of dumping every generator.
    [[nodiscard]] inline bool selector_selected_expected_branch(SelectorIndexSample const& a_sample,
        std::int32_t a_expected) noexcept
    {
        return a_sample.found && a_sample.effective == a_expected;
    }

    // v200: the first drive step rolls the outer nine-state machine from Weap_Equip_State(10)
    // back to 0. Two mechanisms fit that observation, and they need different fixes:
    //   - the machine instance is replaced during the step (active-tree rebuild starting from
    //     startStateID=0), or
    //   - the same instance commits 0 itself (an event drained inside the step).
    // The 2026-12-08 A/B excluded the input words, so the question is purely which path runs.
    // Identity is the nodeClone pointer: a different pointer holding 0 and the same pointer
    // holding 0 are different mechanisms.
    //
    // The queue hash rides along because 63602 sets the shell's +0x243 and 63583 clears the
    // event queue's cursor and count when it observes that flag. A queue that changes state
    // between two boundaries is the one observable signature of that branch.
    struct MachineIdentitySample
    {
        bool found{ false };
        std::uintptr_t instance{ 0 };  // hkbStateMachine node clone
        std::uintptr_t authored{ 0 };  // the node template it was cloned from
        std::int32_t state_id{ 0 };
        std::int32_t state_index{ 0 };
        bool entered{ false };
        bool is_active{ false };
        std::size_t active_nodes{ 0 };
        std::uint64_t queue_hash{ 0 };
        bool queue_hashed{ false };
        bool queue_changed{ false };
    };

    [[nodiscard]] inline MachineIdentitySample read_machine_identity_sample(bool a_found, std::uintptr_t a_instance,
        std::uintptr_t a_authored, std::int32_t a_state_id, std::uint16_t a_index_and_entered, bool a_is_active,
        std::size_t a_active_nodes, std::uint64_t a_queue_hash, bool a_queue_hashed,
        std::uint64_t a_previous_queue_hash, bool a_previous_queue_valid) noexcept
    {
        MachineIdentitySample sample{};
        sample.found = a_found;
        if (!a_found) return sample;
        sample.instance = a_instance;
        sample.authored = a_authored;
        sample.state_id = a_state_id;
        // Same packing as StateMachineSample: bit0 entered, high bits index.
        sample.entered = (a_index_and_entered & 0x1u) != 0;
        sample.state_index = static_cast<std::int32_t>(a_index_and_entered >> 1);
        sample.is_active = a_is_active;
        sample.active_nodes = a_active_nodes;
        sample.queue_hash = a_queue_hash;
        sample.queue_hashed = a_queue_hashed;
        sample.queue_changed = a_queue_hashed && a_previous_queue_valid && a_queue_hash != a_previous_queue_hash;
        return sample;
    }

    // Leaving the transition state is not by itself a failure: the same exit is how a run
    // completes. The Default_State transition table in the v5 HKX dump gives the only
    // legitimate successor per outer state, so "left 10" must be read against its target:
    //   10 Weap_Equip_State    -> 1  Weap_Readied_State (WeapEquip_Out / WeapEquip_OutMoving)
    //   11 Magic_Equip_State   -> 2  Magic_Readied_State, or 1 on the left-hand MLh branch
    //   12 Weap_Unequip_State  -> 0  MT_Behavior_State  (Unequip_Out / Unequip_OutMoving)
    //   13 Magic_Unequip_State -> 0  MT_Behavior_State  (Magic_Unequip_Out)
    // The same state id therefore means opposite things per domain: 0 completes an unequip and
    // reverts an equip. Judging by the exit alone cannot tell them apart.
    [[nodiscard]] inline bool is_completion_successor(std::int32_t a_outer_state, std::int32_t a_target) noexcept
    {
        switch (a_outer_state)
        {
        case Weap_Equip_State_Id: return a_target == 1;
        case Magic_Equip_State_Id: return a_target == 2 || a_target == 1;
        case Weap_Unequip_State_Id:
        case Magic_Unequip_State_Id: return a_target == MT_Behavior_State_Id;
        default: return false;
        }
    }

    enum class RollbackPath : std::uint8_t
    {
        e_unknown,
        e_never_entered,
        e_held,
        e_absent,
        e_instance_replaced,
        // v205: the single `same-instance-wrote` value hid the difference between a run that
        // completed and one that reverted, because both commit on the clone we already had.
        // The mechanism (same clone vs rebuilt) and the outcome (completed vs reverted) are
        // separate questions, so the outcome gets its own value here.
        e_same_instance_completed,
        e_same_instance_reverted
    };

    [[nodiscard]] inline char const* rollback_path_name(RollbackPath a_path) noexcept
    {
        switch (a_path)
        {
        case RollbackPath::e_never_entered: return "never-entered";
        case RollbackPath::e_held: return "held";
        case RollbackPath::e_absent: return "instance-absent";
        case RollbackPath::e_instance_replaced: return "instance-replaced";
        case RollbackPath::e_same_instance_completed: return "same-instance-completed";
        case RollbackPath::e_same_instance_reverted: return "same-instance-reverted";
        case RollbackPath::e_unknown: return "unknown";
        }
        return "unknown";
    }

    // Index of the last sample still in the transition state, the first sample after it, where
    // it went, and whether the queue header moved anywhere in between. Indices let the log name
    // the boundary instead of forcing a diff across six rows.
    struct RollbackVerdict
    {
        RollbackPath path{ RollbackPath::e_unknown };
        std::size_t entered_index{ 0 };
        std::size_t exited_index{ 0 };
        bool queue_changed{ false };
        // -1 when the trace never left the outer state, so a held run cannot be mistaken for a
        // completed one whose target happened to be the last sample.
        std::int32_t exited_state{ -1 };
        bool completed{ false };
    };

    [[nodiscard]] inline RollbackVerdict classify_substep_rollback(
        std::span<MachineIdentitySample const> a_samples, std::int32_t a_outer_state = Weap_Equip_State_Id) noexcept
    {
        RollbackVerdict verdict{};
        if (a_samples.empty()) return verdict;
        std::size_t entered = a_samples.size();
        for (std::size_t i = 0; i < a_samples.size(); ++i)
            if (a_samples[i].found && a_samples[i].state_id == a_outer_state)
            {
                entered = i;
                break;
            }
        if (entered == a_samples.size())
        {
            verdict.path = RollbackPath::e_never_entered;
            return verdict;
        }
        verdict.entered_index = entered;

        const auto any_queue_change = [&a_samples](std::size_t a_from, std::size_t a_to)
        {
            for (std::size_t i = a_from; i <= a_to; ++i)
                if (a_samples[i].queue_changed) return true;
            return false;
        };

        for (std::size_t i = entered + 1; i < a_samples.size(); ++i)
        {
            if (a_samples[i].found && a_samples[i].state_id == a_outer_state) continue;
            verdict.exited_index = i;
            verdict.queue_changed = any_queue_change(entered, i);
            // A missing instance is its own outcome: the machine left the active set entirely,
            // which a state word alone cannot distinguish from a write.
            if (!a_samples[i].found) verdict.path = RollbackPath::e_absent;
            else
            {
                verdict.exited_state = a_samples[i].state_id;
                verdict.completed = is_completion_successor(a_outer_state, a_samples[i].state_id);
                if (a_samples[i].instance != a_samples[entered].instance)
                    verdict.path = RollbackPath::e_instance_replaced;
                else
                    verdict.path = verdict.completed
                        ? RollbackPath::e_same_instance_completed : RollbackPath::e_same_instance_reverted;
            }
            return verdict;
        }
        verdict.queue_changed = any_queue_change(entered, a_samples.size() - 1);
        verdict.path = RollbackPath::e_held;
        return verdict;
    }

    // Compact per-boundary traces so one log line carries all five boundaries. State ids join
    // with '>'; an absent sample is '-'. The instance trace carries exactly one character per
    // boundary - no separator, because every token is a single character - so it lines up
    // index-for-index with the state items: '1' is the baseline, '=' the same pointer as the
    // previous boundary, '!' a different one, '+' a machine that came back after an absence,
    // '-' an absent machine. Read side by side, a state drop next to '=' is a commit on the
    // instance we already had while the same drop next to '!' is a replacement.
    [[nodiscard]] inline std::span<char const> format_state_trace(std::span<MachineIdentitySample const> a_samples,
        std::span<char> a_out) noexcept
    {
        std::size_t used = 0;
        for (std::size_t i = 0; i < a_samples.size(); ++i)
        {
            if (i != 0)
            {
                if (used + 1 >= a_out.size()) break;
                a_out[used++] = '>';
            }
            MachineIdentitySample const& sample = a_samples[i];
            if (!sample.found)
            {
                if (used + 1 >= a_out.size()) break;
                a_out[used++] = '-';
                continue;
            }
            const std::int32_t value = sample.state_id;
            // Bound to three digits: every state id in 0_Master is below 100, and a negative id
            // would mean a misread rather than a real state.
            if (value < 0 || value > 999)
            {
                if (used + 1 >= a_out.size()) break;
                a_out[used++] = '?';
                continue;
            }
            char digits[4]{};
            std::size_t count = 0;
            std::int32_t rest = value;
            do
            {
                digits[count++] = static_cast<char>('0' + rest % 10);
                rest /= 10;
            } while (rest > 0);
            if (used + count >= a_out.size()) break;
            for (std::size_t d = 0; d < count; ++d) a_out[used++] = digits[count - 1 - d];
        }
        if (used < a_out.size()) a_out[used] = '\0';
        return { a_out.data(), used };
    }

    [[nodiscard]] inline std::span<char const> format_instance_trace(std::span<MachineIdentitySample const> a_samples,
        std::span<char> a_out) noexcept
    {
        std::size_t used = 0;
        for (std::size_t i = 0; i < a_samples.size(); ++i)
        {
            if (used + 1 >= a_out.size()) break;
            MachineIdentitySample const& sample = a_samples[i];
            if (!sample.found) a_out[used++] = '-';
            else if (i == 0) a_out[used++] = '1';
            else if (!a_samples[i - 1].found) a_out[used++] = '+';
            else a_out[used++] = sample.instance == a_samples[i - 1].instance ? '=' : '!';
        }
        if (used < a_out.size()) a_out[used] = '\0';
        return { a_out.data(), used };
    }

    // v202: 63602 takes (shell, target). Its prologue keeps them separate - r13 = rcx (shell),
    // rsi = rdx (target) - and the two fields it writes live on different objects:
    //   0xBB4CBC  mov byte [r13+0x243], 1        ; the shell's "zero-time pass" flag
    //   0xBB62AE  cmp qword [r13+0x208], 0       ; is the SHELL's graph loaded?
    //   0xBB6371  mov rax, [r13+0x208]           ; and the target graph comes from the shell
    //   0xBB6378  mov byte [rax+0x12e], 1        ; updateActiveNodes on that graph
    //   0xBB63B8  call 63587 (dt=0)              ; internal zero-time update
    //   0xBB63BD  mov byte [r13+0x243], 0        ; flag reset
    //   0xBB63C8  call 63584                     ; output counters reset
    // The signed-off independent-graph recipe passes a freshly constructed empty shell and the
    // target separately; the projection has been passing one object for both. Merging them makes
    // +0x243 (a shell field) and +0x12e (a graph field) the same object, so the branch that is
    // meant to be skipped for an empty shell instead runs the full tail on the real graph.
    // v202 exposes the two shapes as an A/B so one session can compare them.
    enum class PipelineShellMode : std::uint8_t
    {
        // The shipped shape: pipeline(&shell, &shell).
        e_shared,
        // The independent-graph recipe: pipeline(&empty_shell, graph).
        e_separate
    };

    [[nodiscard]] inline std::optional<PipelineShellMode> parse_pipeline_shell_mode(std::string_view a_text) noexcept
    {
        auto equal_ci = [](std::string_view a_left, std::string_view a_right) {
            if (a_left.size() != a_right.size()) return false;
            for (std::size_t i = 0; i < a_left.size(); ++i)
            {
                char const l = a_left[i] >= 'A' && a_left[i] <= 'Z' ? static_cast<char>(a_left[i] - 'A' + 'a') : a_left[i];
                if (l != a_right[i]) return false;
            }
            return true;
        };
        // v202 run1 settled this: `separate` is the correct shape. The merged form made 63602's
        // tail reset the real graph (state 10 -> 0, active 111 -> 97, queue cleared); the separate
        // form leaves the target alone and it stays in Weap_Equip_State with bIsInMT cleared the
        // way the world does it. `shared` stays reachable for reproducing the old failure.
        if (equal_ci(a_text, "shared") || equal_ci(a_text, "one")) return PipelineShellMode::e_shared;
        if (equal_ci(a_text, "separate") || equal_ci(a_text, "two") || equal_ci(a_text, "recipe") || a_text.empty())
            return PipelineShellMode::e_separate;
        return std::nullopt;
    }

    [[nodiscard]] inline char const* pipeline_shell_mode_name(PipelineShellMode a_mode) noexcept
    {
        switch (a_mode)
        {
        case PipelineShellMode::e_separate: return "separate";
        case PipelineShellMode::e_shared: return "shared";
        }
        return "shared";
    }

    // v201: the event queue holds the pending events 63583 drains. 63583's clear branch is the
    // whole reason the first step resets, and the only missing datum is what it discards, so the
    // ring is read just before that branch runs.
    //
    // Layout taken from the AE 1.6.1170 disassembly (unpacked image, RVAs):
    //   0xBB04AE  cmp byte ptr [rcx + 0x243], r15b    ; shell flag set by 63602 at 0xBB4CBC
    //   0xBB04B7  mov qword ptr [rbx + 0x0C], r15     ; cursor  := 0
    //   0xBB04BB  mov dword ptr [rbx + 0x14], r15d    ; count   := 0
    //   0xAB3150  movsxd rdx, dword ptr [rbx + 0x0C]  ; drain: cursor
    //   0xAB3154  mov rax, qword ptr [rbx]            ;        array base
    //   0xAB315B  movups xmm0, [rax + rcx*8]          ;        0x18-byte element, index*3*8
    //   0xAB3168  cmp eax, dword ptr [rbx + 8]        ;        capacity, wraparound
    //   0xAB3174  dec dword ptr [rbx + 0x14]          ;        count--
    //   0xAB317D  mov dword ptr [rbx + 0x0C], eax     ;        cursor++
    //   0xAB3189  mov eax, dword ptr [rsp + 0x20]     ; element +0x00 is the event id
    // The element is hkbEvent: {u32 id, u32 pad, hkRefPtr payload, hkbNode* sender}. Only id is
    // retained here; payload/sender identity is not needed to answer "was it our WeapEquip".
    inline constexpr std::size_t Event_Queue_Array_Offset = 0x00;
    inline constexpr std::size_t Event_Queue_Capacity_Offset = 0x08;
    inline constexpr std::size_t Event_Queue_Cursor_Offset = 0x0C;
    inline constexpr std::size_t Event_Queue_Count_Offset = 0x14;
    inline constexpr std::size_t Event_Queue_Element_Stride = 0x18;
    // A bounded ring read: the drain itself processes at most five events per call
    // (0xBB04E6 `cmp di, 5`), and anything beyond this budget is reported rather than hidden.
    inline constexpr std::size_t Event_Queue_Element_Limit = 16;

    struct EventQueueSnapshot
    {
        bool found{ false };
        bool readable{ false };
        std::int32_t count{ -1 };
        std::int32_t cursor{ -1 };
        std::int32_t capacity{ -1 };
        std::size_t retained{ 0 };
        std::array<std::int32_t, Event_Queue_Element_Limit> ids{};
        // True when the ring held more entries than the retained budget; the count still says how
        // many there were, so a truncated list is visible instead of looking complete.
        bool truncated{ false };
        // Set when the id array itself looked implausible (non-positive capacity, cursor outside
        // the ring, count above capacity). The header is then quoted for diagnosis only.
        bool implausible{ false };
    };

    // a_ids holds the ids the caller managed to read, in ring order starting at the cursor.
    [[nodiscard]] inline EventQueueSnapshot read_event_queue_snapshot(bool a_found, std::int32_t a_count,
        std::int32_t a_cursor, std::int32_t a_capacity, std::span<std::int32_t const> a_ids) noexcept
    {
        EventQueueSnapshot snapshot{};
        snapshot.found = a_found;
        if (!a_found) return snapshot;
        snapshot.count = a_count;
        snapshot.cursor = a_cursor;
        snapshot.capacity = a_capacity;
        snapshot.retained = std::min(a_ids.size(), Event_Queue_Element_Limit);
        for (std::size_t i = 0; i < snapshot.retained; ++i) snapshot.ids[i] = a_ids[i];
        snapshot.truncated = a_ids.size() > snapshot.retained;
        // hkArray-style ring: count is how many are pending, cursor indexes the next element and
        // must sit inside [0, capacity). A zero-capacity ring with pending events cannot be real.
        snapshot.implausible = a_capacity <= 0 || a_count < 0 || a_count > a_capacity ||
            (a_count > 0 && (a_cursor < 0 || a_cursor >= a_capacity));
        snapshot.readable = !snapshot.implausible && a_count >= 0;
        return snapshot;
    }

    // The question the round asks: does the discarded queue carry our own WeapEquip? Event ids
    // come from the graph's own table, and WeapEquip is id 2 in every dump recorded so far.
    inline constexpr std::int32_t Weap_Equip_Event_Id = 2;

    [[nodiscard]] inline bool snapshot_holds_event(EventQueueSnapshot const& a_snapshot,
        std::int32_t a_event_id) noexcept
    {
        if (!a_snapshot.readable) return false;
        const std::size_t limit = std::min(a_snapshot.retained, Event_Queue_Element_Limit);
        for (std::size_t i = 0; i < limit; ++i)
            if (a_snapshot.ids[i] == a_event_id) return true;
        return false;
    }

    // Comma-separated ids in ring order, or '-' for an empty/unreadable ring. The count and cursor
    // ride on the same line, so a truncated list still says how many events were pending.
    [[nodiscard]] inline std::span<char const> format_event_ids(EventQueueSnapshot const& a_snapshot,
        std::span<char> a_out) noexcept
    {
        std::size_t used = 0;
        if (!a_snapshot.readable || a_snapshot.retained == 0)
        {
            if (!a_out.empty()) a_out[0] = '\0';
            return { a_out.data(), 0 };
        }
        const std::size_t limit = std::min(a_snapshot.retained, Event_Queue_Element_Limit);
        for (std::size_t i = 0; i < limit; ++i)
        {
            if (i != 0)
            {
                if (used + 1 >= a_out.size()) break;
                a_out[used++] = ',';
            }
            const std::int32_t value = a_snapshot.ids[i];
            // Event ids are small non-negative table indices; bound the print so one corrupt
            // element cannot push the rest of the field out of the buffer.
            char digits[8]{};
            std::size_t count = 0;
            if (value < 0)
            {
                if (used + 1 >= a_out.size()) break;
                a_out[used++] = '?';
                continue;
            }
            std::int32_t rest = value;
            do
            {
                digits[count++] = static_cast<char>('0' + rest % 10);
                rest /= 10;
            } while (rest > 0 && count < sizeof(digits));
            if (used + count >= a_out.size()) break;
            for (std::size_t d = 0; d < count; ++d) a_out[used++] = digits[count - 1 - d];
        }
        if (used < a_out.size()) a_out[used] = '\0';
        return { a_out.data(), used };
    }

    // v204: which PlaybackMode values the capture gate accepts.
    //
    // The gate started as "kModeSinglePlay only", on the assumption that an equip clip is a
    // one-shot. The 2026-12-09 offline survey (docs/diagnostics/panel-equip-ab-20261208/
    // clip-mode-origin.md) read the behaviour graph the game actually loads and found the
    // assumption false: in the standing selector WeapRightReplaceDefault_ForceEquipState/msg the
    // dagger, axe, mace, 2HC and bow clips are all MODE_LOOPING, and only the crossbow is
    // MODE_SINGLE_PLAY. The same mace asset is MODE_SINGLE_PLAY under a locomotion parent chain,
    // so the mode is declared per hkbClipGenerator node rather than by the file.
    //
    // The rest of the collection checks (standing parent chain, single unique candidate) are what
    // actually reject wrong clips; the mode was never doing that work. `looping` therefore keeps
    // both one-shot and looping clips, while user-controlled and ping-pong stay out: neither is a
    // form an equip action takes.
    enum class CaptureModeGate : std::uint8_t
    {
        // Shipped until v203: kModeSinglePlay only.
        e_single_play,
        // v204 default: kModeSinglePlay or kModeLooping.
        e_looping
    };

    [[nodiscard]] inline std::optional<CaptureModeGate> parse_capture_mode_gate(std::string_view a_text) noexcept
    {
        auto equal_ci = [](std::string_view a_left, std::string_view a_right) {
            if (a_left.size() != a_right.size()) return false;
            for (std::size_t i = 0; i < a_left.size(); ++i)
            {
                char const l = a_left[i] >= 'A' && a_left[i] <= 'Z' ? static_cast<char>(a_left[i] - 'A' + 'a') : a_left[i];
                if (l != a_right[i]) return false;
            }
            return true;
        };
        if (equal_ci(a_text, "single-play") || equal_ci(a_text, "single") || equal_ci(a_text, "one-shot"))
            return CaptureModeGate::e_single_play;
        if (equal_ci(a_text, "looping") || equal_ci(a_text, "loop") || a_text.empty())
            return CaptureModeGate::e_looping;
        return std::nullopt;
    }

    [[nodiscard]] inline char const* capture_mode_gate_name(CaptureModeGate a_gate) noexcept
    {
        switch (a_gate)
        {
        case CaptureModeGate::e_single_play: return "single-play";
        case CaptureModeGate::e_looping: return "looping";
        }
        return "looping";
    }

    // Mirrors RE::hkbClipGenerator::PlaybackMode without pulling the engine header into the
    // policy tests. The values match the HKX serialized field (offset 114).
    inline constexpr std::int32_t Playback_Single_Play = 0;
    inline constexpr std::int32_t Playback_Looping = 1;
    inline constexpr std::int32_t Playback_User_Controlled = 2;
    inline constexpr std::int32_t Playback_Ping_Pong = 3;

    [[nodiscard]] inline bool capture_accepts_mode(CaptureModeGate a_gate, std::int32_t a_mode) noexcept
    {
        if (a_mode == Playback_Single_Play) return true;
        return a_gate == CaptureModeGate::e_looping && a_mode == Playback_Looping;
    }

    // Report the observed clock, independent of the requested speed. A looping
    // clip can wrap, so a change of sign cannot establish playback direction.
    [[nodiscard]] inline std::string_view playback_clock_trend(float activated,
        std::optional<float> first, std::optional<float> third) noexcept
    {
        if (!first || !third) return "incomplete";
        if (!std::isfinite(activated) || !std::isfinite(*first) || !std::isfinite(*third)) return "invalid";
        if (activated == *first && *first == *third) return "held";
        if (activated <= *first && *first <= *third) return "increasing";
        if (activated >= *first && *first >= *third) return "decreasing";
        return "nonmonotonic";
    }
}
PLUGIN_NAMESPACE_END
