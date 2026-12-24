#!/usr/bin/env bash
# Installs the watch on the Waveshare ESP32-S3-Touch-AMOLED-1.75 and checks that it started.
#
#   . $IDF_PATH/export.sh && tools/esp32s3-install.sh <serial port> [build directory]     default: build/esp32s3-watch
#
# Before it writes: the program's data must leave the chip's own RAM what the radios need (tools/section_budget.py,
# the project's own_ram_budget). It writes the application only, never the bootloader or the settings. After it: the
# watch says how it started as a scenario, and tools/scenario_report.py fails for a part that did not start, for too
# little free RAM, and for a watch that never said its result.
set -euo pipefail

cd "$(dirname "$0")/.."
project=ports/esp32s3_amoled_175/watch
port="${1:?the serial port of the board}"
build="${2:-build/esp32s3-watch}"
# The watch says its start within about three seconds; a restart loop never does.
seconds=25

idf.py -C "${project}" -B "${build}" build
xtensa-esp32s3-elf-size -A "${build}/watch.elf" | python3 tools/section_budget.py --budget "${project}/own_ram_budget" .dram0.data .dram0.bss
idf.py -C "${project}" -B "${build}" -p "${port}" app-flash
python3 tools/scenario_report.py --check --port "${port}" --restart --until start --seconds "${seconds}"
