# Desktop simulator build, for machines without PlatformIO (and for CI).
# `pio run -e sim` builds the same sources; this file only saves needing it.
#
#   tools/fetch_deps.sh            # LVGL 8.4.0 and ArduinoJson into .deps/
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
#   build/skyradar-sim             # needs SDL2 and libcurl
cmake_minimum_required(VERSION 3.16)
project(skyradar_sim C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)
find_package(CURL REQUIRED)

file(GLOB_RECURSE LVGL_SRC ${CMAKE_SOURCE_DIR}/.deps/lvgl/src/*.c)
add_library(lvgl STATIC ${LVGL_SRC})
target_include_directories(lvgl PUBLIC include .deps/lvgl .deps/lvgl/src ${SDL2_INCLUDE_DIRS})
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE)
target_compile_options(lvgl PRIVATE -w)

file(GLOB APP_SRC src/core/*.cpp src/ui/*.cpp src/ui/fonts/*.c src/ui_panel/*.cpp src/sim/*.cpp src/*.cpp)
list(FILTER APP_SRC EXCLUDE REGEX "src/(main|display_dsi|touch_gt911)\\.cpp$")
add_executable(skyradar-sim ${APP_SRC})
target_include_directories(skyradar-sim PRIVATE include src src/ui .deps/ArduinoJson/src ${SDL2_INCLUDE_DIRS})
target_compile_definitions(skyradar-sim PRIVATE SDL_MAIN_HANDLED)
target_compile_options(skyradar-sim PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
target_link_libraries(skyradar-sim PRIVATE lvgl ${SDL2_LIBRARIES} CURL::libcurl m)
