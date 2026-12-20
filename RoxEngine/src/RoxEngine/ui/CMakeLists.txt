file(GLOB_RECURSE src 
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)
add_library(roxengine-ui STATIC ${src})
target_link_libraries(roxengine-ui PUBLIC roxengine-base alina imgui-lib)
#TODO: remove this depedency
target_link_libraries(roxengine-ui PRIVATE glfw)