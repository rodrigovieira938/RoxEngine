file(GLOB_RECURSE glfw_src 
    "*.cpp" "*.h"
)
add_library(roxengine-glfw STATIC ${glfw_src})
target_link_libraries(roxengine-glfw PUBLIC roxengine-base alina)
target_link_libraries(roxengine-glfw PRIVATE glfw)