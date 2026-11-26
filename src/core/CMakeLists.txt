# Pure C++: model, parsing and queries. No ImGui, ImPlot, GLFW, GL or Windows headers.
add_library(gbva_core STATIC
    Compare.cpp
    JsonParser.cpp
    NameParser.cpp
    Paths.cpp
    Query.cpp
    RunTable.cpp
    UserSettings.cpp
    Units.cpp
)
gbva_set_project_options(gbva_core)
target_include_directories(gbva_core PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(gbva_core
    PUBLIC tl::expected
    PRIVATE nlohmann_json::nlohmann_json
)
