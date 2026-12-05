# Twain

A header-only C++23 dual-interval test. CMake exposes the `twain::twain`
interface target.

## Build and test

Google Test and Google Benchmark must be installed for the selected compiler
and runtime. Point CMake at their installation prefixes with `CMAKE_PREFIX_PATH`
or set `GTest_DIR` and `benchmark_DIR` to their package directories.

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

Use `-DBUILD_TESTING=OFF` to skip Google Test or
`-DTWAIN_BUILD_BENCHMARKS=OFF` to skip Google Benchmark. Benchmark timings
should be collected from Release builds; additional options are available via
`twain_benchmarks --help`.

The benchmarks compare each dual-interval path (MSB offset, single-bit offset,
multiple-bit offset, and unequal-length fallback) with scalar comparisons for
signed and unsigned 8-, 16-, 32-, and 64-bit integers, `float`, and `double`.
Each pair uses identical, reproducibly sampled inputs, including boundary
neighbors, interval interiors, and random bit patterns; floating-point inputs
also include signed zero, infinities, and NaN. Floating-point interval bounds
are chosen by their representations to exercise the same paths as integers.
Sampling and result verification happen outside the timed loop. Use, for
example, `twain_benchmarks --benchmark_repetitions=5` to collect repeated
measurements; inspect optimized assembly when comparing instruction counts.
