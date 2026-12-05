function(twain_generate_profile profile_path)
    get_filename_component(profile_dir "${profile_path}" DIRECTORY)
    if(NOT IS_DIRECTORY "${profile_dir}")
        message(FATAL_ERROR "The Twain profile directory does not exist: ${profile_dir}")
    endif()

    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    foreach(target benchmark::benchmark benchmark::benchmark_main)
        get_target_property(is_imported "${target}" IMPORTED)
        if(NOT is_imported)
            message(FATAL_ERROR "Automatic Twain profiling requires an installed Google Benchmark package. Set TWAIN_AUTO_PROFILE=OFF to use the unprofiled defaults.")
        endif()
    endforeach()

    set(inputs
        "${CMAKE_CURRENT_FUNCTION_LIST_FILE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/twain_benchmarks.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/generate_profile.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/twain.hpp")
    set(fingerprint_data "${profile_path}")
    foreach(variable
            CMAKE_GENERATOR CMAKE_GENERATOR_PLATFORM CMAKE_GENERATOR_TOOLSET
            CMAKE_CXX_COMPILER CMAKE_CXX_COMPILER_ID CMAKE_CXX_COMPILER_VERSION CMAKE_LINKER
            CMAKE_CXX_COMPILER_TARGET CMAKE_CXX_COMPILER_EXTERNAL_TOOLCHAIN
            CMAKE_CXX_FLAGS CMAKE_CXX_FLAGS_RELEASE
            CMAKE_EXE_LINKER_FLAGS CMAKE_EXE_LINKER_FLAGS_RELEASE
            CMAKE_MSVC_RUNTIME_LIBRARY CMAKE_POSITION_INDEPENDENT_CODE
            CMAKE_INTERPROCEDURAL_OPTIMIZATION CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE
            CMAKE_SYSROOT CMAKE_SYSROOT_COMPILE CMAKE_SYSROOT_LINK
            CMAKE_OSX_ARCHITECTURES CMAKE_OSX_SYSROOT
            CMAKE_SYSTEM_NAME CMAKE_SYSTEM_PROCESSOR
            CMAKE_HOST_SYSTEM_NAME CMAKE_HOST_SYSTEM_PROCESSOR)
        string(APPEND fingerprint_data "\n${variable}=${${variable}}")
    endforeach()
    if(CMAKE_TOOLCHAIN_FILE AND EXISTS "${CMAKE_TOOLCHAIN_FILE}")
        list(APPEND inputs "${CMAKE_TOOLCHAIN_FILE}")
    endif()
    foreach(tool "${CMAKE_CXX_COMPILER}" "${CMAKE_LINKER}")
        if(EXISTS "${tool}" AND NOT IS_DIRECTORY "${tool}")
            list(APPEND inputs "${tool}")
        endif()
    endforeach()
    foreach(target benchmark::benchmark benchmark::benchmark_main)
        set(properties INTERFACE_INCLUDE_DIRECTORIES INTERFACE_COMPILE_DEFINITIONS
            INTERFACE_COMPILE_OPTIONS INTERFACE_COMPILE_FEATURES INTERFACE_LINK_LIBRARIES
            INTERFACE_LINK_OPTIONS IMPORTED_CONFIGURATIONS IMPORTED_LOCATION IMPORTED_IMPLIB
            MAP_IMPORTED_CONFIG_RELEASE)
        get_target_property(configurations "${target}" IMPORTED_CONFIGURATIONS)
        foreach(configuration IN LISTS configurations)
            string(TOUPPER "${configuration}" configuration_upper)
            list(APPEND properties "IMPORTED_LOCATION_${configuration_upper}" "IMPORTED_IMPLIB_${configuration_upper}")
        endforeach()
        foreach(property IN LISTS properties)
            get_target_property(value "${target}" "${property}")
            string(APPEND fingerprint_data "\n${target}:${property}=${value}")
            if(property MATCHES "^IMPORTED_(LOCATION|IMPLIB)" AND EXISTS "${value}")
                list(APPEND inputs "${value}")
            elseif(property STREQUAL "INTERFACE_INCLUDE_DIRECTORIES")
                foreach(include_dir IN LISTS value)
                    if(EXISTS "${include_dir}/benchmark/benchmark.h")
                        list(APPEND inputs "${include_dir}/benchmark/benchmark.h")
                    endif()
                endforeach()
            endif()
        endforeach()
    endforeach()
    foreach(input IN LISTS inputs)
        file(SHA256 "${input}" input_hash)
        string(APPEND fingerprint_data "\n${input}:${input_hash}")
    endforeach()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${inputs} "${profile_path}")
    string(SHA256 fingerprint "${fingerprint_data}")

    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/twain-profile.stamp")
    if(EXISTS "${stamp}" AND EXISTS "${profile_path}" AND NOT IS_DIRECTORY "${profile_path}")
        file(SHA256 "${profile_path}" profile_hash)
        file(READ "${stamp}" cached_fingerprint)
        if(cached_fingerprint STREQUAL "${fingerprint}\n${profile_hash}\n")
            message(STATUS "Using cached Twain Release profile: ${profile_path}")
            return()
        endif()
    endif()

    message(STATUS "Generating Twain Release profile; this runs benchmarks on the build machine")
    set(CMAKE_TRY_COMPILE_CONFIGURATION Release)
    set(profile_json "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/twain-profile.json")
    try_run(run_result compile_result
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/twain_benchmarks.cpp"
        CMAKE_FLAGS
            "-DINCLUDE_DIRECTORIES:STRING=${CMAKE_CURRENT_SOURCE_DIR}/include"
            "-DCMAKE_CXX_STANDARD:STRING=23"
        COMPILE_DEFINITIONS -DTWAIN_PROFILE_GENERATION_ONLY
        LINK_LIBRARIES benchmark::benchmark_main
        COMPILE_OUTPUT_VARIABLE compile_output
        RUN_OUTPUT_VARIABLE run_output
        ARGS
            "--benchmark_filter=^twain/profile/"
            --benchmark_repetitions=5
            --benchmark_report_aggregates_only=true
            --benchmark_min_time=0.1s
            --benchmark_out_format=json
            "--benchmark_out=${profile_json}")
    if(NOT compile_result)
        message(FATAL_ERROR "Failed to build the Twain profile benchmark:\n${compile_output}")
    endif()
    if(NOT "${run_result}" STREQUAL "0")
        message(FATAL_ERROR "Failed to run the Twain profile benchmark (${run_result}):\n${run_output}")
    endif()

    execute_process(
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/generate_profile.py"
            "${profile_json}" "${profile_path}"
        RESULT_VARIABLE generate_result
        OUTPUT_VARIABLE generate_output
        ERROR_VARIABLE generate_error)
    if(NOT "${generate_result}" STREQUAL "0")
        message(FATAL_ERROR "Failed to generate the Twain profile (${generate_result}):\n${generate_output}${generate_error}")
    endif()
    file(SHA256 "${profile_path}" profile_hash)
    file(WRITE "${stamp}" "${fingerprint}\n${profile_hash}\n")
    message(STATUS "Generated Twain Release profile: ${profile_path}")
endfunction()
