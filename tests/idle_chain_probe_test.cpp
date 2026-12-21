#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/idle_chain_probe_policy.h"

#include <cassert>
#include <cstddef>
#include <limits>
#include <string_view>

#ifdef NDEBUG
#error This test requires assertions.
#endif

using namespace test_plugin::animation::behavior_graph;

namespace
{
    void interest_names_match_the_census_strings()
    {
        assert(Idle_Chain_Interest_Names.size() == 14);
        // The K1 census bone names, verbatim (tags carry internal padding).
        assert(Idle_Chain_Interest_Names[Idle_Chain_Track_RUpperArm] == "NPC R UpperArm [RUar]");
        assert(Idle_Chain_Interest_Names[Idle_Chain_Track_RUt1] == "NPC R UpperarmTwist1 [RUt1]");
        assert(Idle_Chain_Interest_Names[Idle_Chain_Track_RPauldron] == "NPC R Pauldron");
        assert(Idle_Chain_Interest_Names[Idle_Chain_Track_Weapon] == "Weapon");
        assert(Idle_Chain_Interest_Names[Idle_Chain_Track_Spine1] == "NPC Spine1 [Spn1]");
    }

    void trimming_keeps_internal_and_drops_outer_whitespace()
    {
        assert(idle_chain_trim("NPC R UpperArm [RUar]") == "NPC R UpperArm [RUar]");
        assert(idle_chain_trim("  Weapon ") == "Weapon");
        assert(idle_chain_trim("\tNPC R Pauldron\t") == "NPC R Pauldron");
        // Internal padding inside a bracket tag is part of the name and must survive.
        assert(idle_chain_trim("NPC L Thigh [LThg] ") == "NPC L Thigh [LThg]");
    }

    void interest_index_resolves_census_names()
    {
        assert(idle_chain_interest_index("NPC R UpperArm [RUar]") == Idle_Chain_Track_RUpperArm);
        assert(idle_chain_interest_index("NPC R Clavicle [RClv]") == Idle_Chain_Track_RClavicle);
        assert(idle_chain_interest_index("NPC R Hand [RHnd]") == Idle_Chain_Track_RHand);
        assert(idle_chain_interest_index("Quiver") == std::size_t{ 11 });
        assert(idle_chain_interest_index("  NPC L Thigh [LThg]") == Idle_Chain_Track_LThigh);
        assert(idle_chain_interest_index("NPC Root [Root]") == static_cast<std::size_t>(-1));
        // Case-sensitive: census names are upper-camel.
        assert(idle_chain_interest_index("weapon") == static_cast<std::size_t>(-1));
    }

    void shoulder_count_uses_resolved_finite_entries_only()
    {
        IdleChainSideSummary summary;
        // Four shoulder tracks over the 5-degree line, one under, one unresolved, one nan.
        auto entry = [](float a_degrees, bool a_resolved, bool a_nan) {
            IdleChainTrackReading reading{};
            reading.bone = 0;
            reading.resolved = a_resolved;
            reading.non_finite = a_nan;
            reading.drot_degrees = a_nan ? std::numeric_limits<float>::infinity() : a_degrees;
            return reading;
        };
        summary.observe(Idle_Chain_Track_RClavicle, entry(10.2f, true, false));
        summary.observe(Idle_Chain_Track_RUpperArm, entry(30.3f, true, false));
        summary.observe(Idle_Chain_Track_RUt1, entry(17.3f, true, false));
        summary.observe(Idle_Chain_Track_RUt2, entry(8.5f, true, false));
        summary.observe(Idle_Chain_Track_RPauldron, entry(4.9f, true, false));
        // Non-shoulder tracks: one large (must not enter the shoulder count), one clean.
        summary.observe(Idle_Chain_Track_RHand, entry(60.0f, true, false));
        summary.observe(Idle_Chain_Track_Weapon, entry(0.0f, true, false));
        // Unresolved and non-finite entries must be excluded from both counts.
        summary.observe(Idle_Chain_Track_LThigh, entry(99.0f, false, false));
        summary.observe(Idle_Chain_Track_Spine1, entry(std::numeric_limits<float>::infinity(), true, true));

        assert(summary.shoulder_exceeds(5.0f) == 4);
        assert(summary.shoulder_exceeds(11.0f) == 2);
        assert(summary.shoulder_exceeds(31.0f) == 0);
        // RHand at 60 degrees fails the "others below" gate even though the
        // shoulder set is over the line.
        assert(summary.others_below(5.0f) == false);
    }

    void others_below_ignores_unresolved_and_non_finite()
    {
        IdleChainSideSummary summary;
        auto entry = [](float a_degrees, bool a_resolved, bool a_nan) {
            IdleChainTrackReading reading{};
            reading.bone = 0;
            reading.resolved = a_resolved;
            reading.non_finite = a_nan;
            reading.drot_degrees = a_nan ? std::numeric_limits<float>::infinity() : a_degrees;
            return reading;
        };
        summary.observe(Idle_Chain_Track_RClavicle, entry(0.0f, true, false));
        summary.observe(Idle_Chain_Track_RUpperArm, entry(0.0f, true, false));
        summary.observe(Idle_Chain_Track_RUt1, entry(0.0f, true, false));
        summary.observe(Idle_Chain_Track_RUt2, entry(0.0f, true, false));
        summary.observe(Idle_Chain_Track_RPauldron, entry(0.0f, true, false));
        summary.observe(Idle_Chain_Track_RHand, entry(0.0f, false, false));
        summary.observe(Idle_Chain_Track_Weapon, entry(std::numeric_limits<float>::infinity(), true, true));
        // Nothing resolved and finite is over the line in the non-shoulder set.
        assert(summary.others_below(5.0f) == true);
    }
}

namespace
{
    using test_plugin::animation::behavior_graph::idle_chain_branch_of;
    using test_plugin::animation::behavior_graph::idle_chain_branch_name;

    void branch_classification_matches_the_registered_census_families()
    {
        assert(idle_chain_branch_of("MT_BehaviorGraph") == IdleChainBranch::e_mt);
        assert(idle_chain_branch_of("IdleBFR/MT_BehaviorBFR") == IdleChainBranch::e_mt);
        assert(idle_chain_branch_of("1HM_Behavior") == IdleChainBranch::e_1hm);
        assert(idle_chain_branch_of("1HM_1stPUpperBody") == IdleChainBranch::e_1hm);
        assert(idle_chain_branch_of("1stP ReadiedModifier") == IdleChainBranch::e_1hm);
        assert(idle_chain_branch_of("SCAR_1HM_Ready_Dummy0") == IdleChainBranch::e_1hm);
        assert(idle_chain_branch_of("MLh_BehaviorGraph") == IdleChainBranch::e_mlh);
        assert(idle_chain_branch_of("WeaponAdjustment_OffsetAnimationGen") == IdleChainBranch::e_weapon_adjustment);
    }

    void non_branch_names_and_outer_whitespace_stay_other()
    {
        assert(idle_chain_branch_of("H2H_Idle") == IdleChainBranch::e_other);
        assert(idle_chain_branch_of("ArmsBlend") == IdleChainBranch::e_other);
        assert(idle_chain_branch_of("NPC R Hand [RHnd]") == IdleChainBranch::e_other);
        assert(idle_chain_branch_of("  MT_BehaviorGraph\t") == IdleChainBranch::e_mt);
        assert(idle_chain_branch_of("") == IdleChainBranch::e_other);
    }

    void precedence_is_weapon_adjustment_then_mlh_then_1hm_then_mt()
    {
        assert(idle_chain_branch_of("MLh_1HM_Mixed") == IdleChainBranch::e_mlh);
        assert(idle_chain_branch_of("1HM_MT_Mixed") == IdleChainBranch::e_1hm);
        assert(idle_chain_branch_of("WeaponAdjustment_MT_Mixed") == IdleChainBranch::e_weapon_adjustment);
    }

    void branch_names_are_stable_row_labels()
    {
        assert(idle_chain_branch_name(IdleChainBranch::e_1hm) == "1hm");
        assert(idle_chain_branch_name(IdleChainBranch::e_mt) == "mt");
        assert(idle_chain_branch_name(IdleChainBranch::e_mlh) == "mlh");
        assert(idle_chain_branch_name(IdleChainBranch::e_weapon_adjustment) == "weapon-adjustment");
        assert(idle_chain_branch_name(IdleChainBranch::e_other) == "other");
    }
}

int main()
{
    interest_names_match_the_census_strings();
    trimming_keeps_internal_and_drops_outer_whitespace();
    interest_index_resolves_census_names();
    shoulder_count_uses_resolved_finite_entries_only();
    others_below_ignores_unresolved_and_non_finite();
    branch_classification_matches_the_registered_census_families();
    non_branch_names_and_outer_whitespace_stay_other();
    precedence_is_weapon_adjustment_then_mlh_then_1hm_then_mt();
    branch_names_are_stable_row_labels();
}
