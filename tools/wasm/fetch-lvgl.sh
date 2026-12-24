#!/bin/sh
# LVGL v9.6.1, checked against the hash that cmake/lvgl.cmake pins.   fetch-lvgl.sh <dir>
set -eu
dir=$1
mkdir -p "$dir"
curl -fsSL --retry 3 -o "$dir/lvgl.tar.gz" https://github.com/lvgl/lvgl/archive/v9.6.1.tar.gz
echo "5ceff62b9d773b9c7b6e4f5ff062433c38283a5cc902ebff31dcc8ff19d9d7b8  $dir/lvgl.tar.gz" | sha256sum -c -
mkdir -p "$dir/src"
tar -xzf "$dir/lvgl.tar.gz" -C "$dir/src" --strip-components=1
