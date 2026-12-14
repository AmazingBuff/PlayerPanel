//
// Native clip activation observation (2026-11-30). See clip_activate.h for the contract.
//
#include "animation/oar/clip_activate.h"

#include "animation/oar/base_animation_cache.h"
#include "animation/oar/selector_walk_policy.h"
#include "animation/settings.h"
#include "base/def.h"

#include "RE/B/BSSynchronizedClipGenerator.h"
#include "RE/H/hkaAnimationBinding.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbClipGenerator.h"
#include "RE/H/hkbContext.h"

#include <Windows.h>
#include <detours/detours.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <limits>
#include <mutex>
#include <string>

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
        constexpr std::size_t Update_Slot = 5;
        constexpr std::size_t Event_Slot = 6;
        constexpr std::size_t Deactivate_Slot = 7;
        constexpr std::size_t Children_Slot = 9;
        constexpr std::size_t Update_Sync_Slot = 0x19;
        constexpr std::size_t Activation_Cap = 256;
        constexpr std::size_t Clip_Name_Bytes = 256;
        constexpr std::array<std::uint8_t, 15> Native_Activate_Entry{
            0x48, 0x8B, 0xC4, 0x55, 0x48, 0x8D, 0x68, 0xC8, 0x48, 0x81, 0xEC, 0x30, 0x01, 0x00, 0x00
        };
        constexpr std::array<std::uint8_t, 15> Native_Sync_Output_Entry{
            0x33, 0xC0, 0x49, 0xC7, 0x40, 0x48, 0x00, 0x00, 0x80, 0x3F, 0x49, 0x89, 0x40, 0x40, 0xC3
        };
        constexpr std::array<std::uint8_t, 3> Native_No_Event{ 0xC2, 0x00, 0x00 };
        constexpr std::array<std::uint8_t, 27> Native_Sync_Children_Entry{
            0x48, 0x89, 0x5C, 0x24, 0x10, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79, 0x42,
            0x02, 0x49, 0x8B, 0xD8, 0x48, 0x8B, 0xF1, 0x74, 0x62, 0xF6, 0xC2, 0x01, 0x75, 0x5D
        };
        constexpr std::array<std::uint8_t, 21> Native_Sync_Active_Children{
            0x49, 0x8B, 0x00, 0x48, 0x8B, 0x5C, 0x24, 0x38, 0xC7, 0x40, 0x08,
            0x00, 0x00, 0x00, 0x00, 0x48, 0x83, 0xC4, 0x20, 0x5E, 0xC3
        };

        using Activate_t = void (*)(RE::hkbClipGenerator*, RE::hkbContext const&);
        using SynchronizedActivate_t = void (*)(RE::BSSynchronizedClipGenerator*, RE::hkbContext const&);
        using SynchronizedUpdate_t = void (*)(RE::BSSynchronizedClipGenerator*, RE::hkbContext const&, float);

        template <class Fn>
        struct HookSite
        {
            void** slot{};
            void* target{};
            Fn chain{};
            std::array<std::uint8_t, 5> installed_entry{};
        };

        HookSite<Activate_t> s_activate;
        HookSite<SynchronizedActivate_t> s_sync_activate;
        HookSite<SynchronizedUpdate_t> s_sync_update;
        HookSite<SynchronizedActivate_t> s_sync_deactivate;
        std::uintptr_t s_sync_vtable = 0;
        Activate_t s_native_activate = nullptr;
        thread_local ProjectionCapture* s_projection = nullptr;
        // v217: Activate is entered from more than one thread (the main thread, the behaviour
        // graph's job threads and the render thread), while the rings below are plain
        // std::vector. record() erases from the front when a ring is full, which moves every
        // remaining element and frees the old buffer; a concurrent push_back then double-frees
        // it. The 2026-12-13 run crashed with STATUS_HEAP_CORRUPTION (c0000374) inside
        // record's vector::erase -> string::operator= -> free the first time ClipActivateWatch
        // was left on through a world-side draw. Every read and write of the rings takes this
        // lock; record() runs after the native Activate returns, so holding it never nests a
        // detour.
        std::mutex s_ring_mutex;
        // Assigns Activation::sequence. Guarded by s_ring_mutex so two threads cannot record the
        // same number.
        std::uint64_t s_sequence = 0;
        std::vector<Activation> s_pending;
        std::size_t s_dropped = 0;
        // v191: a caller-selected graph gets its own ring. The process-wide s_pending is drained
        // by unrelated readers and evicts entries past Activation_Cap; the 2026-12-06 v190 run
        // counted foreign-activations=1589 against that cap, proving the watched graph's own
        // entries were being pushed out before the frame that would have read them.
        constexpr std::size_t Watched_Cap = 512;
        // v196: one flag instead of an identity set. See arm_recording() for why the identity
        // schemes were abandoned.
        std::atomic<bool> s_recording{ false };
        std::vector<Activation> s_watched;
        std::size_t s_watched_dropped = 0;

        // v192: how the owning graph was resolved, and what missed the watch. The v191 run proved
        // the filter works (foreign-activations=0) but captured almost nothing, which is what a
        // wrong identity looks like: everything is "foreign" because nothing matches.
        enum class Graph_Source : std::uint8_t
        {
            kUnresolved,      // neither field named a graph
            kContextField,    // hkbContext::behavior (+0x08) - what the old code used alone
            kCharacterField   // hkbCharacter::behaviorGraph (+0x58) - the fallback
        };
        struct MissedSample
        {
            std::uint32_t index;
            std::string name;
            RE::hkbBehaviorGraph* graph;
        };
        constexpr std::size_t Missed_Samples = 16;
        std::atomic<std::uint32_t> s_seen{ 0 };
        std::uint32_t s_without_fallback = 0;
        std::uint32_t s_via_character = 0;
        std::uint32_t s_unresolved = 0;
        std::vector<MissedSample> s_missed_names;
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

        template <std::size_t Size>
        bool matches_bytes(void const* address, std::array<std::uint8_t, Size> const& bytes)
        {
            return readable(address, bytes.size()) && std::memcmp(address, bytes.data(), bytes.size()) == 0;
        }

        bool sync_metadata_intact(std::uintptr_t vtable)
        {
            auto const* const slots = reinterpret_cast<void* const*>(vtable);
            if (!readable(slots, (Update_Sync_Slot + 1) * sizeof(void*))) return false;
            const auto* const children = static_cast<std::uint8_t const*>(slots[Children_Slot]);
            return reinterpret_cast<std::uintptr_t>(slots[Event_Slot]) == REL::ID(58411).address() &&
                matches_bytes(slots[Event_Slot], Native_No_Event) &&
                reinterpret_cast<std::uintptr_t>(children) == REL::ID(63054).address() &&
                matches_bytes(children, Native_Sync_Children_Entry) &&
                matches_bytes(children + 0x78, Native_Sync_Active_Children) &&
                reinterpret_cast<std::uintptr_t>(slots[Update_Sync_Slot]) == REL::ID(63057).address() &&
                matches_bytes(slots[Update_Sync_Slot], Native_Sync_Output_Entry);
        }

        template <class Fn>
        bool load_site(HookSite<Fn>& site, std::uintptr_t vtable, std::size_t index)
        {
            auto** const slot = reinterpret_cast<void**>(vtable) + index;
            if (!readable(slot, sizeof(*slot)) || !readable(*slot, 1)) return false;
            site.slot = slot;
            site.target = *slot;
            site.chain = reinterpret_cast<Fn>(*slot);
            return true;
        }

        template <class Fn>
        bool known_live_target(HookSite<Fn> const& site, std::uint64_t native_id)
        {
            if (DetourCodeFromPointer(site.target, nullptr) != site.target) return false;
            if (reinterpret_cast<std::uintptr_t>(site.target) == REL::ID(native_id).address()) return true;
            HMODULE owner = nullptr;
            HMODULE const oar = GetModuleHandleW(L"OpenAnimationReplacer.dll");
            return oar && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(site.target), &owner) && owner == oar;
        }

        template <class Fn>
        LONG attach(HookSite<Fn>& site, Fn thunk)
        {
            return DetourAttach(reinterpret_cast<PVOID*>(&site.chain), reinterpret_cast<PVOID>(thunk));
        }

        template <class Fn>
        LONG detach(HookSite<Fn>& site, Fn thunk)
        {
            return DetourDetach(reinterpret_cast<PVOID*>(&site.chain), reinterpret_cast<PVOID>(thunk));
        }

        template <class Fn>
        void record_patch(HookSite<Fn>& site)
        {
            std::memcpy(site.installed_entry.data(), site.target, site.installed_entry.size());
        }

        template <class Fn>
        bool live(HookSite<Fn> const& site)
        {
            return *site.slot == site.target && matches_bytes(site.target, site.installed_entry);
        }

        ProjectionCapture* projection_for(RE::hkbContext const& context) noexcept
        {
            if (s_projection && context.character && context.character == s_projection->character &&
                context.character->behaviorGraph.get() == s_projection->root)
                return s_projection;
            return nullptr;
        }

        void reject(ProjectionCapture& capture, std::string_view failure) noexcept
        {
            if (capture.failure.empty()) capture.failure = failure;
        }

        void record(RE::hkbClipGenerator* clip, RE::hkbContext const& context)
        {
            if (!clip) return;

            // v192: resolve the owning graph through the fallback chain, and count which link
            // answered. The v190/v191 runs watched for the world graph and captured nothing
            // except one unequip clip, while every CONTEXT TABLE sample printed ctx-behavior=0x0:
            // hkbContext::behavior is null on this path, so every world-side activation was
            // compared null != world_graph and dropped by the per-graph filter. The character's
            // own behaviorGraph (hkbCharacter +0x58) is the same table 0xAE5080 reads, so it is
            // the correct authority when the context field is empty.
            const RE::hkbBehaviorGraph* behavior = context.behavior;
            const RE::hkbCharacter* const character = context.character;
            if (!behavior && character) behavior = character->behaviorGraph.get();
            Graph_Source const source = context.behavior ? Graph_Source::kContextField :
                behavior ? Graph_Source::kCharacterField : Graph_Source::kUnresolved;

            (void)s_seen.fetch_add(1, std::memory_order_relaxed);
            if (source == Graph_Source::kContextField) ++s_without_fallback;
            else if (source == Graph_Source::kCharacterField) ++s_via_character;
            else ++s_unresolved;

            const std::string name = clip_name(*clip);

            // v196: arm_recording() decides whether anything is copied, and when it is, everything
            // is. Three pointer-identity schemes failed in a row because the identity is only
            // revealed together with the event: a filter armed before the activation cannot know
            // the address the activation will report. The window is short and the volume is low
            // (v195 measured 26 Activate calls across six seconds against a 512-entry cap), so the
            // reader gets the full list and picks by clip name.
            if (!s_recording.load(std::memory_order_acquire))
            {
                // Still keep the shared ring current: latest_for() and the ordinary preview depend
                // on it regardless of any probe window.
                std::scoped_lock const guard(s_ring_mutex);
                if (s_pending.size() == Activation_Cap)
                {
                    s_pending.erase(s_pending.begin());
                    ++s_dropped;
                }
                s_pending.push_back({ clip, const_cast<RE::hkbBehaviorGraph*>(behavior), name, ++s_sequence });
                return;
            }
            std::scoped_lock const guard(s_ring_mutex);
            const std::uint64_t sequence = ++s_sequence;
            if (s_watched.size() == Watched_Cap)
            {
                s_watched.erase(s_watched.begin());
                ++s_watched_dropped;
            }
            s_watched.push_back({ clip, const_cast<RE::hkbBehaviorGraph*>(behavior), name, sequence });
            if (s_pending.size() == Activation_Cap)
            {
                s_pending.erase(s_pending.begin());
                ++s_dropped;
            }
            s_pending.push_back({ clip, const_cast<RE::hkbBehaviorGraph*>(behavior), std::move(name), sequence });
        }

        void activate_thunk(RE::hkbClipGenerator* clip, RE::hkbContext const& context)
        {
            if (ProjectionCapture* const capture = projection_for(context))
            {
                const bool unloaded_placeholder = clip->animationBindingIndex >= 0x8000;
                if (clip->userData != 0 || unloaded_placeholder)
                    reject(*capture, "unsupported-ordinary-clip");
                PlaybackSample* const after = capture->failure.empty() ? capture->observe(capture->state, *clip, context) : nullptr;

                // AE Activate skips Queue for nonzero userData. An invalid binding needs
                // the native placeholder control. Zero disables subsequent Load and Unload.
                clip->userData = unloaded_placeholder ? 8 : 0xC;
                Activate_t const native = reinterpret_cast<void*>(s_native_activate) == s_activate.target
                    ? s_activate.chain : s_native_activate;
                native(clip, context);
                clip->userData = 0;
                if (after && capture->failure.empty()) *after = read_playback(*clip);
                return;
            }

            // Call the original first: OAR's own detour on this slot decides the replacement
            // inside its call, so the name is only final once the chain returns.
            s_activate.chain(clip, context);
            if (animation::clip_activate_watch()) record(clip, context);
        }

        void sync_activate_thunk(RE::BSSynchronizedClipGenerator* clip, RE::hkbContext const& context)
        {
            if (ProjectionCapture* const capture = projection_for(context))
                reject(*capture, "synchronized-clip");
            else
                s_sync_activate.chain(clip, context);
        }

        void sync_update_thunk(RE::BSSynchronizedClipGenerator* clip, RE::hkbContext const& context, float timestep)
        {
            if (!projection_for(context)) s_sync_update.chain(clip, context, timestep);
        }

        void sync_deactivate_thunk(RE::BSSynchronizedClipGenerator* clip, RE::hkbContext const& context)
        {
            if (!projection_for(context)) s_sync_deactivate.chain(clip, context);
        }
    }

    PlaybackSample read_playback(RE::hkbClipGenerator const& clip) noexcept
    {
        PlaybackSample sample{};
        sample.start = clip.startTime;
        sample.local = clip.localTime;
        sample.speed = clip.playbackSpeed;
        sample.enforced = clip.enforcedDuration;
        sample.crop_start = clip.cropStartAmountLocalTime;
        sample.crop_end = clip.cropEndAmountLocalTime;
        sample.binding_index = clip.animationBindingIndex;
        sample.mode = static_cast<std::uint8_t>(clip.mode.get());
        sample.flags = clip.flags;
        sample.at_end = clip.atEnd;
        sample.ping_pong_backward = clip.pingPongBackward;
        sample.ignore_start = clip.ignoreStartTime;

        if (RE::hkbClipTriggerArray const* const array = clip.triggers.get())
        {
            sample.trigger_count = -1;
            if (readable(array, sizeof(*array)))
            {
                auto const& triggers = array->triggers;
                if (triggers.size() >= 0 && triggers.size() <= triggers.capacity())
                {
                    sample.trigger_count = triggers.size();
                    std::size_t const count = std::min(static_cast<std::size_t>(triggers.size()), sample.triggers.size());
                    if (count && readable(triggers.data(), count * sizeof(RE::hkClipTrigger)))
                    {
                        for (RE::hkClipTrigger const& trigger : std::span{ triggers.data(), count })
                            sample.triggers[sample.copied++] = { static_cast<std::uint32_t>(trigger.event.id),
                                trigger.localTime, trigger.relativeToEndOfClip, trigger.acyclic, trigger.isAnnotation };
                    }
                }
            }
        }

        RE::hkaDefaultAnimationControl const* const control = clip.animationControl.get();
        if (!control) return sample;
        sample.control = "unverified";
        if (!readable(control, sizeof(*control)) ||
            *reinterpret_cast<std::uintptr_t const*>(control) != RE::VTABLE_hkaDefaultAnimationControl[0].address())
            return sample;
        sample.control_local = control->localTime;
        sample.control_speed = control->playbackSpeed;
        sample.control = "unbound";
        RE::hkaAnimationBinding const* const binding = control->binding;
        if (!binding) return sample;
        sample.control = "binding-unavailable";
        if (!readable(binding, sizeof(*binding))) return sample;
        RE::hkaAnimation const* const animation = binding->animation.get();
        if (!animation || !readable(animation, sizeof(*animation))) return sample;
        sample.duration = animation->duration;
        sample.control = "bound";
        return sample;
    }

    ProjectionScope::ProjectionScope(ProjectionCapture& capture) noexcept : m_previous(s_projection)
    {
        s_projection = &capture;
    }

    ProjectionScope::~ProjectionScope() { s_projection = m_previous; }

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

    bool install(std::string* error, bool projection)
    {
        if (s_installed)
        {
            if (!projection || !projection_route().empty()) return true;
            if (error) *error = "installed clip chain is unavailable for projection";
            return false;
        }
        if (!load_site(s_activate, RE::VTABLE_hkbClipGenerator[0].address(), Activate_Slot))
        {
            if (error) *error = "hkbClipGenerator vtable slot 04 is unavailable";
            return false;
        }

        Activate_t native_activate = nullptr;
        if (projection)
        {
            native_activate = reinterpret_cast<Activate_t>(REL::ID(59252).address());
            const std::uintptr_t sync_vtable = RE::VTABLE_BSSynchronizedClipGenerator[0].address();
            if (!matches_bytes(reinterpret_cast<void const*>(native_activate), Native_Activate_Entry) ||
                !known_live_target(s_activate, 59252) ||
                !load_site(s_sync_activate, sync_vtable, Activate_Slot) || !known_live_target(s_sync_activate, 63048) ||
                !load_site(s_sync_update, sync_vtable, Update_Slot) || !known_live_target(s_sync_update, 63050) ||
                !load_site(s_sync_deactivate, sync_vtable, Deactivate_Slot) || !known_live_target(s_sync_deactivate, 63049) ||
                !sync_metadata_intact(sync_vtable))
            {
                if (error) *error = "private clip route or synchronized guard is unavailable";
                return false;
            }
            s_sync_vtable = sync_vtable;
        }

        LONG result = DetourTransactionBegin();
        if (result == NO_ERROR) result = DetourUpdateThread(GetCurrentThread());
        if (result == NO_ERROR) result = attach(s_activate, &activate_thunk);
        if (projection && result == NO_ERROR) result = attach(s_sync_activate, &sync_activate_thunk);
        if (projection && result == NO_ERROR) result = attach(s_sync_update, &sync_update_thunk);
        if (projection && result == NO_ERROR) result = attach(s_sync_deactivate, &sync_deactivate_thunk);
        if (result != NO_ERROR)
        {
            DetourTransactionAbort();
            if (error) *error = "clip activate hook transaction failed (" + std::to_string(result) + ")";
            return false;
        }
        result = DetourTransactionCommit();
        if (result != NO_ERROR)
        {
            if (error) *error = "clip activate hook commit failed (" + std::to_string(result) + ")";
            return false;
        }
        if (projection)
        {
            record_patch(s_activate);
            record_patch(s_sync_activate);
            record_patch(s_sync_update);
            record_patch(s_sync_deactivate);
            s_native_activate = native_activate;
        }
        s_installed = true;
        return true;
    }

    void remove()
    {
        if (!s_installed) return;
        LONG result = DetourTransactionBegin();
        if (result != NO_ERROR) return;
        result = DetourUpdateThread(GetCurrentThread());
        if (result == NO_ERROR) result = detach(s_activate, &activate_thunk);
        if (s_native_activate && result == NO_ERROR) result = detach(s_sync_activate, &sync_activate_thunk);
        if (s_native_activate && result == NO_ERROR) result = detach(s_sync_update, &sync_update_thunk);
        if (s_native_activate && result == NO_ERROR) result = detach(s_sync_deactivate, &sync_deactivate_thunk);
        if (result != NO_ERROR)
        {
            DetourTransactionAbort();
            return;
        }
        if (DetourTransactionCommit() != NO_ERROR) return;
        s_installed = false;
        s_native_activate = nullptr;
        {
            std::scoped_lock const guard(s_ring_mutex);
            s_pending.clear();
            s_dropped = 0;
            s_recording.store(false, std::memory_order_release);
            s_watched.clear();
            s_watched_dropped = 0;
        }
    }

    void arm_recording()
    {
        // A window just opened: start with an empty ring so its rows belong to this window alone.
        {
            std::scoped_lock const guard(s_ring_mutex);
            s_watched.clear();
            s_watched_dropped = 0;
        }
        reset_watch_diagnostics();
        s_recording.store(true, std::memory_order_release);
    }

    void disarm_recording()
    {
        s_recording.store(false, std::memory_order_release);
    }

    bool recording_armed()
    {
        return s_recording.load(std::memory_order_acquire);
    }


    std::vector<Activation> drain_watched()
    {
        std::scoped_lock const guard(s_ring_mutex);
        return s_watched;
    }

    std::size_t watched_dropped()
    {
        std::scoped_lock const guard(s_ring_mutex);
        return s_watched_dropped;
    }

    WatchDiagnostics watch_diagnostics()
    {
        WatchDiagnostics out;
        out.seen = s_seen.load(std::memory_order_relaxed);
        out.without_fallback = s_without_fallback;
        out.via_character = s_via_character;
        out.unresolved = s_unresolved;
        out.missed_count = s_missed_names.size();
        for (std::size_t i = 0; i < s_missed_names.size() && i < out.missed.size(); ++i)
        {
            out.missed[i].index = s_missed_names[i].index;
            out.missed[i].graph = s_missed_names[i].graph;
            std::size_t const copied = std::min(s_missed_names[i].name.size(), sizeof(out.missed[i].name) - 1);
            std::memcpy(out.missed[i].name, s_missed_names[i].name.data(), copied);
            out.missed[i].name[copied] = '\0';
        }
        return out;
    }

    void reset_watch_diagnostics()
    {
        s_seen.store(0, std::memory_order_relaxed);
        s_without_fallback = 0;
        s_via_character = 0;
        s_unresolved = 0;
        s_missed_names.clear();
    }

    bool installed() { return s_installed; }

    std::string_view projection_route()
    {
        if (!s_native_activate || !live(s_activate) || !live(s_sync_activate) || !live(s_sync_update) ||
            !live(s_sync_deactivate) || !sync_metadata_intact(s_sync_vtable))
            return {};
        void const* const native = reinterpret_cast<void const*>(s_native_activate);
        if (native == s_activate.target) return "native-trampoline";
        return matches_bytes(native, Native_Activate_Entry) ? "native-bypasses-oar" : std::string_view{};
    }

    std::vector<Activation> drain()
    {
        // A copy, not a take: latest_for() answers later queries from the same ring, so
        // clearing here would silently disarm the comparison for the rest of the session.
        std::scoped_lock const guard(s_ring_mutex);
        return s_pending;
    }

    std::size_t dropped()
    {
        std::scoped_lock const guard(s_ring_mutex);
        return s_dropped;
    }

    std::optional<Activation> latest_for(RE::hkbBehaviorGraph const* graph)
    {
        if (!graph) return std::nullopt;
        std::scoped_lock const guard(s_ring_mutex);
        // Newest first: the ring stores oldest-first, so walk it backwards.
        for (auto entry = s_pending.rbegin(); entry != s_pending.rend(); ++entry)
            if (entry->graph == graph && !entry->name.empty()) return *entry;
        return std::nullopt;
    }

    std::optional<Activation> latest_for(RE::hkbBehaviorGraph const* graph,
        std::string_view filename_contains, bool exclude_contains)
    {
        if (!graph || filename_contains.empty()) return std::nullopt;
        std::scoped_lock const guard(s_ring_mutex);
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
