# The container of the nightly build of ports/esp32s3_amoled_175: ESP-IDF at one commit, with the
# ESP32-S3 tools that commit names, GCC 16.2 among them. ESP-IDF's tools.json pins each tool by
# SHA-256. The commit is the one the port was built and run with (docs/targets.md). The steps are
# those of ESP-IDF's own tools/docker/Dockerfile, for one chip.
#
# The base is the gcc:16 of the other CI images: its CMake is new enough for CppReflectUI (3.30),
# which the CMake of ESP-IDF's usual Ubuntu is not. The components that the port uses are not in the
# image: each build downloads them, pinned by the project's dependencies.lock.
# The build context is the repository root:  docker build -f .github/ci-image/esp32s3/Dockerfile .
FROM gcc:16@sha256:5c2f83335c97e233c80d2bc754bd5c46b2d9c32f236a765a4ac40a59f216c064

RUN apt-get update \
 && apt-get install -y --no-install-recommends bison ca-certificates cmake curl flex git gperf libffi-dev \
      libusb-1.0-0-dev ninja-build python3 python3-venv unzip wget xz-utils \
 && rm -rf /var/lib/apt/lists/* \
 && ln -s /usr/bin/python3 /usr/local/bin/python

ARG IDF_COMMIT=5b795ce66ff460733a2b44a0c0dae1172a8222a3
ENV IDF_PATH=/opt/esp/idf
ENV IDF_TOOLS_PATH=/opt/esp
# The Python packages are installed once, here: a job does not fetch the constraints again.
ENV IDF_PYTHON_CHECK_CONSTRAINTS=no

# A job runs with a HOME of its own, so the safe directory is the system's.
RUN git init -q "$IDF_PATH" && cd "$IDF_PATH" \
 && git remote add origin https://github.com/espressif/esp-idf.git \
 && git fetch -q --depth 1 origin "$IDF_COMMIT" \
 && git checkout -q --detach FETCH_HEAD \
 && git submodule update -q --init --recursive --depth 1 \
 && git config --system --add safe.directory '*'

RUN "$IDF_PATH/tools/idf_tools.py" --non-interactive install required --targets=esp32s3 \
 && "$IDF_PATH/tools/idf_tools.py" --non-interactive install-python-env \
 && rm -rf "$IDF_TOOLS_PATH/dist"

# The image is no use without that compiler.
RUN bash -c '. "$IDF_PATH/export.sh" > /dev/null && xtensa-esp32s3-elf-gcc --version | head -n 1 | tee /dev/stderr | grep -q "16\.2\.0"'
