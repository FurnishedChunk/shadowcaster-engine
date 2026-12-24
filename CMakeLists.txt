cmake_minimum_required(VERSION 3.16)
project(shadowcaster_engine CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(SDL2 CONFIG REQUIRED)
add_executable(scengine
    src/main.cpp src/lib_archive.cpp src/castr.cpp src/level.cpp
    src/anim.cpp src/render.cpp src/player.cpp
    src/events.cpp src/floor_events.cpp src/collide.cpp src/door.cpp src/debug_menu.cpp src/console.cpp
    src/sprites.cpp src/monsters.cpp src/monsters_ai.cpp src/objects.cpp src/hud.cpp src/items.cpp src/stats.cpp src/scripts.cpp src/script_motion.cpp src/morph_picture.cpp src/book_text.cpp src/level_state.cpp
    src/movie.cpp src/swing.cpp)
target_link_libraries(scengine PRIVATE SDL2::SDL2 SDL2::SDL2main)
if(MSVC)
    target_compile_options(scengine PRIVATE /W4 /utf-8)
else()
    target_compile_options(scengine PRIVATE -Wall -Wextra)
endif()
