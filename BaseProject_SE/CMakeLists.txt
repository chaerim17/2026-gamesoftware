cmake_minimum_required(VERSION 3.21)
project(SimpleGame VERSION 0.3 LANGUAGES C CXX)

# Dependencies are vendored: configure/build never downloads source or binaries.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build dependencies statically" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
if(UNIX AND NOT APPLE)
    # X11 is the reproducible baseline; no wayland-scanner/protocol download needed.
    set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_X11 ON CACHE BOOL "" FORCE)
endif()
find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)
add_subdirectory(third_party/glfw EXCLUDE_FROM_ALL)
add_library(glew_static STATIC third_party/glew/src/glew.c)
target_include_directories(glew_static PUBLIC third_party/glew/include)
target_compile_definitions(glew_static PUBLIC GLEW_STATIC GLEW_NO_GLU)
target_link_libraries(glew_static PUBLIC OpenGL::GL)

file(GLOB GAME_SOURCES CONFIGURE_DEPENDS "SimpleGame/*.cpp")
add_executable(SimpleGame ${GAME_SOURCES})
target_include_directories(SimpleGame PRIVATE SimpleGame third_party/stb)
target_compile_definitions(SimpleGame PRIVATE NOMINMAX GLFW_INCLUDE_NONE)
# Keep generated PCH includes ASCII-only when the checkout path contains Korean characters.
target_precompile_headers(SimpleGame PRIVATE "<Precompiled.h>")
target_link_libraries(SimpleGame PRIVATE glfw glew_static Threads::Threads)
if(MSVC)
    set(SIMPLEGAME_COMPILE_JOBS "4" CACHE STRING "Maximum concurrent SimpleGame compiler processes")
    if(NOT SIMPLEGAME_COMPILE_JOBS MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR "SIMPLEGAME_COMPILE_JOBS must be a positive integer")
    endif()
    target_compile_options(SimpleGame PRIVATE /utf-8 /W3 "/MP${SIMPLEGAME_COMPILE_JOBS}")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9)
    target_link_libraries(SimpleGame PRIVATE stdc++fs)
endif()
set(simplegame_runtime_dir "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
set_target_properties(SimpleGame PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${simplegame_runtime_dir}")
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT SimpleGame)

set(simplegame_asset_stamps)
foreach(asset IN ITEMS Resource/Baked Resource/Fonts Monitor licenses)
    file(GLOB_RECURSE asset_sources CONFIGURE_DEPENDS LIST_DIRECTORIES false
        "${CMAKE_CURRENT_SOURCE_DIR}/${asset}/*")
    set(asset_outputs)
    foreach(source IN LISTS asset_sources)
        file(RELATIVE_PATH relative "${CMAKE_CURRENT_SOURCE_DIR}" "${source}")
        list(APPEND asset_outputs "${simplegame_runtime_dir}/${relative}")
    endforeach()
    string(REPLACE "/" "-" asset_key "${asset}")
    set(stamp "${CMAKE_BINARY_DIR}/asset-stamps/$<CONFIG>/${asset_key}.stamp")
    add_custom_command(OUTPUT "${stamp}" ${asset_outputs}
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/asset-stamps/$<CONFIG>"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${simplegame_runtime_dir}/${asset}"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/${asset}" "${simplegame_runtime_dir}/${asset}"
        COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
        DEPENDS ${asset_sources}
        COMMENT "Updating ${asset}"
        VERBATIM)
    list(APPEND simplegame_asset_stamps "${stamp}")
endforeach()
add_custom_target(SimpleGameAssets ALL DEPENDS ${simplegame_asset_stamps})
add_dependencies(SimpleGame SimpleGameAssets)
install(TARGETS SimpleGame RUNTIME DESTINATION .)
install(DIRECTORY Resource/Baked Resource/Fonts DESTINATION Resource)
install(DIRECTORY Monitor licenses DESTINATION .)
