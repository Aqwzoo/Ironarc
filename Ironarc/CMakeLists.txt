cmake_minimum_required(VERSION 3.16)
project(ironarc_physics_duel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(raylib 4.5 QUIET)
if(NOT raylib_FOUND)
    include(FetchContent)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 5.5
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(raylib)
endif()

add_executable(ironarc src/main.cpp)
target_include_directories(ironarc PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(ironarc PRIVATE raylib)

if(MSVC)
    target_compile_options(ironarc PRIVATE /W4 /O2 /permissive-)
else()
    target_compile_options(ironarc PRIVATE -Wall -Wextra -Wpedantic -O2)
endif()

if(APPLE)
    target_link_libraries(ironarc PRIVATE
        "-framework IOKit"
        "-framework Cocoa"
        "-framework OpenGL"
    )
endif()

add_custom_command(TARGET ironarc POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/levels.json"
        "$<TARGET_FILE_DIR:ironarc>/levels.json"
)
