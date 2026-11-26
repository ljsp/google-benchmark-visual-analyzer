add_subdirectory(assets)
add_subdirectory(core)
add_subdirectory(chart)
add_subdirectory(views)
add_subdirectory(platform)
add_subdirectory(cli)

add_executable(gbva
    main.cpp
    CommandLine.cpp
    app/Application.cpp
    app/AppState.cpp
    app/ContextPanel.cpp
    app/DockLayout.cpp
    app/Export.cpp
    app/FilePanel.cpp
    app/LogPanel.cpp
    app/MainMenu.cpp
    app/QueryPanel.cpp
    app/Session.cpp
    app/ViewPanel.cpp
)
gbva_set_project_options(gbva)
target_link_libraries(gbva PRIVATE gbva_core gbva_chart gbva_views gbva_platform gbva_cli CLI11::CLI11)
