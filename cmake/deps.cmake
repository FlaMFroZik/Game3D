# Подключение зависимостей GLFW, stb_truetype и OpenGL.

find_package(glfw3 3.3 CONFIG QUIET)

if(TARGET glfw)
    set(GAME3D_GLFW_TARGET glfw)
elseif(TARGET glfw3::glfw)
    set(GAME3D_GLFW_TARGET glfw3::glfw)
elseif(GAME3D_FETCH_GLFW)
    include(FetchContent)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)

    if(UNIX AND NOT APPLE)
        include(${CMAKE_CURRENT_LIST_DIR}/glfw_linux.cmake)
    endif()

    FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG        3.4
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(glfw)
    set(GAME3D_GLFW_TARGET glfw)
else()
    game3d_install_hint(_hint glfw)
    message(FATAL_ERROR "GLFW 3.3+ was not found.\nGLFW:\n${_hint}")
endif()

if(GAME3D_FETCH_STB)
    include(FetchContent)
    FetchContent_Declare(
        stb
        GIT_REPOSITORY https://github.com/nothings/stb.git
        GIT_TAG        2c980bb59875b0d32144a71867fbdebb2f77cd20
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(stb)
    set(GAME3D_STB_INCLUDE_DIR ${stb_SOURCE_DIR})
else()
    set(GAME3D_STB_INCLUDE_DIR "" CACHE PATH
        "Directory with stb_truetype.h when GAME3D_FETCH_STB is OFF")
    if(NOT EXISTS ${GAME3D_STB_INCLUDE_DIR}/stb_truetype.h)
        message(FATAL_ERROR "stb_truetype.h not found in '${GAME3D_STB_INCLUDE_DIR}'.")
    endif()
endif()

find_package(OpenGL QUIET)
if(NOT OpenGL_FOUND)
    game3d_install_hint(_hint gl)
    message(FATAL_ERROR "OpenGL development files were not found.\nOpenGL:\n${_hint}")
endif()

if(TARGET OpenGL::GL)
    set(GAME3D_OPENGL_TARGET OpenGL::GL)
elseif(TARGET OpenGL::OpenGL)
    set(GAME3D_OPENGL_TARGET OpenGL::OpenGL)
else()
    message(FATAL_ERROR "CMake found OpenGL, but no linkable OpenGL target is available.")
endif()
