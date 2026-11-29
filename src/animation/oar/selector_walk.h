//
// Created by AmazingBuff on 2026/11/29.
//
#pragma once
#include <string>
#include <vector>

namespace RE
{
	class hkbBehaviorGraph;
}

PLUGIN_NAMESPACE_BEGIN
namespace oar
{
    // Reads the behavior graph's own per-type selection logic — variable-bound state-machine
    // startStateId and ManualSelector selectedGeneratorIndex bindings (see
    // docs/diagnostics/selector-walk-v138-20261129/README.md) — instead of guessing base names
    // from a policy table. The engine picks a clip by writing a hand-type variable and letting
    // the bound selector index into its candidate array; the walk mirrors exactly that read.
    //
    // selector_equip_bases orders the candidates for the panel's OAR base query: the clips under
    // the candidate the weapon's type code selects first, then every other candidate of the same
    // selectors (phase-matched: unequip-named selectors lead unequip queries). An unavailable
    // graph or no hand-type bound selectors yields an empty list and the caller falls back to
    // the policy bases (v136/v137 behaviour).
    [[nodiscard]] std::vector<std::string> selector_equip_bases(
        RE::hkbBehaviorGraph& behavior, int weapon_type, bool unequip);

    // Every clip name the hand-type/equipped-bound selectors offer — the seed extension that
    // lets the OAR base cache resolve the names selector_equip_bases returns.
    [[nodiscard]] std::vector<std::string> selector_seed_names(RE::hkbBehaviorGraph& behavior);
}
PLUGIN_NAMESPACE_END
