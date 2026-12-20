file(GLOB_RECURSE src 
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)
add_library(roxengine-ui STATIC ${src})
target_link_libraries(roxengine-ui PUBLIC roxengine-base alina imgui-lib)
# The UI implementation calls GLFW functions, so express that dependency directly.
# Keeping it separate from roxengine-core prevents a core/UI static-library cycle.
target_link_libraries(roxengine-ui PUBLIC glfw)