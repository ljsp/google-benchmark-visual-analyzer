include(GoogleTest)

add_executable(gbva_tests
    TestSupport.cpp
    SmokeTest.cpp
    FixtureCoverageTest.cpp
    JsonParserTest.cpp
    NameParserTest.cpp
    UnitsTest.cpp
    QueryTest.cpp
    RunTableTest.cpp
    ChartBuilderTest.cpp
    TicksTest.cpp
    LayoutTest.cpp
    GoldenSvgTest.cpp
    CliTest.cpp
    CompareTest.cpp
    UserSettingsTest.cpp
)
gbva_set_project_options(gbva_tests)
target_link_libraries(gbva_tests PRIVATE gbva_core gbva_chart gbva_cli GTest::gtest_main)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/output)

# Fixtures and golden files are found through these paths, never through the working directory.
# std::getenv reads GBVA_UPDATE_GOLDEN; MSVC would otherwise suggest its non-portable _dupenv_s.
target_compile_definitions(gbva_tests PRIVATE
    GBVA_FIXTURE_DIR="${PROJECT_SOURCE_DIR}/tests/fixtures"
    GBVA_GOLDEN_DIR="${PROJECT_SOURCE_DIR}/tests/golden"
    GBVA_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}/output"
    _CRT_SECURE_NO_WARNINGS
)

gtest_discover_tests(gbva_tests DISCOVERY_MODE PRE_TEST)
