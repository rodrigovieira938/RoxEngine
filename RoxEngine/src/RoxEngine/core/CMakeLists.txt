file(GLOB_RECURSE src 
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)
add_library(roxengine-core STATIC ${src})
target_link_libraries(roxengine-core PRIVATE spdlog assimp)
target_link_libraries(roxengine-core PUBLIC roxengine-base alina glm)
#TODO: remove this dependencies
target_link_libraries(roxengine-core PUBLIC roxengine-glfw glfw shaderc slang imgui-lib assimp)