#!/usr/bin/env bash
# Builds the watch for the Waveshare ESP32-S3-Touch-AMOLED-1.75 and prints the sizes of its
# sections, from which the size probes of the board are read (tools/compile_cost.py).
#
#   . $IDF_PATH/export.sh && tools/esp32s3-run.sh [build directory]     default: build/esp32s3-watch
#
# It fails when the image holds a sample text that is not known (the build's own check, said again here so
# that the log names the known hits), when the build changed the project's dependencies.lock: the components
# are the pinned ones, and when the program's data takes more of the chip's own RAM than the project's
# own_ram_budget says, and when the interrupt handler of the panel's bus is not in the chip's own RAM: a frame
# then takes longer to reach the panel than the panel takes to show one. It builds the test image of the
# journeys too (WATCH_SCENARIOS), into "<build directory>-scenarios".
set -euo pipefail

cd "$(dirname "$0")/.."
project=ports/esp32s3_amoled_175/watch
build="${1:-build/esp32s3-watch}"

idf.py -C "${project}" -B "${build}" build
grep -q '^CONFIG_SPI_MASTER_ISR_IN_IRAM=y$' "${project}/sdkconfig" || {
  echo "CONFIG_SPI_MASTER_ISR_IN_IRAM is off: a setting of ${project}/sdkconfig.defaults took it away" >&2
  exit 1
}
git diff --exit-code -- "${project}/dependencies.lock"
xtensa-esp32s3-elf-size -A "${build}/watch.elf"
python3 tools/check_no_text.py "${build}/watch.elf" --forbidden "${build}/sample_texts.txt" --whole \
  --known "${project}/known_sample_texts.txt"
xtensa-esp32s3-elf-size -A "${build}/watch.elf" | python3 tools/section_budget.py --budget "${project}/own_ram_budget" .dram0.data .dram0.bss
# The test image, which runs the watch's journeys on the board at the console line g: nothing here has a
# board, so the build is the check that the journeys still compile and link for it.
idf.py -C "${project}" -B "${build}-scenarios" -DWATCH_SCENARIOS=ON build
git diff --exit-code -- "${project}/dependencies.lock"
