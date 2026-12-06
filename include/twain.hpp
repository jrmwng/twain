#pragma once

#if defined(TWAIN_PROFILE_HEADER) && !defined(TWAIN_BENCHMARK_RESULT)
#include TWAIN_PROFILE_HEADER
#endif

#include <algorithm>
#include <array>
#include <bit>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <type_traits>
#include <utility>

namespace jrmwng::twain
{
    /// Unsigned integer wrapper used for explicit arithmetic on value bit patterns.
    template <std::unsigned_integral T>
    struct strong_uint
    {
        /// The underlying unsigned integer type.
        using value_type = T;

        /// The stored value.
        T m_value;

        /// Compares the stored values for equality.
        constexpr bool operator== (strong_uint const &other) const noexcept = default;
        // MSVC fails to constant-evaluate the defaulted three-way comparison here.
        /// Compares the stored values in unsigned integer order.
        constexpr std::strong_ordering operator<=> (strong_uint const &other) const noexcept
        {
            return m_value <=> other.m_value;
        }

        /// Returns the bitwise complement of the stored value.
        constexpr strong_uint operator~ () const noexcept
        {
            return {static_cast<T>(~m_value)};
        }
        /// Returns the sum, converted back to the underlying type.
        constexpr strong_uint operator+ (strong_uint const other) const noexcept
        {
            return {static_cast<T>(m_value + other.m_value)};
        }
        /// Returns the difference, converted back to the underlying type.
        constexpr strong_uint operator- (strong_uint const other) const noexcept
        {
            return {static_cast<T>(m_value - other.m_value)};
        }
        /// Returns the product, converted back to the underlying type.
        constexpr strong_uint operator* (strong_uint const other) const noexcept
        {
            return {static_cast<T>(m_value * other.m_value)};
        }
        /// Returns the quotient of the stored values.
        constexpr strong_uint operator/ (strong_uint const other) const noexcept
        {
            return {static_cast<T>(m_value / other.m_value)};
        }
        /// Returns the bitwise AND of the stored values.
        constexpr strong_uint operator& (strong_uint const other) const noexcept
        {
            return {static_cast<T>(m_value & other.m_value)};
        }
        /// Returns the bitwise OR of the stored values.
        constexpr strong_uint operator| (strong_uint const other) const noexcept
        {
            return {static_cast<T>(m_value | other.m_value)};
        }
        /// Returns the bitwise XOR of the stored values.
        constexpr strong_uint operator^ (strong_uint const other) const noexcept
        {
            return {static_cast<T>(m_value ^ other.m_value)};
        }
        /// Shifts the stored value left by count bits.
        constexpr strong_uint operator<< (int const count) const noexcept
        {
            return {static_cast<T>(m_value << count)};
        }
        /// Shifts the stored value right by count bits.
        constexpr strong_uint operator>> (int const count) const noexcept
        {
            return {static_cast<T>(m_value >> count)};
        }

        /// Increments the stored value and returns this wrapper.
        constexpr strong_uint & operator++ () noexcept
        {
            ++m_value;
            return *this;
        }
        /// Decrements the stored value and returns this wrapper.
        constexpr strong_uint & operator-- () noexcept
        {
            --m_value;
            return *this;
        }
    };

    /// Bit-casts a supported 1-, 2-, 4-, or 8-byte value to an unsigned wrapper of the same size.
    template <typename T>
    constexpr auto make_strong_uint(T value)
    {
        if constexpr (sizeof(T) == 1)
        {
            return strong_uint<std::uint8_t>{std::bit_cast<std::uint8_t>(value)};
        }
        if constexpr (sizeof(T) == 2)
        {
            return strong_uint<std::uint16_t>{std::bit_cast<std::uint16_t>(value)};
        }
        if constexpr (sizeof(T) == 4)
        {
            return strong_uint<std::uint32_t>{std::bit_cast<std::uint32_t>(value)};
        }
        if constexpr (sizeof(T) == 8)
        {
            return strong_uint<std::uint64_t>{std::bit_cast<std::uint64_t>(value)};
        }
    }

    /// Exposes the number of value bits in an integer type.
    template <typename T>
    struct uint_limits
    {
        /// Number of non-sign bits reported by `std::numeric_limits`.
        constexpr static inline int digits = std::numeric_limits<T>::digits;
    };
    
    /// Describes the unsigned bit-pattern base, offset, and span for equal-length intervals.
    template <typename Tuint>
    struct equal_length_pair
    {
        /// Lower of the two interval bases in unsigned bit-pattern order.
        Tuint base;
        /// Distance between the two bases in unsigned bit-pattern order.
        Tuint offset;
        /// Shared distance between each interval's endpoints.
        Tuint threshold;
    };

    /// Relative costs used to choose an interval-checking implementation at compile time.
    struct benchmark
    {
        /// Cost assigned to the most-significant-bit offset strategy.
        float msb_duration;
        /// Cost assigned to the single-bit offset strategy.
        float single_bit_duration;
        /// Cost assigned to the multiple-bit offset strategy.
        float multi_bits_duration;
        /// Cost assigned to the bitwise fallback.
        float bitwise_duration;
        /// Cost assigned to the logical fallback.
        float logical_duration;

        /// Returns whether the MSB-offset strategy is cheaper than the single-bit strategy.
        constexpr bool msb_wins_single_bit() const noexcept
        {
            return msb_duration < single_bit_duration;
        }
        /// Returns whether either single-offset strategy is cheaper than the multi-bit strategy.
        constexpr bool single_bit_wins_multi_bits() const noexcept
        {
            return std::min(msb_duration, single_bit_duration) < multi_bits_duration;
        }
        /// Returns whether an equal-length strategy is cheaper than either fallback.
        constexpr bool equal_length_wins_unequal_length() const noexcept
        {
            return std::min({msb_duration, single_bit_duration, multi_bits_duration}) < std::min({bitwise_duration, logical_duration});
        }
        /// Returns whether the bitwise fallback is cheaper than the logical fallback.
        constexpr bool bitwise_wins_logical() const noexcept
        {
            return bitwise_duration < logical_duration;
        }
    };

#define TWAIN_HEADER_INCLUDED

    /// Default strategy costs, optionally populated from the generated profile header.
    template <typename T>
    inline constexpr benchmark default_benchmark
#ifdef TWAIN_BENCHMARK_RESULT
    {
        benchmark_result<T>.msb_duration,
        benchmark_result<T>.single_bit_duration,
        benchmark_result<T>.multi_bits_duration,
        benchmark_result<T>.bitwise_duration,
        benchmark_result<T>.logical_duration
    };
#else
    {0.f, 1.f, 2.f, 3.f, 4.f};
#endif

    /// Tests values against two disjoint inclusive intervals and packs matches into a bit mask.
    ///
    /// Each interval must have ordered bounds, and the intervals must not overlap. The
    /// benchmark argument selects a compile-time strategy; conversion of a call result
    /// requires an integer destination with at least one value bit per input.
    template <typename T, T L0, T U0, T L1, T U1, benchmark R = default_benchmark<T>>
        requires((L0 <= U0) && (L1 <= U1) && ((U0 < L1) || (U1 < L0)))
    struct between
    {
        using Tuint = std::remove_cvref_t<decltype(make_strong_uint(T{}))>;

        /// Plans the equal-length strategy when both intervals have the same bit-pattern span.
        ///
        /// Returns an error if the spans differ; otherwise the result describes the shared
        /// span and the distance between interval bases in unsigned bit-pattern order.
        consteval static std::expected<equal_length_pair<Tuint>, char const *> plan_equal_length_pair() noexcept
        {
            Tuint uL0 = std::bit_cast<Tuint>(L0);
            Tuint uU0 = std::bit_cast<Tuint>(U0);
            Tuint uL1 = std::bit_cast<Tuint>(L1);
            Tuint uU1 = std::bit_cast<Tuint>(U1);

            Tuint uLL0 = std::min(uL0, uU0);
            Tuint uUU0 = std::max(uL0, uU0);
            Tuint uRR0 = uUU0 - uLL0;
            Tuint uLL1 = std::min(uL1, uU1);
            Tuint uUU1 = std::max(uL1, uU1);
            Tuint uRR1 = uUU1 - uLL1;

            if (uRR0 != uRR1)
            {
                return std::unexpected("uRR0 and uRR1 are different");
            }

            return equal_length_pair
            {
                std::min(uLL0, uLL1),
                std::max(uLL0, uLL1) - std::min(uLL0, uLL1),
                uRR0
            };
        }

        template <typename Tindex_sequence>
        struct eval_t;
        template <std::size_t... Is>
            requires((sizeof...(Is) > 0u))
        struct eval_t<std::index_sequence<Is...>>
        {
            /// A copy of the input values, retained until conversion to an integer mask.
            std::array<T, sizeof...(Is)> values;

            template <typename Tuintmax>
                requires((Is < uint_limits<Tuintmax>::digits) && ...)
            /// Converts the deferred result to a mask, setting bit `i` for each matching input.
            constexpr operator Tuintmax () const noexcept
            {
                if constexpr (constexpr auto PLAN = plan_equal_length_pair(); PLAN && R.equal_length_wins_unequal_length())
                {
                    // same length
                    if constexpr (std::has_single_bit(PLAN->offset.m_value) && R.single_bit_wins_multi_bits())
                    {
                        if constexpr ((PLAN->offset << 1) == Tuint{} && R.msb_wins_single_bit())
                        {
                            // offset by MSB
                            return (Tuintmax(Tuintmax((std::bit_cast<Tuint>(values[Is]) << 1) - (PLAN->base << 1) <= (PLAN->threshold << 1)) << Is) | ...);
                        }
                        else
                        {
                            // offset by single bit
                            return (Tuintmax(Tuintmax(((std::bit_cast<Tuint>(values[Is]) - PLAN->base) & ~PLAN->offset) <= PLAN->threshold) << Is) | ...);
                        }
                    }
                    else
                    {
                        // offset by multiple bits
                        return (Tuintmax(Tuintmax(std::min(std::bit_cast<Tuint>(values[Is]) - PLAN->base, std::bit_cast<Tuint>(values[Is]) - (PLAN->base + PLAN->offset)) <= PLAN->threshold) << Is) | ...);
                    }
                }
                else if constexpr (R.bitwise_wins_logical())
                {
                    return (Tuintmax(Tuintmax((L0 <= values[Is] & values[Is] <= U0) | (L1 <= values[Is] & values[Is] <= U1)) << Is) | ...);
                }
                else
                {
                    return (Tuintmax(Tuintmax((L0 <= values[Is] && values[Is] <= U0) || (L1 <= values[Is] && values[Is] <= U1)) << Is) | ...);
                }
            }
        };

        template <typename... Targs>
            requires((std::same_as<T, Targs> && ...))
        /// Defers testing one or more values until the result is converted to an integer mask.
        constexpr auto operator() (Targs ... args) const noexcept
        {
            return eval_t<std::index_sequence_for<Targs...>>{ {args...} };
        }


        template <std::size_t N>
        /// Defers testing an array's values, preserving their order in the resulting mask.
        constexpr auto operator() (std::array<T, N> const &args) const noexcept
        {
            return eval_t<std::make_index_sequence<N>>{args};
        }
    };

    /// Returns the adjacent value toward `to` for integral or finite floating-point values.
    template <typename T>
        requires (std::integral<T> || std::floating_point<T>)
    consteval T nextafter (T from, T to) noexcept
    {
        if (from == to) return to;                 // also folds -0.0 == +0.0

        using S = decltype(make_strong_uint(from));
        using U = typename S::value_type;

        const S sign{static_cast<U>(U{1} << (uint_limits<U>::digits - 1))};
        S u = make_strong_uint(from);

        if constexpr (std::floating_point<T>)
        {
            if (from == T(0))                      // +-0.0 : bit neighbours are NaN / -denorm
                return std::bit_cast<T>(to > T(0) ? S{1} : (sign | S{1}));

            bool const neg = (u & sign) != S{};
            if (from < to) { if (neg) --u; else ++u; }   // toward +inf
            else           { if (neg) ++u; else --u; }   // toward -inf
        }
        else
        {
            if (from < to) ++u; else --u;          // two's complement is monotone
        }
        return std::bit_cast<T>(u);                // explicit, not via operator Tcast()
    }

    /// Tests the half-open ranges [L0, U0) and [L1, U1), with endpoints normalized.
    template <typename T, T L0, T U0, T L1, T U1, benchmark R = default_benchmark<T>>
        requires((L0 != U0) && (L1 != U1))
    using between_range = between
    <
        T,
        std::min<T>(L0, nextafter(U0, L0)), std::max<T>(L0, nextafter(U0, L0)),
        std::min<T>(L1, nextafter(U1, L1)), std::max<T>(L1, nextafter(U1, L1)),
        R
    >;

    /// Tests the exclusive ranges (L0, U0) and (L1, U1), with endpoints normalized.
    template <typename T, T L0, T U0, T L1, T U1, benchmark R = default_benchmark<T>>
        requires((L0 != U0) && (L1 != U1))
    using between_exclusive = between
    <
        T,
        std::min<T>(nextafter(L0, U0), nextafter(U0, L0)), std::max<T>(nextafter(L0, U0), nextafter(U0, L0)),
        std::min<T>(nextafter(L1, U1), nextafter(U1, L1)), std::max<T>(nextafter(L1, U1), nextafter(U1, L1)),
        R
    >;

    /// Tests the inclusive ranges [L0, U0] and [L1, U1], with endpoints normalized.
    template <typename T, T L0, T U0, T L1, T U1, benchmark R = default_benchmark<T>>
    using between_inclusive = between
    <
        T,
        std::min<T>(L0, U0), std::max<T>(L0, U0),
        std::min<T>(L1, U1), std::max<T>(L1, U1),
        R
    >;

}