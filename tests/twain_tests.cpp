#include "twain.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace
{
    using byte = std::uint8_t;

    template <byte L0, byte U0, byte L1, byte U1>
    void expect_matches_scalar()
    {
        constexpr jrmwng::twain::between<byte, L0, U0, L1, U1> test;
        for (unsigned value = 0; value <= 255; ++value)
        {
            byte const input = static_cast<byte>(value);
            unsigned const expected = (L0 <= input && input <= U0) || (L1 <= input && input <= U1);
            EXPECT_EQ(test.template operator()<unsigned>(input), expected) << "input: " << value;
        }
    }

    TEST(Between, MatchesScalarForEqualLengthIntervals)
    {
        expect_matches_scalar<10, 12, 138, 140>();
        expect_matches_scalar<0, 3, 8, 11>();
        expect_matches_scalar<1, 3, 11, 13>();
    }

    TEST(Between, MatchesScalarForUnequalLengthIntervals)
    {
        expect_matches_scalar<10, 12, 20, 25>();
    }

    template <std::uint32_t L0, std::uint32_t U0, std::uint32_t L1, std::uint32_t U1>
    void expect_uint32_boundaries_match_scalar()
    {
        constexpr jrmwng::twain::between<std::uint32_t, L0, U0, L1, U1> test;
        constexpr std::array values{
            std::uint32_t{0}, L0 - 1, L0, L0 + 1, U0 - 1, U0, U0 + 1,
            L1 - 1, L1, L1 + 1, U1 - 1, U1, U1 + 1,
            std::numeric_limits<std::uint32_t>::max()
        };
        for (auto value : values)
        {
            unsigned const expected = (L0 <= value && value <= U0) || (L1 <= value && value <= U1);
            EXPECT_EQ(test.template operator()<unsigned>(value), expected) << "input: " << value;
        }
    }

    TEST(Between, MatchesScalarForBenchmarkIntervalPaths)
    {
        expect_uint32_boundaries_match_scalar<10, 20, 2147483658u, 2147483668u>();
        expect_uint32_boundaries_match_scalar<10, 20, 26, 36>();
        expect_uint32_boundaries_match_scalar<10, 20, 30, 40>();
        expect_uint32_boundaries_match_scalar<10, 20, 30, 41>();
    }

    template <typename T>
    void expect_floating_msb_offset_matches_scalar()
    {
        constexpr jrmwng::twain::between<T, T{-2}, T{-1}, T{1}, T{2}> test;
        std::array const values{
            -std::numeric_limits<T>::infinity(), T{-2}, std::nextafter(T{-2}, T{0}),
            T{-1}, std::nextafter(T{-1}, T{0}), -T{0}, T{0},
            std::nextafter(T{1}, T{0}), T{1}, std::nextafter(T{2}, T{0}), T{2},
            std::numeric_limits<T>::infinity(), std::numeric_limits<T>::quiet_NaN()
        };
        for (auto value : values)
        {
            unsigned const expected = (T{-2} <= value && value <= T{-1}) || (T{1} <= value && value <= T{2});
            EXPECT_EQ(test.template operator()<unsigned>(value), expected) << "input: " << value;
        }
    }

    TEST(Between, FloatingMsbOffsetMatchesScalar)
    {
        expect_floating_msb_offset_matches_scalar<float>();
        expect_floating_msb_offset_matches_scalar<double>();
    }

    TEST(Between, PacksVariadicAndArrayResultsInInputOrder)
    {
        constexpr jrmwng::twain::between<byte, 10, 12, 20, 25> test;
        constexpr std::array<byte, 5> values{9, 10, 13, 25, 26};
        EXPECT_EQ(test.operator()<unsigned>(byte{9}, byte{10}, byte{13}, byte{25}, byte{26}), 0b01010u);
        EXPECT_EQ(test.operator()<unsigned>(values), 0b01010u);
    }

    TEST(Between, SupportsInclusiveAndHalfOpenRanges)
    {
        constexpr jrmwng::twain::between_inclusive<int, 3, 5, 10, 12> inclusive;
        constexpr jrmwng::twain::between_range<int, 3, 5, 10, 12> half_open;
        EXPECT_EQ(inclusive.operator()<unsigned>(3, 5, 10, 12), 0b1111u);
        EXPECT_EQ(half_open.operator()<unsigned>(3, 5, 10, 12), 0b0101u);
    }
}
