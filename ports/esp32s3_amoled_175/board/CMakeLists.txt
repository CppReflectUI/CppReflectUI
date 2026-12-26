# The board as an ESP-IDF component: it brings CppReflectUI and LVGL with it, so a program requires only `board`.
idf_component_register(
  SRCS amoled_175.cpp phone.cpp ancs.cpp sound.cpp place.cpp place_text.cpp net.cpp card.cpp clock.cpp local_clock.cpp
       music.cpp mp3_file.cpp songs_in.cpp power.cpp steps.cpp flash.cpp calendar_link.cpp
  INCLUDE_DIRS include
  PRIV_REQUIRES esp_lcd esp_driver_spi esp_driver_i2c esp_driver_gpio esp_timer bt nvs_flash
                esp_driver_usb_serial_jtag esp_driver_i2s esp_wifi esp_netif esp_event esp_http_client mbedtls
                esp_driver_sdmmc sdmmc fatfs
                esphome__micro-mp3)

# LVGL's own CMake registers itself as an ESP-IDF component when it sees ESP_PLATFORM. Here it is the plain
# library that CppReflectUI configures, so the variable is off while CppReflectUI is added.
function(board_add_cppreflectui)
  set(ESP_PLATFORM OFF)
  set(CPPREFLECTUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  # Each page of crui::shown gets a block that the compiler sized, and LVGL builds the page in it: a page that
  # goes gives all its memory back at once. The blocks are part of the mounted tree (watch/main/linker.lf).
  set(CPPREFLECTUI_PAGE_MEMORY ON CACHE BOOL "" FORCE)
  # LVGL's own heap. Its default of 64 KB is too little for the watch's launcher, and LVGL does not survive that.
  set(CPPREFLECTUI_LVGL_HEAP_BYTES 110592 CACHE STRING "" FORCE)
  # LVGL's heap goes to the extra RAM: the chip's own RAM is then free for the radios, and the pages slide as
  # fast (measured 2026-12-16). It needs CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY, which the project sets.
  set(CPPREFLECTUI_LVGL_DEFINITIONS [[LV_ATTRIBUTE_LARGE_RAM_ARRAY=__attribute__((section(".ext_ram.bss")))]]
    CACHE STRING "" FORCE)
  add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../../.. cppreflectui EXCLUDE_FROM_ALL)
endfunction()
board_add_cppreflectui()
# The build fails for an allocation that known_allocations.txt does not list (cmake/check_allocations.cmake).
cppreflectui_allocation_sites(${COMPONENT_LIB} KNOWN known_allocations.txt)
target_link_libraries(${COMPONENT_LIB} PUBLIC cppreflectui::cppreflectui)
# Contracts stop the program at once, with no text kept for each check (cmake/arm/toolchain.cmake says why).
target_compile_options(${COMPONENT_LIB} PUBLIC -fcontract-evaluation-semantic=quick_enforce)
