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
)
gbva_set_project_options(gbva_tests)
target_link_libraries(gbva_tests PRIVATE gbva_core gbva_chart GTest::gtest_main)

# Fixtures are found through this path, never through the working directory.
target_compile_definitions(gbva_tests PRIVATE GBVA_FIXTURE_DIR="${PROJECT_SOURCE_DIR}/tests/fixtures")

gtest_discover_tests(gbva_tests DISCOVERY_MODE PRE_TEST)
