//
// Created by AmazingBuff on 2026/10/21.
//

#pragma once

#include "animation/action.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace oar
{
    [[nodiscard]] inline std::string canonical_animation_path(std::string_view path)
    {
        std::string result;
        result.reserve(path.size());
        for (unsigned char character : path)
            result.push_back(character == '/' ? '\\' : static_cast<char>(std::tolower(character)));
        return result;
    }

    struct BaseAnimation
    {
        std::uint16_t index;
        std::string name;
    };

    struct AnimationTableIdentity
    {
        void const* owner;
        void const* data;
        std::size_t count;
        bool operator==(AnimationTableIdentity const&) const = default;
    };

    class BaseAnimationProject
    {
    public:
        explicit BaseAnimationProject(AnimationTableIdentity identity,
            std::span<std::string_view const> candidates = {}) : m_identity(identity), m_fixed_count(0)
        {
            for (std::string_view name : panel_base_animation_names())
            {
                std::string key = canonical_animation_path(name);
                if (std::ranges::find(m_entries, key, &Entry::key) == m_entries.end())
                    m_entries.push_back({ std::move(key), {}, {} });
            }
            m_fixed_count = m_entries.size();
            append_candidates(candidates);
        }

        [[nodiscard]] AnimationTableIdentity identity() const { return m_identity; }
        [[nodiscard]] std::size_t requested() const { return m_entries.size(); }
        [[nodiscard]] std::size_t resolved() const
        {
            return static_cast<std::size_t>(std::ranges::count_if(m_entries,
                [](Entry const& entry) { return entry.exact || entry.fallback; }));
        }

        [[nodiscard]] std::optional<BaseAnimation> find(std::span<std::string_view const> candidates) const
        {
            for (std::string_view candidate : candidates)
            {
                const std::string key = canonical_animation_path(candidate);
                const auto at = std::ranges::find(m_entries, key, &Entry::key);
                if (at != m_entries.end())
                {
                    if (at->exact) return at->exact;
                    if (at->fallback) return at->fallback;
                }
            }
            return std::nullopt;
        }

        template <class F>
        void resolve(F&& read)
        {
            resolve_entries(m_entries, read);
        }

        template <class F>
        void resolve_candidates(std::span<std::string_view const> candidates, F&& read)
        {
            const std::size_t first_new = append_candidates(candidates);
            if (first_new < m_entries.size())
                resolve_entries(std::span{ m_entries }.subspan(first_new), read);
        }

    private:
        struct Entry
        {
            std::string key;
            std::optional<BaseAnimation> exact;
            std::optional<BaseAnimation> fallback;
        };

        std::size_t append_candidates(std::span<std::string_view const> candidates)
        {
            if (candidates.empty()) return m_entries.size();
            std::vector<std::string> extra;
            const std::span<Entry const> fixed = std::span{ m_entries }.first(m_fixed_count);
            for (std::string_view name : candidates)
            {
                if (name.empty()) continue;
                std::string key = canonical_animation_path(name);
                if (std::ranges::find(fixed, key, &Entry::key) != fixed.end() ||
                    std::ranges::find(extra, key) != extra.end())
                    continue;
                extra.push_back(std::move(key));
                if (extra.size() == Max_Dynamic_Bases) break;
            }
            const std::size_t missing = static_cast<std::size_t>(std::ranges::count_if(extra, [&](std::string const& key)
            {
                return std::ranges::find(m_entries, key, &Entry::key) == m_entries.end();
            }));
            if (m_entries.size() - m_fixed_count + missing > Max_Dynamic_Bases)
                m_entries.resize(m_fixed_count);

            const std::size_t first_new = m_entries.size();
            for (std::string& key : extra)
                if (std::ranges::find(m_entries, key, &Entry::key) == m_entries.end())
                    m_entries.push_back({ std::move(key), {}, {} });
            return first_new;
        }

        template <class F>
        void resolve_entries(std::span<Entry> entries, F& read)
        {
            for (std::size_t index = 0; index < m_identity.count; ++index)
            {
                const std::string_view name = read(index);
                std::array<char, 1024> storage;
                if (name.empty() || name.size() >= storage.size()) continue;
                for (std::size_t i = 0; i < name.size(); ++i)
                {
                    const unsigned char character = static_cast<unsigned char>(name[i]);
                    storage[i] = character == '/' ? '\\' : static_cast<char>(std::tolower(character));
                }
                std::string_view path(storage.data(), name.size());
                if (path.contains("openanimationreplacer") || path.contains("dynamicanimationreplacer")) continue;
                const auto exact = std::ranges::find(entries, path, &Entry::key);
                if (exact != entries.end() && !exact->exact)
                {
                    exact->exact = BaseAnimation{ static_cast<std::uint16_t>(index), std::string(name) };
                    exact->fallback.reset();
                }
                for (std::string_view gender : { "animations\\female\\", "animations\\male\\" })
                {
                    const std::size_t at = path.find(gender);
                    if (at != std::string_view::npos)
                    {
                        const std::size_t begin = at + std::string_view("animations\\").size();
                        const std::size_t end = at + gender.size();
                        std::move(storage.begin() + end, storage.begin() + path.size(), storage.begin() + begin);
                        path = { storage.data(), path.size() - (end - begin) };
                    }
                }
                for (Entry& entry : entries)
                {
                    if (entry.exact || entry.fallback) continue;
                    if (path == entry.key || (path.size() > entry.key.size() && path.ends_with(entry.key) &&
                        path[path.size() - entry.key.size() - 1] == '\\'))
                        entry.fallback = BaseAnimation{ static_cast<std::uint16_t>(index), std::string(name) };
                }
            }
        }

        static constexpr std::size_t Max_Dynamic_Bases = 64;
        AnimationTableIdentity m_identity;
        std::size_t m_fixed_count;
        std::vector<Entry> m_entries;
    };

    class BaseAnimationCache
    {
    public:
        struct Preparation
        {
            BaseAnimationProject const* project;
            bool initialized;
        };

        template <class F>
        [[nodiscard]] Preparation prepare(AnimationTableIdentity identity, F&& read,
            std::span<std::string_view const> candidates = {})
        {
            const auto found = std::ranges::find(m_projects, identity, &BaseAnimationProject::identity);
            if (found != m_projects.end())
            {
                found->resolve_candidates(candidates, read);
                return { &*found, false };
            }
            std::erase_if(m_projects, [&](BaseAnimationProject const& project)
            {
                return project.identity().owner == identity.owner || project.identity().data == identity.data;
            });
            if (m_projects.size() == Max_Projects) m_projects.erase(m_projects.begin());
            BaseAnimationProject& project = m_projects.emplace_back(identity, candidates);
            project.resolve(read);
            return { &project, true };
        }

        void invalidate() { m_projects.clear(); }

        template <class F>
        [[nodiscard]] static std::string binding_name(std::size_t count, std::uint16_t index, F&& read)
        {
            return index < count ? std::string(read(index)) : std::string{};
        }

    private:
        static constexpr std::size_t Max_Projects = 4;
        std::vector<BaseAnimationProject> m_projects;
    };
}
PLUGIN_NAMESPACE_END
