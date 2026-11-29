cmake_minimum_required(VERSION 3.30)
project(lvgl26 VERSION 0.1.0 LANGUAGES C CXX)

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_VERSION VERSION_LESS 16.2)
  message(FATAL_ERROR "lvgl26 needs GCC 16.2 or newer (C++26 reflection). Found "
                      "${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}.")
endif()

option(LVGL26_BUILD_TESTS "Build the lvgl26 tests" ${PROJECT_IS_TOP_LEVEL})
option(LVGL26_BUILD_WINDOW_EXAMPLES "Build the examples that open a window (needs SDL2)" OFF)
option(LVGL26_BUILD_MCU_EXAMPLE "Build the slice for a microcontroller (preset arm-m4)" OFF)
option(LVGL26_PNG "Build LVGL with its PNG decoder, for PNG files decoded on the device (lv::encoded_image)" OFF)
option(LVGL26_JPEG "Build LVGL with its JPEG decoder, for JPEG files decoded on the device (lv::encoded_image)" OFF)
option(LVGL26_TTF "Build LVGL with TinyTTF, for fonts drawn on the device (lv::scaled_font)" OFF)
option(LVGL26_NO_DEFAULT_THEME "Build LVGL without its own themes (default, simple, mono): 2.5 KB less heap on a microcontroller. Give the display a theme of your own (lv::theme)" OFF)
option(LVGL26_SIGNAL_TYPE "Build lvgl26::signal_type, Signal's fonts drawn once in a library (lv/signal_fonts.hpp)" OFF)
option(LVGL26_UNITS "Fetch mp-units and link it to lvgl26, for values with a unit" OFF)
option(LVGL26_UPDATE_REFERENCES "Let the tests write missing reference screenshots" OFF)

# lvgl26 has no C++ modules. CMake would still scan every C++ source for them and pass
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

add_library(lvgl26 INTERFACE)
add_library(lvgl26::lvgl26 ALIAS lvgl26)
target_include_directories(lvgl26 INTERFACE include)
target_compile_features(lvgl26 INTERFACE cxx_std_26)
# Designated initializers leave most members of a props struct out on purpose.
target_compile_options(lvgl26 INTERFACE -freflection -Wno-missing-field-initializers)
# lvgl26 reads LVGL's headers as text with #embed (see include/lv/detail/angle_docs.hpp).
# GCC looks for an embedded file in its embed directories, not in the include path.
target_compile_options(lvgl26 INTERFACE
  "$<LIST:TRANSFORM,$<TARGET_PROPERTY:lvgl::lvgl,INTERFACE_INCLUDE_DIRECTORIES>,PREPEND,--embed-dir=>")
# A contract check keeps the file it is written in (std::source_location), so a program names the headers of
# lvgl26 by the path they were built from: the home directory of whoever built the firmware ended up in it, and
# two builds of one source in two places differed. The map names them "lvgl26/include/lv/...". Only the macro
# form: the paths of debug information and of coverage stay real, for debuggers and gcovr.
target_compile_options(lvgl26 INTERFACE "-fmacro-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}/include/=lvgl26/include/")

# Signal's token files where a project's resolver document names them, lvgl26/signal/ in the build tree of the
# project, whether lvgl26 is its own project, a subdirectory or fetched (docs/tokens.md, lv::resolved_tokens).
foreach(mode IN ITEMS day dark)
  configure_file(include/lv/signal/${mode}.json ${CMAKE_BINARY_DIR}/lvgl26/signal/${mode}.json COPYONLY)
endforeach()
# stdc++exp holds GCC's default contract violation handler.
target_link_libraries(lvgl26 INTERFACE lvgl::lvgl stdc++exp)
if(LVGL26_UNITS)
  target_link_libraries(lvgl26 INTERFACE mp-units::mp-units)
endif()

# Signal's fonts, drawn once in a library of their own. The tests build it.
if(LVGL26_SIGNAL_TYPE OR LVGL26_BUILD_TESTS)
  add_subdirectory(lib/signal_type)
  lvgl26_skip_analyzer(lib/signal_type)
endif()

if(LVGL26_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(LVGL26_BUILD_TESTS OR LVGL26_BUILD_WINDOW_EXAMPLES)
  add_subdirectory(examples/ports/slint/printer)
  lvgl26_skip_analyzer(examples/ports/slint/printer)
endif()

if(LVGL26_BUILD_TESTS OR LVGL26_BUILD_WINDOW_EXAMPLES)
  add_subdirectory(examples/bounce)
  lvgl26_skip_analyzer(examples/bounce)
endif()

# The coffee machine of the tutorial: a program for each step, with mp-units for its values.
if(LVGL26_BUILD_TESTS AND TARGET mp-units::mp-units)
  add_subdirectory(examples/coffee)
  lvgl26_skip_analyzer(examples/coffee)
endif()

# The Qt Design Studio port counts speeds with mp-units.
if(TARGET mp-units::mp-units)
  add_subdirectory(examples/ports/qt/treadmill)
  lvgl26_skip_analyzer(examples/ports/qt/treadmill)
endif()

if(LVGL26_BUILD_WINDOW_EXAMPLES)
  add_subdirectory(examples/window)
endif()

if(LVGL26_BUILD_MCU_EXAMPLE)
  add_subdirectory(examples/mcu)
endif()
