# Сборка Game3D

Требуется:

- CMake 3.20 или новее;
- компилятор C11 — GCC/Clang на Linux или Visual Studio 2022+ на Windows;
- OpenGL (на Linux — пакет разработки и драйвер видеокарты);
- доступ к github.com, если GLFW и stb не установлены в системе (CMake скачает их сам).

Текст в меню рисуется шрифтом `assets/fonts/DejaVuSans.ttf` из репозитория —
CMake копирует его к собранной игре автоматически.

## Linux

```sh
cmake -S . -B build
cmake --build build --config Release
```

Пакеты разработки, если их ещё нет:

```sh
# Debian/Ubuntu
sudo apt install xorg-dev libglu1-mesa-dev
# Fedora
sudo dnf install libX11-devel libXrandr-devel libXinerama-devel \
                 libXcursor-devel libXi-devel libXext-devel mesa-libGL-devel
# Arch
sudo pacman -S --needed libx11 libxrandr libxinerama libxcursor libxi libxext mesa
```

CMake определяет дистрибутив по `/etc/os-release` и при нехватке заголовков
печатает готовую команду установки.

### Fedora Atomic: Silverblue, Kinoite, Bazzite

```sh
# 1. Слоями в образ системы (нужна перезагрузка):
sudo rpm-ostree install libX11-devel libXrandr-devel libXinerama-devel \
     libXcursor-devel libXi-devel libXext-devel mesa-libGL-devel
systemctl reboot

# 2. Или в контейнере toolbox:
toolbox create -c game3d && toolbox enter -c game3d
sudo dnf install -y cmake gcc libX11-devel libXrandr-devel libXinerama-devel \
     libXcursor-devel libXi-devel libXext-devel mesa-libGL-devel
cmake -S . -B build && cmake --build build --config Release
```

### Бэкенд окна: X11 или Wayland

CMake проверяет установленные заголовки заранее и включает в GLFW 3.4 доступный
бэкенд:

- есть X11 (`Xlib`, `Xrandr`, `Xinerama`, `Xkb`, `Xcursor`, `XInput2`, `Xshape`) — X11;
- есть Wayland (`wayland-scanner`, `wayland-client`, `wayland-cursor`, `wayland-egl`, `xkbcommon`) — Wayland;
- есть оба — собираются оба.

Выбор можно задать вручную: `-DGAME3D_GLFW_WAYLAND=ON` или `-DGAME3D_GLFW_WAYLAND=OFF`
(по умолчанию `AUTO`).

## Windows

Откройте **Developer PowerShell for VS** и выполните:

```powershell
cmake -S . -B build
cmake --build build --config Release
```
