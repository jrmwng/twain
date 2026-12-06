# Twain

Twain is a header-only C++23 library that tests values against two disjoint,
compile-time intervals. It packs the results for multiple inputs into a bit
mask. CMake provides the `twain::twain` interface target.

## Example

```cpp
#include <twain.hpp>

#include <array>
#include <cstdint>
#include <numeric>

constexpr auto values = [] {
    std::array<int, 64> result{};
    std::iota(result.begin(), result.end(), 0);
    return result;
}();

constexpr jrmwng::twain::between_inclusive<int, 3, 5, 60, 63> inclusive;
constexpr jrmwng::twain::between_range    <int, 3, 5, 60, 63> half_open;
constexpr jrmwng::twain::between_exclusive<int, 3, 5, 60, 63> exclusive;

constexpr std::uint64_t inclusive_mask = inclusive(values);
constexpr std::uint64_t half_open_mask = half_open(values);
constexpr std::uint64_t exclusive_mask = exclusive(values);
static_assert(inclusive_mask == UINT64_C(0xf000000000000038));
static_assert(half_open_mask == UINT64_C(0x7000000000000018));
static_assert(exclusive_mask == UINT64_C(0x6000000000000010));
```

Bit `i` of the result is set when the corresponding input is in either
inclusive interval. Calls return a deferred result containing the inputs;
convert it to an integer mask with enough value bits for every input.
Using `auto` retains the deferred result rather than producing a mask.
`between_range` and `between_exclusive` provide half-open and exclusive
interval variants.

## Implementations

The interval bounds and selected strategy are resolved at compile time. Equal
lengths below refer to the distance between interval endpoints in their
unsigned bit representations.

| Case | Strategy | Core operations per value* |
| --- | --- | --- |
| Equal lengths, offset is the most-significant bit | MSB offset | 1 shift, 1 subtract, 1 comparison |
| Equal lengths, offset is another single bit | Single-bit offset | 1 subtract, 1 bitwise AND, 1 comparison |
| Equal lengths, offset has multiple bits | Multi-bit offset | 2 subtracts, 1 minimum, 1 comparison |
| Otherwise | Bitwise fallback | 4 comparisons, 2 ANDs, 1 OR |
| Otherwise | Logical fallback | 2–4 comparisons with short-circuit logic |

*These are source-level operation counts, excluding the common work to pack
results into the output mask. They are not exact machine-instruction counts:
constant folding and instruction selection vary by compiler and target.
Inspect optimized assembly and benchmark on the target machine for actual
instruction counts and performance.

The `benchmark` template argument chooses among applicable strategies. By
default, fixed relative costs prefer the specialized equal-length paths and
the bitwise fallback. In Release builds, CMake can measure representative
workloads and generate a profile to guide this choice; the profile is a
compile-time heuristic, not a guarantee of application performance.

## Build, test, and benchmark

The default top-level build enables tests, benchmarks, and Release profiling.
Install Google Test and Google Benchmark for the selected compiler and runtime;
Python 3 is also needed for automatic profiling. Then configure and build:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

If packages are installed outside the default search paths, set
`CMAKE_PREFIX_PATH` when configuring. To skip automatic profiling, configure
with `-DTWAIN_AUTO_PROFILE=OFF`. Tests and benchmarks can be disabled with
`-DTWAIN_BUILD_TESTS=OFF` and `-DTWAIN_BUILD_BENCHMARKS=OFF`, respectively.

The benchmark executable compares the specialized paths with scalar
comparisons, and measures calls with separate or contiguous inputs. Run it
with `--benchmark_repetitions=5` for repeated measurements. To compare profile
dispatch with the default:

```sh
twain_benchmarks --benchmark_filter='^twain/dispatch/' \
  --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```

Link the CMake target to use Twain in another project:

```cmake
add_subdirectory(path/to/twain)
target_link_libraries(my_target PRIVATE twain::twain)
```

Without that target or a generated profile header, including `<twain.hpp>`
uses the default strategy costs.

## License

Licensed under the [PolyForm Noncommercial License 1.0.0](LICENSE).
Commercial use is not permitted under these terms.
