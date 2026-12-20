add_library(roxengine-base INTERFACE)
target_include_directories(roxengine-base INTERFACE src/)

add_subdirectory(src/RoxEngine/backend)
add_subdirectory(src/RoxEngine/core)
add_subdirectory(src/RoxEngine/ecs)
add_subdirectory(src/RoxEngine/renderer-pipeline)
add_subdirectory(src/RoxEngine/ui)
add_subdirectory(src/RoxEngine/shader)

add_subdirectory(src/RoxEngine/runtime)