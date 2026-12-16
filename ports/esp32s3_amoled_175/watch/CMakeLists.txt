# The watch of examples/watch on the Waveshare ESP32-S3-Touch-AMOLED-1.75. With ESP-IDF's environment:
#   idf.py -C ports/esp32s3_amoled_175/watch -B build/esp32s3-watch build flash monitor
cmake_minimum_required(VERSION 3.30)
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/../board)
set(COMPONENTS main)  # only what the watch needs: no Wi-Fi, no Bluetooth
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(watch)
