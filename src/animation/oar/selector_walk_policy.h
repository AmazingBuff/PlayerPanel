//
// Engine-free selector-walk policy (2026-11-30).
//
// The walk itself reads live Havok behaviour graphs, so it cannot be exercised offline.
// What can be pinned down are the decisions that produced five wrong verdicts in the
// v138-v143 line: which node names count as an equipment route, which names qualify as a
// candidate clip for a given phase, and how large the linked-graph expansion has to be.
// Each constant below carries the run that set it, so a later regression reads as "this
// number went back to a value a run already disproved" rather than an arbitrary change.
//
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace oar::walk_policy
{
    // Names that make the traversal visit a child first (depth-first) instead of last.
    // Weap_Equip_State is the one that matters: it carries the behavior reference into
    // WeapEquip.hkb, where the per-type equip selectors live.
    inline constexpr std::string_view Selector_Equip_Force{ "WeapRightReplaceDefault_ForceEquipState" };
    inline constexpr std::string_view Selector_Equip_Standing{ "Weap_EquipDefaultState" };
    inline constexpr std::string_view Selector_Equip_Locomotion{ "WeapForceEquip_Locomotion3rdP" };
    inline constexpr std::string_view Selector_Unequip{ "WeapDefault_Unequip" };

    // C-G6-CON v3 / v138-v143 route set. The selector names above are routes too.
    inline constexpr std::string_view Equipment_Routes[]{
        "RootModifierGenerator", "RootBoneSwitch_MSG", "DualWieldShieldBoneRootMSG",
        "1st3rdPerson_MSG", "RootBehaviorGraph", "Default_State",
        "Weap_Equip_State", "Weap_Unequip_State", "Weap_UnequipRoot",
        "WeapEquip_StandingState", "WeapEquip", "WeapEquipRoot",
    };

    // v143: 0_Master alone references 23 behaviours (v142 saw 19 REF targets in the dump and
    // the runtime expanded 23 graphs). The cap started at 16 and silently dropped
    // WeapEquip.hkb while its reference reported accepted=true — the run that proved it.
    inline constexpr std::size_t Min_Linked_Graphs = 32;
    inline constexpr std::size_t Max_Candidates = 16;

    enum class SelectorRole : std::size_t
    {
        e_force_equip, e_standing_equip, e_locomotion_equip, e_unequip, e_none
    };

    [[nodiscard]] constexpr SelectorRole selector_role(std::string_view name)
    {
        if (name == Selector_Equip_Force) return SelectorRole::e_force_equip;
        if (name == Selector_Equip_Standing) return SelectorRole::e_standing_equip;
        if (name == Selector_Equip_Locomotion) return SelectorRole::e_locomotion_equip;
        if (name == Selector_Unequip) return SelectorRole::e_unequip;
        return SelectorRole::e_none;
    }

    [[nodiscard]] constexpr bool equipment_route(std::string_view name)
    {
        if (selector_role(name) != SelectorRole::e_none) return true;
        for (std::string_view route : Equipment_Routes)
            if (name == route) return true;
        return false;
    }

    // A candidate is a clip name the walk offers for one hand-type code. The rules the
    // v138-v143 runs established: an .hkx filename whose stem carries "equip", phase-matched
    // so an unequip query never takes an equip clip (and vice versa), deduplicated by the
    // canonical lowercase path, capped so the OAR cache lookup stays bounded.
    [[nodiscard]] inline bool candidate_matches(std::string_view canonical_key, bool unequip)
    {
        const std::size_t slash = canonical_key.find_last_of('\\');
        const std::string_view filename = canonical_key.substr(slash == std::string_view::npos ? 0 : slash + 1);
        if (!filename.ends_with(".hkx") || !filename.contains("equip")) return false;
        return filename.contains("unequip") == unequip;
    }

    // Appends name when it survives the phase filter and has not been taken yet.
    // Returns true when the name was appended.
    [[nodiscard]] inline bool append_candidate(std::vector<std::string>& names,
        std::vector<std::string>& keys, std::string_view name, std::string_view canonical_key, bool unequip)
    {
        if (names.size() == Max_Candidates) return false;
        if (!candidate_matches(canonical_key, unequip)) return false;
        for (std::string const& key : keys)
            if (key == canonical_key) return false;
        names.emplace_back(name);
        keys.emplace_back(canonical_key);
        return true;
    }

    // The hand-type codes the typed equip base covers, in WEAPON_TYPE order. The walk only
    // runs for these: a two-hander or a staff has no per-type branch in the equipped
    // behaviour and falls straight through to the policy bases.
    [[nodiscard]] constexpr bool typed_hand_type(int weapon_type)
    {
        return weapon_type == 2 || weapon_type == 3 || weapon_type == 4;
    }

    // Comparing the walk's prediction with the clip the engine actually activated.
    // not_comparable covers the cases where equality would be meaningless: no prediction,
    // no observed activation, or two different clips whose names happen to canonicalise the
    // same way is fine — the distinction that matters is "both named a clip".
    enum class ActivationMatch
    {
        e_equal, e_mismatch, e_not_comparable
    };

    // Both inputs must be canonical (lowercase, backslashes) — callers run them through
    // canonical_animation_path first, like the base-animation cache does.
    [[nodiscard]] constexpr ActivationMatch compare_activation(
        std::string_view predicted_key, std::string_view activated_key)
    {
        if (predicted_key.empty() || activated_key.empty()) return ActivationMatch::e_not_comparable;
        return predicted_key == activated_key ? ActivationMatch::e_equal : ActivationMatch::e_mismatch;
    }

    // Whether a mismatch is grounds for the panel to take the engine's name instead of its
    // own prediction. Only a real mismatch qualifies: not_comparable must never rewrite the
    // query, because that would replace a correct typed base with whatever clip happened to
    // activate last (an idle, a locomotion variant, another weapon's branch).
    [[nodiscard]] constexpr bool adopt_engine_name(ActivationMatch match)
    {
        return match == ActivationMatch::e_mismatch;
    }
}
PLUGIN_NAMESPACE_END
