# Window, OpenGL context, native dialogs and every other operating system dependency.
if(WIN32)
    set(gbva_shell_source ShellWindows.cpp)
else()
    set(gbva_shell_source ShellPosix.cpp)
endif()

add_library(gbva_platform STATIC
    FileDialog.cpp
    Fonts.cpp
    GlfwSession.cpp
    OffscreenTarget.cpp
    ${gbva_shell_source}
    Window.cpp
)
gbva_set_project_options(gbva_platform)
target_link_libraries(gbva_platform
    PUBLIC gbva_core imgui::imgui
    PRIVATE gbva_assets nfd::nfd stb
)

if(NOT WIN32)
    # OpenWithDefaultApplication waits for the program it starts on a thread.
    find_package(Threads REQUIRED)
    target_link_libraries(gbva_platform PRIVATE Threads::Threads)
endif()
