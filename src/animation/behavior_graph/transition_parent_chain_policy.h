//
// Created by AmazingBuff on 2026/11/20.
//
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    inline constexpr std::size_t Parent_Chain_Active_Node_Limit = 256;
    inline constexpr std::size_t Parent_Chain_Child_Index_Limit = 4096;
    inline constexpr std::size_t Parent_Chain_Node_Limit = 64;
    inline constexpr std::size_t Parent_Chain_Edge_Limit = 128;

    struct ParentChainChildRange
    {
        std::int32_t first;
        std::int32_t count;
    };

    struct ParentChainEdge
    {
        std::uint16_t parent;
        std::int32_t child;
        std::uint16_t slot;
    };

    enum class ParentChainStatus : std::uint8_t
    {
        e_ok,
        e_overflow,
        e_invalid_range,
        e_invalid_index,
        e_cycle,
    };

    struct ParentChainTopology
    {
        std::array<bool, Parent_Chain_Active_Node_Limit> path{};
        std::array<ParentChainEdge, Parent_Chain_Edge_Limit> edges{};
        std::size_t node_count{};
        std::size_t edge_count{};
        std::size_t empty_slots{};
        std::size_t roots{};
        ParentChainStatus status{ ParentChainStatus::e_ok };
    };

    // The path includes every incoming edge to the seed or to one of its
    // ancestors. Output aliases are deliberately outside this input.
    [[nodiscard]] inline ParentChainTopology trace_parent_chain(
        std::span<ParentChainChildRange const> a_ranges,
        std::span<std::int32_t const> a_children, std::size_t a_seed) noexcept
    {
        ParentChainTopology out{};
        if (a_ranges.size() > Parent_Chain_Active_Node_Limit ||
            a_children.size() > Parent_Chain_Child_Index_Limit)
        {
            out.status = ParentChainStatus::e_overflow;
            return out;
        }
        if (a_seed >= a_ranges.size())
        {
            out.status = ParentChainStatus::e_invalid_index;
            return out;
        }

        // Build incoming links once. A slot can be in more than one recorded
        // range, so use a separate entry for each parent/slot occurrence.
        struct IncomingEdge
        {
            std::uint16_t parent;
            std::uint16_t slot;
            std::uint16_t next;
        };
        constexpr std::uint16_t no_edge = 0xFFFF;
        std::array<std::uint16_t, Parent_Chain_Active_Node_Limit> incoming;
        incoming.fill(no_edge);
        std::array<IncomingEdge, Parent_Chain_Child_Index_Limit> links;
        std::size_t link_count = 0;

        for (std::size_t parent = 0; parent < a_ranges.size(); ++parent)
        {
            ParentChainChildRange const range = a_ranges[parent];
            if (range.count == 0 && range.first == -1)
                continue;
            if (range.first < 0 || range.count < 0 ||
                static_cast<std::size_t>(range.first) > a_children.size() ||
                static_cast<std::size_t>(range.count) >
                    a_children.size() - static_cast<std::size_t>(range.first))
            {
                out.status = ParentChainStatus::e_invalid_range;
                return out;
            }
            std::size_t const start = static_cast<std::size_t>(range.first);
            std::size_t const end = start + static_cast<std::size_t>(range.count);
            for (std::size_t slot = start; slot < end; ++slot)
            {
                std::int32_t const child = a_children[slot];
                if (child == -1)
                {
                    ++out.empty_slots;
                    continue;
                }
                if (child < 0 || static_cast<std::size_t>(child) >= a_ranges.size())
                {
                    out.status = ParentChainStatus::e_invalid_index;
                    return out;
                }
                if (link_count == links.size())
                {
                    out.status = ParentChainStatus::e_overflow;
                    return out;
                }
                std::size_t const child_index = static_cast<std::size_t>(child);
                links[link_count] = { static_cast<std::uint16_t>(parent),
                    static_cast<std::uint16_t>(slot), incoming[child_index] };
                incoming[child_index] = static_cast<std::uint16_t>(link_count++);
            }
        }

        std::array<std::uint16_t, Parent_Chain_Node_Limit> pending;
        pending[0] = static_cast<std::uint16_t>(a_seed);
        out.node_count = 1;
        out.path[a_seed] = true;
        for (std::size_t i = 0; i < out.node_count; ++i)
        {
            std::uint16_t const child = pending[i];
            if (incoming[child] == no_edge)
                ++out.roots;
            for (std::uint16_t link = incoming[child]; link != no_edge; link = links[link].next)
            {
                IncomingEdge const& edge = links[link];
                if (out.edge_count == out.edges.size() ||
                    (!out.path[edge.parent] && out.node_count == pending.size()))
                {
                    out.status = ParentChainStatus::e_overflow;
                    return out;
                }
                out.edges[out.edge_count++] = { edge.parent, child, edge.slot };
                if (!out.path[edge.parent])
                {
                    out.path[edge.parent] = true;
                    pending[out.node_count++] = edge.parent;
                }
            }
        }

        // Verify that every discovered ancestor can be reached from a root.
        std::array<std::uint16_t, Parent_Chain_Active_Node_Limit> parent_counts{};
        for (std::size_t i = 0; i < out.edge_count; ++i)
            ++parent_counts[static_cast<std::size_t>(out.edges[i].child)];
        std::size_t ready = 0;
        for (std::size_t i = 0; i < a_ranges.size(); ++i)
        {
            if (out.path[i] && parent_counts[i] == 0)
                pending[ready++] = static_cast<std::uint16_t>(i);
        }
        for (std::size_t i = 0; i < ready; ++i)
        {
            for (std::size_t j = 0; j < out.edge_count; ++j)
            {
                ParentChainEdge const& edge = out.edges[j];
                if (edge.parent == pending[i] && --parent_counts[static_cast<std::size_t>(edge.child)] == 0)
                    pending[ready++] = static_cast<std::uint16_t>(edge.child);
            }
        }
        if (ready != out.node_count)
            out.status = ParentChainStatus::e_cycle;
        return out;
    }

    // One enclosing state machine that has not selected the child this chain descends through.
    struct SelectedBranchBlock
    {
        std::uint16_t parent;
        std::int32_t child;
    };

    // Whether the seed of a chain sits on a selected branch, and otherwise the machine that cut
    // the last way down to it. `block` stays empty for a chain that is not e_ok: such a chain
    // carries no complete edge list, so nothing can be called selected and no machine can be
    // named.
    struct BranchSelection
    {
        bool selected{ false };
        std::optional<SelectedBranchBlock> block;
        // State machines on the selected path from a root of the chain down to the seed that
        // crosses the fewest of them. Every clip under a selected state is reached, the ones a
        // sub-machine supplies included; the one on the shallowest path is the state's own.
        std::size_t depth{};
    };

    // Whether `a_target` is `a_start` or follows from it along the edges of a chain, parent to
    // child. A chain that is not e_ok carries no complete edge list and reaches nothing.
    [[nodiscard]] inline bool chain_reaches(
        ParentChainTopology const& a_path, std::size_t a_start, std::size_t a_target) noexcept
    {
        if (a_path.status != ParentChainStatus::e_ok || a_start >= a_path.path.size() ||
            a_target >= a_path.path.size())
            return false;
        std::array<bool, Parent_Chain_Active_Node_Limit> seen{};
        seen[a_start] = true;
        // The chain is acyclic (any other is e_cycle), so each pass follows one level further.
        for (std::size_t pass = 0; pass < a_path.node_count; ++pass)
        {
            bool changed = false;
            for (std::size_t i = 0; i < a_path.edge_count; ++i)
            {
                ParentChainEdge const& edge = a_path.edges[i];
                const std::size_t child = static_cast<std::size_t>(edge.child);
                if (!seen[edge.parent] || seen[child]) continue;
                seen[child] = true;
                changed = true;
            }
            if (seen[a_target] || !changed) break;
        }
        return seen[a_target];
    }

    // Asks `a_selects(parent, child)` about every edge of a chain returned by trace_parent_chain.
    // The callable returns nullopt for a parent that is not a state machine and otherwise whether
    // the machine's current state is that child. A node is reached while nothing in the chain
    // points at it, or while some reached parent points at it and, being a state machine, still
    // holds it as its state. The seed is on a selected branch when it is reached, and `depth`
    // then counts the state machines on the best of its selected paths.
    //
    // One path is enough. A traced chain holds every incoming edge of the seed and of each
    // ancestor, and a node reached through two parents is one object that both read: a clip that
    // a leaving state references as well as the current state is still output through the current
    // one. When no path is left, the first machine edge in edge order whose parent is reached is
    // returned: a machine the selected branch did reach and that did not select this child.
    template <class Select>
    [[nodiscard]] BranchSelection select_branch(
        ParentChainTopology const& a_path, std::size_t a_seed, Select&& a_selects)
    {
        if (a_path.status != ParentChainStatus::e_ok || a_seed >= a_path.path.size())
            return BranchSelection{};

        std::array<bool, Parent_Chain_Edge_Limit> open{};
        std::array<bool, Parent_Chain_Edge_Limit> machine{};
        for (std::size_t i = 0; i < a_path.edge_count; ++i)
        {
            const std::optional<bool> selected = a_selects(static_cast<std::size_t>(a_path.edges[i].parent),
                static_cast<std::size_t>(a_path.edges[i].child));
            open[i] = selected.value_or(true);
            machine[i] = selected.has_value();
        }

        // A node nothing in the chain points at is where a selected branch starts.
        std::array<bool, Parent_Chain_Active_Node_Limit> root{};
        std::array<bool, Parent_Chain_Active_Node_Limit> reached{};
        for (std::size_t node = 0; node < a_path.path.size(); ++node)
        {
            if (!a_path.path[node]) continue;
            bool parented = false;
            for (std::size_t i = 0; i < a_path.edge_count && !parented; ++i)
                parented = static_cast<std::size_t>(a_path.edges[i].child) == node;
            root[node] = !parented;
            reached[node] = root[node];
        }

        // The chain is acyclic (any other is e_cycle), so each pass reaches one level further.
        for (std::size_t pass = 0; pass < a_path.node_count; ++pass)
        {
            bool changed = false;
            for (std::size_t i = 0; i < a_path.edge_count; ++i)
            {
                ParentChainEdge const& edge = a_path.edges[i];
                const std::size_t child = static_cast<std::size_t>(edge.child);
                if (!open[i] || reached[child] || !reached[edge.parent]) continue;
                reached[child] = true;
                changed = true;
            }
            if (!changed) break;
        }
        if (reached[a_seed])
        {
            // Relaxing in edge order, one level further per pass, as above.
            std::array<std::size_t, Parent_Chain_Active_Node_Limit> depth{};
            std::array<bool, Parent_Chain_Active_Node_Limit> known{ root };
            for (std::size_t pass = 0; pass < a_path.node_count; ++pass)
            {
                bool changed = false;
                for (std::size_t i = 0; i < a_path.edge_count; ++i)
                {
                    ParentChainEdge const& edge = a_path.edges[i];
                    const std::size_t child = static_cast<std::size_t>(edge.child);
                    if (!open[i] || !known[edge.parent]) continue;
                    const std::size_t candidate = depth[edge.parent] + (machine[i] ? 1 : 0);
                    if (known[child] && depth[child] <= candidate) continue;
                    known[child] = true;
                    depth[child] = candidate;
                    changed = true;
                }
                if (!changed) break;
            }
            return BranchSelection{ true, std::nullopt, depth[a_seed] };
        }
        for (std::size_t i = 0; i < a_path.edge_count; ++i)
        {
            if (open[i] || !reached[a_path.edges[i].parent]) continue;
            return BranchSelection{ false, SelectedBranchBlock{ a_path.edges[i].parent, a_path.edges[i].child } };
        }
        // Every node of an e_ok chain is reachable from a root, so a way down to an unreached seed
        // always ends in a closed edge. The chain is e_ok here, but the caller must not read an
        // unnamed rejection as an acceptance.
        return BranchSelection{};
    }
}
PLUGIN_NAMESPACE_END
