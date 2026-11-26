# Backend-neutral chart description, builders, layout and SVG writer. No ImGui, ImPlot, GLFW, GL or Windows headers.
add_library(gbva_chart STATIC
    BarChartBuilder.cpp
    BuilderSupport.cpp
    Builders.cpp
    ChartSpec.cpp
    CompareChartBuilder.cpp
    ScalingChartBuilder.cpp
    Layout.cpp
    SvgWriter.cpp
    TextMetrics.cpp
    Theme.cpp
    Ticks.cpp
)
gbva_set_project_options(gbva_chart)
target_link_libraries(gbva_chart
    PUBLIC gbva_core
    PRIVATE gbva_assets stb
)
