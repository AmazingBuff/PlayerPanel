//
// Engine-free policy for the native animation query feasibility stage 1 (2026-12-19).
//
// The stage-1 audit (docs/diagnostics/native-query-stage1-20261219/README.md) pinned the
// engine's IDLE condition tree and the A/B call chains. This header owns the parts that
// can be verified without a game:
//
//   * the hand-order boundary between the engine conditions (left 0 / right 1) and the
//     panel's hand array (right 0 / left 1);
//   * -1 (unknown) versus 0 (empty) replaced-type values;
//   * default-object admission (the engine keeps 366 = kTotal as an unused probe and the
//     panel must never reuse it);
//   * the condition dependency table the stage-2 virtual-context plan is built on;
//   * the project-scoped candidate boundary (a same-name event in another project must not
//     be taken);
//   * request-generation freshness and the invalid-source admission gate.
//
// Nothing here calls the game, the player, or any manager. The test
// tests/native_query_policy_test.cpp exercises every rule below.
//
#pragma once

#include "animation/action.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace animation::native_query
{
    // ---------------------------------------------------------------------------------
    // Default objects. The enum values are the BGSDefaultObjectManager indices the engine
    // reads (kActionDraw=67, kActionShieldChange=82, ...). 0x16E (366) is kTotal: 13106
    // passes it to 43625 as an uninitialised probe, which resolves to no action. It is
    // never a real default object.
    // ---------------------------------------------------------------------------------
    inline constexpr std::uint32_t DefaultObject_ActionDraw = 67;
    inline constexpr std::uint32_t DefaultObject_ActionSheath = 68;
    inline constexpr std::uint32_t DefaultObject_ActionForceEquip = 81;
    inline constexpr std::uint32_t DefaultObject_ActionShieldChange = 82;
    inline constexpr std::uint32_t DefaultObject_TotalProbe = 0x16E;

    // This selects a real-actor comparison only. A stable idle is not a draw.
    [[nodiscard]] constexpr std::optional<std::uint32_t> intent_default_object(
        ActionKind kind, std::string_view panel_event) noexcept
    {
        if (kind == ActionKind::e_unequip) return DefaultObject_ActionSheath;
        if (kind != ActionKind::e_equip) return std::nullopt;
        if (panel_event == "WeapEquip" || panel_event == "Magic_Equip") return DefaultObject_ActionDraw;
        return DefaultObject_ActionForceEquip;
    }

    using PanelHands = std::array<std::uint32_t, 2>;

    struct SegmentContext
    {
        PanelHands hands;
        bool drawn;
    };

    [[nodiscard]] constexpr SegmentContext segment_context(PanelHands current,
        std::optional<PanelHands> override_hands, bool projected_drawn) noexcept
    {
        return { override_hands.value_or(current), projected_drawn };
    }

    struct DefaultObjectAdmission
    {
        bool admitted = false;
        std::string_view reason;
    };

    // The four audited defaults are the only ones the panel may query. The 366 probe and
    // anything outside the four are refused before the engine call.
    [[nodiscard]] constexpr DefaultObjectAdmission admit_default_object(std::uint32_t id)
    {
        switch (id)
        {
        case DefaultObject_ActionDraw: return { true, "action-draw" };
        case DefaultObject_ActionSheath: return { true, "action-sheath" };
        case DefaultObject_ActionForceEquip: return { true, "action-force-equip" };
        case DefaultObject_ActionShieldChange: return { true, "action-shield-change" };
        case DefaultObject_TotalProbe: return { false, "kTotal-probe-not-an-action" };
        default: return { false, "default-object-out-of-audited-set" };
        }
    }

    // 43645 reads BGSDefaultObjectManager+0xB90 (initialised bit) then objects[id]. When
    // the bit is clear or the object is null it still constructs the ActionData with a
    // null target; 37147 then resolves nothing. The gate must refuse before that call.
    struct DefaultObjectState
    {
        std::uint32_t id = 0;
        bool manager_initialised = false;
        bool object_present = false;
    };

    struct DefaultObjectGate
    {
        bool proceed = false;
        std::string_view reason;
    };

    [[nodiscard]] constexpr DefaultObjectGate gate_default_object(DefaultObjectState const& state)
    {
        const DefaultObjectAdmission admission = admit_default_object(state.id);
        if (!admission.admitted)
            return { false, admission.reason };
        if (!state.manager_initialised)
            return { false, "default-object-manager-uninitialised" };
        if (!state.object_present)
            return { false, "default-object-missing" };
        return { true, "ok" };
    }

    // ---------------------------------------------------------------------------------
    // Hand order. Engine conditions 597/664 index by hand: left = 0, right = 1.
    // The panel's own arrays are right = 0, left = 1. Convert once at the boundary and
    // never pass a panel array straight into an engine condition.
    // ---------------------------------------------------------------------------------
    enum class EngineHand : std::uint8_t { e_left = 0, e_right = 1 };
    enum class PanelHand : std::uint8_t { e_right = 0, e_left = 1 };

    // The two enumerations intentionally give the slots opposite meanings: engine slot 0
    // is the left hand, panel slot 0 is the right hand. Convert by label, never by cast.
    [[nodiscard]] constexpr PanelHand panel_hand(EngineHand hand)
    {
        return hand == EngineHand::e_left ? PanelHand::e_left : PanelHand::e_right;
    }
    [[nodiscard]] constexpr EngineHand engine_hand(PanelHand hand)
    {
        return hand == PanelHand::e_left ? EngineHand::e_left : EngineHand::e_right;
    }

    // Values of the engine's per-hand type: 0 empty, 1..9 WEAPON_TYPE (5/6 two-handed,
    // 7 bow, 8 staff, 9 crossbow), 10 shield, 11 torch, 12..16 spell schools, 17 scroll,
    // 18 light. -1 is unknown and is not the same as 0.
    inline constexpr std::int8_t EquippedType_Empty = 0;
    inline constexpr std::int8_t EquippedType_Unknown = -1;
    inline constexpr std::int8_t EquippedType_Torch = 11;
    inline constexpr std::int8_t EquippedType_Shield = 10;
    inline constexpr std::int8_t EquippedType_Staff = 8;
    inline constexpr std::int8_t EquippedType_Scroll = 17;

    struct HandTypes
    {
        std::int8_t left = EquippedType_Empty;   // engine order
        std::int8_t right = EquippedType_Empty;  // engine order
    };

    // Build the two engine values from the panel's right/left hand entries. A missing or
    // unreadable form stays unknown (-1), never 0.
    [[nodiscard]] constexpr HandTypes engine_hand_types(std::optional<std::int8_t> panel_right,
        std::optional<std::int8_t> panel_left)
    {
        HandTypes types;
        types.left = panel_left.value_or(EquippedType_Unknown);
        types.right = panel_right.value_or(EquippedType_Unknown);
        return types;
    }

    [[nodiscard]] constexpr std::int8_t hand_type(HandTypes const& types, EngineHand hand)
    {
        return hand == EngineHand::e_left ? types.left : types.right;
    }

    // A 597/664 CTDA stores the hand in param1: 0 = left, 1 = right.
    [[nodiscard]] constexpr std::int8_t covered_hand_type(HandTypes const& types, std::uint32_t conditionParam1)
    {
        return conditionParam1 == 1u ? types.right : types.left;
    }

    // ---------------------------------------------------------------------------------
    // Condition evaluation. A CTDA comparator in the three-value language: a missing or
    // unknown value never satisfies equality and never equals zero.
    // ---------------------------------------------------------------------------------
    enum class CompareOp : std::uint8_t
    {
        e_equal = 0, e_not_equal = 1, e_greater = 2, e_greater_equal = 3, e_less = 4, e_less_equal = 5
    };

    struct ConditionValue
    {
        bool known = false;
        double value = 0.0;
    };

    [[nodiscard]] constexpr ConditionValue known_value(double value) { return { true, value }; }
    [[nodiscard]] constexpr ConditionValue unknown_value() { return { false, 0.0 }; }

    [[nodiscard]] constexpr bool compare_condition(CompareOp op, ConditionValue lhs, double rhs)
    {
        if (!lhs.known)
            return false;
        switch (op)
        {
        case CompareOp::e_equal: return lhs.value == rhs;
        case CompareOp::e_not_equal: return lhs.value != rhs;
        case CompareOp::e_greater: return lhs.value > rhs;
        case CompareOp::e_greater_equal: return lhs.value >= rhs;
        case CompareOp::e_less: return lhs.value < rhs;
        case CompareOp::e_less_equal: return lhs.value <= rhs;
        default: return false;
        }
    }

    // One CTDA record as the engine evaluates it: the OR bit joins the next record at the
    // same rank. A run of OR records is true when any of them is true; AND runs need all.
    struct ConditionRecord
    {
        std::uint32_t function = 0;
        CompareOp op = CompareOp::e_equal;
        bool is_or = false;
        double comparison_value = 0.0;
        std::uint32_t param1 = 0;  // hand for 597/664; graph-variable string pointer for 675
        ConditionValue observed;
    };

    [[nodiscard]] inline bool evaluate_condition_list(std::vector<ConditionRecord> const& records)
    {
        if (records.empty())
            return true;
        bool current = false;
        for (std::size_t i = 0; i < records.size(); ++i)
        {
            const bool result = compare_condition(records[i].op, records[i].observed, records[i].comparison_value);
            if (i == 0)
            {
                current = result;
                continue;
            }
            if (records[i - 1].is_or)
                current = current || result;
            else
            {
                if (!current)
                    return false;
                current = result;
            }
        }
        return current;
    }

    // ---------------------------------------------------------------------------------
    // Condition dependency table. Every condition the winning trees (ActionDraw 85,
    // ActionSheath 75, ActionForceEquip 339 nodes) actually use.
    // ---------------------------------------------------------------------------------
    enum class ConditionSource : std::uint8_t
    {
        e_panel_state,       // can be supplied from the panel's own observation
        e_derivable,         // derivable from panel state (e.g. graph variables from forms)
        e_not_tracked,       // the panel has no such state
        e_unknown            // needs an in-game check
    };

    struct ConditionDependency
    {
        std::uint32_t function;
        ConditionSource source;
        std::string_view name;
        std::string_view note;
    };

    inline constexpr ConditionDependency Condition_Dependencies[]{
        { 101, ConditionSource::e_panel_state, "IsWeaponMagicOut", "panel drawn/projected-drawn; world bit may differ" },
        { 597, ConditionSource::e_panel_state, "GetEquippedItemType", "engine hand order left 0 / right 1; unknown -1 != empty 0" },
        { 664, ConditionSource::e_panel_state, "GetReplacedItemType", "previous accepted hand types; -1 unknown; world value may be stale" },
        { 675, ConditionSource::e_derivable, "GetGraphVariableInt", "bWantMountedWeaponAnims and iRightHandType derive from panel forms" },
        { 72, ConditionSource::e_unknown, "GetIsID", "p1=7 reference not resolved in the audit" },
        { 185, ConditionSource::e_panel_state, "IsSwimming", "standing idle = false" },
        { 313, ConditionSource::e_panel_state, "GetPairedAnimation", "standing idle = false" },
        { 574, ConditionSource::e_panel_state, "GetAttackState", "standing idle = false" },
        { 580, ConditionSource::e_panel_state, "IsBleedingOut", "standing idle = false" },
        { 672, ConditionSource::e_panel_state, "IsAttacking", "standing idle = false" },
        { 706, ConditionSource::e_not_tracked, "HasBoundWeaponEquipped", "panel does not track bound weapons" },
        { 714, ConditionSource::e_panel_state, "IsBeingRidden", "non-mount = false" },
        { 725, ConditionSource::e_panel_state, "GetKnockStateEnum", "standing idle = 0" },
        { 730, ConditionSource::e_panel_state, "IsOnFlyingMount", "standing idle = false" },
    };

    [[nodiscard]] constexpr ConditionDependency const* find_dependency(std::uint32_t function)
    {
        for (ConditionDependency const& dependency : Condition_Dependencies)
            if (dependency.function == function)
                return &dependency;
        return nullptr;
    }

    // Whether a record can be evaluated from the panel's local context at all. Stage 2
    // only asks the engine about records the panel can name a source for.
    [[nodiscard]] constexpr bool locally_evaluable(std::uint32_t function)
    {
        const ConditionDependency* dependency = find_dependency(function);
        return dependency && dependency->source != ConditionSource::e_unknown &&
            dependency->source != ConditionSource::e_not_tracked;
    }

    // ---------------------------------------------------------------------------------
    // Project-scoped candidates. 63595 resolves an event id inside a project's own table
    // (ProjectDBData+0xC8 keyed by the graph's project name at +0x1F0). A candidate list
    // that dropped the project name would let the first same-name entry in another
    // project win; the policy makes the project part of the identity.
    // ---------------------------------------------------------------------------------
    struct EventCandidate
    {
        std::string project;
        std::string event_name;
        std::string clip_name;
        bool is_sequence = false;
    };

    struct ProjectSelection
    {
        enum class Outcome : std::uint8_t { e_none, e_selected, e_ambiguous, e_sequence_unsupported };
        Outcome outcome = Outcome::e_none;
        std::vector<EventCandidate> matches;
        std::string_view reason;
    };

    // Select from the candidates of exactly one project. Zero matches is none; one match
    // is selected; two or more is ambiguous and returns every match, never just the first;
    // a sequence result is refused until the sequence state is known.
    [[nodiscard]] inline ProjectSelection select_project_candidates(std::vector<EventCandidate> const& candidates,
        std::string_view project, std::string_view event_name)
    {
        ProjectSelection selection;
        for (EventCandidate const& candidate : candidates)
            if (candidate.project == project && candidate.event_name == event_name)
                selection.matches.push_back(candidate);
        if (selection.matches.empty())
        {
            selection.outcome = ProjectSelection::Outcome::e_none;
            selection.reason = "no-match-in-project";
            return selection;
        }
        if (selection.matches.size() > 1)
        {
            selection.outcome = ProjectSelection::Outcome::e_ambiguous;
            selection.reason = "multiple-candidates";
            return selection;
        }
        if (selection.matches.front().is_sequence)
        {
            selection.outcome = ProjectSelection::Outcome::e_sequence_unsupported;
            selection.reason = "sequence-unsupported";
            return selection;
        }
        selection.outcome = ProjectSelection::Outcome::e_selected;
        selection.reason = "ok";
        return selection;
    }

    // ---------------------------------------------------------------------------------
    // Stage-3A resource query admission: 43625 needs the audited default-object id, a
    // non-empty project name (first-level hash key of 32665), and a bounded output list.
    // The out list records are 12-byte BSResource::ID triples {file, ext[4], dir}.
    // ---------------------------------------------------------------------------------
    struct ResourceQueryAdmission
    {
        bool admitted = false;
        std::string_view reason;
    };

    [[nodiscard]] inline ResourceQueryAdmission admit_resource_query(std::uint32_t dobj_id,
        bool project_present, std::size_t returned_count)
    {
        if (!admit_default_object(dobj_id).admitted)
            return { false, "default-object-not-admitted" };
        if (!project_present)
            return { false, "project-missing" };
        if (returned_count > 64)
            return { false, "result-size-over-log-cap" };
        return { true, "ok" };
    }

    // ---------------------------------------------------------------------------------
    // The resource table takes graph types (magic 9, crossbow 12), not the
    // equipped-item condition values above. Compare identical grid cells with
    // and without the integer mounted parameter. No graph word is changed.
    // ---------------------------------------------------------------------------------
    inline constexpr std::int32_t MatrixHandMin = 0;
    inline constexpr std::int32_t MatrixHandMax = 12;
    inline constexpr std::size_t MatrixHandCount = static_cast<std::size_t>(MatrixHandMax - MatrixHandMin + 1);
    inline constexpr std::size_t MatrixCellCount = MatrixHandCount * MatrixHandCount;
    inline constexpr std::size_t MatrixSessionComboLimit = 12;
    inline constexpr std::string_view MountedParameter = "iWantMountedWeaponAnims";
    inline constexpr std::size_t ProjectRecordLimit = 512;

    struct FilterCase
    {
        std::int32_t left;
        std::int32_t right;
        std::optional<std::int32_t> mounted;

        [[nodiscard]] constexpr std::uint32_t size() const noexcept { return mounted ? 3u : 2u; }
    };

    [[nodiscard]] constexpr std::array<FilterCase, 2> filter_pair(std::int32_t left, std::int32_t right)
    {
        return { FilterCase{ left, right, std::nullopt }, FilterCase{ left, right, 0 } };
    }

    [[nodiscard]] constexpr bool matrix_hand_in_range(std::int32_t a_value) noexcept
    {
        return a_value >= MatrixHandMin && a_value <= MatrixHandMax;
    }

    [[nodiscard]] constexpr std::size_t matrix_grid_size() noexcept
    {
        return MatrixCellCount;
    }

    struct MatrixRunAdmission
    {
        bool run = false;
        bool skip = false;
        std::string_view reason;
    };

    [[nodiscard]] constexpr MatrixRunAdmission admit_matrix_run(bool a_already_ran,
        std::size_t a_completed_combos) noexcept
    {
        if (a_already_ran)
            return { false, true, "duplicate" };
        if (a_completed_combos >= MatrixSessionComboLimit)
            return { false, true, "session-cap" };
        return { true, false, "ok" };
    }

    // Engine container header shared by the 0x20-byte resource list (68160/68175) and
    // the 16-byte-element synthetic filter passed to 32628/32633: allocator at +0x00,
    // data at +0x08, capacity at +0x10, size at +0x18. The capacity and size dwords
    // occupy the low half of the two trailing qwords on little-endian Windows x64.
    [[nodiscard]] constexpr std::array<std::uint64_t, 4> make_resource_array_header(
        std::uint64_t a_data, std::uint32_t a_capacity, std::uint32_t a_size) noexcept
    {
        return { 0, a_data, a_capacity, a_size };
    }
    static_assert(sizeof(std::array<std::uint64_t, 4>) == 0x20);

    // ---------------------------------------------------------------------------------
    // Request freshness and source admission.
    // ---------------------------------------------------------------------------------
    struct RequestIdentity
    {
        std::uint64_t generation = 0;
        std::uint64_t source_generation = 0;
    };

    // A result is usable only when it belongs to the current request generation and the
    // source graph snapshot it was computed against is still current.
    [[nodiscard]] constexpr bool request_fresh(RequestIdentity const& result, RequestIdentity const& current)
    {
        return result.generation == current.generation && result.source_generation == current.source_generation &&
            current.generation != 0;
    }

    // Stage 3B observes the manager's default graph only. A successful check
    // establishes event availability, never permission to invoke the predictor.
    struct PredictionGate
    {
        bool source_current = false;
        bool manager_present = false;
        bool index_valid = false;
        bool same_graph = false;
        bool third_person = false;
        bool active = false;
        bool project_present = false;
        bool event_resolved = false;
        std::optional<std::int32_t> event_id;
    };

    [[nodiscard]] constexpr std::string_view prediction_gate_reason(PredictionGate const& gate)
    {
        if (!gate.source_current) return "source-invalid";
        if (!gate.manager_present) return "manager-missing";
        if (!gate.index_valid) return "invalid-active-index";
        if (!gate.same_graph) return "graph-mismatch";
        if (!gate.third_person) return "third-person-mismatch";
        if (!gate.active) return "behavior-inactive";
        if (!gate.project_present) return "project-missing";
        if (!gate.event_resolved) return "event-unresolved";
        if (!gate.event_id) return "event-unmapped";
        if (*gate.event_id < 0) return "invalid-event-id";
        return "ok";
    }

    // v243-v245 (C-3B-PRED v1 / C-3B-SCAN v1 / C-3B-SCAN-DIAG v1): the v242 gate alone is
    // not enough to call 32696. v245 is a fixed scan-only diagnostic build: every call is
    // refused, while the first applicable blocker is still reported in priority order.
    struct PredictionCallAdmission
    {
        bool admitted = false;
        std::string_view reason;
    };

    // v245 is a fixed scan-only diagnostic build. This constant is kept by the probe and
    // tests as a build-level assertion; admit_prediction_call() has no admitted path.
    inline constexpr bool PredictionCallScanOnly = true;
    static_assert(PredictionCallScanOnly);

    [[nodiscard]] constexpr PredictionCallAdmission admit_prediction_call(PredictionGate const& a_gate,
        bool a_baseline_partial, bool a_state_machine_inactive, bool a_random_transition_event,
        bool a_template_event_match, bool a_template_scan_truncated, bool a_prng_readable) noexcept
    {
        const auto gate = prediction_gate_reason(a_gate);
        if (gate != "ok") return { false, gate };
        if (a_baseline_partial) return { false, "baseline-partial" };
        if (a_state_machine_inactive) return { false, "state-machine-inactive" };
        if (a_random_transition_event || a_template_event_match)
            return { false, "random-transition-event" };
        if (a_template_scan_truncated) return { false, "template-scan-truncated" };
        if (!a_prng_readable) return { false, "prng-unreadable" };
        return { false, "scan-only" };
    }

    struct PrivatePredictionAdmission
    {
        bool admitted = false;
        std::string_view reason;
    };

    // C-3B-PRIV v1: world graph snapshots are compared by the caller; this admission
    // only checks the process circuit breaker and world snapshot completeness.
    [[nodiscard]] constexpr PrivatePredictionAdmission admit_private_prediction(
        bool a_circuit_open, bool a_baseline_partial, bool a_world_prng_readable) noexcept
    {
        if (a_circuit_open) return { false, "circuit-open" };
        if (a_baseline_partial) return { false, "baseline-partial" };
        if (!a_world_prng_readable) return { false, "prng-unreadable" };
        return { true, "ok" };
    }

    inline constexpr std::size_t PredictionCallRecordLimit = 16;

    [[nodiscard]] constexpr bool prediction_call_truncated(std::size_t a_count) noexcept
    {
        return a_count > PredictionCallRecordLimit;
    }

    struct SourceAdmission
    {
        bool admitted = false;
        std::string_view reason;
    };

    // The engine's own 24602 returns null for a null action data; 43625 additionally needs
    // an actor (type 0x3E at +0x1A). A destroyed/empty source is refused before any call.
    [[nodiscard]] constexpr SourceAdmission admit_source(bool source_present, bool source_is_actor,
        std::uint64_t source_generation, std::uint64_t expected_generation)
    {
        if (!source_present)
            return { false, "source-missing" };
        if (!source_is_actor)
            return { false, "source-not-actor" };
        if (source_generation == 0 || source_generation != expected_generation)
            return { false, "source-generation-mismatch" };
        return { true, "ok" };
    }

    // ---------------------------------------------------------------------------------
    // 101 IsWeaponMagicOut / weapon drawn state. The engine reads the actor's raw
    // WEAPON_STATE (3 alive states count as drawn: kDrawn, kWantToSheathe, kSheathing);
    // kWantToDraw/kDrawing still report false. Mirrors ActorState::IsWeaponDrawn and the
    // v240 helper Util::actor_weapon_drawn (which reads the runtime-correct ActorState base).
    // ---------------------------------------------------------------------------------
    enum class WeaponState : std::uint32_t
    {
        kSheathed = 0,
        kWantToDraw = 1,
        kDrawing = 2,
        kDrawn = 3,
        kWantToSheathe = 4,
        kSheathing = 5,
    };

    [[nodiscard]] constexpr bool weapon_state_is_drawn(std::uint32_t state) noexcept
    {
        return state == 3u || state == 4u || state == 5u;
    }

    // ---------------------------------------------------------------------------------
    // Replaced-type comparison helpers used by the 664 conditions: -1 OR 0 is how the
    // engine says "no previous weapon"; a known value must be compared with its own
    // numeric meaning, never folded into the empty case.
    // ---------------------------------------------------------------------------------
    [[nodiscard]] constexpr bool replaced_type_is_absent(std::int8_t replaced)
    {
        return replaced == EquippedType_Unknown || replaced == EquippedType_Empty;
    }

    [[nodiscard]] constexpr bool replaced_type_matches_condition(bool is_or_group, std::int8_t replaced,
        double comparison)
    {
        const double value = static_cast<double>(replaced);
        if (is_or_group)
        {
            // The engine's "== -1 OR == 0" pair is true for either -1 or 0. A known old
            // weapon (e.g. 1) stays false for both; the OR group adds no equality with
            // the former weapon's own value.
            return (replaced == EquippedType_Unknown && (comparison == 0.0 || comparison == -1.0)) ||
                (replaced == EquippedType_Empty && (comparison == 0.0 || comparison == -1.0)) ||
                (value == comparison && replaced != EquippedType_Unknown && replaced != EquippedType_Empty);
        }
        return value == comparison;
    }

    // Stage-2 virtual context: the values the panel can state without touching the
    // player. Anything left std::nullopt is "cannot supply" and must not be defaulted to 0.
    struct VirtualConditionInput
    {
        bool weapon_drawn = false;
        std::optional<std::int8_t> replaced_right;   // engine value, -1 unknown
        std::optional<std::int8_t> replaced_left;
        bool mounted_weapon_anims = false;
        std::optional<std::int8_t> right_hand_type;
        std::optional<std::int8_t> left_hand_type;
        bool swimming = false;
        bool attacking = false;
        bool knock_state_zero = true;
        bool paired_animation = false;
        bool bleeding_out = false;
        bool on_flying_mount = false;
        bool being_ridden = false;
        std::optional<bool> has_bound_weapon;
    };

    // C-3B-SIGNOFF v1 (2026-12-27, contract section 3.1): only exact raw value 3 enables
    // three-trial frozen-window repeat probing; every other raw integer normalizes to 1.
    [[nodiscard]] inline constexpr int normalize_prediction_trials(int raw) noexcept
    {
        return raw == 3 ? 3 : 1;
    }
}
PLUGIN_NAMESPACE_END
