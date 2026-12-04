//
// Created by AmazingBuff on 2026/11/29.
//
#include "animation/oar/selector_walk.h"

#include "animation/oar/base_animation_cache.h"
#include "animation/oar/selector_walk_policy.h"
#include "animation/settings.h"
#include "base/def.h"

#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbBehaviorGraphData.h"
#include "RE/H/hkbClipGenerator.h"
#include "RE/H/hkbNodeInfo.h"
#include "RE/T/TESObjectWEAP.h"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <unordered_set>

PLUGIN_NAMESPACE_BEGIN
namespace oar
{
    namespace
    {
        // StateInfo/ManualSelector layouts are audited in docs/diagnostics. Blender and
        // ModifierGenerator edges use the layouts already read by transition_probe.cpp.
        constexpr std::size_t StateMachine_States_Offset = 0x90;
        constexpr std::size_t StateInfo_Generator_Offset = 0x58;
        constexpr std::size_t StateInfo_Name_Offset = 0x60;
        constexpr std::size_t StateInfo_Id_Offset = 0x68;
        constexpr std::size_t ManualSelector_Generators_Offset = 0x48;
        // The index member the hand-type binding targets. hkbManualSelectorGenerator keeps it at
        // +0x58 (dump BIND rows name "selectedGeneratorIndex"); the runtime detail line exists to
        // confirm this against the live value rather than the template.
        constexpr std::size_t Manual_Selector_Selected_Offset = 0x58;
        // hkbStateMachine: currentStateID at +0x80, and the internal state-index field at +0x102
        // whose low bit is a dirty flag (Update does `shr rax,1` before indexing states[]).
        constexpr std::size_t StateMachine_Current_Offset = 0x80;
        constexpr std::size_t StateMachine_Index_Offset = 0x102;
        constexpr std::size_t Blender_Children_Offset = 0x60;
        constexpr std::size_t Blender_Child_Generator_Offset = 0x30;
        constexpr std::size_t Modifier_Child_Offset = 0x50;
        // C-G5-TRANS v5 AE 1.6.1170 offline layout audit (2026-11-19), reused here:
        // hkbBehaviorReferenceGenerator is 0x58 bytes with behaviorName at +0x48 and the
        // referenced hkbBehaviorGraph at +0x50 (transition_probe.cpp reads the same pair).
        constexpr std::size_t Behavior_Reference_Behavior_Offset = 0x50;

        constexpr std::size_t Max_Active_Nodes = 16384;
        // 0_master's template tree runs past 100k nodes (v138 census: visited=103059). The
        // per-graph cap must cover it, or the traversal stops before the later subtrees —
        // Weap_Equip_State sits past line 9000 of an 114k-line dump and was never reached at
        // 8192 (v140/v141 both stopped at ~7754, which proved natural exhaustion only after
        // the cap was lifted in v142). Edges are cheap; nodes drive the deque.
        constexpr std::size_t Max_Graph_Nodes = 262144;
        constexpr std::size_t Max_Graph_Edges = 524288;
        // v143: the walk expanded 23 graphs; 0_Master alone references 19 behaviours. The cap
        // started at 16 and silently dropped WeapEquip.hkb while its reference reported
        // accepted=true (v142 run), which is the bug this number exists to prevent.
        constexpr std::size_t Max_Linked_Graphs = walk_policy::Min_Linked_Graphs * 2;
        constexpr std::size_t Max_Generator_Children = 512;
        constexpr std::size_t Max_Depth = 32;
        constexpr std::size_t Max_Selectors_Per_Role = 8;
        constexpr std::size_t Max_Collection_Nodes = 512;
        constexpr std::size_t Max_Candidates = walk_policy::Max_Candidates;
        constexpr std::size_t Clip_Name_Bytes = 256;
        constexpr std::size_t Weapon_Type_Count = RE::WEAPON_TYPE::kTotal;

        enum class GeneratorKind : std::uint8_t
        {
            e_state_machine, e_manual_selector, e_blender, e_modifier, e_clip, e_behavior_reference, e_leaf
        };

        template <class T>
        T read_at(void const* object, std::size_t offset)
        {
            T value;
            std::memcpy(&value, static_cast<unsigned char const*>(object) + offset, sizeof(T));
            return value;
        }

        bool readable(void const* object, std::size_t size)
        {
            std::uintptr_t cursor = reinterpret_cast<std::uintptr_t>(object);
            if (!cursor || cursor > std::numeric_limits<std::uintptr_t>::max() - size) return false;
            const std::uintptr_t end = cursor + size;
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

        [[nodiscard]] GeneratorKind generator_kind(void const* node)
        {
            static const std::array<std::uintptr_t, 6> s_vtables{
                RE::VTABLE_hkbStateMachine[0].address(), RE::VTABLE_hkbManualSelectorGenerator[0].address(),
                RE::VTABLE_hkbBlenderGenerator[0].address(), RE::VTABLE_hkbModifierGenerator[0].address(),
                RE::VTABLE_hkbClipGenerator[0].address(), RE::VTABLE_hkbBehaviorReferenceGenerator[0].address()
            };
            const std::uintptr_t vtable = read_at<std::uintptr_t>(node, 0);
            return static_cast<GeneratorKind>(std::ranges::find(s_vtables, vtable) - s_vtables.begin());
        }

        [[nodiscard]] std::string_view havok_name(RE::hkStringPtr const& name)
        {
            char const* const text = name.c_str();
            return text ? std::string_view(text) : std::string_view{};
        }

        [[nodiscard]] std::string_view node_name(void const* node)
        {
            return havok_name(static_cast<RE::hkbNode const*>(node)->name);
        }

        struct GeneratorChild
        {
            void const* node;
            void const* state_info;
            std::size_t index;
        };

        template <class Visit>
        void visit_children(void const* node, GeneratorKind kind, Visit&& visit)
        {
            if (kind == GeneratorKind::e_modifier)
            {
                void const* const child = read_at<void const*>(node, Modifier_Child_Offset);
                if (readable(child, sizeof(RE::hkbNode)) && generator_kind(child) != GeneratorKind::e_leaf)
                    visit(GeneratorChild{ child, nullptr, 0 });
                return;
            }

            std::size_t offset;
            switch (kind)
            {
            case GeneratorKind::e_state_machine:   offset = StateMachine_States_Offset; break;
            case GeneratorKind::e_manual_selector: offset = ManualSelector_Generators_Offset; break;
            case GeneratorKind::e_blender:         offset = Blender_Children_Offset; break;
            default: return;
            }
            void const* const* const entries = read_at<void const* const*>(node, offset);
            const std::int32_t count = read_at<std::int32_t>(node, offset + sizeof(entries));
            if (!entries || count <= 0 || static_cast<std::size_t>(count) > Max_Generator_Children) return;

            for (std::size_t index = 0; index < static_cast<std::size_t>(count); ++index)
            {
                void const* const entry = entries[index];
                if (!entry) continue;
                GeneratorChild child{ entry, nullptr, index };
                if (kind == GeneratorKind::e_state_machine)
                {
                    child.node = read_at<void const*>(entry, StateInfo_Generator_Offset);
                    child.state_info = entry;
                }
                else if (kind == GeneratorKind::e_blender)
                    child.node = read_at<void const*>(entry, Blender_Child_Generator_Offset);
                if (child.node && !visit(child)) return;
            }
        }

        using walk_policy::equipment_route;
        using walk_policy::selector_role;
        using walk_policy::SelectorRole;

        [[nodiscard]] std::int32_t right_hand_type_variable(RE::hkbBehaviorGraphData const& data)
        {
            if (!data.stringData || !data.stringData->variableNames.data()) return -1;
            const RE::hkArray<RE::hkStringPtr>& names = data.stringData->variableNames;
            for (std::int32_t index = 0; index < names.size(); ++index)
                if (havok_name(names[index]) == "iRightHandType") return index;
            return -1;
        }

        [[nodiscard]] bool binds_right_hand_type(void const* node, GeneratorKind kind, std::int32_t variable)
        {
            if (kind != GeneratorKind::e_state_machine && kind != GeneratorKind::e_manual_selector) return false;
            RE::hkbVariableBindingSet const* const set = static_cast<RE::hkbNode const*>(node)->variableBindingSet.get();
            if (!set || !set->bindings.data() || set->bindings.size() <= 0) return false;
            for (const RE::hkbVariableBindingSet::Binding& binding : set->bindings)
                if (binding.variableIndex == variable && binding.bindingMode == RE::hkbVariableBindingSet::BindingMode::kGet)
                    return true;
            return false;
        }

        struct GraphIdentity
        {
            RE::hkbBehaviorGraph const* behavior;
            RE::hkbBehaviorGraphData const* data;
            RE::hkbGenerator const* root;
            bool operator==(GraphIdentity const&) const = default;
        };

        struct Selector
        {
            void const* node;
            std::size_t graph_index;
            std::int32_t variable;
            SelectorRole role;
        };

        struct Inventory
        {
            std::vector<GraphIdentity> graphs;
            std::vector<Selector> selectors;
            std::array<std::optional<std::vector<std::string>>, Weapon_Type_Count * 2> queries;
        };

        [[nodiscard]] std::vector<Inventory>& inventory_cache()
        {
            static std::vector<Inventory> s_cache;
            return s_cache;
        }

        [[nodiscard]] std::vector<GraphIdentity> graph_identities(RE::hkbBehaviorGraph const& behavior)
        {
            std::vector<GraphIdentity> graphs{ { &behavior, behavior.data.get(), behavior.rootGenerator.get() } };
            RE::NodeList const* const active = behavior.activeNodes;
            if (!active || !active->data() || active->size() <= 0) return graphs;
            std::unordered_set<RE::hkbBehaviorGraph const*> seen;
            std::vector<RE::hkbBehaviorGraph const*> linked;
            const std::size_t count = std::min(Max_Active_Nodes, static_cast<std::size_t>(active->size()));
            for (std::size_t index = 0; index < count; ++index)
            {
                RE::hkbBehaviorGraph const* const owner = active->data()[index].behavior;
                if (owner && owner != &behavior && seen.insert(owner).second) linked.push_back(owner);
            }
            std::ranges::sort(linked, std::less<RE::hkbBehaviorGraph const*>{});
            for (RE::hkbBehaviorGraph const* graph : linked)
                graphs.push_back({ graph, graph->data.get(), graph->rootGenerator.get() });
            return graphs;
        }

        // The build line names every walked graph. A graph whose behaviour/root names are not
        // readable still contributes its identity, so an unexpectedly small set is visible.
        [[nodiscard]] std::string graph_name_list(std::vector<GraphIdentity> const& graphs)
        {
            std::string names;
            for (GraphIdentity const& graph : graphs)
            {
                if (!names.empty()) names += " | ";
                std::string_view text = havok_name(graph.behavior->name);
                if (text.empty()) text = graph.root ? node_name(graph.root) : std::string_view{};
                names += text.empty() ? "?" : std::string(text);
            }
            return names;
        }

        // Every graph reachable from the main graph's active-node list is walked. The earlier
        // name gate (WeapEquip.hkb / root WeapEquip) skipped the real equipment subgraph: the
        // per-type equip selectors live in the linked weapequip behaviour, whose behaviour name
        // and root node are not spelled WeapEquip, so the equip query returned zero candidates
        // while the unequip selector (inlined in the main graph) resolved (v139 run).
        // The walk's correctness rests on reproducing one read: the engine writes the hand-type
        // variable into a selector's index member, then indexes that selector's child array with
        // it. Nothing in the engine exposes "given these variables, which clip" as a callable
        // query — selection is a side effect of Update — so the only way to check the walk is to
        // print what it read and compare it with the runtime field. This line exists for that
        // comparison, and to recover the real vtable of each selector class: the address-library
        // values in Offsets_VTABLE.h are relocation IDs, not addresses (hkbStateMachine is
        // 0x1964250 at runtime, not the 0x17a5fb0 the header suggests), and this image's RTTI
        // table has no usable references, so the runtime pointer is the reliable identity.
        void log_selector_detail(void const* node, GeneratorKind kind, SelectorRole role,
            std::int32_t variable, std::string_view name,
            std::uintptr_t value_words, std::int32_t word_count)
        {
            if (!animation::detailed_animation_trace()) return;
            const std::uintptr_t vtable = read_at<std::uintptr_t>(node, 0);
            // The binding's live effect is the whole question: the variable value and the
            // selector's index member come from the same activation write. Printing both makes
            // "binding copies the variable into the index member" checkable in one log line.
            const std::int32_t variable_value =
                variable >= 0 && value_words && variable < word_count
                    ? read_at<std::int32_t>(reinterpret_cast<void const*>(value_words),
                        sizeof(std::int32_t) * static_cast<std::size_t>(variable))
                    : 0;
            // ManualSelectorGenerator keeps its generator array at +0x48 and the selected index
            // at +0x58; StateMachine keeps states at +0x90 and resolves through +0x102.
            if (kind == GeneratorKind::e_manual_selector)
            {
                // Guard every read: +0x48 holds a template-time array pointer that can be a
                // stale or page-boundary-crossing value on a live clone, and generators[]
                // entries are followed by name reads that must not run on garbage.
                void const* const* const generators = read_at<void const* const*>(node, ManualSelector_Generators_Offset);
                const std::int32_t count = read_at<std::int32_t>(node, ManualSelector_Generators_Offset + sizeof(void*));
                const std::int32_t selected = read_at<std::int32_t>(node, Manual_Selector_Selected_Offset);
                std::string_view picked_name{};
                if (generators && readable(generators, sizeof(void*)) && count > 0 && count <= Max_Generator_Children &&
                    selected >= 0 && selected < count)
                {
                    void const* const picked = read_at<void const*>(generators, static_cast<std::size_t>(selected) * sizeof(void*));
                    if (picked && readable(picked, sizeof(void*))) picked_name = node_name(picked);
                }
                logger::info("SELECTOR WALK detail role={} kind=msg name='{}' vtable={:#x} var={} value={} count={} selected={} picked='{}'",
                    static_cast<int>(role), name, vtable, variable, variable_value, count, selected, picked_name);
                return;
            }
            if (kind == GeneratorKind::e_state_machine)
            {
                const std::int32_t current = read_at<std::int32_t>(node, StateMachine_Current_Offset);
                const std::uint16_t packed = read_at<std::uint16_t>(node, StateMachine_Index_Offset);
                logger::info("SELECTOR WALK detail role={} kind=sm name='{}' vtable={:#x} var={} value={} currentStateID={} index-field={:#x} decoded={}",
                    static_cast<int>(role), name, vtable, variable, variable_value, current, packed, packed >> 1);
            }
        }

        void find_selectors(GraphIdentity const& graph, std::size_t graph_index, std::vector<Selector>& selectors,
            std::vector<void const*>* referenced_graphs = nullptr)
        {
            // A graph with no root, no data or no iRightHandType in its own variable table is
            // still reached; report it so a skipped graph cannot be mistaken for an empty walk.
            if (!graph.root || !graph.data)
            {
                if (animation::detailed_animation_trace())
                    logger::info("SELECTOR WALK skip graph={} reason=missing-root-or-data", static_cast<void const*>(graph.behavior));
                return;
            }
            const std::int32_t variable = right_hand_type_variable(*graph.data);
            if (variable < 0)
            {
                if (animation::detailed_animation_trace())
                    logger::info("SELECTOR WALK skip graph={} root='{}' reason=no-iRightHandType",
                        static_cast<void const*>(graph.behavior), node_name(graph.root));
                return;
            }

            struct Step
            {
                void const* node;
                std::string_view name;
                std::string_view state_name;
                std::size_t depth;
            };

            std::unordered_set<void const*> seen{ graph.root };
            std::deque<Step> pending{ { graph.root, node_name(graph.root), {}, 0 } };
            std::array<std::size_t, static_cast<std::size_t>(SelectorRole::e_none)> selector_counts{};
            // Per-kind census: the v139 run reported only visited/edges, and a silently skipped
            // subgraph looked identical to a walked-but-empty one. Keep the kind breakdown so the
            // next verdict can tell traversal truncation from a graph that was never walked.
            std::array<std::size_t, static_cast<std::size_t>(GeneratorKind::e_leaf) + 1> kind_counts{};
            std::size_t other_nodes = 0;
            std::size_t edges_left = Max_Graph_Edges;
            while (!pending.empty())
            {
                const Step step = pending.front();
                pending.pop_front();
                const GeneratorKind kind = generator_kind(step.node);
                if (kind == GeneratorKind::e_leaf) ++other_nodes;
                else ++kind_counts[static_cast<std::size_t>(kind)];
                SelectorRole role = selector_role(step.name);
                if (role == SelectorRole::e_none) role = selector_role(step.state_name);
                if (role != SelectorRole::e_none && binds_right_hand_type(step.node, kind, variable))
                {
                    std::size_t& count = selector_counts[static_cast<std::size_t>(role)];
                    if (count < Max_Selectors_Per_Role)
                    {
                        selectors.push_back({ step.node, graph_index, variable, role });
                        ++count;
                        // variableValueSet+0x10 is the audited word-array pointer and +0x18 the
                        // word count (transition_probe.cpp reads the same pair).
                        const RE::hkbVariableValueSet* const values = graph.behavior->variableValueSet.get();
                        log_selector_detail(step.node, kind, role, variable, step.name,
                            values ? read_at<std::uintptr_t>(values, 0x10) : 0,
                            values ? read_at<std::int32_t>(values, 0x18) : 0);
                    }
                }
                if (step.depth + 1 == Max_Depth || seen.size() == Max_Graph_Nodes || edges_left == 0) continue;
                // A behavior reference is a linked graph, not a child generator: follow the
                // audited +0x50 pointer and record the graph so the caller can walk it with its
                // own variable table. This is the route to weapequip.hkx, which the main graph's
                // activeNodes list does not contain (v140 run). Validate only the pointer and its
                // vtable — transition_probe.cpp checks the same pair, and a whole-object range
                // check rejects a graph that sits at the end of a committed region.
                if (kind == GeneratorKind::e_behavior_reference)
                {
                    void const* const referenced = read_at<void const*>(step.node, Behavior_Reference_Behavior_Offset);
                    const std::uintptr_t vtable = referenced && readable(referenced, sizeof(void*))
                        ? read_at<std::uintptr_t>(referenced, 0) : 0;
                    const bool accept = referenced && referenced_graphs && vtable == RE::VTABLE_hkbBehaviorGraph[0].address();
                    if (accept && std::ranges::find(*referenced_graphs, referenced) == referenced_graphs->end())
                        referenced_graphs->push_back(referenced);
                    if (animation::detailed_animation_trace())
                        logger::info("SELECTOR WALK bfr name='{}' referenced={} vtable-match={} accepted={}",
                            step.name, referenced, vtable == RE::VTABLE_hkbBehaviorGraph[0].address(), accept);
                    continue;
                }
                visit_children(step.node, kind, [&](GeneratorChild const& child)
                {
                    --edges_left;
                    if (seen.insert(child.node).second)
                    {
                        const std::string_view state_name = child.state_info ? havok_name(
                            *reinterpret_cast<RE::hkStringPtr const*>(
                                static_cast<unsigned char const*>(child.state_info) + StateInfo_Name_Offset)) : std::string_view{};
                        const std::string_view name = node_name(child.node);
                        const Step next{ child.node, name, state_name, step.depth + 1 };
                        if (equipment_route(state_name) || equipment_route(name)) pending.push_front(next);
                        else pending.push_back(next);
                    }
                    return seen.size() < Max_Graph_Nodes && edges_left > 0;
                });
            }
            if (animation::detailed_animation_trace())
            {
                std::size_t found = 0;
                for (std::size_t count : selector_counts) found += count;
                logger::info("SELECTOR WALK graph={} behavior='{}' root='{}' visited={} edges={} sm={} msg={} blend={} modgen={} clip={} bfr={} other={} selectors={}",
                    static_cast<void const*>(graph.behavior), havok_name(graph.behavior->name), node_name(graph.root),
                    seen.size(), Max_Graph_Edges - edges_left,
                    kind_counts[static_cast<std::size_t>(GeneratorKind::e_state_machine)],
                    kind_counts[static_cast<std::size_t>(GeneratorKind::e_manual_selector)],
                    kind_counts[static_cast<std::size_t>(GeneratorKind::e_blender)],
                    kind_counts[static_cast<std::size_t>(GeneratorKind::e_modifier)],
                    kind_counts[static_cast<std::size_t>(GeneratorKind::e_clip)],
                    kind_counts[static_cast<std::size_t>(GeneratorKind::e_behavior_reference)],
                    other_nodes, found);
            }
        }

        [[nodiscard]] Inventory& inventory(RE::hkbBehaviorGraph const& behavior)
        {
            std::vector<GraphIdentity> graphs = graph_identities(behavior);
            std::vector<Inventory>& cache = inventory_cache();
            for (Inventory& cached : cache)
                if (cached.graphs == graphs) return cached;

            const std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
            Inventory result{ std::move(graphs), {}, {} };
            for (std::size_t index = 1; index < result.graphs.size(); ++index)
                find_selectors(result.graphs[index], index, result.selectors);
            // The active-node list is not the only route into a linked behaviour: weapequip.hkx
            // arrives through hkbBehaviorReferenceGenerator and never appears in it (v140 run).
            // Walk the main graph, collect the graphs its references point at, then walk those,
            // repeating until no new graph appears. Each graph owns its variable table, so the
            // hand-type variable is resolved per graph.
            std::vector<void const*> pending;
            find_selectors(result.graphs.front(), 0, result.selectors, &pending);
            std::unordered_set<void const*> walked{ static_cast<void const*>(&behavior) };
            for (GraphIdentity const& graph : result.graphs)
                walked.insert(graph.behavior);
            std::size_t dropped = 0;
            while (!pending.empty())
            {
                void const* const next = pending.front();
                pending.erase(pending.begin());
                if (!walked.insert(next).second) continue;
                RE::hkbBehaviorGraph const* const linked = static_cast<RE::hkbBehaviorGraph const*>(next);
                const RE::hkbBehaviorGraphData* const data = linked->data.get();
                const RE::hkbGenerator* const root = linked->rootGenerator.get();
                if (!data || !root) continue;
                if (result.graphs.size() == Max_Linked_Graphs)
                {
                    ++dropped;
                    continue;
                }
                result.graphs.push_back({ linked, data, root });
                find_selectors(result.graphs.back(), result.graphs.size() - 1, result.selectors, &pending);
            }
            std::ranges::stable_sort(result.selectors, {}, &Selector::role);

            if (animation::detailed_animation_trace())
                logger::info("SELECTOR WALK build graph={} graphs={} dropped={} graph-names=\"{}\" selectors={} elapsed_ms={:.3f}",
                    static_cast<void const*>(&behavior), result.graphs.size(), dropped, graph_name_list(result.graphs),
                    result.selectors.size(),
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
            std::erase_if(cache, [&](Inventory const& existing) { return existing.graphs.front().behavior == &behavior; });
            if (cache.size() == 4) cache.erase(cache.begin());
            return cache.emplace_back(std::move(result));
        }

        struct ClipQuery
        {
            int weapon_type;
            bool unequip;
            std::vector<std::string> names;
            std::vector<std::string> keys;
        };

        void append_clip(RE::hkbClipGenerator const& clip, ClipQuery& query)
        {
            char const* const text = clip.animationName.c_str();
            if (!readable(text, Clip_Name_Bytes)) return;
            char const* const end = static_cast<char const*>(std::memchr(text, '\0', Clip_Name_Bytes));
            if (!end || end == text) return;
            const std::string_view name(text, end);
            const std::string key = canonical_animation_path(name);
            (void)walk_policy::append_candidate(query.names, query.keys, name, key, query.unequip);
        }

        void collect_clips(void const* node, std::size_t depth, std::int32_t variable,
            std::unordered_set<void const*>& seen, ClipQuery& query)
        {
            if (depth == Max_Depth || seen.size() == Max_Collection_Nodes ||
                query.names.size() == Max_Candidates || !seen.insert(node).second)
                return;
            const GeneratorKind kind = generator_kind(node);
            if (kind == GeneratorKind::e_clip)
            {
                append_clip(*static_cast<RE::hkbClipGenerator const*>(node), query);
                return;
            }

            const bool select_type = binds_right_hand_type(node, kind, variable);
            visit_children(node, kind, [&](GeneratorChild const& child)
            {
                if (select_type)
                {
                    const int type = child.state_info ? read_at<std::int32_t>(child.state_info, StateInfo_Id_Offset)
                                                     : static_cast<int>(child.index);
                    if (type != query.weapon_type) return true;
                }
                collect_clips(child.node, depth + 1, variable, seen, query);
                return !select_type && seen.size() < Max_Collection_Nodes && query.names.size() < Max_Candidates;
            });
        }
    }

    std::vector<std::string> selector_equip_bases(RE::hkbBehaviorGraph const& behavior, int weapon_type, bool unequip)
    {
        if (!walk_policy::typed_hand_type(weapon_type) || !one_handed_typed_base(weapon_type, unequip)) return {};
        Inventory& walked = inventory(behavior);
        const std::size_t slot = static_cast<std::size_t>(weapon_type) * 2 + static_cast<std::size_t>(unequip);
        std::optional<std::vector<std::string>>& cached = walked.queries[slot];
        if (!cached)
        {
            ClipQuery query{ weapon_type, unequip, {}, {} };
            std::vector<std::unordered_set<void const*>> seen(walked.graphs.size());
            for (Selector const& selector : walked.selectors)
            {
                if ((selector.role == SelectorRole::e_unequip) != unequip) continue;
                collect_clips(selector.node, 0, selector.variable, seen[selector.graph_index], query);
                if (query.names.size() == Max_Candidates) break;
            }
            cached = std::move(query.names);
        }
        if (animation::detailed_animation_trace())
            logger::info("SELECTOR WALK query type={} phase={} candidates={} first='{}'",
                weapon_type, unequip ? "unequip" : "equip", cached->size(),
                cached->empty() ? std::string_view{} : std::string_view(cached->front()));
        return *cached;
    }

    void invalidate_selector_inventory()
    {
        inventory_cache().clear();
    }
}
PLUGIN_NAMESPACE_END
