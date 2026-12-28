#include "render/studio/figure_material.h"

#include "RE/B/BSGeometry.h"
#include "RE/B/BSLightingShaderMaterialFacegen.h"
#include "RE/B/BSLightingShaderMaterialFacegenTint.h"
#include "RE/B/BSLightingShaderMaterialHairTint.h"
#include "RE/B/BSLightingShaderProperty.h"
#include "RE/N/NiAlphaProperty.h"
#include <bit>

PLUGIN_NAMESPACE_BEGIN
namespace
{
    using Feature = RE::BSShaderMaterial::Feature;
    using Material = RE::BSLightingShaderMaterialBase;

    const Material* lighting_material(RE::BSShaderProperty* property)
    {
        if (!property || !netimmerse_cast<RE::BSLightingShaderProperty*>(property)) return nullptr;
        auto* material = property->material;
        return material && material->GetType() == RE::BSShaderMaterial::Type::kLighting ?
            static_cast<const Material*>(material) : nullptr;
    }

    // Compare texture references only within this capture. A different resource
    // identity is evidence to inspect, not proof that its contents differ.
    bool texture_difference(const Material& a, const Material& b, Feature feature)
    {
        if (a.diffuseTexture.get() != b.diffuseTexture.get() || a.normalTexture.get() != b.normalTexture.get() ||
            a.rimSoftLightingTexture.get() != b.rimSoftLightingTexture.get() ||
            a.specularBackLightingTexture.get() != b.specularBackLightingTexture.get()) return true;
        if (feature != Feature::kFaceGen) return false;
        const auto& first = static_cast<const RE::BSLightingShaderMaterialFacegen&>(a);
        const auto& second = static_cast<const RE::BSLightingShaderMaterialFacegen&>(b);
        return first.tintTexture.get() != second.tintTexture.get() ||
            first.detailTexture.get() != second.detailTexture.get() ||
            first.subsurfaceTexture.get() != second.subsurfaceTexture.get();
    }

    RE::NiColor tint(const Material& material, Feature feature)
    {
        if (feature == Feature::kFaceGenRGBTint)
            return static_cast<const RE::BSLightingShaderMaterialFacegenTint&>(material).tintColor;
        if (feature == Feature::kHairTint)
            return static_cast<const RE::BSLightingShaderMaterialHairTint&>(material).tintColor;
        return {};
    }
}

void align_figure_materials(std::span<RE::NiAVObject* const> source,
    std::span<RE::NiAVObject* const> copy, std::uint32_t capture)
{
    if (source.size() != copy.size()) return;
    std::size_t matched = 0, updated = 0, skipped = 0, alpha_updates = 0, differences = 0;
    std::size_t faces = 0, skin = 0, hair = 0;
    for (std::size_t i = 0; i < source.size(); ++i)
    {
        auto* original = source[i]->AsGeometry();
        auto* replica = copy[i]->AsGeometry();
        if (!original || !replica) continue;
        const auto& src = original->GetGeometryRuntimeData();
        auto& dst = replica->GetGeometryRuntimeData();
        auto* from = src.shaderProperty.get();
        auto* to = dst.shaderProperty.get();
        const auto* a = lighting_material(from);
        const auto* b = lighting_material(to);
        if (!a && !b) continue;
        if (!a || !b || from == to || a->GetFeature() != b->GetFeature() ||
            std::bit_cast<std::uint64_t>(src.vertexDesc) != std::bit_cast<std::uint64_t>(dst.vertexDesc))
        {
            ++skipped;
            continue;
        }
        ++matched;
        // Clone properties passed the scene isolation audit. Materials and textures
        // can still be pooled, so never write into them or adopt their pointers.
        const auto flags = figure_material_flags(from->flags.underlying(), to->flags.underlying());
        if (to->flags != flags && to->GetRefCount() == 1)
        {
            to->flags = flags;
            ++updated;
        }
        const auto* source_alpha = src.alphaProperty.get();
        auto* copy_alpha = dst.alphaProperty.get();
        if (source_alpha && copy_alpha && source_alpha != copy_alpha && copy_alpha->GetRefCount() == 1 &&
            (source_alpha->alphaFlags != copy_alpha->alphaFlags || source_alpha->alphaThreshold != copy_alpha->alphaThreshold))
        {
            copy_alpha->alphaFlags = source_alpha->alphaFlags;
            copy_alpha->alphaThreshold = source_alpha->alphaThreshold;
            ++alpha_updates;
        }
        const bool alpha_diff = bool(source_alpha) != bool(copy_alpha) ||
            (source_alpha && copy_alpha && (source_alpha->alphaFlags != copy_alpha->alphaFlags ||
                source_alpha->alphaThreshold != copy_alpha->alphaThreshold)) ||
            a->materialAlpha != b->materialAlpha || from->alpha != to->alpha;
        const auto feature = a->GetFeature();
        faces += feature == Feature::kFaceGen;
        skin += feature == Feature::kFaceGenRGBTint;
        hair += feature == Feature::kHairTint;
        const bool tint_diff = tint(*a, feature) != tint(*b, feature);
        const bool texture_diff = texture_difference(*a, *b, feature);
        const bool shading_diff = a->specularColor != b->specularColor ||
            a->specularColorScale != b->specularColorScale || a->specularPower != b->specularPower ||
            a->subSurfaceLightRolloff != b->subSurfaceLightRolloff || a->rimLightPower != b->rimLightPower;
        if (!alpha_diff && !tint_diff && !texture_diff && !shading_diff && to->flags == flags) continue;
        if (++differences <= 12)
            logger::info("FIGURE MATERIAL capture={} mesh='{}' feature={} alpha-diff={} tint-diff={} "
                "texture-ref-diff={} shading-diff={} flags-diff={}", capture, original->name.c_str() ? original->name.c_str() : "<unnamed>",
                static_cast<int>(feature), alpha_diff, tint_diff, texture_diff, shading_diff, to->flags != flags);
    }
    logger::info("FIGURE MATERIAL capture={} paired={} flags-updated={} alpha-updated={} "
        "unresolved={} incompatible={} facegen={} skin-tint={} hair-tint={}",
        capture, matched, updated, alpha_updates, differences, skipped, faces, skin, hair);
}
PLUGIN_NAMESPACE_END
