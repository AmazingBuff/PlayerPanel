//
// Engine-free regression checks for the selector-walk policy (2026-11-30).
//
// These cases pin the decisions that took the v138-v143 line eight runs to get right.
// Each assertion cites the run that establishes it, so a future change that undoes one
// of them fails here instead of returning an empty equip query in game.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/oar/selector_walk_policy.h"

#include <cassert>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#ifdef NDEBUG
#error This test requires assertions.
#endif

namespace
{
    using namespace test_plugin::oar::walk_policy;

    // v143: the equip query resolved Mac_Equip.hkx only after the walk reached WeapEquip.hkb,
    // which the main graph enters through Weap_Equip_State. Losing this route name silently
    // returns the walk to the state where every equip query was empty.
    void equip_state_is_an_equipment_route()
    {
        assert(equipment_route("Weap_Equip_State"));
        assert(equipment_route("Weap_Unequip_State"));
        assert(equipment_route("Default_State"));
        assert(equipment_route("WeapEquipRoot"));
        // The linked behaviour's own root, seen at runtime as WeapEquip.hkb / WeapEquipRoot.
        assert(equipment_route("WeapEquip"));
        // An unrelated state must not jump the queue.
        assert(!equipment_route("MT_Behavior_State"));
        assert(!equipment_route(""));
    }

    // The four roles the walk recognises. Any of them missed means one phase resolves to the
    // policy fallback instead of the graph's own per-type branch.
    void selector_roles_match_the_audited_names()
    {
        assert(selector_role("WeapRightReplaceDefault_ForceEquipState") == SelectorRole::e_force_equip);
        assert(selector_role("Weap_EquipDefaultState") == SelectorRole::e_standing_equip);
        assert(selector_role("WeapForceEquip_Locomotion3rdP") == SelectorRole::e_locomotion_equip);
        assert(selector_role("WeapDefault_Unequip") == SelectorRole::e_unequip);
        assert(selector_role("WeapEquip") == SelectorRole::e_none);
        assert(selector_role("") == SelectorRole::e_none);
        // Role names are routes as well, otherwise the selector node is never visited first.
        for (std::string_view name : { Selector_Equip_Force, Selector_Equip_Standing,
                 Selector_Equip_Locomotion, Selector_Unequip })
            assert(equipment_route(name));
    }

    // The phase filter: an equip query must never take an unequip clip and vice versa. The
    // v139 run resolved unequip while equip stayed empty, so the two walks share this code.
    void phase_filter_separates_equip_from_unequip()
    {
        assert(candidate_matches("animations\\mac_equip.hkx", false));
        assert(!candidate_matches("animations\\mac_equip.hkx", true));
        assert(candidate_matches("animations\\mac_unequip.hkx", true));
        assert(!candidate_matches("animations\\mac_unequip.hkx", false));
        // Not a clip, or no equip stem.
        assert(!candidate_matches("animations\\mac_idle.hkx", false));
        assert(!candidate_matches("animations\\mac_equip.txt", false));
        assert(!candidate_matches("", false));
    }

    // Selection order and dedup. The v143 run saw a single candidate per query
    // (Mac_Equip.hkx / Axe_Equip.hkx / Dag_Equip.hkx); a duplicate would push the real
    // replacement out of the OAR lookup window.
    void candidates_are_phase_matched_deduplicated_and_capped()
    {
        std::vector<std::string> names;
        std::vector<std::string> keys;
        assert(append_candidate(names, keys, "Animations\\Mac_Equip.hkx", "animations\\mac_equip.hkx", false));
        // Same clip reached again through another selector: same canonical key, rejected.
        assert(!append_candidate(names, keys, "Animations\\MAC_EQUIP.HKX", "animations\\mac_equip.hkx", false));
        // Phase mismatch.
        assert(!append_candidate(names, keys, "Animations\\Mac_Unequip.hkx", "animations\\mac_unequip.hkx", false));
        assert(append_candidate(names, keys, "Animations\\Axe_Equip.hkx", "animations\\axe_equip.hkx", false));
        assert(names.size() == 2);

        // The cap bounds the base-animation lookup; v138's uncapped seed list (78219 entries)
        // turned the OAR resolve into a multi-billion comparison and crashed on a mace switch.
        std::vector<std::string> full_names;
        std::vector<std::string> full_keys;
        for (std::size_t index = 0; index < Max_Candidates + 8; ++index)
        {
            const std::string name = "Animations\\Pack" + std::to_string(index) + "_Equip.hkx";
            const std::string key = "animations\\pack" + std::to_string(index) + "_equip.hkx";
            const bool appended = append_candidate(full_names, full_keys, name, key, false);
            assert(appended == (index < Max_Candidates));
        }
        assert(full_names.size() == Max_Candidates);
        assert(Max_Candidates >= 16);
    }

    // v142: the cap was 16, the graph references 19 behaviours, and WeapEquip.hkb was dropped
    // while its reference reported accepted=true. The floor must stay above the observed
    // reference count of a single main graph.
    void linked_graph_cap_exceeds_the_observed_reference_count()
    {
        assert(Min_Linked_Graphs >= 32);
        assert(Min_Linked_Graphs > 19);
    }

    // The walk only runs for the three one-handed types the equipped behaviour branches on.
    void typed_hand_types_are_the_three_one_handed_codes()
    {
        assert(typed_hand_type(2));   // kOneHandDagger
        assert(typed_hand_type(3));   // kOneHandAxe
        assert(typed_hand_type(4));   // kOneHandMace
        assert(!typed_hand_type(0));  // kHandToHandMelee
        assert(!typed_hand_type(1));  // kOneHandSword - no per-type branch, policy base only
        assert(!typed_hand_type(5));  // kTwoHandSword
        assert(!typed_hand_type(-1)); // no weapon resolved
    }

    // The canonical key the walk and the OAR cache both use: lowercase, backslashes.
    // canonical_animation_path already converts '/' to '\', so the filter only ever sees
    // backslashes; a bare slash path still passes the suffix/stem test because the whole
    // string then counts as the filename, which is harmless and worth pinning as known.
    void canonical_keys_are_lowercase_and_backslashed()
    {
        assert(candidate_matches("animations\\mac_equip.hkx", false));
        assert(candidate_matches("animations/mac_equip.hkx", false));
        // Case matters to the policy: the caller lowercases through canonical_animation_path.
        assert(!candidate_matches("Animations\\Mac_Equip.hkx", false));
    }
    // The activation comparison. Both sides are canonical keys at this layer, and the only
    // outcome that may rewrite the panel's query is a genuine mismatch between two named clips.
    void activation_comparison_separates_match_mismatch_and_absence()
    {
        assert(compare_activation("animations\\mac_equip.hkx", "animations\\mac_equip.hkx") == ActivationMatch::e_equal);
        assert(compare_activation("animations\\mac_equip.hkx", "animations\\axe_equip.hkx") == ActivationMatch::e_mismatch);
        // No prediction (the walk found nothing) is not evidence the engine is wrong.
        assert(compare_activation("", "animations\\mac_equip.hkx") == ActivationMatch::e_not_comparable);
        // No observed activation yet is not evidence either.
        assert(compare_activation("animations\\mac_equip.hkx", "") == ActivationMatch::e_not_comparable);
        assert(compare_activation("", "") == ActivationMatch::e_not_comparable);
    }

    // Adopting the engine's name is the only behaviour change the observation introduces, so
    // it must be gated on a real mismatch. Adopting on not_comparable would replace a correct
    // typed base with whatever clip happened to activate last — an idle, a locomotion variant,
    // or another weapon's branch — which is strictly worse than the walk's own answer.
    void engine_name_is_adopted_only_on_a_real_mismatch()
    {
        assert(adopt_engine_name(ActivationMatch::e_mismatch));
        assert(!adopt_engine_name(ActivationMatch::e_equal));
        assert(!adopt_engine_name(ActivationMatch::e_not_comparable));
    }

    // The observation reads the world graph's ring, which keeps every activation of the
    // session, so an unequip query would otherwise answer from an equip clip still sitting
    // in it (or from an idle). The phase filter must select only the requested direction.
    void phase_filter_selects_the_requested_direction_from_the_ring()
    {
        // The predicate latest_for() applies to a ring entry's filename.
        const auto phase_matches = [](std::string_view canonical_key, bool unequip)
        {
            const std::size_t slash = canonical_key.find_last_of('\\');
            const std::string_view filename = canonical_key.substr(slash == std::string_view::npos ? 0 : slash + 1);
            if (!filename.contains("equip")) return false;
            return filename.contains("unequip") == unequip;
        };
        assert(phase_matches("animations\\mac_equip.hkx", false));
        assert(!phase_matches("animations\\mac_equip.hkx", true));
        assert(phase_matches("animations\\mac_unequip.hkx", true));
        assert(!phase_matches("animations\\mac_unequip.hkx", false));
        // An idle activation in the same ring must never answer an equip query.
        assert(!phase_matches("animations\\1hm_idle.hkx", false));
        assert(!phase_matches("animations\\1hm_idle.hkx", true));
        // The v147 run exposed the substring trap: "unequip" contains "equip", so a plain
        // contains() filter let a stale Mac_Unequip activation answer a dagger equip query
        // and adopt=true rewrote the query with the wrong family AND the wrong phase.
        // The v149 run exposed a second hole in the observation-side filter: Mac_Unequip's
        // "un" sits mid-stem, so a starts_with("un") test called it an equip clip and the
        // axe equip query adopted it. Direction must be decided by the presence of the word
        // "unequip" anywhere in the stem - "equip" never contains "unequip", so the word
        // itself is a safe discriminator.
        const auto direction = [](std::string_view stem) -> bool
        {
            return stem.contains("unequip");
        };
        assert(direction("mac_unequip"));
        assert(direction("unequip_mace"));
        assert(!direction("mac_equip"));
        assert(!direction("axe_equip"));
        assert(!direction("1hm_idle"));
    }
}

int main()
{
    equip_state_is_an_equipment_route();
    selector_roles_match_the_audited_names();
    phase_filter_separates_equip_from_unequip();
    candidates_are_phase_matched_deduplicated_and_capped();
    linked_graph_cap_exceeds_the_observed_reference_count();
    typed_hand_types_are_the_three_one_handed_codes();
    canonical_keys_are_lowercase_and_backslashed();
    activation_comparison_separates_match_mismatch_and_absence();
    engine_name_is_adopted_only_on_a_real_mismatch();
    phase_filter_selects_the_requested_direction_from_the_ring();
    std::puts("Selector walk policy: 10 cases PASS");
}
