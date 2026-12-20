file(GLOB_RECURSE src 
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)
add_library(roxengine-shader SHARED ${src})
target_link_libraries(roxengine-shader PUBLIC roxengine-core slang)