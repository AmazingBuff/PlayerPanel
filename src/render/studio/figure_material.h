#pragma once

#include "RE/B/BSShaderProperty.h"
#include <span>

PLUGIN_NAMESPACE_BEGIN

// Keep the copy's scene-specific flags (menu, shadows, fade, etc.). Only mirror
// material switches for compatible lighting properties with matching vertex layouts.
[[nodiscard]] constexpr auto figure_material_flags(std::uint64_t source, std::uint64_t copy)
{
    using Flag = RE::BSShaderProperty::EShaderPropertyFlag;
    constexpr REX::EnumSet<Flag, std::uint64_t> mask{
        Flag::kVertexAlpha, Flag::kVertexColors, Flag::kTwoSided, Flag::kPremultAlpha,
        Flag::kSpecular, Flag::kAnisotropicLighting, Flag::kSoftLighting, Flag::kRimLighting,
        Flag::kBackLighting, Flag::kModelSpaceNormals };
    return static_cast<Flag>((copy & ~mask.underlying()) | (source & mask.underlying()));
}

void align_figure_materials(std::span<RE::NiAVObject* const> source,
    std::span<RE::NiAVObject* const> copy, std::uint32_t capture);

PLUGIN_NAMESPACE_END
