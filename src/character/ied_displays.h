//
// Created by AmazingBuff on 2026/12/11.
//
#pragma once
#include <cstddef>
#include <optional>
#include <string_view>

namespace RE { class NiAVObject; }

PLUGIN_NAMESPACE_BEGIN

[[nodiscard]] constexpr bool is_ied_display_node(std::string_view parent, std::string_view name) noexcept
{
    constexpr std::string_view reference_mount = "OBJECT R ";
    constexpr std::string_view parent_mount = "OBJECT P ";
    if (parent.size() <= reference_mount.size() || (!parent.starts_with(reference_mount) && !parent.starts_with(parent_mount)) ||
        !name.ends_with(']')) return false;

    constexpr std::string_view prefixes[]{ "OBJECT WEAPON [", "OBJECT SHIELD [", "OBJECT ARMOR [",
        "OBJECT LIGHT [", "OBJECT AMMO [", "OBJECT MISC [", "OBJECT GROUP [" };
    const auto form_id = [](std::string_view value)
    {
        return value.size() == 8 && value.find_first_not_of("0123456789ABCDEFabcdef") == std::string_view::npos;
    };
    for (std::string_view prefix : prefixes)
    {
        if (!name.starts_with(prefix)) continue;
        const std::string_view ids = name.substr(prefix.size(), name.size() - prefix.size() - 1);
        if (form_id(ids)) return true;
        return (prefix == "OBJECT SHIELD [" || prefix == "OBJECT ARMOR [") && ids.size() == 17 &&
            ids[8] == '/' && form_id(ids.substr(0, 8)) && form_id(ids.substr(9));
    }
    return false;
}

class IedDisplayRefresh final
{
public:
    [[nodiscard]] bool observe(std::size_t signature) noexcept
    {
        if (!m_captured || *m_captured == signature)
        {
            m_pending.reset();
            return false;
        }
        const bool settled = m_pending == signature;
        m_pending = signature;
        return settled;
    }

    void captured(std::size_t signature) noexcept
    {
        m_captured = signature;
        m_pending.reset();
    }

private:
    std::optional<std::size_t> m_captured;
    std::optional<std::size_t> m_pending;
};

[[nodiscard]] bool ied_display_provider_loaded() noexcept;
[[nodiscard]] bool is_ied_display_root(RE::NiAVObject const& object) noexcept;
[[nodiscard]] bool is_in_ied_display(RE::NiAVObject const& object) noexcept;
[[nodiscard]] bool ied_display_visible(RE::NiAVObject const& object, RE::NiAVObject const& root) noexcept;
[[nodiscard]] std::size_t ied_display_signature(RE::NiAVObject& root);

PLUGIN_NAMESPACE_END
