#pragma once
#include <cstdint>
#include <cctype>
#include <string>
#include <string_view>

PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    inline std::string normalized_path(std::string_view name)
    {
        std::string path(name);
        for (char& c : path)
            c = c == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return path;
    }

    enum class IdleMatch { none, fallback, exact };

    inline IdleMatch idle_match(std::string_view name)
    {
        if (name.empty() || name.size() >= 1024) return IdleMatch::none;
        const auto path = normalized_path(name);
        if (path.contains("openanimationreplacer") || path.contains("dynamicanimationreplacer"))
            return IdleMatch::none;
        if (path == "animations\\mt_idle.hkx") return IdleMatch::exact;
        for (std::string_view base : { "animations\\mt_idle.hkx", "animations\\male\\mt_idle.hkx",
                "animations\\female\\mt_idle.hkx" })
            if (path == base || (path.ends_with(base) && path[path.size() - base.size() - 1] == '\\'))
                return IdleMatch::fallback;
        return IdleMatch::none;
    }

    constexpr bool keep_idle(bool requested, std::uint64_t bound, std::uint64_t current)
    {
        return requested && bound == current;
    }
}
PLUGIN_NAMESPACE_END
