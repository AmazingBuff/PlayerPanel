//
// Created by AmazingBuff on 2026/12/01.
//
#include "animation/behavior_graph/panel_clip_projection.h"

#include "animation/behavior_graph/panel_clip_projection_policy.h"
#include "animation/behavior_graph/transition_parent_chain_policy.h"
#include "animation/oar/clip_activate.h"

#include "RE/B/BShkbAnimationGraph.h"
#include "RE/H/hkMemoryAllocator.h"
#include "RE/H/hkMemoryRouter.h"
#include "RE/H/hkaSkeleton.h"
#include "RE/H/hkbAnimationBindingSet.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbBehaviorGraphData.h"
#include "RE/H/hkbCharacterData.h"
#include "RE/H/hkbCharacterSetup.h"
#include "RE/H/hkbClipGenerator.h"
#include "RE/H/hkbProjectData.h"
#include "RE/H/hkbStateMachine.h"
#include "RE/H/hkbSymbolIdMap.h"
#include "RE/T/TESNPC.h"
#include "RE/T/TESRace.h"

#include <Windows.h>
#include <detours/detours.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <span>
#include <string>
#include <type_traits>
#include <utility>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph::panel_clip_projection
{
    namespace
    {
        constexpr std::uintptr_t Monitor_Tls_Rva = 0x31B1570;
        constexpr std::size_t Word_Array_Offset = 0x10;
        constexpr std::int32_t Setup_Bytes = 0x58;
        constexpr std::int32_t Start_State_Binding_Offset = 0x68 + 1; // AE stores member offsets one-based.
        constexpr std::size_t Capture_Limit = 24;
        constexpr std::size_t Name_Bytes = 256;
        constexpr std::uint8_t Update_Steps = 3;
        constexpr float Time_Step = 1.0f / 60.0f;
        constexpr std::array<std::uint8_t, 10> Native_Update_Entry{
            0x48, 0x89, 0x5C, 0x24, 0x10, 0x4C, 0x89, 0x44, 0x24, 0x18
        };

        using ConstructShell = RE::BShkbAnimationGraph* (*)(RE::BShkbAnimationGraph*, RE::Actor*, bool);
        using DestroyShell = void (*)(RE::BShkbAnimationGraph*);
        using ConstructSetup = RE::hkbCharacterSetup* (*)(RE::hkbCharacterSetup*);
        // v152: 58341 was assumed to be a deep `hkbBehaviorGraph` clone; the 1.6.1170 crash
        // proved otherwise (it drives 60121 -> 57620 with a null receiver). The projection now
        // reuses the G2-verified construct/load recipe (63555 + 63585) instead.
        using LoadGraph = bool (*)(RE::BShkbAnimationGraph*, const char*, bool);
        using BuildContext = void (*)(RE::hkbContext*, RE::hkbCharacter*, void*, void*, void*);
        using ActivateCharacter = void (*)(RE::hkbCharacter*);
        using DispatchEvent = void (*)(RE::hkbBehaviorGraph*, RE::hkbContext const&, RE::hkbEvent const*);
        using UpdateGraph = void (*)(RE::hkbBehaviorGraph*, RE::hkbContext&, float);
        using DeactivateGraph = void (*)(RE::hkbBehaviorGraph*, RE::hkbContext&);
        using UpdateActiveNodes = void (*)(RE::hkbBehaviorGraph*, RE::hkbContext&, void*);

        enum InputSlot : std::size_t
        {
            Sneak, Locomotion, Right_Type, Right_Equipped, Left_Type, Left_Equipped, Magic, Left_Magic, Right_Magic
        };
        constexpr std::array Input_Names{
            "iIsInSneak", "iSyncIdleLocomotion", "iRightHandType", "iRightHandEquipped", "iLeftHandType",
            "iLeftHandEquipped", "iMagicEquipped", "bMLh_Ready", "bMRh_Ready"
        };

        struct InputWord
        {
            std::int32_t index;
            std::int32_t value;
        };

        struct CapturedClip
        {
            std::array<char, Name_Bytes> name;
            RE::hkbClipGenerator const* clip;
            RE::hkbBehaviorGraph const* owner;
            std::uint16_t id;
        };

        struct Window
        {
            oar::clip_activate::ProjectionCapture capture;
            std::span<RE::hkbVariableValue const> source_words;
            std::span<RE::hkbVariableValue> private_words;
            std::array<InputWord, Input_Names.size()> inputs;
            std::array<CapturedClip, Capture_Limit> clips;
            std::size_t clip_count;
            std::uint32_t active_rebuilds;
            bool armed;
        };

        UpdateActiveNodes s_update_active_nodes = nullptr;
        std::uintptr_t s_update_address = 0;
        std::array<std::uint8_t, 5> s_update_patch{};
        thread_local Window* s_window = nullptr;

        class RebuildScope final
        {
        public:
            explicit RebuildScope(Window& window) noexcept { s_window = &window; }
            ~RebuildScope() { s_window = nullptr; }
            RebuildScope(RebuildScope const&) = delete;
            RebuildScope& operator=(RebuildScope const&) = delete;
        };

        class ScratchShell final
        {
        public:
            explicit ScratchShell(Window& window) : m_window(window)
            {
                static const REL::Relocation<ConstructShell> construct{ REL::ID(63555) };
                m_shell = construct(reinterpret_cast<RE::BShkbAnimationGraph*>(m_storage.data()), nullptr, false);
            }

            ~ScratchShell()
            {
                m_window.armed = false;
                RE::hkbBehaviorGraph* const graph = character().behaviorGraph.get();
                if (graph && graph->isActive && graph->activeNodes)
                {
                    static const REL::Relocation<DeactivateGraph> deactivate{ REL::ID(58331) };
                    deactivate(graph, context());
                }
                static const REL::Relocation<DestroyShell> destroy{ REL::ID(63556) };
                destroy(m_shell);
            }

            ScratchShell(ScratchShell const&) = delete;
            ScratchShell& operator=(ScratchShell const&) = delete;

            [[nodiscard]] RE::hkbCharacter& character() noexcept { return m_shell->characterInstance; }
            [[nodiscard]] RE::BShkbAnimationGraph& shell() noexcept { return *m_shell; }
            [[nodiscard]] bool isolated() const noexcept
            {
                return !m_shell->holder && !m_shell->behaviorGraph && !m_shell->characterInstance.world;
            }

            [[nodiscard]] RE::hkbContext& context()
            {
                // Native traversal temporarily stores a borrowed pointer map at +0x10.
                // v152: 58315 returns void and fills the caller's context (the verified
                // context_builder_t signature in independent_graph.cpp); the earlier
                // pointer-returning declaration read whatever happened to be in RAX.
                static const REL::Relocation<BuildContext> build{ REL::ID(58315) };
                RE::hkbContext& context = *reinterpret_cast<RE::hkbContext*>(m_context.data());
                build(std::addressof(context), &character(), nullptr, nullptr, nullptr);
                return context;
            }

        private:
            alignas(16) std::array<std::byte, sizeof(RE::BShkbAnimationGraph)> m_storage{};
            alignas(16) std::array<std::byte, sizeof(RE::hkbContext)> m_context{};
            Window& m_window;
            RE::BShkbAnimationGraph* m_shell;
        };

        template <class Type, std::size_t Size>
        bool machine_bytes(std::uintptr_t address, std::array<Type, Size> const& bytes) noexcept
        {
            return std::memcmp(reinterpret_cast<void const*>(address), bytes.data(), sizeof(bytes)) == 0;
        }

        std::string_view name_of(RE::hkStringPtr const& name) noexcept
        {
            char const* const value = name.c_str();
            return value ? std::string_view(value) : std::string_view{};
        }

        std::int32_t name_index(RE::hkArray<RE::hkStringPtr> const& names, std::string_view name) noexcept
        {
            if (!names.data() || names.size() <= 0 || names.size() > 0x8000) return -1;
            for (std::int32_t index = 0; index < names.size(); ++index)
                if (name_of(names[index]) == name) return index;
            return -1;
        }

        std::int32_t equip_event(RE::hkbBehaviorGraph const& graph) noexcept
        {
            const std::int32_t local = name_index(graph.data->stringData->eventNames, "WeapEquip");
            if (local < 0 || local >= graph.data->eventInfos.size()) return -1;
            RE::hkReferencedObject const* const map = graph.eventIDMap.get();
            if (!map) return local;
            const auto& external = static_cast<RE::hkbSymbolIdMap const&>(*map).internalToExternalMap;
            return external.data() && local < external.size() ? external[local] : -1;
        }

        template <class ValueSet>
        auto words_of(ValueSet& values) noexcept
        {
            using Array = RE::hkArray<RE::hkbVariableValue>;
            using WordArray = std::conditional_t<std::is_const_v<ValueSet>, Array const, Array>;
            using Bytes = std::conditional_t<std::is_const_v<ValueSet>, std::byte const, std::byte>;
            auto& words = *reinterpret_cast<WordArray*>(reinterpret_cast<Bytes*>(&values) + Word_Array_Offset);
            using Word = std::remove_pointer_t<decltype(words.data())>;
            return words.data() && words.size() > 0 && words.size() <= 0x8000
                ? std::span<Word>{ words.data(), static_cast<std::size_t>(words.size()) }
                : std::span<Word>{};
        }

        void write_inputs(Window const& window) noexcept
        {
            for (InputWord const& input : window.inputs)
                window.private_words[static_cast<std::size_t>(input.index)].i = input.value;
        }

        void update_active_nodes_thunk(RE::hkbBehaviorGraph* graph, RE::hkbContext& context, void* native_arg)
        {
            Window* const window = s_window;
            if (!window || graph != window->capture.root || context.character != window->capture.character)
            {
                s_update_active_nodes(graph, context, native_arg);
                return;
            }

            if (window->private_words.empty())
            {
                if (graph->isActive && graph->variableValueSet)
                {
                    const std::span<RE::hkbVariableValue> words = words_of(*graph->variableValueSet);
                    if (words.data() != window->source_words.data() &&
                        std::ranges::all_of(window->inputs, [words](InputWord const& input)
                        { return static_cast<std::size_t>(input.index) < words.size(); }))
                        window->private_words = words;
                }
                if (window->private_words.empty())
                {
                    window->capture.failure = "private-values-unavailable";
                    return;
                }
            }
            write_inputs(*window);
            ++window->active_rebuilds;
            s_update_active_nodes(graph, context, native_arg);
        }

        void capture_clip(void* state, RE::hkbClipGenerator const& clip, RE::hkbContext const& context) noexcept
        {
            Window& window = *static_cast<Window*>(state);
            if (!window.armed || clip.mode.get() != RE::hkbClipGenerator::kModeSinglePlay) return;
            if (window.clip_count == window.clips.size())
            {
                window.capture.failure = "capture-overflow";
                return;
            }
            char const* const name = clip.animationName.c_str();
            if (!name || !*name) return;
            std::size_t size = 0;
            while (size < Name_Bytes && name[size]) ++size;
            if (size == Name_Bytes)
            {
                window.capture.failure = "capture-name-too-long";
                return;
            }
            CapturedClip& item = window.clips[window.clip_count++];
            std::memcpy(item.name.data(), name, size + 1);
            item.clip = &clip;
            item.owner = context.behavior;
            item.id = clip.id;
        }

        bool init_private_setup(RE::hkbCharacter& character, RE::hkbCharacter const& source,
            RE::hkMemoryAllocator& heap)
        {
            RE::hkbCharacterSetup* const storage = static_cast<RE::hkbCharacterSetup*>(heap.BlockAlloc(Setup_Bytes));
            if (!storage) return false;
            static const REL::Relocation<ConstructSetup> construct{ REL::ID(59477) };
            RE::hkbCharacterSetup* const setup = construct(storage);
            setup->memSizeAndFlags = Setup_Bytes;
            character.setup.reset(setup);
            setup->RemoveReference();

            RE::hkbCharacterSetup const& original = *source.setup;
            setup->animationSkeleton = original.animationSkeleton;
            setup->animationBindingSet = original.animationBindingSet;
            setup->data = original.data;
            setup->unscaledAnimationSkeleton = original.unscaledAnimationSkeleton;
            // CommonLib forward-declares the mapper. Its Havok reference is an opaque pointer to a refcounted object.
            using MapperRefs = RE::hkArray<RE::hkRefPtr<RE::hkReferencedObject const>>;
            auto const& original_mappers = reinterpret_cast<MapperRefs const&>(original.retargetingSkeletonMappers);
            auto& private_mappers = reinterpret_cast<MapperRefs&>(setup->retargetingSkeletonMappers);
            private_mappers.resize(original_mappers.size());
            for (std::int32_t i = 0; i < original_mappers.size(); ++i)
                private_mappers[i] = original_mappers[i];
            character.animationBindingSet = source.animationBindingSet;
            character.projectData = source.projectData;
            return true;
        }

        bool selected_start(RE::hkbNodeInfo const& parent, RE::hkbNodeInfo const& child,
            RE::hkbBehaviorGraph const* owner, std::string_view driver) noexcept
        {
            static const std::uintptr_t vtable = RE::VTABLE_hkbStateMachine[0].address();
            if (!owner || !owner->data || !owner->data->stringData || parent.behavior != owner || !parent.nodeClone ||
                *reinterpret_cast<std::uintptr_t const*>(parent.nodeClone) != vtable)
                return false;
            const auto& machine = static_cast<RE::hkbStateMachine const&>(*parent.nodeClone);
            const std::int32_t state_index = machine.currentStateIndexAndEntered >> 1;
            if (!machine.isActive || machine.currentStateID != 0 || machine.startStateID != 0 ||
                state_index >= machine.states.size() || !machine.variableBindingSet)
                return false;
            RE::hkbStateMachine::StateInfo const* const state = machine.states[state_index];
            if (!state || (state->unk58 != child.nodeTemplate && state->unk58 != child.nodeClone)) return false;
            const auto& names = owner->data->stringData->variableNames;
            for (auto const& binding : machine.variableBindingSet->bindings)
                if (binding.memberOffset == Start_State_Binding_Offset && binding.variableIndex >= 0 &&
                    binding.variableIndex < names.size() && binding.bindingMode == RE::hkbVariableBindingSet::BindingMode::kGet &&
                    name_of(names[binding.variableIndex]) == driver)
                    return true;
            return false;
        }

        RE::hkbNode const* standing_branch(std::span<RE::hkbNodeInfo const> nodes, ParentChainTopology const& path,
            RE::hkbBehaviorGraph const* owner) noexcept
        {
            const std::span edges{ path.edges.data(), path.edge_count };
            for (ParentChainEdge const& edge : edges)
            {
                RE::hkbNodeInfo const& posture = nodes[edge.parent];
                if (!selected_start(posture, nodes[static_cast<std::size_t>(edge.child)], owner, Input_Names[Sneak])) continue;
                for (ParentChainEdge const& incoming : edges)
                    if (incoming.child == edge.parent && selected_start(nodes[incoming.parent], posture, owner, Input_Names[Locomotion]))
                        return posture.nodeClone;
            }
            return nullptr;
        }

        bool collect_standing_clips(RE::hkbBehaviorGraph const& graph, std::span<CapturedClip const> clips,
            UniqueBase& base, std::uint32_t actor_id, std::uint64_t request, std::string_view phase, unsigned step)
        {
            if (clips.empty()) return true;
            RE::NodeList const* const active = graph.activeNodes;
            const auto* const children = reinterpret_cast<RE::hkArray<std::int32_t> const*>(graph.activeNodesChildrenIndices.get());
            if (!active || !active->data() || active->size() <= 0 || std::cmp_greater(active->size(), Parent_Chain_Active_Node_Limit) ||
                !children || !children->data() || children->size() <= 0 || std::cmp_greater(children->size(), Parent_Chain_Child_Index_Limit))
                return false;

            const std::span nodes{ active->data(), static_cast<std::size_t>(active->size()) };
            const std::span child_indices{ children->data(), static_cast<std::size_t>(children->size()) };
            std::array<ParentChainChildRange, Parent_Chain_Active_Node_Limit> ranges;
            for (std::size_t i = 0; i < nodes.size(); ++i)
            {
                // AE NodeInfo stores child count at +0x70 and the first child index at +0x74.
                std::array<std::int32_t, 2> native_range;
                std::memcpy(native_range.data(), &nodes[i].unk70, sizeof(native_range));
                ranges[i] = { native_range[1], native_range[0] };
            }
            for (CapturedClip const& clip : clips)
            {
                auto const found = std::ranges::find_if(nodes, [&clip](RE::hkbNodeInfo const& node)
                { return node.nodeClone == clip.clip && node.behavior == clip.owner && node.nodeClone->id == clip.id; });
                if (found == nodes.end()) continue;
                const ParentChainTopology path = trace_parent_chain({ ranges.data(), nodes.size() }, child_indices,
                    static_cast<std::size_t>(found - nodes.begin()));
                if (path.status != ParentChainStatus::e_ok) return false;
                RE::hkbNode const* const posture = standing_branch(nodes, path, clip.owner);
                if (!posture) continue;
                base.consider(clip.name.data());
                logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase={} step={} base='{}' "
                    "node='{}' node-id={} owner='{}' owner-address={} posture-node='{}' standing-state=0",
                    actor_id, request, phase, step, clip.name.data(), name_of(found->nodeClone->name), clip.id,
                    name_of(clip.owner->name), static_cast<void const*>(clip.owner), name_of(posture->name));
            }
            return true;
        }
    }

    void install()
    {
        if (s_update_address) return;
        if (REL::Module::get().version() != SKSE::RUNTIME_SSE_1_6_1170)
        {
            logger::warn("PANEL CLIP PROJECTION hooks=unavailable reason=unsupported-runtime");
            return;
        }

        const std::uintptr_t address = REL::ID(60079).address();
        if (!machine_bytes(address, Native_Update_Entry))
        {
            logger::warn("PANEL CLIP PROJECTION hooks=unavailable reason=update-active-nodes-entry");
            return;
        }
        std::string error;
        if (!oar::clip_activate::install(&error, true))
        {
            logger::warn("PANEL CLIP PROJECTION hooks=unavailable reason={}", error);
            return;
        }

        s_update_active_nodes = reinterpret_cast<UpdateActiveNodes>(address);
        LONG result = DetourTransactionBegin();
        if (result == NO_ERROR)
        {
            result = DetourUpdateThread(GetCurrentThread());
            if (result == NO_ERROR)
                result = DetourAttach(reinterpret_cast<PVOID*>(&s_update_active_nodes),
                    reinterpret_cast<PVOID>(&update_active_nodes_thunk));
            if (result == NO_ERROR) result = DetourTransactionCommit();
            else DetourTransactionAbort();
        }
        if (result != NO_ERROR)
        {
            logger::warn("PANEL CLIP PROJECTION hooks=unavailable reason=update-active-nodes-detour code={}", result);
            return;
        }
        std::memcpy(s_update_patch.data(), reinterpret_cast<void const*>(address), s_update_patch.size());
        s_update_address = address;
        logger::info("PANEL CLIP PROJECTION hooks=installed activate-route={}", oar::clip_activate::projection_route());
    }

    std::string standing_equip_base(RE::BShkbAnimationGraph const& source, int weapon_type,
        std::uint32_t actor_id, std::uint64_t request)
    {
        const auto fallback = [&](std::string_view reason, std::string_view detail = {}) -> std::string
        {
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} posture=standing phase=equip "
                "outcome=fallback reason={} detail='{}'", actor_id, request, reason, detail);
            return {};
        };
        const std::string_view route = oar::clip_activate::projection_route();
        if (!s_update_address || !machine_bytes(s_update_address, s_update_patch) || route.empty())
            return fallback("hooks-unavailable-or-changed");
        if (s_window) return fallback("nested-request");

        RE::hkMemoryRouter* const router = RE::hkMemoryRouter::GetInstancePtr();
        const auto* const monitor_slot = reinterpret_cast<std::uint32_t const*>(REL::Module::get().base() + Monitor_Tls_Rva);
        if (!router || !router->Heap || !TlsGetValue(*monitor_slot)) return fallback("havok-thread-unavailable");

        RE::hkbCharacter const& original = source.characterInstance;
        RE::hkbBehaviorGraph const* const source_graph = original.behaviorGraph.get();
        RE::hkbCharacterSetup const* const setup = original.setup.get();
        RE::hkaSkeleton const* const skeleton = setup ? setup->animationSkeleton.get() : nullptr;
        if (!source_graph || !source_graph->rootGenerator || !source_graph->data || !source_graph->data->stringData ||
            !source_graph->variableValueSet || !original.projectData || !skeleton || !setup->data ||
            (!original.animationBindingSet && !setup->animationBindingSet) || !skeleton->referencePose.data() ||
            skeleton->bones.size() <= 0 || skeleton->referencePose.size() != skeleton->bones.size())
            return fallback("source-project-unavailable");

        Window window{};
        window.capture.state = &window;
        window.capture.observe = &capture_clip;
        window.source_words = words_of(*static_cast<RE::hkbVariableValueSet const*>(source_graph->variableValueSet.get()));
        RE::hkbBehaviorGraphData const& data = *source_graph->data;
        std::int32_t source_sneak = 0;
        for (std::size_t i = 0; i < Input_Names.size(); ++i)
        {
            const std::int32_t index = name_index(data.stringData->variableNames, Input_Names[i]);
            if (index < 0 || index >= data.variableInfos.size() || static_cast<std::size_t>(index) >= window.source_words.size())
                return fallback("input-unavailable", Input_Names[i]);
            const RE::hkbVariableInfo::VariableType type = data.variableInfos[index].m_type.get();
            if (type < RE::hkbVariableInfo::VARIABLE_TYPE_BOOL || type > RE::hkbVariableInfo::VARIABLE_TYPE_INT32 ||
                ((i == Right_Type || i == Right_Equipped) && type == RE::hkbVariableInfo::VARIABLE_TYPE_BOOL))
                return fallback("input-type", Input_Names[i]);
            const std::int32_t word = window.source_words[static_cast<std::size_t>(index)].i;
            const std::int32_t observed = type == RE::hkbVariableInfo::VARIABLE_TYPE_BOOL ? (word & 0xFF) != 0 : word;
            if (i == Sneak) source_sneak = observed;
            window.inputs[i] = { index, i < Right_Type ? 0 : i < Left_Type ? weapon_type : observed };
        }

        RebuildScope rebuild_scope(window);
        oar::clip_activate::ProjectionScope clip_scope(window.capture);
        ScratchShell scratch(window);
        RE::hkbCharacter& character = scratch.character();
        if (!scratch.isolated() || !character.eventQueue || !character.worldFromModel ||
            character.eventQueue.get() == original.eventQueue.get() || character.worldFromModel == original.worldFromModel)
            return fallback("private-character-unavailable");

        // v152: the G2-verified construct/load recipe replaces the unverified 58341 clone.
        // 63585 takes a NUL-terminated full project path and resolves it against the global
        // hkbProjectData registry. v153: the single `behaviorPath + projectName` candidate was
        // rejected in game (detail='DefaultFemale'), because the source's stringData behavior
        // path is empty and projectName is extension-less. The race fields the 2026-10-24
        // loader audit registered are now tried first, in the same order and with the same
        // bounded budget, and a rejected candidate unwinds to a bare shell.
        const RE::hkbProjectData* const project = original.projectData.get();
        const RE::hkbProjectStringData* const strings = project ? project->stringData.get() : nullptr;
        const char* const behavior_path = strings && !strings->behaviorPath.empty() ? strings->behaviorPath.c_str() : "";
        const std::string source_project_name = source.projectName.c_str();

        std::array<std::pair<char const*, std::string>, 4> tries{};
        std::size_t try_count = 0;
        const auto push_try = [&tries, &try_count](char const* origin, char const* value)
        {
            if (!value || !*value || try_count == tries.size()) return;
            for (std::size_t existing = 0; existing < try_count; ++existing)
                if (tries[existing].second == value) return;
            tries[try_count++] = { origin, std::string(value) };
        };

        const RE::Actor* const holder = source.holder;
        const RE::TESRace* race = nullptr;
        std::size_t sex = 0;
        if (holder && holder->GetActorBase())
        {
            if (const RE::TESNPC* const npc = holder->GetActorBase()->As<RE::TESNPC>())
                sex = npc->GetSex() == RE::SEX::kFemale ? 1u : 0u;
            race = holder->GetRace();
        }
        if (race)
        {
            push_try("race-bg-model", race->behaviorGraphs[sex].model.c_str());
            push_try("race-project-name", race->behaviorGraphProjectNames[sex].c_str());
            push_try("race-root-name", race->rootBehaviorGraphNames[sex].c_str());
        }
        std::string rebuilt(behavior_path);
        if (!rebuilt.empty() && rebuilt.back() != '\\' && rebuilt.back() != '/') rebuilt += '\\';
        rebuilt += source_project_name;
        push_try("string-data-rebuilt", rebuilt.c_str());
        logger::info("PANEL CLIP PROJECTION actor={:08x} request={} posture=standing phase=paths sex={} "
            "behavior-path='{}' project-name='{}' candidates={}", actor_id, request, sex, behavior_path,
            source_project_name, try_count);

        static const REL::Relocation<LoadGraph> load_project{ REL::ID(63585) };
        bool loaded = false;
        for (std::size_t index = 0; index < try_count && !loaded; ++index)
        {
            loaded = load_project(&scratch.shell(), tries[index].second.c_str(), false);
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} posture=standing phase=load-try {}/{} "
                "source={} path='{}' outcome={}", actor_id, request, index + 1, try_count,
                tries[index].first, tries[index].second, loaded ? "accepted" : "rejected");
        }
        if (!loaded) return fallback("project-load-unavailable", source_project_name);

        RE::hkbBehaviorGraph* const graph = character.behaviorGraph.get();
        if (!graph || graph == source_graph) return fallback("loaded-graph-unavailable");
        if (!graph->rootGenerator || graph->rootGenerator.get() == source_graph->rootGenerator.get() ||
            graph->isActive || graph->activeNodes)
            return fallback("loaded-graph-not-private");
        const std::int32_t event_id = equip_event(*graph);
        if (event_id < 0) return fallback("weapequip-unavailable");
        if (!init_private_setup(character, original, *router->Heap)) return fallback("private-setup-unavailable");

        window.capture.character = &character;
        window.capture.root = graph;
        logger::info("PANEL CLIP PROJECTION actor={:08x} request={} posture=standing phase=setup source-sneak={} "
            "source-graph={} private-graph={} private-character={} private-event-queue={} project={} activate-route={}",
            actor_id, request, source_sneak, static_cast<void const*>(source_graph), static_cast<void const*>(graph),
            static_cast<void const*>(&character), static_cast<void const*>(character.eventQueue.get()),
            static_cast<void const*>(original.projectData.get()), route);

        static const REL::Relocation<ActivateCharacter> activate{ REL::ID(58453) };
        activate(&character);
        if (!window.capture.failure.empty()) return fallback(window.capture.failure, "setup");
        if (!graph->isActive || !graph->activeNodes || !character.poseLocal || window.active_rebuilds == 0)
            return fallback("private-activation-incomplete");

        write_inputs(window);
        const auto readback = [&window](InputSlot input)
        { return window.private_words[static_cast<std::size_t>(window.inputs[input].index)].i; };
        logger::info("PANEL CLIP PROJECTION actor={:08x} request={} posture=standing phase=dispatch event=WeapEquip id={} "
            "sneak={} locomotion={} right-type={} right-equipped={} left-type={} left-equipped={} magic={} left-ready={} right-ready={}",
            actor_id, request, event_id, readback(Sneak), readback(Locomotion), readback(Right_Type), readback(Right_Equipped),
            readback(Left_Type), readback(Left_Equipped), readback(Magic), readback(Left_Magic), readback(Right_Magic));

        RE::hkbEvent event{};
        event.id = static_cast<RE::hkbEventBase::SystemEventIDs>(event_id);
        static const REL::Relocation<DispatchEvent> dispatch{ REL::ID(58377) };
        static const REL::Relocation<UpdateGraph> update{ REL::ID(58329) };
        UniqueBase base;
        std::size_t checked = 0;
        const auto collect = [&](std::string_view phase, unsigned step)
        {
            const std::span clips{ window.clips.data() + checked, window.clip_count - checked };
            checked = window.clip_count;
            return collect_standing_clips(*graph, clips, base, actor_id, request, phase, step);
        };
        window.armed = true;
        dispatch(graph, scratch.context(), &event);
        if (!window.capture.failure.empty()) return fallback(window.capture.failure, "dispatch");
        if (!collect("dispatch", 0)) return fallback("active-topology-unavailable", "dispatch");

        const std::uint32_t after_dispatch = window.active_rebuilds;
        graph->updateActiveNodes = true;
        for (unsigned step = 1; step <= Update_Steps; ++step)
        {
            write_inputs(window);
            update(graph, scratch.context(), Time_Step);
            if (!window.capture.failure.empty()) return fallback(window.capture.failure, "update");
            if (!collect("update", step)) return fallback("active-topology-unavailable", "update");
        }
        if (window.active_rebuilds == after_dispatch) return fallback("active-list-not-rebuilt");
        if (base.ambiguous()) return fallback("ambiguous-base");
        if (base.name().empty()) return fallback("no-standing-equip-activation");
        return std::string(base.name());
    }
}
PLUGIN_NAMESPACE_END
