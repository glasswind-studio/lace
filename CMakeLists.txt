cmake_minimum_required(VERSION 3.22)
project(lace LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(UNIX AND NOT CMAKE_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
    execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink
        "${CMAKE_BINARY_DIR}/compile_commands.json"
        "${CMAKE_SOURCE_DIR}/compile_commands.json"
    )
endif()

find_package(Threads REQUIRED)
find_package(glfw3 QUIET)
if(NOT glfw3_FOUND)
    include(FetchContent)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG 3.4
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(glfw)
endif()

list(APPEND CMAKE_PREFIX_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dawn"
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dawn/lib64/cmake/Dawn"
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dawn/lib/cmake/Dawn"
)
find_package(Dawn REQUIRED)

# Embed shaders/ui_sdf.wgsl into a generated C++20 header at build time
set(LACE_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(LACE_EMBED_HEADER "${LACE_GEN_DIR}/embedded_shaders.hpp")
set(LACE_EMBED_SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/embed_shader.cmake")
file(WRITE "${LACE_EMBED_SCRIPT}" [=[
file(READ "${INPUT}" WGSL_SRC)
file(MAKE_DIRECTORY "${OUT_DIR}")
file(WRITE "${OUTPUT}" "#pragma once\n#include <string_view>\n\ninline constexpr std::string_view kUiSdfWgsl = R\"LACE_WGSL(\n${WGSL_SRC})LACE_WGSL\";\n")
]=])

add_custom_command(
    OUTPUT "${LACE_EMBED_HEADER}"
    COMMAND ${CMAKE_COMMAND}
        "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_sdf.wgsl"
        "-DOUT_DIR=${LACE_GEN_DIR}"
        "-DOUTPUT=${LACE_EMBED_HEADER}"
        -P "${LACE_EMBED_SCRIPT}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_sdf.wgsl"
    COMMENT "Embedding shaders/ui_sdf.wgsl into embedded_shaders.hpp"
    VERBATIM
)

add_library(lace STATIC
    "${LACE_EMBED_HEADER}"
    src/Core/LApp.cpp
    src/Window/LWindow.cpp
    src/Window/LInput.cpp
    src/Renderer/LRenderer.cpp
    src/Renderer/LRendererPass.cpp
    src/Renderer/LRendererTextures.cpp
    src/Renderer/LFont.cpp
    src/Layout/LElement.cpp
    src/Layout/LLayout.cpp
    src/Widgets/Badge.cpp
    src/Widgets/Button.cpp
    src/Widgets/Card.cpp
    src/Widgets/Checkbox.cpp
    src/Widgets/Label.cpp
    src/Widgets/Modal.cpp
    src/Widgets/ProgressBar.cpp
    src/Widgets/ScrollView.cpp
    src/Widgets/Select.cpp
    src/Widgets/Separator.cpp
    src/Widgets/Slider.cpp
    src/Widgets/Switch.cpp
    src/Widgets/Tabs.cpp
    src/Widgets/TextInput.cpp
    src/Widgets/Toggle.cpp
    src/Widgets/Tooltip.cpp
    src/Widgets/VirtualList.cpp
)

target_include_directories(lace PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${LACE_GEN_DIR}"
)

target_include_directories(lace SYSTEM PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/stb"
)

if(MSVC)
    target_compile_options(lace PRIVATE /W4)
    target_compile_definitions(lace PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(lace PRIVATE -Wall -Wextra -Wpedantic)
endif()

target_link_libraries(lace PUBLIC
    dawn::webgpu_dawn
    glfw
    Threads::Threads
)

if(UNIX AND NOT APPLE)
    find_package(X11 QUIET)
    if(X11_FOUND)
        target_compile_definitions(lace PRIVATE LACE_HAS_X11=1)
        target_link_libraries(lace PRIVATE ${X11_LIBRARIES})
    endif()
    find_path(WAYLAND_CLIENT_INCLUDE_DIR wayland-client.h)
    if(WAYLAND_CLIENT_INCLUDE_DIR)
        target_compile_definitions(lace PRIVATE LACE_HAS_WAYLAND=1)
    endif()
elseif(APPLE)
    target_link_libraries(lace PRIVATE "-framework Cocoa" "-framework QuartzCore" "-framework Metal")
endif()

function(add_lace_binary TARGET_NAME SOURCE_FILE)
    add_executable(${TARGET_NAME} ${SOURCE_FILE})
    target_link_libraries(${TARGET_NAME} PRIVATE lace)
    if(MSVC)
        target_compile_options(${TARGET_NAME} PRIVATE /W4)
    else()
        target_compile_options(${TARGET_NAME} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_lace_binary(lace_example example/main.cpp)
add_lace_binary(lace_hello example/hello.cpp)
add_lace_binary(lace_login example/login.cpp)
add_lace_binary(lace_test test/test_core.cpp)
add_lace_binary(lace_widgets_test test/test_widgets.cpp)
