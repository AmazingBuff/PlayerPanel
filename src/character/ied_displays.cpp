//
// Created by AmazingBuff on 2026/12/11.
//
#include "character/ied_displays.h"

#include "base/def.h"
#include "RE/B/BSVisit.h"
#include <Windows.h>

PLUGIN_NAMESPACE_BEGIN

bool ied_display_provider_loaded() noexcept
{
    static const bool loaded = GetModuleHandleW(L"ImmersiveEquipmentDisplays.dll") != nullptr;
    return loaded;
}

bool is_ied_display_root(RE::NiAVObject const& object) noexcept
{
    const char* const parent = object.parent ? object.parent->name.c_str() : nullptr;
    const char* const name = object.name.c_str();
    return parent && name && is_ied_display_node(parent, name);
}

bool is_in_ied_display(RE::NiAVObject const& object) noexcept
{
    for (RE::NiAVObject const* node = &object; node; node = node->parent)
        if (is_ied_display_root(*node)) return true;
    return false;
}

bool ied_display_visible(RE::NiAVObject const& object, RE::NiAVObject const& root) noexcept
{
    for (RE::NiAVObject const* node = &object; node != &root; node = node->parent)
        if (!node || node->GetAppCulled()) return false;
    return true;
}

std::size_t ied_display_signature(RE::NiAVObject& root)
{
    std::size_t signature = 0;
    RE::BSVisit::TraverseScenegraphObjects(&root, [&](RE::NiAVObject* object)
    {
        if (!is_ied_display_root(*object) || !ied_display_visible(*object, root))
            return RE::BSVisit::BSVisitControl::kContinue;

        hash_combine_mul(signature, object, object->parent, object->parent->parent, std::string_view(object->name.c_str()));
        RE::BSVisit::TraverseScenegraphGeometries(object, [&](RE::BSGeometry* geometry)
        {
            if (ied_display_visible(*geometry, *object))
                hash_combine_mul(signature, geometry, geometry->parent);
            return RE::BSVisit::BSVisitControl::kContinue;
        });
        return RE::BSVisit::BSVisitControl::kContinue;
    });
    return signature;
}

PLUGIN_NAMESPACE_END
