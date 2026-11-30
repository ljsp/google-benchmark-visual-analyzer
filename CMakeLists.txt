cmake_minimum_required(VERSION 3.24)

project(gbva
    VERSION 0.1.0
    DESCRIPTION "Google Benchmark Visual Analyzer"
    LANGUAGES C CXX
)

option(GBVA_BUILD_TESTS "Build the gbva_tests GoogleTest executable" ON)
option(GBVA_BUILD_SAMPLES "Build the Google Benchmark sample programs that generate test fixtures" OFF)
option(GBVA_WARNINGS_AS_ERRORS "Treat compiler warnings in project targets as errors (CI)" OFF)
option(GBVA_ASAN "Build everything with AddressSanitizer" OFF)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)

# Set before any dependency, so that every target is sanitized.
if(GBVA_ASAN AND MSVC)
    # MSVC rejects mixing sanitized and unsanitized STL code (annotate_vector),
    # and /fsanitize=address is incompatible with the /RTC1 checks of the default Debug flags.
    foreach(flags_variable CMAKE_C_FLAGS_DEBUG CMAKE_CXX_FLAGS_DEBUG)
        string(REPLACE "/RTC1" "" ${flags_variable} "${${flags_variable}}")
    endforeach()
    add_compile_options(/fsanitize=address)
    add_link_options(/INCREMENTAL:NO)
elseif(GBVA_ASAN)
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address)
endif()

list(APPEND CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake)
include(CompilerWarnings)
include(Dependencies)

add_subdirectory(src)

if(GBVA_BUILD_SAMPLES)
    add_subdirectory(samples)
endif()

if(GBVA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
