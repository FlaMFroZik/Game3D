# Имена пакетов разработки и готовые команды установки под дистрибутив.

function(game3d_packages OUT_VAR)
    if(GAME3D_DISTRO STREQUAL "fedora")
        set(_known "x11=libX11-devel" "xkb=libX11-devel" "xrandr=libXrandr-devel"
            "xinerama=libXinerama-devel" "xcursor=libXcursor-devel" "xi=libXi-devel"
            "xext=libXext-devel" "gl=mesa-libGL-devel" "glfw=glfw-devel"
            "wayland=wayland-devel" "xkbcommon=libxkbcommon-devel")
    elseif(GAME3D_DISTRO STREQUAL "debian")
        set(_known "x11=libx11-dev" "xkb=libx11-dev" "xrandr=libxrandr-dev"
            "xinerama=libxinerama-dev" "xcursor=libxcursor-dev" "xi=libxi-dev"
            "xext=libxext-dev" "gl=libgl1-mesa-dev" "glfw=libglfw3-dev"
            "wayland=libwayland-dev" "xkbcommon=libxkbcommon-dev")
    elseif(GAME3D_DISTRO STREQUAL "arch")
        set(_known "x11=libx11" "xkb=libx11" "xrandr=libxrandr"
            "xinerama=libxinerama" "xcursor=libxcursor" "xi=libxi"
            "xext=libxext" "gl=mesa" "glfw=glfw" "wayland=wayland"
            "xkbcommon=libxkbcommon")
    elseif(GAME3D_DISTRO STREQUAL "suse")
        set(_known "x11=libX11-devel" "xkb=libX11-devel" "xrandr=libXrandr-devel"
            "xinerama=libXinerama-devel" "xcursor=libXcursor-devel" "xi=libXi-devel"
            "xext=libXext-devel" "gl=Mesa-libGL-devel" "glfw=glfw-devel"
            "wayland=wayland-devel" "xkbcommon=libxkbcommon-devel")
    else()
        set(_known "")
    endif()

    set(_packages "")
    foreach(_role IN LISTS ARGN)
        foreach(_entry IN LISTS _known)
            if(_entry MATCHES "^${_role}=(.*)$")
                list(APPEND _packages "${CMAKE_MATCH_1}")
            endif()
        endforeach()
    endforeach()
    list(REMOVE_DUPLICATES _packages)
    set(${OUT_VAR} "${_packages}" PARENT_SCOPE)
endfunction()

function(game3d_install_hint OUT_VAR)
    game3d_packages(_packages ${ARGN})
    if(NOT _packages)
        set(_labels "")
        foreach(_role IN LISTS ARGN)
            game3d_library_label(${_role} _label)
            list(APPEND _labels "${_label}")
        endforeach()
        list(JOIN _labels ", " _list)
        set(${OUT_VAR} "    нужны пакеты разработки: ${_list}\n" PARENT_SCOPE)
        return()
    endif()

    string(REPLACE ";" " " _list "${_packages}")
    if(GAME3D_DISTRO STREQUAL "fedora")
        if(GAME3D_OSTREE AND NOT GAME3D_CONTAINER)
            string(CONCAT _text
                "    sudo rpm-ostree install ${_list}\n"
                "    systemctl reboot\n"
                "    toolbox create -c game3d && toolbox enter -c game3d\n"
                "    sudo dnf install -y cmake gcc ${_list}\n")
        else()
            set(_text "    sudo dnf install -y ${_list}\n")
        endif()
    elseif(GAME3D_DISTRO STREQUAL "debian")
        set(_text "    sudo apt install -y ${_list}\n")
    elseif(GAME3D_DISTRO STREQUAL "arch")
        set(_text "    sudo pacman -S --needed ${_list}\n")
    elseif(GAME3D_DISTRO STREQUAL "suse")
        set(_text "    sudo zypper install -y ${_list}\n")
    else()
        set(_text "")
    endif()
    set(${OUT_VAR} "${_text}" PARENT_SCOPE)
endfunction()
