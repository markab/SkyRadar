# Where the shared code came from

SkyRadar is built to behave like [SigenStorPanel](https://github.com/markab/SigenStorPanel),
the same owner's energy panel for the same family of screens, and reuses its
platform code. These files were taken from SigenStorPanel at commit `7d116c8`
(firmware 0.2.7). The `PUCK_` prefix on their names is kept so that fixes can
be carried across in either direction.

Unchanged:

- `include/lv_conf.h`, `include/puck_lv_mem.h`, `src/psram_alloc.h`
- `src/display.h`, `src/display_dsi.*`, `src/display_rotation.*`
- `src/touch.h`, `src/touch_gt911.cpp`
- `src/presence_parse.*`, `src/button_gesture.*`, `src/screen_window.*`

Adapted:

- `src/ui/fonts/puck_font_*.c`, `tools/generate_fonts.sh` (the copyright sign added, for
  photographers' credits)
- `.github/workflows/ci.yml` (from `build.yml`), `tools/package_release.sh`,
  `web/installer/index.html`, `docs/RELEASING.md`: the release pipeline, for two boards
- `tools/vendor_installer_deps.sh` and what it mirrors, `web/installer/vendor/esp-web-tools/`
  ([ESP Web Tools](https://github.com/esphome/esp-web-tools) 10.4.0, Apache-2.0), unchanged

- `src/sim/sim_backend.*` (window title, a software renderer when there is no GPU)
- `src/board_crowpanel_90.h` (from the 10.1 inch board file), `src/board_config.h`
- `platformio.ini`
- `src/ui_panel/settings_sheet*.{h,cpp}`: the sheet, its kit, keypad, keyboard,
  WiFi picker and crash view. The Display, Sound, WiFi and Device pages work as
  they do there. The Screens, Data and Solar pages were removed and SkyRadar's
  Radar, Alerts and Data pages (`settings_sheet_radar.cpp`) added.
- `src/device/*`: WiFi, updates, sound, backlight and the room sensor.

## Reference only

[capsule-radar](https://github.com/socquique/capsule-radar) (PolyForm
Noncommercial) was read to learn which public ADS-B feeds exist and what they
return. No code, artwork or layout was copied from it.

## Data

- Coastline and country borders: [Natural Earth](https://www.naturalearthdata.com/) 1:50m, public domain.
- Airports and military airfields: [OurAirports](https://ourairports.com/data/), public domain.
- Live aircraft: [adsb.fi](https://adsb.fi/) and [adsb.lol](https://adsb.lol/).
- Routes: [adsbdb](https://www.adsbdb.com/).
- Photographs: [planespotters.net](https://www.planespotters.net/), each credited on screen to
  its photographer. Their terms: <https://www.planespotters.net/photo/api>.

## Third-party code

- `src/third_party/stb/stb_image.h`: [stb_image](https://github.com/nothings/stb) v2.34 by
  Sean Barrett and contributors, public domain (or MIT). Built for JPEG only. Unmodified.
