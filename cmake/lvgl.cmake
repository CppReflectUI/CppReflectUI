# Adds a pinned LVGL as the target lvgl::lvgl.
# CPPREFLECTUI_LVGL_REF is a tag or a full commit sha.
# To build from a local checkout, set FETCHCONTENT_SOURCE_DIR_LVGL.
include(FetchContent)

set(CPPREFLECTUI_LVGL_REF "v9.6.1" CACHE STRING "LVGL tag or commit sha to build against")

# LVGL is configured from compile definitions, not from an lv_conf.h.
set(LV_CONF_SKIP ON CACHE BOOL "" FORCE)
set(LV_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG OFF CACHE BOOL "" FORCE)

# The pinned release is checked against the hash of its archive. Another tag or a sha is
# the user's choice and has no hash here.
set(CPPREFLECTUI_LVGL_V961_SHA256 "5ceff62b9d773b9c7b6e4f5ff062433c38283a5cc902ebff31dcc8ff19d9d7b8")
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")
  set(CPPREFLECTUI_LVGL_HASH URL_HASH SHA256=${CPPREFLECTUI_LVGL_V961_SHA256})
else()
  set(CPPREFLECTUI_LVGL_HASH "")
endif()

FetchContent_Declare(lvgl
  URL "https://github.com/lvgl/lvgl/archive/${CPPREFLECTUI_LVGL_REF}.tar.gz"
  ${CPPREFLECTUI_LVGL_HASH}
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(lvgl)

# LVGL's headers are system headers to us: our warning flags do not apply to them.
set_target_properties(lvgl PROPERTIES SYSTEM TRUE)

# crui::write_png draws a widget through LVGL's snapshot. A program that never calls
# it does not link that code.
target_compile_definitions(lvgl PUBLIC LV_USE_SNAPSHOT=1)

# LVGL's own heap. LVGL's default is 64 KB: enough for a small screen on a
# microcontroller, too little for a picture of a whole screen. So a build for the
# machine you work on gets 1 MB, and a cross build keeps LVGL's default.
set(CPPREFLECTUI_LVGL_HEAP_BYTES "" CACHE STRING
    "The size of LVGL's own heap in bytes; empty means 1 MB on a hosted build and LVGL's default on a cross build")
set(CPPREFLECTUI_HEAP "${CPPREFLECTUI_LVGL_HEAP_BYTES}")
if(NOT CPPREFLECTUI_HEAP AND CPPREFLECTUI_BUILD_TESTS)
  set(CPPREFLECTUI_HEAP 8388608)  # the tests draw screens of every size, the printer panel one of 772 x 504
elseif(NOT CPPREFLECTUI_HEAP AND NOT CMAKE_CROSSCOMPILING)
  set(CPPREFLECTUI_HEAP 1048576)
endif()
if(CPPREFLECTUI_HEAP)
  target_compile_definitions(lvgl PUBLIC LV_MEM_SIZE=${CPPREFLECTUI_HEAP})
endif()

# Page memory: LVGL allocates what a page of crui::shown builds in a block that the page's slot holds,
# and the rest in a shared pool of CPPREFLECTUI_LVGL_HEAP_BYTES (lib/page_memory/page_memory.cpp). The
# allocator is LVGL's custom one, and the shared pool is LVGL's TLSF, which the custom setting leaves out.
# Both replace LVGL's allocator with a custom one, and only one allocator can be LVGL's.
if(CPPREFLECTUI_PAGE_MEMORY AND CPPREFLECTUI_PROGRAM_HEAP)
  message(FATAL_ERROR "CPPREFLECTUI_PAGE_MEMORY and CPPREFLECTUI_PROGRAM_HEAP cannot both be ON: each puts its own allocator in LVGL's place. "
                      "Turn one of them off.")
endif()
option(CPPREFLECTUI_PAGE_MEMORY "Pages of crui::shown get a block of memory of their own, sized by the compiler" OFF)
if(CPPREFLECTUI_PAGE_MEMORY)
  target_compile_definitions(lvgl PUBLIC LV_USE_STDLIB_MALLOC=LV_STDLIB_CUSTOM LV_USE_TLSF=1)
  set(page_memory_source "${CMAKE_CURRENT_LIST_DIR}/../lib/page_memory/page_memory.cpp")
  target_sources(lvgl PRIVATE "${page_memory_source}")
  set_source_files_properties("${page_memory_source}" TARGET_DIRECTORY lvgl PROPERTIES
    COMPILE_OPTIONS "-std=c++26"
    INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/../include")

  # The sizes of LVGL's widget structs, which page blocks are summed from: a probe holds them as a text in its
  # object file, and a script writes them into a header of numbers. The lists of widgets are kept by hand.
  if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")
    set(page_sizes v9_6)
  elseif(CPPREFLECTUI_LVGL_REF STREQUAL "53819fe4fd3f3a767420743cbfdb2816f3928931")
    set(page_sizes v10)
  else()
    message(FATAL_ERROR "CPPREFLECTUI_PAGE_MEMORY: no list of widget sizes for LVGL ${CPPREFLECTUI_LVGL_REF}. "
                        "Compare lib/page_memory/page_sizes_*.cpp with its widgets and add the ref in cmake/lvgl.cmake.")
  endif()
  add_library(cppreflectui_page_sizes_probe OBJECT "${CMAKE_CURRENT_LIST_DIR}/../lib/page_memory/page_sizes_${page_sizes}.cpp")
  target_link_libraries(cppreflectui_page_sizes_probe PRIVATE lvgl)
  target_compile_options(cppreflectui_page_sizes_probe PRIVATE -std=c++26 -fno-lto)  # LTO would keep the text from the object
  set(page_sizes_header "${CMAKE_BINARY_DIR}/cppreflectui/page_sizes_values.hpp")
  add_custom_command(OUTPUT "${page_sizes_header}"
    COMMAND "${CMAKE_COMMAND}" "-DOBJECT=$<TARGET_OBJECTS:cppreflectui_page_sizes_probe>" "-DOUTPUT=${page_sizes_header}"
            -P "${CMAKE_CURRENT_LIST_DIR}/page_sizes.cmake"
    DEPENDS cppreflectui_page_sizes_probe "$<TARGET_OBJECTS:cppreflectui_page_sizes_probe>" "${CMAKE_CURRENT_LIST_DIR}/page_sizes.cmake"
    VERBATIM)
  add_custom_target(cppreflectui_page_sizes DEPENDS "${page_sizes_header}")
endif()

# The program gives LVGL its heap (crui::lvgl_heap): LVGL's allocator asks our function for
# its first pool and keeps no array of its own, and every C++ file sees the declaration, which
# is how crui/application.hpp knows the option is on.
if(CPPREFLECTUI_PROGRAM_HEAP)
  set(CPPREFLECTUI_HEAP_DIR "${CMAKE_CURRENT_LIST_DIR}/../lib/program_heap")
  target_sources(lvgl PRIVATE "${CPPREFLECTUI_HEAP_DIR}/crui_lvgl_heap.c")
  target_include_directories(lvgl SYSTEM PUBLIC "$<BUILD_INTERFACE:${CPPREFLECTUI_HEAP_DIR}>")
  target_compile_definitions(lvgl PUBLIC LV_MEM_POOL_INCLUDE="crui_lvgl_heap.h" LV_MEM_POOL_ALLOC=crui_lvgl_pool)
  target_compile_options(lvgl PUBLIC "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include crui_lvgl_heap.h>")
endif()

# Fonts that the device draws from a TrueType file (crui::scaled_font). LVGL's TinyTTF
# adds code and uses the heap, so a program asks for it.
if(CPPREFLECTUI_TTF OR CPPREFLECTUI_BUILD_TESTS)
  target_compile_definitions(lvgl PUBLIC LV_USE_TINY_TTF=1)
endif()

# Pictures kept as files and decoded on the device (crui::encoded_image). Each decoder
# adds code and uses the heap, so a program asks for it. LVGL's JPEG decoder reads a
# file in memory through its memory file system, which gets the drive letter M. The
# tests compare screenshots with the PNG decoder.
if(CPPREFLECTUI_PNG OR CPPREFLECTUI_BUILD_TESTS)
  target_compile_definitions(lvgl PUBLIC LV_USE_LODEPNG=1)
endif()
if(CPPREFLECTUI_JPEG OR CPPREFLECTUI_BUILD_TESTS)
  target_compile_definitions(lvgl PUBLIC LV_USE_TJPGD=1 LV_USE_FS_MEMFS=1 LV_FS_MEMFS_LETTER=77)
endif()

# LVGL's default theme costs 2532 bytes of heap on the first display, and crui::display
# puts a theme of ours on top of it. A program with a complete theme of its own asks for
# it to go. LVGL then falls back to its simple and its mono theme, so those go too. The
# widgets have no look except that theme's.
if(CPPREFLECTUI_NO_DEFAULT_THEME)
  target_compile_definitions(lvgl PUBLIC LV_USE_THEME_DEFAULT=0 LV_USE_THEME_SIMPLE=0 LV_USE_THEME_MONO=0)
endif()

# Any other LVGL setting, as LVGL names it: -DCPPREFLECTUI_LVGL_DEFINITIONS="LV_USE_LOG=1;LV_COLOR_DEPTH=32".
set(CPPREFLECTUI_LVGL_DEFINITIONS "" CACHE STRING "More compile definitions for LVGL, as LVGL names them")
if(CPPREFLECTUI_LVGL_DEFINITIONS)
  target_compile_definitions(lvgl PUBLIC ${CPPREFLECTUI_LVGL_DEFINITIONS})
endif()

# The tests render headless and compare screenshots.
if(CPPREFLECTUI_BUILD_TESTS)
  target_compile_definitions(lvgl PUBLIC
    LV_USE_TEST=1 LV_USE_TEST_SCREENSHOT_COMPARE=1
    LV_USE_LOG=1 LV_LOG_PRINTF=1 LV_LOG_LEVEL=LV_LOG_LEVEL_WARN
    LV_USE_FS_STDIO=1 LV_FS_STDIO_LETTER=65
    LV_TEST_SCREENSHOT_CREATE_REFERENCE_IMAGE=$<BOOL:${CPPREFLECTUI_UPDATE_REFERENCES}>)
endif()

# mp-units gives application values their units (120 * km / h). CppReflectUI's headers do
# not include it: they accept any quantity of its shape. CPPREFLECTUI_UNITS fetches it and
# links it to CppReflectUI, so a project needs no lines of its own for it. The tests fetch
# it and link it themselves, which keeps the headers honest.
if(CPPREFLECTUI_UNITS OR CPPREFLECTUI_BUILD_TESTS)
  set(MP_UNITS_API_CONTRACTS NONE CACHE STRING "" FORCE)
  set(MP_UNITS_API_STD_FORMAT TRUE CACHE STRING "" FORCE)
  set(MP_UNITS_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(mp-units
    URL "https://github.com/mpusz/mp-units/archive/refs/tags/v2.5.0.tar.gz"
    URL_HASH SHA256=a6bd48bee699f11f0ed5b04b8c5006d15f76e6d898e058db3880554d2e47a400
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR src
    EXCLUDE_FROM_ALL
    SYSTEM)
  FetchContent_MakeAvailable(mp-units)
endif()
