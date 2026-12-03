cmake_minimum_required(VERSION 3.20)
project(goforge_clean_arch_service LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    goforge
    GIT_REPOSITORY https://github.com/Takatochi/goforge.git
    GIT_TAG        v1.0.0
)
FetchContent_MakeAvailable(goforge)

add_executable(clean_service src/main.cpp)
target_include_directories(clean_service PRIVATE include)
target_link_libraries(clean_service PRIVATE goforge::goforge)
