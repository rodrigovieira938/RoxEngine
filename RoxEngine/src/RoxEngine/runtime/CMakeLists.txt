add_library(roxengine-runtime STATIC RoxEngine.hpp)
set_target_properties(roxengine-runtime PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries(roxengine-runtime PUBLIC roxengine-base roxengine-glfw roxengine-core roxengine-ecs roxengine-urp roxengine-ui)
