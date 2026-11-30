cmake_minimum_required(VERSION 3.30)
project(settings LANGUAGES C CXX)

include(FetchContent)
FetchContent_Declare(cppreflectui GIT_REPOSITORY https://github.com/CppReflectUI/CppReflectUI GIT_TAG main)
FetchContent_MakeAvailable(cppreflectui)

add_executable(app main.cpp)
target_link_libraries(app PRIVATE cppreflectui::cppreflectui)
cppreflectui_settings(app presets/microcontroller.json)  # one file for the whole program
