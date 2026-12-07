//
// Created by AmazingBuff on 2026/12/08.
//
#pragma once

#include <algorithm>
#include <array>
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
    inline constexpr std::int32_t Weap_Equip_State_Id = 10;

    [[nodiscard]] inline bool state_machine_in_equip_state(StateMachineSample const& a_sample) noexcept
    {
        return a_sample.found && a_sample.current_state_id == Weap_Equip_State_Id;
    }

    // The equip subtree is only reachable from Weap_Readied_State(1) with IsNPC==0, or from
    // Weap_Unequip_State(12) with no condition. The MT_Behavior_State(0) edge carries the same
    // WeapEquip(2) event but targets that machine's *inner* state 10 (MT_Shield_State), not the
    // outer Weap_Equip_State. A private graph parked in state 0 therefore cannot reach the equip
    // state whatever the event does, which is why sampling the starting state matters.
    inline constexpr std::array<std::int32_t, 2> Reachable_Equip_Source_States{ 1, 12 };
    inline constexpr std::int32_t MT_Behavior_State_Id = 0;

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
        bool a_left_equip) noexcept
    {
        if (!a_found) return StateMachineOutcome::e_absent;
        if (!a_entered_equip) return StateMachineOutcome::e_never_entered;
        return a_left_equip ? StateMachineOutcome::e_rolled_back : StateMachineOutcome::e_held;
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
}
PLUGIN_NAMESPACE_END
