//
// Native clip activation observation (2026-11-30). See clip_activate.h for the contract.
//
#include "animation/oar/clip_activate.h"

#include "animation/oar/base_animation_cache.h"
#include "animation/oar/selector_walk_policy.h"
#include "animation/settings.h"
#include "base/def.h"

#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbClipGenerator.h"
#include "RE/H/hkbContext.h"

#include <Windows.h>
#include <detours/detours.h>

#include <algorithm>
#include <cstring>

PLUGIN_NAMESPACE_BEGIN
namespace oar::clip_activate
{
    namespace
    {
        // Skyrim AE 1.6.1170 hkbClipGenerator vtable slot 04. The address library carries the
        // function as ID 59252 (RVA 0xACD750); the offline audit confirmed both resolve to the
        // same site (docs/diagnostics/g5-clip-clock-20261120). The slot is read from the live
        // vtable rather than assumed, so a runtime whose layout differs simply fails to install.
        constexpr std::size_t Activate_Slot = 4;
        constexpr std::size_t Activation_Cap = 256;
        constexpr std::size_t Clip_Name_Bytes = 256;

        using Activate_t = void (*)(RE::hkbClipGenerator*, RE::hkbContext const&);

        Activate_t s_original = nullptr;
        HMODULE s_owner = nullptr;
        std::vector<Activation> s_pending;
        std::size_t s_dropped = 0;
        bool s_installed = false;

        bool readable(void const* object, std::size_t size)
        {
            const std::uintptr_t start = reinterpret_cast<std::uintptr_t>(object);
            if (!start || start > std::numeric_limits<std::uintptr_t>::max() - size) return false;
            const std::uintptr_t end = start + size;
            std::uintptr_t cursor = start;
            while (cursor < end)
            {
                MEMORY_BASIC_INFORMATION info{};
                if (!VirtualQuery(reinterpret_cast<void const*>(cursor), &info, sizeof(info)) ||
                    info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0)
                    return false;
                cursor = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
            }
            return true;
        }

        void record(RE::hkbClipGenerator* clip, RE::hkbContext const& context)
        {
            if (!clip) return;
            if (s_pending.size() == Activation_Cap)
            {
                s_pending.erase(s_pending.begin());
                ++s_dropped;
            }
            s_pending.push_back({ clip, context_graph(&context), clip_name(*clip) });
        }

        void activate_thunk(RE::hkbClipGenerator* clip, RE::hkbContext const& context)
        {
            // Call the original first: OAR's own detour on this slot decides the replacement
            // inside its call, so the name is only final once the chain returns.
            Activate_t const original = s_original;
            if (original) original(clip, context);
            if (animation::clip_activate_watch()) record(clip, context);
        }
    }

    RE::hkbBehaviorGraph* context_graph(void const* context)
    {
        auto const* const typed = static_cast<RE::hkbContext const*>(context);
        return typed ? typed->behavior : nullptr;
    }

    std::string clip_name(RE::hkbClipGenerator const& clip)
    {
        char const* const text = clip.animationName.c_str();
        if (!text || !readable(text, Clip_Name_Bytes)) return {};
        char const* const end = static_cast<char const*>(std::memchr(text, '\0', Clip_Name_Bytes));
        if (!end || end == text) return {};
        return { text, end };
    }

    Match compare(std::string_view predicted, std::string_view activated)
    {
        const std::string predicted_key = predicted.empty() ? std::string{} : canonical_animation_path(predicted);
        const std::string activated_key = activated.empty() ? std::string{} : canonical_animation_path(activated);
        return walk_policy::compare_activation(predicted_key, activated_key);
    }

    bool install(std::string* error)
    {
        if (s_installed) return true;
        // The vtable lives in the game executable; a null entry or an unreadable slot means
        // this runtime does not expose the site, which is not an error worth failing startup.
        void** const vtable = []() -> void**
        {
            const std::uintptr_t address = RE::VTABLE_hkbClipGenerator[0].address();
            return readable(reinterpret_cast<void const*>(address), sizeof(void*) * (Activate_Slot + 1))
                ? reinterpret_cast<void**>(address) : nullptr;
        }();
        if (!vtable || !readable(vtable[Activate_Slot], 1))
        {
            if (error) *error = "hkbClipGenerator vtable slot 04 is unavailable";
            return false;
        }
        s_original = reinterpret_cast<Activate_t>(vtable[Activate_Slot]);
        if (!s_original)
        {
            if (error) *error = "hkbClipGenerator::Activate is null";
            return false;
        }

        LONG result = DetourTransactionBegin();
        if (result == NO_ERROR) result = DetourUpdateThread(GetCurrentThread());
        if (result == NO_ERROR)
            result = DetourAttach(reinterpret_cast<PVOID*>(&s_original), reinterpret_cast<PVOID>(&activate_thunk));
        if (result != NO_ERROR)
        {
            DetourTransactionAbort();
            s_original = nullptr;
            if (error) *error = "clip activate hook transaction failed (" + std::to_string(result) + ")";
            return false;
        }
        result = DetourTransactionCommit();
        if (result != NO_ERROR)
        {
            s_original = nullptr;
            if (error) *error = "clip activate hook commit failed (" + std::to_string(result) + ")";
            return false;
        }
        s_installed = true;
        return true;
    }

    void remove()
    {
        if (!s_installed) return;
        DetourTransactionBegin();
        DetourUpdateThread(GetCurrentThread());
        DetourDetach(reinterpret_cast<PVOID*>(&s_original), reinterpret_cast<PVOID>(&activate_thunk));
        DetourTransactionCommit();
        s_installed = false;
        s_original = nullptr;
        s_pending.clear();
        s_dropped = 0;
    }

    bool installed() { return s_installed; }

    std::vector<Activation> drain()
    {
        // A copy, not a take: latest_for() answers later queries from the same ring, so
        // clearing here would silently disarm the comparison for the rest of the session.
        return s_pending;
    }

    std::size_t dropped() { return s_dropped; }

    std::optional<Activation> latest_for(RE::hkbBehaviorGraph const* graph)
    {
        if (!graph) return std::nullopt;
        // Newest first: the ring stores oldest-first, so walk it backwards.
        for (auto entry = s_pending.rbegin(); entry != s_pending.rend(); ++entry)
            if (entry->graph == graph && !entry->name.empty()) return *entry;
        return std::nullopt;
    }

    std::optional<Activation> latest_for(RE::hkbBehaviorGraph const* graph,
        std::string_view filename_contains, bool exclude_contains)
    {
        if (!graph || filename_contains.empty()) return std::nullopt;
        for (auto entry = s_pending.rbegin(); entry != s_pending.rend(); ++entry)
        {
            if (entry->graph != graph || entry->name.empty()) continue;
            const std::string key = canonical_animation_path(entry->name);
            const std::size_t slash = key.find_last_of('\\');
            const std::string_view filename = std::string_view(key).substr(slash == std::string::npos ? 0 : slash + 1);
            // "unequip" contains "equip" as a substring, so the phase must be decided by the
            // word boundary: strip a leading "un" before matching. exclude_contains selects the
            // direction — true accepts only unequip-named clips, false only equip-named ones.
            std::string_view stem = filename;
            if (stem.ends_with(".hkx")) stem.remove_suffix(4);
            // Direction test: "unequip" contains "equip", so contains() alone confuses the
            // phases — but "equip" never contains "unequip". A stem carrying "unequip" is
            // therefore an unequip clip no matter where the word sits (Mac_Unequip), and
            // everything else matching "equip" is an equip clip.
            const bool is_unequip = stem.contains("unequip");
            const bool is_equip = !is_unequip && stem.contains(filename_contains);
            const bool accepted = is_unequip ? exclude_contains : is_equip && !exclude_contains;
            if (!accepted) continue;
            return *entry;
        }
        return std::nullopt;
    }
}
PLUGIN_NAMESPACE_END
