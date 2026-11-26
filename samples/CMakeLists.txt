# Google Benchmark programs whose JSON output becomes the committed test fixtures.
# Build the gbva_fixtures target (preset msvc-fixtures) to run them all and rewrite tests/fixtures/.
set(gbva_sample_names
    arguments
    scaling
    repetitions
    counters
    edge_cases
)
set(gbva_fixture_directory ${PROJECT_SOURCE_DIR}/tests/fixtures)

# Short enough to regenerate every fixture in well under a minute; benchmarks that set MinTime keep their own.
set(gbva_sample_min_time 0.1s)

add_custom_target(gbva_fixtures)

foreach(sample_name IN LISTS gbva_sample_names)
    set(sample_target gbva_sample_${sample_name})

    add_executable(${sample_target} ${sample_name}.cpp)
    gbva_set_project_options(${sample_target})
    target_link_libraries(${sample_target} PRIVATE benchmark::benchmark_main)

    # One command per sample, run one after another so the benchmarks never compete for the CPU.
    add_custom_command(TARGET gbva_fixtures POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            -D SAMPLE_EXECUTABLE=$<TARGET_FILE:${sample_target}>
            -D FIXTURE_FILE=${gbva_fixture_directory}/${sample_name}.json
            -D MIN_TIME=${gbva_sample_min_time}
            "-DCOMPILER_DESCRIPTION=${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/WriteFixture.cmake
        VERBATIM
    )
    add_dependencies(gbva_fixtures ${sample_target})
endforeach()
