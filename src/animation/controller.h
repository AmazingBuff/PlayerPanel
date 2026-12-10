//
// Created by AmazingBuff on 2026/10/19.
//
#pragma once
#include "animation/action.h"
#include <array>
#include <cstddef>
#include <memory>
namespace RE { class Actor; class NiAVObject; }
PLUGIN_NAMESPACE_BEGIN
namespace dac { class Session; }
PLUGIN_NAMESPACE_END
PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    struct SourceObservation
    {
        bool left_primary = false;
        bool left_torch = false;
        animation::WeaponForm form = animation::WeaponForm::kNone;
        std::array<std::uint32_t, 2> hands{};
        std::uint64_t request_generation = 0;
        std::uint64_t source_graph_generation = 0;
        std::string reason;
    };
    class AnimationController
    {
    public:
        AnimationController();
        ~AnimationController();
        static void prepare_base_indices(RE::Actor& source);
        // The ledger phase names the boundary: "panel-close" from the scene-graph session,
        // "lifetime-replace" when a new source lifetime forced the rebuild.
        void reset(char const* a_ledger_phase = "controller-reset");
        void request(RE::Actor& source, SourceObservation const& observation, dac::Session& session);
        void retarget(RE::NiAVObject& root);
        void poll();
        std::size_t advance(RE::NiAVObject& root);
        // Writes the standing idle's first frame over the copy without advancing any clock.
        // The placement calibration measures this pose, so the frozen root is the MT_Idle
        // standard rather than whichever action happens to be displayed at capture.
        bool apply_standing_pose(RE::NiAVObject& root);
        [[nodiscard]] bool has_animation_request() const;
        [[nodiscard]] bool ready() const;
        [[nodiscard]] std::uint64_t diagnostic_accepted_request() const;
        // Only the changing hand parks its mapped weapon at the sheath during a handoff.
        [[nodiscard]] bool weapon_sheathed(std::size_t hand) const;
        [[nodiscard]] std::array<std::uint32_t, 2> unequip_model_hands() const;
        [[nodiscard]] std::string name() const;
    private:
        class State;
        std::unique_ptr<State> m_state;
    };
}
PLUGIN_NAMESPACE_END
