cmake_minimum_required(VERSION 3.20)
project(MultiverseRevival VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- Dependencies (downloaded into build/_deps, never committed) ---
include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL2
    URL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz)
FetchContent_MakeAvailable(SDL2)

# --- Engine: reusable code (grows per subsystem) ---
add_library(mvr_engine STATIC
    engine/core/GameLoop.cpp
    engine/platform/Window.cpp
)
target_include_directories(mvr_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mvr_engine PUBLIC SDL2::SDL2-static)

# --- App: the single executable (Play / Editor / Settings modes) ---
add_executable(MultiverseRevival app/main.cpp)
target_link_libraries(MultiverseRevival PRIVATE mvr_engine SDL2::SDL2main)
if(WIN32)
    set_target_properties(MultiverseRevival PROPERTIES WIN32_EXECUTABLE ON)
    if(MINGW)
        target_link_options(MultiverseRevival PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endif()
if(APPLE)
    set_target_properties(MultiverseRevival PROPERTIES MACOSX_BUNDLE ON)
endif()
