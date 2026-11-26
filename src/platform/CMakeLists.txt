# Window, OpenGL context, native dialogs and every other operating system dependency.
add_library(gbva_platform STATIC
    FileDialog.cpp
    Fonts.cpp
    GlfwSession.cpp
    OffscreenTarget.cpp
    Shell.cpp
    Window.cpp
)
gbva_set_project_options(gbva_platform)
target_link_libraries(gbva_platform
    PUBLIC gbva_core imgui::imgui
    PRIVATE gbva_assets nfd::nfd stb
)
