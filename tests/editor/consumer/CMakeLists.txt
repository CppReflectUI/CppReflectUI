# A project that uses CppReflectUI and turns editor support on, as docs/editor-support.md
# tells a reader to. The test editor_support configures a copy of it.
cmake_minimum_required(VERSION 3.30)
project(editor_consumer LANGUAGES C CXX)

include(FetchContent)
set(CPPREFLECTUI_UNITS ON)
FetchContent_Declare(cppreflectui GIT_REPOSITORY https://github.com/CppReflectUI/CppReflectUI GIT_TAG main)
FetchContent_MakeAvailable(cppreflectui)

add_executable(app main.cpp)
target_link_libraries(app PRIVATE cppreflectui::cppreflectui)

# A second program, with a design token file next to it.
add_executable(themed theme.cpp)
target_link_libraries(themed PRIVATE cppreflectui::cppreflectui)

cppreflectui_editor_support()
