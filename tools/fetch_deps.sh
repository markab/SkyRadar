#!/usr/bin/env bash
# Fetches the two libraries the CMake simulator build needs, at the versions
# platformio.ini pins. PlatformIO builds fetch their own and ignore .deps/.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
mkdir -p "${root}/.deps"
cd "${root}/.deps"
[ -d lvgl ] || git clone --depth 1 -b v8.4.0 https://github.com/lvgl/lvgl
[ -d ArduinoJson ] || git clone --depth 1 -b v7.4.2 https://github.com/bblanchon/ArduinoJson
