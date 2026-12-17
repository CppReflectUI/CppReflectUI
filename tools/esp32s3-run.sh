#!/usr/bin/env bash
# Builds the watch for the Waveshare ESP32-S3-Touch-AMOLED-1.75 and prints the sizes of its
# sections, from which the size probes of the board are read (tools/compile_cost.py).
#
#   . $IDF_PATH/export.sh && tools/esp32s3-run.sh [build directory]     default: build/esp32s3-watch
#
# It fails when the build changed the project's dependencies.lock: the components are the pinned ones.
set -euo pipefail

cd "$(dirname "$0")/.."
project=ports/esp32s3_amoled_175/watch
build="${1:-build/esp32s3-watch}"

idf.py -C "${project}" -B "${build}" build
git diff --exit-code -- "${project}/dependencies.lock"
xtensa-esp32s3-elf-size -A "${build}/watch.elf"
