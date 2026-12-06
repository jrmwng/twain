#include "twain.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <type_traits>

#ifdef TWAIN_TEST_EXPECT_PROFILE
#ifndef TWAIN_PROFILE_HEADER
#error "The Twain target did not propagate its generated profile"
#endif
static_assert(jrmwng::twain::default_benchmark<int>.msb_duration
    == jrmwng::twain::benchmark_result<int>.msb_duration);
#endif

namespace
{
    using byte = std::uint8_t;

    struct observed_value
    {
        int value;
        static inline unsigned comparisons = 0;

        constexpr bool operator< (observed_value other) const noexcept
        {
            return value < other.value;
        }

        constexpr bool operator<= (observed_value other) const noexcept
        {
            if (!std::is_constant_evaluated())
                ++comparisons;
            return value <= other.value;
        }
    };

    template <byte L0, byte U0, byte L1, byte U1>
    void expect_matches_scalar()
    {
        constexpr jrmwng::twain::between<byte, L0, U0, L1, U1> test;
        for (unsigned value = 0; value <= 255; ++value)
        {
            byte const input = static_cast<byte>(value);
            unsigned const expected = (L0 <= input && input <= U0) || (L1 <= input && input <= U1);
            EXPECT_EQ(static_cast<unsigned>(test(input)), expected) << "input: " << value;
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
            EXPECT_EQ(static_cast<unsigned>(test(value)), expected) << "input: " << value;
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
            EXPECT_EQ(static_cast<unsigned>(test(value)), expected) << "input: " << value;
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
        EXPECT_EQ(static_cast<unsigned>(test(byte{9}, byte{10}, byte{13}, byte{25}, byte{26})), 0b01010u);
        EXPECT_EQ(static_cast<unsigned>(test(values)), 0b01010u);
    }

    TEST(Between, ConvertsDeferredResultsToMasks)
    {
        constexpr jrmwng::twain::between<int, 3, 5, 60, 63> test;
        constexpr auto values = [] {
            std::array<int, 64> result{};
            for (std::size_t i = 0; i < result.size(); ++i)
                result[i] = static_cast<int>(i);
            return result;
        }();
        constexpr auto result = test(values);
        static_assert(std::is_convertible_v<decltype(result), std::uint64_t>);
        static_assert(!std::is_convertible_v<decltype(result), std::uint32_t>);
        constexpr std::uint64_t mask = result;
        static_assert(mask == UINT64_C(0xf000000000000038));
        EXPECT_EQ(mask, UINT64_C(0xf000000000000038));

        auto inputs = std::array{3, 6, 63};
        auto const saved = test(inputs);
        inputs[0] = 0;
        EXPECT_EQ(static_cast<std::uint8_t>(saved), 0b101u);
        EXPECT_EQ(static_cast<std::uint64_t>(saved), 0b101u);
        EXPECT_EQ(static_cast<std::uint64_t>(test(inputs)), 0b100u);
    }

    template <jrmwng::twain::benchmark R, byte L0, byte U0, byte L1, byte U1>
    void expect_profile_matches_scalar()
    {
        constexpr jrmwng::twain::between<byte, L0, U0, L1, U1, R> test;
        for (unsigned value = 0; value <= 255; ++value)
        {
            byte const input = static_cast<byte>(value);
            unsigned const expected = (L0 <= input && input <= U0) || (L1 <= input && input <= U1);
            EXPECT_EQ(static_cast<unsigned>(test(input)), expected) << "input: " << value;
        }
        EXPECT_EQ(static_cast<unsigned>(test(byte{L0}, byte{0}, byte{L1})), 0b101u);
    }

    TEST(Between, ForcedBenchmarkBranchesMatchScalar)
    {
        expect_profile_matches_scalar<{0.f, 1.f, 2.f, 3.f, 4.f}, 10, 12, 138, 140>();
        expect_profile_matches_scalar<{1.f, 0.f, 2.f, 3.f, 4.f}, 10, 12, 26, 28>();
        expect_profile_matches_scalar<{2.f, 2.f, 0.f, 3.f, 4.f}, 10, 12, 30, 32>();
        expect_profile_matches_scalar<{2.f, 2.f, 2.f, 0.f, 1.f}, 10, 12, 20, 25>();
        expect_profile_matches_scalar<{2.f, 2.f, 2.f, 1.f, 0.f}, 10, 12, 20, 25>();
    }

    TEST(Between, LogicalBranchShortCircuitsSecondInterval)
    {
        constexpr jrmwng::twain::benchmark logical{2.f, 2.f, 2.f, 1.f, 0.f};
        constexpr jrmwng::twain::between<observed_value,
            observed_value{10}, observed_value{12}, observed_value{20}, observed_value{25}, logical> test;

        observed_value::comparisons = 0;
        EXPECT_EQ(static_cast<unsigned>(test(observed_value{11})), 1u);
        EXPECT_EQ(observed_value::comparisons, 2u);

        observed_value::comparisons = 0;
        EXPECT_EQ(static_cast<unsigned>(test(observed_value{21})), 1u);
        EXPECT_EQ(observed_value::comparisons, 4u);
    }

    TEST(Between, SupportsInclusiveAndHalfOpenRanges)
    {
        constexpr jrmwng::twain::between_inclusive<int, 3, 5, 10, 12> inclusive;
        constexpr jrmwng::twain::between_range<int, 3, 5, 10, 12> half_open;
        EXPECT_EQ(static_cast<unsigned>(inclusive(3, 5, 10, 12)), 0b1111u);
        EXPECT_EQ(static_cast<unsigned>(half_open(3, 5, 10, 12)), 0b0101u);
    }

    TEST(Between, AliasesForwardExplicitBenchmark)
    {
        using namespace jrmwng::twain;
        constexpr benchmark profile{2.f, 2.f, 2.f, 1.f, 0.f};
        using inclusive = between_inclusive<int, 5, 3, 12, 10, profile>;
        using half_open = between_range<int, 3, 5, 10, 12, profile>;
        using exclusive = between_exclusive<int, 3, 5, 10, 12, profile>;

        static_assert(std::same_as<inclusive, between<int, 3, 5, 10, 12, profile>>);
        static_assert(std::same_as<half_open, between<int, 3, 4, 10, 11, profile>>);
        static_assert(std::same_as<exclusive, between<int, 4, 4, 11, 11, profile>>);

        EXPECT_EQ(static_cast<unsigned>(inclusive{}(3, 5, 10, 12)), 0b1111u);
        EXPECT_EQ(static_cast<unsigned>(half_open{}(3, 5, 10, 12)), 0b0101u);
        EXPECT_EQ(static_cast<unsigned>(exclusive{}(3, 4, 10, 11)), 0b1010u);
    }
}
