cmake_minimum_required(VERSION 3.27)
project(orbit-mouse-gesture LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(HYPRLAND REQUIRED IMPORTED_TARGET hyprland)

add_library(orbit_mouse_gesture SHARED main.cpp)

target_link_libraries(orbit_mouse_gesture PRIVATE PkgConfig::HYPRLAND)

set_target_properties(orbit_mouse_gesture PROPERTIES
    PREFIX ""
    OUTPUT_NAME "orbit_mouse_gesture"
)
