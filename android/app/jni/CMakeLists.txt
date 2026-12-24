cmake_minimum_required(VERSION 3.10)

project(FlappyBirdClone C CXX)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../..)

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(${ROOT}/third_party/SDL2-2.32.10 ${CMAKE_CURRENT_BINARY_DIR}/SDL2)

add_library(main SHARED
    ${ROOT}/FlappyBirdClone/FlappyBirdClone.cpp
    ${ROOT}/FlappyBirdClone/PointerInput.cpp
)

target_include_directories(main PRIVATE
    ${ROOT}/FlappyBirdClone
    ${ROOT}/third_party/stb
    ${ROOT}/third_party/miniaudio
)

target_compile_features(main PRIVATE cxx_std_17)
target_link_libraries(main PRIVATE SDL2main SDL2 dl log)
