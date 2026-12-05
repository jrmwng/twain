cmake_minimum_required(VERSION 3.25)
project(twain LANGUAGES CXX)

add_library(twain INTERFACE)
add_library(twain::twain ALIAS twain)
target_include_directories(twain INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(twain INTERFACE cxx_std_23)

include(CTest)
option(TWAIN_BUILD_TESTS "Build Twain tests" ${PROJECT_IS_TOP_LEVEL})
option(TWAIN_BUILD_BENCHMARKS "Build Google Benchmark executables" ${PROJECT_IS_TOP_LEVEL})
option(TWAIN_AUTO_PROFILE "Generate and use a Release profile during configuration" ON)
set(TWAIN_BENCHMARK_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/twain_profile.hpp" CACHE FILEPATH "Generated Twain profile header (set to OFF to disable)")
if("${TWAIN_BENCHMARK_PROFILE}" STREQUAL "")
    set(TWAIN_BENCHMARK_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/twain_profile.hpp")
endif()

set(twain_auto_profile_active OFF)
if(TWAIN_AUTO_PROFILE)
    if(CMAKE_CONFIGURATION_TYPES)
        set(twain_configurations ${CMAKE_CONFIGURATION_TYPES})
    else()
        set(twain_configurations "${CMAKE_BUILD_TYPE}")
    endif()
    foreach(configuration IN LISTS twain_configurations)
        string(TOUPPER "${configuration}" configuration_upper)
        if(configuration_upper STREQUAL "RELEASE")
            set(twain_auto_profile_active ON)
        endif()
    endforeach()
endif()

if(twain_auto_profile_active AND CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Automatic Twain profiling cannot run while cross-compiling. Set TWAIN_AUTO_PROFILE=OFF to use the unprofiled defaults.")
endif()
if(TWAIN_BUILD_BENCHMARKS OR twain_auto_profile_active)
    find_package(benchmark CONFIG REQUIRED)
endif()

if(twain_auto_profile_active)
    if(NOT TWAIN_BENCHMARK_PROFILE)
        message(FATAL_ERROR "TWAIN_AUTO_PROFILE requires a TWAIN_BENCHMARK_PROFILE header path.")
    endif()
    get_filename_component(profile_path "${TWAIN_BENCHMARK_PROFILE}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/TwainProfile.cmake")
    twain_generate_profile("${profile_path}")
    target_compile_definitions(twain INTERFACE "$<$<CONFIG:Release>:TWAIN_PROFILE_HEADER=\"${profile_path}\">")
elseif(TWAIN_AUTO_PROFILE)
    message(STATUS "Twain automatic profiling is active only for Release configurations")
endif()

if(BUILD_TESTING AND TWAIN_BUILD_TESTS)
    find_package(GTest CONFIG REQUIRED)
    add_executable(twain_tests "tests\\twain_tests.cpp")
    target_link_libraries(twain_tests PRIVATE twain::twain GTest::gtest_main)
    if(TWAIN_AUTO_PROFILE)
        target_compile_definitions(twain_tests PRIVATE "$<$<CONFIG:Release>:TWAIN_TEST_EXPECT_PROFILE>")
    endif()
    include(GoogleTest)
    gtest_discover_tests(twain_tests)
endif()

if(TWAIN_BUILD_BENCHMARKS)
    add_executable(twain_benchmarks "benchmarks\\twain_benchmarks.cpp")
    target_link_libraries(twain_benchmarks PRIVATE twain::twain benchmark::benchmark_main)
    add_executable(twain_profile_benchmarks EXCLUDE_FROM_ALL "benchmarks\\twain_benchmarks.cpp")
    target_include_directories(twain_profile_benchmarks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_compile_features(twain_profile_benchmarks PRIVATE cxx_std_23)
    target_compile_definitions(twain_profile_benchmarks PRIVATE TWAIN_PROFILE_GENERATION_ONLY)
    target_link_libraries(twain_profile_benchmarks PRIVATE benchmark::benchmark_main)
    if(TWAIN_BENCHMARK_PROFILE)
        get_filename_component(profile_path "${TWAIN_BENCHMARK_PROFILE}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
        file(GLOB profile_matches CONFIGURE_DEPENDS "${profile_path}")
        if(NOT profile_matches OR IS_DIRECTORY "${profile_path}")
            message(WARNING "TWAIN_BENCHMARK_PROFILE does not exist; building without the profile: ${profile_path}")
        else()
            get_filename_component(profile_dir "${profile_path}" DIRECTORY)
            get_filename_component(profile_name "${profile_path}" NAME)
            target_include_directories(twain_benchmarks PRIVATE "${profile_dir}")
            if(twain_auto_profile_active)
                target_compile_definitions(twain_benchmarks PRIVATE "$<$<CONFIG:Release>:TWAIN_BENCHMARK_PROFILE_HEADER=\"${profile_name}\">")
            else()
                target_compile_definitions(twain_benchmarks PRIVATE "TWAIN_BENCHMARK_PROFILE_HEADER=\"${profile_name}\"")
            endif()
        endif()
    endif()

    set(profile_error "")
    if(NOT TWAIN_BENCHMARK_PROFILE)
        set(profile_error "Set TWAIN_BENCHMARK_PROFILE to a header path before generating a profile.")
    else()
        find_package(Python3 COMPONENTS Interpreter QUIET)
        if(NOT Python3_Interpreter_FOUND)
            set(profile_error "Python 3 is required to generate a profile; install it and reconfigure CMake.")
        endif()
    endif()

    if(profile_error)
        add_custom_target(twain_profile
            COMMAND "${CMAKE_COMMAND}" -E echo "${profile_error}"
            COMMAND "${CMAKE_COMMAND}" -E false
            VERBATIM)
    else()
        add_custom_target(twain_profile
            COMMAND "$<TARGET_FILE:twain_profile_benchmarks>"
                "--benchmark_filter=^twain/profile/"
                --benchmark_repetitions=5
                --benchmark_report_aggregates_only=true
                --benchmark_min_time=0.1s
                --benchmark_out_format=json
                "--benchmark_out=${CMAKE_BINARY_DIR}/twain-profile.json"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/generate_profile.py"
                "${CMAKE_BINARY_DIR}/twain-profile.json" "${profile_path}"
            DEPENDS twain_profile_benchmarks
            VERBATIM)
    endif()
endif()
