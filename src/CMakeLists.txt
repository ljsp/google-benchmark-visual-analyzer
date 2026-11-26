add_subdirectory(core)

add_executable(gbva main.cpp)
gbva_set_project_options(gbva)
target_link_libraries(gbva PRIVATE imgui::imgui)
