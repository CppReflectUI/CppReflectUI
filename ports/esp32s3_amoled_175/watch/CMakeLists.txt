# The watch of examples/watch on the Waveshare ESP32-S3-Touch-AMOLED-1.75. With ESP-IDF's environment:
#   idf.py -C ports/esp32s3_amoled_175/watch -B build/esp32s3-watch build flash monitor
cmake_minimum_required(VERSION 3.30)
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/../board)
set(COMPONENTS main)  # only what the watch needs: no Wi-Fi, no Bluetooth
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(watch)
# The image holds no sample text of the watch (cmake/forbid_text.cmake): the list is written from the
# sources, and the hits that are not fixed yet are in known_sample_texts.txt.
set(watch ${CMAKE_CURRENT_LIST_DIR}/../../../examples/watch)
include(${watch}/sample_texts.cmake)
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(sample_texts ${CMAKE_BINARY_DIR}/sample_texts.txt)
set(list_sample_texts ${CMAKE_CURRENT_LIST_DIR}/../../../tools/list_sample_texts.py)
file(GLOB_RECURSE said CONFIGURE_DEPENDS ${watch}/*.cpp ${watch}/*.hpp ${watch_port}/watch/main/*.?pp
     ${watch_port}/board/*.?pp)
add_custom_command(
  OUTPUT ${sample_texts}
  COMMAND Python3::Interpreter ${list_sample_texts} --out ${sample_texts} ${watch_sample_text_arguments}
  DEPENDS ${said} ${list_sample_texts}
  VERBATIM)
if(NOT WATCH_SCENARIOS)  # the test image says the sentences of its scenarios
  cppreflectui_forbid_text(${CMAKE_PROJECT_NAME}.elf ${sample_texts} WHOLE KNOWN known_sample_texts.txt)
endif()
