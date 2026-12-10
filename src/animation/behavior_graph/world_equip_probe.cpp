//
// Created by AmazingBuff on 2026/12/06.
//
#include "animation/behavior_graph/world_equip_probe.h"

#include "animation/behavior_graph/world_equip_probe_policy.h"
#include "animation/oar/clip_activate.h"
#include "animation/settings.h"
#include "panel/panel_monitor.h"

#include "RE/A/Actor.h"
#include "RE/A/ActorState.h"
#include "RE/B/BSAnimationGraphManager.h"
#include "RE/B/BShkbAnimationGraph.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbBehaviorGraphData.h"
#include "RE/H/hkbBehaviorGraphStringData.h"
#include "RE/H/hkbClipGenerator.h"
#include "RE/H/hkbContext.h"
#include "RE/H/hkbEvent.h"
#include "RE/H/hkbNodeInfo.h"
#include "RE/H/hkbVariableBindingSet.h"
#include "RE/H/hkbVariableValueSet.h"
#include "RE/M/MagicCaster.h"
#include "RE/M/MagicSystem.h"
#include "RE/P/PlayerCharacter.h"
#include "RE/T/TESObjectARMO.h"
#include "RE/T/TESObjectLIGH.h"
#include "RE/T/TESObjectWEAP.h"
#include "RE/U/UI.h"

#include <Windows.h>
#include <detours/detours.h>

#include <array>
#include <chrono>
#include <cstring>
#include <limits>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    namespace
    {
        // The words an equip transition moves. iRightHandType is the selector input the whole
        // investigation is about; the rest ride along because a change in any of them dates the
        // frame the engine wrote the selector index. The left-hand and magic words joined in the
        // 2026-12-10 extension so the left, shield and torch routes can be read from evidence.
        constexpr std::array<std::string_view, 9> Watch_Names{
            "iRightHandType", "iRightHandEquipped", "IsEquipping", "currentDefaultState", "iLeftHandType",
            "iLeftHandEquipped", "iMagicEquipped", "bMLh_Ready", "bIsInMT"
        };

        // A selector's chosen child sits at +0x48 (generators) / +0x50 (count) / +0x58 (index).
        // These are the same offsets selector_walk.cpp walks offline; reading the live values here
        // is what makes "the walk predicted X, the world graph chose Y" measurable.
        constexpr std::size_t Manual_Selector_Generators_Offset = 0x48;
        constexpr std::size_t Manual_Selector_Count_Offset = 0x50;
        constexpr std::size_t Manual_Selector_Selected_Offset = 0x58;
        constexpr std::size_t Node_Name_Offset = 0x38;
        constexpr std::size_t Node_Clone_State_Offset = 0x42;

        // hkbVariableValueSet's word array, the layout every probe in this file family trusts.
        constexpr std::size_t Word_Data_Offset = 0x10;
        constexpr std::int32_t Word_Limit = 0x8000;

        constexpr std::int32_t Selector_Row_Budget = 40;
        constexpr std::int32_t Equip_Clip_Row_Budget = 24;

        template <class T>
        T read_at(void const* a_base, std::size_t a_offset) noexcept
        {
            T value{};
            std::memcpy(&value, static_cast<std::byte const*>(a_base) + a_offset, sizeof(value));
            return value;
        }

        bool readable(void const* a_object, std::size_t a_size) noexcept
        {
            const std::uintptr_t start = reinterpret_cast<std::uintptr_t>(a_object);
            if (!start || start > std::numeric_limits<std::uintptr_t>::max() - a_size)
                return false;
            const std::uintptr_t end = start + a_size;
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

        // One hand, classified by what the graph would have to react to. GetEquippedObject(true)
        // is the left hand. A shield is a TESObjectARMO, a torch a TESObjectLIGH, and a spell is
        // equipped through the magic caster rather than the object slot, so each is its own kind
        // instead of being flattened into "no weapon".
        struct HandObservation
        {
            WorldEquipItemKind kind{ WorldEquipItemKind::kEmpty };
            std::int32_t weapon_type{ World_Equip_No_Weapon };
            RE::FormID form{ 0 };
            // The raw FormType the object reported, always filled. A torch reading as Spell is
            // the disagreement this field exists to expose.
            std::int32_t form_type{ -1 };
            // The form's display name. Without it a wrong FormID is just a number; with it the
            // reader can see whether the object is the torch the player actually equipped.
            std::array<char, 48> name{};
        };

        struct Window
        {
            bool active{ false };
            std::chrono::steady_clock::time_point opened{};
            std::int64_t elapsed_ms{ 0 };
            bool settle_logged{ false };
            std::uint32_t lines{ 0 };
            std::uint32_t frames{ 0 };
            std::uint32_t word_rows{ 0 };
            std::uint32_t activation_rows{ 0 };
            std::uint32_t foreign_activations{ 0 };
            std::uint32_t pre_window_ring{ 0 };
            std::int32_t previous_type{ World_Equip_No_Weapon };
            std::int32_t current_type{ World_Equip_No_Weapon };
            RE::FormID previous_weapon{ 0 };
            RE::FormID current_weapon{ 0 };
            bool spell_or_torch{ false };
            std::array<std::int32_t, Watch_Names.size()> words{};
            std::array<bool, Watch_Names.size()> word_known{};
            // Last activation already reported, so a drain never repeats a row. The ring is
            // oldest-first and bounded; scanning backwards from the newest row stops at it.
            void const* last_clip{ nullptr };
            bool last_clip_valid{ false };
            bool clips_unavailable_logged{ false };
            bool first_sample_done{ false };
            std::uint32_t ring_seen{ 0 };
            std::size_t watched_dropped_seen{ 0 };
            // The world's draw state. The Equip action belongs to sheathed -> drawn on the world
            // side; the panel only ever set equipped=true with drawn=false.
            bool drawn_known{ false };
            bool drawn{ false };
            std::int32_t last_weapon_state{ -1 };
            std::int64_t draw_started_ms{ -1 };
            std::int64_t draw_settled_ms{ -1 };
            bool settle_repeat_logged{ false };
            // 2026-12-10 extension: the hand that changed, so a left/shield/torch window is not
            // reported with the right hand's words. Both hands are sampled every frame; the
            // window keeps the pair that actually moved.
            WorldEquipHand hand{ WorldEquipHand::kRight };
            WorldEquipItemKind previous_kind{ WorldEquipItemKind::kEmpty };
            WorldEquipItemKind current_kind{ WorldEquipItemKind::kEmpty };
            RE::FormID previous_form{ 0 };
            RE::FormID current_form{ 0 };
            // Every event the engine dispatched into this actor's graph during the window, in
            // order. This is the only channel that can name the route: the clip activations say
            // what played, but not which event the engine used to get there.
            std::array<WorldEquipEventRow, 128> events{};
            std::size_t event_count{ 0 };
            std::size_t event_dropped{ 0 };
            std::uint32_t event_rows{ 0 };
            bool events_unavailable_logged{ false };
            // The v206 run showed the open-time kind snapshot is not the transition: the panel
            // closes on the same frame the graph has already finished, so `empty->empty` windows
            // still carried a full 0->10->1 trail. Sampling both hands every frame inside the
            // window and printing only the changes removes that ordering assumption.
            WorldEquipItemKind last_right_kind{ WorldEquipItemKind::kEmpty };
            WorldEquipItemKind last_left_kind{ WorldEquipItemKind::kEmpty };
            std::int32_t last_right_type{ World_Equip_No_Weapon };
            std::int32_t last_left_type{ World_Equip_No_Weapon };
            RE::FormID last_right_form{ 0 };
            RE::FormID last_left_form{ 0 };
            bool hand_known{ false };
            std::uint32_t hand_rows{ 0 };
        };

        struct State
        {
            bool installed{ false };
            RE::FormID actor{ 0 };
            bool baseline_known{ false };
            std::int32_t baseline_type{ World_Equip_No_Weapon };
            RE::FormID baseline_weapon{ 0 };
            // 2026-12-10: the left hand is observed on the same frame as the right, because a
            // shield or torch change is exactly the route the private graph could not resolve.
            HandObservation baseline_left{};
            std::uint32_t armed{ 0 };
            std::uint32_t panel_skipped{ 0 };
            std::uint32_t windows{ 0 };
            // The hand as it stood when the panel last opened. The panel is this mod's equipment
            // UI, so the equip happens inside it; the only place the world graph can be caught
            // reconciling is the close. See world_equip_panel_close_changed().
            bool pre_panel_known{ false };
            std::int32_t pre_panel_type{ World_Equip_No_Weapon };
            std::uint32_t pre_panel_weapon{ 0 };
            HandObservation pre_panel_left{};
            bool was_panel_open{ false };
            std::uint32_t panel_closes{ 0 };
            std::uint32_t close_windows{ 0 };
            // An open that arrived while a window was still running. The v208 run lost six of
            // fourteen transitions to this, so it is counted rather than silently ignored.
            std::uint32_t overlapped_opens{ 0 };
            Window window;
        };

        State& state()
        {
            static State s_state;
            return s_state;
        }

        char const* node_name_of(void const* a_node)
        {
            if (!readable(a_node, Node_Name_Offset + sizeof(char const*)))
                return "";
            char const* const text = read_at<char const*>(a_node, Node_Name_Offset);
            if (!text || !readable(text, 1))
                return "";
            return text;
        }

        enum class NodeShape : std::uint8_t
        {
            kOther,
            kManualSelector,
            kClip
        };

        // The +0x48/+0x50/+0x58 triple is hkbManualSelectorGenerator's own layout. Reading it on
        // a modifier yields whatever happens to sit there: v184's log carried count=65537 and
        // selected=745 on non-selector nodes, which is exactly what a blind read produces. The
        // vtable is the only trustworthy discriminator, so every field read is gated on it.
        NodeShape shape_of(void const* a_node)
        {
            if (!readable(a_node, sizeof(std::uintptr_t)))
                return NodeShape::kOther;
            const std::uintptr_t vtable = read_at<std::uintptr_t>(a_node, 0);
            if (vtable == RE::VTABLE_hkbManualSelectorGenerator[0].address())
                return NodeShape::kManualSelector;
            if (vtable == RE::VTABLE_hkbClipGenerator[0].address())
                return NodeShape::kClip;
            return NodeShape::kOther;
        }

        char const* weapon_state_name(RE::WEAPON_STATE a_state) noexcept
        {
            switch (a_state)
            {
            case RE::WEAPON_STATE::kSheathed: return "sheathed";
            case RE::WEAPON_STATE::kWantToDraw: return "want-to-draw";
            case RE::WEAPON_STATE::kDrawing: return "drawing";
            case RE::WEAPON_STATE::kDrawn: return "drawn";
            case RE::WEAPON_STATE::kWantToSheathe: return "want-to-sheathe";
            case RE::WEAPON_STATE::kSheathing: return "sheathing";
            default: return "unknown";
            }
        }

        RE::hkbBehaviorGraph* world_graph_of(RE::Actor& a_actor)
        {
            RE::BSTSmartPointer<RE::BSAnimationGraphManager> manager;
            if (!a_actor.GetAnimationGraphManager(manager) || !manager)
                return nullptr;
            RE::NiAVObject* const root = a_actor.Get3D(false);
            RE::hkbBehaviorGraph* fallback = nullptr;
            for (RE::BSTSmartPointer<RE::BShkbAnimationGraph> const& graph : manager->graphs)
            {
                if (!graph || graph->holder != &a_actor || !graph->behaviorGraph || !graph->characterInstance.setup)
                    continue;
                if (root && graph->rootNode == root)
                    return graph->behaviorGraph;
                char const* const project = graph->projectName.c_str();
                const std::string_view name = project ? std::string_view{ project } : std::string_view{};
                if (!fallback && !world_equip_contains_ci(name, "1stperson"))
                    fallback = graph->behaviorGraph;
            }
            return fallback;
        }

        std::int32_t variable_index(RE::hkbBehaviorGraph const& a_graph, std::string_view a_name)
        {
            auto const* const data = a_graph.data.get();
            if (!data || !data->stringData)
                return -1;
            auto const& names = data->stringData->variableNames;
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(names.size()); ++i)
            {
                char const* const text = names[i].c_str();
                if (text && std::string_view{ text } == a_name)
                    return i;
            }
            return -1;
        }

        std::string_view variable_name(RE::hkbBehaviorGraph const& a_graph, std::int32_t a_index)
        {
            auto const* const data = a_graph.data.get();
            if (!data || !data->stringData || a_index < 0)
                return {};
            auto const& names = data->stringData->variableNames;
            if (a_index >= static_cast<std::int32_t>(names.size()))
                return {};
            char const* const text = names[static_cast<std::size_t>(a_index)].c_str();
            return text ? std::string_view{ text } : std::string_view{};
        }

        // The graph's own event table. Resolving the dispatched id here is what keeps the log
        // free of a hand-written mapping: the name printed is the one this graph ships, so a
        // mismatch between an assumed event name and the real one becomes visible instead of
        // being silently absorbed.
        char const* world_equip_event_name(std::uint32_t a_id) noexcept
        {
            static thread_local char s_buffer[64]{};
            RE::Actor* const actor = RE::PlayerCharacter::GetSingleton();
            if (!actor) return "unknown";
            RE::hkbBehaviorGraph* const graph = world_graph_of(*actor);
            if (!graph) return "unknown";
            auto const* const data = graph->data.get();
            if (!data || !data->stringData) return "unknown";
            auto const& names = data->stringData->eventNames;
            if (static_cast<std::size_t>(a_id) >= names.size()) return "unknown";
            char const* const text = names[static_cast<std::size_t>(a_id)].c_str();
            if (!text) return "unknown";
            std::snprintf(s_buffer, sizeof(s_buffer), "%s", text);
            return s_buffer;
        }

        RE::hkbVariableValue const* word_array(RE::hkbBehaviorGraph const& a_graph, std::int32_t& a_count)
        {
            a_count = 0;
            if (!a_graph.variableValueSet)
                return nullptr;
            using Array = RE::hkArray<RE::hkbVariableValue>;
            auto const& words = *reinterpret_cast<Array const*>(
                reinterpret_cast<std::byte const*>(a_graph.variableValueSet.get()) + Word_Data_Offset);
            if (!words.data() || words.size() <= 0 || words.size() > Word_Limit)
                return nullptr;
            a_count = words.size();
            return words.data();
        }

        std::int32_t word_at(RE::hkbBehaviorGraph const& a_graph, std::int32_t a_index)
        {
            std::int32_t count = 0;
            RE::hkbVariableValue const* const words = word_array(a_graph, count);
            if (!words || a_index < 0 || a_index >= count)
                return -1;
            return words[static_cast<std::size_t>(a_index)].i;
        }

        // The weapon identity of one hand, as the observation side computes it. A spell, a torch
        // or an empty hand yields No_Weapon and a null FormID.
        std::pair<std::int32_t, RE::FormID> right_hand_weapon(RE::Actor& a_actor)
        {
            RE::TESForm* const right = a_actor.GetEquippedObject(false);
            auto const* const weapon = right ? right->As<RE::TESObjectWEAP>() : nullptr;
            if (!weapon)
                return { World_Equip_No_Weapon, 0 };
            return { static_cast<std::int32_t>(weapon->GetWeaponType()), weapon->GetFormID() };
        }

        HandObservation observe_hand(RE::Actor& a_actor, WorldEquipHand a_hand)
        {
            HandObservation observation{};
            RE::TESForm* const held = a_actor.GetEquippedObject(a_hand == WorldEquipHand::kLeft);
            if (!held)
            {
                // A spell occupies the hand without an object; the magic caster is where it
                // shows up. CastingSource is kLeftHand/kRightHand, matching the hand asked for.
                const auto source = a_hand == WorldEquipHand::kLeft
                    ? RE::MagicSystem::CastingSource::kLeftHand
                    : RE::MagicSystem::CastingSource::kRightHand;
                auto const* const caster = a_actor.GetMagicCaster(source);
                auto const* const spell = caster ? caster->currentSpell : nullptr;
                if (spell)
                {
                    observation.kind = WorldEquipItemKind::kSpell;
                    observation.form = spell->GetFormID();
                }
                return observation;
            }
            // Classify the same way the projection does (panel_clip_projection.cpp
            // read_equipment_hands): ask the form what it is, in the order the graph's own
            // selector distinguishes. The v209/v210 runs showed both As<T>() and GetFormType() on
            // the object returned here can disagree with the engine's own iLeftHandType, so the
            // form identity is resolved through LookupByID and the type comes from Is().
            const RE::FormID held_id = held->GetFormID();
            const RE::TESForm* const form = RE::TESForm::LookupByID(held_id);
            observation.form = held_id;
            // Always record what the object claims to be, and its name. A torch reported as Spell
            // means the pointer is not the left-hand item at all; the name makes that visible
            // instead of leaving a FormID to guess at.
            observation.form_type = static_cast<std::int32_t>(held->GetFormType());
            if (char const* const text = held->GetName(); text && text[0])
                std::snprintf(observation.name.data(), observation.name.size(), "%s", text);
            if (!form)
            {
                observation.kind = WorldEquipItemKind::kOther;
                return observation;
            }
            if (auto const* const weapon = form->As<RE::TESObjectWEAP>())
            {
                observation.kind = WorldEquipItemKind::kWeapon;
                observation.weapon_type = static_cast<std::int32_t>(weapon->GetWeaponType());
                return observation;
            }
            if (form->Is(RE::FormType::Spell) || form->Is(RE::FormType::Scroll))
            {
                observation.kind = WorldEquipItemKind::kSpell;
                return observation;
            }
            if (form->Is(RE::FormType::Light))
            {
                observation.kind = WorldEquipItemKind::kTorch;
                return observation;
            }
            if (auto const* const armor = form->As<RE::TESObjectARMO>(); armor && armor->IsShield())
            {
                observation.kind = WorldEquipItemKind::kShield;
                return observation;
            }
            observation.kind = WorldEquipItemKind::kOther;
            observation.form_type = static_cast<std::int32_t>(form->GetFormType());
            return observation;
        }

        // ---- event capture (58377) ----
        //
        // hkbBehaviorGraph vtable slot 6 dispatches one event into a graph. The audit already
        // pinned the signature as (behavior, ctx, event*) with event = hkbEventBase (u32 id at
        // +0x00, payload at +0x08). Nothing in the probe family recorded the id before, which is
        // why the 2026-12-10 run could show what played but not which route produced it.
        using DispatchEvent = void (*)(RE::hkbBehaviorGraph*, RE::hkbContext const&, RE::hkbEvent const*);

        struct EventRing
        {
            std::array<WorldEquipEventRow, 512> rows{};
            std::size_t count{ 0 };
            std::size_t dropped{ 0 };
            bool armed{ false };
            std::uintptr_t watch_graph{ 0 };
            bool installed{ false };
            // The window clock the dispatch stamps are measured against.
            std::chrono::steady_clock::time_point opened{};
        };

        EventRing& event_ring()
        {
            static EventRing s_ring;
            return s_ring;
        }

        DispatchEvent s_dispatch_original = nullptr;

        void record_event(RE::hkbBehaviorGraph* a_graph, RE::hkbEvent const* a_event) noexcept
        {
            if (!a_event) return;
            EventRing& ring = event_ring();
            if (!ring.armed) return;
            // Gate on the graph the window was opened for, but count the rest: an event into
            // another graph (the panel copy, a nested character) is real and worth knowing about.
            const std::uintptr_t graph = reinterpret_cast<std::uintptr_t>(a_graph);
            WorldEquipEventRow row{};
            row.id = static_cast<std::uint32_t>(a_event->id);
            row.graph = graph;
            row.in_world_graph = ring.watch_graph != 0 && graph == ring.watch_graph;
            // Stamp the dispatch against the window clock. The ring is filled while the window
            // runs but printed at close, so without this every row would carry the close time.
            row.at_ms = ring.opened.time_since_epoch().count() == 0
                ? -1
                : std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now() - ring.opened).count();
            if (ring.count < ring.rows.size())
            {
                ring.rows[ring.count++] = row;
                return;
            }
            ++ring.dropped;
        }

        void dispatch_thunk(RE::hkbBehaviorGraph* a_graph, RE::hkbContext const& a_context,
            RE::hkbEvent const* a_event)
        {
            record_event(a_graph, a_event);
            if (s_dispatch_original) s_dispatch_original(a_graph, a_context, a_event);
        }

        bool install_event_capture()
        {
            EventRing& ring = event_ring();
            if (ring.installed) return true;
            // Slot 6 of hkbBehaviorGraph's vtable is the dispatch primitive (RELOCATION ID 58377
            // per behavior-graph-construction-audit.md). Resolving through the relocation keeps
            // this correct for the one runtime the projection supports.
            auto** const slot = reinterpret_cast<void**>(RE::VTABLE_hkbBehaviorGraph[0].address()) + 6;
            if (!readable(slot, sizeof(*slot)) || !readable(*slot, 1))
                return false;
            void* const target = *slot;
            if (!target) return false;
            s_dispatch_original = reinterpret_cast<DispatchEvent>(target);
            LONG result = DetourTransactionBegin();
            if (result == NO_ERROR) result = DetourUpdateThread(GetCurrentThread());
            if (result == NO_ERROR)
                result = DetourAttach(reinterpret_cast<PVOID*>(&s_dispatch_original),
                    reinterpret_cast<PVOID>(&dispatch_thunk));
            if (result != NO_ERROR)
            {
                DetourTransactionAbort();
                s_dispatch_original = nullptr;
                return false;
            }
            result = DetourTransactionCommit();
            if (result != NO_ERROR)
            {
                s_dispatch_original = nullptr;
                return false;
            }
            ring.installed = true;
            return true;
        }

        void log_row(std::string_view a_text)
        {
            State& s = state();
            if (s.window.lines >= World_Equip_Line_Budget)
            {
                if (s.window.lines == World_Equip_Line_Budget)
                {
                    ++s.window.lines;
                    logger::warn("WORLD EQUIP actor={:08x} status=budget-exhausted rows={}",
                        s.actor, World_Equip_Line_Budget);
                }
                return;
            }
            ++s.window.lines;
            logger::info("WORLD EQUIP actor={:08x} {}", s.actor, a_text);
        }

        // Reports every watched word that differs from the window's previous sample. The first
        // sample of a window has no previous value, so every declared word reports once: that row
        // is the baseline the transition is read against.
        void sample_words(RE::hkbBehaviorGraph const& a_graph)
        {
            State& s = state();
            std::int32_t count = 0;
            RE::hkbVariableValue const* const words = word_array(a_graph, count);
            for (std::size_t slot = 0; slot < Watch_Names.size(); ++slot)
            {
                const std::int32_t index = variable_index(a_graph, Watch_Names[slot]);
                if (index < 0 || !words || index >= count)
                {
                if (!s.window.word_known[slot])
                {
                    s.window.word_known[slot] = true;
                    s.window.words[slot] = -1;
                    ++s.window.word_rows;
                    char row[192]{};
                    std::snprintf(row, sizeof(row), "channel=words t=%lld ms name='%.16s' status=not-in-table",
                        static_cast<long long>(s.window.elapsed_ms), std::string(Watch_Names[slot]).c_str());
                    log_row(row);
                }
                    continue;
                }
                const std::int32_t value = words[static_cast<std::size_t>(index)].i;
                if (s.window.word_known[slot] && !world_equip_word_changed(s.window.words[slot], value))
                    continue;
                const bool first = !s.window.word_known[slot];
                s.window.word_known[slot] = true;
                s.window.words[slot] = value;
                ++s.window.word_rows;
                char row[192]{};
                std::snprintf(row, sizeof(row), "channel=words t=%lld ms name='%s' index=%d value=%d first=%d",
                    static_cast<long long>(s.window.elapsed_ms), std::string(Watch_Names[slot]).c_str(),
                    index, value, first ? 1 : 0);
                log_row(row);
            }
        }

        // Every clip activation the watched graph performed, in order.
        //
        // v191: this reads the per-graph ring, not the shared one. The v190 run proved the shared
        // ring is unusable here: it counted foreign-activations=1589 against a 256-entry cap, so
        // the world graph's own entries were evicted by unrelated graphs between two frames and
        // the equip clip was lost. With the watched set the detour copies exactly the armed
        // graphs' activations into their own bounded ring that nobody else drains.
        //
        // v194: the graph argument is gone. The ring is already scoped to the armed set, so the
        // only filter left is "did an earlier sample report this row" - re-testing membership here
        // discarded subgraph activations the set had just been widened to accept.
        void sample_activations()
        {
            State& s = state();
            if (!oar::clip_activate::installed())
            {
                if (!s.window.clips_unavailable_logged)
                {
                    s.window.clips_unavailable_logged = true;
                    log_row("channel=clips status=unavailable reason=ClipActivateWatch-not-installed");
                }
                return;
            }
            const std::vector<oar::clip_activate::Activation> ring = oar::clip_activate::drain_watched();

            const std::int32_t cap = s.window.first_sample_done ? 8 : 32;
            std::int32_t emitted = 0;
            const std::size_t count = ring.size();
            // The watched ring only ever holds graphs of the armed set, so the filter here is the
            // ring's own membership - re-testing against the root graph would discard exactly the
            // subgraph activations the set was widened to accept (v193 run: 6 such rows were
            // counted as foreign and dropped). The cursor therefore only has to skip entries an
            // earlier sample already reported.
            const bool wrapped = count < s.window.ring_seen;
            std::size_t cursor = 0;
            if (s.window.first_sample_done && !wrapped)
                cursor = std::min<std::size_t>(s.window.ring_seen, count);
            for (std::size_t index = cursor; index < count && emitted < cap; ++index)
            {
                const oar::clip_activate::Activation& entry = ring[index];
                if (s.window.first_sample_done && wrapped && s.window.last_clip_valid &&
                    entry.clip == s.window.last_clip)
                    break;
                if (entry.name.empty())
                    continue;
                const bool pre_window = index < s.window.pre_window_ring;
                ++s.window.activation_rows;
                char row[384]{};
                std::snprintf(row, sizeof(row),
                    "channel=clips t=%lld ms ring-index=%zu pre-window=%d graph=%p name='%s' clip=%p",
                    static_cast<long long>(s.window.elapsed_ms), index, pre_window ? 1 : 0,
                    static_cast<void const*>(entry.graph), entry.name.c_str(),
                    static_cast<void const*>(static_cast<RE::hkbClipGenerator const*>(entry.clip)));
                log_row(row);
                ++emitted;
            }
            s.window.ring_seen = static_cast<std::uint32_t>(count);
            if (!ring.empty())
            {
                s.window.last_clip = ring.back().clip;
                s.window.last_clip_valid = true;
            }
            s.window.first_sample_done = true;
            const std::size_t watched_dropped = oar::clip_activate::watched_dropped();
            if (watched_dropped != s.window.watched_dropped_seen)
            {
                s.window.watched_dropped_seen = watched_dropped;
                log_row("channel=clips status=evicted total=" + std::to_string(watched_dropped)
                    + " cap=" + std::to_string(512));
            }
            if (emitted >= cap)
                log_row("channel=clips status=truncated cap=" + std::to_string(cap));
        }

        // The settle snapshot: which manual selectors exist in the world graph, what each one is
        // bound to, and which child it resolved to. This is the only place that can say whether
        // the world graph owns a selector whose mace branch is Mac_Equip.
        void log_settle(RE::hkbBehaviorGraph const& a_graph)
        {
            RE::NodeList const* const list = a_graph.activeNodes;
            if (!list || !list->data() || list->size() <= 0)
            {
                log_row("channel=settle status=no-active-nodes");
                return;
            }
            std::int32_t rows = 0;
            std::int32_t manual = 0;
            std::int32_t bound = 0;
            std::int32_t mace_clips = 0;
            for (std::int32_t i = 0; i < list->size() && rows < Selector_Row_Budget; ++i)
            {
                RE::hkbNode const* const node = list->data()[i].nodeClone ? list->data()[i].nodeClone :
                    list->data()[i].nodeTemplate;
                if (!node)
                    continue;
                const NodeShape shape = shape_of(node);
                const std::uint8_t clone_state = read_at<std::uint8_t>(node, Node_Clone_State_Offset);
                char const* const name = node_name_of(node);
                const std::string_view view = name ? std::string_view{ name } : std::string_view{};

                // Every active node whose name carries a mace equip spelling proves the world graph
                // really ran the branch the projection cannot. Both clips and their wrappers are
                // listed, because the clip's name and the selector's child name are spelled alike.
                if (view.size() && world_equip_name_is_mace_equip(view))
                {
                    ++mace_clips;
                    char row[320]{};
                    std::snprintf(row, sizeof(row),
                        "channel=settle kind=mace-node name='%.96s' index=%d shape=%d clone-state=%d node=%p",
                        name, i, static_cast<int>(shape), static_cast<int>(clone_state),
                        static_cast<void const*>(node));
                    log_row(row);
                    ++rows;
                    continue;
                }

                auto const* const set = static_cast<RE::hkbBindable const*>(node)->variableBindingSet.get();
                if (!set || set->bindings.empty())
                    continue;
                ++bound;

                // Only a real manual selector has the generators/count/selected triple. Anything
                // else reports its bindings alone; inventing an index for it would be worse than
                // reporting nothing.
                if (shape != NodeShape::kManualSelector)
                {
                    char row[288]{};
                    std::snprintf(row, sizeof(row),
                        "channel=settle kind=bound-node name='%.80s' index=%d shape=%d clone-state=%d bindings=%d",
                        name, i, static_cast<int>(shape), static_cast<int>(clone_state),
                        static_cast<std::int32_t>(set->bindings.size()));
                    log_row(row);
                    ++rows;

                    std::int32_t shown = 0;
                    for (auto const& binding : set->bindings)
                    {
                        if (shown == 2 || rows >= Selector_Row_Budget)
                            break;
                        const std::string_view variable = variable_name(a_graph, binding.variableIndex);
                        char binding_row[288]{};
                        std::snprintf(binding_row, sizeof(binding_row),
                            "channel=settle kind=binding selector='%.56s' var=%d var-name='%.32s' mode=%d member-offset=0x%x",
                            name, binding.variableIndex, std::string(variable).c_str(),
                            static_cast<int>(binding.bindingMode), binding.memberOffset);
                        log_row(binding_row);
                        ++rows;
                        ++shown;
                    }
                    continue;
                }

                ++manual;
                const std::int32_t count = read_at<std::int32_t>(node, Manual_Selector_Count_Offset);
                // The binding carries member-offset=0x59, i.e. it addresses the second byte of the
                // int at +0x58. Reading a full int at 0x58 returns the two neighbouring bytes as
                // the low half, which is where the v190 run's selected=-210763776 came from. Read
                // the byte the binding actually names, and report the raw word beside it so a
                // mismatched layout stays visible instead of being silently reinterpreted.
                const std::uint8_t selected_byte = read_at<std::uint8_t>(node, Manual_Selector_Selected_Offset + 1);
                const std::int32_t selected_word = read_at<std::int32_t>(node, Manual_Selector_Selected_Offset);
                void* const* const generators = read_at<void* const*>(node, Manual_Selector_Generators_Offset);
                const std::int32_t selected = static_cast<std::int32_t>(selected_byte);
                std::string_view picked{};
                if (generators && count > 0 && count <= 64 && selected >= 0 && selected < count)
                    picked = node_name_of(generators[static_cast<std::size_t>(selected)]);

                char row[420]{};
                std::snprintf(row, sizeof(row),
                    "channel=settle kind=selector name='%.72s' index=%d clone-state=%d bindings=%d count=%d "
                    "selected-byte=%d selected-word=%d picked='%.48s'",
                    name, i, static_cast<int>(clone_state), static_cast<std::int32_t>(set->bindings.size()),
                    count, selected, selected_word, std::string(picked).c_str());
                log_row(row);
                ++rows;

                std::int32_t shown = 0;
                for (auto const& binding : set->bindings)
                {
                    if (shown == 4 || rows >= Selector_Row_Budget)
                        break;
                    const std::string_view variable = variable_name(a_graph, binding.variableIndex);
                    char binding_row[320]{};
                    std::snprintf(binding_row, sizeof(binding_row),
                        "channel=settle kind=binding selector='%.64s' var=%d var-name='%.40s' mode=%d member-offset=0x%x",
                        name, binding.variableIndex, std::string(variable).c_str(),
                        static_cast<int>(binding.bindingMode), binding.memberOffset);
                    log_row(binding_row);
                    ++rows;
                    ++shown;
                }
            }

            // Bounded summary of every clip in the active set whose name mentions equip, so a
            // missing Mac_Equip is distinguishable from "the list was truncated".
            std::int32_t equip_clips = 0;
            std::int32_t listed = 0;
            for (std::int32_t i = 0; i < list->size() && listed < Equip_Clip_Row_Budget; ++i)
            {
                RE::hkbNode const* const node = list->data()[i].nodeClone ? list->data()[i].nodeClone :
                    list->data()[i].nodeTemplate;
                if (!node)
                    continue;
                char const* const name = node_name_of(node);
                const std::string_view view = name ? std::string_view{ name } : std::string_view{};
                if (view.empty() || !world_equip_contains_ci(view, "equip"))
                    continue;
                ++equip_clips;
                const std::uint8_t clone_state = read_at<std::uint8_t>(node, Node_Clone_State_Offset);
                char row[288]{};
                std::snprintf(row, sizeof(row), "channel=settle kind=equip-node name='%.96s' index=%d clone-state=%d",
                    name, i, static_cast<int>(clone_state));
                log_row(row);
                ++listed;
            }

            char summary[256]{};
            std::snprintf(summary, sizeof(summary),
                "channel=settle status=done active=%d selectors=%d bound-nodes=%d mace-nodes=%d equip-nodes=%d rows=%d",
                list->size(), manual, bound, mace_clips, equip_clips, rows);
            log_row(summary);
        }

        // v195: does hkbNodeInfo::behavior (+0x60) name the same graph the activation reports?
        //
        // v194 widened the watched set from the active list and it grew 3 -> 5, yet Mac_Equip
        // kept activating under graphs (0x185362c2070, 0x18536c73d70) that never joined. Two
        // readings are possible and they need different fixes:
        //   * the field really is the owner, and the node simply is not in the list at the instant
        //     we sample - a timing problem, fixed by sampling more often;
        //   * the field names something else (e.g. the graph that *references* the subgraph), and
        //     scanning the active list can never discover the identity the activation reports -
        //     a wrong-source problem, fixed by taking the identities from the activations.
        // This row prints both fields for every active node whose name carries a clip spelling the
        // caller asked about, so the two addresses can be compared directly.
        void log_node_behavior_fields(RE::hkbBehaviorGraph const& a_root, std::string_view a_needle,
            char const* a_tag)
        {
            RE::NodeList const* const list = a_root.activeNodes;
            if (!list || !list->data() || list->size() <= 0)
            {
                log_row(std::string("channel=node-behavior tag=") + a_tag + " status=no-active-nodes");
                return;
            }
            std::int32_t shown = 0;
            std::int32_t matched = 0;
            for (std::int32_t i = 0; i < list->size() && shown < 16; ++i)
            {
                RE::hkbNodeInfo const& entry = list->data()[i];
                RE::hkbNode const* const node = entry.nodeClone ? entry.nodeClone : entry.nodeTemplate;
                if (!node)
                    continue;
                char const* const name = node_name_of(node);
                const std::string_view view = name ? std::string_view{ name } : std::string_view{};
                if (view.empty() || !world_equip_contains_ci(view, a_needle))
                    continue;
                ++matched;
                char row[320]{};
                std::snprintf(row, sizeof(row),
                    "channel=node-behavior tag=%s index=%d name='%.64s' nodeInfo.behavior=%p nodeTemplate=%p nodeClone=%p",
                    a_tag, i, name, static_cast<void const*>(entry.behavior),
                    static_cast<void const*>(entry.nodeTemplate), static_cast<void const*>(entry.nodeClone));
                log_row(row);
                ++shown;
            }
            char summary[224]{};
            std::snprintf(summary, sizeof(summary),
                "channel=node-behavior tag=%s status=done active=%d matched=%d shown=%d",
                a_tag, list->size(), matched, shown);
            log_row(summary);
        }

        // Both hands, every frame, reporting only what moved. The v206 run opened its windows
        // from a hand snapshot taken on the close frame, and that snapshot was already stale: the
        // graph had finished 0->10->1 while the probe still printed `empty->empty`. A reader
        // cannot attribute an event to a hand from that, so the window samples the pair itself.
        void sample_hands(RE::Actor& a_actor)
        {
            State& s = state();
            Window& window = s.window;
            const HandObservation right = observe_hand(a_actor, WorldEquipHand::kRight);
            const HandObservation left = observe_hand(a_actor, WorldEquipHand::kLeft);
            const bool right_moved = !window.hand_known ||
                world_equip_kind_changed(window.last_right_kind, right.kind, window.last_right_form, right.form);
            const bool left_moved = !window.hand_known ||
                world_equip_kind_changed(window.last_left_kind, left.kind, window.last_left_form, left.form);
            if (!right_moved && !left_moved)
                return;
            const bool first = !window.hand_known;
            window.hand_known = true;
            window.last_right_kind = right.kind;
            window.last_left_kind = left.kind;
            window.last_right_type = right.weapon_type;
            window.last_left_type = left.weapon_type;
            window.last_right_form = right.form;
            window.last_left_form = left.form;
            ++window.hand_rows;
            char row[420]{};
            std::snprintf(row, sizeof(row),
                "channel=hands t=%lld ms right-kind=%s right-type=%d right-form=%08x right-ftype=%d right-name='%s' "
                "left-kind=%s left-type=%d left-form=%08x left-ftype=%d left-name='%s' first=%d",
                static_cast<long long>(window.elapsed_ms),
                world_equip_item_kind_name(right.kind), right.weapon_type, right.form, right.form_type, right.name.data(),
                world_equip_item_kind_name(left.kind), left.weapon_type, left.form, left.form_type, left.name.data(),
                first ? 1 : 0);
            log_row(row);
        }

        void open_window(std::int32_t a_previous_type, std::int32_t a_current_type,
            RE::FormID a_previous_weapon, RE::FormID a_current_weapon,
            WorldEquipHand a_hand = WorldEquipHand::kRight,
            WorldEquipItemKind a_previous_kind = WorldEquipItemKind::kWeapon,
            WorldEquipItemKind a_current_kind = WorldEquipItemKind::kWeapon)
        {
            State& s = state();
            // A window that is still running owns the event ring and the word baseline. The
            // v208 run opened 14 windows and closed 8: each new open cleared the ring and the
            // state trail of the window before it, so six transitions were recorded as `state`
            // changes with no events at all. Refuse the overlap and let the running window finish
            // instead; the dropped open is counted so the reader knows a transition was seen.
            if (s.window.active)
            {
                ++s.overlapped_opens;
                if (s.overlapped_opens <= 4)
                    logger::info("WORLD EQUIP actor={:08x} status=window-open-skipped reason=window-active "
                        "hand={} previous-kind={} current-kind={} elapsed={}ms skipped={}",
                        s.actor, world_equip_hand_name(a_hand), world_equip_item_kind_name(a_previous_kind),
                        world_equip_item_kind_name(a_current_kind),
                        static_cast<long long>(s.window.elapsed_ms), s.overlapped_opens);
                return;
            }
            s.window = Window{};
            s.window.active = true;
            s.window.opened = std::chrono::steady_clock::now();
            s.window.previous_type = a_previous_type;
            s.window.current_type = a_current_type;
            s.window.previous_weapon = a_previous_weapon;
            s.window.current_weapon = a_current_weapon;
            s.window.hand = a_hand;
            s.window.previous_kind = a_previous_kind;
            s.window.current_kind = a_current_kind;
            s.window.previous_form = a_previous_weapon;
            s.window.current_form = a_current_weapon;
            s.window.spell_or_torch = !world_equip_involves_weapon(a_previous_type, a_current_type);
            // Arm the event ring for this graph. Events before this point belong to whatever ran
            // earlier, so the ring is cleared rather than watermarked: unlike activations, a
            // dispatch has no stable pointer identity to scan back to.
            if (EventRing& ring = event_ring(); ring.installed)
            {
                ring.armed = true;
                ring.watch_graph = 0;
                ring.count = 0;
                ring.dropped = 0;
                ring.opened = s.window.opened;
            }
            // Establish the ring watermark. The activations already in the ring happened before
            // the equip was observed, so none of them may be attributed to this window. drain()
            // returns a copy rather than consuming the ring (clip_activate.cpp says so and
            // latest_for() depends on it), so the watermark is the newest existing clip pointer:
            // sample_activations() scans backwards and stops the moment it meets that pointer.
            if (oar::clip_activate::installed())
            {
                const std::vector<oar::clip_activate::Activation> ring = oar::clip_activate::drain();
                s.window.pre_window_ring = static_cast<std::uint32_t>(ring.size());
                if (!ring.empty())
                {
                    s.window.last_clip = ring.back().clip;
                    s.window.last_clip_valid = true;
                }
            }
            ++s.windows;
            const bool mace = world_equip_is_mace(a_current_type) || world_equip_is_mace(a_previous_type);
            logger::info("WORLD EQUIP actor={:08x} status=window-open trigger={} hand={} previous-type={} "
                "current-type={} previous-weapon={:08x} current-weapon={:08x} previous-kind={} current-kind={} "
                "window={}ms pre-window-ring={} event-capture={}",
                s.actor, mace ? "mace" : "other", world_equip_hand_name(a_hand), a_previous_type,
                a_current_type, a_previous_weapon, a_current_weapon,
                world_equip_item_kind_name(a_previous_kind), world_equip_item_kind_name(a_current_kind),
                static_cast<long long>(World_Equip_Window_Ms), s.window.pre_window_ring,
                event_ring().installed ? "on" : "absent");
        }

        // Emits every event the engine dispatched during the window, in order, with the id the
        // private graph's own table resolves it to. This is the channel that names the route:
        // the clip activations say what played, not which event produced it.
        void log_events(RE::hkbBehaviorGraph* a_graph)
        {
            State& s = state();
            Window& window = s.window;
            EventRing& ring = event_ring();
            if (!ring.installed)
            {
                if (!window.events_unavailable_logged)
                {
                    window.events_unavailable_logged = true;
                    log_row("channel=events status=unavailable reason=dispatch-hook-not-installed");
                }
                ring.armed = false;
                return;
            }
            const std::uintptr_t world_graph = reinterpret_cast<std::uintptr_t>(a_graph);
            std::size_t in_world = 0;
            std::size_t foreign = 0;
            for (std::size_t i = 0; i < ring.count; ++i)
            {
                WorldEquipEventRow const& row = ring.rows[i];
                const bool mine = world_graph != 0 && row.graph == world_graph;
                if (mine) ++in_world;
                else ++foreign;
                ++window.event_rows;
                char text[208]{};
                std::snprintf(text, sizeof(text),
                    "channel=events t=%lld ms seq=%zu id=%u(%s) graph=%p in-world-graph=%d",
                    static_cast<long long>(row.at_ms), i + 1, row.id,
                    world_equip_event_name(row.id), reinterpret_cast<void*>(row.graph), mine ? 1 : 0);
                log_row(text);
            }
            if (ring.dropped != 0)
            {
                char text[128]{};
                std::snprintf(text, sizeof(text), "channel=events status=truncated dropped=%zu cap=%zu",
                    ring.dropped, ring.rows.size());
                log_row(text);
            }
            char summary[160]{};
            std::snprintf(summary, sizeof(summary),
                "channel=events status=done total=%zu in-world-graph=%zu foreign=%zu dropped=%zu",
                ring.count, in_world, foreign, ring.dropped);
            log_row(summary);
            ring.armed = false;
            ring.count = 0;
            ring.dropped = 0;
        }

        void close_window(RE::hkbBehaviorGraph* a_graph)
        {
            State& s = state();
            Window& window = s.window;
            RE::NodeList const* const list = a_graph ? a_graph->activeNodes : nullptr;
            const std::int32_t active = list && list->data() ? list->size() : 0;
            logger::info("WORLD EQUIP actor={:08x} status=window-close hand={} previous-type={} current-type={} "
                "elapsed={}ms frames={} word-rows={} activation-rows={} event-rows={} hand-rows={} "
                "foreign-activations={} pre-window-ring={} draw-started-at={}ms draw-settled-at={}ms active={} rows={}",
                s.actor, world_equip_hand_name(window.hand), window.previous_type, window.current_type,
                static_cast<long long>(window.elapsed_ms),
                window.frames, window.word_rows, window.activation_rows, window.event_rows, window.hand_rows,
                window.foreign_activations,
                window.pre_window_ring, static_cast<long long>(window.draw_started_ms),
                static_cast<long long>(window.draw_settled_ms), active, window.lines);

            // v192: why the clip channel was quiet. `seen` is every Activate the detour passed
            // through; the three resolution counts say which field named the owning graph, and the
            // missed samples name clips that resolved to a different one. A run with seen>0,
            // via-character>0 and an empty watched ring means the filter compared the right kind
            // of pointer but the wrong value - which is a different bug from "no activation".
            if (oar::clip_activate::installed())
            {
                const oar::clip_activate::WatchDiagnostics diag = oar::clip_activate::watch_diagnostics();
                logger::info("WORLD EQUIP actor={:08x} status=clip-attribution seen={} ctx-field={} "
                    "via-character={} unresolved={} recorded={} recorded-dropped={}",
                    s.actor, diag.seen, diag.without_fallback, diag.via_character, diag.unresolved,
                    oar::clip_activate::drain_watched().size(), oar::clip_activate::watched_dropped());
            }
            oar::clip_activate::disarm_recording();
            log_events(a_graph);

            window.active = false;
            window.settle_logged = false;
            window.last_clip = nullptr;
            window.last_clip_valid = false;
        }
    }

    bool world_equip_probe_enabled()
    {
        return source_world_equip_probe();
    }

    void install_world_equip_probe()
    {
        State& s = state();
        if (s.installed)
            return;
        if (!source_world_equip_probe())
        {
            logger::info("WORLD EQUIP probe=off");
            return;
        }
        s.installed = true;
        const bool events = install_event_capture();
        logger::info("WORLD EQUIP probe=installed clip-channel={} event-channel={} window={}ms settle={}ms budget={}",
            oar::clip_activate::installed() ? "clip-activate-watch" : "absent",
            events ? "dispatch-58377" : "absent",
            static_cast<long long>(World_Equip_Window_Ms), static_cast<long long>(World_Equip_Settle_Ms),
            World_Equip_Line_Budget);
    }

    void sample_world_equip(RE::Actor& a_actor)
    {
        if (!world_equip_probe_enabled())
            return;

        State& s = state();
        const RE::FormID id = a_actor.GetFormID();
        if (s.actor != id)
        {
            s.actor = id;
            s.baseline_known = false;
            s.baseline_type = World_Equip_No_Weapon;
            s.baseline_weapon = 0;
            s.pre_panel_known = false;
            s.pre_panel_type = World_Equip_No_Weapon;
            s.pre_panel_weapon = 0;
            s.was_panel_open = false;
            s.window = Window{};
        }

        const bool panel_open = PanelMonitor::instance().is_menu_open();
        const auto [observed_type, observed_weapon] = right_hand_weapon(a_actor);
        const std::int32_t type = observed_type;
        const std::uint32_t weapon = observed_weapon;
        const HandObservation left = observe_hand(a_actor, WorldEquipHand::kLeft);

        if (!s.baseline_known)
        {
            s.baseline_known = true;
            s.baseline_type = type;
            s.baseline_weapon = weapon;
            s.baseline_left = left;
            logger::info("WORLD EQUIP actor={:08x} status=baseline type={} weapon={:08x} left-kind={} "
                "left-type={} left-form={:08x} panel-open={}",
                s.actor, type, weapon, world_equip_item_kind_name(left.kind), left.weapon_type,
                left.form, panel_open ? 1 : 0);
            s.was_panel_open = panel_open;
            if (panel_open)
            {
                s.pre_panel_known = true;
                s.pre_panel_type = type;
                s.pre_panel_weapon = weapon;
                s.pre_panel_left = left;
            }
            return;
        }

        // v188 fix: the panel is this mod's equipment UI, so the equip happens while it is open.
        // Capture the hand at open, and compare against it at close - that is the only instant
        // the world graph can be caught reconciling from what the panel left behind.
        if (panel_open && !s.was_panel_open)
        {
            s.pre_panel_known = true;
            s.pre_panel_type = type;
            s.pre_panel_weapon = weapon;
            s.pre_panel_left = left;
            logger::info("WORLD EQUIP actor={:08x} status=panel-open pre-type={} pre-weapon={:08x} "
                "pre-left-kind={} pre-left-type={} pre-left-form={:08x}",
                s.actor, type, weapon, world_equip_item_kind_name(left.kind), left.weapon_type, left.form);
        }
        const bool panel_closed = !panel_open && s.was_panel_open;
        s.was_panel_open = panel_open;

        if (panel_closed)
        {
            ++s.panel_closes;
            // Two cases, both of which must open a window:
            //   verified   - the hand at panel-open differed from the hand at close, so the panel
            //                is known to have changed equipment;
            //   unverified - no sample landed while the panel was open (the hook may not run under
            //                a paused menu), so "nothing changed" cannot be proven. The window is
            //                bounded, so opening it and reporting the gap is cheaper than missing
            //                the one transition this probe exists for.
            const bool right_changed = world_equip_panel_close_changed(s.pre_panel_known, s.pre_panel_type,
                s.pre_panel_weapon, type, weapon);
            // The left hand is compared the same way; a shield or torch swap is the route the
            // private graph could not resolve, so it has to arm its own window.
            const bool left_changed = s.pre_panel_known &&
                world_equip_kind_changed(s.pre_panel_left.kind, left.kind, s.pre_panel_left.form, left.form) &&
                (world_equip_kind_has_equip_event(s.pre_panel_left.kind) ||
                    world_equip_kind_has_equip_event(left.kind));
            const bool verified = right_changed || left_changed;
            ++s.close_windows;
            // The left-only case reports the left hand, so the header names the side that moved.
            // Without this the panel-close rows carried no hand at all, and the v206 run had to
            // infer the side from which change flag fired.
            const bool report_left = left_changed && !right_changed;
            const WorldEquipHand changed_hand = report_left ? WorldEquipHand::kLeft : WorldEquipHand::kRight;
            const WorldEquipItemKind previous_kind = report_left
                ? s.pre_panel_left.kind
                : (s.pre_panel_known ? s.pre_panel_left.kind : s.baseline_left.kind);
            const WorldEquipItemKind current_kind = report_left ? left.kind : left.kind;
            logger::info("WORLD EQUIP actor={:08x} status=window-open trigger=panel-close hand={} outcome={} "
                "pre-panel-known={} pre-type={} pre-weapon={:08x} now-type={} now-weapon={:08x} "
                "pre-left-kind={} now-left-kind={} right-changed={} left-changed={} window={}ms event-capture={}",
                s.actor, world_equip_hand_name(changed_hand), verified ? "verified-change" : "unverified",
                s.pre_panel_known ? 1 : 0,
                s.pre_panel_type, s.pre_panel_weapon, type, weapon,
                world_equip_item_kind_name(s.pre_panel_left.kind), world_equip_item_kind_name(left.kind),
                right_changed ? 1 : 0, left_changed ? 1 : 0,
                static_cast<long long>(World_Equip_Window_Ms), event_ring().installed ? "on" : "absent");
            if (report_left)
            {
                open_window(s.pre_panel_left.weapon_type, left.weapon_type, s.pre_panel_left.form, left.form,
                    WorldEquipHand::kLeft, previous_kind, current_kind);
            }
            else
            {
                open_window(s.pre_panel_known ? s.pre_panel_type : s.baseline_type, type,
                    s.pre_panel_known ? s.pre_panel_weapon : s.baseline_weapon, weapon,
                    WorldEquipHand::kRight, previous_kind, current_kind);
            }
            s.pre_panel_known = false;
        }

        const bool right_changed = type != s.baseline_type || weapon != s.baseline_weapon;
        const bool left_changed = world_equip_kind_changed(s.baseline_left.kind, left.kind,
            s.baseline_left.form, left.form);
        const WorldEquipArm arm = classify_world_equip_arm_hands(panel_open, s.baseline_known,
            right_changed, s.baseline_type, type, left_changed, s.baseline_left.kind, left.kind);
        switch (arm)
        {
        case WorldEquipArm::kArmed:
        {
            ++s.armed;
            // A left-only change reports the left hand, so the window header names the side that
            // actually moved. Before this the world arm only ever watched the right hand, which is
            // why a torch or shield placed in the left hand produced no window at all.
            const bool report_left = left_changed && !right_changed;
            if (report_left)
            {
                open_window(s.baseline_left.weapon_type, left.weapon_type, s.baseline_left.form, left.form,
                    WorldEquipHand::kLeft, s.baseline_left.kind, left.kind);
            }
            else
            {
                open_window(s.baseline_type, type, s.baseline_weapon, weapon, WorldEquipHand::kRight,
                    s.baseline_left.kind, left.kind);
            }
            break;
        }
        case WorldEquipArm::kPanelOpen:
            ++s.panel_skipped;
            break;
        case WorldEquipArm::kNotArmed:
            break;
        }

        // Baseline always follows the observed hand, so the next change is measured against the
        // last one seen rather than against a value that may be several frames stale.
        s.baseline_type = type;
        s.baseline_weapon = weapon;
        s.baseline_left = left;

        if (!s.window.active)
            return;

        RE::hkbBehaviorGraph* const graph = world_graph_of(a_actor);
        if (!graph)
        {
            log_row("status=window states=no-world-graph");
            close_window(nullptr);
            return;
        }

        s.window.elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - s.window.opened).count();
        ++s.window.frames;
        // v196: arm the recorder on the first frame and stop filtering by identity.
        //
        // Three schemes lost to the same ordering: the activation reveals the graph address, so a
        // filter decided before it cannot match. The set from the active list was the closest, but
        // v195 showed Mac_Equip sat at active index 0 only in the settle snapshot while its
        // activation had already happened. The volume makes filtering unnecessary - 26 Activate
        // calls across the whole six-second window - so the ring takes everything and the reader
        // picks by clip name.
        if (oar::clip_activate::installed() && s.window.frames == 1)
            oar::clip_activate::arm_recording();
        if (s.window.frames == 1)
        {
            char row[320]{};
            std::snprintf(row, sizeof(row),
                "status=window graph=%p vars=%d active=%d recording=%d", static_cast<void const*>(graph),
                graph->data && graph->data->stringData
                    ? static_cast<std::int32_t>(graph->data->stringData->variableNames.size()) : -1,
                graph->activeNodes && graph->activeNodes->data() ? graph->activeNodes->size() : 0,
                oar::clip_activate::recording_armed() ? 1 : 0);
            log_row(row);
        }
        sample_words(*graph);
        sample_activations();
        sample_hands(a_actor);

        // The draw itself. IsWeaponDrawn() collapses kWantToDraw/kDrawing into "not drawn", so a
        // window that sampled only that flag saw nothing until the clip had already finished - the
        // v190 run logged `state=sheathed` at t=0 and never another row. Read the raw WEAPON_STATE
        // instead and report every transition; the state value is the engine's own, so the reader
        // can see the whole want->drawing->drawn progression rather than one boolean edge.
        RE::WEAPON_STATE weapon_state = RE::WEAPON_STATE::kSheathed;
        if (RE::ActorState* const actor_state = a_actor.AsActorState())
            weapon_state = actor_state->GetWeaponState();
        const std::int32_t state_value = static_cast<std::int32_t>(weapon_state);
        if (!s.window.drawn_known || state_value != s.window.last_weapon_state)
        {
            const bool was_known = s.window.drawn_known;
            const std::int32_t previous = s.window.last_weapon_state;
            s.window.drawn_known = true;
            s.window.last_weapon_state = state_value;
            s.window.drawn = weapon_state == RE::WEAPON_STATE::kDrawn ||
                weapon_state == RE::WEAPON_STATE::kWantToSheathe ||
                weapon_state == RE::WEAPON_STATE::kSheathing;
            if (weapon_state == RE::WEAPON_STATE::kWantToDraw ||
                weapon_state == RE::WEAPON_STATE::kDrawing)
                s.window.draw_started_ms = s.window.elapsed_ms;
            if (weapon_state == RE::WEAPON_STATE::kDrawn)
                s.window.draw_settled_ms = s.window.elapsed_ms;
            char row[256]{};
            std::snprintf(row, sizeof(row),
                "channel=draw t=%lld ms weapon-state=%d (%s) previous=%d first=%d",
                static_cast<long long>(s.window.elapsed_ms), state_value, weapon_state_name(weapon_state),
                was_known ? previous : -1, was_known ? 0 : 1);
            log_row(row);
        }

        if (!s.window.settle_logged && world_equip_settle_passed(s.window.elapsed_ms))
        {
            s.window.settle_logged = true;
            s.window.draw_settled_ms = s.window.elapsed_ms;
            log_settle(*graph);
            // v195: the active list at this instant, with the owning graph the engine records for
            // each entry. Compare these addresses against the `graph=` on the clip rows and the
            // `graph=` on any clip-miss row: they answer whether nodeInfo.behavior can ever name
            // the identity an activation reports.
            log_node_behavior_fields(*graph, "equip", "settle");
        }
        // A second snapshot after the clip has entered. One instant was chosen from a wrong timing
        // assumption in the first run, so the window now samples twice and leaves the choice of
        // which one shows the commit to the reader.
        if (!s.window.settle_repeat_logged && world_equip_settle_repeat_passed(s.window.elapsed_ms))
        {
            s.window.settle_repeat_logged = true;
            log_row("channel=settle kind=repeat t=" + std::to_string(s.window.elapsed_ms) + " ms");
            log_settle(*graph);
            log_node_behavior_fields(*graph, "equip", "repeat");
        }
        if (world_equip_window_expired(s.window.elapsed_ms))
            close_window(graph);
    }
}
PLUGIN_NAMESPACE_END
