#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/candidate_equip_prime_policy.h"
#include "animation/behavior_graph/domain_sync_policy.h"
#include "animation/behavior_graph/unequip_settle_policy.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

#ifdef NDEBUG
#error This test requires assertions.
#endif

namespace
{
    using test_plugin::animation::behavior_graph::Domain_Sync_Dispatch_Event_Names;
    using test_plugin::animation::behavior_graph::Domain_Sync_Event_Budget;
    using test_plugin::animation::behavior_graph::Domain_Sync_Variable_Count;
    using test_plugin::animation::behavior_graph::Domain_Sync_Variable_Names;
    using test_plugin::animation::behavior_graph::DomainSyncDirection;
    using test_plugin::animation::behavior_graph::domain_sync_signature;
    using test_plugin::animation::behavior_graph::domain_sync_clip_family;
    using test_plugin::animation::behavior_graph::Domain_Sync_Drawn;
    using test_plugin::animation::behavior_graph::Domain_Sync_Magic;
    using test_plugin::animation::behavior_graph::Domain_Sync_Sheathed;
    using test_plugin::animation::behavior_graph::domain_sync_direction;
    using test_plugin::animation::behavior_graph::domain_sync_dispatch_index;

    void sync_set_matches_the_preregistered_contract()
    {
        assert(Domain_Sync_Variable_Count == 10);
        assert(Domain_Sync_Variable_Names[0] == "iState");
        assert(Domain_Sync_Variable_Names[7] == "bIsInMT");
        assert(Domain_Sync_Variable_Names[9] == "iLeftHandType");
        assert(Domain_Sync_Event_Budget == 32);
        // v3 domain codes: currentDefaultState separates all four domains.
        assert(Domain_Sync_Sheathed == 0);
        assert(Domain_Sync_Drawn == 1);
        assert(Domain_Sync_Magic == 2);
    }

    void signature_is_order_sensitive_and_stable()
    {
        std::array<std::uint32_t, Domain_Sync_Variable_Count> draw{};
        draw[0] = 9; // iState
        draw[3] = 9; // iLeftHandEquipped
        std::array<std::uint32_t, Domain_Sync_Variable_Count> sheath = draw;
        sheath[0] = 0;
        sheath[7] = 1; // bIsInMT
        assert(domain_sync_signature(draw) == domain_sync_signature(draw));
        assert(domain_sync_signature(draw) != domain_sync_signature(sheath));
        std::array<std::uint32_t, Domain_Sync_Variable_Count> swapped = draw;
        swapped[0] = 0;
        swapped[7] = 1;
        swapped[7] = draw[7];
        swapped[0] = draw[0];
        assert(domain_sync_signature(swapped) == domain_sync_signature(draw));
    }

    void clip_family_normalization_matches_recorded_evidence()
    {
        // run1/run2: source MT_Idle.HKX vs candidate MT_Idle — same family.
        assert(domain_sync_clip_family("MT_Idle.HKX") == domain_sync_clip_family("MT_Idle"));
        // SCAR dummy ordinals differed on every recorded snapshot.
        assert(domain_sync_clip_family("SCAR_1HM_Ready_Dummy0") ==
            domain_sync_clip_family("SCAR_1HM_Ready_Dummy1"));
        // Non-dummy names and mid-name matches stay untouched.
        assert(domain_sync_clip_family("1HM_Idle") == "1HM_Idle");
        assert(domain_sync_clip_family("Dummy_Backup") == "Dummy_Backup");
        assert(domain_sync_clip_family("SCAR_1HM_Ready_DummyX") == "SCAR_1HM_Ready_DummyX");
        // Outer whitespace only.
        assert(domain_sync_clip_family(" MT_Idle.HKX\t") == "MT_Idle");
    }

    void direction_rule_matches_the_v3_contract()
    {
        // Evidenced pairs (contract §2.2).
        assert(domain_sync_direction(0, Domain_Sync_Drawn) == DomainSyncDirection::e_draw);
        assert(domain_sync_direction(Domain_Sync_Drawn, Domain_Sync_Magic) == DomainSyncDirection::e_magic_ready);
        assert(domain_sync_direction(Domain_Sync_Magic, Domain_Sync_Drawn) == DomainSyncDirection::e_weapon_swap);
        // The sheath row covers both 1->0 and the new 2->0 hypothesis.
        assert(domain_sync_direction(Domain_Sync_Drawn, Domain_Sync_Sheathed) == DomainSyncDirection::e_sheath);
        assert(domain_sync_direction(Domain_Sync_Magic, Domain_Sync_Sheathed) == DomainSyncDirection::e_sheath);
        // Equal domains, transient source (11), and unevidenced pairs prime only.
        assert(domain_sync_direction(0, 0) == DomainSyncDirection::e_none);
        assert(domain_sync_direction(Domain_Sync_Drawn, Domain_Sync_Drawn) == DomainSyncDirection::e_none);
        assert(domain_sync_direction(Domain_Sync_Magic, Domain_Sync_Magic) == DomainSyncDirection::e_none);
        assert(domain_sync_direction(Domain_Sync_Drawn, 11) == DomainSyncDirection::e_none);
        assert(domain_sync_direction(Domain_Sync_Magic, 11) == DomainSyncDirection::e_none);
        assert(domain_sync_direction(Domain_Sync_Sheathed, Domain_Sync_Magic) == DomainSyncDirection::e_none);
        assert(domain_sync_direction(Domain_Sync_Sheathed, 11) == DomainSyncDirection::e_none);
        // Dispatch table: four events, direction mapping.
        assert(domain_sync_dispatch_index(DomainSyncDirection::e_draw) == 0);
        assert(domain_sync_dispatch_index(DomainSyncDirection::e_sheath) == 1);
        assert(domain_sync_dispatch_index(DomainSyncDirection::e_magic_ready) == 2);
        assert(domain_sync_dispatch_index(DomainSyncDirection::e_weapon_swap) == 3);
        assert(domain_sync_dispatch_index(DomainSyncDirection::e_none) == 4);
        assert(Domain_Sync_Dispatch_Event_Names[0] == "WeapEquip");
        assert(Domain_Sync_Dispatch_Event_Names[1] == "Unequip");
        assert(Domain_Sync_Dispatch_Event_Names[2] == "MagicForceEquipRight");
        assert(Domain_Sync_Dispatch_Event_Names[3] == "WeapOutRightReplaceForceEquip");
    }
}

using test_plugin::animation::behavior_graph::Candidate_Equip_Prime_Writes;
using test_plugin::animation::behavior_graph::Candidate_Equip_Prime_Branch_Writes;

namespace
{
    void exact_source_sequence()
    {
        assert(Candidate_Equip_Prime_Writes.size() == 3);
        assert(Candidate_Equip_Prime_Writes[0].name == "iMagicEquipped");
        assert(Candidate_Equip_Prime_Writes[0].value == 1);
        assert(Candidate_Equip_Prime_Writes[1].name == "iRightHandEquipped");
        assert(Candidate_Equip_Prime_Writes[1].value == 1);
        assert(Candidate_Equip_Prime_Writes[2].name == "iLeftHandEquipped");
        assert(Candidate_Equip_Prime_Writes[2].value == 9);
    }

    void names_are_unique()
    {
        for (std::size_t i = 0; i < Candidate_Equip_Prime_Writes.size(); ++i)
            for (std::size_t j = i + 1; j < Candidate_Equip_Prime_Writes.size(); ++j)
                assert(Candidate_Equip_Prime_Writes[i].name != Candidate_Equip_Prime_Writes[j].name);
        for (std::size_t i = 0; i < Candidate_Equip_Prime_Branch_Writes.size(); ++i)
            for (std::size_t j = i + 1; j < Candidate_Equip_Prime_Branch_Writes.size(); ++j)
                assert(Candidate_Equip_Prime_Branch_Writes[i].name != Candidate_Equip_Prime_Branch_Writes[j].name);
        for (auto const& base : Candidate_Equip_Prime_Writes)
            for (auto const& branch : Candidate_Equip_Prime_Branch_Writes)
                assert(base.name != branch.name);
    }

    void values_are_the_observed_post_equip_state()
    {
        for (auto const& write : Candidate_Equip_Prime_Writes)
            assert(write.value > 0);
    }

    void branch_values_are_the_source_window_open_values()
    {
        assert(Candidate_Equip_Prime_Branch_Writes.size() == 2);
        assert(Candidate_Equip_Prime_Branch_Writes[0].name == "iRightHandType");
        assert(Candidate_Equip_Prime_Branch_Writes[0].value == 1);
        assert(Candidate_Equip_Prime_Branch_Writes[1].name == "iLeftHandType");
        assert(Candidate_Equip_Prime_Branch_Writes[1].value == 9);
    }
}

using test_plugin::animation::behavior_graph::UnequipSettleGate;
using test_plugin::animation::behavior_graph::UnequipSettleVerdict;

namespace
{
    // v52: the candidate idled at default=10 (its authored initial) until WeapEquip moved it to 1
    // at step 49 with the node stack settling at 97.
    void settled_tail_opens_the_injection()
    {
        UnequipSettleGate gate;
        for (std::uint32_t step = 0; step < 49; ++step)
            gate.observe(step, 10, 97);
        assert(!gate.reached_target());
        assert(gate.verdict() == UnequipSettleVerdict::e_no_settle);
        for (std::uint32_t step = 49; step <= 120; ++step)
            gate.observe(step, 1, 97);
        assert(gate.reached_target());
        assert(gate.target_step() == 49);
        assert(gate.settled_step() == 51);
        assert(gate.baseline_nodes() == 97);
        assert(gate.last_default() == 1);
        assert(gate.verdict() == UnequipSettleVerdict::e_settled);
    }

    void disturbance_restarts_the_stability_run()
    {
        UnequipSettleGate gate;
        // Nodes still moving after the state reached the target: no run of three equal samples.
        for (std::uint32_t step = 0; step < 10; ++step)
            gate.observe(step, 1, 90 + static_cast<std::int32_t>(step % 3));
        assert(gate.reached_target());
        assert(gate.verdict() == UnequipSettleVerdict::e_no_settle);
        for (std::uint32_t step = 10; step <= 20; ++step)
            gate.observe(step, 1, 97);
        assert(gate.settled_step() == 12);
        assert(gate.verdict() == UnequipSettleVerdict::e_settled);
        // A node change re-opens the run and the baseline follows the newest triple.
        gate.observe(21, 1, 96);
        gate.observe(22, 1, 96);
        gate.observe(23, 1, 96);
        assert(gate.settled_step() == 23);
        assert(gate.baseline_nodes() == 96);
        assert(gate.verdict() == UnequipSettleVerdict::e_settled);
    }

    void no_settle_when_the_target_never_holds()
    {
        UnequipSettleGate gate;
        // Oscillating between the unarmed and equipped values never stabilizes on the target.
        for (std::uint32_t step = 0; step <= 40; ++step)
            gate.observe(step, step % 2 == 0 ? 0 : 1, 97);
        assert(gate.reached_target());
        assert(gate.verdict() == UnequipSettleVerdict::e_no_settle);

        // A window that stabilizes early and then drifts off the target is no-settle too: the
        // injection must not fire from a state that left the settled reading.
        UnequipSettleGate drifted;
        for (std::uint32_t step = 0; step <= 30; ++step)
            drifted.observe(step, 1, 97);
        assert(drifted.verdict() == UnequipSettleVerdict::e_settled);
        for (std::uint32_t step = 31; step <= 34; ++step)
            drifted.observe(step, 12, 60);
        assert(drifted.last_default() == 12);
        assert(drifted.verdict() == UnequipSettleVerdict::e_no_settle);
    }
}

int main()
{
    sync_set_matches_the_preregistered_contract();
    signature_is_order_sensitive_and_stable();
    clip_family_normalization_matches_recorded_evidence();
    direction_rule_matches_the_v3_contract();
    exact_source_sequence();
    names_are_unique();
    values_are_the_observed_post_equip_state();
    branch_values_are_the_source_window_open_values();
    settled_tail_opens_the_injection();
    disturbance_restarts_the_stability_run();
    no_settle_when_the_target_never_holds();
}
