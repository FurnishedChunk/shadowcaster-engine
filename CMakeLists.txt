cmake_minimum_required(VERSION 3.16)
project(shadowcaster_engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL2 REQUIRED)

add_executable(scengine
    src/main.cpp
    src/lib_archive.cpp
    src/tilemap.cpp
    src/raycaster.cpp
    src/resource_pack.cpp
    src/rle0.cpp
    src/assets.cpp
    src/doors.cpp
    src/sprites.cpp
    src/items.cpp
    src/player.cpp
    src/hud.cpp
    src/sky.cpp
    src/controls.cpp
    src/lights.cpp
    src/menu.cpp
    src/crashlog.cpp
)

target_link_libraries(scengine PRIVATE SDL2::SDL2 SDL2::SDL2main)

if(MSVC)
    target_compile_options(scengine PRIVATE /W4 /utf-8)
else()
    target_compile_options(scengine PRIVATE -Wall -Wextra -Wpedantic)
endif()
