#include "twain.hpp"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <type_traits>

namespace
{
    enum class path { msb_offset, single_bit_offset, multiple_bit_offset, unequal_lengths };

    template <typename T, path Path>
    struct intervals
    {
        using bits = typename decltype(jrmwng::twain::make_strong_uint(T{}))::value_type;
        static_assert(!std::floating_point<T> || std::numeric_limits<T>::is_iec559);

        static constexpr bits base = [] {
            if constexpr (std::floating_point<T>)
                return std::bit_cast<bits>(T{1});
            else
                return bits{0};
        }();
        static constexpr bits offset = [] {
            if constexpr (Path == path::msb_offset)
                return static_cast<bits>(bits{1} << (std::numeric_limits<bits>::digits - 1));
            else if constexpr (Path == path::single_bit_offset)
                return bits{16};
            else
                return bits{20};
        }();
        static constexpr T first0 = std::bit_cast<T>(static_cast<bits>(base + 10));
        static constexpr T first1 = std::bit_cast<T>(static_cast<bits>(base + 20));
        static constexpr T second0 = std::bit_cast<T>(static_cast<bits>(base + offset + 10));
        static constexpr T second1 = std::bit_cast<T>(static_cast<bits>(
            base + offset + (Path == path::unequal_lengths ? 21 : 20)));
        static constexpr T lower0 = std::min(first0, first1);
        static constexpr T upper0 = std::max(first0, first1);
        static constexpr T lower1 = std::min(second0, second1);
        static constexpr T upper1 = std::max(second0, second1);
        using test = jrmwng::twain::between<T, lower0, upper0, lower1, upper1>;

        static constexpr auto plan = test::plan_equal_length_pair();
        static_assert((Path == path::unequal_lengths) == !plan.has_value());
        static_assert(Path == path::unequal_lengths
            || (plan->offset.m_value == offset
                && ((Path == path::multiple_bit_offset) != std::has_single_bit(offset))
                && ((Path == path::msb_offset)
                    == (offset == static_cast<bits>(bits{1} << (std::numeric_limits<bits>::digits - 1))))));
    };

    constexpr std::size_t sample_count = 4096;

    template <typename T, path Path>
    auto make_samples()
    {
        using ranges = intervals<T, Path>;
        using bits = typename ranges::bits;
        std::mt19937_64 random_engine{0};
        std::array<T, 60> candidates{};
        std::size_t index = 0;
        for (T boundary : {ranges::lower0, ranges::upper0, ranges::lower1, ranges::upper1})
        {
            bits const representation = std::bit_cast<bits>(boundary);
            for (int delta = -2; delta <= 2; ++delta)
                candidates[index++] = std::bit_cast<T>(static_cast<bits>(representation + delta));
        }
        for (auto endpoints : {std::array{ranges::lower0, ranges::upper0},
                               std::array{ranges::lower1, ranges::upper1}})
        {
            bits const a = std::bit_cast<bits>(endpoints[0]);
            bits const b = std::bit_cast<bits>(endpoints[1]);
            bits const low = std::min(a, b);
            bits const high = std::max(a, b);
            candidates[index++] = std::bit_cast<T>(static_cast<bits>(low + (high - low) / 2));
        }
        candidates[index++] = T{0};
        candidates[index++] = std::numeric_limits<T>::lowest();
        candidates[index++] = std::numeric_limits<T>::max();
        if constexpr (std::floating_point<T>)
        {
            candidates[index++] = -T{0};
            candidates[index++] = std::numeric_limits<T>::infinity();
            candidates[index++] = -std::numeric_limits<T>::infinity();
            candidates[index++] = std::numeric_limits<T>::quiet_NaN();
        }
        while (index < candidates.size())
            candidates[index++] = std::bit_cast<T>(static_cast<bits>(random_engine()));

        std::array<T, sample_count> samples{};
        for (auto &value : samples)
            std::sample(candidates.begin(), candidates.end(), &value, 1, random_engine);
        return samples;
    }

    template <typename T, path Path>
    bool scalar_test(T value)
    {
        using ranges = intervals<T, Path>;
        return (ranges::lower0 <= value && value <= ranges::upper0)
            || (ranges::lower1 <= value && value <= ranges::upper1);
    }

    template <typename T, path Path>
    void dual_interval(benchmark::State &state)
    {
        constexpr typename intervals<T, Path>::test test;
        auto const samples = make_samples<T, Path>();
        for (auto value : samples)
        {
            if (test.template operator()<unsigned>(value) != static_cast<unsigned>(scalar_test<T, Path>(value)))
            {
                state.SkipWithError("dual interval result differs from scalar comparison");
                return;
            }
        }

        std::size_t index = 0;
        for (auto _ : state)
        {
            auto value = samples[index];
            benchmark::DoNotOptimize(value);
            auto result = test.template operator()<unsigned>(value);
            benchmark::DoNotOptimize(result);
            index = (index + 1) % sample_count;
        }
    }

    template <typename T, path Path>
    void scalar_comparison(benchmark::State &state)
    {
        auto const samples = make_samples<T, Path>();
        std::size_t index = 0;
        for (auto _ : state)
        {
            auto value = samples[index];
            benchmark::DoNotOptimize(value);
            auto result = scalar_test<T, Path>(value);
            benchmark::DoNotOptimize(result);
            index = (index + 1) % sample_count;
        }
    }

#define BENCHMARK_TYPE_PATH(T, P) \
    BENCHMARK_TEMPLATE(dual_interval, T, path::P); \
    BENCHMARK_TEMPLATE(scalar_comparison, T, path::P)

#define BENCHMARK_TYPE(T) \
    BENCHMARK_TYPE_PATH(T, msb_offset); \
    BENCHMARK_TYPE_PATH(T, single_bit_offset); \
    BENCHMARK_TYPE_PATH(T, multiple_bit_offset); \
    BENCHMARK_TYPE_PATH(T, unequal_lengths)

    BENCHMARK_TYPE(std::int8_t);
    BENCHMARK_TYPE(std::uint8_t);
    BENCHMARK_TYPE(std::int16_t);
    BENCHMARK_TYPE(std::uint16_t);
    BENCHMARK_TYPE(std::int32_t);
    BENCHMARK_TYPE(std::uint32_t);
    BENCHMARK_TYPE(std::int64_t);
    BENCHMARK_TYPE(std::uint64_t);
    BENCHMARK_TYPE(float);
    BENCHMARK_TYPE(double);

#undef BENCHMARK_TYPE
#undef BENCHMARK_TYPE_PATH
}
