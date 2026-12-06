#define TWAIN_PROFILE_GENERATION_ONLY
#include "twain_benchmarks.cpp"

#include <gtest/gtest.h>

namespace
{
    template <typename T, path Path>
    void check_profile_samples()
    {
        using ranges = intervals<T, Path>;
        constexpr bool first_is_lower = ranges::lower0 < ranges::lower1;
        constexpr T lower0 = first_is_lower ? ranges::lower0 : ranges::lower1;
        constexpr T upper0 = first_is_lower ? ranges::upper0 : ranges::upper1;
        constexpr T lower1 = first_is_lower ? ranges::lower1 : ranges::lower0;
        constexpr T upper1 = first_is_lower ? ranges::upper1 : ranges::upper0;

        auto const samples = make_profile_samples<T, Path>();
        ASSERT_EQ(samples.size(), 65536u);
        EXPECT_EQ(samples, (make_profile_samples<T, Path>()));

        std::array<std::size_t, 5> counts{};
        std::size_t wrong_matches = 0;
        for (auto value : samples)
        {
            std::size_t const category = value < lower0 ? 0
                : value < upper0 ? 1 : value < lower1 ? 2 : value < upper1 ? 3 : 4;
            ++counts[category];
            wrong_matches += scalar_test<T, Path>(value) != (category == 1 || category == 3);
        }
        EXPECT_EQ(wrong_matches, 0u);
        for (auto count : counts)
        {
            EXPECT_GE(count, samples.size() * 18 / 100);
            EXPECT_LE(count, samples.size() * 22 / 100);
        }
    }

    TEST(BenchmarkSamples, ProfileUsesUniformReproducibleCategories)
    {
        check_profile_samples<std::uint8_t, path::msb_offset>();
        check_profile_samples<std::int32_t, path::msb_offset>();
        check_profile_samples<std::int32_t, path::single_bit_offset>();
        check_profile_samples<std::int32_t, path::multiple_bit_offset>();
        check_profile_samples<std::int32_t, path::unequal_lengths>();
        check_profile_samples<float, path::msb_offset>();
        check_profile_samples<double, path::unequal_lengths>();
    }
}
