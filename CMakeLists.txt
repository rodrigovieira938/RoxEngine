cmake_minimum_required(VERSION 3.28)
project(RoxEngine VERSION 0.1.0 LANGUAGES C CXX)
set (CMAKE_CXX_STANDARD 20)
include(FetchContent)

set(CMAKE_EXPORT_COMPILE_COMMANDS true)

macro (FetchContent_Declare)
    if(NOT DEFINED DEPENDENCIES_SOURCE_DIR)
        set(DEPENDENCIES_SOURCE_DIR "${CMAKE_BINARY_DIR}/_deps")
    endif()
    _FetchContent_Declare(
        ${ARGV}
        EXCLUDE_FROM_ALL
        GIT_SHALLOW TRUE
        GIT_PROGRESS TRUE
        SOURCE_DIR     "${DEPENDENCIES_SOURCE_DIR}/${ARGV0}"
        BINARY_DIR     "${CMAKE_BINARY_DIR}/_deps/${ARGV0}-build"
        SUBBUILD_DIR   "${CMAKE_BINARY_DIR}/_deps/${ARGV0}-subbuild"
    )
endmacro()

function(fetch_git_deps)
    set(_arg_count ${ARGC})
    # Must be repo/tag pairs
    math(EXPR _remainder "${_arg_count} % 2")
    if(_remainder OR _arg_count EQUAL 0)
        message(WARNING
            "fetch_git_deps() expects arguments in pairs:\n"
            "  <git-repository-url> <git-tag>\n\n"
            "Please specify one dependency per line, like:\n"
            "  fetch_git_deps(\n"
            "    https://github.com/glfw/glfw.git 3.4\n"
            "    https://github.com/g-truc/glm.git 0.9.9.8\n"
            "  )"
        )
        return()
    endif()

    math(EXPR _max "${_arg_count} - 1")
    foreach(i RANGE 0 ${_max} 2)
        math(EXPR x "${i} + 1")
        list(GET ARGV ${i} repo)
        list(GET ARGV ${x} tag)

        string(REPLACE "/" ";" _parts "${repo}")
        list(GET _parts -1 name)

        if(name MATCHES "\\.git$")
            string(REGEX REPLACE "\\.git$" "" name "${name}")
        endif()

        # Optional sanity check
        if(NOT name)
            message(WARNING "Could not derive project name from repo '${repo}'")
            continue()
        endif()
        FetchContent_Declare(
            ${name}
            GIT_REPOSITORY ${repo}
            GIT_TAG        ${tag}
        )
        message(STATUS "Fetching ${name}")
        FetchContent_MakeAvailable(${name})
        set("${name}_SOURCE_DIR" "${${name}_SOURCE_DIR}" PARENT_SCOPE)
    endforeach()
endfunction()

set(SPDLOG_USE_STD_FORMAT 1)
set(ALINA_BUILD_EXAMPLES OFF)
fetch_git_deps(
    https://github.com/glfw/glfw.git          3.4
    https://github.com/g-truc/glm             1.0.1
    https://github.com/SanderMertens/flecs    v4.1.0
    https://github.com/shader-slang/slang     v2026.5.2
    https://github.com/ocornut/imgui          origin/docking
    https://github.com/gabime/spdlog          v1.15.3
    https://github.com/rodrigovieira938/alina main
    https://github.com/assimp/assimp          v6.0.3
)
# Without this the app can't find the dlls
if(TARGET slang-glslang)
    set_target_properties(slang-glslang PROPERTIES DEBUG_POSTFIX "")
endif()

add_library(imgui-lib STATIC ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp)
target_include_directories(imgui-lib PUBLIC ${imgui_SOURCE_DIR})

add_subdirectory(RoxEngine)
add_subdirectory(Sandbox)
add_subdirectory(tools)

get_cmake_property(all_vars VARIABLES)

# From "*_COMPILER_DEFINITIONS" variables add to target(*) 
foreach(var ${all_vars})
    # Check if the variable name ends with "_COMPILER_DEFINITIONS"
    if(var MATCHES "_COMPILER_DEFINITIONS$")
    set(var_value "${${var}}")
        string(REGEX REPLACE "_COMPILER_DEFINITIONS$" "" target_name "${var}")
        foreach(def ${var_value})
            target_compile_definitions(${target_name} PRIVATE ${def})
        endforeach()
    endif()
endforeach()

set(COMPILE_COMMANDS_SOURCE "${CMAKE_BINARY_DIR}/compile_commands.json")

if(DEFINED COMPILE_COMMANDS_FILE)
    set(COMPILE_COMMANDS_DESTINATION_DIR "${COMPILE_COMMANDS_FILE}")
else()
    set(COMPILE_COMMANDS_DESTINATION_DIR "${CMAKE_SOURCE_DIR}/build")
endif()
set(COMPILE_COMMANDS_DESTINATION "${COMPILE_COMMANDS_DESTINATION_DIR}/compile_commands.json")

file(MAKE_DIRECTORY "${COMPILE_COMMANDS_DESTINATION_DIR}")

if(EXISTS "${COMPILE_COMMANDS_SOURCE}")
    file(COPY "${COMPILE_COMMANDS_SOURCE}"
         DESTINATION "${COMPILE_COMMANDS_DESTINATION_DIR}"
         FILE_PERMISSIONS OWNER_READ OWNER_WRITE)
endif()

add_custom_target(copy_compile_commands ALL
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${COMPILE_COMMANDS_SOURCE}"
            "${COMPILE_COMMANDS_DESTINATION}"
    BYPRODUCTS "${COMPILE_COMMANDS_DESTINATION}"
    COMMENT "Copying compile_commands.json"
)