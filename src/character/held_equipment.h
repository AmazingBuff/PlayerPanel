//
// Created by AmazingBuff on 2026/10/20.
//
#pragma once
#include <span>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "RE/N/NiSmartPointer.h"
#include "RE/N/NiTransform.h"
namespace RE { class Actor; class NiAVObject; class NiNode; }
PLUGIN_NAMESPACE_BEGIN
struct HeldCopyMount
{
    RE::NiAVObject* model = nullptr;
    std::uint32_t weapon = 0;
    std::size_t slot = 0;
    bool hidden = false;
    RE::NiPointer<RE::NiAVObject> scabbard;
};
struct HeldDiagnosticIds
{
    std::uint64_t request;
    std::uint64_t accepted_request;
    std::uint32_t capture;
};
void hold_copy_equipment(RE::Actor& source, std::span<RE::NiAVObject* const> originals,
    std::span<RE::NiAVObject* const> copies, std::vector<HeldCopyMount>* mounts = nullptr, HeldDiagnosticIds ids = {});
PLUGIN_NAMESPACE_END
