#pragma once

#include "animation/oar/base_cache.h"
#include "animation/oar/policy.h"
#include "animation/oar/selection.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace RE
{
    class Actor;
    class hkbCharacter;
    class hkbCharacterStringData;
}

PLUGIN_NAMESPACE_BEGIN
namespace oar
{
    struct AnimationSelection
    {
        bool found = false;
        bool replaced = false;
        std::uint16_t base_index = 0xFFFF;
        std::uint16_t index = 0xFFFF;
        std::string base_name;
        std::string name;
        std::string diagnostic;
        std::uint32_t evaluated = 0;
        std::uint32_t overrides = 0;
        std::uint64_t clip_key = 0;
        std::uint64_t replacement_key = 0;
        bool reevaluate_on_loop = true;
        bool interruptible = false;
        float interrupt_blend = 0.0f;
        float loop_blend = 0.0f;
        VariantPick variant;
        std::string binding_name;
        std::optional<VariantOptions> variants;
    };

    struct QueryRequest
    {
        std::uint32_t channel = 0;
        std::uint64_t diagnostic_request = 0;
    };

    class QuerySession
    {
    public:
        SelectionState conditions;

        void reset() { conditions.reset(); }

        static void invalidate_projects() { projects().invalidate(); }

        [[nodiscard]] static BaseAnimationCache& projects()
        {
            static BaseAnimationCache cache;
            return cache;
        }
    };

    [[nodiscard]] bool install_hooks();
    [[nodiscard]] bool hooks_ready();
    [[nodiscard]] bool query_supported();
    void invalidate();

    [[nodiscard]] std::optional<BaseAnimation> base_animation(RE::hkbCharacter& character,
        std::span<std::string_view const> candidates);
    [[nodiscard]] std::string animation_binding_name(RE::hkbCharacter& character, std::uint16_t index);
    [[nodiscard]] AnimationSelection query_animation(RE::TESObjectREFR& source, RE::hkbCharacter& character,
        std::span<std::string_view const> bases, PreviewState state, QuerySession& session,
        QueryRequest const& request = {});
}
PLUGIN_NAMESPACE_END
