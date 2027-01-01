cmake_minimum_required(VERSION 3.18)
project(oblivion C CXX)
set(CMAKE_CXX_STANDARD 17)
# Each recompiled file needs 1-2 GB of RAM to compile; cap parallel jobs.
set(LB_GEN_JOBS 3 CACHE STRING "parallel compiles of recompiled code")
set_property(GLOBAL APPEND PROPERTY JOB_POOLS gen=${LB_GEN_JOBS})

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(SDL2)
# Keep source filenames in SDL diagnostics without embedding the builder's home.
target_compile_options(SDL2 PRIVATE "-ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}/SDL2=SDL2")
add_subdirectory(dxvk)
add_subdirectory(game)
add_subdirectory(drivers)
