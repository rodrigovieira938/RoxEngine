file(GLOB_RECURSE src 
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)
add_library(roxengine-ecs STATIC ${src})
target_link_libraries(roxengine-ecs PUBLIC roxengine-base)
target_link_libraries(roxengine-ecs PRIVATE flecs::flecs_static roxengine-ui)
