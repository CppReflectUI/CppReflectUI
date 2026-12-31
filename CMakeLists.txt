cmake_minimum_required(VERSION 3.30)
project(cppreflectui VERSION 0.3.0 LANGUAGES C CXX)

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_VERSION VERSION_LESS 16.2)
  message(FATAL_ERROR "CppReflectUI needs GCC 16.2 or newer (C++26 reflection). Found "
                      "${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}.")
endif()

option(CPPREFLECTUI_BUILD_TESTS "Build the CppReflectUI tests" ${PROJECT_IS_TOP_LEVEL})
option(CPPREFLECTUI_BUILD_WINDOW_EXAMPLES "Build the examples that open a window (needs SDL2)" OFF)
option(CPPREFLECTUI_BUILD_MCU_EXAMPLE "Build the slice for a microcontroller (preset arm-m4)" OFF)
option(CPPREFLECTUI_PNG "Build LVGL with its PNG decoder, for PNG files decoded on the device (crui::encoded_image)" OFF)
option(CPPREFLECTUI_JPEG "Build LVGL with its JPEG decoder, for JPEG files decoded on the device (crui::encoded_image)" OFF)
option(CPPREFLECTUI_TTF "Build LVGL with TinyTTF, for fonts drawn on the device (crui::scaled_font)" OFF)
option(CPPREFLECTUI_PROGRAM_HEAP "LVGL takes its heap from the program: crui::application app{{.heap = heap}} with a crui::lvgl_heap, which a board places in external RAM. LVGL then keeps no heap of its own" OFF)
option(CPPREFLECTUI_NO_DEFAULT_THEME "Build LVGL without its own themes (default, simple, mono): 2.5 KB less heap on a microcontroller. Give the display a theme of your own (crui::theme)" OFF)
option(CPPREFLECTUI_SIGNAL_TYPE "Build cppreflectui::signal_type, Signal's fonts drawn once in a library (crui/signal_fonts.hpp)" OFF)
option(CPPREFLECTUI_UNITS "Fetch mp-units and link it to CppReflectUI, for values with a unit" OFF)
option(CPPREFLECTUI_UPDATE_REFERENCES "Let the tests write missing reference screenshots" OFF)

# CppReflectUI has no C++ modules. CMake would still scan every C++ source for them and pass
# -fmodules-ts with a module mapper to the compiler, and ccache refuses to cache such a
# call. A target that gets modules turns the scan on for itself with its CXX_SCAN_FOR_MODULES
# property.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(cmake/quality.cmake)
include(cmake/lvgl.cmake)
include(cmake/editor.cmake)
include(cmake/settings.cmake)
include(cmake/check_includes.cmake)
include(cmake/check_fonts.cmake)
include(cmake/forbid_text.cmake)
include(cmake/check_allocations.cmake)
include(cmake/scenario_report.cmake)
include(cmake/features.cmake)
include(cmake/manual.cmake)
include(cmake/scenario_tests.cmake)

add_library(cppreflectui INTERFACE)
add_library(cppreflectui::cppreflectui ALIAS cppreflectui)
target_include_directories(cppreflectui INTERFACE include)
target_compile_features(cppreflectui INTERFACE cxx_std_26)
# Designated initializers leave most members of a props struct out on purpose.
target_compile_options(cppreflectui INTERFACE -freflection -Wno-missing-field-initializers)
# CppReflectUI reads LVGL's headers as text with #embed (see include/crui/detail/angle_docs.hpp).
# GCC looks for an embedded file in its embed directories, not in the include path.
target_compile_options(cppreflectui INTERFACE
  "$<LIST:TRANSFORM,$<TARGET_PROPERTY:lvgl::lvgl,INTERFACE_INCLUDE_DIRECTORIES>,PREPEND,--embed-dir=>")
# A contract check keeps the file it is written in (std::source_location), so a program names the headers of
# CppReflectUI by the path they were built from: the home directory of whoever built the firmware ended up in it, and
# two builds of one source in two places differed. The map names them "cppreflectui/include/crui/...". Only the macro
# form: the paths of debug information and of coverage stay real, for debuggers and gcovr.
target_compile_options(cppreflectui INTERFACE "-fmacro-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}/include/=cppreflectui/include/")

# Signal's token files where a project's resolver document names them, cppreflectui/signal/ in the build tree of the
# project, whether CppReflectUI is its own project, a subdirectory or fetched (docs/tokens.md, crui::resolved_tokens).
foreach(mode IN ITEMS day dark)
  configure_file(include/crui/signal/${mode}.json ${CMAKE_BINARY_DIR}/cppreflectui/signal/${mode}.json COPYONLY)
endforeach()
# What CMake's options change in a type reaches the headers through one header that every C++ file
# includes first (crui::built_with in include/crui/config.hpp); without an option that changes a
# type, there is no such header and the defaults hold.
if(CPPREFLECTUI_PAGE_MEMORY)
  configure_file(cmake/build_options.hpp.in ${CMAKE_BINARY_DIR}/cppreflectui/build_options.hpp @ONLY)
  target_compile_options(cppreflectui INTERFACE
    "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include \"${CMAKE_BINARY_DIR}/cppreflectui/build_options.hpp\">")
  add_dependencies(cppreflectui cppreflectui_page_sizes)  # the header of sizes is there before a file reads it
endif()

# stdc++exp holds GCC's default contract violation handler.
target_link_libraries(cppreflectui INTERFACE lvgl::lvgl stdc++exp)
if(CPPREFLECTUI_UNITS)
  target_link_libraries(cppreflectui INTERFACE mp-units::mp-units)
endif()

# Signal's fonts, drawn once in a library of their own. The tests build it.
if(CPPREFLECTUI_SIGNAL_TYPE OR CPPREFLECTUI_BUILD_TESTS)
  add_subdirectory(lib/signal_type)
  cppreflectui_skip_analyzer(lib/signal_type)
endif()

if(CPPREFLECTUI_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(CPPREFLECTUI_BUILD_TESTS OR CPPREFLECTUI_BUILD_WINDOW_EXAMPLES)
  add_subdirectory(examples/ports/slint/printer)
  cppreflectui_skip_analyzer(examples/ports/slint/printer)
endif()

if(CPPREFLECTUI_BUILD_TESTS OR CPPREFLECTUI_BUILD_WINDOW_EXAMPLES)
  add_subdirectory(examples/bounce)
  cppreflectui_skip_analyzer(examples/bounce)
endif()

# The coffee machine of the tutorial: a program for each step, with mp-units for its values.
if(CPPREFLECTUI_BUILD_TESTS AND TARGET mp-units::mp-units)
  add_subdirectory(examples/coffee)
  cppreflectui_skip_analyzer(examples/coffee)
endif()

# The watch on a round display: turned by a bezel and moved by a finger.
if(CPPREFLECTUI_BUILD_TESTS OR CPPREFLECTUI_BUILD_WINDOW_EXAMPLES)
  add_subdirectory(examples/watch)
  cppreflectui_skip_analyzer(examples/watch)
endif()

# The Qt Design Studio port counts speeds with mp-units.
if(TARGET mp-units::mp-units)
  add_subdirectory(examples/ports/qt/treadmill)
  cppreflectui_skip_analyzer(examples/ports/qt/treadmill)
endif()

if(CPPREFLECTUI_BUILD_WINDOW_EXAMPLES)
  add_subdirectory(examples/window)
endif()

if(CPPREFLECTUI_BUILD_MCU_EXAMPLE)
  add_subdirectory(examples/mcu)
endif()
