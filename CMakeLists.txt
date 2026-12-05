cmake_minimum_required(VERSION 3.25)
project(twain LANGUAGES CXX)

add_library(twain INTERFACE)
add_library(twain::twain ALIAS twain)
target_include_directories(twain INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(twain INTERFACE cxx_std_23)

include(CTest)
option(TWAIN_BUILD_BENCHMARKS "Build Google Benchmark executables" ON)

if(BUILD_TESTING)
    find_package(GTest CONFIG REQUIRED)
    add_executable(twain_tests "tests\\twain_tests.cpp")
    target_link_libraries(twain_tests PRIVATE twain::twain GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(twain_tests)
endif()

if(TWAIN_BUILD_BENCHMARKS)
    find_package(benchmark CONFIG REQUIRED)
    add_executable(twain_benchmarks "benchmarks\\twain_benchmarks.cpp")
    target_link_libraries(twain_benchmarks PRIVATE twain::twain benchmark::benchmark_main)
endif()
