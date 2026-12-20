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
    // The probe's default-object intent mapping: equip -> 81, unequip -> 68, otherwise 67.
    // 82 is never selected until a shield transition is identified; 366 is refused.
    void intent_maps_to_an_admitted_default_object()
    {
        auto intent_object = [](std::uint32_t action_kind) {
            if (action_kind == 3u) return nq::DefaultObject_ActionSheath;
            if (action_kind == 2u) return nq::DefaultObject_ActionForceEquip;
            return nq::DefaultObject_ActionDraw;
        };
        // ActionKind order: 0 standing-idle, 1 weapon-idle, 2 equip, 3 unequip.
        assert(intent_object(0) == 67);
        assert(intent_object(1) == 67);
        assert(intent_object(2) == 81);
        assert(intent_object(3) == 68);
        assert(nq::admit_default_object(intent_object(0)).admitted);
        assert(nq::admit_default_object(intent_object(2)).admitted);
        assert(nq::admit_default_object(intent_object(3)).admitted);
        // The shield-change default has no IDLE tree and is not probed by the stage-2 build.
        assert(intent_object(0) != 82 && intent_object(3) != 82);
        assert(!nq::admit_default_object(366).admitted);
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
}

int main()
{
    intent_maps_to_an_admitted_default_object();
    probe_gates_missing_default_object_before_the_call();
    virtual_context_keeps_previous_hands_separate_from_real_hands();
    probe_result_is_bound_to_the_current_request_generation();
    condition_sources_do_not_forge_untracked_conditions();
    weapon_drawn_policy_matches_the_engine_states();
    resource_query_admission_is_bounded();
    std::cout << "native query probe: 7 constraint cases passed\n";
}
