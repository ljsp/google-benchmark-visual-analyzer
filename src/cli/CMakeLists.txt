# Render jobs shared by the command line and the GUI: options, batch config, SVG and PNG output.
add_library(gbva_cli STATIC
    BatchConfig.cpp
    ChartEntry.cpp
    PngRenderer.cpp
    RenderJob.cpp
)
gbva_set_project_options(gbva_cli)
target_link_libraries(gbva_cli
    PUBLIC gbva_core gbva_chart
    PRIVATE gbva_views gbva_platform nlohmann_json::nlohmann_json
)
