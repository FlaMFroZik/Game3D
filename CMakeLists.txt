cmake_minimum_required(VERSION 3.20)

project(Game3D VERSION 1.3 LANGUAGES C)

option(GAME3D_FETCH_GLFW
       "Download GLFW when a system package is not available"
       ON)
option(GAME3D_FETCH_STB
       "Download stb (single-header libraries) for the menu font"
       ON)
option(GAME3D_SANITIZERS
       "Enable AddressSanitizer and UndefinedBehaviorSanitizer"
       OFF)
set(GAME3D_GLFW_WAYLAND "AUTO" CACHE STRING
    "Build GLFW's Wayland backend when GLFW is fetched: AUTO, ON or OFF")
set_property(CACHE GAME3D_GLFW_WAYLAND PROPERTY STRINGS AUTO ON OFF)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)

set(GAME3D_SOURCES
    main.c
    image.c
    map/gen.c
    map/list.c
    map/map.c
    map/map_parse.c
    map/map_render.c
    menu/menu.c
    menu/menu_multi.c
    model/emf.c
    model/prefab.c
    network/browser.c
    network/mp_smooth.c
    network/multiplayer.c
    network/sockg.c
    physics/coll.c
    physics/physics.c
    render/2dui.c
    render/beui.c
    render/font.c
    render/prim.c
    render/render.c
    render/texpool.c
    render/window.c
)

add_executable(game3d ${GAME3D_SOURCES})

target_compile_features(game3d PRIVATE c_std_11)
target_include_directories(game3d PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(game3d SYSTEM PRIVATE ${GAME3D_STB_INCLUDE_DIR})
target_link_libraries(game3d PRIVATE
    ${GAME3D_GLFW_TARGET}
    ${GAME3D_OPENGL_TARGET}
)

if(UNIX AND NOT APPLE)
    target_link_libraries(game3d PRIVATE m)
elseif(WIN32)
    target_link_libraries(game3d PRIVATE ws2_32)
endif()

if(MSVC)
    target_compile_options(game3d PRIVATE /W4 /permissive-)
elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(game3d PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(GAME3D_SANITIZERS)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(game3d PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(game3d PRIVATE -fsanitize=address,undefined)
    else()
        message(FATAL_ERROR "GAME3D_SANITIZERS requires GCC or Clang")
    endif()
endif()

set_target_properties(game3d PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS NO
)

set(_font_src ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/DejaVuSans.ttf)
set(_srv_src  ${CMAKE_CURRENT_SOURCE_DIR}/servers.txt)
if(NOT EXISTS ${_font_src})
    message(FATAL_ERROR "Interface font not found: ${_font_src}")
endif()
if(NOT EXISTS ${_srv_src})
    message(FATAL_ERROR "Server list template not found: ${_srv_src}")
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/assets/models)
    add_custom_command(TARGET game3d POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/assets/models"
                "$<TARGET_FILE_DIR:game3d>/assets/models"
        VERBATIM)
endif()

add_custom_command(TARGET game3d POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:game3d>/assets/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_font_src}" "$<TARGET_FILE_DIR:game3d>/assets/fonts/DejaVuSans.ttf"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_srv_src}" "$<TARGET_FILE_DIR:game3d>/servers.txt"
    VERBATIM)
