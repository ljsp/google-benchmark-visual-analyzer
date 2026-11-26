# The font from assets/fonts/, compiled into a byte array at build time.
set(gbva_font_file ${PROJECT_SOURCE_DIR}/assets/fonts/Inter-Regular.ttf)
set(gbva_embedded_font_source ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedFont.cpp)

add_custom_command(
    OUTPUT ${gbva_embedded_font_source}
    COMMAND ${CMAKE_COMMAND}
        -D INPUT_FILE=${gbva_font_file}
        -D OUTPUT_FILE=${gbva_embedded_font_source}
        -D HEADER=assets/EmbeddedFont.hpp
        -D FUNCTION_NAME=InterRegularFont
        -P ${PROJECT_SOURCE_DIR}/cmake/EmbedFile.cmake
    DEPENDS ${gbva_font_file} ${PROJECT_SOURCE_DIR}/cmake/EmbedFile.cmake
    COMMENT "Embedding Inter-Regular.ttf"
    VERBATIM
)

add_library(gbva_assets STATIC ${gbva_embedded_font_source})
target_compile_features(gbva_assets PUBLIC cxx_std_20)
target_include_directories(gbva_assets PUBLIC ${PROJECT_SOURCE_DIR}/src)
