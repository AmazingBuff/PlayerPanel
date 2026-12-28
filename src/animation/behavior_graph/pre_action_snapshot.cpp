//
// C-3B-GENCTX v1: read-only non-paused world snapshot latched on the pause edge.
// Contract: docs/diagnostics/native-query-v250-contract-20261227/README.md §2.1.
//
#include "animation/behavior_graph/pre_action_snapshot.h"

#include "animation/readable_memory.h"
#include "animation/settings.h"

#include "RE/A/Actor.h"
#include "RE/B/BSAnimationGraphManager.h"
#include "RE/B/BSFadeNode.h"
#include "RE/B/BShkbAnimationGraph.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbBehaviorGraphData.h"
#include "RE/H/hkbBehaviorGraphStringData.h"
#include "RE/H/hkbNode.h"
#include "RE/H/hkbNodeInfo.h"
#include "RE/H/hkbStateMachine.h"
#include "RE/H/hkbVariableBindingSet.h"
#include "RE/H/hkbVariableInfo.h"
#include "RE/H/hkbVariableValueSet.h"
#include "RE/H/hkArray.h"
#include "RE/H/hkStringPtr.h"
#include "RE/N/NiAVObject.h"
#include "RE/T/TESForm.h"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        constexpr std::size_t Word_Array_Offset = 0x10;
        constexpr std::size_t Node_Name_Offset = 0x38;
        constexpr std::size_t Max_Graph_Count = 64;
        constexpr std::size_t Max_Binding_Count = 4096;
        constexpr std::size_t Max_Name_Bytes = 96;
        constexpr std::size_t Max_Variable_Name_Bytes = 64;
        constexpr std::int32_t Max_Word_Count = 0x8000;
        constexpr std::int32_t Max_Variable_Name_Count = 0x8000;

        std::mutex g_cache_mutex;
        PreActionCacheState g_cache;
        std::atomic<std::uint64_t> g_cache_generation{ 0 };
        std::atomic<std::uint64_t> s_last_predicted_epoch{ 0 };

        bool readable_mem(void const* a_address, std::size_t a_size,
            memory::ReadableRegionCache& a_cache) noexcept
        {
            return memory::is_readable(a_address, a_size, a_cache);
        }

        void read_hk_string_field_into(void const* a_field, std::size_t a_max_bytes,
            std::string& a_out, memory::ReadableRegionCache& a_cache)
        {
            a_out.clear();
            if (!a_field || !readable_mem(a_field, sizeof(std::uintptr_t), a_cache))
                return;

            std::uintptr_t tagged = 0;
            std::memcpy(&tagged, a_field, sizeof(tagged));
            const std::uintptr_t base = tagged & ~std::uintptr_t{ 1 };
            if (base < 0x10000 || base > (std::numeric_limits<std::uintptr_t>::max)() - a_max_bytes)
                return;

            std::size_t checked = 0;
            for (std::size_t index = 0; index < a_max_bytes; ++index)
            {
                if (index >= checked)
                {
                    const std::uintptr_t address = base + index;
                    memory::ReadableRegion region{};
                    if (!a_cache.query(address, region))
                        break;
                    const std::size_t remaining = a_max_bytes - index;
                    const std::size_t available = static_cast<std::size_t>(region.end - address);
                    checked = index + (std::min)(remaining, available);
                }

                const char value = reinterpret_cast<char const*>(base)[index];
                if (value == '\0')
                    break;
                const unsigned char byte = static_cast<unsigned char>(value);
                if (byte >= 0x20 && byte < 0x7F && value != '\'')
                    a_out.push_back(value);
            }
        }

        struct VariableNameCache
        {
            std::uint64_t generation{ 0 };
            std::uintptr_t string_data{ 0 };
            std::uintptr_t names_data{ 0 };
            std::int32_t names_count{ 0 };
            std::int32_t is_equipping{ -1 };
            std::int32_t is_unequipping{ -1 };
            bool valid{ false };
        };

        void lookup_steady_variable_indices(RE::hkbBehaviorGraphStringData const& a_string_data,
            std::int32_t a_names_count, std::uint64_t a_generation, VariableNameCache& a_cache,
            memory::ReadableRegionCache& a_region_cache)
        {
            const auto* const names_data = a_string_data.variableNames.data();
            const std::uintptr_t string_data_address =
                reinterpret_cast<std::uintptr_t>(&a_string_data);
            const std::uintptr_t names_data_address =
                reinterpret_cast<std::uintptr_t>(names_data);
            if (a_cache.valid && a_cache.generation == a_generation &&
                a_cache.string_data == string_data_address &&
                a_cache.names_data == names_data_address && a_cache.names_count == a_names_count)
                return;

            a_cache = {};
            a_cache.generation = a_generation;
            a_cache.string_data = string_data_address;
            a_cache.names_data = names_data_address;
            a_cache.names_count = a_names_count;
            std::string name;
            for (std::int32_t index = 0; index < a_names_count; ++index)
            {
                auto const* const field = reinterpret_cast<std::byte const*>(names_data) +
                    static_cast<std::size_t>(index) * sizeof(RE::hkStringPtr);
                read_hk_string_field_into(field, Max_Variable_Name_Bytes, name, a_region_cache);
                if (a_cache.is_equipping < 0 && name == "IsEquipping")
                    a_cache.is_equipping = index;
                else if (a_cache.is_unequipping < 0 && name == "IsUnequipping")
                    a_cache.is_unequipping = index;
            }
            a_cache.valid = true;
        }

        bool has_current_state_id_get_binding(RE::hkbStateMachine const& a_machine,
            memory::ReadableRegionCache& a_cache) noexcept
        {
            // RE::hkbStateMachine::currentStateID is at +0x80; SyncBindings memberOffsets are
            // one-based, so a binding aims at 0x81. The policy keeps that layout without RE.
            auto const* const set = a_machine.variableBindingSet.get();
            if (!set || !readable_mem(set, sizeof(RE::hkbVariableBindingSet), a_cache))
                return false;
            const std::int32_t count = set->bindings.size();
            if (count <= 0 || static_cast<std::size_t>(count) > Max_Binding_Count)
                return false;
            auto const* const data = set->bindings.data();
            if (!data || !readable_mem(data, static_cast<std::size_t>(count) *
                sizeof(RE::hkbVariableBindingSet::Binding), a_cache))
                return false;
            for (std::int32_t index = 0; index < count; ++index)
            {
                RE::hkbVariableBindingSet::Binding const& binding = data[index];
                if (binding.memberOffset < 0)
                    continue;
                if (is_current_state_id_get_binding(static_cast<std::uint32_t>(binding.memberOffset),
                        static_cast<std::int8_t>(binding.bindingMode)))
                    return true;
            }
            return false;
        }

        bool capture_pre_action_snapshot(RE::Actor& a_source, GenericContextSnapshot& a_out,
            std::uint64_t a_generation)
        {
            memory::ReadableRegionCache region_cache;
            RE::BSTSmartPointer<RE::BSAnimationGraphManager> manager;
            if (!a_source.GetAnimationGraphManager(manager) || !manager)
                return false;
            auto& runtime = manager->GetRuntimeData();
            const RE::BSSpinLockGuard guard(runtime.updateLock);

            RE::NiAVObject* const root = a_source.Get3D(false);
            if (!root)
                return false;
            const std::size_t graph_count =
                static_cast<std::size_t>(manager->graphs.size());
            if (graph_count == 0 || graph_count > Max_Graph_Count ||
                !readable_mem(manager->graphs.data(),
                    graph_count * sizeof(RE::BSTSmartPointer<RE::BShkbAnimationGraph>), region_cache))
                return false;

            RE::BShkbAnimationGraph const* graph = nullptr;
            for (RE::BSTSmartPointer<RE::BShkbAnimationGraph> const& candidate_ptr : manager->graphs)
            {
                auto const* const candidate = candidate_ptr.get();
                if (!candidate || !readable_mem(candidate, sizeof(*candidate), region_cache))
                    continue;
                if (candidate->holder == &a_source &&
                    static_cast<void const*>(candidate->rootNode) == static_cast<void const*>(root))
                {
                    graph = candidate;
                    break;
                }
            }
            if (!graph)
                return false;

            RE::hkbBehaviorGraph const* const behavior =
                graph->characterInstance.behaviorGraph.get();
            if (!behavior || !readable_mem(behavior, sizeof(*behavior), region_cache) ||
                !behavior->isActive)
                return false;

            auto const* const data = behavior->data.get();
            if (!data || !readable_mem(data, sizeof(*data), region_cache))
                return false;
            auto const* const string_data = data->stringData.get();
            if (!string_data || !readable_mem(string_data, sizeof(*string_data), region_cache))
                return false;
            auto const* const value_set = behavior->variableValueSet.get();
            if (!value_set || !readable_mem(value_set, sizeof(*value_set), region_cache))
                return false;

            using WordArray = RE::hkArray<RE::hkbVariableValue>;
            auto const* const word_array = reinterpret_cast<WordArray const*>(
                reinterpret_cast<std::byte const*>(value_set) + Word_Array_Offset);
            if (!readable_mem(word_array, sizeof(WordArray), region_cache))
                return false;
            const std::int32_t word_count = word_array->size();
            if (word_count < 1 || word_count > Max_Word_Count)
                return false;
            auto const* const word_data = word_array->data();
            if (!word_data || !readable_mem(word_data, static_cast<std::size_t>(word_count) *
                sizeof(RE::hkbVariableValue), region_cache))
                return false;

            const std::int32_t info_count = data->variableInfos.size();
            if (info_count < word_count || info_count > Max_Word_Count)
                return false;
            auto const* const variable_infos = data->variableInfos.data();
            if (!variable_infos || !readable_mem(variable_infos,
                static_cast<std::size_t>(info_count) * sizeof(RE::hkbVariableInfo), region_cache))
                return false;

            const std::int32_t names_count = string_data->variableNames.size();
            if (names_count < 0 || names_count > Max_Variable_Name_Count)
                return false;
            if (names_count > 0 &&
                (!string_data->variableNames.data() || !readable_mem(
                    string_data->variableNames.data(),
                    static_cast<std::size_t>(names_count) * sizeof(RE::hkStringPtr), region_cache)))
                return false;

            auto const* const nodes = behavior->activeNodes;
            if (!nodes || !readable_mem(nodes, sizeof(RE::NodeList), region_cache))
                return false;
            const std::int32_t node_count = nodes->size();
            if (node_count < 1 || node_count > kMaxActiveNodes)
                return false;
            auto const* const node_data = nodes->data();
            if (!node_data || !readable_mem(node_data,
                static_cast<std::size_t>(node_count) * sizeof(RE::hkbNodeInfo), region_cache))
                return false;

            GenericContextSnapshot& result = a_out;
            result.valid = false;
            result.steady = false;
            result.frozen_from_steady = false;
            result.pause_epoch = 0;
            result.frozen_epoch = 0;
            result.captured_at = {};
            result.actor_form_id = a_source.GetFormID();
            result.graph_ptr = graph;
            result.behavior_ptr = behavior;
            result.data_ptr = data;
            result.root_3d = root;
            result.log_trial = 0;
            result.log_trials = 0;
            result.active_nodes_count = node_count;
            result.exact_state_machine_count = 0;
            result.state_machine_overflow = false;
            result.hands_form = { 0, 0 };

            result.words.resize(static_cast<std::size_t>(word_count));
            result.variable_writable.resize(static_cast<std::size_t>(word_count));
            result.variable_bool.resize(static_cast<std::size_t>(word_count));
            for (std::int32_t index = 0; index < word_count; ++index)
            {
                const std::size_t slot = static_cast<std::size_t>(index);
                result.words[slot] = word_data[slot].i;
                const int type = static_cast<int>(variable_infos[slot].m_type.get());
                if (type >= 0 && type <= 4)
                {
                    result.variable_writable[slot] = 1;
                    result.variable_bool[slot] = type == 0 ? 1 : 0;
                }
                else
                {
                    result.variable_writable[slot] = 0;
                    result.variable_bool[slot] = 0;
                }
            }

            static std::uintptr_t const state_machine_vtable =
                RE::VTABLE_hkbStateMachine[0].address();
            result.active_sms.reserve(16);
            std::size_t state_machines = 0;
            for (std::int32_t index = 0; index < node_count; ++index)
            {
                RE::hkbNodeInfo const& node_info = node_data[index];
                void const* const node = node_info.nodeClone;
                if (!node || !readable_mem(node, sizeof(std::uintptr_t), region_cache))
                    continue;
                std::uintptr_t vtable = 0;
                std::memcpy(&vtable, node, sizeof(vtable));
                if (vtable != state_machine_vtable)
                    continue;

                ++result.exact_state_machine_count;
                if (result.exact_state_machine_count > static_cast<std::int32_t>(kMaxActiveStateMachines))
                {
                    result.state_machine_overflow = true;
                    break;
                }
                if (!node_info.nodeTemplate ||
                    !readable_mem(node, sizeof(RE::hkbStateMachine), region_cache))
                    continue;

                auto const* const machine = static_cast<RE::hkbStateMachine const*>(node);
                ActiveStateMachineSnapshot* entry = nullptr;
                if (state_machines < result.active_sms.size())
                    entry = &result.active_sms[state_machines];
                else
                {
                    result.active_sms.emplace_back();
                    entry = &result.active_sms.back();
                }
                ++state_machines;
                entry->node_template = node_info.nodeTemplate;
                entry->current_state_id = machine->currentStateID;
                entry->is_active = machine->isActive;
                entry->has_active_transitions = machine->activeTransitions.size() != 0;
                entry->cs_var_bound = has_current_state_id_get_binding(*machine, region_cache);
                entry->start_state_mode = static_cast<std::uint8_t>(
                    static_cast<int>(machine->startStateMode.get()));
                entry->sync_variable_index = machine->syncVariableIndex;
                read_hk_string_field_into(
                    reinterpret_cast<std::byte const*>(node) + Node_Name_Offset, Max_Name_Bytes,
                    entry->name, region_cache);
                entry->captured = true;
                entry->state_count = static_cast<std::int32_t>(machine->states.size());
            }
            result.active_sms.resize(state_machines);

            thread_local VariableNameCache name_cache;
            lookup_steady_variable_indices(*string_data, names_count, a_generation, name_cache,
                region_cache);
            result.steady = steady_snapshot_quality(result.active_sms, result.words,
                name_cache.is_equipping >= 0, name_cache.is_equipping,
                name_cache.is_unequipping >= 0, name_cache.is_unequipping,
                result.state_machine_overflow);

            RE::TESForm const* const right = a_source.GetEquippedObject(false);
            RE::TESForm const* const left = a_source.GetEquippedObject(true);
            result.hands_form = {
                right ? right->GetFormID() : 0u,
                left ? left->GetFormID() : 0u,
            };
            result.captured_at = Clock::now();
            result.valid = true;
            return true;
        }
    }

    void sample_pre_action_snapshot(RE::Actor& a_source, bool a_paused, bool a_panel_open)
    {
        if (!native_query_generic_context_probe())
            return;
        if (!a_source.IsPlayerRef())
            return;

        if (a_paused || a_panel_open)
        {
            const std::lock_guard<std::mutex> lock(g_cache_mutex);
            (void)observe_pre_action_cache(g_cache, a_paused, a_panel_open, nullptr);
            return;
        }

        const std::uint64_t generation = g_cache_generation.load(std::memory_order_acquire);
        thread_local GenericContextSnapshot captured;
        const bool captured_ok = capture_pre_action_snapshot(a_source, captured, generation);
        {
            const std::lock_guard<std::mutex> lock(g_cache_mutex);
            if (g_cache_generation.load(std::memory_order_relaxed) != generation)
                return;
            (void)observe_pre_action_cache(g_cache, false, false, captured_ok ? &captured : nullptr);
        }
    }

    bool copy_frozen_pre_action_snapshot(GenericContextSnapshot& a_out)
    {
        const std::lock_guard<std::mutex> lock(g_cache_mutex);
        a_out = g_cache.frozen;
        return a_out.valid;
    }

    bool consume_pause_epoch(std::uint64_t a_epoch) noexcept
    {
        const std::lock_guard<std::mutex> lock(g_cache_mutex);
        if (!g_cache.frozen.valid || g_cache.frozen.pause_epoch != a_epoch)
            return false;
        std::uint64_t observed = s_last_predicted_epoch.load(std::memory_order_relaxed);
        while (a_epoch > observed)
        {
            if (s_last_predicted_epoch.compare_exchange_weak(observed, a_epoch,
                    std::memory_order_acq_rel, std::memory_order_relaxed))
                return true;
        }
        return false;
    }

    bool try_consume_pause_epoch(std::uint64_t a_epoch) noexcept
    {
        return consume_pause_epoch(a_epoch);
    }

    void invalidate_pre_action_snapshot()
    {
        const std::lock_guard<std::mutex> lock(g_cache_mutex);
        g_cache_generation.fetch_add(1, std::memory_order_acq_rel);
        invalidate_pre_action_cache(g_cache);
        s_last_predicted_epoch.store(0, std::memory_order_release);
    }
}
PLUGIN_NAMESPACE_END
