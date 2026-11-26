# Dear ImGui and ImPlot drawing of the views. No windowing or operating system code.
add_library(gbva_views STATIC
    ImPlotRenderer.cpp
    TableView.cpp
)
gbva_set_project_options(gbva_views)
target_link_libraries(gbva_views PUBLIC gbva_core gbva_chart imgui::imgui)
