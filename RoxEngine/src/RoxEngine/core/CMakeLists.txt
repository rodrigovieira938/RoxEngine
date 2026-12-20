file(GLOB_RECURSE src 
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)
add_library(roxengine-core STATIC ${src})
target_link_libraries(roxengine-core PRIVATE spdlog assimp)
target_link_libraries(roxengine-core PUBLIC roxengine-base alina glm)
#TODO: remove this dependencies
# Problem: roxengine-core references the ImGui implementation for input callbacks.
# Fix: make that dependency explicit and keep roxengine-ui independent of roxengine-core.
target_link_libraries(roxengine-core PUBLIC roxengine-glfw roxengine-ui glfw shaderc slang imgui-lib assimp)