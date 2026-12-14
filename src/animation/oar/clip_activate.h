//
// Native clip activation observation (2026-11-30).
//
// The walk predicts which clip the engine will activate for a given hand-type code; until
// now nothing compared that prediction with what the engine actually activated. This module
// hangs a read-only detour on hkbClipGenerator::Activate (vtable slot 04, address-library ID
// 59252 / RVA 0xACD750 on AE 1.6.1170), records the activation's graph identity and the
// clip's own animationName, and lets the caller compare it against the walk's answer.
//
// The world watch calls the installed chain first and records OAR's finalized name. The
// private projection scope captures the authored name before native activation and keeps
// scratch clips out of the world watch.
//
#pragma once

#include "animation/oar/selector_walk_policy.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace RE
{
	class hkbBehaviorGraph;
	class hkbCharacter;
	class hkbClipGenerator;
	class hkbContext;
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
        // v217: a monotonic sequence number, assigned under the ring lock. The rings are
        // fixed-capacity vectors that erase from the front, so a vector index is not a stable
        // identity: once the ring is full every new entry reuses an index below the old size,
        // and a watermark compared against indices classifies all of them as pre-window. The
        // 2026-12-13 run did exactly that (pre-window-ring=256 against a 256-entry ring, so
        // every row printed pre-window=1). A reader records the newest sequence it saw when it
        // armed and compares against that instead.
        std::uint64_t sequence{ 0 };
    };

    // Installs the detour. Returns false when the site or the transaction is unavailable; the
    // caller keeps running without observation. Idempotent.
    bool install(std::string* error, bool projection = false);

    void remove();

    [[nodiscard]] bool installed();

    [[nodiscard]] std::string_view projection_route();

    // Value-only trace of a private activation. No Havok references or payloads
    // are retained across calls to the engine.
    struct TriggerSample
    {
        std::uint32_t event_id{};
        float time{};
        bool relative_to_end{};
        bool acyclic{};
        bool annotation{};
    };

    struct PlaybackSample
    {
        float start{};
        float local{};
        float speed{};
        float enforced{};
        float crop_start{};
        float crop_end{};
        std::uint16_t binding_index{};
        std::uint8_t mode{};
        std::uint8_t flags{};
        bool at_end{};
        bool ping_pong_backward{};
        bool ignore_start{};
        std::string_view control{ "absent" };
        float control_local{};
        float control_speed{};
        float duration{};
        std::array<TriggerSample, 8> triggers{};
        std::int32_t trigger_count{};
        std::size_t copied{};
    };

    [[nodiscard]] PlaybackSample read_playback(RE::hkbClipGenerator const& clip) noexcept;

    struct ProjectionCapture
    {
        // A non-null return reserves this invocation's slot until native Activate returns.
        using Observe = PlaybackSample* (*)(void*, RE::hkbClipGenerator const&, RE::hkbContext const&) noexcept;

        RE::hkbCharacter const* character;
        RE::hkbBehaviorGraph const* root;
        void* state;
        Observe observe;
        std::string_view failure;
    };

    class ProjectionScope final
    {
    public:
        explicit ProjectionScope(ProjectionCapture& capture) noexcept;
        ~ProjectionScope();
        ProjectionScope(ProjectionScope const&) = delete;
        ProjectionScope& operator=(ProjectionScope const&) = delete;

    private:
        ProjectionCapture* m_previous;
    };

    // Activations recorded since the last drain, oldest first. The ring drops the oldest
    // entries beyond the cap; dropped() counts them so a truncated window is visible.
    //
    // v196: arm_recording() turns the detour's copy on and the shared ring is what a window reads.
    //
    // The history is worth keeping because three filtering schemes failed for the same reason: a
    // pointer identity decided before the events arrive cannot match an identity the engine only
    // reveals with the event. v190 used the shared ring and mis-counted it (1589 "foreign" rows
    // was the same 256 entries re-read every frame). v191 filtered on context.behavior and
    // matched nothing because the field names a subgraph. v193 widened to a set from the active
    // list; v195 proved nodeInfo.behavior and context.behavior are the same address, but the
    // activation lands before the frame that would have armed it. So: stop filtering. A six
    // second window sees ~26 Activate calls, well under the cap, and the reader picks by name.
    void arm_recording();
    void disarm_recording();
    [[nodiscard]] bool recording_armed();

    [[nodiscard]] std::vector<Activation> drain_watched();
    [[nodiscard]] std::size_t watched_dropped();

    // v192: why the watched ring may be empty even though activations happened.
    //
    // The 2026-12-06 runs recorded total_activations in the thousands while the watched ring
    // held one entry, and every CONTEXT TABLE sample printed ctx-behavior=0x0. That is the
    // signature of a null identity: hkbContext::behavior (+0x08) is empty on the activate path,
    // so the old filter compared null against the watched graph and dropped everything. The
    // counter now separates "context field was set" from "had to fall back to the character",
    // and the missed samples name up to 16 clips that resolved to some other graph.
    struct WatchDiagnostics
    {
        std::uint32_t seen{ 0 };              // record() calls since the last reset
        std::uint32_t without_fallback{ 0 };  // context.behavior was non-null
        std::uint32_t via_character{ 0 };     // resolved through hkbCharacter +0x58
        std::uint32_t unresolved{ 0 };        // neither field named a graph
        struct Missed
        {
            std::uint32_t index;
            char name[96];
            void const* graph;
        };
        std::array<Missed, 16> missed{};
        std::size_t missed_count{ 0 };
    };
    [[nodiscard]] WatchDiagnostics watch_diagnostics();
    void reset_watch_diagnostics();

    [[nodiscard]] std::vector<Activation> drain();
    [[nodiscard]] std::size_t dropped();

    // The most recent world-watch activation for one behaviour, regardless of intervening
    // activations. The ordinary preview's synthetic carrier never calls Activate.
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
