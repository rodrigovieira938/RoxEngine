add_library(roxengine-runtime STATIC RoxEngine.hpp)
set_target_properties(roxengine-runtime PROPERTIES LINKER_LANGUAGE CXX)
# Keep the engine link graph acyclic; static-library link-group rescanning is not needed.
target_link_libraries(roxengine-runtime PUBLIC roxengine-base roxengine-glfw roxengine-core roxengine-ui roxengine-ecs roxengine-urp)
