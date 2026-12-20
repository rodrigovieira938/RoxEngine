file(GLOB_RECURSE src 
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)
add_library(roxengine-urp STATIC ${src})
target_link_libraries(roxengine-urp PUBLIC roxengine-core alina)
#TODO: remove this dependency
target_link_libraries(roxengine-urp PUBLIC shaderc slang)