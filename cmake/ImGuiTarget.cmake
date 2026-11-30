# Static library "imgui": Dear ImGui (docking branch), ImPlot and the GLFW + OpenGL3 backends.
# The OpenGL3 backend ships its own GL loader, so no glad is needed.
find_package(OpenGL REQUIRED)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
    ${implot_SOURCE_DIR}/implot.cpp
    ${implot_SOURCE_DIR}/implot_items.cpp
    ${implot_SOURCE_DIR}/implot_demo.cpp
)
add_library(imgui::imgui ALIAS imgui)

target_include_directories(imgui SYSTEM PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${imgui_SOURCE_DIR}/misc/cpp
    ${implot_SOURCE_DIR}
)
target_compile_features(imgui PUBLIC cxx_std_20)
target_link_libraries(imgui PUBLIC glfw OpenGL::GL)

if(APPLE)
    # macOS marks every OpenGL function deprecated; without this, each call is a warning.
    target_compile_definitions(imgui PUBLIC GL_SILENCE_DEPRECATION)
endif()
