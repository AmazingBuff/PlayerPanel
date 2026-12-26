//
// C-3B-WREF v1: pure policy helpers shared by world_ref_probe and unit tests.
// Contract: docs/diagnostics/native-query-v248-contract-20261227/README.md §5.
//
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph::world_ref_probe_policy
{
    // C-3B-WREF v1 §5.1: lowercase, '/' -> '\\', strip leading ".\\", and ensure the
    // "animations\\" prefix. Idempotent.
    [[nodiscard]] inline std::string norm_base(std::string_view path)
    {
        std::string p;
        p.reserve(path.size() + 12);
        for (char ch : path)
        {
            if (ch == '/' || ch == '\\') p.push_back('\\');
            else if (ch >= 'A' && ch <= 'Z') p.push_back(static_cast<char>(ch - 'A' + 'a'));
            else if (static_cast<unsigned char>(ch) >= 0x20 && static_cast<unsigned char>(ch) < 0x7F && ch != '\'')
                p.push_back(ch);
        }
        std::size_t first = 0;
        std::size_t last = p.size();
        while (first < last && p[first] == ' ') ++first;
        while (last > first && p[last - 1] == ' ') --last;
        std::string trimmed = p.substr(first, last - first);
        while (trimmed.size() >= 2 && trimmed[0] == '.' && trimmed[1] == '\\')
            trimmed.erase(0, 2);
        if (trimmed.empty()) return {};
        if (trimmed.rfind("animations\\", 0) != 0)
        {
            std::size_t pos = 0;
            while (pos < trimmed.size() && trimmed[pos] == '\\') ++pos;
            trimmed.erase(0, pos);
            return std::string("animations\\") + trimmed;
        }
        return trimmed;
    }

    [[nodiscard]] inline std::string_view leaf_name(std::string const& norm_path) noexcept
    {
        const std::size_t pos = norm_path.rfind('\\');
        return pos == std::string::npos ? std::string_view(norm_path) : std::string_view(norm_path).substr(pos + 1);
    }

    // C-3B-WREF v1 §5.2: leaf-only non-idle transition candidate filter (never filters segments).
    [[nodiscard]] inline bool is_transition_candidate(std::string_view base, int /*mode*/) noexcept
    {
        const std::string norm = norm_base(base);
        if (norm.empty()) return false;
        const std::string_view leaf = leaf_name(norm);
        if (leaf == "mt_idle.hkx" || leaf == "1hm_idle.hkx" || leaf == "mlh_idle.hkx" ||
            leaf == "2hm_idle.hkx" || leaf == "idle.hkx")
            return false;
        if (leaf.substr(0, 7) == "mt_idle" || leaf.substr(0, 5) == "scar_")
            return false;
        return true;
    }

    // Sanitize a logged string: printable ASCII 0x20..0x7E excluding '\'' only.
    [[nodiscard]] inline std::string clean_log_field(std::string_view text)
    {
        std::string out;
        out.reserve(text.size());
        for (char ch : text)
        {
            const auto byte = static_cast<unsigned char>(ch);
            if (byte >= 0x20 && byte < 0x7F && ch != '\'') out.push_back(ch);
        }
        return out;
    }
}
PLUGIN_NAMESPACE_END
