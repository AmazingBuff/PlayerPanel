//
// Native animation query stage 2: log-only probe (2026-12-19).
//
// Calls only the engine's event-name resolver 43645 (TESObjectREFR* source, int32_t* default
// object id, BSFixedString* out) and, for the opt-in stage-3A resource query, the engine's
// resource resolver 43625 (Actor*, project BSFixedString*, int32_t* default object id,
// BSResourceList* out). 43625 internally calls the audited pure-memory chain
// 32628 -> 32665 -> 32633 -> 32660 and writes 12-byte BSResource::ID records into a
// caller-owned container. Neither call dispatches, writes the player, advances a graph or
// replaces a manager. This file never calls 13106, 63468, 41557 (Process),
// NotifyAnimationGraph or any graph setter, and never touches the player's variable table
// or animation graph manager.
//
#include "animation/native_query_probe.h"

#include "animation/native_query_policy.h"
#include "base/util.h"
#include "animation/settings.h"

#include "RE/A/Actor.h"
#include "RE/B/BGSDefaultObjectManager.h"
#include "RE/B/BGSAction.h"
#include "RE/B/BSFixedString.h"
#include "RE/B/BShkbAnimationGraph.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbBehaviorGraphData.h"
#include "RE/H/hkbBehaviorGraphStringData.h"
#include "RE/H/hkbVariableValueSet.h"
#include "RE/M/MagicCaster.h"
#include "RE/S/SpellItem.h"
#include "RE/T/TESForm.h"
#include "RE/T/TESIdleForm.h"
#include "RE/T/TESObjectARMO.h"
#include "RE/T/TESObjectWEAP.h"

#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include <Windows.h>

#undef GetObject

#include <array>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace logger = SKSE::log;

PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    namespace
    {
        namespace nq = native_query;

        bool readable(void const* a_address, std::size_t a_size) noexcept
        {
            if (!a_address || a_size == 0)
                return false;
            const std::uintptr_t start = reinterpret_cast<std::uintptr_t>(a_address);
            if (start > (std::numeric_limits<std::uintptr_t>::max)() - a_size)
                return false;
            const std::uintptr_t end = start + a_size;
            std::uintptr_t cursor = start;
            while (cursor < end)
            {
                MEMORY_BASIC_INFORMATION info{};
                if (!VirtualQuery(reinterpret_cast<void const*>(cursor), &info, sizeof(info)) ||
                    info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0)
                    return false;
                const std::uintptr_t next = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
                if (next <= cursor)
                    return false;
                cursor = next < end ? next : end;
            }
            return true;
        }

        // 43645's inferred signature (stage-1 audit §4/§8.1): bool f(TESObjectREFR* source,
        // int32_t* defaultObjectId, BSFixedString* outEvent). It copies the event name into the
        // out string even when 37147 returns false; callers must trust only the bool and read
        // the out string after a true return.
        using ResolveDefaultObjectEvent = bool (*)(RE::TESObjectREFR*, std::int32_t*, RE::BSFixedString*);
        REL::Relocation<ResolveDefaultObjectEvent> const resolve_event{ REL::ID(43645) };

        // Stage-3A resource query (audited §8.1): 43625 reads the default object, resolves
        // the event through 43645, collects the real left/right graph hand types and calls
        // the pure-memory table query 32628 -> 32665 -> 32633 -> 32660. The project name
        // argument is the first-level hash key of 32665 (BSFixedString data pointer, interned
        // by the engine's FixedStrings table), so the caller passes the graph's own project
        // name. The out list is a container initialised by 68160 (count zero) whose data
        // pointer is released by 68175; its records are 12-byte BSResource::ID triples.
        using ResolveDefaultObjectResources = bool (*)(RE::Actor*, void*, std::int32_t*, void*);
        REL::Relocation<ResolveDefaultObjectResources> const resolve_resources{ REL::ID(43625) };
        using InitResourceList = void (*)(void*);
        REL::Relocation<InitResourceList> const init_resource_list{ REL::ID(68160) };
        using FreeResourceList = void (*)(void*);
        REL::Relocation<FreeResourceList> const free_resource_list{ REL::ID(68175) };

        struct ResourceIdRecord
        {
            std::uint32_t file;
            char ext[4];
            std::uint32_t dir;
        };
        static_assert(sizeof(ResourceIdRecord) == 0x0C);

        std::string_view form_name(RE::TESForm const* a_form) noexcept
        {
            if (!a_form)
                return {};
            const char* const name = a_form->GetName();
            return name ? std::string_view(name) : std::string_view{};
        }

        std::string_view form_editor_id(RE::TESForm const* a_form) noexcept
        {
            if (!a_form)
                return {};
            const char* const id = a_form->GetFormEditorID();
            return id ? std::string_view(id) : std::string_view{};
        }

        // Engine condition value domain (597/664), matching the OAR condition adapter's
        // equipped_type mapping: 0 empty, 1..9 WEAPON_TYPE, 10 shield, 11 torch, 12..16 spell
        // school, 17 scroll, 18 light, -1 unknown. Read-only classification of the equipped
        // form; the engine's own GetEquippedItemType condition is what 43645 evaluates.
        std::int8_t equipped_type(RE::TESForm const* a_form) noexcept
        {
            if (!a_form)
                return nq::EquippedType_Empty;
            if (const RE::TESObjectWEAP* const weapon = a_form->As<RE::TESObjectWEAP>())
            {
                const int value = static_cast<int>(weapon->GetWeaponType());
                if (value < 0 || value > 9)
                    return nq::EquippedType_Unknown;
                return static_cast<std::int8_t>(value);
            }
            if (const RE::TESObjectARMO* const armor = a_form->As<RE::TESObjectARMO>(); armor && armor->IsShield())
                return nq::EquippedType_Shield;
            if (a_form->Is(RE::FormType::Light))
                return nq::EquippedType_Torch;
            if (const RE::SpellItem* const spell = a_form->As<RE::SpellItem>())
            {
                switch (spell->GetAssociatedSkill())
                {
                case RE::ActorValue::kAlteration: return 12;
                case RE::ActorValue::kIllusion: return 13;
                case RE::ActorValue::kDestruction: return 14;
                case RE::ActorValue::kConjuration: return 15;
                case RE::ActorValue::kRestoration: return 16;
                default: return nq::EquippedType_Unknown;
                }
            }
            if (a_form->Is(RE::FormType::Scroll))
                return nq::EquippedType_Scroll;
            return nq::EquippedType_Unknown;
        }

        // The 675 variables the winning IDLE trees use. Only names are read; nothing is written.
        constexpr auto Watch_Names = std::array<std::string_view, 3>{
            "bWantMountedWeaponAnims",
            "iRightHandType",
            "iLeftHandType",
        };

        struct GraphWords
        {
            std::array<std::int32_t, Watch_Names.size()> values{};
            std::array<bool, Watch_Names.size()> known{};
        };

        // Reads the source graph's behavior-graph word table by name. Missing names stay
        // unknown and are never reported as zero.
        GraphWords read_named_words(RE::hkbBehaviorGraph const* a_behavior)
        {
            GraphWords result;
            if (!a_behavior)
                return result;
            const RE::hkbBehaviorGraphData* const data = a_behavior->data.get();
            const bool has_names = data && data->stringData &&
                data->stringData->variableNames.data() && data->stringData->variableNames.size() > 0 &&
                data->stringData->variableNames.size() <= 0x8000;
            using Array = RE::hkArray<RE::hkbVariableValue>;
            RE::hkbVariableValue const* words = nullptr;
            std::int32_t word_count = 0;
            if (a_behavior->variableValueSet)
            {
                const auto& array = *reinterpret_cast<Array const*>(
                    reinterpret_cast<std::byte const*>(a_behavior->variableValueSet.get()) + 0x10);
                if (array.data() && array.size() > 0 && array.size() <= 0x8000)
                {
                    words = array.data();
                    word_count = static_cast<std::int32_t>(array.size());
                }
            }
            for (std::size_t slot = 0; slot < Watch_Names.size(); ++slot)
            {
                std::int32_t index = -1;
                if (has_names)
                {
                    for (std::int32_t i = 0; i < static_cast<std::int32_t>(data->stringData->variableNames.size()); ++i)
                    {
                        char const* const text = data->stringData->variableNames[static_cast<std::size_t>(i)].c_str();
                        if (text && std::string_view(text) == Watch_Names[slot])
                        {
                            index = i;
                            break;
                        }
                    }
                }
                const bool known = words && index >= 0 && index < word_count;
                result.known[slot] = known;
                result.values[slot] = known ? words[static_cast<std::size_t>(index)].i : 0;
            }
            return result;
        }

        std::string format_words(GraphWords const& a_words)
        {
            std::string out;
            for (std::size_t i = 0; i < Watch_Names.size(); ++i)
            {
                if (!out.empty())
                    out += ',';
                if (a_words.known[i])
                    out += fmt::format("{}={}", Watch_Names[i], a_words.values[i]);
                else
                    out += fmt::format("{}=missing", Watch_Names[i]);
            }
            return out;
        }

        bool probe_runtime_allowed()
        {
            return REL::Module::get().version() == SKSE::RUNTIME_SSE_1_6_1170;
        }

        std::int8_t hand_type(RE::Actor& a_source, bool a_left, std::uint32_t a_form_id)
        {
            if (a_form_id != 0)
                return equipped_type(RE::TESForm::LookupByID(a_form_id));
            const auto source = a_left ? RE::MagicSystem::CastingSource::kLeftHand : RE::MagicSystem::CastingSource::kRightHand;
            RE::MagicCaster* const caster = a_source.GetMagicCaster(source);
            return equipped_type(caster ? caster->currentSpell : nullptr);
        }
    }

    void probe_resource_query(NativeQueryProbeContext const& a_context, RE::Actor& a_source,
        std::uint32_t a_requested, std::string const& a_event_text);

    void probe_equipment_request(NativeQueryProbeContext const& a_context, RE::Actor& a_source)
    {
        if (!native_query_probe())
            return;
        if (!probe_runtime_allowed())
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=gate admitted=false reason=unsupported-runtime",
                a_context.actor_id, a_context.request);
            return;
        }
        if (a_source.GetFormID() == 0 || !a_source.IsActor())
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=gate admitted=false reason=source-invalid",
                a_context.actor_id, a_context.request);
            return;
        }

        RE::BGSDefaultObjectManager* const manager = RE::BGSDefaultObjectManager::GetSingleton();
        if (!manager || !readable(manager, sizeof(RE::BGSDefaultObjectManager)))
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=gate admitted=false reason=default-object-manager-missing",
                a_context.actor_id, a_context.request);
            return;
        }

        // Match the default object to the request's intent: equip -> 81 force-equip, unequip
        // -> 68 sheath, draw/other -> 67 draw. 82 (shield change) has no IDLE tree and is not
        // probed until a shield transition is identified; 366 is refused by the policy gate.
        std::uint32_t requested = nq::DefaultObject_ActionDraw;
        if (a_context.action_kind == 3u)
            requested = nq::DefaultObject_ActionSheath;
        else if (a_context.action_kind == 2u)
            requested = nq::DefaultObject_ActionForceEquip;

        std::int32_t dobj_id = static_cast<std::int32_t>(requested);
        const nq::DefaultObjectAdmission admission = nq::admit_default_object(static_cast<std::uint32_t>(dobj_id));
        RE::TESForm* object = nullptr;
        if (admission.admitted)
            object = manager->GetObject(static_cast<std::size_t>(requested));
        const nq::DefaultObjectGate gate = nq::gate_default_object({ static_cast<std::uint32_t>(dobj_id),
            true, object != nullptr });
        if (!gate.proceed)
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} source-generation={} phase=gate "
                "dobj={} admitted=false reason={}", a_context.actor_id, a_context.request, a_context.source_generation,
                requested, gate.reason);
            return;
        }

        RE::BSFixedString event_out;
        bool resolved = false;
        try
        {
            resolved = resolve_event(&a_source, &dobj_id, &event_out);
        }
        catch (...)
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=call dobj={} outcome=exception",
                a_context.actor_id, a_context.request, requested);
            return;
        }

        const RE::BGSAction* const action = object ? object->As<RE::BGSAction>() : nullptr;
        const std::string_view action_editor = form_editor_id(object);
        const std::string event_text = resolved ? std::string(event_out.c_str() ? event_out.c_str() : "") : std::string();
        logger::info("ANIMATION NATIVE QUERY actor={:08x} request={} source-generation={} phase=default-object "
            "dobj={} object={} object-editor='{}' action-index={} resolved={} event='{}' "
            "action={} target={} bases='{}' "
            "panel-hands=({:08x},{:08x}) previous-hands=({:08x},{:08x}) "
            "source-drawn={} projected-drawn={} hand-override={} override-hands=({:08x},{:08x})",
            a_context.actor_id, a_context.request, a_context.source_generation, requested,
            object ? object->GetFormID() : 0, action_editor,
            action ? action->index : 0xFFFFFFFFu, resolved, event_text,
            a_context.action_name, "standing", "",
            a_context.current_hands[0], a_context.current_hands[1],
            a_context.previous_hands[0], a_context.previous_hands[1],
            a_context.source_drawn, a_context.projected_drawn, a_context.hand_override,
            a_context.override_hands[0], a_context.override_hands[1]);

        if (!resolved)
        {
            logger::warn("ANIMATION NATIVE QUERY actor={:08x} request={} phase=result dobj={} outcome=unresolved "
                "event-out-discarded=true", a_context.actor_id, a_context.request, requested);
            return;
        }

        // Condition sources the engine tree reads. 597 reads the AIProcess equipment slots
        // (engine order left 0 / right 1); the values below are the panel-side classification
        // of the same equipped forms. 664 reads HighProcessData's two signed shorts and is not
        // read directly here (no validated accessor); the panel-side S0 replaced values are
        // reported separately as the 2a virtual context.
        const std::int8_t right_type = hand_type(a_source, false, a_context.current_hands[0]);
        const std::int8_t left_type = hand_type(a_source, true, a_context.current_hands[1]);
        RE::ActorState* const state = a_source.AsActorState();
        const RE::WEAPON_STATE weapon_state = state ? state->GetWeaponState() : RE::WEAPON_STATE::kSheathed;
        RE::hkbBehaviorGraph const* behavior = nullptr;
        if (a_context.graph && a_context.graph->characterInstance.behaviorGraph)
            behavior = a_context.graph->characterInstance.behaviorGraph.get();
        const GraphWords words = read_named_words(behavior);
        logger::info("ANIMATION NATIVE QUERY actor={:08x} request={} phase=condition-sources "
            "597-left={} 597-right={} 101-weapon-state={} 101-drawn={} real-drawn={} "
            "675=[{}] 664-highprocess=unread panel-old-left={} panel-old-right={}",
            a_context.actor_id, a_context.request,
            static_cast<int>(left_type), static_cast<int>(right_type),
            static_cast<int>(weapon_state), state ? state->IsWeaponDrawn() : false, Util::actor_weapon_drawn(a_source),
            format_words(words),
            static_cast<int>(hand_type(a_source, true, a_context.previous_hands[1])),
            static_cast<int>(hand_type(a_source, false, a_context.previous_hands[0])));

        // 2a/2b panel-side virtual context. 43645 takes no virtual parameter: the virtual old
        // hand types and drawn bit are evaluated on the panel side with the same policy the
        // engine conditions use; the engine's real values are the 597/101 rows above. Nothing
        // is written to the player, the graph manager or any variable.
        const std::int8_t old_right = a_context.previous_hands[0] ?
            hand_type(a_source, false, a_context.previous_hands[0]) : nq::EquippedType_Unknown;
        const std::int8_t old_left = a_context.previous_hands[1] ?
            hand_type(a_source, true, a_context.previous_hands[1]) : nq::EquippedType_Unknown;
        logger::info("ANIMATION NATIVE QUERY actor={:08x} request={} phase=virtual-context "
            "virtual-old-right={} virtual-old-left={} virtual-drawn={} "
            "empty-vs-unknown={} old-right-absent={} old-right-eq-own={} old-right-eq-0={}",
            a_context.actor_id, a_context.request,
            static_cast<int>(old_right), static_cast<int>(old_left), state ? state->IsWeaponDrawn() : false,
            old_right == nq::EquippedType_Unknown && old_left == nq::EquippedType_Unknown,
            nq::replaced_type_is_absent(old_right),
            nq::replaced_type_matches_condition(false, old_right, static_cast<double>(old_right)),
            nq::replaced_type_matches_condition(false, old_right, 0.0));

        probe_resource_query(a_context, a_source, requested, event_text);
    }

    void probe_resource_query(NativeQueryProbeContext const& a_context, RE::Actor& a_source,
        std::uint32_t a_requested, std::string const& a_event_text)
    {
        if (!native_query_resource_probe())
            return;
        if (!probe_runtime_allowed())
        {
            logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=gate admitted=false reason=unsupported-runtime",
                a_context.actor_id, a_context.request);
            return;
        }
        if (a_source.GetFormID() == 0 || !a_source.IsActor())
        {
            logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=gate admitted=false reason=source-invalid",
                a_context.actor_id, a_context.request);
            return;
        }

        // The project name is the source graph's own project field. It is used only as the
        // table key; the queried event and the real left/right hand types come from 43625.
        RE::BSFixedString project;
        if (a_context.graph && a_context.graph->projectName.c_str())
            project = a_context.graph->projectName;
        const nq::ResourceQueryAdmission resource_gate = nq::admit_resource_query(
            a_requested, project.c_str() != nullptr && project.c_str()[0] != 0, 0);
        if (!resource_gate.admitted)
        {
            logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=gate admitted=false reason={}",
                a_context.actor_id, a_context.request, resource_gate.reason);
            return;
        }

        // Mirror 13106's container: 0x20 bytes, data pointer at +0x08 and count at +0x18.
        std::array<std::uint64_t, 4> list{};
        init_resource_list(reinterpret_cast<void*>(reinterpret_cast<std::byte*>(list.data()) + 0x18));
        std::int32_t dobj_id = static_cast<std::int32_t>(a_requested);
        bool queried = false;
        try
        {
            queried = resolve_resources(&a_source, const_cast<RE::BSFixedString*>(&project), &dobj_id,
                reinterpret_cast<void*>(list.data()));
        }
        catch (...)
        {
            logger::warn("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=call outcome=exception",
                a_context.actor_id, a_context.request);
            free_resource_list(reinterpret_cast<void*>(list.data()));
            return;
        }

        // Data pointer is +0x08; count is the dword at +0x18; elements are 12-byte IDs.
        const auto* const data = reinterpret_cast<ResourceIdRecord const*>(list[1]);
        const std::uint32_t count = static_cast<std::uint32_t>(list[3] & 0xFFFFFFFFu);
        std::string ids;
        if (data && count > 0 && count <= 64)
        {
            for (std::uint32_t i = 0; i < count; ++i)
            {
                char const ext0 = data[i].ext[0] ? data[i].ext[0] : '?';
                char const ext1 = data[i].ext[1] ? data[i].ext[1] : '?';
                if (!ids.empty())
                    ids += '|';
                ids += fmt::format("{:08x}:{}{}:{:08x}", data[i].file, ext0, ext1, data[i].dir);
            }
        }
        logger::info("ANIMATION NATIVE RESOURCE actor={:08x} request={} phase=result project='{}' "
            "event='{}' dobj={} queried={} count={} ids=[{}]",
            a_context.actor_id, a_context.request, project.c_str(), a_event_text.c_str(),
            a_requested, queried, count, ids);
        free_resource_list(reinterpret_cast<void*>(list.data()));
    }
}
PLUGIN_NAMESPACE_END
