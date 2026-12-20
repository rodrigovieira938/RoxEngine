file(GLOB_RECURSE sandbox_src 
    "src/*.cpp" "src/*.h"
)

add_executable(sandbox ${sandbox_src})
target_link_libraries(sandbox PRIVATE roxengine-runtime roxengine-shader)

if(TARGET slang-glslang)
    add_dependencies(sandbox slang-glslang)

    target_compile_definitions(sandbox PRIVATE
        ROXENGINE_SLANG_GLSLANG_DIR="$<TARGET_FILE_DIR:slang-glslang>"
    )

    add_custom_command(TARGET sandbox POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:slang-glslang>"
            "$<TARGET_FILE_DIR:slang-glslang>"
    )
endif()

if(TARGET spirv-opt)
    add_dependencies(sandbox spirv-opt)

    add_custom_command(TARGET sandbox POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:spirv-opt>"
            "$<TARGET_FILE_DIR:slang-glslang>"
    )

    target_compile_definitions(sandbox PRIVATE
        ROXENGINE_SPIRV_OPT_DIR="$<TARGET_FILE_DIR:slang-glslang>"
    )
endif()