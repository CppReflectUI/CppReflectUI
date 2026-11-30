cmake_minimum_required(VERSION 3.30)
project(quick_start LANGUAGES C CXX)

include(FetchContent)
set(CPPREFLECTUI_UNITS ON)  # CppReflectUI brings mp-units, for values with a unit
FetchContent_Declare(cppreflectui GIT_REPOSITORY https://github.com/CppReflectUI/CppReflectUI GIT_TAG main)
FetchContent_MakeAvailable(cppreflectui)

add_executable(quick_start main.cpp)
target_link_libraries(quick_start PRIVATE cppreflectui::cppreflectui)
