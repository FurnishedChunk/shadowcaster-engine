cmake_minimum_required(VERSION 3.16)
project(ShadowCasterEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SCENGINE_TESTS "Build the test programs in tests/" OFF)
option(SCENGINE_DEBUG_SKIP_DATA_CHECK "Skip the startup data checks (debug builds only)" OFF)

find_package(SDL2 REQUIRED)

set(ENGINE_CORE_SOURCES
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
    src/thrown.cpp
    src/crashlog.cpp
)

add_executable(scengine
    src/main.cpp
    ${ENGINE_CORE_SOURCES}
)

target_link_libraries(scengine PRIVATE SDL2::SDL2 SDL2::SDL2main)

if(SCENGINE_DEBUG_SKIP_DATA_CHECK)
    target_compile_definitions(scengine PRIVATE SCENGINE_DEBUG_SKIP_DATA_CHECK=1)
endif()

if(MSVC)
    target_compile_options(scengine PRIVATE /W4 /utf-8)
else()
    target_compile_options(scengine PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(SCENGINE_TESTS)
    enable_testing()
    add_executable(thrown_test tests/thrown_test.cpp ${ENGINE_CORE_SOURCES})
    target_include_directories(thrown_test PRIVATE src)
    add_test(NAME thrown_test COMMAND thrown_test)
endif()
