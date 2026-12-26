//
// Offline constraint checks for the stage-2 native query probe (2026-12-19).
//
// Engine-free: no player, no manager, no game call. Pins the probe's admission rules and the
// virtual-context separation that the in-game probe rows rely on.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/native_query_policy.h"

#include <cassert>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

using namespace test_plugin;
namespace nq = test_plugin::animation::native_query;

namespace
{
    void prediction_gate_refuses_unverified_inputs()
    {
        nq::PredictionGate gate{};
        auto check = [&](std::string_view expected) { assert(nq::prediction_gate_reason(gate) == expected); };
        check("source-invalid");
        gate.source_current = true;
        check("manager-missing");
        gate.manager_present = true;
        check("invalid-active-index");
        gate.index_valid = true;
        check("graph-mismatch");
        gate.same_graph = true;
        check("third-person-mismatch");
        gate.third_person = true;
        check("behavior-inactive");
        gate.active = true;
        check("project-missing");
        gate.project_present = true;
        check("event-unresolved");
        gate.event_resolved = true;
        check("event-unmapped");
        gate.event_id = -1;
        check("invalid-event-id");
        gate.event_id = 0;
        check("ok");
        gate.event_id = 123;
        check("ok");
        gate.same_graph = false;
        check("graph-mismatch");
    }

    void intent_maps_to_an_admitted_default_object()
    {
        using animation::ActionKind;
        using nq::intent_default_object;
        assert(!intent_default_object(ActionKind::e_standing_idle, ""));
        assert(!intent_default_object(ActionKind::e_weapon_idle, "WeapEquip"));
        assert(intent_default_object(ActionKind::e_unequip, "Unequip") == 68u);
        assert(intent_default_object(ActionKind::e_equip, "WeapEquip") == 67u);
        assert(intent_default_object(ActionKind::e_equip, "Magic_Equip") == 67u);
        assert(intent_default_object(ActionKind::e_equip, "WeapOutLeftReplaceForceEquip") == 81u);
        assert(intent_default_object(ActionKind::e_equip, "MagicForceEquipRight") == 81u);
        assert(intent_default_object(ActionKind::e_equip, "torchEquip") == 81u);
        assert(intent_default_object(ActionKind::e_equip, "") == 81u);
        assert(!nq::admit_default_object(366).admitted);
    }

    void m2_uses_the_projected_segment_then_drops_the_override()
    {
        constexpr nq::PanelHands before{ 0x560c2a4c, 0x43324 };
        constexpr nq::PanelHands after{ 0, 0x43324 };
        const auto sheath = nq::segment_context(after, before, true);
        assert(sheath.hands == before && sheath.drawn);
        const auto idle = nq::segment_context(after, std::nullopt, false);
        assert(idle.hands == after && !idle.drawn);
        const auto equip = nq::segment_context(before, std::nullopt, true);
        assert(equip.hands == before && equip.drawn);
    }

    // The probe refuses a missing default object before 43645 (the manager bit and the object
    // both have to be present); 43645 itself would otherwise continue with a null target.
    void probe_gates_missing_default_object_before_the_call()
    {
        assert(!nq::gate_default_object({ 68, true, false }).proceed);
        assert(!nq::gate_default_object({ 68, false, true }).proceed);
        assert(!nq::gate_default_object({ 68, false, false }).proceed);
        assert(nq::gate_default_object({ 68, true, true }).proceed);
        // Missing object reason is distinct from an uninitialised manager and from the 366 audit.
        assert(nq::gate_default_object({ 68, true, false }).reason == "default-object-missing");
        assert(nq::gate_default_object({ 68, false, true }).reason == "default-object-manager-uninitialised");
    }

    // The stage-2 virtual context is panel-side only: old hand types are the previous accepted
    // hands, with -1 unknown and 0 empty kept distinct. 43645 has no virtual parameter, so the
    // probe must not claim the engine consumed these values.
    void virtual_context_keeps_previous_hands_separate_from_real_hands()
    {
        nq::VirtualConditionInput context;
        // Right hand really empty (the M2 stage-2 entry), old right hand was a sword (1).
        context.right_hand_type = nq::EquippedType_Empty;
        context.left_hand_type = static_cast<std::int8_t>(14);  // destruction spell (12..16 domain)
        context.replaced_right = static_cast<std::int8_t>(1);
        context.replaced_left = std::nullopt;
        context.weapon_drawn = true;
        assert(context.right_hand_type && *context.right_hand_type == 0);
        assert(context.replaced_right && *context.replaced_right == 1);
        assert(!context.replaced_left.has_value());
        // The old weapon does not match the engine's "absent" (-1 or 0) test.
        assert(!nq::replaced_type_is_absent(*context.replaced_right));
        assert(!nq::replaced_type_matches_condition(true, *context.replaced_right, -1.0));
        assert(!nq::replaced_type_matches_condition(true, *context.replaced_right, 0.0));
        assert(nq::replaced_type_matches_condition(false, *context.replaced_right, 1.0));
        // Bound weapon is untracked by the panel: unknown, never false.
        assert(!context.has_bound_weapon.has_value());
    }

    // The request that owns the probe row must be fresh: a result from an old request or an
    // old source generation is dropped, and generation zero is never valid.
    void probe_result_is_bound_to_the_current_request_generation()
    {
        const nq::RequestIdentity current{ 12, 4 };
        assert(nq::request_fresh({ 12, 4 }, current));
        assert(!nq::request_fresh({ 11, 4 }, current));
        assert(!nq::request_fresh({ 12, 3 }, current));
        assert(!nq::request_fresh({ 0, 0 }, { 0, 0 }));
    }

    // The condition source table the probe logs against: 664/675/101/597 are the only
    // locally evaluable dependencies; 706 and 72 stay unknown and must not be forged.
    void condition_sources_do_not_forge_untracked_conditions()
    {
        for (std::uint32_t function : { 101u, 597u, 664u, 675u })
            assert(nq::locally_evaluable(function));
        assert(!nq::locally_evaluable(706));
        assert(!nq::locally_evaluable(72));
    }

    // 101 IsWeaponMagicOut: the engine's ActorState::IsWeaponDrawn counts the three "drawn"
    // states (kDrawn, kWantToSheathe, kSheathing) and reports false during kWantToDraw and
    // kDrawing. v240 routed every actor weapon-drawn read through AsActorState() because the
    // static Actor inheritance base offset is wrong on the AE 1.6.1170 multi-runtime build.
    void weapon_drawn_policy_matches_the_engine_states()
    {
        assert(!nq::weapon_state_is_drawn(0u));  // kSheathed
        assert(!nq::weapon_state_is_drawn(1u));  // kWantToDraw
        assert(!nq::weapon_state_is_drawn(2u));  // kDrawing
        assert(nq::weapon_state_is_drawn(3u));   // kDrawn
        assert(nq::weapon_state_is_drawn(4u));   // kWantToSheathe
        assert(nq::weapon_state_is_drawn(5u));   // kSheathing
    }

    // Stage-3A resource query: 43625 is admitted only for an audited default object (67/68/81/82)
    // with a project name present; the out list count is capped before logging.
    void resource_query_admission_is_bounded()
    {
        assert(nq::admit_resource_query(67, true, 0).admitted);
        assert(nq::admit_resource_query(68, true, 3).admitted);
        assert(!nq::admit_resource_query(366, true, 0).admitted);
        assert(!nq::admit_resource_query(67, false, 0).admitted);
        assert(!nq::admit_resource_query(67, true, 65).admitted);
    }

    // Stage-3A round-2 synthetic hand matrix: the grid spans 0..12 on each axis (13 x 13 =
    // 169 pure-memory calls; 1..10 cover the equipped weapon types, shield and torch),
    // and a combination is admitted at most once with a session cap of 12 combinations.
    void matrix_grid_and_session_cap_are_bounded()
    {
        assert(nq::MatrixHandMin == 0);
        assert(nq::MatrixHandMax == 12);
        assert(nq::matrix_hand_in_range(0));
        assert(nq::matrix_hand_in_range(1));
        assert(nq::matrix_hand_in_range(10));
        assert(nq::matrix_hand_in_range(12));
        assert(!nq::matrix_hand_in_range(-1));
        assert(!nq::matrix_hand_in_range(13));
        assert(nq::MatrixHandCount == 13);
        assert(nq::matrix_grid_size() == 169);

        // First run of a combination is admitted; a duplicate is skipped; a new
        // combination is admitted until the session cap, then skipped with session-cap.
        const auto first = nq::admit_matrix_run(false, 0);
        assert(first.run && !first.skip && first.reason == "ok");
        const auto duplicate = nq::admit_matrix_run(true, 1);
        assert(!duplicate.run && duplicate.skip && duplicate.reason == "duplicate");
        const auto at_limit = nq::admit_matrix_run(false, nq::MatrixSessionComboLimit);
        assert(!at_limit.run && at_limit.skip && at_limit.reason == "session-cap");
        const auto below_limit = nq::admit_matrix_run(false, nq::MatrixSessionComboLimit - 1);
        assert(below_limit.run && !below_limit.skip);
    }

    // The synthetic filter and resource output share one 0x20-byte container header:
    // allocator +0x00 (zero), data +0x08, capacity +0x10, size +0x18. The matrix filter
    // compares two and three 16-byte records with identical hand inputs.
    void resource_container_header_matches_the_engine_layout()
    {
        const auto empty = nq::make_resource_array_header(0, 0, 0);
        assert(empty[0] == 0 && empty[1] == 0 && empty[2] == 0 && empty[3] == 0);
        std::uint64_t records[6]{};
        for (auto const& input : nq::filter_pair(9, 1))
        {
            const auto filter = nq::make_resource_array_header(
                reinterpret_cast<std::uint64_t>(records), input.size(), input.size());
            assert(filter[0] == 0);
            assert(filter[1] == reinterpret_cast<std::uint64_t>(records));
            assert(filter[2] == (input.mounted ? 3u : 2u));
            assert(filter[3] == filter[2]);
        }
        assert(sizeof(std::array<std::uint64_t, 4>) == 0x20);
    }

    void filter_variants_change_only_the_integer_mounted_field()
    {
        assert(nq::MountedParameter == "iWantMountedWeaponAnims");
        assert(nq::ProjectRecordLimit >= 362);
        std::size_t cells = 0;
        for (int left = 0; left <= 12; ++left)
            for (int right = 0; right <= 12; ++right)
            {
                const auto [control, standing] = nq::filter_pair(left, right);
                assert(control.left == left && control.right == right);
                assert(control.size() == 2 && !control.mounted);
                assert(standing.left == left && standing.right == right);
                assert(standing.size() == 3 && standing.mounted == 0);
                ++cells;
            }
        assert(cells == 169);
        const nq::FilterCase mounted{ 9, 1, 1 };
        assert(mounted.size() == 3 && mounted.mounted == 1);
    }

    // v243/v244 C-3B-PRED v1: the v242 gate alone is not enough. A partial binding baseline,
    // an inactive state machine, a state machine whose randomTransitionEventID equals the
    // event id, an incomplete template-tree scan, or an unreadable pseudo-random generator
    // state each refuse the 32696 call.
    void prediction_call_admission_requires_gate_and_clean_scans()
    {
        nq::PredictionGate gate{};
        gate.source_current = true;
        gate.manager_present = true;
        gate.index_valid = true;
        gate.same_graph = true;
        gate.third_person = true;
        gate.active = true;
        gate.project_present = true;
        gate.event_resolved = true;
        gate.event_id = 144;
        const auto clean = nq::admit_prediction_call(gate, false, false, false, false, false, true);
        assert(!clean.admitted && clean.reason == "scan-only");
        assert(nq::admit_prediction_call(gate, true, false, false, false, false, true).reason ==
            "baseline-partial");
        assert(nq::admit_prediction_call(gate, false, true, false, false, false, true).reason ==
            "state-machine-inactive");
        assert(nq::admit_prediction_call(gate, false, false, true, false, false, true).reason ==
            "random-transition-event");
        assert(nq::admit_prediction_call(gate, false, false, false, true, false, true).reason ==
            "random-transition-event");
        assert(nq::admit_prediction_call(gate, false, false, false, false, false, false).reason ==
            "prng-unreadable");
        gate.event_id = 0;
        assert(nq::admit_prediction_call(gate, false, false, false, false, false, true).reason ==
            "scan-only");
        gate.event_id = -1;
        assert(nq::admit_prediction_call(gate, false, false, false, false, false, true).reason ==
            "invalid-event-id");
        gate.event_id.reset();
        assert(nq::admit_prediction_call(gate, false, false, false, false, false, true).reason ==
            "event-unmapped");
        gate.event_id = 2;
        gate.active = false;
        assert(nq::admit_prediction_call(gate, true, true, true, true, true, false).reason ==
            "behavior-inactive");
    }

    void prediction_template_scan_truncation_is_guarded()
    {
        nq::PredictionGate gate{};
        gate.source_current = true;
        gate.manager_present = true;
        gate.index_valid = true;
        gate.same_graph = true;
        gate.third_person = true;
        gate.active = true;
        gate.project_present = true;
        gate.event_resolved = true;
        gate.event_id = 21;
        assert(nq::admit_prediction_call(gate, false, false, false, false, true, false).reason ==
            "template-scan-truncated");
        // A definite match (or an earlier refusal) wins over the incomplete-scan diagnostic.
        assert(nq::admit_prediction_call(gate, true, true, true, true, true, false).reason ==
            "baseline-partial");
        assert(nq::admit_prediction_call(gate, false, false, true, false, true, true).reason ==
            "random-transition-event");
        assert(nq::admit_prediction_call(gate, false, false, false, true, true, true).reason ==
            "random-transition-event");
        assert(nq::admit_prediction_call(gate, false, true, true, true, true, true).reason ==
            "state-machine-inactive");
    }

    void prediction_scan_only_never_admits_and_preserves_priority()
    {
        assert(nq::PredictionCallScanOnly);
        nq::PredictionGate gate{};
        gate.source_current = true;
        gate.manager_present = true;
        gate.index_valid = true;
        gate.same_graph = true;
        gate.third_person = true;
        gate.active = true;
        gate.project_present = true;
        gate.event_resolved = true;
        gate.event_id = 21;

        const auto clean = nq::admit_prediction_call(
            gate, false, false, false, false, false, true);
        assert(!clean.admitted && clean.reason == "scan-only");
        assert(nq::admit_prediction_call(gate, true, true, true, true, true, false).reason ==
            "baseline-partial");
        assert(nq::admit_prediction_call(gate, false, true, true, true, true, false).reason ==
            "state-machine-inactive");
        assert(nq::admit_prediction_call(gate, false, false, true, false, true, false).reason ==
            "random-transition-event");
        assert(nq::admit_prediction_call(gate, false, false, false, true, true, false).reason ==
            "random-transition-event");
        assert(nq::admit_prediction_call(gate, false, false, false, false, true, false).reason ==
            "template-scan-truncated");
        assert(nq::admit_prediction_call(gate, false, false, false, false, false, false).reason ==
            "prng-unreadable");
        gate.event_id.reset();
        assert(nq::admit_prediction_call(gate, false, false, false, false, false, true).reason ==
            "event-unmapped");
    }

    // The record log is capped at 16 rows per call; a longer result is flagged truncated
    // and the remaining rows are not emitted.
    void prediction_call_records_are_capped_at_sixteen()
    {
        assert(nq::PredictionCallRecordLimit == 16);
        assert(!nq::prediction_call_truncated(0));
        assert(!nq::prediction_call_truncated(1));
        assert(!nq::prediction_call_truncated(16));
        assert(nq::prediction_call_truncated(17));
    }

    void private_prediction_admission_checks_circuit_and_baseline()
    {
        const auto clean = nq::admit_private_prediction(false, false, true);
        assert(clean.admitted && clean.reason == "ok");
        const auto open_clean = nq::admit_private_prediction(true, false, true);
        assert(!open_clean.admitted && open_clean.reason == "circuit-open");
        const auto open_all = nq::admit_private_prediction(true, true, false);
        assert(!open_all.admitted && open_all.reason == "circuit-open");
        const auto partial = nq::admit_private_prediction(false, true, true);
        assert(!partial.admitted && partial.reason == "baseline-partial");
        const auto partial_unreadable = nq::admit_private_prediction(false, true, false);
        assert(!partial_unreadable.admitted && partial_unreadable.reason == "baseline-partial");
        const auto unreadable = nq::admit_private_prediction(false, false, false);
        assert(!unreadable.admitted && unreadable.reason == "prng-unreadable");
    }
}

int main()
{
    prediction_gate_refuses_unverified_inputs();
    intent_maps_to_an_admitted_default_object();
    m2_uses_the_projected_segment_then_drops_the_override();
    probe_gates_missing_default_object_before_the_call();
    virtual_context_keeps_previous_hands_separate_from_real_hands();
    probe_result_is_bound_to_the_current_request_generation();
    condition_sources_do_not_forge_untracked_conditions();
    weapon_drawn_policy_matches_the_engine_states();
    resource_query_admission_is_bounded();
    matrix_grid_and_session_cap_are_bounded();
    resource_container_header_matches_the_engine_layout();
    filter_variants_change_only_the_integer_mounted_field();
    prediction_call_admission_requires_gate_and_clean_scans();
    prediction_template_scan_truncation_is_guarded();
    prediction_scan_only_never_admits_and_preserves_priority();
    prediction_call_records_are_capped_at_sixteen();
    private_prediction_admission_checks_circuit_and_baseline();
    std::cout << "native query probe: 17 constraint cases passed\n";
}
