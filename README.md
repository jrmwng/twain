# Twain

A header-only C++23 dual-interval test. CMake exposes the `twain::twain`
interface target.

## Build and test

Google Test and Google Benchmark must be installed for the selected compiler
and runtime. Automatic Release profiling also requires Python 3. Point CMake
at the package installation prefixes with `CMAKE_PREFIX_PATH` or set `GTest_DIR`
and `benchmark_DIR` to their package directories.

For the installed MSVC-compatible Release libraries, from PowerShell:

```powershell
cmake -S . -B build\msvc -G "Visual Studio 18 2026" -A x64 -DCMAKE_PREFIX_PATH="F:\libs\googletest\1.18.0;F:\libs\benchmark\1.9.5"
cmake --build build\msvc --config Release
ctest --test-dir build\msvc -C Release --output-on-failure
.\build\msvc\Release\twain_benchmarks.exe
```

For Clang 23 targeting MSVC, run from a Visual Studio x64 developer prompt
with Ninja available, using the same MSVC-compatible Release libraries:

If configuring from VS Code, close all VS Code instances and launch `code .`
from an **x64 Native Tools Command Prompt for VS 2026** in the project
directory. Check that `VSCMD_ARG_TGT_ARCH` is `x64` in the inherited
environment. An x86 developer environment can cause an undefined
`mainCRTStartup` error when Clang targets x64.

```powershell
cmake -S . -B build\clang -G Ninja -DCMAKE_CXX_COMPILER=F:\LLVM\bin\clang++.exe -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="F:\libs\googletest\1.18.0;F:\libs\benchmark\1.9.5"
cmake --build build\clang
ctest --test-dir build\clang --output-on-failure
.\build\clang\twain_benchmarks.exe
```

For GCC 16 (for example MSYS2 UCRT64), use Ninja in a UCRT64 environment and
provide packages built with the same GCC toolchain. The `.lib` files above use
the MSVC ABI and cannot be linked with MinGW GCC:

```powershell
cmake -S . -B build\gcc -G Ninja -DCMAKE_CXX_COMPILER=F:\msys64\ucrt64\bin\g++.exe -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="<gcc-gtest-prefix>;<gcc-benchmark-prefix>"
cmake --build build\gcc
ctest --test-dir build\gcc --output-on-failure
.\build\gcc\twain_benchmarks.exe
```

For example, the locally available sources can be built with UCRT64 GCC in a
PowerShell session with `F:\msys64\ucrt64\bin` on `PATH`:

```powershell
$prefix = Join-Path (Get-Location) 'build\gcc-deps'
cmake -S C:\GitHub\googletest-1.18.0 -B build\gcc-gtest -G Ninja -DCMAKE_CXX_COMPILER=F:\msys64\ucrt64\bin\g++.exe -DCMAKE_BUILD_TYPE=Release "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build build\gcc-gtest
cmake --install build\gcc-gtest
cmake -S C:\GitHub\benchmark-1.9.5 -B build\gcc-benchmark -G Ninja -DCMAKE_CXX_COMPILER=F:\msys64\ucrt64\bin\g++.exe -DCMAKE_BUILD_TYPE=Release -DBENCHMARK_ENABLE_TESTING=OFF "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build build\gcc-benchmark
cmake --install build\gcc-benchmark
```

Use `$prefix` as `CMAKE_PREFIX_PATH` in the GCC configure command above.

Use `-DBUILD_TESTING=OFF` or `-DTWAIN_BUILD_TESTS=OFF` to skip Google Test.
Use `-DTWAIN_BUILD_BENCHMARKS=OFF` to skip the benchmark executables;
automatic Release profiling still requires Google Benchmark. Disable it with
`-DTWAIN_AUTO_PROFILE=OFF` to build without that dependency. Benchmark timings
should be collected from Release builds; additional options are available
via `twain_benchmarks --help`.

The non-profile benchmarks compare each dual-interval path (MSB offset, single-bit offset,
multiple-bit offset, and unequal-length fallback) with scalar comparisons for
signed and unsigned 8-, 16-, 32-, and 64-bit integers, `float`, and `double`.
They also measure `between::operator()` with one value, 2/3/4 values loaded from
separate arrays, and 4/8/16/32 values loaded from contiguous arrays. These
benchmarks are named `twain/batch/<type>/<path>/<layout>/<count>`; batched cases
report both time per call and processed values per second.
Each pair uses identical, reproducibly sampled inputs, including boundary
neighbors, interval interiors, and random bit patterns; floating-point inputs
also include signed zero, infinities, and NaN. Floating-point interval bounds
are chosen by their representations to exercise the same paths as integers.
Sampling and result verification happen outside the timed loop. Use, for
example, `twain_benchmarks --benchmark_repetitions=5` to collect repeated
measurements; inspect optimized assembly when comparing instruction counts.

## Automatic benchmark profile

When configuring a Release build, CMake builds and runs a separate, unprofiled
benchmark executable and generates a profile header. Linking `twain::twain`
automatically applies the profile to every translation unit using that target:

```cmake
add_subdirectory(path/to/twain)
target_link_libraries(my_target PRIVATE twain::twain)
```

For single-configuration generators, set `CMAKE_BUILD_TYPE=Release`. For
multi-configuration generators, the profile applies only to Release; other
configurations use the unprofiled defaults. Twain's tests and benchmark
executables are disabled by default when included as a subdirectory; enable
them with `TWAIN_BUILD_TESTS` and `TWAIN_BUILD_BENCHMARKS` if desired.

Automatic profiling requires Python 3 and an installed Google Benchmark
package compatible with the selected compiler and runtime. It executes on the
machine running CMake, collects five repetitions, and uses median wall-clock
times. Configuration fails if profiling cannot run, including when
cross-compiling. Set `TWAIN_AUTO_PROFILE=OFF` to use the unprofiled defaults
instead. Including `<twain.hpp>` without the CMake target also uses those
defaults: equal-length intervals use the specialized paths and unequal-length
intervals use the bitwise fallback.

The generated header defaults to `twain_profile.hpp` in Twain's build
directory. Set `TWAIN_BENCHMARK_PROFILE` to another header path if needed;
its parent directory must exist. CMake reuses the profile on subsequent
configurations and regenerates it when tracked build inputs change. When
changing the target CPU or workload, delete `CMakeFiles/twain-profile.stamp`
in Twain's build directory and reconfigure to regenerate it.

Profiling uses the Release toolchain and global CMake flags available at
configuration time. It cannot inherit flags added later to individual
application targets. Run CMake on the target machine with representative
compiler flags and workload; never reuse a profile measured on a different
build host without validating it.

For applications not linking the CMake target, the generated header can be
added to the include path and included **before** Twain:

```cpp
#include "twain_profile.hpp"
#include <twain.hpp>
```

Use the same profile and include order in every translation unit, including
precompiled headers. Types not represented by the profile retain the defaults.

Each named duration measures its branch using one representative interval
shape and scalar inputs. The five durations are a heuristic: interval bounds,
input distributions, argument count, and compiler inlining can change the
relative performance, and the current dispatch can select a branch that is
not the fastest for a particular interval. Measure the actual application
before relying on a profile.

Workload includes the frequency and order of inputs matching each interval,
as well as interval bounds and argument count. These affect, for example,
whether the logical branch can skip the second interval and how well branches
are predicted. A compile-time profile cannot automatically adapt when runtime
inputs change. Profile candidates use the same reproducible sequence of 65,536
samples, uniformly selecting one representative value from each of five
regions: below both intervals, inside the lower interval, between intervals,
inside the upper interval, and above both intervals. The sequence repeats in
the timed loop; it does not guarantee a particular branch-misprediction rate.
For different known workloads, measure representative inputs and pass the
appropriate `benchmark` as the `R` template argument.

### Compare profile dispatch with the default

When benchmark executables are enabled, run the paired dispatch benchmarks
after configuring and building a Release build, for example:

```powershell
cmake --build build\gcc
.\build\gcc\twain_benchmarks.exe '--benchmark_filter=^twain/dispatch/' --benchmark_repetitions=5 --benchmark_report_aggregates_only=true --benchmark_enable_random_interleaving=true --benchmark_min_time=0.1s
```

Each `baseline`/`profile` pair uses identical inputs and interval bounds.
These holdout bounds and the sampling seed differ from profile generation.
The output label identifies the selected branch. The baseline uses the same
fixed costs as `twain.hpp` without a profile. These are scalar microbenchmarks,
not a guarantee of application performance; repeat measurements on a quiet target machine.
To disable profile comparisons as well as automatic profiling, configure with
`-DTWAIN_AUTO_PROFILE=OFF -DTWAIN_BENCHMARK_PROFILE=OFF`.
