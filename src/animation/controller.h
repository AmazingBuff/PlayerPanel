//
// Created by AmazingBuff on 2026/10/19.
//
#pragma once
#include <cstdint>
#include <array>
#include <cstddef>
#include <memory>
namespace RE { class Actor; class NiAVObject; }
PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    class AnimationController
    {
    public:
        AnimationController();
        ~AnimationController();
        void reset();
        void request(RE::Actor& source, std::uint64_t request_id);
        void retarget(RE::NiAVObject& root);
        void poll();
        std::size_t advance(RE::NiAVObject& root);
        // Writes the standing idle's first frame over the copy without advancing any clock.
        // Placement calibration measures this pose rather than the captured world pose.
        bool apply_standing_pose(RE::NiAVObject& root);
        [[nodiscard]] bool has_animation_request() const;
        [[nodiscard]] bool selection_matches(RE::Actor& source) const;
        [[nodiscard]] bool ready() const;
        [[nodiscard]] std::uint64_t diagnostic_accepted_request() const;
        [[nodiscard]] bool consume_handover_recentre();
    private:
        class State;
        std::unique_ptr<State> m_state;
    };
}
PLUGIN_NAMESPACE_END
