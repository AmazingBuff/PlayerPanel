//
// Created by AmazingBuff on 2026/12/01.
//
#pragma once

#include <string_view>

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph::panel_clip_projection
{
    class UniqueBase final
    {
    public:
        void consider(std::string_view name) noexcept
        {
            if (m_name.empty()) m_name = name;
            else if (name != m_name) m_ambiguous = true;
        }

        [[nodiscard]] std::string_view name() const noexcept { return m_ambiguous ? std::string_view{} : m_name; }
        [[nodiscard]] bool ambiguous() const noexcept { return m_ambiguous; }

    private:
        std::string_view m_name;
        bool m_ambiguous = false;
    };
}
PLUGIN_NAMESPACE_END
