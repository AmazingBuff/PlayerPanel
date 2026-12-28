#pragma once

#include <cstdint>

namespace Conditions
{
    enum class ComparisonOperator : std::uint8_t
    {
        kEqual,
        kNotEqual,
        kGreater,
        kGreaterEqual,
        kLess,
        kLessEqual,
        kInvalid
    };
}
