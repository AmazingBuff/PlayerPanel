//
// Native clip activation observation (2026-11-30).
//
// The walk predicts which clip the engine will activate for a given hand-type code; until
// now nothing compared that prediction with what the engine actually activated. This module
// hangs a read-only detour on hkbClipGenerator::Activate (vtable slot 04, address-library ID
// 59252 / RVA 0xACD750 on AE 1.6.1170), records the activation's graph identity and the
// clip's own animationName, and lets the caller compare it against the walk's answer.
//
// Read-only by construction: the detour calls the original first, then reads fields that the
// original already finalized. OAR installs its own hook on the same slot and decides the
// replacement inside its call, so the name read here is whatever OAR left in animationName —
// which is exactly the value the engine plays.
//
#pragma once

#include "animation/oar/selector_walk_policy.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace RE
{
	class hkbBehaviorGraph;
	class hkbClipGenerator;
}

PLUGIN_NAMESPACE_BEGIN
namespace oar::clip_activate
{
    // What one activation recorded. graph is the behaviour the activation happened in, which
    // is how the caller separates the panel's puppet graph from the world graph.
    struct Activation
    {
        RE::hkbClipGenerator* clip;
        RE::hkbBehaviorGraph* graph;
        std::string name;
    };

    // Installs the detour. Returns false when the site or the transaction is unavailable; the
    // caller keeps running without observation. Idempotent.
    bool install(std::string* error);

    void remove();

    [[nodiscard]] bool installed();

    // Activations recorded since the last drain, oldest first. The ring drops the oldest
    // entries beyond the cap; dropped() counts them so a truncated window is visible.
    [[nodiscard]] std::vector<Activation> drain();
    [[nodiscard]] std::size_t dropped();

    // The most recent activation recorded for one behaviour, regardless of how many other
    // activations happened since. The panel opens long after the world graph activated its
    // equip clip — the preview never calls Activate at all (its clip carrier is a synthetic
    // hkbClipGenerator that is never registered, activated, updated or sent events), so the
    // world's last activation is the only engine-side evidence available at query time.
    [[nodiscard]] std::optional<Activation> latest_for(RE::hkbBehaviorGraph const* graph);

    // The most recent activation for one behaviour whose clip filename carries the given
    // stem (e.g. "equip" or "unequip"), so a stale idle activation cannot answer an equip
    // query. Returns nullopt when the graph never activated such a clip.
    [[nodiscard]] std::optional<Activation> latest_for(RE::hkbBehaviorGraph const* graph,
        std::string_view filename_contains, bool exclude_contains);

    // The comparison the panel runs once per equip/unequip query: predicted is the walk's
    // first candidate, activated is the name the engine actually used for that graph. A clip
    // name is compared by its canonical form, and only when both sides name a clip; an empty
    // prediction or an activation from another graph is not a mismatch.
    using Match = walk_policy::ActivationMatch;

    [[nodiscard]] Match compare(std::string_view predicted, std::string_view activated);

    // Log token for a comparison result.
    [[nodiscard]] constexpr std::string_view match_name(Match match)
    {
        switch (match)
        {
        case Match::e_equal:          return "equal";
        case Match::e_mismatch:       return "mismatch";
        case Match::e_not_comparable: return "not-comparable";
        }
        return "not-comparable";
    }

    // Reads the clip's own animationName. Kept separate so the comparison can be tested
    // without an engine object.
    [[nodiscard]] std::string clip_name(RE::hkbClipGenerator const& clip);

    // Resolves the behaviour whose activation this is. hkbContext carries both the character
    // and the behaviour; the behaviour is the stable identity across frames.
    [[nodiscard]] RE::hkbBehaviorGraph* context_graph(void const* context);
}
PLUGIN_NAMESPACE_END
