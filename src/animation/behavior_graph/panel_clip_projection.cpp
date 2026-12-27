//
// Created by AmazingBuff on 2026/12/01.
//
#include "animation/behavior_graph/panel_clip_projection.h"

#include "animation/behavior_graph/domain_sync_policy.h"
#include "animation/behavior_graph/child_sync_probe.h"
#include "animation/behavior_graph/pre_action_context_policy.h"
#include "animation/behavior_graph/panel_clip_projection_policy.h"
#include "animation/behavior_graph/transition_parent_chain_policy.h"
#include "animation/readable_memory.h"
#include "animation/oar/clip_activate.h"
#include "animation/settings.h"

#include "RE/B/BShkbAnimationGraph.h"
#include "RE/B/BSTArray.h"
#include "RE/H/hkContainerAllocators.h"
#include "RE/H/hkMemoryAllocator.h"
#include "RE/H/hkMemoryRouter.h"
#include "RE/H/hkaSkeleton.h"
#include "RE/H/hkbAnimationBindingSet.h"
#include "RE/H/hkbBlendingTransitionEffect.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbBehaviorGraphData.h"
#include "RE/H/hkbCharacterData.h"
#include "RE/H/hkbCharacterSetup.h"
#include "RE/H/hkbClipGenerator.h"
#include "RE/H/hkbProjectData.h"
#include "RE/H/hkbStateMachine.h"
#include "RE/H/hkbSymbolIdMap.h"
#include "RE/H/hkbVariableBindingSet.h"
#include "RE/Offsets_VTABLE.h"
#include "RE/T/TESNPC.h"
#include "RE/T/TESObjectARMO.h"
#include "RE/T/TESObjectWEAP.h"
#include "RE/T/TESRace.h"
#include "RE/U/UI.h"

#include <Windows.h>
#include <detours/detours.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <cstdio>
#include <chrono>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph::panel_clip_projection
{
    namespace
    {
        constexpr std::uintptr_t Monitor_Tls_Rva = 0x31B1570;
        constexpr std::size_t Word_Array_Offset = 0x10;
        constexpr std::int32_t Start_State_Binding_Offset = 0x68 + 1; // AE stores member offsets one-based.
        constexpr std::size_t Capture_Limit = 24;
        constexpr std::size_t Name_Bytes = 256;
        // v155 game run: the walk rejected BillyysGroup_Root (an hkbStateMachine) with
        // reason=child-limit. hkbStateMachine::GetChildren (0xAD86D0) enumerates every
        // state's child generator when kActiveOnly is clear, so a large state machine
        // legitimately returns far more than the original 512-entry ceiling. The walk
        // still has to see all of them - window.authored is what private_active_nodes
        // uses to reject an active node that still points at a shared template - so the
        // per-node ceiling is raised and the observed maximum is logged instead.
        constexpr std::size_t Authored_Node_Limit = 262144;
        constexpr std::int32_t Authored_Child_Limit = 32768;
        constexpr std::size_t Queue_Header_Bytes = 0x21;
        constexpr std::size_t State_Machine_Current_State_Id_Offset = 0x80;
        constexpr std::size_t State_Machine_States_Offset = 0x90;
        constexpr std::size_t State_Machine_State_Count_Offset = 0x98;
        constexpr std::size_t State_Machine_Current_State_Index_Offset = 0x102;
        constexpr std::size_t State_Info_State_Id_Offset = 0x68;
        constexpr std::size_t State_Info_Read_Bytes = 0x70;
        constexpr std::size_t Max_Private_Binding_Count = 4096;
        constexpr std::size_t Max_Generic_Context_Details = 32;
        // v200: 63602's internal zero-time update plus the explicit step, sampled at every
        // boundary inside the first drive. Four snapshots cover the recipe: before the pipeline
        // call, after its internal zero-time pass returns, after the explicit 63587, and after
        // 63581. A fifth is the post-loop sample the older rows already print.
        constexpr std::size_t Substep_Sample_Limit = 8;
        constexpr std::size_t Children_Slot = 9;
        constexpr std::size_t Clone_Slot = 0xC;
        constexpr std::size_t Sync_Slot = 0x19;
        constexpr std::uintptr_t Graph_Update_Rva = 0xAB1890;
        constexpr std::uint8_t Update_Steps = 3;
        constexpr unsigned Readied_Prime_Steps = 60;
        constexpr float Time_Step = 1.0f / 60.0f;
        constexpr std::array<std::uint8_t, 10> Native_Update_Entry{
            0x48, 0x89, 0x5C, 0x24, 0x10, 0x4C, 0x89, 0x44, 0x24, 0x18
        };
        constexpr std::array<std::uint8_t, 16> Native_Graph_Update_Entry{
            0x48, 0x8B, 0xC4, 0x55, 0x56, 0x48, 0x81, 0xEC, 0xA8, 0x00, 0x00, 0x00, 0x48, 0x83, 0x7A, 0x08
        };
        constexpr std::array<std::uint8_t, 10> Bindings_Entry{
            0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
        };
        constexpr std::array<std::uint8_t, 6> Default_Update_Entry{ 0x48, 0x83, 0x49, 0x30, 0x01, 0xC3 };
        constexpr std::array<std::uint8_t, 13> Shared_Clone_Entry{
            0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xC6, 0x41, 0x42, 0x03
        };
        constexpr std::array<std::uint8_t, 11> Conditional_Clone_Entry{
            0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x83, 0x79, 0x10, 0x00
        };
        constexpr std::array<std::uint8_t, 16> Mirror_Clone_Entry{
            0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x41, 0x10, 0x48, 0x8B, 0xD9, 0x48, 0x85, 0xC0
        };
        constexpr std::array<std::uint8_t, 5> Allocating_Clone_Entry{ 0x48, 0x89, 0x5C, 0x24, 0x08 };

        using ConstructShell = RE::BShkbAnimationGraph* (*)(RE::BShkbAnimationGraph*, RE::Actor*, bool);
        using DestroyShell = void (*)(RE::BShkbAnimationGraph*);
        using LoadGraph = bool (*)(RE::BShkbAnimationGraph*, const char*, bool);
        using BuildContext = void (*)(RE::hkbContext*, RE::hkbCharacter*, void*, void*, void*);
        using ActivateCharacter = void (*)(RE::hkbCharacter*);
        using DispatchEvent = void (*)(RE::hkbBehaviorGraph*, RE::hkbContext const&, RE::hkbEvent const*);
        using UpdateGraph = void (*)(RE::hkbBehaviorGraph*, RE::hkbContext&, float);
        using UpdateActiveNodes = void (*)(RE::hkbBehaviorGraph*, RE::hkbContext&, void*);
        using CloneNode = RE::hkbNode* (*)(RE::hkbNode*, RE::hkbBehaviorGraph*);
        using SyncBindings = bool (*)(RE::hkbBindable*, RE::hkbContext const&, bool);
        using UpdateNode = void (*)(RE::hkbNode*, RE::hkbContext const&, float);
        // v158: the G2-verified per-frame recipe operates on the outer
        // BShkbAnimationGraph shell, not the inner hkbBehaviorGraph. 63587 is the
        // engine's complete wrapper (context build, preupdate, behavior update, event
        // drain, pose apply, generation bookkeeping); 63602 is the per-graph pipeline
        // pass; 63581 is the sampling branch generation entry.
        using EngineUpdateWrapper = void (*)(RE::BShkbAnimationGraph*, void*, std::uintptr_t);
        using FramePipeline = void (*)(RE::BShkbAnimationGraph*, RE::BShkbAnimationGraph*);
        using SamplingBranch = void (*)(RE::BShkbAnimationGraph*, std::uint16_t);

        struct CloneEntry
        {
            std::uintptr_t clone_rva;
            std::uint64_t copy_id;
            std::uint16_t bytes;
        };

        constexpr std::array<CloneEntry, 12> Guarded_Clones{{
            { 0xAB2160, 0, 0 }, { 0xACCE30, 0, 0 }, { 0xAEAF10, 0, 0 },
            { 0xAEBAB0, 59602, 0x60 }, { 0xAF02D0, 59731, 0xB0 }, { 0xAF6E20, 59777, 0x60 },
            { 0xAF9380, 59793, 0x60 }, { 0xAFA210, 59813, 0x58 }, { 0xAFBA10, 59842, 0x58 },
            { 0xAFC270, 59847, 0x68 }, { 0xAFC9D0, 59857, 0x90 }, { 0xAFCCC0, 59863, 0xA0 }
        }};

        // AE 1.6.1170 stock slot-12 entries that unconditionally allocate and tail-call a copy constructor.
        constexpr std::array<std::uintptr_t, 60> Allocating_Clones{
            0xACE3B0, 0xAD8E50, 0xAE79D0, 0xAE93D0, 0xAE9920, 0xAEA760, 0xAEB430, 0xAEBD60,
            0xAEC490, 0xAEC6B0, 0xAEC8E0, 0xAECB30, 0xAECD90, 0xAED2E0, 0xAED720, 0xAEE6C0,
            0xAEF270, 0xAEF800, 0xAEFFC0, 0xAF1250, 0xAF5930, 0xAF5C70, 0xAF63C0, 0xAF76E0,
            0xAF9800, 0xAFA410, 0xAFAB90, 0xAFCF10, 0xAFD750, 0xAFEA30, 0xAFED00, 0xAFEEE0,
            0xAFF2D0, 0xB00140, 0xB015A0, 0xB02990, 0xB946B0, 0xB95530, 0xB960F0, 0xB96B70,
            0xB97670, 0xB97FB0, 0xB98C20, 0xB990D0, 0xB999E0, 0xB99D20, 0xB9A230, 0xB9A7D0,
            0xB9AC70, 0xB9B2B0, 0xB9B660, 0xB9B8A0, 0xB9BBB0, 0xB9BEB0, 0xB9D640, 0xB9E590,
            0xB9E970, 0xB9EFB0, 0xB9F2B0, 0xB9F6A0
        };

        template <class Function>
        struct NativeHook
        {
            Function chain{};
            std::uintptr_t address{};
            std::array<std::uint8_t, 5> patch{};
        };

        enum InputSlot : std::size_t
        {
            Sneak, Locomotion, Right_Type, Right_Equipped, Left_Type, Left_Equipped, Magic, Left_Magic, Right_Magic,
            In_Move_Template
        };
        constexpr std::array Input_Names{
            "iIsInSneak", "iSyncIdleLocomotion", "iRightHandType", "iRightHandEquipped", "iLeftHandType",
            "iLeftHandEquipped", "iMagicEquipped", "bMLh_Ready", "bMRh_Ready", "bIsInMT"
        };

        struct InputWord
        {
            std::int32_t index;
            std::int32_t value;
        };

        using oar::clip_activate::PlaybackSample;

        struct PlaybackTrace
        {
            PlaybackSample before;
            PlaybackSample after;
            std::optional<PlaybackSample> first;
            std::optional<PlaybackSample> third;
            RE::hkbNode const* authored{};
            bool kept{};
            bool retired{};
        };

        struct CapturedClip
        {
            std::array<char, Name_Bytes> name;
            RE::hkbClipGenerator const* clip;
            RE::hkbBehaviorGraph const* owner;
            std::uint16_t id;
            PlaybackTrace* trace{};
        };

        struct ActiveIdentity
        {
            RE::hkbNode const* authored;
            RE::hkbBehaviorGraph const* owner;
            bool operator==(ActiveIdentity const&) const = default;
        };

        struct Window
        {
            oar::clip_activate::ProjectionCapture capture;
            RE::hkbBehaviorGraph const* source_graph;
            RE::hkMemoryAllocator* heap;
            std::unordered_set<RE::hkbNode const*> authored;
            std::span<RE::hkbVariableValue const> source_words;
            std::span<RE::hkbVariableValue> private_words;
            std::span<std::int32_t const> generic_words;
            std::span<std::uint8_t const> generic_writable;
            std::span<std::uint8_t const> generic_bool;
            bool generic_context{};
            std::array<InputWord, Input_Names.size()> inputs;
            std::array<CapturedClip, Capture_Limit> clips;
            std::size_t clip_count;
            // Allocate once outside Activate, only for detailed dispatch diagnostics.
            std::unique_ptr<std::array<PlaybackTrace, Capture_Limit>> playback;
            std::size_t dispatch_count{};
            bool dispatching{};
            std::uint32_t active_rebuilds;
            bool armed;
            // v157 diagnostics: capture_clip runs for every clip the private graph touches.
            // capture_calls counts every invocation once armed; single_play_calls counts the
            // ones that passed the mode gate (v204: single-play or looping, see mode_gate).
            // Together they separate "no clip was activated at all" from "clips activated but
            // were filtered out". The field keeps its historical name because every archived
            // log is read through it.
            std::size_t capture_calls;
            std::size_t single_play_calls;
            // 2026-12-08 retest: the v157/v158/v173/v174 runs all ended at
            // `capture-calls=1 single-play=0`, which says a clip reached the callback and was
            // stopped by the mode gate but never which clip. Keep the names seen before the
            // gate so the next run can tell "Mac_Equip arrived with a foreign mode" from
            // "some other clip arrived".
            std::array<char, Name_Bytes * 4> prefilter_names;
            std::size_t prefilter_used;
            std::size_t prefilter_count;
            // 2026-12-08 run1: the mace reached the callback (captured-names showed
            // Animations\Mac_Equip.hkx) but single-play stayed 0, so the mode value is the one
            // datum still missing. Record the mode of the first four clips that hit the
            // pre-filter, in the same order as the names.
            std::array<std::int32_t, 4> prefilter_modes;
            // v204: which PlaybackMode values the capture gate accepts. Carried on the window
            // because capture_clip is a static callback reached through the OAR projection hook.
            CaptureModeGate mode_gate;
        };

        NativeHook<UpdateActiveNodes> s_rebuild;
        NativeHook<SyncBindings> s_bindings;
        NativeHook<UpdateNode> s_default_update;
        NativeHook<UpdateGraph> s_linked_update;
        std::array<NativeHook<CloneNode>, Guarded_Clones.size()> s_clones;
        std::uintptr_t s_behavior_vtable = 0;
        std::uintptr_t s_reference_vtable = 0;
        std::uintptr_t s_reference_pose_vtable = 0;
        bool s_installed = false;
        thread_local Window* s_window = nullptr;

        struct BoundedActiveNodes
        {
            RE::hkbNodeInfo const* data{};
            std::size_t count{};
            std::vector<RE::hkbNodeInfo> items;
            bool container_ok{};
            bool entries_safe{};
        };

        BoundedActiveNodes read_generic_active_nodes(RE::hkbBehaviorGraph const& graph);
        bool generic_private_active_nodes(Window const& window, RE::hkbBehaviorGraph const& graph);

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
            ScratchShell(Window& window, std::uint32_t actor, std::uint64_t request) :
                m_window(window), m_actor(actor), m_request(request)
            {
                static const REL::Relocation<ConstructShell> construct{ REL::ID(63555) };
                m_shell = construct(reinterpret_cast<RE::BShkbAnimationGraph*>(m_storage.data()), nullptr, false);
                // v157 diagnostics: the v156 log showed the same private-character address in
                // all three requests while private-graph differed. This line and the one in
                // ~ScratchShell decide whether the optional reused one stack slot or three
                // separate shells were really constructed.
                logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=shell this={} storage={}",
                    m_actor, m_request, static_cast<void const*>(this), static_cast<void const*>(m_storage.data()));
            }

            ~ScratchShell()
            {
                logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=shell-destroy this={}",
                    m_actor, m_request, static_cast<void const*>(this));
                m_window.armed = false;
                RE::hkbBehaviorGraph* const outer_graph = m_shell->behaviorGraph;
                const bool stop = outer_graph && outer_graph == m_window.capture.root &&
                    outer_graph == character().behaviorGraph.get() && outer_graph->isActive && outer_graph->activeNodes;
                if (outer_graph && !stop)
                {
                    // 63556 unconditionally calls Deactivate when +208 is set.
                    // Drop that owned reference on a cold exit. The inner reference stays with 63556.
                    m_shell->behaviorGraph = nullptr;
                    outer_graph->RemoveReference();
                }
                static const REL::Relocation<DestroyShell> destroy{ REL::ID(63556) };
                destroy(m_shell);
                logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=cleanup path={} outer-graph={}",
                    m_actor, m_request, stop ? "active-stop" : "cold-release", static_cast<void const*>(outer_graph));
            }

            ScratchShell(ScratchShell const&) = delete;
            ScratchShell& operator=(ScratchShell const&) = delete;

            [[nodiscard]] RE::hkbCharacter& character() noexcept { return m_shell->characterInstance; }
            [[nodiscard]] RE::BShkbAnimationGraph& shell() noexcept { return *m_shell; }
            [[nodiscard]] bool isolated() const noexcept
            {
                return !m_shell->holder && !m_shell->physicsWorld && !m_shell->characterInstance.world;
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
            std::uint32_t m_actor;
            std::uint64_t m_request;
        };

        template <class Type, std::size_t Size>
        bool machine_bytes(std::uintptr_t address, std::array<Type, Size> const& bytes) noexcept
        {
            return std::memcmp(reinterpret_cast<void const*>(address), bytes.data(), sizeof(bytes)) == 0;
        }

        template <class Function, std::size_t Size>
        bool prepare_hook(NativeHook<Function>& hook, std::uintptr_t address, std::array<std::uint8_t, Size> const& prefix)
        {
            if (!machine_bytes(address, prefix)) return false;
            hook.address = address;
            hook.chain = reinterpret_cast<Function>(address);
            return true;
        }

        template <class Function>
        LONG attach(NativeHook<Function>& hook, Function thunk)
        {
            return DetourAttach(reinterpret_cast<PVOID*>(&hook.chain), reinterpret_cast<PVOID>(thunk));
        }

        template <class Function>
        void record_patch(NativeHook<Function>& hook)
        {
            std::memcpy(hook.patch.data(), reinterpret_cast<void const*>(hook.address), hook.patch.size());
        }

        template <class Function>
        bool hook_intact(NativeHook<Function> const& hook) noexcept
        {
            return machine_bytes(hook.address, hook.patch);
        }

        std::uintptr_t node_vtable(RE::hkbBindable const& node) noexcept
        {
            return *reinterpret_cast<std::uintptr_t const*>(&node);
        }

        bool shared_wrapper(RE::hkbBindable const& node) noexcept
        {
            const std::uintptr_t vtable = node_vtable(node);
            return vtable == s_reference_vtable || vtable == s_behavior_vtable || vtable == s_reference_pose_vtable;
        }

        bool has_bindings(RE::hkbBindable const& node) noexcept
        {
            return (node.variableBindingSet && !node.variableBindingSet->bindings.empty()) || !node.cachedBindables.empty();
        }

        bool scratch_context(RE::hkbContext const& context) noexcept
        {
            return s_window && context.character && context.character == s_window->capture.character &&
                context.character->behaviorGraph.get() == s_window->capture.root;
        }

        bool oar_code(std::uintptr_t address) noexcept
        {
            HMODULE owner = nullptr;
            const HMODULE oar = GetModuleHandleW(L"OpenAnimationReplacer.dll");
            return oar && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(address), &owner) && owner == oar;
        }

        void linked_update_thunk(RE::hkbBehaviorGraph* graph, RE::hkbContext& context, float timestep)
        {
            if (scratch_context(context) && context.behavior && graph != s_window->capture.root) return;
            s_linked_update.chain(graph, context, timestep);
        }

        bool sync_bindings_thunk(RE::hkbBindable* node, RE::hkbContext const& context, bool activation)
        {
            if (scratch_context(context) && shared_wrapper(*node))
            {
                // The authored wrappers have no runtime bindings. AC1660 would still fill
                // their shared cache on first use, so leave that callback to world traversal.
                if (has_bindings(*node))
                    s_window->capture.failure = "shared-wrapper-bindings";
                return false;
            }
            return s_bindings.chain(node, context, activation);
        }

        void default_update_thunk(RE::hkbNode* node, RE::hkbContext const& context, float timestep)
        {
            if (scratch_context(context) && shared_wrapper(*node)) return;
            s_default_update.chain(node, context, timestep);
        }

        template <std::size_t Index>
        RE::hkbNode* clone_thunk(RE::hkbNode* node, RE::hkbBehaviorGraph* graph)
        {
            if (!s_window || !graph || graph != s_window->capture.root) return s_clones[Index].chain(node, graph);
            constexpr CloneEntry entry = Guarded_Clones[Index];
            if constexpr (entry.copy_id == 0)
            {
                // The private forward map owns the returned reference. AB7090 releases
                // its values without requiring a clone-state write on the shared wrapper.
                node->AddReference();
                return node;
            }
            else
            {
                using CopyNode = RE::hkbNode* (*)(RE::hkbNode*, RE::hkbNode const*);
                static const REL::Relocation<CopyNode> copy{ REL::ID(entry.copy_id) };
                // The native Clone contract allocates this exact size on the Havok heap.
                RE::hkbNode* const storage = static_cast<RE::hkbNode*>(s_window->heap->BlockAlloc(entry.bytes));
                storage->memSizeAndFlags = entry.bytes;
                return copy(storage, node);
            }
        }

        template <std::size_t... Index>
        constexpr auto make_clone_thunks(std::index_sequence<Index...>) noexcept
        {
            return std::array<CloneNode, sizeof...(Index)>{ &clone_thunk<Index>... };
        }

        constexpr auto Clone_Thunks = make_clone_thunks(std::make_index_sequence<Guarded_Clones.size()>{});

        bool shared_callbacks_intact() noexcept
        {
            const std::uintptr_t base = REL::Module::get().base();
            auto const* const graph = reinterpret_cast<std::uintptr_t const*>(s_behavior_vtable);
            auto const* const reference = reinterpret_cast<std::uintptr_t const*>(s_reference_vtable);
            auto const* const pose = reinterpret_cast<std::uintptr_t const*>(s_reference_pose_vtable);
            const auto plain_lifecycle = [base](std::uintptr_t const* slots)
            {
                return slots[4] == base + 0xAB7D00 && slots[5] == base + 0xAB7E10 &&
                    slots[6] == base + 0xAB7D80 && slots[7] == base + 0xAB7D10;
            };
            const std::uintptr_t linked_update = s_linked_update.address ? s_linked_update.address : base + Graph_Update_Rva;
            return graph[4] == base + 0xAB1780 && graph[5] == linked_update &&
                graph[6] == base + 0xAB1F30 && graph[7] == base + 0xAB1F70 &&
                machine_bytes(base + Graph_Update_Rva, Native_Graph_Update_Entry) &&
                plain_lifecycle(reference) && reference[Sync_Slot] == base + 0xACCE90 &&
                // 1.6.1170 slot 25 of VTABLE_hkbReferencePoseGenerator is 0xAC1C60 (ID 58538).
                // v154 shipped 58533 (0xAC1B10, the graph vtable's slot 19) and the self-check
                // rejected every install with reason=shared-node-callbacks.
                plain_lifecycle(pose) && pose[Sync_Slot] == REL::ID(58538).address() &&
                graph[Clone_Slot] == s_clones[0].address && reference[Clone_Slot] == s_clones[1].address &&
                pose[Clone_Slot] == s_clones[2].address;
        }

        struct AuthoredChild
        {
            RE::hkbNode const* node;
            std::uint64_t flags;
        };

        struct ChildArray
        {
            AuthoredChild* data;
            std::int32_t size;
            std::uint32_t capacity_and_flags;
        };

        struct ChildCollector
        {
            ChildArray* children;
            std::uint64_t flags;
        };

        static_assert(sizeof(AuthoredChild) == 0x10 && sizeof(ChildArray) == 0x10 && sizeof(ChildCollector) == 0x10);

        class AuthoredChildren final
        {
        public:
            AuthoredChildren() = default;
            ~AuthoredChildren()
            {
                if ((m_children.capacity_and_flags & 0x80000000) == 0)
                {
                    const auto capacity = static_cast<std::int32_t>(m_children.capacity_and_flags & 0x3FFFFFFF);
                    RE::hkContainerHeapAllocator::GetSingleton()->BufFree(m_children.data, capacity * sizeof(AuthoredChild));
                }
            }

            AuthoredChildren(AuthoredChildren const&) = delete;
            AuthoredChildren& operator=(AuthoredChildren const&) = delete;

            [[nodiscard]] bool collect(RE::hkbNode const& node, std::uintptr_t address)
            {
                using GetChildren = void (*)(RE::hkbNode const*, unsigned, ChildCollector*);
                m_children.size = 0;
                ChildCollector collector{ &m_children, 0 };
                reinterpret_cast<GetChildren>(address)(&node, 0, &collector);
                return m_children.size >= 0 && m_children.size <= Authored_Child_Limit;
            }

            [[nodiscard]] std::span<AuthoredChild const> items() const noexcept
            {
                return { m_children.data, static_cast<std::size_t>(m_children.size) };
            }

        private:
            ChildArray m_children{ nullptr, 0, 0x80000000 };
        };

        bool within(REL::Segment const& segment, std::uintptr_t address, std::size_t bytes) noexcept
        {
            return address >= segment.address() && bytes <= segment.size() && address - segment.address() <= segment.size() - bytes;
        }

        std::string_view name_of(RE::hkStringPtr const& name) noexcept;

        struct AuthoredRejection
        {
            const RE::hkbNode* node;
            std::uintptr_t clone;
            std::string_view reason;
        };

        std::optional<AuthoredRejection> preflight_authored(Window& window, RE::hkbNode const& root)
        {
            const REL::Module& module = REL::Module::get();
            const REL::Segment code = module.segment(REL::Segment::textx);
            const REL::Segment read_only = module.segment(REL::Segment::rdata);
            const std::uintptr_t base = module.base();
            AuthoredChildren children;
            std::unordered_set<std::uintptr_t> inspected_vtables;
            std::vector<RE::hkbNode const*> pending{ &root };
            window.authored.insert(&root);
            std::int32_t widest_children = 0;
            RE::hkbNode const* widest_node = nullptr;
            for (std::size_t i = 0; i < pending.size(); ++i)
            {
                RE::hkbNode const& node = *pending[i];
                const std::uintptr_t vtable = node_vtable(node);
                if (!within(read_only, vtable, (Clone_Slot + 1) * sizeof(void*)))
                    return AuthoredRejection{ &node, 0, "non-native-vtable" };
                auto const* const slots = reinterpret_cast<std::uintptr_t const*>(vtable);
                const std::uintptr_t clone = slots[Clone_Slot];
                if (node.cloneState.get() == RE::hkbNode::CloneState::kClone)
                    return AuthoredRejection{ &node, clone, "runtime-clone-in-authored-tree" };
                if (shared_wrapper(node) && has_bindings(node))
                    return AuthoredRejection{ &node, clone, "shared-node-bindings" };
                if (inspected_vtables.insert(vtable).second)
                {
                    const std::uintptr_t clone_rva = clone - base;
                    const bool guarded = std::ranges::any_of(Guarded_Clones, [clone_rva](CloneEntry const& entry)
                    { return entry.clone_rva == clone_rva; });
                    if (!guarded && (!std::ranges::binary_search(Allocating_Clones, clone_rva) ||
                        !machine_bytes(clone, Allocating_Clone_Entry)))
                        return AuthoredRejection{ &node, clone, "unverified-clone" };
                    if (!within(code, slots[Children_Slot], 8))
                        return AuthoredRejection{ &node, clone, "non-native-children" };
                    const auto children_target = reinterpret_cast<std::uintptr_t>(
                        DetourCodeFromPointer(reinterpret_cast<void*>(slots[Children_Slot]), nullptr));
                    if (!within(code, children_target, 1))
                        return AuthoredRejection{ &node, clone, "intercepted-children" };
                }
                if (!children.collect(node, slots[Children_Slot]))
                    return AuthoredRejection{ &node, clone, "child-limit" };
                if (children.items().size() > static_cast<std::size_t>(widest_children))
                {
                    widest_children = static_cast<std::int32_t>(children.items().size());
                    widest_node = &node;
                }
                for (AuthoredChild const& child : children.items())
                {
                    if (!child.node || !window.authored.insert(child.node).second) continue;
                    if (pending.size() == Authored_Node_Limit)
                        return AuthoredRejection{ &node, clone, "node-limit" };
                    pending.push_back(child.node);
                }
            }
            logger::info("PANEL CLIP PROJECTION phase=authored-walk outcome=complete nodes={} widest-children={} "
                "widest-node='{}'", window.authored.size(), widest_children,
                widest_node ? name_of(widest_node->name) : std::string_view{});
            return std::nullopt;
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

        EquipmentHands read_equipment_hands(std::array<std::uint32_t, 2> const& forms)
        {
            EquipmentHands hands{};
            for (std::size_t hand = 0; hand < forms.size(); ++hand)
            {
                const std::uint32_t id = forms[hand];
                if (!id) continue;
                using Type = GraphHandType;
                Type type = Type::e_unavailable;
                const RE::TESForm* const form = RE::TESForm::LookupByID(id);
                if (form)
                {
                    if (const RE::TESObjectWEAP* const weapon = form->As<RE::TESObjectWEAP>())
                    {
                        const RE::WEAPON_TYPE weapon_type = weapon->GetWeaponType();
                        if (weapon_type == RE::WEAPON_TYPE::kCrossbow) type = Type::e_crossbow;
                        else if (weapon_type <= RE::WEAPON_TYPE::kStaff) type = static_cast<Type>(weapon_type);
                    }
                    else if (form->Is(RE::FormType::Spell) || form->Is(RE::FormType::Scroll)) type = Type::e_magic;
                    else if (form->Is(RE::FormType::Light)) type = Type::e_torch;
                    else if (const RE::TESObjectARMO* const armor = form->As<RE::TESObjectARMO>(); armor && armor->IsShield())
                        type = Type::e_shield;
                }
                hands[hand] = { id, type };
            }
            return graph_hands(hands);
        }

        std::int32_t equip_event(RE::hkbBehaviorGraph const& graph, std::string_view name) noexcept
        {
            const std::int32_t local = name_index(graph.data->stringData->eventNames, name);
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
            {
                if (input.index < 0) continue;
                window.private_words[static_cast<std::size_t>(input.index)].i = input.value;
            }
            if (!window.generic_context || window.generic_words.empty() ||
                window.generic_words.size() != window.private_words.size() ||
                window.generic_writable.size() != window.private_words.size() ||
                window.generic_bool.size() != window.private_words.size())
                return;
            for (std::size_t index = 0; index < window.private_words.size(); ++index)
            {
                if (!window.generic_writable[index]) continue;
                const std::int32_t value = window.generic_words[index];
                window.private_words[index].i = window.generic_bool[index] ?
                    (value != 0 ? 1 : 0) :
                    value;
            }
        }

        bool private_runtime(Window const& window, RE::hkbBehaviorGraph const& graph) noexcept
        {
            RE::hkbBehaviorGraph const& source = *window.source_graph;
            return graph.activeNodes && graph.activeNodes != source.activeNodes &&
                (!source.activeNodes || graph.activeNodes->data() != source.activeNodes->data() || !graph.activeNodes->data()) &&
                graph.activeNodeTemplateToIndexMap && graph.activeNodeTemplateToIndexMap != source.activeNodeTemplateToIndexMap &&
                graph.activeNodesChildrenIndices && graph.activeNodesChildrenIndices != source.activeNodesChildrenIndices &&
                graph.nodeTemplateToCloneMap && graph.nodeTemplateToCloneMap != source.nodeTemplateToCloneMap &&
                graph.nodeCloneToTemplateMap && graph.nodeCloneToTemplateMap != source.nodeCloneToTemplateMap &&
                (!graph.stateListenerTemplateToCloneMap || graph.stateListenerTemplateToCloneMap != source.stateListenerTemplateToCloneMap);
        }

        bool private_active_nodes(Window const& window, RE::hkbBehaviorGraph const& graph) noexcept
        {
            if (!private_runtime(window, graph) || graph.activeNodes->size() <= 0 ||
                std::cmp_greater(graph.activeNodes->size(), Parent_Chain_Active_Node_Limit))
                return false;
            for (RE::hkbNodeInfo const& item : *graph.activeNodes)
            {
                if (!item.nodeClone || !item.nodeTemplate || !item.behavior) return false;
                if (shared_wrapper(*item.nodeClone)) continue;
                if (window.authored.contains(item.nodeClone) || (window.source_graph->activeNodes &&
                    std::ranges::any_of(*window.source_graph->activeNodes, [&item](RE::hkbNodeInfo const& source)
                    { return source.nodeClone == item.nodeClone; })))
                    return false;
            }
            return true;
        }

        void update_active_nodes_thunk(RE::hkbBehaviorGraph* graph, RE::hkbContext& context, void* native_arg)
        {
            Window* const window = s_window;
            if (!window || graph != window->capture.root || context.character != window->capture.character)
            {
                s_rebuild.chain(graph, context, native_arg);
                return;
            }

            if (window->private_words.empty())
            {
                if (graph->isActive && graph->variableValueSet && private_runtime(*window, *graph))
                {
                    const std::span<RE::hkbVariableValue> words = words_of(*graph->variableValueSet);
                    if (words.data() != window->source_words.data() &&
                        std::ranges::all_of(window->inputs, [words](InputWord const& input)
                        { return input.index < 0 || static_cast<std::size_t>(input.index) < words.size(); }))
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
            s_rebuild.chain(graph, context, native_arg);
            if (window->capture.failure.empty())
            {
                const bool active_nodes_ok = window->generic_context ?
                    generic_private_active_nodes(*window, *graph) :
                    private_active_nodes(*window, *graph);
                if (!active_nodes_ok)
                    window->capture.failure = "active-runtime-not-private";
            }
        }

        // Bounded append: stops at the last usable byte so the field is always NUL-terminated.
        void append_prefilter_name(Window& window, char const* text) noexcept
        {
            while (*text && window.prefilter_used + 1 < window.prefilter_names.size())
                window.prefilter_names[window.prefilter_used++] = *text++;
            window.prefilter_names[window.prefilter_used] = '\0';
        }

        PlaybackSample* capture_clip(void* state, RE::hkbClipGenerator const& clip, RE::hkbContext const& context) noexcept
        {
            Window& window = *static_cast<Window*>(state);
            if (!window.armed) return nullptr;
            // A repeated activation breaks continuity even if the allocator reused
            // the same address and the new node happens to have the same ID.
            if (window.playback)
                for (CapturedClip const& prior : std::span{ window.clips.data(), window.clip_count })
                    if (prior.trace && prior.clip == &clip) prior.trace->retired = true;
            ++window.capture_calls;
            // Record the name before the mode gate. The gate is what every failed mace run
            // stopped at, so the name is the one datum that separates "the wrong clip" from
            // "the right clip with the wrong mode". Bounded to four entries with a ';'
            // separator; the summary line prints the whole field.
            if (char const* const pre = clip.animationName.c_str(); pre && *pre &&
                window.prefilter_count < window.prefilter_modes.size())
            {
                if (window.prefilter_count) append_prefilter_name(window, ";");
                append_prefilter_name(window, pre);
                window.prefilter_modes[window.prefilter_count++] = clip.mode.get();
            }
            // v204: accept the authored equip modes. The standing selectors mark dagger/axe/
            // mace/2HC/bow clips MODE_LOOPING and only the crossbow MODE_SINGLE_PLAY, so the old
            // single-play-only rule rejected every common weapon while letting the crossbow
            // through. The standing parent chain and the unique-candidate rule do the real
            // filtering; user-controlled and ping-pong stay out.
            if (!capture_accepts_mode(window.mode_gate, clip.mode.get())) return nullptr;
            ++window.single_play_calls;
            if (window.clip_count == window.clips.size())
            {
                window.capture.failure = "capture-overflow";
                return nullptr;
            }
            char const* const name = clip.animationName.c_str();
            if (!name || !*name) return nullptr;
            std::size_t size = 0;
            while (size < Name_Bytes && name[size]) ++size;
            if (size == Name_Bytes)
            {
                window.capture.failure = "capture-name-too-long";
                return nullptr;
            }
            CapturedClip& item = window.clips[window.clip_count++];
            std::memcpy(item.name.data(), name, size + 1);
            item.clip = &clip;
            item.owner = context.behavior;
            item.id = clip.id;
            if (!window.playback || !window.dispatching) return nullptr;
            item.trace = &(*window.playback)[window.clip_count - 1];
            item.trace->before = oar::clip_activate::read_playback(clip);
            return &item.trace->after;
        }

        RE::hkbAnimationBindingSet const* binding_set(RE::hkbCharacter const& character) noexcept        {
            if (character.animationBindingSet) return character.animationBindingSet.get();
            return character.setup ? character.setup->animationBindingSet.get() : nullptr;
        }

        // v230: one authoritative acceptance rule, taken from what the world side actually does.
        //
        // The 2026-12-13 world run for a sword->staff equip activated three clips in the SAME
        // frame: StaffRight_Equip.hkx, MLh_Equip.hkx and MRh_and_MLh_Equip.hkx. The panel captured
        // the same three and then reported ambiguous-base, which is the wrong conclusion - the
        // world does not pick one by name. What was taken to separate them is which branch each
        // clip hangs under and which state each ancestor machine currently sits in:
        // Magic_Equip_Behavior was measured in state 8 (StaffRight_Equip_State) while
        // MRh_Equip_State is state 9. A clip is therefore a candidate exactly when the enclosing
        // state machines have selected the children on a path to it. (The 23:55 session below
        // showed that state 8 blends the other two in, so the rule selects all three; v232 tells
        // them apart by the length of the chain.)
        //
        // This subsumes the earlier heuristics (the Default_Behavior/sneak/locomotion walks and
        // their flat-branch fallback): they were approximating "the machine is on this branch"
        // without reading the machine. It is also authoritative in the other direction - a
        // candidate whose machine sits elsewhere is rejected even if its clip name looks right.
        //
        // v231: that rule also demanded machine->isActive and a selected branch on every path,
        // and it rejected every clip it saw. The 2026-12-13 22:39 session failed all 14 requests
        // - seven Magic_Equip staff equips, six Unequip staff removals and one
        // MagicForceEquipRight - each as no-standing-equip-activation or
        // no-standing-unequip-activation, while the magic-equip-machine row showed the six-state
        // machine in state 8 with StaffRight_Equip_MovingBlend picked, the sm row showed its
        // parent Default_Behavior active, and Default_Behavior's recorded trail runs 0 -> 11 -> 2
        // on the equips. That log says which machine sat where but not which term rejected: the
        // only isActive it printed is Default_Behavior's, and no row printed a clip's chain. The
        // HKX audit (build/hkx-audit/0_master_v3.txt, dedupe mode) shows what the rule
        // was up against: every clip the staff equips captured is one object under that one
        // machine, and StaffRight_Equip.hkx is a single object referenced from state 8 and from
        // state 12. Two things follow. One selected path is enough: the clip is one object, and
        // the parent that holds it reads its output, so a clip that a leaving state references as
        // well is still output through the current state (the live chains of the 23:55 session
        // each showed one parent, so the second one is authored and not yet observed). And
        // isActive cannot separate clips under one machine: it reads the same for all of them, and
        // in this graph it is the source of an output binding (Magic_Equip_State/mg writes
        // IsEquipping, Magic_Unequip_State/mg writes IsUnequipping; 1082 such bindings
        // graph-wide, and the C-G3B audit found those pulses are outputs), so it is read for the
        // log only.
        //
        // v232: the 23:55 session (2026-12-13) answered what the v230 log could not. Seven
        // requests - four staff equips, three removals - failed alike, every machine on every
        // chain read isActive=1, and Magic_Equip_Behavior sat in state 8 holding
        // StaffRight_Equip_MovingBlend. Each clip was cut off by Default_Behavior: in state 11
        // with Magic_EquipModifierGenerator picked, its child on the chain being
        // DefaultBlendResetTransition (removals: state 13, Magic_UnequipModifierGenerator picked,
        // child DefaultBlendTransition). The project measured this shape on 2026-11-20 with the
        // v115 parent-chain probe: while a transition blends, the child a state machine has on
        // the chain is the active transition effect and the state's generator hangs under it;
        // from the second step on the machine points at the generator directly. The panel
        // collects on the frame the event is dispatched, so it always meets the transition.
        // machine_selection now takes as selected a child that is a blending transition leading
        // to the state's generator, or one that the state's generator follows from in the chain.
        //
        // That selects three clips for one staff equip. State 8's generator is a blender (HKX
        // audit): a manual selector on iLeftHandType, and a blend of StaffRight_Equip.hkx (bone
        // weights 99) with a state machine (bone weights 97). In the live chains the sub-machines
        // that hold MLh_Equip.hkx and MRh_and_MLh_Equip.hkx hang below it as well, so all three
        // are output. The chains differ in length: 4, 5 and 7 state machines from the top. The
        // shallowest selected path names the base, a clip on a deeper one is logged and left out,
        // and a tie at the shallowest depth stays ambiguous-base. This matches what the world side
        // measured, StaffRight_Equip.hkx for the equip and MRh_and_MLh_Unequip.hkx for the
        // removal (docs/diagnostics/world-staff-crossbow-20261213/README.md, section 7.1).
        struct MachineSelection
        {
            bool is_machine{ false };
            bool selected{ false };
            bool active{ false };
            std::int32_t current{ -1 };
            std::int32_t index{ -1 };
            std::int32_t states{ 0 };
            RE::hkbNode const* picked{ nullptr };
            enum class Match : std::uint8_t { e_none, e_template, e_clone, e_transition, e_below };
            Match match{ Match::e_none };
        };

        // The two shapes a state machine's child takes while a transition is in flight (v232):
        // the child is the active blending transition and the state's generator is its
        // destination, or the generator simply follows from the child in the chain.
        MachineSelection::Match transition_match(std::span<RE::hkbNodeInfo const> nodes, std::size_t child,
            RE::hkbNode const* generator, ParentChainTopology const* path) noexcept
        {
            static const std::uintptr_t blend_vtable = RE::VTABLE_hkbBlendingTransitionEffect[0].address();
            RE::hkbNode const* const node = nodes[child].nodeClone;
            if (node && *reinterpret_cast<std::uintptr_t const*>(node) == blend_vtable &&
                static_cast<RE::hkbBlendingTransitionEffect const*>(node)->toGenerator == generator)
                return MachineSelection::Match::e_transition;
            if (!path) return MachineSelection::Match::e_none;
            for (std::size_t i = 0; i < nodes.size(); ++i)
            {
                if (!path->path[i] || (nodes[i].nodeTemplate != generator && nodes[i].nodeClone != generator))
                    continue;
                if (chain_reaches(*path, child, i)) return MachineSelection::Match::e_below;
            }
            return MachineSelection::Match::e_none;
        }

        // What the node at `parent`, when it is a state machine, currently does with the node at
        // `child`. Selected when the machine's state holds that child: clones are made lazily, so
        // the state may hold the child's template or its clone, and either is a match. While a
        // transition blends the child is the transition instead (see transition_match). A machine
        // parked on another state cannot contribute output for this clip, whatever the clip is
        // named.
        MachineSelection machine_selection(std::span<RE::hkbNodeInfo const> nodes, std::size_t parent,
            std::size_t child, ParentChainTopology const* path = nullptr) noexcept
        {
            static const std::uintptr_t sm_vtable = RE::VTABLE_hkbStateMachine[0].address();
            MachineSelection result{};
            RE::hkbNodeInfo const& info = nodes[parent];
            if (!info.nodeClone || *reinterpret_cast<std::uintptr_t const*>(info.nodeClone) != sm_vtable)
                return result;
            result.is_machine = true;
            auto const* const machine = static_cast<RE::hkbStateMachine const*>(info.nodeClone);
            result.active = machine->isActive;
            result.current = machine->currentStateID;
            result.index = machine->currentStateIndexAndEntered >> 1;
            result.states = static_cast<std::int32_t>(machine->states.size());
            if (static_cast<std::size_t>(result.index) >= machine->states.size()) return result;
            RE::hkbStateMachine::StateInfo const* const state =
                machine->states[static_cast<std::size_t>(result.index)];
            if (!state || !state->unk58) return result;
            result.picked = reinterpret_cast<RE::hkbNode const*>(state->unk58);
            if (state->unk58 == nodes[child].nodeTemplate) result.match = MachineSelection::Match::e_template;
            else if (state->unk58 == nodes[child].nodeClone) result.match = MachineSelection::Match::e_clone;
            else result.match = transition_match(nodes, child, result.picked, path);
            result.selected = result.match != MachineSelection::Match::e_none;
            return result;
        }

        std::string_view node_name(RE::hkbNodeInfo const& node) noexcept
        {
            if (node.nodeClone) return name_of(node.nodeClone->name);
            return node.nodeTemplate ? name_of(node.nodeTemplate->name) : std::string_view{};
        }

        constexpr std::string_view match_name(MachineSelection::Match match) noexcept
        {
            switch (match)
            {
            case MachineSelection::Match::e_template: return "template";
            case MachineSelection::Match::e_clone: return "clone";
            case MachineSelection::Match::e_transition: return "transition";
            case MachineSelection::Match::e_below: return "below";
            default: return "none";
            }
        }

        // Every state machine enclosing a captured clip, in the chain's edge order, each with what
        // it does with the child this chain descends through. The blocker alone would leave the
        // other machines unread, and a clip accepted through the wrong branch looks the same as a
        // right one unless its whole chain is on the row.
        std::string describe_enclosing_machines(std::span<RE::hkbNodeInfo const> nodes,
            ParentChainTopology const& path)
        {
            std::string row;
            for (std::size_t i = 0; i < path.edge_count; ++i)
            {
                ParentChainEdge const& edge = path.edges[i];
                const std::size_t parent = static_cast<std::size_t>(edge.parent);
                const std::size_t child = static_cast<std::size_t>(edge.child);
                const MachineSelection selection = machine_selection(nodes, parent, child, &path);
                if (!selection.is_machine) continue;
                if (!row.empty()) row += ';';
                row += node_name(nodes[parent]);
                row += "[active=";
                row += std::to_string(selection.active ? 1 : 0);
                row += " current=";
                row += std::to_string(selection.current);
                row += " index=";
                row += std::to_string(selection.index);
                row += " picked='";
                if (selection.picked) row += name_of(selection.picked->name);
                else row += '?';
                row += "' child='";
                row += node_name(nodes[child]);
                row += "' match=";
                row += match_name(selection.match);
                row += ']';
            }
            return row;
        }

        std::span<RE::hkbNodeInfo const> active_nodes(RE::hkbBehaviorGraph const& graph) noexcept
        {
            RE::NodeList const* const nodes = graph.activeNodes;
            if (!nodes || !nodes->data() || nodes->size() <= 0 || std::cmp_greater(nodes->size(), Parent_Chain_Active_Node_Limit))
                return {};
            return { nodes->data(), static_cast<std::size_t>(nodes->size()) };
        }

        void sample_playback_step(Window const& window, RE::hkbBehaviorGraph const& graph, unsigned step)
        {
            if (!window.dispatch_count || !window.capture.failure.empty()) return;
            static std::uintptr_t const s_clip_vtable = RE::VTABLE_hkbClipGenerator[0].address();
            std::span const nodes = active_nodes(graph);
            for (CapturedClip const& item : std::span{ window.clips.data(), window.dispatch_count })
            {
                if (!item.trace || !item.trace->authored || item.trace->retired) continue;
                PlaybackTrace& trace = *item.trace;
                // Resolve the live clone again, even on step 2. Never follow a
                // borrowed capture pointer after the graph has updated.
                auto const live = std::ranges::find_if(nodes, [&](RE::hkbNodeInfo const& node)
                {
                    return node.unk88 && node.nodeClone == item.clip && node.behavior == item.owner &&
                        node.nodeTemplate == trace.authored && node.nodeClone->id == item.id &&
                        node_vtable(*node.nodeClone) == s_clip_vtable;
                });
                if (live == nodes.end())
                {
                    trace.retired = true;
                    continue;
                }
                if (step == 1 || step == 3)
                {
                    RE::hkbClipGenerator const& clip = static_cast<RE::hkbClipGenerator const&>(*live->nodeClone);
                    (step == 1 ? trace.first : trace.third) = oar::clip_activate::read_playback(clip);
                }
            }
        }

        void log_playback(Window const& window, std::uint32_t actor, std::uint64_t request,
            std::string_view action, bool ambiguous)
        {
            // The trace itself is always captured now (reverse playback needs it); its
            // diagnostic rows stay behind the detailed-trace / shadow gate.
            if (!animation::detailed_animation_trace() && !animation::display_shadow()) return;
            for (std::size_t i = 0; i < window.dispatch_count; ++i)
            {
                CapturedClip const& item = window.clips[i];
                if (!item.trace) continue;
                PlaybackTrace const& trace = *item.trace;
                auto const write = [&](std::string_view when, PlaybackSample const& sample)
                {
                    std::string triggers;
                    for (auto const& trigger : std::span{ sample.triggers.data(), sample.copied })
                    {
                        if (!triggers.empty()) triggers += ';';
                        triggers += fmt::format("{}@{:.4f}/{}/{}/{}", trigger.event_id, trigger.time,
                            trigger.relative_to_end, trigger.acyclic, trigger.annotation);
                    }
                    logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=playback action={} slot={} "
                        "node-id={} base='{}' when={} mode={} flags={} speed={:.5f} start={:.5f} local={:.5f} "
                        "enforced={:.5f} crop-start={:.5f} crop-end={:.5f} at-end={} ping-back={} ignore-start={} "
                        "binding-index={} control={} control-local={:.5f} control-speed={:.5f} duration={:.5f} "
                        "triggers={}/{} events='{}'",
                        actor, request, action, i, item.id, item.name.data(), when, sample.mode, sample.flags,
                        sample.speed, sample.start, sample.local, sample.enforced, sample.crop_start, sample.crop_end,
                        sample.at_end, sample.ping_pong_backward, sample.ignore_start, sample.binding_index,
                        sample.control, sample.control_local, sample.control_speed, sample.duration, sample.copied,
                        sample.trigger_count, triggers);
                };
                write("before-activate", trace.before);
                write("after-activate", trace.after);
                if (trace.first) write("after-update-1", *trace.first);
                if (trace.third) write("after-update-3", *trace.third);
                auto const local = [](PlaybackSample const& sample) { return sample.local; };
                logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=playback-summary action={} "
                    "slot={} node-id={} base='{}' kept={} ambiguous={} retired={} step1={} step3={} trend={}",
                    actor, request, action, i, item.id, item.name.data(), trace.kept, ambiguous, trace.retired,
                    trace.first.has_value(), trace.third.has_value(), playback_clock_trend(trace.after.local,
                        trace.first.transform(local), trace.third.transform(local)));
            }
        }

        struct DefaultMachine
        {
            RE::hkbStateMachine const* machine;
            RE::hkbNode const* authored;
            std::int32_t matches;
        };

        DefaultMachine default_machine(RE::hkbBehaviorGraph const& graph) noexcept
        {
            static const std::uintptr_t vtable = RE::VTABLE_hkbStateMachine[0].address();
            DefaultMachine result{};
            for (RE::hkbNodeInfo const& node : active_nodes(graph))
            {
                if (!node.nodeClone || name_of(node.nodeClone->name) != Default_Behavior_Name ||
                    *reinterpret_cast<std::uintptr_t const*>(node.nodeClone) != vtable)
                    continue;
                result.machine = static_cast<RE::hkbStateMachine const*>(node.nodeClone);
                result.authored = node.nodeTemplate;
                ++result.matches;
            }
            return result;
        }

        constexpr std::uint64_t Snapshot_Hash_Start = 14695981039346656037ull;

        std::uint64_t snapshot_hash(std::span<std::byte const> bytes, std::uint64_t hash = Snapshot_Hash_Start) noexcept
        {
            for (std::byte value : bytes)
                hash = (hash ^ std::to_integer<std::uint8_t>(value)) * 1099511628211ull;
            return hash;
        }

        struct SourceSnapshot
        {
            void const* graph;
            void const* active;
            void const* words;
            void const* queue;
            std::size_t active_count;
            std::size_t word_count;
            std::uint64_t active_hash;
            std::uint64_t word_hash;
            std::uint64_t queue_hash;
            // v157 diagnostics: active_hash is a single FNV mixture of seven fields, so a
            // difference cannot say which field moved. These keep one hash per field; the
            // log compares them side by side to separate the engine's own userData refresh
            // from a write into a shared node.
            std::array<std::uint64_t, 7> field_hash;

            // v158: the byte-wise operator== treats a cloneState bit flip as a source
            // change, but v157 showed that field moving once (request 2) while the six
            // pointer and identity fields stayed constant, and request 4 then started from
            // request 2's settled value. cloneState is hkbNode::CloneState, an engine-owned
            // bit on shared nodes, so a change there is not a write into the template body.
            // Stability therefore compares everything except that one field. active_hash is
            // also excluded because it mixes cloneState into the same FNV stream; the
            // per-field hashes below cover the same data with the exclusion applied.
            [[nodiscard]] bool stable_against(SourceSnapshot const& other) const noexcept
            {
                if (graph != other.graph || active != other.active || words != other.words || queue != other.queue ||
                    active_count != other.active_count || word_count != other.word_count ||
                    word_hash != other.word_hash || queue_hash != other.queue_hash)
                    return false;
                for (std::size_t field = 0; field < field_hash.size(); ++field)
                    if (field != Clone_State_Field && field_hash[field] != other.field_hash[field]) return false;
                return true;
            }

            enum : std::size_t { Clone_State_Field = 6 };

            bool operator==(SourceSnapshot const&) const = default;
            [[nodiscard]] bool complete() const noexcept { return active && words && queue; }
        };

        SourceSnapshot source_snapshot(RE::hkbCharacter const& character, bool a_generic = false) noexcept
        {
            const RE::hkbBehaviorGraph* const graph = character.behaviorGraph.get();
            const void* const queue = character.eventQueue.get();
            SourceSnapshot snapshot{};
            snapshot.graph = graph;
            snapshot.queue = queue;
            if (!graph || !graph->variableValueSet || !queue) return snapshot;

            const auto words = words_of(static_cast<RE::hkbVariableValueSet const&>(*graph->variableValueSet));
            if (a_generic)
            {
                const BoundedActiveNodes nodes = read_generic_active_nodes(*graph);
                if (words.empty() || !nodes.container_ok || !nodes.entries_safe ||
                    nodes.items.empty() || !nodes.data)
                    return snapshot;
                snapshot.words = words.data();
                snapshot.word_count = words.size();
                snapshot.word_hash = snapshot_hash(std::as_bytes(words));
                snapshot.active = nodes.data;
                snapshot.active_count = nodes.items.size();
                snapshot.active_hash = Snapshot_Hash_Start;
                snapshot.field_hash.fill(Snapshot_Hash_Start);
                for (RE::hkbNodeInfo const& node : nodes.items)
                {
                    const std::array<std::uint64_t, 7> fields{
                        reinterpret_cast<std::uintptr_t>(node.nodeTemplate),
                        reinterpret_cast<std::uintptr_t>(node.nodeClone),
                        reinterpret_cast<std::uintptr_t>(node.behavior), node.unk88,
                        node.nodeClone ? node.nodeClone->userData : 0,
                        node.nodeClone ? node.nodeClone->id : std::uint16_t{},
                        node.nodeTemplate ? static_cast<std::uint8_t>(node.nodeTemplate->cloneState.get()) : std::uint8_t{}
                    };
                    snapshot.active_hash = snapshot_hash(std::as_bytes(std::span{ fields }), snapshot.active_hash);
                    for (std::size_t field = 0; field < fields.size(); ++field)
                        snapshot.field_hash[field] = snapshot_hash(
                            std::as_bytes(std::span{ &fields[field], 1 }), snapshot.field_hash[field]);
                }
                snapshot.queue_hash = snapshot_hash({ static_cast<std::byte const*>(queue), Queue_Header_Bytes });
                return snapshot;
            }

            const auto nodes = active_nodes(*graph);
            if (words.empty() || nodes.empty()) return snapshot;
            snapshot.words = words.data();
            snapshot.word_count = words.size();
            snapshot.word_hash = snapshot_hash(std::as_bytes(words));
            snapshot.active = nodes.data();
            snapshot.active_count = nodes.size();
            snapshot.active_hash = Snapshot_Hash_Start;
            snapshot.field_hash.fill(Snapshot_Hash_Start);
            for (RE::hkbNodeInfo const& node : nodes)
            {
                const std::array<std::uint64_t, 7> fields{
                    reinterpret_cast<std::uintptr_t>(node.nodeTemplate), reinterpret_cast<std::uintptr_t>(node.nodeClone),
                    reinterpret_cast<std::uintptr_t>(node.behavior), node.unk88,
                    node.nodeClone ? node.nodeClone->userData : 0,
                    node.nodeClone ? node.nodeClone->id : std::uint16_t{},
                    node.nodeTemplate ? static_cast<std::uint8_t>(node.nodeTemplate->cloneState.get()) : std::uint8_t{}
                };
                snapshot.active_hash = snapshot_hash(std::as_bytes(std::span{ fields }), snapshot.active_hash);
                for (std::size_t field = 0; field < fields.size(); ++field)
                    snapshot.field_hash[field] = snapshot_hash(std::as_bytes(std::span{ &fields[field], 1 }), snapshot.field_hash[field]);
            }
            snapshot.queue_hash = snapshot_hash({ static_cast<std::byte const*>(queue), Queue_Header_Bytes });
            return snapshot;
        }

        struct PrivatePredictionClipRecord
        {
            RE::BSFixedString name;
            float weight;
            float f1;
            float f2;
            float time_offset;
            std::uint8_t flag;
        std::array<std::uint8_t, 7> pad{};
        };
        static_assert(sizeof(PrivatePredictionClipRecord) == 0x20);

        using PredictOnGraph = bool (*)(RE::BShkbAnimationGraph*, RE::BSScrapArray<RE::BSFixedString>*,
            RE::BSScrapArray<PrivatePredictionClipRecord>*);

        bool readable_private_bytes(void const* address, std::size_t bytes) noexcept
        {
            return memory::is_readable(address, bytes);
        }

        bool read_private_prng_word(RE::hkbBehaviorGraph const* graph, std::uint32_t& out) noexcept
        {
            out = 0;
            if (!graph || !graph->pseudoRandomGenerator.get()) return false;
            const auto base = reinterpret_cast<std::uintptr_t>(graph->pseudoRandomGenerator.get());
            if (base > (std::numeric_limits<std::uintptr_t>::max)() - 8) return false;
            void const* const address = reinterpret_cast<void const*>(base + 4);
            if (!readable_private_bytes(address, sizeof(std::uint32_t))) return false;
            std::memcpy(&out, address, sizeof(out));
            return true;
        }

        template <class T>
        bool read_at_offset(void const* base, std::size_t offset, T& out) noexcept
        {
            if (!base) return false;
            const auto addr = reinterpret_cast<std::uintptr_t>(base);
            if (addr > (std::numeric_limits<std::uintptr_t>::max)() - offset) return false;
            void const* field = reinterpret_cast<void const*>(addr + offset);
            if (!readable_private_bytes(field, sizeof(T))) return false;
            std::memcpy(&out, field, sizeof(T));
            return true;
        }

        BoundedActiveNodes read_generic_active_nodes(RE::hkbBehaviorGraph const& graph)
        {
            BoundedActiveNodes result;
            RE::NodeList const* const nodes = graph.activeNodes;
            if (!readable_private_bytes(nodes, sizeof(RE::NodeList)))
                return result;

            std::uintptr_t data = 0;
            std::int32_t count = 0;
            if (!read_at_offset(nodes, 0, data) || !read_at_offset(nodes, 8, count) ||
                !data || count <= 0 || count > kMaxActiveNodes)
                return result;

            const std::size_t byte_count = static_cast<std::size_t>(count) * sizeof(RE::hkbNodeInfo);
            if (!readable_private_bytes(reinterpret_cast<void const*>(data), byte_count))
                return result;

            result.data = reinterpret_cast<RE::hkbNodeInfo const*>(data);
            result.count = static_cast<std::size_t>(count);
            result.container_ok = true;
            result.entries_safe = true;
            result.items.reserve(static_cast<std::size_t>(count));
            for (std::int32_t index = 0; index < count; ++index)
            {
                RE::hkbNodeInfo item{};
                if (!read_at_offset(reinterpret_cast<void const*>(data),
                        static_cast<std::size_t>(index) * sizeof(RE::hkbNodeInfo), item))
                {
                    result.container_ok = false;
                    result.entries_safe = false;
                    result.items.clear();
                    return result;
                }
                if ((item.nodeTemplate && !readable_private_bytes(item.nodeTemplate, sizeof(RE::hkbNode))) ||
                    (item.nodeClone && !readable_private_bytes(item.nodeClone, sizeof(RE::hkbNode))) ||
                    (item.behavior && !readable_private_bytes(item.behavior, sizeof(void*))))
                    result.entries_safe = false;
                result.items.push_back(item);
            }
            return result;
        }

        bool generic_private_active_nodes(Window const& window, RE::hkbBehaviorGraph const& graph)
        {
            if (!private_runtime(window, graph))
                return false;
            const BoundedActiveNodes active = read_generic_active_nodes(graph);
            if (!active.container_ok || !active.entries_safe || active.items.empty())
                return false;
            const BoundedActiveNodes source = read_generic_active_nodes(*window.source_graph);
            if (!source.container_ok || !source.entries_safe)
                return false;

            std::unordered_set<void const*> source_clones;
            source_clones.reserve(source.items.size());
            for (RE::hkbNodeInfo const& item : source.items)
                if (item.nodeClone)
                    source_clones.insert(item.nodeClone);

            for (RE::hkbNodeInfo const& item : active.items)
            {
                if (!item.nodeClone || !item.nodeTemplate || !item.behavior ||
                    !readable_private_bytes(item.nodeClone, sizeof(RE::hkbNode)) ||
                    !readable_private_bytes(item.nodeTemplate, sizeof(RE::hkbNode)) ||
                    !readable_private_bytes(item.behavior, sizeof(void*)))
                    return false;
                if (shared_wrapper(*item.nodeClone))
                    continue;
                if (window.authored.contains(item.nodeClone) || source_clones.contains(item.nodeClone))
                    return false;
            }
            return true;
        }

        bool write_at_offset(void* base, std::size_t offset, void const* value, std::size_t size) noexcept
        {
            if (!base || !size) return false;
            const auto addr = reinterpret_cast<std::uintptr_t>(base);
            if (addr > (std::numeric_limits<std::uintptr_t>::max)() - offset) return false;
            void* field = reinterpret_cast<void*>(addr + offset);
            if (!readable_private_bytes(field, size)) return false;
            MEMORY_BASIC_INFORMATION info{};
            if (VirtualQuery(field, &info, sizeof(info)) == 0 || info.State != MEM_COMMIT) return false;
            const DWORD protect = info.Protect & 0xFFu;
            if (protect != PAGE_READWRITE && protect != PAGE_WRITECOPY &&
                protect != PAGE_EXECUTE_READWRITE && protect != PAGE_EXECUTE_WRITECOPY)
                return false;
            std::memcpy(field, value, size);
            return true;
        }

        bool read_hk_string_at(void const* obj, std::size_t offset, std::size_t max_len, std::string& out) noexcept
        {
            out.clear();
            std::uintptr_t tagged = 0;
            if (!read_at_offset(obj, offset, tagged) || !tagged) return false;
            char const* const text = reinterpret_cast<char const*>(tagged & ~std::uintptr_t{ 1 });
            if (reinterpret_cast<std::uintptr_t>(text) < 0x10000) return false;
            std::size_t verified = 0;
            for (std::size_t i = 0; i < max_len; ++i)
            {
                if (i >= verified)
                {
                    const std::size_t chunk = (std::min)(std::size_t{ 64 }, max_len - i);
                    if (readable_private_bytes(text + i, chunk)) verified = i + chunk;
                    else if (readable_private_bytes(text + i, 1)) verified = i + 1;
                    else return false;
                }
                if (text[i] == '\0')
                {
                    out.assign(text, i);
                    return true;
                }
            }
            return false;
        }

        bool is_clone_node(void const* node) noexcept
        {
            if (!node || !readable_private_bytes(node, 0x48)) return false;
            std::uint8_t clone_state = 0;
            if (!read_at_offset(node, 0x42, clone_state) ||
                clone_state != static_cast<std::uint8_t>(RE::hkbNode::CloneState::kClone))
                return false;
            return !shared_wrapper(*reinterpret_cast<RE::hkbBindable const*>(node));
        }

        // Traverses private kClone non-shared-wrapper generators starting from activeNodes
        // nodeClone seeds. SM children come only from states[] StateInfo+0x58 (StateInfo+0x50
        // is TransitionInfoArray, which holds transitions rather than child generators).
        void collect_private_clones(std::size_t max_nodes,
            std::vector<RE::hkbNode*> const& seeds, std::vector<RE::hkbNode*>& out)
        {
            std::unordered_set<std::uintptr_t> seen;
            std::vector<RE::hkbNode*> queue;
            const auto enqueue = [&](void const* raw) {
                if (queue.size() >= max_nodes || !is_clone_node(raw)) return;
                const auto addr = reinterpret_cast<std::uintptr_t>(raw);
                if (seen.insert(addr).second) queue.push_back(const_cast<RE::hkbNode*>(reinterpret_cast<RE::hkbNode const*>(raw)));
            };
            for (RE::hkbNode* seed : seeds) enqueue(seed);
            for (std::size_t cursor = 0; cursor < queue.size() && cursor < max_nodes; ++cursor)
            {
                RE::hkbNode* node = queue[cursor];
                std::uintptr_t vt = 0;
                if (!read_at_offset(node, 0, vt)) continue;
                const auto push_ptr_array = [&](std::size_t arr_off, std::size_t gen_off) {
                    std::uintptr_t entries = 0;
                    std::int32_t count = 0;
                    if (!read_at_offset(node, arr_off, entries) || !read_at_offset(node, arr_off + 8, count) ||
                        count <= 0 || count > 32768 || !entries ||
                        !readable_private_bytes(reinterpret_cast<void const*>(entries),
                            static_cast<std::size_t>(count) * sizeof(void*)))
                        return;
                    for (std::int32_t i = 0; i < count && queue.size() < max_nodes; ++i)
                    {
                        void const* entry = nullptr;
                        if (!read_at_offset(reinterpret_cast<void const*>(entries + static_cast<std::size_t>(i) * sizeof(void*)),
                                0, entry) || !entry)
                            continue;
                        void const* child = entry;
                        if (gen_off && !read_at_offset(entry, gen_off, child)) continue;
                        enqueue(child);
                    }
                };
                if (vt == RE::VTABLE_hkbStateMachine[0].address()) push_ptr_array(0x90, 0x58);
                else if (vt == RE::VTABLE_hkbManualSelectorGenerator[0].address()) push_ptr_array(0x48, 0);
                else if (vt == RE::VTABLE_hkbBlenderGenerator[0].address() ||
                         vt == RE::VTABLE_hkbPoseMatchingGenerator[0].address())
                    push_ptr_array(0x60, 0x30);
                else if (vt == RE::VTABLE_hkbModifierGenerator[0].address() ||
                         vt == RE::VTABLE_BSCyclicBlendTransitionGenerator[0].address())
                {
                    void const* child = nullptr;
                    if (read_at_offset(node, 0x50, child)) enqueue(child);
                }
            }
            out = std::move(queue);
        }

        std::vector<RE::hkbNode*> graph_active_clones(RE::hkbBehaviorGraph const* graph)
        {
            std::vector<RE::hkbNode*> seeds;
            if (!graph || !graph->activeNodes ||
                !readable_private_bytes(graph->activeNodes, sizeof(RE::NodeList)))
                return seeds;
            const auto size = graph->activeNodes->size();
            if (size <= 0 || size > 8192 || !graph->activeNodes->data() ||
                !readable_private_bytes(graph->activeNodes->data(), static_cast<std::size_t>(size) * sizeof(RE::hkbNodeInfo)))
                return seeds;
            seeds.reserve(static_cast<std::size_t>(size));
            for (std::int32_t i = 0; i < size; ++i)
            {
                if (graph->activeNodes->data()[i].nodeClone)
                    seeds.push_back(graph->activeNodes->data()[i].nodeClone);
            }
            return seeds;
        }

        // Contract section 3: writes virtual pre-sheath words into the private variableValueSet,
        // syncs bindings on private SM/MSG clones, and places private Default_Behavior on its
        // Weap_Readied_State (identified by generator name "Weap_Readied_Lean_Blend").
        // Returns "ok" on success; never touches source or template memory.
        std::string_view apply_unequip_private_context(RE::BShkbAnimationGraph& shell, RE::hkbBehaviorGraph& graph,
            RE::hkbBehaviorGraphData const& data, std::span<RE::hkbVariableValue> words,
            std::int32_t right_type, std::int32_t left_type, Window& window)
        {
            if (right_type < 0 || left_type < 0) return "private-pre-hand-unknown";
            if (!data.stringData || words.empty()) return "private-pre-word-missing";

            auto const& var_names = data.stringData->variableNames;
            auto valid_var = [&](char const* name, bool integer_only, std::int32_t& index) -> bool {
                index = name_index(var_names, name);
                if (index < 0 || index >= data.variableInfos.size() || static_cast<std::size_t>(index) >= words.size())
                    return false;
                const auto type = data.variableInfos[index].m_type.get();
                if (type < RE::hkbVariableInfo::VARIABLE_TYPE_BOOL || type > RE::hkbVariableInfo::VARIABLE_TYPE_INT32)
                    return false;
                if (integer_only && type == RE::hkbVariableInfo::VARIABLE_TYPE_BOOL) return false;
                return true;
            };
            auto write_index = [&](std::int32_t index, std::int32_t value) {
                const auto type = data.variableInfos[index].m_type.get();
                words[static_cast<std::size_t>(index)].i =
                    type == RE::hkbVariableInfo::VARIABLE_TYPE_BOOL ? (value != 0 ? 1 : 0) : value;
            };

            struct RequiredWord
            {
                char const* name;
                std::int32_t value;
                bool integer_only;
            };
            const std::array<RequiredWord, 5> required{
                RequiredWord{ "iRightHandType", right_type, true },
                RequiredWord{ "iLeftHandType", left_type, true },
                RequiredWord{ "iRightHandEquipped", right_type != 0 ? right_type : 0, true },
                RequiredWord{ "iLeftHandEquipped", left_type != 0 ? left_type : 0, true },
                RequiredWord{ "currentDefaultState", 1, false },
            };
            std::array<std::int32_t, 5> indices{};
            for (std::size_t i = 0; i < required.size(); ++i)
            {
                if (!valid_var(required[i].name, required[i].integer_only, indices[i]))
                    return "private-pre-word-missing";
            }
            for (std::size_t i = 0; i < required.size(); ++i)
                write_index(indices[i], required[i].value);

            for (char const* optional_name : { Input_Names[Sneak], Input_Names[Locomotion], Input_Names[In_Move_Template] })
            {
                std::int32_t idx = -1;
                if (valid_var(optional_name, false, idx)) write_index(idx, 0);
            }
            const char* first_person_name = "i1stPerson";
            if (name_index(var_names, first_person_name) < 0) first_person_name = "IsFirstPerson";
            {
                std::int32_t idx = -1;
                if (valid_var(first_person_name, false, idx)) write_index(idx, 0);
            }

            std::vector<RE::hkbNode*> clones;
            collect_private_clones(8192, graph_active_clones(&graph), clones);

            // Build the context with engine builder 58315 into raw storage (matching
            // ScratchShell::context); avoid stack destructor on incomplete hkRefPtr types.
            alignas(16) std::array<std::byte, sizeof(RE::hkbContext)> context_storage{};
            RE::hkbContext& ctx = *reinterpret_cast<RE::hkbContext*>(context_storage.data());
            static const REL::Relocation<BuildContext> build_context{ REL::ID(58315) };
            build_context(std::addressof(ctx), &shell.characterInstance, nullptr, nullptr, nullptr);
            ctx.behavior = &graph;
            for (RE::hkbNode* node : clones)
            {
                std::uintptr_t vt = 0;
                if (!read_at_offset(node, 0, vt)) continue;
                if (vt == RE::VTABLE_hkbStateMachine[0].address() ||
                    vt == RE::VTABLE_hkbManualSelectorGenerator[0].address())
                {
                    s_bindings.chain(reinterpret_cast<RE::hkbBindable*>(node), ctx, false);
                    if (!window.capture.failure.empty())
                        return "sync-bindings-failed";
                }
            }

            std::vector<RE::hkbStateMachine*> matches;
            for (RE::hkbNode* node : clones)
            {
                std::uintptr_t vt = 0;
                std::string name;
                if (read_at_offset(node, 0, vt) && vt == RE::VTABLE_hkbStateMachine[0].address() &&
                    read_hk_string_at(node, 0x38, 256, name) && name == "Default_Behavior")
                    matches.push_back(reinterpret_cast<RE::hkbStateMachine*>(node));
            }
            if (matches.empty()) return "private-default-sm-missing";
            if (matches.size() != 1) return "private-default-sm-ambiguous";
            RE::hkbStateMachine* const sm = matches.front();
            if (!sm->isActive) return "private-default-sm-missing";

            std::uintptr_t entries = 0;
            std::int32_t count = 0;
            if (!read_at_offset(sm, 0x90, entries) || !read_at_offset(sm, 0x98, count) ||
                count <= 0 || count > 64 || !entries ||
                !readable_private_bytes(reinterpret_cast<void const*>(entries), static_cast<std::size_t>(count) * sizeof(void*)))
                return "private-default-sm-missing";

            bool sig_readied = false, sig_unequip = false, sig_mt = false;
            std::int32_t target_state_id = -1;
            std::int32_t target_index = -1;
            for (std::int32_t i = 0; i < count; ++i)
            {
                void const* si = nullptr;
                void const* gen = nullptr;
                std::int32_t sid = -1;
                std::string gen_name;
                if (!read_at_offset(reinterpret_cast<void const*>(entries + static_cast<std::size_t>(i) * sizeof(void*)), 0, si) ||
                    !si || !read_at_offset(si, 0x58, gen) || !gen || !readable_private_bytes(gen, 0x48) ||
                    !read_at_offset(si, 0x68, sid) ||
                    !read_hk_string_at(gen, 0x38, 256, gen_name))
                    return "private-default-sm-missing";
                if (gen_name == "Weap_Readied_Lean_Blend")
                {
                    sig_readied = true;
                    target_state_id = sid;
                    target_index = i;
                }
                if (gen_name == "Weap_UnequipModifierGenerator") sig_unequip = true;
                if (gen_name == "MT_LeftHandOverride") sig_mt = true;
            }
            if (!sig_readied || !sig_unequip || !sig_mt || target_index < 0 || target_state_id < 0)
                return "private-default-sm-missing";
            if (sm->activeTransitions.size() != 0)
                return "private-default-active-transitions";

            std::uint16_t packed = 0;
            if (!read_at_offset(sm, 0x102, packed))
                return "private-default-sm-missing";
            packed = static_cast<std::uint16_t>((packed & 0x0001u) | (static_cast<std::uint32_t>(target_index) << 1));
            if (!write_at_offset(sm, 0x80, &target_state_id, sizeof(target_state_id)) ||
                !write_at_offset(sm, 0x102, &packed, sizeof(packed)))
                return "private-default-sm-missing";
            return "ok";
        }

        bool private_sm_has_current_state_id_get_binding(RE::hkbStateMachine const& machine) noexcept
        {
            auto const* const set = machine.variableBindingSet.get();
            if (!set || !readable_private_bytes(set, sizeof(RE::hkbVariableBindingSet)))
                return false;
            const std::int32_t count = set->bindings.size();
            auto const* const data = set->bindings.data();
            if (count <= 0 || static_cast<std::size_t>(count) > Max_Private_Binding_Count || !data ||
                !readable_private_bytes(data,
                    static_cast<std::size_t>(count) * sizeof(RE::hkbVariableBindingSet::Binding)))
                return false;
            for (std::int32_t index = 0; index < count; ++index)
            {
                RE::hkbVariableBindingSet::Binding const& binding = data[index];
                if (binding.memberOffset < 0)
                    continue;
                if (is_current_state_id_get_binding(
                        static_cast<std::uint32_t>(binding.memberOffset),
                        static_cast<std::int8_t>(binding.bindingMode)))
                    return true;
            }
            return false;
        }

        std::optional<PrivateStateMachineCandidate> read_private_state_machine_candidate(
            RE::hkbNodeInfo const& info)
        {
            if (!info.nodeClone || !info.nodeTemplate ||
                !readable_private_bytes(info.nodeClone, sizeof(RE::hkbStateMachine)))
                return std::nullopt;

            std::uintptr_t vtable = 0;
            if (!read_at_offset(info.nodeClone, 0, vtable) ||
                vtable != RE::VTABLE_hkbStateMachine[0].address())
                return std::nullopt;

            auto const& machine = *reinterpret_cast<RE::hkbStateMachine const*>(info.nodeClone);
            PrivateStateMachineCandidate candidate;
            candidate.node_template = info.nodeTemplate;
            candidate.node_clone = info.nodeClone;
            candidate.cs_var_bound = private_sm_has_current_state_id_get_binding(machine);
            std::uint16_t packed = 0;
            if (read_at_offset(info.nodeClone, State_Machine_Current_State_Index_Offset, packed))
                candidate.current_state_index_and_entered = packed;

            void const* states = nullptr;
            std::int32_t count = 0;
            if (read_at_offset(info.nodeClone, State_Machine_States_Offset, states) &&
                read_at_offset(info.nodeClone, State_Machine_State_Count_Offset, count) &&
                states && count > 0 && count <= kMaxPrivateStates &&
                readable_private_bytes(states, static_cast<std::size_t>(count) * sizeof(void*)))
            {
                candidate.states.reserve(static_cast<std::size_t>(count));
                for (std::int32_t index = 0; index < count; ++index)
                {
                    void const* state_info = nullptr;
                    if (!read_at_offset(states,
                            static_cast<std::size_t>(index) * sizeof(void*), state_info) ||
                        !state_info || !readable_private_bytes(state_info, State_Info_Read_Bytes))
                        continue;
                    std::uint64_t raw_state_id = 0;
                    if (!read_at_offset(state_info, State_Info_State_Id_Offset, raw_state_id))
                        continue;
                    const std::uint32_t low = static_cast<std::uint32_t>(raw_state_id);
                    std::int32_t state_id = 0;
                    std::memcpy(&state_id, &low, sizeof(state_id));
                    candidate.states.emplace_back(index, state_id);
                }
            }
            return candidate;
        }

        struct GenericContextApplication
        {
            bool ok{};
            std::string_view reason{ "not-run" };
            std::size_t words_written{};
            std::size_t index_words_skipped{};
            std::vector<StateMachineReplayPlanItem> replay_plan;
            StateMachineReplayCounts replay_counts{};
        };

        GenericContextApplication apply_generic_snapshot_context(RE::BShkbAnimationGraph& shell,
            RE::hkbBehaviorGraph& graph, GenericContextSnapshot const& pre,
            std::span<RE::hkbVariableValue> words, Window& window)
        {
            GenericContextApplication result;
            const ScalarWordWritePlan word_plan = plan_snapshot_scalar_writes(pre, words.size());
            bool words_applicable = word_plan.ok && words.size() == word_plan.target_word_count;
            for (ScalarWordWrite const& write : word_plan.writes)
            {
                if (write.index >= words.size())
                {
                    words_applicable = false;
                    break;
                }
            }
            if (!words_applicable)
            {
                result.reason = "context-word-count-mismatch";
                return result;
            }
            for (ScalarWordWrite const& write : word_plan.writes)
                words[write.index].i = write.value;
            result.words_written = word_plan.writes.size();
            result.index_words_skipped = word_plan.skipped;

            const BoundedActiveNodes active = read_generic_active_nodes(graph);
            std::vector<RE::hkbNode*> seeds;
            seeds.reserve(active.items.size());
            for (RE::hkbNodeInfo const& item : active.items)
            {
                if (item.nodeClone &&
                    readable_private_bytes(item.nodeClone, sizeof(RE::hkbNode)))
                    seeds.push_back(item.nodeClone);
            }

            std::vector<RE::hkbNode*> clones;
            collect_private_clones(8192, seeds, clones);
            alignas(16) std::array<std::byte, sizeof(RE::hkbContext)> context_storage{};
            RE::hkbContext& context = *reinterpret_cast<RE::hkbContext*>(context_storage.data());
            static const REL::Relocation<BuildContext> build_context{ REL::ID(58315) };
            build_context(std::addressof(context), &shell.characterInstance, nullptr, nullptr, nullptr);
            context.behavior = &graph;
            const std::uintptr_t state_machine_vtable = RE::VTABLE_hkbStateMachine[0].address();
            const std::uintptr_t manual_selector_vtable = RE::VTABLE_hkbManualSelectorGenerator[0].address();
            for (RE::hkbNode* node : clones)
            {
                std::uintptr_t vtable = 0;
                if (!node || !read_at_offset(node, 0, vtable))
                    continue;
                if (vtable == state_machine_vtable || vtable == manual_selector_vtable)
                {
                    s_bindings.chain(reinterpret_cast<RE::hkbBindable*>(node), context, false);
                    if (!window.capture.failure.empty())
                    {
                        result.reason = "sync-bindings-failed";
                        return result;
                    }
                }
            }
            if (!window.capture.failure.empty())
            {
                result.reason = "sync-bindings-failed";
                return result;
            }

            std::vector<PrivateStateMachineCandidate> candidates;
            if (active.container_ok)
            {
                candidates.reserve(active.items.size());
                for (RE::hkbNodeInfo const& item : active.items)
                {
                    std::optional<PrivateStateMachineCandidate> candidate =
                        read_private_state_machine_candidate(item);
                    if (candidate)
                        candidates.push_back(std::move(*candidate));
                }
            }

            result.replay_plan = plan_state_machine_replay(pre.active_sms, candidates);
            result.replay_counts = summarize_state_machine_replay(result.replay_plan);
            for (StateMachineReplayPlanItem const& item : result.replay_plan)
            {
                if (item.action != StateMachineReplayAction::e_replayed)
                    continue;
                if (!item.write_current_state_id || !item.write_current_state_index_and_entered ||
                    !item.target_node_clone)
                {
                    result.reason = "context-state-write-failed";
                    return result;
                }
                void* const target = const_cast<void*>(item.target_node_clone);
                if (!write_at_offset(target, State_Machine_Current_State_Id_Offset,
                        &item.new_current_state_id, sizeof(item.new_current_state_id)) ||
                    !write_at_offset(target, State_Machine_Current_State_Index_Offset,
                        &item.new_current_state_index_and_entered,
                        sizeof(item.new_current_state_index_and_entered)))
                {
                    result.reason = "context-state-write-failed";
                    return result;
                }
            }

            result.ok = true;
            result.reason = "ok";
            return result;
        }

        std::string generic_context_log_name(std::string_view text)
        {
            if (text.size() > 160)
                text = text.substr(0, 160);
            std::string result;
            result.reserve(text.size());
            for (unsigned char value : text)
            {
                if (value >= 0x20 && value < 0x7F && value != '\'')
                    result += static_cast<char>(value);
                else
                    result += '_';
            }
            return result;
        }

        void log_generic_context_application(GenericContextSnapshot const& pre,
            GenericContextApplication const& applied, std::string_view event_name,
            std::uint32_t actor_id, std::uint64_t request)
        {
            const StateMachineReplayCounts& counts = applied.replay_counts;
            logger::info("GENERIC CONTEXT APPLY actor={:08x} request={} trial={} trials={} "
                "phase=context-applied outcome=ok query-event='{}' words-count={} "
                "ctx-words-written={} ctx-index-words-skipped={} ctx-sm-src={} "
                "ctx-sm-replayed={} ctx-sm-cs-bound={} ctx-sm-unmatched={} "
                "ctx-sm-ambiguous={} ctx-sm-badstate={} ctx-sm-transition-skip={} "
                "pre-hands-form=({:08x},{:08x})",
                actor_id, request, pre.log_trial, pre.log_trials, event_name, pre.words.size(),
                applied.words_written, applied.index_words_skipped, counts.source,
                counts.replayed, counts.cs_bound, counts.unmatched, counts.ambiguous,
                counts.bad_state, counts.transition_skipped, pre.hands_form[0], pre.hands_form[1]);

            const std::size_t detail_limit =
                (std::min)(applied.replay_plan.size(), Max_Generic_Context_Details);
            for (std::size_t index = 0; index < detail_limit; ++index)
            {
                StateMachineReplayPlanItem const& item = applied.replay_plan[index];
                if (item.source_index >= pre.active_sms.size())
                    continue;
                ActiveStateMachineSnapshot const& source = pre.active_sms[item.source_index];
                const std::string name = generic_context_log_name(source.name);
                const std::int32_t dst_state = item.dst_found ? item.target_state_id : 0;
                const bool effective_cs_bound = source.cs_var_bound ||
                    item.action == StateMachineReplayAction::e_cs_bound;
                logger::info("GENERIC CONTEXT APPLY actor={:08x} request={} trial={} phase=sm-map "
                    "name='{}' src-state={} dst-found={} dst-state={} cs-bound={} start-mode={} action={}",
                    actor_id, request, pre.log_trial, name, item.source_state_id,
                    item.dst_found ? 1 : 0, dst_state, effective_cs_bound ? 1 : 0,
                    static_cast<unsigned>(source.start_state_mode),
                    state_machine_replay_action_name(item.action));
            }
        }

        // Read-only mapping of predicted hkbClipGenerator node names to their authored .hkx
        // paths, built from the source graph's shared template tree only (contract section 4).
        // v248 contract section 3.3: per-invocation VirtualQuery region cache (stack-local,
        // destroyed when index_template_clip_paths returns; never cached across requests)
        // plus bulk pointer-array copies and single-pass node header validation.
        class TemplateRegionCache final
        {
        public:
            [[nodiscard]] bool readable(void const* address, std::size_t bytes) noexcept
            {
                if (!address || bytes == 0) return false;
                const auto start = reinterpret_cast<std::uintptr_t>(address);
                if (start < memory::Minimum_User_Address ||
                    start > (std::numeric_limits<std::uintptr_t>::max)() - bytes)
                    return false;
                const auto end = start + bytes;
                for (auto const& range : m_ranges)
                    if (start >= range.first && end <= range.second) return true;

                auto cursor = start;
                while (cursor < end)
                {
                    bool covered = false;
                    for (auto const& range : m_ranges)
                    {
                        if (cursor >= range.first && cursor < range.second)
                        {
                            cursor = range.second;
                            covered = true;
                            break;
                        }
                    }
                    if (covered) continue;

                    memory::ReadableRegion region{};
                    if (!memory::query_readable_region(cursor, region))
                        return false;
                    if (m_ranges.size() < MaxCachedRanges)
                    {
                        bool duplicate = false;
                        for (auto const& range : m_ranges)
                            if (range.first == region.begin && range.second == region.end)
                            {
                                duplicate = true;
                                break;
                            }
                        if (!duplicate) m_ranges.emplace_back(region.begin, region.end);
                    }
                    cursor = region.end;
                }
                return true;
            }

        private:
            static constexpr std::size_t MaxCachedRanges = 8192;
            std::vector<std::pair<std::uintptr_t, std::uintptr_t>> m_ranges;
        };

        template <class T>
        bool cached_read(void const* base, std::size_t offset, T& out, TemplateRegionCache& cache) noexcept
        {
            if (!base) return false;
            const auto addr = reinterpret_cast<std::uintptr_t>(base);
            if (addr > (std::numeric_limits<std::uintptr_t>::max)() - offset) return false;
            void const* const field = reinterpret_cast<void const*>(addr + offset);
            if (!cache.readable(field, sizeof(T))) return false;
            std::memcpy(&out, field, sizeof(T));
            return true;
        }

        bool cached_hk_string_from_tag(std::uintptr_t tagged, std::size_t max_len, std::string& out,
            TemplateRegionCache& cache) noexcept
        {
            out.clear();
            if (!tagged) return false;
            char const* const text = reinterpret_cast<char const*>(tagged & ~std::uintptr_t{ 1 });
            if (reinterpret_cast<std::uintptr_t>(text) < 0x10000) return false;
            std::size_t verified = 0;
            std::size_t copied = 0;
            while (copied < max_len)
            {
                if (copied >= verified)
                {
                    const std::size_t chunk = (std::min)(std::size_t{ 64 }, max_len - copied);
                    if (cache.readable(text + copied, chunk)) verified = copied + chunk;
                    else if (cache.readable(text + copied, 1)) verified = copied + 1;
                    else return false;
                }
                const std::size_t step = verified - copied;
                char const* const nul = static_cast<char const*>(std::memchr(text + copied, '\0', step));
                if (nul)
                {
                    const auto length = static_cast<std::size_t>(nul - (text + copied));
                    out.append(text + copied, length);
                    return true;
                }
                out.append(text + copied, step);
                copied = verified;
            }
            return false;
        }

        std::unordered_map<std::string, std::vector<std::pair<std::string, std::uint16_t>>> index_template_clip_paths(
            RE::hkbBehaviorGraph const* source_graph, std::vector<std::string> const& wanted)
        {
            std::unordered_map<std::string, std::vector<std::pair<std::string, std::uint16_t>>> result;
            for (auto const& w : wanted) result.try_emplace(w);
            if (!source_graph || wanted.empty()) return result;

            TemplateRegionCache cache;
            constexpr std::size_t MaxGraphs = 64, MaxNodes = 262144, MaxEdges = 524288;
            std::unordered_set<std::uintptr_t> seen_graphs, seen_nodes;
            std::vector<void const*> queue;

            const auto push_graph = [&](RE::hkbBehaviorGraph const* g) {
                if (!g || !cache.readable(g, 0x80 + sizeof(void*))) return;
                std::uintptr_t vt = 0;
                std::memcpy(&vt, g, sizeof(vt));
                if (vt != RE::VTABLE_hkbBehaviorGraph[0].address()) return;
                if (!seen_graphs.insert(reinterpret_cast<std::uintptr_t>(g)).second || seen_graphs.size() > MaxGraphs) return;
                void const* root = nullptr;
                std::memcpy(&root, reinterpret_cast<std::byte const*>(g) + 0x80, sizeof(root));
                if (root && seen_nodes.size() < MaxNodes &&
                    cache.readable(root, 0x48) &&
                    seen_nodes.insert(reinterpret_cast<std::uintptr_t>(root)).second)
                    queue.push_back(root);
            };

            push_graph(source_graph);
            const auto seed_active_behaviors = [&](RE::hkbBehaviorGraph const* g) {
                if (!g) return;
                RE::NodeList const* active = nullptr;
                if (cached_read(g, 0x98, active, cache) && active &&
                    cache.readable(active, sizeof(RE::NodeList)) && active->size() > 0 &&
                    active->size() <= 16384 && active->data() &&
                    cache.readable(active->data(), static_cast<std::size_t>(active->size()) * sizeof(RE::hkbNodeInfo)))
                {
                    for (std::int32_t i = 0; i < active->size(); ++i)
                        push_graph(active->data()[i].behavior);
                }
            };
            seed_active_behaviors(source_graph);

            const auto push_child = [&](void const* child) {
                if (!child) return;
                const auto addr = reinterpret_cast<std::uintptr_t>(child);
                if (seen_nodes.contains(addr) || seen_nodes.size() >= MaxNodes) return;
                if (!cache.readable(child, 0x48)) return;
                seen_nodes.insert(addr);
                queue.push_back(child);
            };

            std::size_t edges = 0;
            for (std::size_t cursor = 0; cursor < queue.size() && seen_nodes.size() <= MaxNodes; ++cursor)
            {
                void const* const node = queue[cursor];
                std::uintptr_t vt = 0;
                if (!cached_read(node, 0, vt, cache)) continue;
                if (vt == RE::VTABLE_hkbClipGenerator[0].address())
                {
                    if (!cache.readable(node, 0x78)) continue;
                    std::uintptr_t name_tag = 0;
                    std::memcpy(&name_tag, reinterpret_cast<std::byte const*>(node) + 0x38, sizeof(name_tag));
                    std::string node_name;
                    if (!cached_hk_string_from_tag(name_tag, 256, node_name, cache) || !result.contains(node_name))
                        continue;
                    auto& list = result[node_name];
                    if (list.size() >= 5) continue;
                    std::uintptr_t anim_tag = 0;
                    std::memcpy(&anim_tag, reinterpret_cast<std::byte const*>(node) + 0x48, sizeof(anim_tag));
                    std::string anim_name;
                    if (!cached_hk_string_from_tag(anim_tag, 1024, anim_name, cache) || anim_name.empty())
                        continue;
                    const std::string key = canonical_clip_path_lower(anim_name);
                    const bool duplicate = std::ranges::any_of(list, [&](auto const& entry) {
                        return canonical_clip_path_lower(entry.first) == key;
                    });
                    if (duplicate) continue;
                    std::uint16_t binding_index = 0xFFFF;
                    std::memcpy(&binding_index, reinterpret_cast<std::byte const*>(node) + 0x70, sizeof(binding_index));
                    list.emplace_back(std::move(anim_name), binding_index);
                    continue;
                }
                if (edges >= MaxEdges) break;
                ++edges;

                const auto push_ptr_array = [&](std::size_t arr_off, std::size_t gen_off) {
                    std::uintptr_t entries = 0;
                    std::int32_t count = 0;
                    if (!cache.readable(node, arr_off + 16)) return;
                    std::memcpy(&entries, reinterpret_cast<std::byte const*>(node) + arr_off, sizeof(entries));
                    std::memcpy(&count, reinterpret_cast<std::byte const*>(node) + arr_off + 8, sizeof(count));
                    if (
                        count <= 0 || count > 32768 || !entries ||
                        !cache.readable(reinterpret_cast<void const*>(entries),
                            static_cast<std::size_t>(count) * sizeof(void*)))
                        return;
                    std::vector<std::uintptr_t> raw_entries(static_cast<std::size_t>(count));
                    std::memcpy(raw_entries.data(), reinterpret_cast<void const*>(entries),
                        static_cast<std::size_t>(count) * sizeof(void*));
                    for (std::int32_t i = 0; i < count; ++i)
                    {
                        void const* entry = reinterpret_cast<void const*>(raw_entries[static_cast<std::size_t>(i)]);
                        if (!entry) continue;
                        void const* child = entry;
                        if (gen_off && !cached_read(entry, gen_off, child, cache)) continue;
                        push_child(child);
                    }
                };
                if (vt == RE::VTABLE_hkbStateMachine[0].address()) push_ptr_array(0x90, 0x58);
                else if (vt == RE::VTABLE_hkbManualSelectorGenerator[0].address()) push_ptr_array(0x48, 0);
                else if (vt == RE::VTABLE_hkbBlenderGenerator[0].address() ||
                         vt == RE::VTABLE_hkbPoseMatchingGenerator[0].address())
                    push_ptr_array(0x60, 0x30);
                else if (vt == RE::VTABLE_hkbModifierGenerator[0].address() ||
                         vt == RE::VTABLE_BSCyclicBlendTransitionGenerator[0].address())
                {
                    void const* child = nullptr;
                    if (cached_read(node, 0x50, child, cache)) push_child(child);
                }
                else if (vt == RE::VTABLE_hkbBehaviorReferenceGenerator[0].address())
                {
                    RE::hkbBehaviorGraph const* linked = nullptr;
                    if (cached_read(node, 0x50, linked, cache)) push_graph(linked);
                }
                else if (vt == RE::VTABLE_hkbBlendingTransitionEffect[0].address())
                {
                    void const* from = nullptr;
                    void const* to = nullptr;
                    if (cached_read(node, 0x60, from, cache)) push_child(from);
                    if (cached_read(node, 0x68, to, cache)) push_child(to);
                }
            }
            return result;
        }

        class SourceControl final
        {
        public:
            SourceControl(RE::hkbCharacter const& character, std::uint32_t actor, std::uint64_t request,
                bool a_generic = false) :
                m_character(character), m_actor(actor), m_request(request), m_generic(a_generic),
                m_before(source_snapshot(character, a_generic))
            {
                trace(m_before, "before", m_before.complete() ? "recorded" : "unavailable");
            }

            ~SourceControl()
            {
                if (m_before.complete() && !m_reported) (void)finish();
            }

            SourceControl(SourceControl const&) = delete;
            SourceControl& operator=(SourceControl const&) = delete;

            [[nodiscard]] bool ready() const noexcept { return m_before.complete(); }

            // v157 diagnostics: a snapshot taken between dispatch and cleanup narrows down
            // when the source graph's active identity moved, if it moved at all.
            void checkpoint(std::string_view tag)
            {
                if (!m_before.complete()) return;
                const SourceSnapshot now = source_snapshot(m_character, m_generic);
                if (!now.complete()) return;
                std::string moved;
                for (std::size_t field = 0; field < Field_Names.size(); ++field)
                {
                    if (now.field_hash[field] == m_before.field_hash[field]) continue;
                    if (!moved.empty()) moved += ',';
                    moved += Field_Names[field];
                }
                logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=source-checkpoint tag={} "
                    "fields-moved='{}' active={} active-count={}->{}", m_actor, m_request, tag, moved,
                    static_cast<void const*>(now.active), m_before.active_count, now.active_count);
            }

            [[nodiscard]] bool finish()
            {
                const SourceSnapshot after = source_snapshot(m_character, m_generic);
                const bool unchanged = after.complete() && after.stable_against(m_before);
                m_reported = true;
                trace(after, "after-cleanup", unchanged ? "stable" : after.complete() ? "changed" : "unavailable");
                if (after.complete())
                {
                    std::string moved;
                    for (std::size_t field = 0; field < Field_Names.size(); ++field)
                    {
                        if (after.field_hash[field] == m_before.field_hash[field]) continue;
                        if (!moved.empty()) moved += ',';
                        moved += Field_Names[field];
                    }
                    if (!moved.empty())
                        logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=source-control "
                            "fields-moved='{}' accepted={} active={} active-count={}->{}", m_actor, m_request, moved,
                            unchanged ? "true" : "false", static_cast<void const*>(m_before.active),
                            m_before.active_count, after.active_count);
                }
                return unchanged;
            }

        private:
            static constexpr std::array Field_Names{
                "template", "clone", "behavior", "unk88", "userData", "id", "cloneState"
            };

            void trace(SourceSnapshot const& snapshot, std::string_view when, std::string_view outcome) const
            {
                logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=source-control when={} outcome={} "
                    "graph={} active={} active-count={} active-identities={:016x} words={} word-count={} word-hash={:016x} "
                    "queue={} queue-header-21={:016x} field-hash=[{:016x},{:016x},{:016x},{:016x},{:016x},{:016x},{:016x}]",
                    m_actor, m_request, when, outcome, snapshot.graph, snapshot.active, snapshot.active_count, snapshot.active_hash,
                    snapshot.words, snapshot.word_count, snapshot.word_hash, snapshot.queue, snapshot.queue_hash,
                    snapshot.field_hash[0], snapshot.field_hash[1], snapshot.field_hash[2], snapshot.field_hash[3],
                    snapshot.field_hash[4], snapshot.field_hash[5], snapshot.field_hash[6]);
            }

            RE::hkbCharacter const& m_character;
            std::uint32_t m_actor;
            std::uint64_t m_request;
            bool m_generic;
            SourceSnapshot m_before;
            bool m_reported = false;
        };

        bool collect_standing_clips(RE::hkbBehaviorGraph const& graph, std::span<CapturedClip const> clips,
            std::span<ActiveIdentity const> before, EquipmentRoute const& route, UniqueBase& base,
            std::uint32_t actor_id, std::uint64_t request,
            std::string_view phase, unsigned step)
        {
            if (clips.empty()) return true;
            const std::span nodes = active_nodes(graph);
            const auto* const children = reinterpret_cast<RE::hkArray<std::int32_t> const*>(graph.activeNodesChildrenIndices.get());
            if (nodes.empty() || !children || !children->data() || children->size() <= 0 ||
                std::cmp_greater(children->size(), Parent_Chain_Child_Index_Limit))
                return false;

            const std::span child_indices{ children->data(), static_cast<std::size_t>(children->size()) };
            std::array<ParentChainChildRange, Parent_Chain_Active_Node_Limit> ranges;
            for (std::size_t i = 0; i < nodes.size(); ++i)
            {
                // AE NodeInfo stores child count at +0x70 and the first child index at +0x74.
                std::array<std::int32_t, 2> native_range;
                std::memcpy(native_range.data(), &nodes[i].unk70, sizeof(native_range));
                ranges[i] = { native_range[1], native_range[0] };
            }
            struct StandingCandidate
            {
                std::string_view name;
                std::size_t depth{};
                PlaybackTrace* trace{};
            };
            std::array<StandingCandidate, Capture_Limit> candidates{};
            std::size_t candidate_count = 0;
            for (CapturedClip const& clip : clips)
            {
                auto const found = std::ranges::find_if(nodes, [&clip](RE::hkbNodeInfo const& node)
                { return node.unk88 && node.nodeClone == clip.clip && node.behavior == clip.owner && node.nodeClone->id == clip.id; });
                if (found == nodes.end() || !found->nodeTemplate ||
                    std::ranges::contains(before, ActiveIdentity{ found->nodeTemplate, found->behavior }))
                    continue;
                if (clip.trace) clip.trace->authored = found->nodeTemplate;
                // Accessory hold loops have no authored end trigger. A looping equip can have one.
                if (route.left_state && clip.clip->mode.get() != RE::hkbClipGenerator::kModeSinglePlay)
                {
                    const auto* const triggers = clip.clip->triggers.get();
                    if (!triggers || !std::ranges::any_of(triggers->triggers,
                            [](RE::hkClipTrigger const& trigger) { return trigger.relativeToEndOfClip; }))
                        continue;
                }
                const std::size_t clip_index = static_cast<std::size_t>(found - nodes.begin());
                const std::span active_ranges{ ranges.data(), nodes.size() };
                const ParentChainTopology path = trace_parent_chain(active_ranges, child_indices, clip_index);
                if (path.status != ParentChainStatus::e_ok) return false;
                // v230: the branch rule replaces the posture walk. See machine_selection: a clip
                // counts when some chain of parents above it is selected at every state machine,
                // which is how the world decides which of the simultaneously activated clips
                // actually produces output. `parents` is how many nodes reference the clip; a
                // shared one has more than a single chain above it.
                std::size_t parents = 0;
                for (std::size_t i = 0; i < path.edge_count; ++i)
                    if (static_cast<std::size_t>(path.edges[i].child) == clip_index) ++parents;
                const BranchSelection branch = select_branch(path, clip_index,
                    [&](std::size_t parent, std::size_t child) noexcept -> std::optional<bool>
                    {
                        const MachineSelection selection = machine_selection(nodes, parent, child, &path);
                        if (!selection.is_machine) return std::nullopt;
                        return selection.selected;
                    });
                if (!branch.selected)
                {
                    // v231: the row names the machine that blocked the clip and what every
                    // enclosing machine reads, so one session says whether the clip hangs under a
                    // state its machine left or under a second parent. A chain that is not e_ok
                    // is turned away by the status check above and never reaches this row.
                    if (animation::detailed_animation_trace() && branch.block)
                    {
                        const std::size_t parent = static_cast<std::size_t>(branch.block->parent);
                        const std::size_t child = static_cast<std::size_t>(branch.block->child);
                        const MachineSelection blocker = machine_selection(nodes, parent, child, &path);
                        logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase={} step={} "
                            "phase=not-selected base='{}' node='{}' node-id={} parents={} blocked-by='{}' "
                            "active={} current={} index={} states={} picked='{}' child='{}' match={} machines='{}'",
                            actor_id, request, phase, step, clip.name.data(),
                            name_of(found->nodeClone->name), clip.id, parents, node_name(nodes[parent]),
                            blocker.active ? 1 : 0, blocker.current, blocker.index, blocker.states,
                            blocker.picked ? name_of(blocker.picked->name) : std::string_view{ "?" },
                            node_name(nodes[child]), match_name(blocker.match),
                            describe_enclosing_machines(nodes, path));
                    }
                    continue;
                }
                // v232: a selected clip is a candidate, not yet the base; see the depth row below.
                if (candidate_count != candidates.size())
                    candidates[candidate_count++] = StandingCandidate{ clip.name.data(), branch.depth, clip.trace };
                logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase={} step={} candidate='{}' "
                    "depth={} node='{}' node-id={} owner='{}' owner-address={} posture-node='{}' standing-state=0 new-active=true "
                    "parents={} machines='{}'",
                    actor_id, request, phase, step, clip.name.data(), branch.depth,
                    name_of(found->nodeClone->name), clip.id,
                    name_of(clip.owner->name), static_cast<void const*>(clip.owner), name_of(found->nodeClone->name),
                    parents, describe_enclosing_machines(nodes, path));
            }
            if (candidate_count == 0) return true;

            // v232: the state's own clip is the one reached through the fewest state machines. One
            // state can hold several: state 8 of Magic_Equip_Behavior is a blender whose selector
            // hands StaffRight_Equip.hkx and whose blend holds the moving machines that supply
            // MLh_Equip.hkx and MRh_and_MLh_Equip.hkx, so all three are selected while the chains
            // above them differ in length (4, 5 and 7 state machines in the 23:55 session). A tie
            // at the shallowest depth is two names for one event and stays ambiguous-base.
            std::size_t shallowest = candidates[0].depth;
            for (std::size_t i = 1; i < candidate_count; ++i)
                shallowest = std::min(shallowest, candidates[i].depth);
            std::string all;
            std::string kept;
            for (std::size_t i = 0; i < candidate_count; ++i)
            {
                StandingCandidate const& candidate = candidates[i];
                if (!all.empty()) all += ';';
                all += candidate.name;
                all += ':';
                all += std::to_string(candidate.depth);
                if (candidate.depth != shallowest) continue;
                base.consider(candidate.name);
                if (candidate.trace) candidate.trace->kept = true;
                if (!kept.empty()) kept += ';';
                kept += candidate.name;
            }
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase={} step={} phase=depth "
                "shallowest={} candidates='{}' kept='{}'",
                actor_id, request, phase, step, shallowest, all, kept);
            return true;
        }
    }

    void install()
    {
        if (s_installed) return;
        if (REL::Module::get().version() != SKSE::RUNTIME_SSE_1_6_1170)
        {
            logger::warn("PANEL CLIP PROJECTION hooks=unavailable reason=unsupported-runtime");
            return;
        }

        const std::uintptr_t base = REL::Module::get().base();
        s_behavior_vtable = RE::VTABLE_hkbBehaviorGraph[0].address();
        s_reference_vtable = RE::VTABLE_hkbBehaviorReferenceGenerator[0].address();
        s_reference_pose_vtable = RE::VTABLE_hkbReferencePoseGenerator[0].address();
        const std::uintptr_t graph_update_slot = reinterpret_cast<std::uintptr_t const*>(s_behavior_vtable)[5];
        if (graph_update_slot != base + Graph_Update_Rva)
        {
            if (!oar_code(graph_update_slot) ||
                DetourCodeFromPointer(reinterpret_cast<void*>(graph_update_slot), nullptr) != reinterpret_cast<void*>(graph_update_slot))
            {
                logger::warn("PANEL CLIP PROJECTION hooks=unavailable reason=linked-update-chain");
                return;
            }
            s_linked_update.address = graph_update_slot;
            s_linked_update.chain = reinterpret_cast<UpdateGraph>(graph_update_slot);
        }

        if (!prepare_hook(s_rebuild, REL::ID(60079).address(), Native_Update_Entry) ||
            !prepare_hook(s_bindings, REL::ID(58522).address(), Bindings_Entry) ||
            !prepare_hook(s_default_update, REL::ID(58420).address(), Default_Update_Entry))
        {
            logger::warn("PANEL CLIP PROJECTION hooks=unavailable reason=graph-isolation-entry");
            return;
        }
        for (std::size_t index = 0; index < Guarded_Clones.size(); ++index)
        {
            CloneEntry const& entry = Guarded_Clones[index];
            const std::uintptr_t address = base + entry.clone_rva;
            const bool prepared = entry.copy_id == 0 ? prepare_hook(s_clones[index], address, Shared_Clone_Entry) :
                entry.copy_id == 59813 ? prepare_hook(s_clones[index], address, Mirror_Clone_Entry) :
                prepare_hook(s_clones[index], address, Conditional_Clone_Entry);
            if (!prepared)
            {
                logger::warn("PANEL CLIP PROJECTION hooks=unavailable reason=clone-entry rva={:#x}", entry.clone_rva);
                return;
            }
        }
        if (!shared_callbacks_intact())
        {
            logger::warn("PANEL CLIP PROJECTION hooks=unavailable reason=shared-node-callbacks");
            return;
        }
        std::string error;
        if (!oar::clip_activate::install(&error, true))
        {
            logger::warn("PANEL CLIP PROJECTION hooks=unavailable reason={}", error);
            return;
        }

        LONG result = DetourTransactionBegin();
        if (result == NO_ERROR)
        {
            result = DetourUpdateThread(GetCurrentThread());
            if (result == NO_ERROR) result = attach(s_rebuild, &update_active_nodes_thunk);
            if (result == NO_ERROR) result = attach(s_bindings, &sync_bindings_thunk);
            if (result == NO_ERROR) result = attach(s_default_update, &default_update_thunk);
            if (result == NO_ERROR && s_linked_update.address) result = attach(s_linked_update, &linked_update_thunk);
            for (std::size_t index = 0; index < s_clones.size() && result == NO_ERROR; ++index)
                result = attach(s_clones[index], Clone_Thunks[index]);
            if (result == NO_ERROR) result = DetourTransactionCommit();
            else DetourTransactionAbort();
        }
        if (result != NO_ERROR)
        {
            logger::warn("PANEL CLIP PROJECTION hooks=unavailable reason=graph-isolation-detour code={}", result);
            return;
        }
        record_patch(s_rebuild);
        record_patch(s_bindings);
        record_patch(s_default_update);
        if (s_linked_update.address) record_patch(s_linked_update);
        for (auto& hook : s_clones) record_patch(hook);
        s_installed = true;
        logger::info("PANEL CLIP PROJECTION hooks=installed activate-route={}", oar::clip_activate::projection_route());
    }

    ProjectedClip standing_transition_clip(RE::BShkbAnimationGraph const& source,
        std::array<std::uint32_t, 2> const& previous_forms, std::array<std::uint32_t, 2> const& current_forms,
        bool unequip, std::uint32_t actor_id, std::uint64_t request, EquippedWriteMode a_equipped_write,
        PipelineShellMode a_pipeline_shell, CaptureModeGate a_mode_gate)
    {
        const std::string_view action = unequip ? "unequip" : "equip";
        const auto fallback = [&](std::string_view reason, std::string_view detail = {}) -> ProjectedClip
        {
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} posture=standing phase={} "
                "outcome=unavailable reason={} detail='{}'", actor_id, request, action, reason, detail);
            return {};
        };
        const EquipmentHands previous_hands = read_equipment_hands(previous_forms);
        const EquipmentHands current_hands = read_equipment_hands(current_forms);
        const std::optional<EquipmentRoute> equipment = equipment_route(previous_hands, current_hands, unequip);
        if (!equipment) return fallback(unequip ? "unequip-route-unavailable" : "equipment-route-unavailable");
        const std::string_view equipped_group = equipment->keep_observed_off_hand ?
            equipped_write_mode_name(a_equipped_write) : "observed";
        const EquipmentHands& selected_hands = unequip ? previous_hands : current_hands;
        const std::int32_t right_type = static_cast<std::int32_t>(selected_hands[Right_Hand].type);
        const std::int32_t left_type = static_cast<std::int32_t>(selected_hands[Left_Hand].type);
        const std::string_view route = oar::clip_activate::projection_route();
        if (!s_installed || route.empty() || !shared_callbacks_intact() || !hook_intact(s_rebuild) ||
            !hook_intact(s_bindings) || !hook_intact(s_default_update) ||
            (s_linked_update.address && !hook_intact(s_linked_update)) ||
            !std::ranges::all_of(s_clones, [](auto const& hook) { return hook_intact(hook); }))
            return fallback("hooks-unavailable-or-changed");
        if (s_window) return fallback("nested-request");

        RE::hkMemoryRouter const* const router = RE::hkMemoryRouter::GetInstancePtr();
        const auto* const monitor_slot = reinterpret_cast<std::uint32_t const*>(REL::Module::get().base() + Monitor_Tls_Rva);
        if (!router || !router->Heap || !TlsGetValue(*monitor_slot)) return fallback("havok-thread-unavailable");

        RE::hkbCharacter const& original = source.characterInstance;
        RE::hkbBehaviorGraph const* const source_graph = original.behaviorGraph.get();
        RE::hkbCharacterSetup const* const setup = original.setup.get();
        RE::hkaSkeleton const* const skeleton = setup ? setup->animationSkeleton.get() : nullptr;
        RE::hkbAnimationBindingSet const* const bindings = binding_set(original);
        if (!source_graph || !source_graph->rootGenerator || !source_graph->data || !source_graph->data->stringData ||
            active_nodes(*source_graph).empty() ||
            !source_graph->variableValueSet || !original.projectData || !source.projectDBData || !skeleton || !setup->data ||
            !bindings || !skeleton->referencePose.data() ||
            skeleton->bones.size() <= 0 || skeleton->referencePose.size() != skeleton->bones.size())
            return fallback("source-project-unavailable");

        Window window{};
        window.source_graph = source_graph;
        window.mode_gate = a_mode_gate;
        window.heap = router->Heap;
        window.capture.state = &window;
        window.capture.observe = &capture_clip;
        window.source_words = words_of(*static_cast<RE::hkbVariableValueSet const*>(source_graph->variableValueSet.get()));
        RE::hkbBehaviorGraphData const& data = *source_graph->data;
        std::int32_t source_sneak = 0;
        for (std::size_t i = 0; i < Input_Names.size(); ++i)
        {
            const std::int32_t index = name_index(data.stringData->variableNames, Input_Names[i]);
            if (index < 0 || index >= data.variableInfos.size() || static_cast<std::size_t>(index) >= window.source_words.size())
            {
                // v163: bIsInMT is an optional precondition word. A graph without it keeps
                // working; the slot is marked absent so the write loop skips it.
                if (i == In_Move_Template)
                {
                    window.inputs[i] = { -1, 0 };
                    continue;
                }
                return fallback("input-unavailable", Input_Names[i]);
            }
            const RE::hkbVariableInfo::VariableType type = data.variableInfos[index].m_type.get();
            if (type < RE::hkbVariableInfo::VARIABLE_TYPE_BOOL || type > RE::hkbVariableInfo::VARIABLE_TYPE_INT32 ||
                ((i == Right_Type || i == Right_Equipped || i == Left_Type) &&
                    type == RE::hkbVariableInfo::VARIABLE_TYPE_BOOL))
                return fallback("input-type", Input_Names[i]);
            const std::int32_t word = window.source_words[static_cast<std::size_t>(index)].i;
            const std::int32_t observed = type == RE::hkbVariableInfo::VARIABLE_TYPE_BOOL ? (word & 0xFF) != 0 : word;
            if (i == Sneak) source_sneak = observed;
            // v159: the pre-dispatch seed is the source graph's own value for every slot.
            // v158 seeded Right_Type and Right_Equipped with previous_weapon_type, which are
            // hand-class and equipped-flag words, not WEAPON_TYPEs.
            window.inputs[i] = { index, i <= Locomotion ? 0 : observed };
        }
        if (!equipment->keep_observed_off_hand)
        {
            window.inputs[Right_Type].value = static_cast<std::int32_t>(previous_hands[Right_Hand].type);
            window.inputs[Left_Type].value = static_cast<std::int32_t>(previous_hands[Left_Hand].type);
        }
        // v221: Magic_Equip_State/mg is a six-state machine whose startStateId binds to
        // iRightHandType, and it picks the active child on entry. Seeding the observed (previous)
        // value made a staff equip (type 8) enter MRh_Equip_State because the game still held a
        // sword (type 1); the 2026-12-13 v220 run then captured MRh_and_MLh_Equip.hkx instead of
        // StaffRight_Equip.hkx, while the world side with iRightHandType=8 took
        // StaffRight_Equip_State. The magic domain has to see the incoming hand type before the
        // construct/load below, not only in the pre-dispatch write.
        if (equipment->event == "Magic_Equip")
        {
            window.inputs[Right_Type].value = static_cast<std::int32_t>(current_hands[Right_Hand].type);
            window.inputs[Left_Type].value = static_cast<std::int32_t>(current_hands[Left_Hand].type);
        }

        RebuildScope rebuild_scope(window);
        oar::clip_activate::ProjectionScope clip_scope(window.capture);
        SourceControl source_control(original, actor_id, request);
        if (!source_control.ready()) return fallback("source-control-unavailable");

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
        std::optional<ScratchShell> scratch;
        for (std::size_t index = 0; index < try_count; ++index)
        {
            ScratchShell& candidate = scratch.emplace(window, actor_id, request);
            const bool loaded = load_project(&candidate.shell(), tries[index].second.c_str(), false);
            RE::hkbCharacter const& candidate_character = candidate.character();
            RE::hkbBehaviorGraph const* const candidate_graph = candidate_character.behaviorGraph.get();
            const bool matching = loaded && candidate_character.projectData.get() == project &&
                candidate.shell().projectDBData == source.projectDBData && candidate_graph && candidate_graph->data.get() == &data &&
                candidate_graph->rootGenerator == source_graph->rootGenerator &&
                binding_set(candidate_character) == bindings;
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} posture=standing phase=load-try {}/{} "
                "source={} path='{}' outcome={}", actor_id, request, index + 1, try_count,
                tries[index].first, tries[index].second, matching ? "matched" : loaded ? "project-mismatch" : "rejected");
            if (matching) break;
            scratch.reset();
        }
        if (!scratch) return fallback("project-load-unavailable", source_project_name);

        RE::hkbCharacter& character = scratch->character();
        if (!scratch->isolated() || !character.eventQueue || !character.worldFromModel ||
            character.eventQueue.get() == original.eventQueue.get() || character.worldFromModel == original.worldFromModel ||
            character.poseLocal || !character.setup || character.setup->animationSkeleton.get() != skeleton ||
            character.setup->data.get() != setup->data.get())
            return fallback("private-character-unavailable");
        RE::hkbBehaviorGraph* const graph = character.behaviorGraph.get();
        if (graph == source_graph || graph != scratch->shell().behaviorGraph || !graph->rootGenerator ||
            graph->isActive || graph->activeNodes || graph->activeNodeTemplateToIndexMap || graph->activeNodesChildrenIndices ||
            graph->variableValueSet || !graph->nodeTemplateToCloneMap || !graph->nodeCloneToTemplateMap ||
            graph->nodeTemplateToCloneMap == source_graph->nodeTemplateToCloneMap ||
            graph->nodeCloneToTemplateMap == source_graph->nodeCloneToTemplateMap)
            return fallback("loaded-runtime-not-private");
        const std::int32_t event_id = equip_event(*graph, equipment->event);
        if (event_id < 0) return fallback("transition-event-unavailable", equipment->event);
        if (const auto rejection = preflight_authored(window, *graph->rootGenerator))
        {
            const std::uintptr_t module_base = REL::Module::get().base();
            const std::uintptr_t relative = rejection->clone >= module_base ? rejection->clone - module_base : 0;
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=authored-check status=rejected "
                "node='{}' node-id={} clone-address={:#x} clone-rva={:#x} reason={}",
                actor_id, request, name_of(rejection->node->name), rejection->node->id, rejection->clone, relative, rejection->reason);
            return fallback("unsupported-authored-node", rejection->reason);
        }

        window.capture.character = &character;
        window.capture.root = graph;
        logger::info("PANEL CLIP PROJECTION actor={:08x} request={} posture=standing phase=setup source-sneak={} "
            "source-graph={} private-graph={} shared-authored-root={} private-character={} private-event-queue={} "
            "project={} bindings={} authored-nodes={} initial-right={} target-right={} initial-left={} target-left={} "
            "activate-route={}",
            actor_id, request, source_sneak, static_cast<void const*>(source_graph), static_cast<void const*>(graph),
            graph->rootGenerator.get() == source_graph->rootGenerator.get(), static_cast<void const*>(&character),
            static_cast<void const*>(character.eventQueue.get()), static_cast<void const*>(project), static_cast<void const*>(bindings),
            window.authored.size(),
            static_cast<std::int32_t>(previous_hands[Right_Hand].type), static_cast<std::int32_t>(current_hands[Right_Hand].type),
            static_cast<std::int32_t>(previous_hands[Left_Hand].type), static_cast<std::int32_t>(current_hands[Left_Hand].type), route);

        static const REL::Relocation<ActivateCharacter> activate{ REL::ID(58453) };
        activate(&character);
        if (!window.capture.failure.empty()) return fallback(window.capture.failure, "setup");
        const std::span initial_nodes = active_nodes(*graph);
        if (!graph->isActive || initial_nodes.empty() || !character.poseLocal || character.poseLocal == original.poseLocal ||
            window.active_rebuilds == 0)
            return fallback("private-activation-incomplete");
        const auto readback = [&window](InputSlot input)
        {
            const std::int32_t index = window.inputs[input].index;
            return index < 0 ? -1 : window.private_words[static_cast<std::size_t>(index)].i;
        };
        logger::info("PANEL CLIP PROJECTION actor={:08x} request={} posture=standing phase=setup-ready "
            "active={} sneak={} locomotion={} right-type={} right-equipped={} group={}",
            actor_id, request, initial_nodes.size(), readback(Sneak), readback(Locomotion), readback(Right_Type), readback(Right_Equipped),
            equipped_group);
        // v162 diagnostics: G6 records a real equip as currentDefaultState 0 -> 10 -> 1 with
        // iState 0 -> 9 and IsEquipping/bEquipUnequip transitions, while this projection only
        // writes nine input words. Dump the whole domain-sync set from the private graph
        // before and after the drive so the next round can see which words exist, what they
        // start at, and whether the event moves them at all.
        const auto log_domain = [&](std::string_view tag)
        {
            std::string row;
            for (std::string_view const name : animation::behavior_graph::Domain_Sync_Variable_Names)
            {
                const std::int32_t index = name_index(data.stringData->variableNames, name);
                if (!row.empty()) row += ' ';
                row += name;
                row += '=';
                if (index < 0 || static_cast<std::size_t>(index) >= window.private_words.size()) row += "missing";
                else row += std::to_string(window.private_words[static_cast<std::size_t>(index)].i);
            }
            // v164: 0_master_v3 dump line 9234 gates the WeapEquip transition into state 10
            // on EXPR[IsNPC == 0]. IsNPC has only a type=0 (variable -> member) binding in the
            // dump and no in-graph writer, so its value comes from whatever created the
            // character. The private character is built by 63555, so this row says whether
            // the new shell got the player flag at all.
            for (std::string_view const name : { std::string_view{ "IsNPC" }, std::string_view{ "IsPlayer" },
                std::string_view{ "iIsPlayer" } })
            {
                const std::int32_t index = name_index(data.stringData->variableNames, name);
                row += ' ';
                row += name;
                row += '=';
                if (index < 0 || static_cast<std::size_t>(index) >= window.private_words.size()) row += "missing";
                else row += std::to_string(window.private_words[static_cast<std::size_t>(index)].i);
            }
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=domain tag={} values='{}'",
                actor_id, request, tag, row);
        };
        // 2026-12-08 retest: the projection already reaches currentDefaultState=10 for one
        // sample (v191) but the equip reference leaves the active set on the next update. That
        // reading comes from the graph variable, which is written by the state machine's own
        // 0xADF129 path but says nothing about where the machine actually sits. Sample the
        // instance that owns the equip transition so "never entered" and "entered then rolled
        // back" become distinguishable in one run.
        std::int32_t equip_state_seen = 0;
        std::int32_t equip_state_last = -1;
        bool equip_state_exited = false;
        // Every distinct state the machine passed through, in order, so one line carries the
        // whole trajectory instead of forcing a diff across five checkpoint rows.
        std::array<std::int32_t, 12> state_trail{};
        std::size_t state_trail_used = 0;
        std::int32_t selector_last_effective[2]{ -1, -1 };
        // v228: Magic_Equip_State/mg is the six-entry machine whose startStateId binds
        // iRightHandType, so it decides whether a staff equip enters StaffRight_Equip_State (8) or
        // MRh_Equip_State (9). The v227 run captured clips from both branches at the same time and
        // UniqueBase then reported ambiguous-base, so record which branch the private machine
        // actually sits in.
        const auto log_magic_equip_machine = [&](std::string_view tag)
        {
            if (!animation::detailed_animation_trace()) return;
            static const std::uintptr_t vtable = RE::VTABLE_hkbStateMachine[0].address();
            // v229: print every instance, not just the first. The v228 run showed the machine the
            // loop found first sitting in state 8 (StaffRight) while MRh_and_MLh_Equip was still
            // activated, so either a second instance runs the other branch or that clip comes from
            // MLh_Equip_State. The count and each instance's pick separate those cases.
            std::size_t matches = 0;
            for (RE::hkbNodeInfo const& node : active_nodes(*graph))
            {
                if (!node.nodeClone || !node.behavior) continue;
                const std::string_view label = name_of(node.nodeClone->name);
                if (label != "Magic_Equip_Behavior") continue;
                if (*reinterpret_cast<std::uintptr_t const*>(node.nodeClone) != vtable) continue;
                ++matches;
                auto const* const machine = static_cast<RE::hkbStateMachine const*>(node.nodeClone);
                const std::int32_t index = machine->currentStateIndexAndEntered >> 1;
                RE::hkbNode const* picked = nullptr;
                if (index >= 0 && static_cast<std::size_t>(index) < machine->states.size())
                {
                    RE::hkbStateMachine::StateInfo const* const state = machine->states[static_cast<std::size_t>(index)];
                    if (state) picked = reinterpret_cast<RE::hkbNode const*>(state->unk58);
                }
                logger::info("PANEL CLIP PROJECTION phase=magic-equip-machine tag={} instance={} clone={:x} "
                    "active={} current={} index={} states={} picked='{}' iRightHandType={} iLeftHandType={}",
                    tag, matches, reinterpret_cast<std::uintptr_t>(node.nodeClone),
                    machine->isActive ? 1 : 0, machine->currentStateID, index, machine->states.size(),
                    picked ? std::string(name_of(picked->name)) : std::string{ "?" },
                    window.inputs[Right_Type].index >= 0 &&
                            static_cast<std::size_t>(window.inputs[Right_Type].index) < window.private_words.size()
                        ? window.private_words[static_cast<std::size_t>(window.inputs[Right_Type].index)].i : -1,
                    window.inputs[Left_Type].index >= 0 &&
                            static_cast<std::size_t>(window.inputs[Left_Type].index) < window.private_words.size()
                        ? window.private_words[static_cast<std::size_t>(window.inputs[Left_Type].index)].i : -1);
            }
            if (matches == 0)
                logger::info("PANEL CLIP PROJECTION phase=magic-equip-machine tag={} found=0", tag);
        };
        const auto sample_state_machine = [&](std::string_view tag)
        {
            const DefaultMachine active = default_machine(*graph);
            RE::hkbStateMachine const* const machine = active.machine;
            const StateMachineSample sample = read_state_machine_sample(machine != nullptr,
                machine ? machine->currentStateID : 0, machine ? machine->startStateID : 0,
                machine ? machine->previousStateID : 0, machine ? machine->currentStateIndexAndEntered : 0,
                machine ? machine->syncVariableIndex : -1, machine ? machine->isActive : false,
                machine ? static_cast<std::int32_t>(machine->states.size()) : 0);
            const bool in_equip_state = sample.found && sample.current_state_id == equipment->outer_state;
            if (in_equip_state)
            {
                ++equip_state_seen;
                equip_state_last = sample.current_state_id;
            }
            else if (sample.found)
            {
                // 2026-12-08 run1: the previous rule only set this before the first equip entry,
                // so a run that entered 10 and rolled back to 0 still reported last=10/held. The
                // contract asks for the entry to be distinguished from the rollback, so the
                // exit must overwrite the value whenever the machine leaves 10.
                if (equip_state_seen > 0) equip_state_exited = true;
                equip_state_last = sample.current_state_id;
            }
            if (sample.found &&
                (state_trail_used == 0 || state_trail[state_trail_used - 1] != sample.current_state_id) &&
                state_trail_used < state_trail.size())
                state_trail[state_trail_used++] = sample.current_state_id;
            // The synced word the engine resolves from +0x7C is what feeds currentDefaultState;
            // printing the resolved slot value makes the two readings check each other.
            std::int32_t sync_word = -1;
            if (sample.sync_variable_index >= 0 &&
                static_cast<std::size_t>(sample.sync_variable_index) < window.private_words.size())
                sync_word = window.private_words[static_cast<std::size_t>(sample.sync_variable_index)].i;
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=sm tag={} found={} matches={} "
                "state={} state-index={} entered={} start={} previous={} sync-index={} sync-word={} active={} states={} "
                "equip-state={} can-reach-equip={}",
                actor_id, request, tag, sample.found ? 1 : 0, active.matches, sample.current_state_id,
                sample.state_index, sample.entered ? 1 : 0, sample.start_state_id, sample.previous_state_id,
                sample.sync_variable_index, sync_word, sample.is_active ? 1 : 0, sample.state_count,
                in_equip_state ? 1 : 0, state_machine_can_reach_equip(sample) ? 1 : 0);
            return sample;
        };
        // Selector effective-index sampling. The retest table asks for the requested index at
        // +0x58 and the effective index at +0x59 at both levels, because a selector that keeps
        // its index does not ask for an active-node rebuild while one that changes it does
        // (0xAE91B6 sets updateActiveNodes).
        const auto sample_selector = [&](std::string_view name, std::size_t slot, std::string_view tag)
        {
            SelectorIndexSample sample{};
            for (RE::hkbNodeInfo const& node : active_nodes(*graph))
            {
                RE::hkbNode const* const candidate = node.nodeClone ? node.nodeClone : node.nodeTemplate;
                if (!candidate) continue;
                char const* const raw = candidate->name.c_str();
                if (!raw || std::string_view{ raw } != name) continue;
                auto const* const bytes = reinterpret_cast<std::byte const*>(candidate);
                std::int8_t requested = 0;
                std::int8_t effective = 0;
                std::memcpy(&requested, bytes + 0x58, sizeof(requested));
                std::memcpy(&effective, bytes + 0x59, sizeof(effective));
                std::int32_t count = 0;
                std::memcpy(&count, bytes + 0x50, sizeof(count));
                sample = read_selector_index_sample(true, requested, effective, count, selector_last_effective[slot]);
                selector_last_effective[slot] = effective;
                break;
            }
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=selector tag={} name='{}' found={} "
                "requested={} effective={} generators={} changed={}",
                actor_id, request, tag, name, sample.found ? 1 : 0, sample.requested, sample.effective,
                sample.generator_count, sample.changed ? 1 : 0);
            return sample;
        };
        // v200: the first drive step is where Weap_Equip_State(10) becomes 0, and two different
        // mechanisms fit. `63602` runs its own zero-time update (`63587` with dt=0) before the
        // explicit dt=1/60 step; either that internal pass replaces the machine instance, or the
        // outer machine's own event drain commits 0 on the instance we already sampled. Identity
        // is the nodeClone pointer, because only that separates the two. The queue header rides
        // along: 63602 sets the shell's +0x243 and 63583 clears the queue cursor/count when it
        // sees that flag, so a moving queue is the only direct signature of that branch.
        std::array<MachineIdentitySample, Substep_Sample_Limit> substep_samples{};
        std::size_t substep_count = 0;
        std::uint64_t last_queue_hash = 0;
        bool last_queue_valid = false;
        const auto sample_machine_identity = [&](std::string_view tag)
        {
            const auto [machine, node_template, matches] = default_machine(*graph);
            const std::uintptr_t authored = reinterpret_cast<std::uintptr_t>(node_template);
            std::uint64_t queue_hash = 0;
            bool queue_hashed = false;
            EventQueueSnapshot queue_snapshot{};
            if (void const* const queue = character.eventQueue.get())
            {
                queue_hash = snapshot_hash({ static_cast<std::byte const*>(queue), Queue_Header_Bytes });
                queue_hashed = true;
                // v201: read the ring by the layout 63583's clear branch and the 58344 drain both
                // use (the instruction RVAs are in the policy header). Bounded and bounds-checked:
                // the header is only trusted when the cursor sits inside the ring and the count
                // fits the capacity, so a torn or unusual ring reports `implausible` rather than
                // dereferencing nonsense.
                const auto* const bytes = static_cast<std::byte const*>(queue);
                std::int32_t capacity = 0;
                std::int32_t cursor = 0;
                std::int32_t count = 0;
                std::memcpy(&capacity, bytes + Event_Queue_Capacity_Offset, sizeof(capacity));
                std::memcpy(&cursor, bytes + Event_Queue_Cursor_Offset, sizeof(cursor));
                std::memcpy(&count, bytes + Event_Queue_Count_Offset, sizeof(count));
                std::array<std::int32_t, Event_Queue_Element_Limit> ids{};
                std::size_t read_count = 0;
                const bool header_plausible = capacity > 0 && count >= 0 && count <= capacity &&
                    (count == 0 || (cursor >= 0 && cursor < capacity));
                if (header_plausible && count > 0)
                {
                    std::uintptr_t array = 0;
                    std::memcpy(&array, bytes + Event_Queue_Array_Offset, sizeof(array));
                    const std::size_t want = static_cast<std::size_t>(
                        std::min(count, static_cast<std::int32_t>(Event_Queue_Element_Limit)));
                    if (array)
                    {
                        for (std::size_t i = 0; i < want; ++i)
                        {
                            const std::size_t index = (static_cast<std::size_t>(cursor) + i) %
                                static_cast<std::size_t>(capacity);
                            auto const* const element = reinterpret_cast<std::byte const*>(
                                array + index * Event_Queue_Element_Stride);
                            std::memcpy(&ids[i], element, sizeof(ids[i]));
                        }
                        read_count = want;
                    }
                }
                queue_snapshot = read_event_queue_snapshot(true, count, cursor, capacity,
                    std::span{ ids.data(), read_count });
            }
            const MachineIdentitySample sample = read_machine_identity_sample(machine != nullptr,
                reinterpret_cast<std::uintptr_t>(machine), authored, machine ? machine->currentStateID : 0,
                machine ? machine->currentStateIndexAndEntered : 0, machine ? machine->isActive : false,
                active_nodes(*graph).size(), queue_hash, queue_hashed, last_queue_hash, last_queue_valid);
            last_queue_hash = queue_hash;
            last_queue_valid = queue_hashed;
            if (substep_count < substep_samples.size()) substep_samples[substep_count] = sample;
            ++substep_count;
            // v201: the queue content is what 63583 discards when the clear branch fires, so it is
            // printed beside the header hash instead of being inferred from it. `holds-weap-equip`
            // answers the round's question directly; the id list is the evidence behind it.
            std::array<char, 96> event_ids{};
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=substep tag={} idx={} found={} matches={} "
                "instance={:#x} authored={:#x} state={} state-index={} entered={} active={} nodes={} "
                "queue={:016x} queue-changed={} queue-count={} queue-cursor={} queue-capacity={} "
                "queue-ids='{}' queue-truncated={} queue-implausible={} holds-request-event={}",
                actor_id, request, tag, substep_count, sample.found ? 1 : 0, matches, sample.instance, sample.authored,
                sample.state_id, sample.state_index, sample.entered ? 1 : 0, sample.is_active ? 1 : 0,
                sample.active_nodes, sample.queue_hash, sample.queue_changed ? 1 : 0,
                queue_snapshot.count, queue_snapshot.cursor, queue_snapshot.capacity,
                format_event_ids(queue_snapshot, event_ids).data(), queue_snapshot.truncated ? 1 : 0,
                queue_snapshot.implausible ? 1 : 0, snapshot_holds_event(queue_snapshot, event_id) ? 1 : 0);
            return sample;
        };
        log_domain("setup-ready");
        sample_state_machine("setup-ready");
        sample_selector("Weap_Equip_MSG", 0, "setup-ready");
        sample_selector("MacEquipMSG", 1, "setup-ready");
        window.inputs[Right_Type].value = right_type;
        // Keep the v204 A/B scoped to the path with measured equipped-word semantics.
        if (equipment->keep_observed_off_hand)
            window.inputs[Right_Equipped].value =
                equipped_write_value(a_equipped_write, window.inputs[Right_Equipped].value, right_type);
        else
            window.inputs[Left_Type].value = left_type;
        window.inputs[In_Move_Template].value = equipment->left_state ? 1 : 0;
        write_inputs(window);
        static const REL::Relocation<DispatchEvent> dispatch{ REL::ID(58377) };
        const auto dispatch_event = [&](std::int32_t id)
        {
            RE::hkbEvent event{};
            event.id = static_cast<RE::hkbEventBase::SystemEventIDs>(id);
            dispatch(graph, scratch->context(), &event);
        };
        static const REL::Relocation<FramePipeline> pipeline{ REL::ID(63602) };
        static const REL::Relocation<EngineUpdateWrapper> engine_update{ REL::ID(63587) };
        static const REL::Relocation<SamplingBranch> sample{ REL::ID(63581) };
        const auto drive_step = [&](float timestep, unsigned step)
        {
            bool const a_trace_substeps = step == 1;
            // v158: replicate the G2-verified recipe from drive_graph_step rather than the
            // bare 58329 hkbBehaviorGraph::Update call. v157 showed dispatch moving active
            // 97 to 111 while three 58329 updates left it at 111 with single-play=0: the
            // engine only rebuilds active nodes and activates clip generators when its own
            // per-frame wrapper runs. Order and record layout follow
            // drive_step_policy.h / independent_graph.cpp exactly.
            //
            // v200: the first step is the one that rolls 10 back to 0, so it is the only step
            // sampled at the internal boundaries. 63602 splits into an internal zero-time
            // 63587 and a tail; the explicit call below is the real-time step. A pointer that
            // changes across one of these four boundaries is an instance replacement; a pointer
            // that holds while the state word drops is a commit on the instance we already have.
            if (a_trace_substeps) sample_machine_identity("before-pipeline");
            // v202 A/B: `shared` passes the loaded private shell as both arguments, which is the
            // shape this projection has used since v158. `separate` follows the signed-off
            // independent-graph recipe: construct an empty shell, hand 63602 the shell and the
            // real graph as distinct objects, then destroy the shell. 63602 keeps them apart
            // (r13 = shell, rsi = target) and writes +0x243 on the shell while reading the target
            // graph through [shell+0x208], so the two shapes are not equivalent even though the
            // loaded-shell path happens to populate both fields.
            if (a_pipeline_shell == PipelineShellMode::e_separate)
            {
                static const REL::Relocation<ConstructShell> construct_shell{ REL::ID(63555) };
                static const REL::Relocation<DestroyShell> destroy_shell{ REL::ID(63556) };
                alignas(0x10) std::array<std::byte, sizeof(RE::BShkbAnimationGraph)> storage{};
                RE::BShkbAnimationGraph* const empty_shell = construct_shell(
                    reinterpret_cast<RE::BShkbAnimationGraph*>(storage.data()), nullptr, false);
                pipeline(empty_shell, &scratch->shell());
                destroy_shell(empty_shell);
            }
            else
            {
                pipeline(&scratch->shell(), &scratch->shell());
            }
            if (a_trace_substeps) sample_machine_identity("after-pipeline");
            graph->updateActiveNodes = true;
            alignas(8) std::array<std::byte, 0x30> record{};
            std::memcpy(record.data(), &timestep, sizeof(timestep));
            record[0x2B] = std::byte{ 1 };
            record[0x2C] = std::byte{ 1 };
            record[0x2E] = std::byte{ 1 };
            engine_update(&scratch->shell(), record.data(), 0);
            if (step != 0) sample_playback_step(window, *graph, step);
            if (a_trace_substeps) sample_machine_identity("after-engine-update");
            scratch->shell().numAnimBones = static_cast<std::uint16_t>(character.numPoseLocal);
            sample(&scratch->shell(), static_cast<std::uint16_t>(scratch->shell().numAnimBones));
            if (a_trace_substeps) sample_machine_identity("after-sample");
        };

        if (equipment->readied)
        {
            // Only the unequip request is armed. Priming uses the old hand types and advances
            // the same private graph to a readied state through native events.
            const ReadiedRoute& prime = *equipment->readied;
            const auto current_state = [&]()
            {
                const DefaultMachine active = default_machine(*graph);
                return active.matches == 1 && active.machine->isActive ? active.machine->currentStateID : -1;
            };
            const std::int32_t start_state = current_state();
            std::int32_t state = start_state;
            unsigned steps = 0;
            const auto pump_while = [&](std::int32_t from)
            {
                while (state == from && steps < Readied_Prime_Steps && window.capture.failure.empty())
                {
                    drive_step(Time_Step, 0);
                    ++steps;
                    state = current_state();
                }
            };
            if (state == MT_Behavior_State_Id)
            {
                const std::int32_t enter = equip_event(*graph, prime.enter);
                if (enter < 0) return fallback("unequip-prime-event-unavailable", prime.enter);
                dispatch_event(enter);
                state = current_state();
                pump_while(MT_Behavior_State_Id);
            }
            if (state == prime.equip_state && window.capture.failure.empty())
            {
                const std::int32_t finish = equip_event(*graph, prime.finish);
                if (finish < 0) return fallback("unequip-prime-event-unavailable", prime.finish);
                dispatch_event(finish);
                state = current_state();
                pump_while(prime.equip_state);
            }
            if (state == prime.ready_state && window.capture.failure.empty())
            {
                drive_step(Time_Step, 0);
                ++steps;
                state = current_state();
            }
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=unequip-prime enter={} finish={} "
                "start-state={} expected={} state={} steps={} armed={}", actor_id, request, prime.enter, prime.finish,
                start_state, prime.ready_state, state, steps, window.armed);
            if (!window.capture.failure.empty()) return fallback(window.capture.failure, "unequip-prime");
            if (state != prime.ready_state) return fallback("unequip-readied-state-unavailable", std::to_string(state));
            source_control.checkpoint("after-unequip-prime");
            sample_state_machine("before-unequip");
        }

        const std::span baseline_nodes = active_nodes(*graph);
        if (baseline_nodes.empty()) return fallback("active-topology-unavailable", "before-dispatch");
        std::array<ActiveIdentity, Parent_Chain_Active_Node_Limit> baseline;
        const std::span<ActiveIdentity const> before{ baseline.data(), baseline_nodes.size() };
        std::ranges::transform(baseline_nodes, baseline.begin(), [](RE::hkbNodeInfo const& node)
        { return ActiveIdentity{ node.nodeTemplate, node.behavior }; });

        logger::info("PANEL CLIP PROJECTION actor={:08x} request={} posture=standing phase=dispatch event={} id={} "
            "sneak={} locomotion={} right-type={} right-equipped={} left-type={} left-equipped={} magic={} left-ready={} right-ready={} in-mt={} "
            "pipeline-shell={} target-state={} target-left-state={} action={}",
            actor_id, request, equipment->event, event_id, readback(Sneak), readback(Locomotion), readback(Right_Type), readback(Right_Equipped),
            readback(Left_Type), readback(Left_Equipped), readback(Magic), readback(Left_Magic), readback(Right_Magic),
            readback(In_Move_Template), pipeline_shell_mode_name(a_pipeline_shell), equipment->outer_state,
            equipment->left_state ? static_cast<std::int32_t>(*equipment->left_state) : -1, action);

        UniqueBase base;
        std::size_t checked = 0;
        // v220: only the dispatch round may name the base. The equip clip activates during
        // dispatch and the machine has usually returned to the idle set by the first update, so
        // a later round can only contribute idles. The 2026-12-13 v219 run took
        // MRh_and_MLh_ForceEquip.hkx at dispatch and MLh_Idle.hkx at update step 2, and the
        // second name made UniqueBase report ambiguous-base, dropping a correct transition.
        bool base_sealed = false;
        const auto collect = [&](std::string_view phase, unsigned step)
        {
            const std::span clips{ window.clips.data() + checked, window.clip_count - checked };
            checked = window.clip_count;
            UniqueBase ignored;
            const bool resolved = collect_standing_clips(*graph, clips, before, *equipment,
                base_sealed ? ignored : base, actor_id, request, phase, step);
            if (step == 0) base_sealed = true;
            return resolved;
        };
        // v172: path-one check. The children that decide the equip branch are shareable and read
        // the source graph's value array, while the projection writes its own private one. Sample
        // the child's table on both sides of the dispatch so one run can settle whether it already
        // holds the target weapon type or still sees the pre-write value.
        // v177: that sample ran before the child was activated (no value set at all), so it could
        // not answer. Read all three candidate tables by pointer identity instead: private,
        // child, source. Pointer equality settles "which array does the selector read" without
        // depending on when the reference target gets activated. The inputs were already written
        // just above for the dispatch log, so this only reads.
        sample_input_tables(*graph, *source_graph, "before-dispatch");
        // v235: the playback trace is no longer diagnostic-only: a projected transition can
        // carry the private graph's native playback direction (the crossbow unequip state
        // activates the equip asset with speed -1), so the controller needs it to replay the
        // authored move backwards. It stays request-local and bounded to Capture_Limit.
        window.playback = std::make_unique<std::array<PlaybackTrace, Capture_Limit>>();
        window.dispatching = true;
        window.armed = true;
        dispatch_event(event_id);
        window.dispatching = false;
        if (window.playback) window.dispatch_count = window.clip_count;
        sample_input_tables(*graph, *source_graph, "after-dispatch");
        // v179: the clone-gate census. Every clone/instance/sync consumer tests cloneState for
        // kClone first, so one distribution line says whether the equip reference is special or
        // the whole private graph simply never clones.
        census_clone_gate(*graph, *source_graph, "after-dispatch");
        // v181: every reference generator's child is listed with its value-table state, so
        // WeapEquipBFR (child has no table) sits beside MT_BehaviorBFR (child's nodes clone)
        // in the same run. That comparison separates "loader never recursed" from "this file
        // is special".
        log_reference_children(*graph, "private-after-dispatch");
        // v182: the same listing for the engine's own graph. The private child having no
        // word array only matters if the source child has one; if both are empty, the
        // selector must be reading through a different path than its own variableValueSet.
        log_reference_children(*source_graph, "source-after-dispatch");
        // v183: the binding reads nodeInfo->nodeClone as a graph (0xAE5080). This prints that
        // chain for the selector whose member decides the equip branch, in both graphs.
        // v184: the selector that actually sits in the active set is Weap_Equip_MSG (n=13,
        // var[12]=iRightHandType); its index 4 is another manual selector, MacEquipMSG, and
        // that one holds Mac_Equip. WeapRightReplace_ForceEquipMSG is a different n=13
        // selector with index 4 = Mac_Equip directly, but it is not what runs here.
        log_selector_addressing(*graph, *source_graph, "Weap_Equip_MSG", "after-dispatch");
        log_selector_addressing(*graph, *source_graph, "MacEquipMSG", "after-dispatch");
        // v185: the binding reads context->character->behaviorGraph (0xAE5080 prologue), so
        // print that object beside the two graphs. This is the table the selector actually
        // sees, independent of the node's own graph or the BFR child.
        log_context_table(scratch->context(), *graph, *source_graph, "after-dispatch");
        // v186: the table and value are already confirmed correct, so the last link is the
        // bindable itself: is a kGet binding for the selector index actually attached?
        log_selector_binding(*graph, "Weap_Equip_MSG", "after-dispatch");
        log_selector_binding(*graph, "MacEquipMSG", "after-dispatch");
        if (!window.capture.failure.empty()) return fallback(window.capture.failure, "dispatch");
        if (!collect("dispatch", 0)) return fallback("active-topology-unavailable", "dispatch");
        source_control.checkpoint("after-dispatch");
        sample_state_machine("after-dispatch");
        log_magic_equip_machine("after-dispatch");
        sample_selector("Weap_Equip_MSG", 0, "after-dispatch");
        sample_selector("MacEquipMSG", 1, "after-dispatch");
        logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=step step=0 active={} captured={}",
            actor_id, request, active_nodes(*graph).size(), window.clip_count);

        for (unsigned step = 1; step <= Update_Steps; ++step)
        {
            write_inputs(window);
            log_context_table(scratch->context(), *graph, *source_graph, "before-update");
            // v200: only the first step walks the rollback, so the extra four boundaries stay
            // on step 1. Later steps keep the original single-sample shape.
            const bool trace_substeps = step == 1;
            if (trace_substeps)
            {
                substep_count = 0;
                last_queue_valid = false;
            }
            drive_step(Time_Step, step);
            if (!window.capture.failure.empty()) return fallback(window.capture.failure, "update");
            // v172: sample after the first update, when the reference target has been activated and
            // its value array exists. Sampling before the dispatch found no reference node at all
            // (active=97), so that instant cannot answer what the child reads.
            // v177: drive-done reports the same three tables, so a run whose child only became
            // readable at the last step still yields the pointer comparison.
            if (step == 1)
                sample_child_values(*graph, "after-update-1");
            sample_input_tables(*graph, *source_graph, step == Update_Steps ? "drive-done" : "after-update");
            // v179: re-census after the update so the line shows whether the activation walk
            // changed any entry's cloneState (kDefault -> kClone would mean the engine clones on
            // demand and the earlier reading was simply too early).
            if (step == 1 || step == Update_Steps)
                census_clone_gate(*graph, *source_graph, step == Update_Steps ? "drive-done" : "after-update-1");
            if (!collect("update", step)) return fallback("active-topology-unavailable", "update");
            logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=step step={} active={} captured={}",
                actor_id, request, step, active_nodes(*graph).size(), window.clip_count);
            sample_state_machine(step == 1 ? "after-update-1" : "after-update");
            sample_selector("Weap_Equip_MSG", 0, step == 1 ? "after-update-1" : "after-update");
            sample_selector("MacEquipMSG", 1, step == 1 ? "after-update-1" : "after-update");
            if (trace_substeps)
            {
                // The first step's verdict: which boundary the transition state left at, where it
                // went, whether the machine instance survived, and whether the queue header moved
                // in the same span. v205: the exit target decides completion, because the same
                // state id completes an unequip (-> 0) and reverts an equip (-> 0). The path name
                // now carries that verdict instead of calling every same-clone exit a write.
                const std::span samples{ substep_samples.data(), std::min(substep_count, substep_samples.size()) };
                const RollbackVerdict verdict = classify_substep_rollback(samples, equipment->outer_state);
                // Two 48-byte traces cover eight boundaries with room for three-digit ids.
                std::array<char, 48> states{};
                std::array<char, 48> instances{};
                logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=substep-summary "
                    "samples={} recorded={} entered-index={} exited-index={} path={} exited-state={} "
                    "completed={} queue-changed={} pipeline-shell={} states='{}' instances='{}'",
                    actor_id, request, substep_count, samples.size(), verdict.entered_index + 1, verdict.exited_index + 1,
                    rollback_path_name(verdict.path), verdict.exited_state, verdict.completed ? 1 : 0,
                    verdict.queue_changed ? 1 : 0, pipeline_shell_mode_name(a_pipeline_shell),
                    format_state_trace(samples, states).data(), format_instance_trace(samples, instances).data());
            }
        }
        log_playback(window, actor_id, request, action, base.ambiguous());
        source_control.checkpoint("before-cleanup");
        logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=drive-done steps={} captured={} armed={} "
            "capture-calls={} single-play={} active={} mode-gate={}", actor_id, request, Update_Steps, window.clip_count,
            window.armed, window.capture_calls, window.single_play_calls, active_nodes(*graph).size(),
            capture_mode_gate_name(a_mode_gate));
        log_domain("drive-done");
        sample_state_machine("drive-done");
        log_magic_equip_machine("drive-done");
        std::array<char, 96> trail{};
        for (std::size_t i = 0; i < state_trail_used; ++i)
        {
            char const* const arrow = i == 0 ? "" : "->";
            std::size_t used = std::strlen(trail.data());
            std::snprintf(trail.data() + used, trail.size() - used, "%s%d", arrow, state_trail[i]);
        }
        std::array<char, 64> modes{};
        for (std::size_t i = 0; i < window.prefilter_count && i < window.prefilter_modes.size(); ++i)
        {
            std::size_t used = std::strlen(modes.data());
            std::snprintf(modes.data() + used, modes.size() - used, "%s%d", i == 0 ? "" : ";",
                window.prefilter_modes[i]);
        }
        logger::info("PANEL CLIP PROJECTION actor={:08x} request={} phase=sm-summary group={} entered={} last={} "
            "exited={} trail='{}' outcome={} captured={} capture-calls={} single-play={} mode-gate={} "
            "captured-names='{}' prefilter-modes='{}' action={}",
            actor_id, request, equipped_group, equip_state_seen, equip_state_last,
            equip_state_exited ? 1 : 0, trail.data(),
            state_machine_outcome_name(classify_state_machine_outcome(equip_state_last >= 0, equip_state_seen > 0,
                equip_state_exited, equip_state_last, unequip)),
            window.clip_count, window.capture_calls, window.single_play_calls,
            capture_mode_gate_name(a_mode_gate), window.prefilter_names.data(), modes.data(), action);
        if (base.ambiguous()) return fallback("ambiguous-base");
        if (base.name().empty()) return fallback(unequip ? "no-standing-unequip-activation" : "no-standing-equip-activation");
        // v160: the confirm step that re-collected clips after all three updates required the
        // captured clip to still be listable at the end of the drive. v159 showed why that
        // cannot hold: the equip clip activates during dispatch (new-active=true,
        // standing-state=0, base=1HM_Equip.hkx) and the graph has already returned to the
        // idle set by step 1 (active 112 -> 97), so the clip is gone and confirm rejected a
        // correct result. The dispatch-time capture plus UniqueBase's single-name rule are
        // the evidence; no post-drive re-collection is needed. v232: when the dispatch round
        // holds several selected clips, the one on the shallowest chain names the base.
        ProjectedClip resolved;
        resolved.base = base.name();
        resolved.event = equipment->event;
        resolved.segment_hands = selected_hands;
        resolved.request = request;
        for (std::size_t index = 0; index < window.dispatch_count; ++index)
        {
            CapturedClip const& item = window.clips[index];
            if (!item.trace || !item.trace->kept) continue;
            PlaybackTrace const& trace = *item.trace;
            resolved.consider(item.name.data(), { index, item.id, trace.after, trace.first, trace.third, trace.retired });
        }
        scratch.reset();
        if (!source_control.finish()) return fallback("source-control-mismatch");
        return resolved;
    }

    PrivateShellPrediction predict_on_private_shell(RE::BShkbAnimationGraph const& source,
        std::string_view event_name, std::int32_t event_id, std::uint32_t actor_id, std::uint64_t request,
        std::int32_t virtual_pre_right_type, std::int32_t virtual_pre_left_type,
        std::array<std::uint32_t, 2> virtual_pre_hands,
        GenericContextSnapshot const* a_pre)
    {
        const auto shell_start = std::chrono::steady_clock::now();
        PrivateShellPrediction result;
        if (a_pre)
            result.context_mode = "generic-snapshot";
        const auto refuse = [&result](std::string_view reason)
        {
            result.reason.assign(reason);
            return result;
        };

        if (REL::Module::get().version() != SKSE::RUNTIME_SSE_1_6_1170)
            return refuse("unsupported-runtime");
        const std::string_view route = oar::clip_activate::projection_route();
        if (!s_installed || route.empty() || !shared_callbacks_intact() || !hook_intact(s_rebuild) ||
            !hook_intact(s_bindings) || !hook_intact(s_default_update) ||
            (s_linked_update.address && !hook_intact(s_linked_update)) ||
            !std::ranges::all_of(s_clones, [](auto const& hook) { return hook_intact(hook); }))
            return refuse("hooks-unavailable");
        if (s_window) return refuse("nested-scope");
        RE::UI* const ui = RE::UI::GetSingleton();
        if (!ui || !ui->GameIsPaused()) return refuse("ui-not-paused");
        if (event_name.empty() || event_name.find('\'') != std::string_view::npos)
            return refuse("invalid-event-name");

        RE::hkMemoryRouter const* const router = RE::hkMemoryRouter::GetInstancePtr();
        const auto* const monitor_slot = reinterpret_cast<std::uint32_t const*>(REL::Module::get().base() + Monitor_Tls_Rva);
        if (!router || !router->Heap || !TlsGetValue(*monitor_slot))
            return refuse("havok-thread-unavailable");

        RE::hkbCharacter const& original = source.characterInstance;
        RE::hkbBehaviorGraph const* const source_graph = original.behaviorGraph.get();
        RE::hkbCharacterSetup const* const setup = original.setup.get();
        RE::hkaSkeleton const* const skeleton = setup ? setup->animationSkeleton.get() : nullptr;
        RE::hkbAnimationBindingSet const* const bindings = binding_set(original);
        if (!source_graph || !source_graph->rootGenerator || !source_graph->data ||
            !source_graph->data->stringData ||
            !source_graph->variableValueSet || !original.projectData || !source.projectDBData ||
            !skeleton || !setup->data || !bindings || !skeleton->referencePose.data() ||
            skeleton->bones.size() <= 0 || skeleton->referencePose.size() != skeleton->bones.size())
            return refuse("source-project-unavailable");
        if (a_pre)
        {
            const BoundedActiveNodes source_nodes = read_generic_active_nodes(*source_graph);
            if (!source_nodes.container_ok || !source_nodes.entries_safe || source_nodes.items.empty())
                return refuse("source-project-unavailable");
        }
        else if (active_nodes(*source_graph).empty())
        {
            return refuse("source-project-unavailable");
        }

        Window window{};
        window.source_graph = source_graph;
        window.mode_gate = CaptureModeGate::e_looping;
        window.heap = router->Heap;
        window.capture.state = &window;
        window.capture.observe = &capture_clip;
        window.source_words = words_of(*static_cast<RE::hkbVariableValueSet const*>(source_graph->variableValueSet.get()));
        if (a_pre)
        {
            window.generic_context = true;
            window.generic_words = a_pre->words;
            window.generic_writable = a_pre->variable_writable;
            window.generic_bool = a_pre->variable_bool;
        }
        RE::hkbBehaviorGraphData const& data = *source_graph->data;
        for (std::size_t i = 0; i < Input_Names.size(); ++i)
        {
            const std::int32_t index = name_index(data.stringData->variableNames, Input_Names[i]);
            if (a_pre)
            {
                if (index < 0 || index >= data.variableInfos.size() ||
                    static_cast<std::size_t>(index) >= a_pre->words.size() ||
                    static_cast<std::size_t>(index) >= a_pre->variable_writable.size() ||
                    static_cast<std::size_t>(index) >= a_pre->variable_bool.size() ||
                    !a_pre->variable_writable[static_cast<std::size_t>(index)])
                    return refuse("input-unavailable");
                const std::size_t slot = static_cast<std::size_t>(index);
                const std::int32_t value = a_pre->variable_bool[slot] ?
                    (a_pre->words[slot] != 0 ? 1 : 0) :
                    a_pre->words[slot];
                window.inputs[i] = { index, value };
                continue;
            }
            if (index < 0 || index >= data.variableInfos.size() ||
                static_cast<std::size_t>(index) >= window.source_words.size())
            {
                if (i == In_Move_Template)
                {
                    window.inputs[i] = { -1, 0 };
                    continue;
                }
                return refuse("input-unavailable");
            }
            const RE::hkbVariableInfo::VariableType type = data.variableInfos[index].m_type.get();
            if (type < RE::hkbVariableInfo::VARIABLE_TYPE_BOOL || type > RE::hkbVariableInfo::VARIABLE_TYPE_INT32 ||
                ((i == Right_Type || i == Right_Equipped || i == Left_Type) &&
                    type == RE::hkbVariableInfo::VARIABLE_TYPE_BOOL))
                return refuse("input-type");
            const std::int32_t word = window.source_words[static_cast<std::size_t>(index)].i;
            const std::int32_t observed = type == RE::hkbVariableInfo::VARIABLE_TYPE_BOOL ? (word & 0xFF) != 0 : word;
            window.inputs[i] = { index, i <= Locomotion ? 0 : observed };
        }

        RebuildScope rebuild_scope(window);
        oar::clip_activate::ProjectionScope clip_scope(window.capture);
        SourceControl source_control(original, actor_id, request, a_pre != nullptr);
        if (!source_control.ready()) return refuse("source-control-unavailable");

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

        static const REL::Relocation<LoadGraph> load_project{ REL::ID(63585) };
        std::optional<ScratchShell> scratch;
        for (std::size_t index = 0; index < try_count; ++index)
        {
            ScratchShell& candidate = scratch.emplace(window, actor_id, request);
            const bool loaded = load_project(&candidate.shell(), tries[index].second.c_str(), false);
            RE::hkbCharacter const& candidate_character = candidate.character();
            RE::hkbBehaviorGraph const* const candidate_graph = candidate_character.behaviorGraph.get();
            const bool matching = loaded && candidate_character.projectData.get() == project &&
                candidate.shell().projectDBData == source.projectDBData && candidate_graph &&
                candidate_graph->data.get() == &data &&
                candidate_graph->rootGenerator == source_graph->rootGenerator &&
                binding_set(candidate_character) == bindings;
            if (matching) break;
            scratch.reset();
        }
        if (!scratch)
        {
            result.source_control_ok = source_control.finish();
            return refuse("project-load-unavailable");
        }

        const auto load_done = std::chrono::steady_clock::now();
        RE::hkbCharacter& character = scratch->character();
        RE::hkbBehaviorGraph* const graph = character.behaviorGraph.get();
        const auto refuse_loaded = [&](std::string_view reason)
        {
            scratch.reset();
            result.source_control_ok = source_control.finish();
            return refuse(reason);
        };
        if (!scratch->isolated() || !character.eventQueue ||
            character.eventQueue.get() == original.eventQueue.get() || !character.worldFromModel ||
            character.worldFromModel == original.worldFromModel || character.poseLocal || !character.setup ||
            character.setup->animationSkeleton.get() != skeleton ||
            character.setup->data.get() != setup->data.get())
        {
            return refuse_loaded("private-character-not-isolated");
        }
        if (!graph || graph == source_graph || graph != scratch->shell().behaviorGraph ||
            graph->isActive || graph->activeNodes || graph->activeNodeTemplateToIndexMap ||
            graph->activeNodesChildrenIndices || graph->variableValueSet ||
            !graph->nodeTemplateToCloneMap || !graph->nodeCloneToTemplateMap ||
            graph->nodeTemplateToCloneMap == source_graph->nodeTemplateToCloneMap ||
            graph->nodeCloneToTemplateMap == source_graph->nodeCloneToTemplateMap)
        {
            return refuse_loaded("loaded-runtime-not-private");
        }
        if (!graph->pseudoRandomGenerator.get() ||
            (source_graph->pseudoRandomGenerator.get() &&
                graph->pseudoRandomGenerator.get() == source_graph->pseudoRandomGenerator.get()))
        {
            return refuse_loaded("prng-not-private");
        }

        if (preflight_authored(window, *graph->rootGenerator))
        {
            return refuse_loaded("authored-preflight-failed");
        }
        const auto preflight_done = std::chrono::steady_clock::now();
        result.load_us = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(preflight_done - shell_start).count());

        window.capture.character = &character;
        window.capture.root = graph;
        static const REL::Relocation<ActivateCharacter> activate{ REL::ID(58453) };
        activate(&character);
        const std::string activation_failure(window.capture.failure);
        const bool legacy_initial_nodes_empty = !a_pre && active_nodes(*graph).empty();
        if (!window.capture.failure.empty() || !graph->isActive || legacy_initial_nodes_empty ||
            !character.poseLocal || character.poseLocal == original.poseLocal ||
            window.active_rebuilds == 0 ||
            !(a_pre ? generic_private_active_nodes(window, *graph) : private_active_nodes(window, *graph)) ||
            !graph->variableValueSet)
        {
            return refuse_loaded(activation_failure.empty() ?
                std::string_view("private-activation-incomplete") :
                std::string_view(activation_failure));
        }
        auto private_words = words_of(*static_cast<RE::hkbVariableValueSet*>(graph->variableValueSet.get()));
        if (private_words.empty() || private_words.data() == window.source_words.data())
        {
            return refuse_loaded("private-words-not-private");
        }

        const auto activate_done = std::chrono::steady_clock::now();
        result.activate_us = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(activate_done - preflight_done).count());

        std::optional<GenericContextApplication> generic_application;
        if (a_pre)
        {
            const auto context_start = std::chrono::steady_clock::now();
            GenericContextApplication applied = apply_generic_snapshot_context(
                scratch->shell(), *graph, *a_pre, private_words, window);
            const auto context_end = std::chrono::steady_clock::now();
            result.context_us = static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::microseconds>(context_end - context_start).count());
            if (!applied.ok)
                return refuse_loaded(applied.reason);

            result.context_mode = "generic-snapshot";
            result.ctx_words_written = applied.words_written;
            result.ctx_index_words_skipped = applied.index_words_skipped;
            result.ctx_sm_src = applied.replay_counts.source;
            result.ctx_sm_replayed = applied.replay_counts.replayed;
            result.ctx_sm_cs_bound = applied.replay_counts.cs_bound;
            result.ctx_sm_unmatched = applied.replay_counts.unmatched;
            result.ctx_sm_ambiguous = applied.replay_counts.ambiguous;
            result.ctx_sm_badstate = applied.replay_counts.bad_state;
            result.ctx_sm_transition_skip = applied.replay_counts.transition_skipped;
            result.virtual_context_used = true;
            result.consumed_pre_right_graph_type = -1;
            result.consumed_pre_left_graph_type = -1;
            result.consumed_pre_right_equip_type = -1;
            result.consumed_pre_left_equip_type = -1;
            result.consumed_pre_hands = a_pre->hands_form;
            result.hand_source = "latched-snapshot";
            generic_application = std::move(applied);
        }

        const bool use_virtual_context = !a_pre && (event_name == "Unequip" && event_id >= 0);
        if (use_virtual_context)
        {
            const auto context_start = std::chrono::steady_clock::now();
            const std::string_view context_result = apply_unequip_private_context(
                scratch->shell(), *graph, data, private_words,
                virtual_pre_right_type, virtual_pre_left_type, window);
            const auto context_end = std::chrono::steady_clock::now();
            result.context_us = static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::microseconds>(context_end - context_start).count());
            if (context_result != "ok") return refuse_loaded(context_result);
            if (!window.capture.failure.empty()) return refuse_loaded("sync-bindings-failed");
            result.virtual_context_used = true;
            result.consumed_pre_right_graph_type = virtual_pre_right_type;
            result.consumed_pre_left_graph_type = virtual_pre_left_type;
            result.consumed_pre_right_equip_type = virtual_pre_right_type != 0 ? virtual_pre_right_type : 0;
            result.consumed_pre_left_equip_type = virtual_pre_left_type != 0 ? virtual_pre_left_type : 0;
            result.consumed_pre_hands = virtual_pre_hands;
            result.hand_source = "previous";
        }

        std::uint32_t private_before = 0;
        std::uint32_t private_after = 0;
        result.private_prng_readable =
            read_private_prng_word(graph, private_before);
        if (!result.private_prng_readable)
        {
            return refuse_loaded("private-prng-unreadable");
        }
        if (a_pre && generic_application)
            log_generic_context_application(*a_pre, *generic_application, event_name, actor_id, request);

        static const REL::Relocation<PredictOnGraph> predict{ REL::ID(63595) };
        bool returned = false;
        {
            RE::BSScrapArray<RE::BSFixedString> request_names;
            request_names.reserve(1);
            request_names.push_back(RE::BSFixedString(event_name));
            RE::BSScrapArray<PrivatePredictionClipRecord> records;
            records.reserve(16);
            const auto start_time = std::chrono::steady_clock::now();
            returned = predict(&scratch->shell(), &request_names, &records);
            const auto end_time = std::chrono::steady_clock::now();
            result.elapsed_us = static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time).count());
            result.called = true;
            result.returned = returned;
            result.count = records.size();
            result.truncated = result.count > 16;
            const std::size_t keep = (std::min)(result.count, std::size_t{ 16 });
            result.items.reserve(keep);
            std::vector<std::string> wanted;
            wanted.reserve(keep);
            for (std::uint32_t index = 0; index < static_cast<std::uint32_t>(keep); ++index)
            {
                PrivatePredictionItem item;
                item.name = records[index].name.c_str();
                std::memcpy(&item.weight_bits, &records[index].weight, sizeof(item.weight_bits));
                std::memcpy(&item.f1_bits, &records[index].f1, sizeof(item.f1_bits));
                std::memcpy(&item.f2_bits, &records[index].f2, sizeof(item.f2_bits));
                std::memcpy(&item.f3_bits, &records[index].time_offset, sizeof(item.f3_bits));
                item.flag = records[index].flag;
                wanted.push_back(item.name);
                result.items.push_back(std::move(item));
            }
            if (!wanted.empty())
            {
                // Contract section 4: read-only template index built while scratch is alive,
                // storing only copied std::string / integer values into result.items.
                const auto index_start = std::chrono::steady_clock::now();
                const auto paths = index_template_clip_paths(source_graph, wanted);
                const auto index_end = std::chrono::steady_clock::now();
                result.index_us = static_cast<std::uint64_t>(
                    std::chrono::duration_cast<std::chrono::microseconds>(index_end - index_start).count());
                for (PrivatePredictionItem& item : result.items)
                {
                    const auto found = paths.find(item.name);
                    if (found == paths.end()) continue;
                    const ClipBaseSummary summary = summarize_clip_base(found->second);
                    item.base_path = summary.base_path;
                    item.base_index = summary.base_index;
                    item.base_status = summary.base_status;
                }
            }
        }
        const auto index_done = std::chrono::steady_clock::now();
        result.total_shell_us = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(index_done - shell_start).count());
        const bool private_after_ok = read_private_prng_word(graph, private_after);
        result.private_prng_readable = result.private_prng_readable && private_after_ok;
        result.private_prng_changed = result.private_prng_readable && private_before != private_after;
        scratch.reset();
        source_control.checkpoint("after-cleanup");
        result.source_control_ok = source_control.finish();
        result.reason = "ok";
        return result;
    }
}
PLUGIN_NAMESPACE_END
