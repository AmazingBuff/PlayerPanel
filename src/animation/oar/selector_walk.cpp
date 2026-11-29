//
// Created by AmazingBuff on 2026/11/29.
//
#include "animation/oar/selector_walk.h"
#include "base/def.h"

#include "RE/B/BShkbAnimationGraph.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbBehaviorGraphData.h"
#include "RE/H/hkbClipGenerator.h"
#include "RE/H/hkbNode.h"
#include "RE/H/hkbNodeInfo.h"
#include "RE/H/hkbVariableBindingSet.h"

#include <cstring>
#include <limits>

PLUGIN_NAMESPACE_BEGIN
namespace oar
{
    namespace
    {
        // Audited layouts (docs/diagnostics/g5-transition-probe-v5-20261119/hkx/stateinfo_layout_audit.md).
        constexpr std::size_t Bindable_Binding_Set_Offset = 0x10;   // hkbBindable::variableBindingSet
        constexpr std::size_t Node_Name_Offset = 0x38;              // hkbNode::name (the author path)
        constexpr std::size_t StateMachine_States_Offset = 0x90;    // hkArray<StateInfo*>
        constexpr std::size_t StateInfo_Generator_Offset = 0x58;
        constexpr std::size_t StateInfo_State_Id_Offset = 0x68;
        constexpr std::size_t Selector_Generators_Offset = 0x48;    // ManualSelector + Blender arrays
        constexpr std::size_t Clip_Animation_Name_Offset = 0x48;    // hkbClipGenerator::animationName
        constexpr std::size_t Modifier_Generator_Child_Offset = 0x50;  // hkbModifierGenerator::childGenerator (modifier at 0x48)
        constexpr std::size_t Binding_Set_Bindings_Offset = 0x10;   // hkbVariableBindingSet::bindings
        constexpr std::size_t Binding_Variable_Index_Offset = 0x1C;
        constexpr std::size_t Binding_Mode_Offset = 0x21;           // kSet = 1: variable -> member

        constexpr std::size_t Max_Depth = 24;
        // 0_master carries thousands of nodes (the offline dump enumerated 1277 state machines
        // alone); the budget must cover the whole template tree or the equip subtree is cut off.
        constexpr std::size_t Max_Nodes = 262144;
        constexpr std::size_t Max_Selectors = 256;
        // hkx strings live in a packed blob; one window probe per string keeps the walk off the
        // per-character VirtualQuery cost that froze the load.
        constexpr std::size_t String_Probe_Bytes = 256;

        bool readable(void const* object, std::size_t size)
        {
            if (!object || size > 16 * 1024 * 1024) return false;
            std::uintptr_t cursor = reinterpret_cast<std::uintptr_t>(object);
            if (cursor > std::numeric_limits<std::uintptr_t>::max() - size) return false;
            const std::uintptr_t end = cursor + size;
            while (cursor < end)
            {
                MEMORY_BASIC_INFORMATION info{};
                if (!VirtualQuery(reinterpret_cast<void const*>(cursor), &info, sizeof(info)) ||
                    info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0)
                    return false;
                const std::uintptr_t next = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
                cursor = next < end ? next : end;
            }
            return true;
        }

        template <class T>
        T read_at(void const* object, std::size_t offset)
        {
            T value;
            std::memcpy(&value, static_cast<const unsigned char*>(object) + offset, sizeof(T));
            return value;
        }

        struct ArrayView
        {
            void const* data = nullptr;
            std::int32_t size = 0;
        };

        // CommonLib hkArray: data pointer, size, capacityAndFlags. Audited offsets — a null
        // check suffices; probing every array read made the load-time walk hang on the
        // per-call VirtualQuery cost.
        [[nodiscard]] bool read_array(void const* node, std::size_t offset, ArrayView& out)
        {
            if (!node) return false;
            const void* data = read_at<void const*>(node, offset);
            const std::int32_t size = read_at<std::int32_t>(node, offset + 0x08);
            if (size < 0 || size > Max_Nodes || !data) return false;
            out = { data, size };
            return true;
        }

        [[nodiscard]] std::string read_hk_string(void const* object, std::size_t offset)
        {
            if (!readable(object, offset + 8)) return {};
            char const* text = read_at<char const*>(object, offset);
            if (!text || !readable(text, String_Probe_Bytes)) return {};
            // One window probe per string — probing per character hung the load-time walk.
            std::string result;
            for (std::size_t i = 0; i < String_Probe_Bytes - 1 && text[i] != '\0'; ++i)
                result.push_back(text[i]);
            return result;
        }

        // Callers pass pointers reached through audited structures (graph root, states, selector
        // arrays, probed modifier children) - the vtable read is plain, no VirtualQuery: a probe
        // per visited node hung the load-time walk at millions of syscalls.
        [[nodiscard]] bool vtable_is(void const* node, REL::VariantID const& id)
        {
            if (!node) return false;
            void const* vftable = read_at<void const*>(node, 0);
            return vftable != nullptr && reinterpret_cast<std::uintptr_t>(vftable) == id.address();
        }

        [[nodiscard]] bool is_state_machine(void const* node)
        {
            return vtable_is(node, RE::VTABLE_hkbStateMachine[0]);
        }

        [[nodiscard]] bool is_manual_selector(void const* node)
        {
            return vtable_is(node, RE::VTABLE_hkbManualSelectorGenerator[0]);
        }

        [[nodiscard]] bool is_blender(void const* node)
        {
            return vtable_is(node, RE::VTABLE_hkbBlenderGenerator[0]);
        }

        // Root-level safety wrappers: the main graph's states chain through modifier generators
        // (RootModifierGenerator & co.) before reaching the routing selectors.
        [[nodiscard]] bool is_modifier_generator(void const* node)
        {
            return vtable_is(node, RE::VTABLE_hkbModifierGenerator[0]);
        }

        [[nodiscard]] bool is_clip(void const* node)
        {
            return vtable_is(node, RE::VTABLE_hkbClipGenerator[0]);
        }

        [[nodiscard]] std::string lower_ascii(std::string_view text)
        {
            std::string result;
            result.reserve(text.size());
            for (char character : text)
                result.push_back(static_cast<char>(character >= 'A' && character <= 'Z' ? character - 'A' + 'a' : character));
            return result;
        }

        [[nodiscard]] bool hand_variable(std::string const& lower_name)
        {
            return lower_name.find("handtype") != std::string::npos ||
                   lower_name.find("handequipped") != std::string::npos;
        }

        // Bounded per-node trace: the runtime tree must match the author dump (state machines ->
        // states -> manual selectors / blenders -> clips); when the census diverges, the names
        // and raw vtables show exactly where the walk leaves the author structure.
        constexpr std::size_t Trace_Nodes = 24;
        thread_local std::size_t trace_budget = Trace_Nodes;

        void trace_node(void const* node, std::size_t depth)
        {
            if (trace_budget == 0) return;
            --trace_budget;
            std::string tag = "other";
            if (is_clip(node)) tag = "clip";
            else if (is_state_machine(node)) tag = "sm";
            else if (is_manual_selector(node)) tag = "msg";
            else if (is_blender(node)) tag = "blend";
            else if (is_modifier_generator(node)) tag = "modgen";
            void const* vftable = node ? read_at<void const*>(node, 0) : nullptr;
            logger::info("SELECTOR WALK trace depth={} tag={} name='{}' vftable={:#x}",
                depth, tag, read_hk_string(node, Node_Name_Offset),
                reinterpret_cast<std::uintptr_t>(vftable));
        }

        struct Selector
        {
            void const* node = nullptr;
            std::int32_t var_index = -1;
            std::string var_name;
            bool state_machine = false;
            std::string node_name;
        };

        struct Inventory
        {
            const void* behavior = nullptr;
            const void* data = nullptr;
            std::vector<void const*> subgraphs;
            std::vector<Selector> right_hand;
            std::vector<Selector> left_hand;
            std::vector<std::string> seeds;
        };

        void collect_clips(void const* generator, std::size_t depth, std::size_t& budget,
            std::vector<std::string>& out)
        {
            if (generator == nullptr || depth >= Max_Depth || budget == 0) return;
            --budget;
            if (is_clip(generator))
            {
                std::string name = read_hk_string(generator, Clip_Animation_Name_Offset);
                if (!name.empty()) out.push_back(std::move(name));
                return;
            }
            if (is_modifier_generator(generator))
            {
                collect_clips(read_at<void const*>(generator, Modifier_Generator_Child_Offset), depth + 1, budget, out);
                return;
            }
            ArrayView children;
            if (is_state_machine(generator))
            {
                if (read_array(generator, StateMachine_States_Offset, children))
                {
                    auto const* entries = static_cast<void const* const*>(children.data);
                    for (std::int32_t i = 0; i < children.size; ++i)
                    {
                        // StateInfo* element: the generator reference sits at +0x58.
                        void const* state = entries[i];
                        if (!state) continue;
                        collect_clips(read_at<void const*>(state, StateInfo_Generator_Offset), depth + 1, budget, out);
                    }
                }
                return;
            }
            if (is_manual_selector(generator) || is_blender(generator))
            {
                if (read_array(generator, Selector_Generators_Offset, children))
                {
                    auto const* entries = static_cast<void const* const*>(children.data);
                    for (std::int32_t i = 0; i < children.size; ++i)
                        collect_clips(entries[i], depth + 1, budget, out);
                }
            }
        }

        [[nodiscard]] std::string variable_name(RE::hkbBehaviorGraph const& behavior, std::int32_t index)
        {
            RE::hkbBehaviorGraphData const* const data = behavior.data.get();
            if (!data || !data->stringData || index < 0) return {};
            auto const& names = data->stringData->variableNames;
            if (index >= names.size() || !names.data()) return {};
            char const* text = names.data()[index].c_str();
            return text ? std::string(text) : std::string{};
        }

        // A selector is a node whose variable binding set writes a hand-type/equipped variable
        // into startStateID (state machine) or selectedGeneratorIndex (manual selector). The
        // bound variable's name is the authoritative filter — structural variables (i1stPerson,
        // iIsInSneak, iDynamicGripMode ...) never match and stay out of the inventory. The
        // binding direction and member offset are deliberately not filtered: the dump shows
        // these bindings carry kGet (variable -> member), and the runtime Binding layout's
        // memberOffset semantics are not audited.
        [[nodiscard]] std::int32_t bound_hand_variable(RE::hkbVariableBindingSet const& set,
            RE::hkbBehaviorGraph const& behavior)
        {
            if (set.bindings.size() <= 0 || !set.bindings.data()) return -1;
            auto const* bindings = set.bindings.data();
            for (std::int32_t i = 0; i < set.bindings.size(); ++i)
            {
                RE::hkbVariableBindingSet::Binding const& binding = bindings[i];
                if (binding.variableIndex < 0) continue;
                const std::string name = lower_ascii(variable_name(behavior, binding.variableIndex));
                if (hand_variable(name)) return binding.variableIndex;
            }
            return -1;
        }

        struct WalkStats
        {
            std::size_t visited = 0;
            std::size_t state_machines = 0;
            std::size_t manual_selectors = 0;
            std::size_t blenders = 0;
            std::size_t clips = 0;
            std::size_t modifier_generators = 0;
            std::size_t others = 0;
        };

        void walk_node(void const* node, std::size_t depth, RE::hkbBehaviorGraph& behavior,
            std::size_t& budget, Inventory& out, WalkStats& stats)
        {
            if (node == nullptr || depth >= Max_Depth || budget == 0 ||
                out.right_hand.size() + out.left_hand.size() >= Max_Selectors)
                return;
            --budget;
            ++stats.visited;
            trace_node(node, depth);
            if (is_clip(node))
            {
                ++stats.clips;
                return;
            }
            const bool state_machine = is_state_machine(node);
            const bool manual = is_manual_selector(node);
            const bool blender = !state_machine && !manual && is_blender(node);
            const bool modifier = !state_machine && !manual && !blender && is_modifier_generator(node);
            if (state_machine) ++stats.state_machines;
            else if (manual) ++stats.manual_selectors;
            else if (blender) ++stats.blenders;
            else if (modifier) ++stats.modifier_generators;
            else ++stats.others;
            if (state_machine || manual)
            {
                RE::hkbVariableBindingSet const* const set =
                    read_at<RE::hkbVariableBindingSet const*>(node, Bindable_Binding_Set_Offset);
                if (set && set->bindings.size() > 0 && set->bindings.data())
                {
                    const std::int32_t variable = bound_hand_variable(*set, behavior);
                    if (variable >= 0)
                    {
                        Selector selector{ node, variable, variable_name(behavior, variable), state_machine,
                            read_hk_string(node, Node_Name_Offset) };
                        (lower_ascii(selector.var_name).find("righthand") != std::string::npos
                                ? out.right_hand
                                : out.left_hand)
                            .push_back(std::move(selector));
                    }
                }
            }
            ArrayView children;
            if (modifier)
            {
                // The unaudited childGenerator offset is the one pointer the walk dereferences
                // without an audited structure behind it - probe it once, here.
                void const* child = read_at<void const*>(node, Modifier_Generator_Child_Offset);
                if (!child || !readable(child, 8)) return;
                // Discovery only: the seed clips for a modifier-wrapped selector are collected
                // from the selector node itself.
                walk_node(child, depth + 1, behavior, budget, out, stats);
                return;
            }
            if (state_machine && read_array(node, StateMachine_States_Offset, children))
            {
                auto const* entries = static_cast<void const* const*>(children.data);
                for (std::int32_t i = 0; i < children.size; ++i)
                {
                    void const* state = entries[i];
                    if (!state) continue;
                    walk_node(read_at<void const*>(state, StateInfo_Generator_Offset), depth + 1, behavior, budget, out, stats);
                }
            }
            else if ((manual || blender) && read_array(node, Selector_Generators_Offset, children))
            {
                auto const* entries = static_cast<void const* const*>(children.data);
                for (std::int32_t i = 0; i < children.size; ++i)
                    walk_node(entries[i], depth + 1, behavior, budget, out, stats);
            }
        }

        // Linked behaviours: the equip subtree lives in its own graph (behaviors\weapequip.hkx),
        // reached through hkbBehaviorReferenceGenerator nodes the walker cannot recurse into.
        // The main graph's active-node table keeps one record per constructed node across the
        // character's linked behaviours (hkbNodeInfo: owning graph +0x60, template +0x50,
        // clone +0x58), and the loaded sub-behaviour graph objects themselves appear as records
        // (the G-series census observed WeapEquip.hkb as a record) — so both routes yield the
        // sub-behaviour graph instances whose template trees the walker then walks like the
        // main one. Fresh loads before the first equip may not have constructed them yet; the
        // walk then returns an empty list and the policy bases cover until they exist.
        [[nodiscard]] std::vector<RE::hkbBehaviorGraph*> linked_behaviour_graphs(RE::hkbBehaviorGraph& behavior)
        {
            // Pure scan: every record's owning-graph field is an audited offset, no probing -
            // this runs on every inventory call and probed vtables hung the load.
            std::vector<RE::hkbBehaviorGraph*> graphs;
            if (!behavior.activeNodes) return graphs;
            ArrayView records;
            if (!read_array(behavior.activeNodes, 0, records)) return graphs;
            auto const* infos = static_cast<RE::hkbNodeInfo const*>(records.data);
            for (std::int32_t i = 0; i < records.size; ++i)
            {
                RE::hkbBehaviorGraph* const owner = infos[i].behavior;
                if (owner == nullptr || owner == &behavior) continue;
                bool known = false;
                for (auto const* known_graph : graphs)
                    known = known || known_graph == owner;
                if (!known) graphs.push_back(owner);
            }
            return graphs;
        }

        [[nodiscard]] Inventory const& inventory(RE::hkbBehaviorGraph& behavior)
        {
            static std::vector<Inventory> cache;
            RE::hkbBehaviorGraphData const* const data = behavior.data.get();
            if (!data) { static const Inventory empty; return empty; }
            const std::vector<RE::hkbBehaviorGraph*> linked = linked_behaviour_graphs(behavior);
            for (Inventory const& cached : cache)
            {
                if (cached.behavior != &behavior || cached.data != data) continue;
                if (cached.subgraphs.size() != linked.size()) continue;
                bool same = true;
                for (std::size_t i = 0; i < linked.size() && same; ++i)
                    same = cached.subgraphs[i] == linked[i];
                if (same) return cached;
            }

            Inventory out;
            out.behavior = &behavior;
            out.data = data;
            std::size_t visited_total = 0;
            std::size_t seeds_before_graph = 0;
            const auto walk_one = [&](RE::hkbBehaviorGraph& graph)
            {
                for (void const* const walked : out.subgraphs)
                    if (walked == &graph) return;
                out.subgraphs.push_back(&graph);
                WalkStats stats;
                std::size_t budget = Max_Nodes;
                trace_budget = Trace_Nodes;
                walk_node(graph.rootGenerator.get(), 0, graph, budget, out, stats);
                for (std::size_t i = seeds_before_graph; i < out.right_hand.size(); ++i)
                    collect_clips(out.right_hand[i].node, 0, budget, out.seeds);
                for (std::size_t i = seeds_before_graph; i < out.left_hand.size(); ++i)
                    collect_clips(out.left_hand[i].node, 0, budget, out.seeds);
                seeds_before_graph = out.seeds.size();
                visited_total += stats.visited;
                logger::info(
                    "SELECTOR WALK graph={} visited={} sm={} msg={} blend={} modgen={} clip={} other={} budget-left={}",
                    static_cast<void const*>(&graph), stats.visited, stats.state_machines,
                    stats.manual_selectors, stats.blenders, stats.modifier_generators, stats.clips, stats.others, budget);
            };
            walk_one(behavior);
            for (RE::hkbBehaviorGraph* graph : linked) walk_one(*graph);
            std::string selector_trace;
            for (Selector const& selector : out.right_hand)
                selector_trace += " R[" + selector.var_name + "@" +
                    (selector.node_name.empty() ? "?" : selector.node_name.substr(0, 72)) + "]";
            for (Selector const& selector : out.left_hand)
                selector_trace += " L[" + selector.var_name + "@" +
                    (selector.node_name.empty() ? "?" : selector.node_name.substr(0, 72)) + "]";
            logger::info(
                "SELECTOR WALK build graph={} graphs={} visited={} selectors={} right={} left={} seeds={}",
                static_cast<void const*>(&behavior), out.subgraphs.size(), visited_total,
                out.right_hand.size() + out.left_hand.size(), out.right_hand.size(), out.left_hand.size(),
                out.seeds.size());
            if (!selector_trace.empty())
                logger::info("SELECTOR WALK selectors:{}", selector_trace);
            if (cache.size() >= 4) cache.erase(cache.begin());
            cache.push_back(std::move(out));
            return cache.back();
        }

        void append_unique(std::vector<std::string>& out, std::string&& name)
        {
            if (name.empty()) return;
            for (std::string const& existing : out)
                if (existing == name) return;
            out.push_back(std::move(name));
        }

        void collect_under(void const* node, bool state_machine, int weapon_type,
            std::size_t& budget, std::vector<std::string>& out)
        {
            // The engine-selected candidate: the state machine state whose id equals the type
            // code, or the manual selector array element at that index; every clip beneath it
            // is a variant of the same typed clip and joins the ordered list.
            if (weapon_type < 0) return;
            if (state_machine)
            {
                ArrayView states;
                if (!read_array(node, StateMachine_States_Offset, states)) return;
                auto const* entries = static_cast<std::int32_t const* const*>(states.data);
                for (std::int32_t i = 0; i < states.size; ++i)
                {
                    void const* const* slot = reinterpret_cast<void const* const*>(entries + i * 2);
                    void const* state = *slot;
                    if (!state) continue;
                    if (read_at<std::int32_t>(state, StateInfo_State_Id_Offset) != weapon_type) continue;
                    collect_clips(read_at<void const*>(state, StateInfo_Generator_Offset), 0, budget, out);
                    return;
                }
                return;
            }
            ArrayView generators;
            if (!read_array(node, Selector_Generators_Offset, generators)) return;
            if (weapon_type >= generators.size) return;
            auto const* entries = static_cast<void const* const*>(generators.data);
            collect_clips(entries[weapon_type], 0, budget, out);
        }
    }

    std::vector<std::string> selector_equip_bases(RE::hkbBehaviorGraph& behavior, int weapon_type, bool unequip)
    {
        Inventory const& walked = inventory(behavior);
        if (walked.right_hand.empty()) return {};
        const std::string phase = unequip ? "unequip" : "equip";
        std::vector<std::string> bases;
        std::size_t budget = Max_Nodes;
        for (Selector const& selector : walked.right_hand)
        {
            const bool selector_phase_unequip =
                lower_ascii(selector.node_name).find("unequip") != std::string::npos;
            if (selector_phase_unequip != unequip) continue;
            collect_under(selector.node, selector.state_machine, weapon_type, budget, bases);
        }
        for (Selector const& selector : walked.right_hand)
        {
            const bool selector_phase_unequip =
                lower_ascii(selector.node_name).find("unequip") != std::string::npos;
            if (selector_phase_unequip == unequip) continue;
            collect_under(selector.node, selector.state_machine, weapon_type, budget, bases);
        }
        for (std::string const& seed : walked.seeds)
            append_unique(bases, std::string(seed));
        logger::info("SELECTOR WALK query type={} phase={} resolved={} candidates={}",
            weapon_type, phase, bases.size(), walked.seeds.size());
        return bases;
    }

    std::vector<std::string> selector_seed_names(RE::hkbBehaviorGraph& behavior)
    {
        return inventory(behavior).seeds;
    }
}
PLUGIN_NAMESPACE_END
