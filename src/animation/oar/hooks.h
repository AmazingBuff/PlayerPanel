#pragma once

#include "animation/oar/context.h"
#include "animation/oar/policy.h"
#include "animation/oar/query_policy.h"

namespace Conditions
{
    class ICondition;
}

namespace RE
{
    class Actor;
    class hkbCharacter;
    class hkbCharacterStringData;
}

PLUGIN_NAMESPACE_BEGIN
namespace oar
{
    struct EvaluationResult
    {
        bool matched = false;
        bool supported = false;
        std::uint32_t overrides = 0;
        std::string diagnostic;
    };

    bool install_hooks();
    void install_ied_placement();
    [[nodiscard]] bool hooks_ready();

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
        std::uint32_t rejected = 0;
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
    struct AnimationDescriptor
    {
        std::uint16_t index = 0xFFFF;
        std::string path;
        std::string binding_name;
        std::uint64_t replacement_key = 0;
        bool reevaluate_on_loop = true;
        bool interruptible = false;
        float interrupt_blend = 0.0f;
        float loop_blend = 0.0f;
        std::optional<VariantOptions> variants;
    };
    struct QueryRequest
    {
        std::uint32_t channel = 0;
        std::uint64_t diagnostic_request = 0;
    };
    [[nodiscard]] bool query_supported();
    [[nodiscard]] IedWeaponPlacements capture_ied_placements(RE::Actor& source,
        std::array<std::uint32_t, 2> const& hands);
    [[nodiscard]] RE::hkbCharacterStringData* character_strings(RE::hkbCharacter const& character);
    // Event-driven source snapshot: raw authored name, direct indexed binding and optional
    // official OAR current-replacement information. An empty API response is inconclusive.
    [[nodiscard]] std::string world_clip_report(RE::hkbCharacter& character);
    [[nodiscard]] bool prepare_base_animations(RE::hkbCharacter& character, std::string_view stage);
    [[nodiscard]] std::optional<BaseAnimation> base_animation(RE::hkbCharacter& character,
        std::span<std::string_view const> candidates);
    [[nodiscard]] std::string animation_binding_name(RE::hkbCharacter& character, std::uint16_t index);
    struct ClipReplacementInfo
    {
        std::string path;
        std::string project;
        std::string variant;
        std::string submod;
        std::string mod;
        bool api_available{ false };
        bool has_replacement{ false };
    };
    // Pure read-only wrapper over GetCurrentReplacementAnimationInfo. Never evaluates
    // conditions, never touches variant history, and never writes the graph.
    [[nodiscard]] ClipReplacementInfo current_clip_replacement(RE::hkbClipGenerator const* clip) noexcept;
    // Copy only the replacement fields consumed by the world reference probe into
    // caller-owned strings, reusing their capacity and skipping unused API strings.
    void current_clip_replacement_fields(RE::hkbClipGenerator const* clip, std::string& path,
        std::string& variant, std::string& mod) noexcept;
    [[nodiscard]] AnimationSelection query_animation(RE::TESObjectREFR& source, RE::hkbCharacter& character,
        std::span<std::string_view const> bases, PreviewState state, QuerySession& session,
        QueryRequest const& request = {});

    // Evaluates an audited condition tree. Selection/loading/playback are separate responsibilities.
    [[nodiscard]] EvaluationResult evaluate_condition(::Conditions::ICondition const& condition,
        RE::TESObjectREFR& source, RE::hkbClipGenerator& preview_clip, PreviewState const& state,
        void* parent_submod = nullptr);
}
PLUGIN_NAMESPACE_END
