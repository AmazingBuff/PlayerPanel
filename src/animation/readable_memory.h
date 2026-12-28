//
// Shared committed read-only page validation for native animation probes.
//
#pragma once

#include <Windows.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

PLUGIN_NAMESPACE_BEGIN
namespace animation::memory
{
    inline constexpr std::uintptr_t Minimum_User_Address = 0x10000;

    struct ReadableRegion
    {
        std::uintptr_t begin{ 0 };
        std::uintptr_t end{ 0 };
    };

    [[nodiscard]] inline bool is_readable_protection(DWORD a_protect) noexcept
    {
        if ((a_protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0)
            return false;
        switch (a_protect & 0xFFu)
        {
        case PAGE_READONLY:
        case PAGE_READWRITE:
        case PAGE_WRITECOPY:
        case PAGE_EXECUTE_READ:
        case PAGE_EXECUTE_READWRITE:
        case PAGE_EXECUTE_WRITECOPY:
            return true;
        default:
            return false;
        }
    }

    [[nodiscard]] inline bool query_readable_region(std::uintptr_t a_cursor,
        ReadableRegion& a_out) noexcept
    {
        if (a_cursor < Minimum_User_Address)
            return false;

        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(reinterpret_cast<void const*>(a_cursor), &info, sizeof(info)) == 0 ||
            info.State != MEM_COMMIT || !is_readable_protection(info.Protect) ||
            info.RegionSize == 0)
            return false;

        const std::uintptr_t region = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
        if (region > (std::numeric_limits<std::uintptr_t>::max)() - info.RegionSize ||
            region > a_cursor)
            return false;

        const std::uintptr_t region_end = region + info.RegionSize;
        if (region_end <= a_cursor)
            return false;

        a_out.begin = region;
        a_out.end = region_end;
        return true;
    }

    struct ReadableRegionCache
    {
        static constexpr std::size_t Cache_Capacity = 16;

        std::array<ReadableRegion, Cache_Capacity> regions{};
        std::size_t count{ 0 };
        std::size_t next_eviction{ 0 };

        void clear() noexcept
        {
            count = 0;
            next_eviction = 0;
        }

        [[nodiscard]] bool query(std::uintptr_t a_cursor, ReadableRegion& a_out) noexcept
        {
            for (std::size_t index = 0; index < count; ++index)
            {
                const ReadableRegion& cached = regions[index];
                if (a_cursor >= cached.begin && a_cursor < cached.end)
                {
                    a_out = cached;
                    return true;
                }
            }

            ReadableRegion queried{};
            if (!query_readable_region(a_cursor, queried))
                return false;

            if (count < Cache_Capacity)
                regions[count++] = queried;
            else
            {
                regions[next_eviction] = queried;
                next_eviction = (next_eviction + 1) % Cache_Capacity;
            }
            a_out = queried;
            return true;
        }
    };

    [[nodiscard]] inline bool is_readable(void const* a_address, std::size_t a_size) noexcept
    {
        if (!a_address || a_size == 0)
            return false;

        const std::uintptr_t start = reinterpret_cast<std::uintptr_t>(a_address);
        if (start < Minimum_User_Address ||
            start > (std::numeric_limits<std::uintptr_t>::max)() - a_size)
            return false;

        const std::uintptr_t end = start + a_size;
        std::uintptr_t cursor = start;
        while (cursor < end)
        {
            ReadableRegion region{};
            if (!query_readable_region(cursor, region))
                return false;
            cursor = (std::min)(region.end, end);
        }
        return true;
    }

    [[nodiscard]] inline bool is_readable(void const* a_address, std::size_t a_size,
        ReadableRegionCache& a_cache) noexcept
    {
        if (!a_address || a_size == 0)
            return false;

        const std::uintptr_t start = reinterpret_cast<std::uintptr_t>(a_address);
        if (start < Minimum_User_Address ||
            start > (std::numeric_limits<std::uintptr_t>::max)() - a_size)
            return false;

        const std::uintptr_t end = start + a_size;
        std::uintptr_t cursor = start;
        while (cursor < end)
        {
            ReadableRegion region{};
            if (!a_cache.query(cursor, region))
                return false;
            cursor = (std::min)(region.end, end);
        }
        return true;
    }
}
PLUGIN_NAMESPACE_END
