# Every third-party dependency, pinned in one place. Versions are also listed in README.md.
# EXCLUDE_FROM_ALL builds a dependency only when a project target links it;
# SYSTEM keeps its headers out of the project's /W4 warnings.
include(${CMAKE_CURRENT_LIST_DIR}/CPM.cmake)

CPMAddPackage(
    NAME glfw
    GITHUB_REPOSITORY glfw/glfw
    GIT_TAG 3.5.1
    EXCLUDE_FROM_ALL YES
    SYSTEM YES
    OPTIONS
        "GLFW_BUILD_DOCS OFF"
        "GLFW_BUILD_TESTS OFF"
        "GLFW_BUILD_EXAMPLES OFF"
        "GLFW_INSTALL OFF"
)

# Dear ImGui and ImPlot have no usable CMakeLists; cmake/ImGuiTarget.cmake builds them.
CPMAddPackage(
    NAME imgui
    GITHUB_REPOSITORY ocornut/imgui
    GIT_TAG v1.93.0-docking
    DOWNLOAD_ONLY YES
)

CPMAddPackage(
    NAME implot
    GITHUB_REPOSITORY epezent/implot
    GIT_TAG v1.1
    DOWNLOAD_ONLY YES
)

# stb publishes no releases, so it is pinned to a commit of its master branch.
CPMAddPackage(
    NAME stb
    URL https://github.com/nothings/stb/archive/6b5799bae8a1fe3792691ef4b72ae26434c3e799.tar.gz
    URL_HASH SHA256=87e9ecd2d2e0cb8fa35bf5a93ea6ca3999595ea4f0a4738ed1aac0a34cbd4da9
    DOWNLOAD_ONLY YES
)

CPMAddPackage(
    NAME nlohmann_json
    GITHUB_REPOSITORY nlohmann/json
    GIT_TAG v3.12.0
    EXCLUDE_FROM_ALL YES
    SYSTEM YES
    OPTIONS
        "JSON_BuildTests OFF"
        "JSON_Install OFF"
)

CPMAddPackage(
    NAME CLI11
    GITHUB_REPOSITORY CLIUtils/CLI11
    GIT_TAG v2.7.2
    EXCLUDE_FROM_ALL YES
    SYSTEM YES
    OPTIONS
        "CLI11_BUILD_TESTS OFF"
        "CLI11_BUILD_EXAMPLES OFF"
        "CLI11_BUILD_DOCS OFF"
        "CLI11_INSTALL OFF"
)

CPMAddPackage(
    NAME tl_expected
    GITHUB_REPOSITORY TartanLlama/expected
    GIT_TAG v1.3.1
    EXCLUDE_FROM_ALL YES
    SYSTEM YES
    OPTIONS
        "EXPECTED_BUILD_TESTS OFF"
        "EXPECTED_BUILD_PACKAGE OFF"
)

CPMAddPackage(
    NAME nfd
    GITHUB_REPOSITORY btzy/nativefiledialog-extended
    GIT_TAG v1.4.1
    EXCLUDE_FROM_ALL YES
    SYSTEM YES
    OPTIONS
        "NFD_BUILD_TESTS OFF"
        "NFD_INSTALL OFF"
)

if(GBVA_BUILD_TESTS)
    CPMAddPackage(
        NAME googletest
        GITHUB_REPOSITORY google/googletest
        GIT_TAG v1.18.0
        EXCLUDE_FROM_ALL YES
        SYSTEM YES
        OPTIONS
            "gtest_force_shared_crt ON"
            "BUILD_GMOCK OFF"
            "INSTALL_GTEST OFF"
    )
endif()

if(GBVA_BUILD_SAMPLES)
    CPMAddPackage(
        NAME benchmark
        GITHUB_REPOSITORY google/benchmark
        GIT_TAG v1.10.0
        EXCLUDE_FROM_ALL YES
        SYSTEM YES
        OPTIONS
            "BENCHMARK_ENABLE_TESTING OFF"
            "BENCHMARK_ENABLE_GTEST_TESTS OFF"
            "BENCHMARK_ENABLE_INSTALL OFF"
            "BENCHMARK_INSTALL_DOCS OFF"
            "BENCHMARK_ENABLE_WERROR OFF"
    )
endif()

include(${CMAKE_CURRENT_LIST_DIR}/ImGuiTarget.cmake)

add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE ${stb_SOURCE_DIR})
