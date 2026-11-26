include(GoogleTest)

add_executable(gbva_tests SmokeTest.cpp)
gbva_set_project_options(gbva_tests)
target_link_libraries(gbva_tests PRIVATE GTest::gtest_main)

gtest_discover_tests(gbva_tests DISCOVERY_MODE PRE_TEST)
