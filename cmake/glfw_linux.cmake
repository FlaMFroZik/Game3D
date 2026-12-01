# Проверка заголовков X11 и Wayland для сборки скачанного GLFW 3.4 на Linux.

if(NOT GAME3D_GLFW_WAYLAND MATCHES "^(AUTO|ON|OFF)$")
    message(FATAL_ERROR "GAME3D_GLFW_WAYLAND must be AUTO, ON or OFF.")
endif()

set(GAME3D_WAYLAND_FOUND FALSE)
find_program(GAME3D_WAYLAND_SCANNER NAMES wayland-scanner)
find_package(PkgConfig QUIET)
if(GAME3D_WAYLAND_SCANNER AND PKG_CONFIG_FOUND)
    pkg_check_modules(GAME3D_WAYLAND QUIET
        wayland-client>=0.2.7 wayland-cursor>=0.2.7
        wayland-egl>=0.2.7 xkbcommon>=0.5.0)
endif()

set(GAME3D_X11_MISSING "")
find_package(X11 QUIET)
foreach(_check IN ITEMS
        "x11:X11_X11_INCLUDE_PATH" "xrandr:X11_Xrandr_INCLUDE_PATH"
        "xinerama:X11_Xinerama_INCLUDE_PATH" "xkb:X11_Xkb_INCLUDE_PATH"
        "xcursor:X11_Xcursor_INCLUDE_PATH" "xi:X11_Xi_INCLUDE_PATH"
        "xext:X11_Xshape_INCLUDE_PATH")
    string(REPLACE ":" ";" _parts "${_check}")
    list(GET _parts 0 _role)
    list(GET _parts 1 _variable)
    if(NOT ${_variable})
        game3d_library_label(${_role} _label)
        list(APPEND GAME3D_X11_MISSING "${_label}")
    endif()
endforeach()

if(GAME3D_X11_MISSING)
    set(GAME3D_X11_FOUND FALSE)
    if(X11_FOUND)
        list(JOIN GAME3D_X11_MISSING ", " _x11_missing)
        set(GAME3D_X11_MISSING_NOTE "Не хватает заголовков X11: ${_x11_missing}.\n")
    else()
        set(GAME3D_X11_MISSING_NOTE "")
    endif()
else()
    set(GAME3D_X11_FOUND TRUE)
    set(GAME3D_X11_MISSING_NOTE "")
endif()

set(GAME3D_BUILD_X11 ${GAME3D_X11_FOUND})
if(GAME3D_GLFW_WAYLAND STREQUAL "AUTO")
    set(GAME3D_BUILD_WAYLAND ${GAME3D_WAYLAND_FOUND})
elseif(GAME3D_GLFW_WAYLAND)
    set(GAME3D_BUILD_WAYLAND TRUE)
else()
    set(GAME3D_BUILD_WAYLAND FALSE)
    set(GAME3D_BUILD_X11 TRUE)
endif()

game3d_install_hint(GAME3D_HINT_X11 x11 xkb xrandr xinerama xcursor xi xext gl)
game3d_install_hint(GAME3D_HINT_WAYLAND wayland xkbcommon gl)

if(GAME3D_GLFW_WAYLAND STREQUAL "ON" AND NOT GAME3D_WAYLAND_FOUND)
    message(FATAL_ERROR "Wayland development files not found.\nWayland:\n${GAME3D_HINT_WAYLAND}")
elseif(GAME3D_GLFW_WAYLAND STREQUAL "OFF" AND NOT GAME3D_X11_FOUND)
    message(FATAL_ERROR "X11 development files not found.\n${GAME3D_X11_MISSING_NOTE}X11:\n${GAME3D_HINT_X11}")
elseif(NOT GAME3D_BUILD_X11 AND NOT GAME3D_BUILD_WAYLAND)
    message(FATAL_ERROR "Neither X11 nor Wayland development files found.\n"
        "${GAME3D_X11_MISSING_NOTE}X11:\n${GAME3D_HINT_X11}\nWayland:\n${GAME3D_HINT_WAYLAND}")
endif()

set(GLFW_BUILD_X11 ${GAME3D_BUILD_X11} CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND ${GAME3D_BUILD_WAYLAND} CACHE BOOL "" FORCE)
