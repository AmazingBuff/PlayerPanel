//
// Offline negative cases for the stage-1 native animation query policy (2026-12-19).
//
// Every case is engine-free: no player, no manager, no dispatch. The cases mirror the
// eight negatives designed in docs/diagnostics/native-query-stage1-20261219/README.md §6
// and the stage-2 virtual-context inputs.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/native_query_policy.h"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace test_plugin;
namespace nq = test_plugin::animation::native_query;

namespace
{
    // --- 1. hand order -------------------------------------------------------------
    void hand_order_is_converted_at_the_engine_boundary()
    {
        // Panel arrays index right=0, left=1. Engine 597/664 index left=0, right=1.
        // A right sword + left shield becomes engine {left=10, right=1}.
        const nq::HandTypes types = nq::engine_hand_types(/*panel_right*/ static_cast<std::int8_t>(1), /*panel_left*/ static_cast<std::int8_t>(10));
        assert(types.left == nq::EquippedType_Shield);
        assert(types.right == 1);
        assert(nq::hand_type(types, nq::EngineHand::e_left) == static_cast<std::int8_t>(10));
        assert(nq::hand_type(types, nq::EngineHand::e_right) == 1);
        // A 597/597 condition's param1 selects the engine hand, not the panel slot.
        assert(nq::covered_hand_type(types, 0) == static_cast<std::int8_t>(10));
        assert(nq::covered_hand_type(types, 1) == static_cast<std::int8_t>(1));
        // Conversion is a bijection between the two orderings: the labels are what
        // matter, not the raw slot numbers.
        assert(static_cast<int>(nq::panel_hand(nq::EngineHand::e_left)) == static_cast<int>(nq::PanelHand::e_left));
        assert(static_cast<int>(nq::panel_hand(nq::EngineHand::e_right)) == static_cast<int>(nq::PanelHand::e_right));
        assert(static_cast<int>(nq::engine_hand(nq::PanelHand::e_left)) == static_cast<int>(nq::EngineHand::e_left));
        assert(static_cast<int>(nq::engine_hand(nq::PanelHand::e_right)) == static_cast<int>(nq::EngineHand::e_right));
        // Missing panel entries stay unknown (-1), never empty (0).
        const nq::HandTypes missing = nq::engine_hand_types(std::nullopt, static_cast<std::int8_t>(10));
        assert(missing.right == nq::EquippedType_Unknown);
        assert(missing.left == static_cast<std::int8_t>(10));
    }

    // --- 2. missing default object -------------------------------------------------
    void missing_default_objects_are_gated_before_the_engine_call()
    {
        using nq::DefaultObjectState;
        // The four audited defaults pass only when the manager is initialised and the
        // object is present.
        assert(nq::gate_default_object({ nq::DefaultObject_ActionDraw, true, true }).proceed);
        assert(nq::gate_default_object({ nq::DefaultObject_ActionSheath, true, true }).proceed);
        assert(nq::gate_default_object({ nq::DefaultObject_ActionForceEquip, true, true }).proceed);
        assert(nq::gate_default_object({ nq::DefaultObject_ActionShieldChange, true, true }).proceed);
        // The engine's own 366 probe is refused as a panel input.
        const auto probe = nq::gate_default_object({ nq::DefaultObject_TotalProbe, true, true });
        assert(!probe.proceed && probe.reason == "kTotal-probe-not-an-action");
        assert(!nq::admit_default_object(0x16E).admitted);
        assert(!nq::admit_default_object(9999).admitted);
        // Uninitialised manager bit or missing object: refused with distinct reasons.
        const auto uninit = nq::gate_default_object({ nq::DefaultObject_ActionDraw, false, true });
        assert(!uninit.proceed && uninit.reason == "default-object-manager-uninitialised");
        const auto absent = nq::gate_default_object({ nq::DefaultObject_ActionDraw, true, false });
        assert(!absent.proceed && absent.reason == "default-object-missing");
    }

    // --- 3. replaced-type -1 vs 0 --------------------------------------------------
    void replaced_type_keeps_unknown_and_empty_distinct()
    {
        // -1 (unknown) and 0 (empty) are both "absent" for the two-value engine test,
        // but an equality test must not treat -1 as 0.
        assert(nq::replaced_type_is_absent(nq::EquippedType_Unknown));
        assert(nq::replaced_type_is_absent(nq::EquippedType_Empty));
        assert(!nq::replaced_type_is_absent(1));
        // The engine's "GetReplacedItemType == -1 OR == 0" group is true for both.
        assert(nq::replaced_type_matches_condition(true, -1, -1.0));
        assert(nq::replaced_type_matches_condition(true, -1, 0.0));
        assert(nq::replaced_type_matches_condition(true, 0, -1.0));
        assert(nq::replaced_type_matches_condition(true, 0, 0.0));
        // Non-OR: -1 matches only -1, never 0.
        assert(nq::replaced_type_matches_condition(false, -1, -1.0));
        assert(!nq::replaced_type_matches_condition(false, -1, 0.0));
        // A real old weapon (e.g. 1) matches only its own value.
        assert(!nq::replaced_type_matches_condition(true, 1, -1.0));
        assert(!nq::replaced_type_matches_condition(true, 1, 0.0));
        assert(nq::replaced_type_matches_condition(true, 1, 1.0));
    }

    // --- 4. same event name in another project ------------------------------------
    void same_name_in_another_project_is_not_selected()
    {
        const std::vector<nq::EventCandidate> candidates{
            { "OAR project A", "Unequip", "a/unequip.hkx", false },
            { "OAR project B", "Unequip", "b/unequip.hkx", false },
            { "OAR project A", "Magic_Equip", "a/magic_equip.hkx", false },
        };
        const auto a = nq::select_project_candidates(candidates, "OAR project A", "Unequip");
        assert(a.outcome == nq::ProjectSelection::Outcome::e_selected);
        assert(a.matches.size() == 1 && a.matches.front().clip_name == "a/unequip.hkx");
        const auto b = nq::select_project_candidates(candidates, "OAR project B", "Unequip");
        assert(b.outcome == nq::ProjectSelection::Outcome::e_selected);
        assert(b.matches.size() == 1 && b.matches.front().clip_name == "b/unequip.hkx");
        // A project that does not own the event resolves to none even though the name
        // exists elsewhere.
        const auto none = nq::select_project_candidates(candidates, "OAR project C", "Unequip");
        assert(none.outcome == nq::ProjectSelection::Outcome::e_none && none.matches.empty());
        // Project name matching is case-sensitive: the graph's projectName is a literal.
        const auto exact = nq::select_project_candidates(candidates, "oar project a", "Unequip");
        assert(exact.outcome == nq::ProjectSelection::Outcome::e_none);
    }

    // --- 5. multiple candidates ----------------------------------------------------
    void multiple_candidates_are_all_returned_never_truncated()
    {
        const std::vector<nq::EventCandidate> candidates{
            { "proj", "Unequip", "one.hkx", false },
            { "proj", "Unequip", "two.hkx", false },
            { "proj", "Unequip", "three.hkx", false },
        };
        const auto result = nq::select_project_candidates(candidates, "proj", "Unequip");
        assert(result.outcome == nq::ProjectSelection::Outcome::e_ambiguous);
        assert(result.reason == "multiple-candidates");
        assert(result.matches.size() == 3);
        assert(result.matches[0].clip_name == "one.hkx" && result.matches[2].clip_name == "three.hkx");
    }

    // --- 6. sequence ----------------------------------------------------------------
    void sequence_candidates_are_refused_until_the_sequence_state_is_known()
    {
        const std::vector<nq::EventCandidate> candidates{
            { "proj", "AttackLoop", "attack_loop.hkx", /*is_sequence*/ true },
            { "proj", "Unequip", "unequip.hkx", false },
        };
        const auto seq = nq::select_project_candidates(candidates, "proj", "AttackLoop");
        assert(seq.outcome == nq::ProjectSelection::Outcome::e_sequence_unsupported);
        assert(seq.reason == "sequence-unsupported");
        const auto normal = nq::select_project_candidates(candidates, "proj", "Unequip");
        assert(normal.outcome == nq::ProjectSelection::Outcome::e_selected);
    }

    // --- 7. invalid source ----------------------------------------------------------
    void invalid_sources_are_refused_before_any_engine_call()
    {
        assert(!nq::admit_source(false, true, 1, 1).admitted);
        assert(nq::admit_source(false, true, 1, 1).reason == "source-missing");
        assert(!nq::admit_source(true, false, 1, 1).admitted);
        assert(nq::admit_source(true, false, 1, 1).reason == "source-not-actor");
        // Zero or mismatched source generation is a stale/expired source.
        assert(!nq::admit_source(true, true, 0, 0).admitted);
        assert(!nq::admit_source(true, true, 1, 2).admitted);
        assert(nq::admit_source(true, true, 1, 1).admitted);
    }

    // --- 8. stale request ------------------------------------------------------------
    void stale_requests_are_dropped_by_generation()
    {
        const nq::RequestIdentity current{ 7, 3 };
        assert(nq::request_fresh({ 7, 3 }, current));
        // Result computed for an earlier request generation.
        assert(!nq::request_fresh({ 6, 3 }, current));
        // The source graph changed under the query (re-read/load).
        assert(!nq::request_fresh({ 7, 2 }, current));
        // Zero request generation is never a valid result.
        assert(!nq::request_fresh({ 0, 3 }, { 0, 3 }));
    }

    // --- condition dependency table + condition-list semantics ---------------------
    void condition_table_and_or_groups_follow_the_engine()
    {
        // Every function that appears in the winning trees has a dependency entry.
        for (const std::uint32_t function : { 72u, 101u, 185u, 313u, 574u, 580u, 597u, 664u,
                 672u, 675u, 706u, 714u, 725u, 730u })
        {
            assert(nq::find_dependency(function) != nullptr);
        }
        // The panel cannot stand in for bound weapons or the unresolved GetIsID reference.
        assert(!nq::locally_evaluable(706));
        assert(!nq::locally_evaluable(72));
        assert(nq::locally_evaluable(597));
        assert(nq::locally_evaluable(675));
        assert(!nq::locally_evaluable(9999));

        // An empty condition list is true (leaf with no conditions).
        assert(nq::evaluate_condition_list({}));

        // 597==8 AND 597==9 is false for a staff; OR joins the next record.
        const std::vector<nq::ConditionRecord> staff_and{
            { 597, nq::CompareOp::e_equal, false, 8.0, 1, nq::known_value(8) },
            { 597, nq::CompareOp::e_equal, false, 9.0, 1, nq::known_value(8) },
        };
        assert(!nq::evaluate_condition_list(staff_and));
        const std::vector<nq::ConditionRecord> staff_or{
            { 597, nq::CompareOp::e_equal, true, 8.0, 1, nq::known_value(8) },
            { 597, nq::CompareOp::e_equal, false, 9.0, 1, nq::known_value(8) },
        };
        assert(nq::evaluate_condition_list(staff_or));

        // Unknown value never satisfies equality, including == 0 (the -1 trap).
        const std::vector<nq::ConditionRecord> unknown_eq_zero{
            { 664, nq::CompareOp::e_equal, false, 0.0, 0, nq::unknown_value() },
        };
        assert(!nq::evaluate_condition_list(unknown_eq_zero));

        // Evaluate a 664 OR pair the way the engine does: -1 OR 0 is true for unknown.
        const std::vector<nq::ConditionRecord> absent_or{
            { 664, nq::CompareOp::e_equal, true, -1.0, 1, nq::known_value(-1) },
            { 664, nq::CompareOp::e_equal, false, 0.0, 1, nq::known_value(-1) },
        };
        assert(nq::evaluate_condition_list(absent_or));
    }

    // --- stage-2 virtual context ----------------------------------------------------
    void virtual_context_never_fills_unknown_with_zero()
    {
        nq::VirtualConditionInput context;
        // Default context: standing drawn, no changed hands, no bound weapon known.
        assert(!context.replaced_right.has_value());
        assert(!context.has_bound_weapon.has_value());
        // A panel that only knows the right hand supplies only the right hand.
        context.right_hand_type = nq::EquippedType_Staff;
        assert(context.right_hand_type.has_value() && !context.left_hand_type.has_value());
        // Derivable graph variables: mounted=false on foot; iRightHandType from the form.
        assert(!context.mounted_weapon_anims);
        assert(*context.right_hand_type == nq::EquippedType_Staff);
    }
}

int main()
{
    hand_order_is_converted_at_the_engine_boundary();
    missing_default_objects_are_gated_before_the_engine_call();
    replaced_type_keeps_unknown_and_empty_distinct();
    same_name_in_another_project_is_not_selected();
    multiple_candidates_are_all_returned_never_truncated();
    sequence_candidates_are_refused_until_the_sequence_state_is_known();
    invalid_sources_are_refused_before_any_engine_call();
    stale_requests_are_dropped_by_generation();
    condition_table_and_or_groups_follow_the_engine();
    virtual_context_never_fills_unknown_with_zero();
    assert(nq::normalize_prediction_trials(0) == 1);
    assert(nq::normalize_prediction_trials(1) == 1);
    assert(nq::normalize_prediction_trials(2) == 1);
    assert(nq::normalize_prediction_trials(3) == 3);
    assert(nq::normalize_prediction_trials(4) == 1);
    assert(nq::normalize_prediction_trials(-5) == 1);
    static_assert(nq::normalize_prediction_trials(3) == 3);
    static_assert(nq::normalize_prediction_trials(2) == 1);
    std::cout << "native query policy: 10 negative/context cases + trials normalization passed\n";
}
