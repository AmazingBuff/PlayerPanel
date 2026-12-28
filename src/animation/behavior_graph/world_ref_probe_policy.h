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
    inline void norm_base_into(std::string_view path, std::string& out)
    {
        out.clear();
        out.reserve(path.size() + 12);
        for (char ch : path)
        {
            if (ch == '/' || ch == '\\') out.push_back('\\');
            else if (ch >= 'A' && ch <= 'Z') out.push_back(static_cast<char>(ch - 'A' + 'a'));
            else if (static_cast<unsigned char>(ch) >= 0x20 &&
                static_cast<unsigned char>(ch) < 0x7F && ch != '\'')
                out.push_back(ch);
        }
        std::size_t first = 0;
        std::size_t last = out.size();
        while (first < last && out[first] == ' ') ++first;
        while (last > first && out[last - 1] == ' ') --last;
        if (first > 0 || last < out.size())
        {
            std::size_t write = 0;
            for (std::size_t read = first; read < last; ++read)
                out[write++] = out[read];
            out.resize(write);
        }

        std::size_t strip = 0;
        while (out.size() - strip >= 2 && out[strip] == '.' && out[strip + 1] == '\\')
            strip += 2;
        if (strip > 0) out.erase(0, strip);
        if (out.empty()) return;
        if (out.rfind("animations\\", 0) != 0)
        {
            std::size_t pos = 0;
            while (pos < out.size() && out[pos] == '\\') ++pos;
            if (pos > 0) out.erase(0, pos);
            out.insert(0, "animations\\");
        }
    }

    [[nodiscard]] inline std::string norm_base(std::string_view path)
    {
        std::string normalized;
        norm_base_into(path, normalized);
        return normalized;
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
