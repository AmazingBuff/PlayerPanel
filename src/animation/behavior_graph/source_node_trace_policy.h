//
// Created by AmazingBuff on 2026/12/03.
//
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_set>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    // v166: the active-set delta the source timeline reports while the world equips a weapon.
    //
    // The projection asks its private graph for a standing equip clip and gets nothing, while the
    // same authored graph in the world does show one. The count line the timeline already emits
    // cannot separate "the equip branch was never entered" from "it was entered but its clip never
    // activated": both leave a different count with no names attached. This type keeps the pointer
    // identity of the previously observed set, so each settled change yields exactly the nodes the
    // set gained and lost.
    //
    // A node is identified by its clone pointer when the engine has one, otherwise by its template
    // pointer. Index equality is deliberately not used: the engine reorders the array between
    // updates, so an index that still holds a clip says nothing about whether that clip survived.
    struct SourceNodeDelta
    {
        std::vector<void const*> added;
        std::vector<void const*> removed;

        [[nodiscard]] bool empty() const noexcept { return added.empty() && removed.empty(); }
        [[nodiscard]] std::size_t count() const noexcept { return added.size() + removed.size(); }
    };

    class SourceNodeTraceState final
    {
    public:
        // The caller supplies each observed node's identity in list order. The first observation
        // after an arm is a baseline: it reports no delta, because the whole set would otherwise
        // look newly added and drown the transition the trace exists to show.
        SourceNodeDelta observe(std::span<void const* const> a_nodes)
        {
            SourceNodeDelta delta;
            std::unordered_set<void const*> current;
            current.reserve(a_nodes.size());
            for (void const* const node : a_nodes)
                if (node)
                    current.insert(node);

            if (m_primed)
            {
                for (void const* const node : current)
                    if (!m_seen.contains(node))
                        delta.added.push_back(node);
                for (void const* const node : m_seen)
                    if (!current.contains(node))
                        delta.removed.push_back(node);
            }
            m_primed = true;
            m_seen.swap(current);
            return delta;
        }

        // True once a baseline exists. A caller that arms a new window must start from a fresh
        // instance so the first sample becomes the baseline again.
        [[nodiscard]] bool primed() const noexcept { return m_primed; }

    private:
        std::unordered_set<void const*> m_seen;
        bool m_primed = false;
    };
}
PLUGIN_NAMESPACE_END
