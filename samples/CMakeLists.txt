# Google Benchmark programs whose JSON output becomes the committed test fixtures.
# Build the gbva_fixtures target (preset msvc-fixtures) to run them all and rewrite tests/fixtures/.
set(gbva_fixture_directory ${PROJECT_SOURCE_DIR}/tests/fixtures)

# Short enough to regenerate every fixture in well under a minute; benchmarks that set MinTime keep their own.
set(gbva_sample_min_time 0.1s)

add_custom_target(gbva_fixtures)

# Builds one sample program and makes gbva_fixtures run it into tests/fixtures/<fixture_name>.json.
function(gbva_add_fixture sample_target source_file fixture_name)
    add_executable(${sample_target} ${source_file})
    gbva_set_project_options(${sample_target})
    target_link_libraries(${sample_target} PRIVATE benchmark::benchmark_main)
    target_compile_definitions(${sample_target} PRIVATE ${ARGN})

    # One command per sample, run one after another so the benchmarks never compete for the CPU.
    add_custom_command(TARGET gbva_fixtures POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            -D SAMPLE_EXECUTABLE=$<TARGET_FILE:${sample_target}>
            -D FIXTURE_FILE=${gbva_fixture_directory}/${fixture_name}.json
            -D MIN_TIME=${gbva_sample_min_time}
            "-DCOMPILER_DESCRIPTION=${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/WriteFixture.cmake
        VERBATIM
    )
    add_dependencies(gbva_fixtures ${sample_target})
endfunction()

foreach(sample_name IN ITEMS arguments scaling repetitions counters edge_cases)
    gbva_add_fixture(gbva_sample_${sample_name} ${sample_name}.cpp ${sample_name})
endforeach()

# The same source twice: a baseline and a contender with known differences.
gbva_add_fixture(gbva_sample_compare_before compare.cpp compare_before GBVA_SAMPLE_VARIANT=0)
gbva_add_fixture(gbva_sample_compare_after compare.cpp compare_after GBVA_SAMPLE_VARIANT=1)
