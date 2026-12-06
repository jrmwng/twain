#ifdef TWAIN_BENCHMARK_PROFILE_HEADER
#include TWAIN_BENCHMARK_PROFILE_HEADER
#ifndef TWAIN_BENCHMARK_RESULT
#error "The benchmark profile header must define TWAIN_BENCHMARK_RESULT"
#endif
#endif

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
#include <vector>

namespace
{
    enum class path { msb_offset, single_bit_offset, multiple_bit_offset, unequal_lengths };
    enum class method { msb, single_bit, multi_bits, bitwise, logical };

    constexpr jrmwng::twain::benchmark baseline_benchmark{0.f, 1.f, 2.f, 3.f, 4.f};

#ifndef TWAIN_BENCHMARK_RESULT
    static_assert(
        jrmwng::twain::default_benchmark<int>.msb_duration == baseline_benchmark.msb_duration
        && jrmwng::twain::default_benchmark<int>.single_bit_duration == baseline_benchmark.single_bit_duration
        && jrmwng::twain::default_benchmark<int>.multi_bits_duration == baseline_benchmark.multi_bits_duration
        && jrmwng::twain::default_benchmark<int>.bitwise_duration == baseline_benchmark.bitwise_duration
        && jrmwng::twain::default_benchmark<int>.logical_duration == baseline_benchmark.logical_duration,
        "Update the dispatch comparison baseline to match the unprofiled default");
#endif

    template <method Method>
    consteval jrmwng::twain::benchmark force_method()
    {
        if constexpr (Method == method::msb)
            return baseline_benchmark;
        else if constexpr (Method == method::single_bit)
            return {1.f, 0.f, 2.f, 3.f, 4.f};
        else if constexpr (Method == method::multi_bits)
            return {2.f, 2.f, 0.f, 3.f, 4.f};
        else if constexpr (Method == method::bitwise)
            return {2.f, 2.f, 2.f, 0.f, 1.f};
        else
            return {2.f, 2.f, 2.f, 1.f, 0.f};
    }

    template <typename T, path Path, bool Holdout = false>
    struct intervals
    {
        using bits = typename decltype(jrmwng::twain::make_strong_uint(T{}))::value_type;
        static_assert(!std::floating_point<T> || std::numeric_limits<T>::is_iec559);

        static constexpr bits base = [] {
            if constexpr (std::floating_point<T>)
                return std::bit_cast<bits>(Holdout ? T{4} : T{1});
            else
                return bits{Holdout ? 48 : 0};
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
        template <method Method>
        using forced_test = jrmwng::twain::between<
            T, lower0, upper0, lower1, upper1, force_method<Method>()>;
        using baseline_test = jrmwng::twain::between<
            T, lower0, upper0, lower1, upper1, baseline_benchmark>;

        static constexpr auto plan = test::plan_equal_length_pair();
        static_assert((Path == path::unequal_lengths) == !plan.has_value());
        static_assert(Path == path::unequal_lengths
            || (plan->offset.m_value == offset
                && ((Path == path::multiple_bit_offset) != std::has_single_bit(offset))
                && ((Path == path::msb_offset)
                    == (offset == static_cast<bits>(bits{1} << (std::numeric_limits<bits>::digits - 1))))));
    };

    constexpr std::size_t sample_count = 4096;
    constexpr std::size_t profile_sample_count = 65536;

    template <typename T, path Path, bool Holdout = false>
    auto make_samples()
    {
        using ranges = intervals<T, Path, Holdout>;
        using bits = typename ranges::bits;
        std::mt19937_64 random_engine{Holdout ? 1u : 0u};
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
    auto make_profile_samples()
    {
        using ranges = intervals<T, Path>;
        constexpr bool first_is_lower = ranges::lower0 < ranges::lower1;
        constexpr T lower0 = first_is_lower ? ranges::lower0 : ranges::lower1;
        constexpr T upper0 = first_is_lower ? ranges::upper0 : ranges::upper1;
        constexpr T lower1 = first_is_lower ? ranges::lower1 : ranges::lower0;
        constexpr T upper1 = first_is_lower ? ranges::upper1 : ranges::upper0;
        constexpr std::array choices{
            jrmwng::twain::nextafter(lower0, std::numeric_limits<T>::lowest()),
            lower0,
            jrmwng::twain::nextafter(upper0, lower1),
            lower1,
            jrmwng::twain::nextafter(upper1, std::numeric_limits<T>::max())
        };
        static_assert(choices[0] < lower0 && choices[1] >= lower0 && choices[1] < upper0
            && choices[2] > upper0 && choices[2] < lower1
            && choices[3] >= lower1 && choices[3] < upper1 && choices[4] > upper1);

        std::mt19937_64 random_engine{0u};
        std::uniform_int_distribution<std::size_t> choice(0, choices.size() - 1);
        std::vector<T> samples(profile_sample_count);
        for (auto &value : samples)
            value = choices[choice(random_engine)];
        return samples;
    }

    template <typename T, path Path, bool Holdout = false>
    bool scalar_test(T value)
    {
        using ranges = intervals<T, Path, Holdout>;
        return (ranges::lower0 <= value && value <= ranges::upper0)
            || (ranges::lower1 <= value && value <= ranges::upper1);
    }

    template <typename T, path Path, typename Test, bool Holdout = false, bool Profile = false>
    void run_dual_interval(benchmark::State &state)
    {
        constexpr Test test;
        auto const samples = [] {
            if constexpr (Profile)
                return make_profile_samples<T, Path>();
            else
                return make_samples<T, Path, Holdout>();
        }();
        for (auto value : samples)
        {
            if (test.template operator()<unsigned>(value) != static_cast<unsigned>(scalar_test<T, Path, Holdout>(value)))
            {
                state.SkipWithError("dual interval result differs from scalar comparison");
                return;
            }
        }

        auto const *const values = samples.data();
        constexpr std::size_t count = Profile ? profile_sample_count : sample_count;
        std::size_t index = 0;
        for (auto _ : state)
        {
            // Keep the sampled load observable, including for floating-point inputs.
            benchmark::DoNotOptimize(index);
            auto value = values[index];
            auto result = test.template operator()<unsigned>(value);
            benchmark::DoNotOptimize(result);
            index = (index + 1) % count;
        }
    }

    template <typename T, path Path>
    void dual_interval(benchmark::State &state)
    {
        run_dual_interval<T, Path, typename intervals<T, Path>::test>(state);
    }

    template <typename T, path Path, method Method>
    void profile_candidate(benchmark::State &state)
    {
        run_dual_interval<T, Path, typename intervals<T, Path>::template forced_test<Method>, false, true>(state);
    }

#ifdef TWAIN_BENCHMARK_PROFILE_HEADER
    template <typename T, path Path, jrmwng::twain::benchmark R>
    consteval char const *selected_method()
    {
        constexpr auto plan = intervals<T, Path, true>::plan;
        if constexpr (plan && R.equal_length_wins_unequal_length())
        {
            if constexpr (std::has_single_bit(plan->offset.m_value) && R.single_bit_wins_multi_bits())
            {
                if constexpr ((plan->offset << 1) == typename intervals<T, Path, true>::test::Tuint{}
                    && R.msb_wins_single_bit())
                    return "msb";
                else
                    return "single_bit";
            }
            else
                return "multi_bits";
        }
        else if constexpr (R.bitwise_wins_logical())
            return "bitwise";
        else
            return "logical";
    }

    template <typename T, path Path, bool Profiled>
    void dispatch_comparison(benchmark::State &state)
    {
        using ranges = intervals<T, Path, true>;
        if constexpr (Profiled)
        {
            state.SetLabel(selected_method<T, Path, jrmwng::twain::default_benchmark<T>>());
            run_dual_interval<T, Path, typename ranges::test, true>(state);
        }
        else
        {
            state.SetLabel(selected_method<T, Path, baseline_benchmark>());
            run_dual_interval<T, Path, typename ranges::baseline_test, true>(state);
        }
    }
#endif

    template <typename T, path Path>
    void scalar_comparison(benchmark::State &state)
    {
        auto const samples = make_samples<T, Path>();
        std::size_t index = 0;
        for (auto _ : state)
        {
            benchmark::DoNotOptimize(index);
            auto value = samples[index];
            auto result = scalar_test<T, Path>(value);
            benchmark::DoNotOptimize(result);
            index = (index + 1) % sample_count;
        }
    }

    template <typename T, path Path, std::size_t N, std::size_t... Is>
    std::uint64_t scalar_results(
        std::array<std::array<T, sample_count>, N> const &samples,
        std::size_t index,
        std::index_sequence<Is...>)
    {
        return (std::uint64_t{}
            | ... | (static_cast<std::uint64_t>(scalar_test<T, Path>(samples[Is][index])) << Is));
    }

    template <typename T, path Path, std::size_t N, std::size_t... Is>
    std::uint64_t scalar_results(std::array<T, N> const &values, std::index_sequence<Is...>)
    {
        return (std::uint64_t{}
            | ... | (static_cast<std::uint64_t>(scalar_test<T, Path>(values[Is])) << Is));
    }

    template <typename T, path Path, std::size_t N, std::size_t... Is>
    std::uint64_t evaluate_locations(
        typename intervals<T, Path>::test const &test,
        std::array<std::array<T, sample_count>, N> const &samples,
        std::size_t index,
        std::index_sequence<Is...>)
    {
        return test.template operator()<std::uint64_t>(samples[Is][index]...);
    }

    template <typename T, path Path, std::size_t N>
    void separate_locations(benchmark::State &state)
    {
        using test = typename intervals<T, Path>::test;
        constexpr test interval_test;
        constexpr auto indices = std::make_index_sequence<N>{};
        auto const base = make_samples<T, Path>();
        std::array<std::array<T, sample_count>, N> samples{};
        for (std::size_t location = 0; location < N; ++location)
            for (std::size_t index = 0; index < sample_count; ++index)
                samples[location][index] = base[(index + location * (sample_count / N)) % sample_count];

        for (std::size_t index = 0; index < sample_count; ++index)
        {
            if (evaluate_locations<T, Path>(interval_test, samples, index, indices)
                != scalar_results<T, Path>(samples, index, indices))
            {
                state.SkipWithError("multi-location result differs from scalar comparisons");
                return;
            }
        }

        std::size_t index = 0;
        for (auto _ : state)
        {
            benchmark::DoNotOptimize(index);
            auto result = evaluate_locations<T, Path>(interval_test, samples, index, indices);
            benchmark::DoNotOptimize(result);
            index = (index + 1) % sample_count;
        }
        state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(N));
    }

    template <typename T, path Path, std::size_t N>
    void contiguous_values(benchmark::State &state)
    {
        using test = typename intervals<T, Path>::test;
        constexpr test interval_test;
        constexpr auto indices = std::make_index_sequence<N>{};
        auto const samples = make_samples<T, Path>();
        std::array<std::array<T, N>, sample_count / N> batches{};
        for (std::size_t batch = 0; batch < batches.size(); ++batch)
            for (std::size_t index = 0; index < N; ++index)
                batches[batch][index] = samples[batch * N + index];

        for (auto const &values : batches)
        {
            if (interval_test.template operator()<std::uint64_t>(values)
                != scalar_results<T, Path>(values, indices))
            {
                state.SkipWithError("contiguous multi-value result differs from scalar comparisons");
                return;
            }
        }

        std::size_t index = 0;
        for (auto _ : state)
        {
            benchmark::DoNotOptimize(index);
            auto result = interval_test.template operator()<std::uint64_t>(batches[index]);
            benchmark::DoNotOptimize(result);
            index = (index + 1) % batches.size();
        }
        state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(N));
    }

#ifndef TWAIN_PROFILE_GENERATION_ONLY
#define BENCHMARK_TYPE_PATH(T, NAME, P) \
    BENCHMARK_TEMPLATE(dual_interval, T, path::P)->Name("twain/batch/" NAME "/" #P "/single"); \
    BENCHMARK_TEMPLATE(scalar_comparison, T, path::P)->Name("twain/scalar/" NAME "/" #P "/single"); \
    BENCHMARK_TEMPLATE(separate_locations, T, path::P, 2)->Name("twain/batch/" NAME "/" #P "/locations/2"); \
    BENCHMARK_TEMPLATE(separate_locations, T, path::P, 3)->Name("twain/batch/" NAME "/" #P "/locations/3"); \
    BENCHMARK_TEMPLATE(separate_locations, T, path::P, 4)->Name("twain/batch/" NAME "/" #P "/locations/4"); \
    BENCHMARK_TEMPLATE(contiguous_values, T, path::P, 4)->Name("twain/batch/" NAME "/" #P "/contiguous/4"); \
    BENCHMARK_TEMPLATE(contiguous_values, T, path::P, 8)->Name("twain/batch/" NAME "/" #P "/contiguous/8"); \
    BENCHMARK_TEMPLATE(contiguous_values, T, path::P, 16)->Name("twain/batch/" NAME "/" #P "/contiguous/16"); \
    BENCHMARK_TEMPLATE(contiguous_values, T, path::P, 32)->Name("twain/batch/" NAME "/" #P "/contiguous/32")

    BENCHMARK_TYPE_PATH(std::int8_t, "int8", msb_offset);
    BENCHMARK_TYPE_PATH(std::int8_t, "int8", single_bit_offset);
    BENCHMARK_TYPE_PATH(std::int8_t, "int8", multiple_bit_offset);
    BENCHMARK_TYPE_PATH(std::int8_t, "int8", unequal_lengths);
    BENCHMARK_TYPE_PATH(std::uint8_t, "uint8", msb_offset);
    BENCHMARK_TYPE_PATH(std::uint8_t, "uint8", single_bit_offset);
    BENCHMARK_TYPE_PATH(std::uint8_t, "uint8", multiple_bit_offset);
    BENCHMARK_TYPE_PATH(std::uint8_t, "uint8", unequal_lengths);
    BENCHMARK_TYPE_PATH(std::int16_t, "int16", msb_offset);
    BENCHMARK_TYPE_PATH(std::int16_t, "int16", single_bit_offset);
    BENCHMARK_TYPE_PATH(std::int16_t, "int16", multiple_bit_offset);
    BENCHMARK_TYPE_PATH(std::int16_t, "int16", unequal_lengths);
    BENCHMARK_TYPE_PATH(std::uint16_t, "uint16", msb_offset);
    BENCHMARK_TYPE_PATH(std::uint16_t, "uint16", single_bit_offset);
    BENCHMARK_TYPE_PATH(std::uint16_t, "uint16", multiple_bit_offset);
    BENCHMARK_TYPE_PATH(std::uint16_t, "uint16", unequal_lengths);
    BENCHMARK_TYPE_PATH(std::int32_t, "int32", msb_offset);
    BENCHMARK_TYPE_PATH(std::int32_t, "int32", single_bit_offset);
    BENCHMARK_TYPE_PATH(std::int32_t, "int32", multiple_bit_offset);
    BENCHMARK_TYPE_PATH(std::int32_t, "int32", unequal_lengths);
    BENCHMARK_TYPE_PATH(std::uint32_t, "uint32", msb_offset);
    BENCHMARK_TYPE_PATH(std::uint32_t, "uint32", single_bit_offset);
    BENCHMARK_TYPE_PATH(std::uint32_t, "uint32", multiple_bit_offset);
    BENCHMARK_TYPE_PATH(std::uint32_t, "uint32", unequal_lengths);
    BENCHMARK_TYPE_PATH(std::int64_t, "int64", msb_offset);
    BENCHMARK_TYPE_PATH(std::int64_t, "int64", single_bit_offset);
    BENCHMARK_TYPE_PATH(std::int64_t, "int64", multiple_bit_offset);
    BENCHMARK_TYPE_PATH(std::int64_t, "int64", unequal_lengths);
    BENCHMARK_TYPE_PATH(std::uint64_t, "uint64", msb_offset);
    BENCHMARK_TYPE_PATH(std::uint64_t, "uint64", single_bit_offset);
    BENCHMARK_TYPE_PATH(std::uint64_t, "uint64", multiple_bit_offset);
    BENCHMARK_TYPE_PATH(std::uint64_t, "uint64", unequal_lengths);
    BENCHMARK_TYPE_PATH(float, "float", msb_offset);
    BENCHMARK_TYPE_PATH(float, "float", single_bit_offset);
    BENCHMARK_TYPE_PATH(float, "float", multiple_bit_offset);
    BENCHMARK_TYPE_PATH(float, "float", unequal_lengths);
    BENCHMARK_TYPE_PATH(double, "double", msb_offset);
    BENCHMARK_TYPE_PATH(double, "double", single_bit_offset);
    BENCHMARK_TYPE_PATH(double, "double", multiple_bit_offset);
    BENCHMARK_TYPE_PATH(double, "double", unequal_lengths);
#endif

#define PROFILE_TYPE(T, NAME) \
    BENCHMARK_TEMPLATE(profile_candidate, T, path::msb_offset, method::msb)->Name("twain/profile/" NAME "/msb"); \
    BENCHMARK_TEMPLATE(profile_candidate, T, path::single_bit_offset, method::single_bit)->Name("twain/profile/" NAME "/single_bit"); \
    BENCHMARK_TEMPLATE(profile_candidate, T, path::multiple_bit_offset, method::multi_bits)->Name("twain/profile/" NAME "/multi_bits"); \
    BENCHMARK_TEMPLATE(profile_candidate, T, path::unequal_lengths, method::bitwise)->Name("twain/profile/" NAME "/bitwise"); \
    BENCHMARK_TEMPLATE(profile_candidate, T, path::unequal_lengths, method::logical)->Name("twain/profile/" NAME "/logical")

    PROFILE_TYPE(std::int8_t, "int8");
    PROFILE_TYPE(std::uint8_t, "uint8");
    PROFILE_TYPE(std::int16_t, "int16");
    PROFILE_TYPE(std::uint16_t, "uint16");
    PROFILE_TYPE(std::int32_t, "int32");
    PROFILE_TYPE(std::uint32_t, "uint32");
    PROFILE_TYPE(std::int64_t, "int64");
    PROFILE_TYPE(std::uint64_t, "uint64");
    PROFILE_TYPE(float, "float");
    PROFILE_TYPE(double, "double");

#ifdef TWAIN_BENCHMARK_PROFILE_HEADER
#define DISPATCH_PATH(T, NAME, P) \
    BENCHMARK_TEMPLATE(dispatch_comparison, T, path::P, false)->Name("twain/dispatch/" NAME "/" #P "/baseline"); \
    BENCHMARK_TEMPLATE(dispatch_comparison, T, path::P, true)->Name("twain/dispatch/" NAME "/" #P "/profile")

#define DISPATCH_TYPE(T, NAME) \
    DISPATCH_PATH(T, NAME, msb_offset); \
    DISPATCH_PATH(T, NAME, single_bit_offset); \
    DISPATCH_PATH(T, NAME, multiple_bit_offset); \
    DISPATCH_PATH(T, NAME, unequal_lengths)

    DISPATCH_TYPE(std::int8_t, "int8");
    DISPATCH_TYPE(std::uint8_t, "uint8");
    DISPATCH_TYPE(std::int16_t, "int16");
    DISPATCH_TYPE(std::uint16_t, "uint16");
    DISPATCH_TYPE(std::int32_t, "int32");
    DISPATCH_TYPE(std::uint32_t, "uint32");
    DISPATCH_TYPE(std::int64_t, "int64");
    DISPATCH_TYPE(std::uint64_t, "uint64");
    DISPATCH_TYPE(float, "float");
    DISPATCH_TYPE(double, "double");

#undef DISPATCH_TYPE
#undef DISPATCH_PATH
#endif

#undef PROFILE_TYPE
#ifndef TWAIN_PROFILE_GENERATION_ONLY
#undef BENCHMARK_TYPE_PATH
#endif
}
