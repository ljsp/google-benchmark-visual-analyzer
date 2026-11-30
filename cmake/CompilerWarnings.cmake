# Warning and conformance flags for project targets only; third-party targets never get them.
function(gbva_set_project_options target_name)
    target_compile_features(${target_name} PRIVATE cxx_std_20)

    if(MSVC)
        target_compile_options(${target_name} PRIVATE
            /W4
            /permissive-
            /utf-8            # unit labels such as "µs" live in the source
            /Zc:__cplusplus
        )
        if(GBVA_WARNINGS_AS_ERRORS)
            target_compile_options(${target_name} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target_name} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
            # Fused multiply-adds (ARM, or x86 with FMA) round differently from MSVC's separate operations,
            # which would move SVG coordinates and break the byte-identical golden files.
            -ffp-contract=off
        )
        if(GBVA_WARNINGS_AS_ERRORS)
            target_compile_options(${target_name} PRIVATE -Werror)
        endif()
    endif()
endfunction()
