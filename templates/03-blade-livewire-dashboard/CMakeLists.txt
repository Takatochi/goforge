cmake_minimum_required(VERSION 3.20)
project(goforge_blade_livewire_dashboard LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(GOFORGE_ENABLE_SQLITE OFF CACHE BOOL "" FORCE)

include(FetchContent)
FetchContent_Declare(
    goforge
    GIT_REPOSITORY https://github.com/Takatochi/goforge.git
    GIT_TAG        v1.0.0
)
FetchContent_MakeAvailable(goforge)

add_executable(blade_dashboard src/main.cpp)
target_link_libraries(blade_dashboard PRIVATE goforge::goforge)
