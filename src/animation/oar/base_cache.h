#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace oar
{
    inline std::string canonical_animation_path(std::string_view path)
    {
        std::string result;
        result.reserve(path.size());
        for (unsigned char character : path)
            result.push_back(character == '/' ? '\\' : static_cast<char>(std::tolower(character)));
        return result;
    }

    struct BaseAnimation
    {
        std::uint16_t index = 0xFFFF;
        std::string name;
    };

    struct AnimationTableIdentity
    {
        void const* owner = nullptr;
        void const* data = nullptr;
        std::size_t count = 0;

        bool operator==(AnimationTableIdentity const&) const = default;
    };

    class BaseAnimationProject
    {
    public:
        BaseAnimationProject(AnimationTableIdentity identity, std::span<std::string_view const> candidates = {})
            : m_identity(identity)
        {
            append_candidates(candidates);
        }

        [[nodiscard]] AnimationTableIdentity identity() const { return m_identity; }

        [[nodiscard]] std::optional<BaseAnimation> find(std::span<std::string_view const> candidates) const
        {
            for (std::string_view candidate : candidates)
            {
                const std::string key = canonical_animation_path(candidate);
                const auto at = std::ranges::find(m_entries, key, &Entry::key);
                if (at == m_entries.end()) continue;
                if (at->exact) return at->exact;
                if (at->fallback) return at->fallback;
            }
            return std::nullopt;
        }

        template <class Reader>
        void resolve(Reader&& read)
        {
            resolve_entries(m_entries, read);
        }

        template <class Reader>
        void resolve_candidates(std::span<std::string_view const> candidates, Reader&& read)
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
            for (std::string_view name : candidates)
            {
                if (name.empty()) continue;
                std::string key = canonical_animation_path(name);
                if (std::ranges::find(m_entries, key, &Entry::key) != m_entries.end() ||
                    std::ranges::find(extra, key) != extra.end())
                    continue;
                extra.push_back(std::move(key));
                if (extra.size() == Max_Dynamic_Bases) break;
            }
            if (m_entries.size() + extra.size() > Max_Dynamic_Bases)
                extra.resize(Max_Dynamic_Bases - std::min(m_entries.size(), Max_Dynamic_Bases));
            const std::size_t first_new = m_entries.size();
            for (std::string& key : extra)
                m_entries.push_back({ std::move(key), {}, {} });
            return first_new;
        }

        template <class Reader>
        void resolve_entries(std::span<Entry> entries, Reader& read)
        {
            for (std::size_t index = 0; index < m_identity.count; ++index)
            {
                const std::string_view name = read(index);
                if (name.empty() || name.size() >= 1024) continue;
                std::string path = canonical_animation_path(name);
                if (path.contains("openanimationreplacer") || path.contains("dynamicanimationreplacer")) continue;
                const auto exact = std::ranges::find(entries, std::string_view{ path }, &Entry::key);
                if (exact != entries.end() && !exact->exact)
                {
                    exact->exact = BaseAnimation{ static_cast<std::uint16_t>(index), std::string(name) };
                    exact->fallback.reset();
                }
                for (std::string_view gender : { "animations\\female\\", "animations\\male\\" })
                {
                    const std::size_t at = path.find(gender);
                    if (at == std::string::npos) continue;
                    const std::size_t begin = at + std::string_view("animations\\").size();
                    const std::size_t end = at + gender.size();
                    path.erase(begin, end - begin);
                    break;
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
        std::vector<Entry> m_entries;
    };

    class BaseAnimationCache
    {
    public:
        struct Preparation
        {
            BaseAnimationProject const* project = nullptr;
            bool initialized = false;
        };

        template <class Reader>
        [[nodiscard]] Preparation prepare(AnimationTableIdentity identity, Reader&& read,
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

        template <class Reader>
        [[nodiscard]] static std::string binding_name(std::size_t count, std::uint16_t index, Reader&& read)
        {
            return index < count ? std::string(read(index)) : std::string{};
        }

    private:
        static constexpr std::size_t Max_Projects = 4;
        std::vector<BaseAnimationProject> m_projects;
    };
}
PLUGIN_NAMESPACE_END
