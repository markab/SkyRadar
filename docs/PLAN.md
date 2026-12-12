# SkyRadar project plan

SkyRadar is firmware for the Elecrow CrowPanel Advanced 9" ESP32-P4 (1024x600 landscape IPS,
capacitive touch). It shows live ADS-B aircraft around a home location, taken from free online
community feeds, on a radar scope with a list of aircraft beside it.

Status of this document: this is the design, written on 2026-12-12 before anything was built.
The simulator and the firmware now exist; [`STATUS.md`](STATUS.md) says how far the build has
got, what was measured since, and where it departs from what is written here. Every statement
below about the 9-inch hardware is still **to verify**: the board has not arrived.

Companion documents:

- [`STATUS.md`](STATUS.md): what is built and checked so far.
- [`BRINGUP.md`](BRINGUP.md): the day-one hardware checklist.
- [`board_crowpanel_90.h.draft`](board_crowpanel_90.h.draft): the draft board header.
- [`mocks/index.html`](mocks/index.html): click-through mock-ups of every screen; images in
  `docs/mocks/img/`. The generator's sources are in the `mocks/` directory at the root of the
  repository (see [`../mocks/README.md`](../mocks/README.md)); its output is in `docs/mocks/`.

Reference projects, named throughout:

- **SigenStorPanel**: the owner's own firmware for the 10.1-inch sibling board, at commit
  `7d116c8` (version 0.2.7). It is the model for the platform, the settings sheet, the set-up
  flow and the visual language. Code is carried over from it.
- **capsule-radar**: a third-party aircraft radar for small round displays. It is a source of
  ideas and field experience only. Its licence is PolyForm Noncommercial 1.0.0, so **no code,
  generated data header or asset is copied from it**, and the clean-room rule of section 9.3
  applies to the modules closest to it.

---

## 1. Goal and scope

### 1.1 What version 1 does

| # | Feature | Summary |
|---|---|---|
| 1 | Radar scope | North-up scope centred on Home with labelled range rings, a faint coastline and country borders, airport markers with IATA codes and an optional slow sweep. |
| 2 | Aircraft list | A permanent panel beside the scope listing aircraft nearest first, with distance and bearing, altitude and climb or descent. |
| 3 | Lookup and picture | Tapping an aircraft on the scope or in the list opens a detail card: photograph with credit, registration, type, operator, route and live figures. |
| 4 | Tracking mode | Pressing Track shows only that aircraft with the track line SkyRadar has recorded for it, live telemetry and an altitude profile, until it leaves coverage or tracking is stopped. |
| 5 | Military aircraft alert | When a military aircraft comes within a chosen range: a red banner, a pulsing edge bar and a distinctive sound. |
| 6 | Emergency squawk alert | The same treatment, at higher priority, for squawk 7500, 7600 or 7700. |
| 7 | Settings on the glass | A settings sheet that works like SigenStorPanel's: Display, Sound, Radar, Alerts, WiFi, Data, Device. |
| 8 | Room sensor ("radar on/off") | The optional mmWave presence sensor turns the backlight off when the room is empty, exactly as in SigenStorPanel. |
| 9 | First-boot set-up on the glass | Choose a Wi-Fi network, type its password, enter the home latitude and longitude. No captive portal, no phone needed. |
| 10 | Updates | Over-the-air update from GitHub Pages, checked on request or automatically, installed only when the user asks; a browser installer for the first flash. |
| 11 | Desktop simulator | The whole user interface and all logic run in an SDL window with mock traffic, and produce the screenshots for the documentation. |

### 1.2 Explicit non-goals for version 1

| Not in v1 | Reason |
|---|---|
| Web configuration page | SigenStorPanel has no web server and everything is done on the glass. Whether a web page (for example a map to pick the home location) is wanted later is an open question (section 10). |
| The "Screens" page and auto-cycle | SigenStorPanel's page for showing, hiding and cycling its data screens is dropped: SkyRadar has one main screen whose right panel changes state, so there is nothing to cycle. |
| The flight's whole history | The feeds give the present position only. A track line covers what SkyRadar itself has received (5.5). |
| Weather layers (rain radar, satellite, forecast) | Outside the request. |
| Raster map tiles | Tile servers need keys or have usage policies a public firmware cannot meet, web tiles do not suit a nm-ranged polar scope, and a vector base map is enough. |
| Airline logos | No clean, free, licensed source was found, and logos are trade marks. The airline name is shown as text. |
| Watch list (alerts for chosen callsigns or registrations) | Phase 2. The Alerts page shows the row as "later". |
| Microphone, camera, microSD, LoRa socket, battery gauge | Present on the board, not needed. |
| Receiving ADS-B directly (a 1090 MHz receiver) | Not possible on this board's sockets; SkyRadar uses online feeds only. |
| OpenSky and ADS-B Exchange as sources | OpenSky is slow, needs per-device OAuth secrets and a second parser, and lacks registration, type and the military flag. ADS-B Exchange's personal tier is paid and too slow. |

---

## 2. Hardware

Full detail and evidence are in the hardware research; the essentials follow. **None of it has
been seen on the 9-inch board.**

### 2.1 The board

| Item | Value | Status |
|---|---|---|
| SoC | ESP32-P4NRW32: dual-core RISC-V up to 400 MHz, no radio | from Elecrow's readme and schematic |
| Flash / PSRAM | 16 MB / 32 MB (in-package, hex mode) | to verify on the unit |
| Display | 9.0" IPS, 1024x600, MIPI-DSI with 2 data lanes, driver EK79007, RGB565 | to verify that the Espressif EK79007 init table lights this glass |
| Pixel density | about 132 ppi (the 10.1" is about 117 ppi), so everything is about 11 % smaller physically | computed |
| Touch | GT911 capacitive, 5-point, I2C on GPIO45/46, reset GPIO40, interrupt GPIO42 | address (0x5D or 0x14) and orientation to verify |
| Wi-Fi | ESP32-C6-MINI-1 co-processor over 4-bit SDIO with esp-hosted; 2.4 GHz only; reset on GPIO32 | C6 firmware version to verify |
| Sound | Two speaker sockets; amplifier enable on GPIO30, active low | path depends on revision (2.2) |
| Backlight | PWM on GPIO31 at 30 kHz | lowest usable duty to verify |
| Buttons | RESET; BOOT on GPIO35 (by schematic); no power key, no PMIC | reading BOOT after boot to verify |
| Serial and flashing | "UART" USB-C port through a CH340K bridge to UART0, 115200 baud, upload at 460800 | as on the 10.1" |
| Room sensor socket | J2 "UART1": GPIO48 receive, GPIO47 transmit, 3.3 V | same as the 10.1" |
| Power | 5 V 2 A supply | draw to verify (the 10.1" measured 8 to 10 W with the screen on) |

### 2.2 The revision fork: V1.x versus V2.0

The 9-inch board exists in revisions V1.0 to V1.3 and V2.0. **Which revision the owner's unit is,
is to verify**; V2.0 is marked "latest", so it is likely. The two generations are not the same for
firmware:

| Difference | V1.1 / V1.2 / V1.3 | V2.0 | Effect on SkyRadar |
|---|---|---|---|
| Chip revision | below v3 | v3.x ("P4 V3.2") | `board = esp32-p4` versus `board = esp32-p4_r3`. Whether pioarduino 55.03.38-1 ships a working `esp32-p4_r3` with esp-hosted pin setting, and whether one binary can serve both revisions, are to verify. Until proven otherwise the plan assumes **two build environments and two OTA slugs**. |
| Speaker path | I2S straight into two NS4168 amplifiers, no codec, no MCLK | I2S into an ES8311 codec (I2C 0x18, MCLK on GPIO24), then an NS4263B amplifier | The sound module has a board-level switch: "I2S direct" or "ES8311 + MCLK". The ES8311 set-up is written from the datasheet or Espressif's Apache-2.0 `esp_codec_dev`, not copied from Elecrow. |
| J7 header | IO2 on pin 9, IO3 on pin 11 | pin 9 is GND, IO2 on pin 11, IO3 on pin 13; GPIO25 leaves the header | Only matters if the room sensor is wired to J7 instead of socket J2. |
| Extra I2C devices | none | ES8311 0x18, ES7210 0x41, PCF8563 real-time clock (0x51, datasheet value, to verify) | The microphones and the clock chip are not used in v1. |
| I2C pull-up supply (P4 LDO channel 4) | default state is adequate on the 10.1" (rev v1.3 chip) | unknown on a rev v3.x chip | If the boot I2C scan is empty, acquire LDO4 at 3300 mV. |

A V1.0 board (1-bit SDIO) is not supported.

### 2.3 What carries over unchanged from the owner's 10.1-inch board

A 9-inch V1.x board is, for firmware, electrically the same board as the owner's 10.1-inch V1.2:
the P4 pin maps differ only in net names. These items are identical in Elecrow's sources and
start from SigenStorPanel's proven values:

- Resolution 1024x600, so no layout, font or draw-buffer change.
- DSI link: 2 lanes, 1000 Mbps, 51 MHz pixel clock, horizontal 70/160/160, vertical 10/23/21,
  panel reset GPIO41, DSI PHY on LDO channel 3 at 2500 mV. Fallback if unstable: 900 Mbps and a
  vertical front porch of 12.
- Backlight PWM GPIO31 (GPIO29 is driven high as on the 10.1" and is probably a no-op).
- Touch pins and the "probe both addresses" approach.
- SDIO pins CLK 18, CMD 19, D0..D3 = 17, 16, 15, 14, and the C6 reset on GPIO32 (not the core's
  default GPIO54, which was the biggest bring-up trap on the 10.1").
- The room sensor on socket J2, the serial bridge, the microSD pins, and the 20-line LVGL draw
  buffer (kept small because esp-hosted needs contiguous internal DMA RAM).
- Speaker pins (LRCLK 21, BCLK 22, DOUT 23, enable 30 active low); on V1.x the whole speaker
  profile.

### 2.4 Bring-up

The full day-one checklist, with a record sheet and fallbacks, is [`BRINGUP.md`](BRINGUP.md).
The draft header is [`board_crowpanel_90.h.draft`](board_crowpanel_90.h.draft). Milestone M1
(section 8) is complete when the checklist is worked through and the header's "to verify" notes
are replaced with dated confirmations.

Because 132 ppi makes everything about 11 % smaller than on the 10.1", the design rule is touch
targets of at least 56 px (about 10.8 mm). The pages carried from SigenStorPanel hold controls
that are drawn smaller than that: switches 34 px high, buttons about 44 to 48 px high (Forget,
Check now, Rename, the new Test buttons), saved-network rows 48 px, the time steppers. The
resolution is fixed now: **the drawing stays identical to SigenStorPanel, and every control
below 56 px gets an extended click area** (LVGL's `ext_click_area`) so that its touch target
reaches 56 px, as SigenStorPanel already does for sliders (+18 px) and round buttons (+16 px).
Where two extended areas would overlap, the row spacing wins and the areas are split at the
midpoint. M2 checks the result on the real glass.

---

## 3. Architecture

### 3.1 Toolchain: exactly as SigenStorPanel

| Item | Value |
|---|---|
| Build system | PlatformIO with a device environment per board revision and a `sim` environment |
| Platform | pioarduino `55.03.38-1` (Arduino-ESP32 3.3.8), pinned by URL. 3.3.x is needed for `WiFi.setPins()` and esp-hosted 2.x |
| Framework | `arduino`, C++17 (`-std=gnu++17`) |
| Board | `esp32-p4` (V1.x) or `esp32-p4_r3` (V2.0); flash overridden to 16 MB with `default_16MB.csv` (two application slots of about 6.5 MB and a core dump partition, per SigenStorPanel's comments; exact table contents to verify) |
| Graphics | LVGL **8.4.0** (not 9), RGB565, custom memory hooks that place LVGL's pool in PSRAM |
| Display driver | GFX Library for Arduino 1.6.8 (`Arduino_DSI_Display`, which ships the EK79007 init table) |
| Touch | SensorLib 0.4.1 (`TouchDrvGT911`) |
| JSON | ArduinoJson 7 |
| Wi-Fi provisioning | none: networks are chosen on the touchscreen |
| Fonts | Montserrat Medium subsets at 14/18/20/24/28/32/48/52 px generated with `lv_font_conv`. SkyRadar regenerates them with its own glyph range: the SigenStorPanel range plus Latin-1 Supplement and Latin Extended-A (for place and operator names such as Zürich and Kraków), plus the arrows U+2192, U+2191 and U+2193 **if the TTF contains them (to verify at M2; `lv_font_conv` does not fail on an absent glyph)**. If it does not, the arrows are drawn as line primitives like every other symbol. Text from lookups goes through a folding step first (4.5) |
| Simulator | `platform = native`, SDL2 and libcurl, the same LVGL configuration and sources |

Proposed build environments (names are placeholders until the board revision is known):

| Environment | Board | Define | OTA slug |
|---|---|---|---|
| `panel90` | `esp32-p4` | none | `panel-9.0` |
| `panel90v2` | `esp32-p4_r3` | `BOARD_CROWPANEL_90_V2` | `panel-9.0-v2` |
| `sim` | native | none | none |

Only the environment for the owner's actual unit is built and tested until a second revision is
to hand; the other stays in the file, clearly marked untested.

### 3.2 The Arduino-free rule

Everything the simulator must compile lives outside `src/device/` and includes no Arduino
header. Only `src/main.cpp`, `src/display_dsi.cpp`, `src/touch_gt911.cpp` and `src/device/` may
touch Arduino, Wi-Fi, NVS, I2S or FreeRTOS. This is the rule that lets the SDL simulator run
all of the user interface and all of the logic (parser, aircraft store, geometry, pacing, alert
engine, settings sheet), and it is what makes `--selftest` and `--shot` possible. Pure logic
takes the time as a parameter (`now_ms`) and never reads a clock itself, so it can be tested on
a host.

The settings sheet keeps SigenStorPanel's contract: it knows nothing about NVS, Wi-Fi or tasks.
State is pushed in with setter functions and user actions come back as non-blocking callbacks.

### 3.3 Module map

**Carried over from SigenStorPanel at `7d116c8` nearly verbatim** (product strings, NVS
namespaces, URLs and the board header change; logic does not):

| Module | Purpose |
|---|---|
| `platformio.ini`, `include/lv_conf.h`, `include/puck_lv_mem.h`, `src/psram_alloc.h` | Toolchain and memory configuration |
| `src/board_config.h` plus a new `src/board_crowpanel_90.h` | One header holds every pin and tunable |
| `src/display.h`, `src/display_dsi.{h,cpp}`, `src/touch.h`, `src/touch_gt911.cpp`, `src/display_rotation.*` | DSI panel, backlight, touch, 0/180 degree rotation |
| `src/device/net.{h,cpp}` | Wi-Fi manager: esp-hosted pin set-up, up to five saved networks, strongest-in-range join, safe restart |
| `src/device/updater.{h,cpp}`, `updater_progress.h` | Manifest check and install from GitHub Pages |
| `src/device/sound.{h,cpp}` | Tone synthesiser on its own task (cue table replaced; ES8311 path added for V2.0) |
| `src/device/presence.{h,cpp}`, `src/presence_parse.{h,cpp}` | Room sensor |
| `src/device/crash_report.{h,cpp}`, `src/device/fetch_result.h`, `src/device/power.*` | Crash details, fetch result taxonomy, power shim |
| `src/button_gesture.*`, `src/screen_window.*` | BOOT-key gestures, overnight window |
| `src/ui/theme.h` (structure), `src/ui/fonts/`, `src/ui/qr_block.*`, `src/ui/format.*` | Theme, fonts, QR widget, formatting helpers |
| `src/ui_panel/settings_sheet*.cpp`, `settings_sheet_kit.cpp`, `settings_sheet_keypad.cpp`, `edge_bar.*`, `banner.h`, `pill.*` | Sheet shell, controls kit, network picker, join panel and keyboard, numeric keypad, entry screen, edge bar, banner, pill |
| `src/sim/sim_backend.{h,cpp}`, `src/sim/live_source.{h,cpp}` | SDL backend and the libcurl "live" poller |
| `tools/package_release.sh`, `decode_crash.sh`, `generate_fonts.sh`, `vendor_installer_deps.sh`, `.github/workflows/build.yml`, `web/installer/`, `docs/RELEASING.md` | Packaging, crash decoding, fonts, installer, CI, release notes |

The `PUCK_` prefix is kept inside carried files for now so that fixes can be compared with
SigenStorPanel; new SkyRadar code uses `sky_` and `SKY_` names. The source commit and each
file's class (verbatim, adapted) are recorded in `UPSTREAM.md`.

**Same shape, new content** (the skeleton is reused, the body is rewritten):

| Module | What is kept | What is new |
|---|---|---|
| `src/main.cpp` | Boot order, loop, dim and sleep schedule, banner priority, generation-based refresh | Aircraft plumbing; a time zone source of its own (3.7) |
| `src/device/poller.{h,cpp}` | One task, one mutex, generation counter, wake flag, `updater_service()` in the loop | A slimmer ADS-B loop: feed poll, then pending lookups, then update check |
| `src/device/settings.{h,cpp}`, `settings_bridge.{h,cpp}` | Typed keys, write-on-release, restart-required bar | New namespace and keys (3.6) |
| Settings pages | Display, WiFi and Device pages as they are | Sound cue list; new Radar, Alerts and Data pages; "Screens" and "Solar" pages dropped (1.2) |
| `src/device/buttons.*` | Gesture wiring, BOOT held 5 s restarts | Short press steps the range; held 2 s returns to the main screen (5.7) |
| `src/sim/main.cpp`, `selftest.cpp` | Fixtures, keys, `--shot`, `--selftest` | Aircraft content |
| `tools/make_fixtures.py`, `test/fixtures/` | The pattern | Aircraft fixtures |

**New for SkyRadar** (all Arduino-free unless marked "device"):

| Module | Responsibility |
|---|---|
| Provider table and pacing (`feed_providers`, `host_pacing`) | Host, path template, HTTP quirks and minimum gap per provider; one pacing state machine **per host**, with injected time, through which every request of every kind passes (4.2) |
| Feed client (device) | HTTPS GET into a PSRAM buffer, on the network task, over the one persistent feed connection (4.8); inflates gzip if the providers honour it |
| Parser (`feed_parse`) | ArduinoJson with a field filter over the buffered body; every field optional; produces plain aircraft records |
| Aircraft store (`aircraft_store`) | Table keyed by ICAO hex; merge of each poll; expiry; trails stored as latitude, longitude, altitude and time; dead reckoning between polls; filters and the nearest-first ordering |
| Geometry (`geo`) | Haversine distance, initial bearing, destination point, north-up polar projection, compass words, unit conversion |
| Radar renderer (`radar_view`) | Cached background layer, custom-drawn aircraft layer, label de-cluttering, hit testing, partial invalidation |
| List (`aircraft_list`) | The right-hand list, rows updated in place |
| Detail and tracking panels | The right panel's other two states |
| Lookup client (device) and cache (`lookup_cache`) | Route, metadata and photo-reference requests; session caches including negative results; the text-folding step for names |
| Set-up location panel | The "Where are you?" step: **a new widget built from the carried controls kit** (two fields, digits, sign and Next keys), not SigenStorPanel's 440 px keypad modal. The Data page's latitude and longitude rows do use the carried modal |
| Photo pipeline (`photo`) | Download to PSRAM, baseline or progressive decode, hand an RGB565 image to LVGL |
| Alert engine (`alert_engine`) | Military, emergency and new-aircraft rules, memory, priority, repeat (section 6) |
| Base-map data (`basemap_coast`, `basemap_airports`) | Build-time generated coastline and airport tables with our own generator scripts |

### 3.4 Threading

| Thread | Core / priority / stack | Does | Never does |
|---|---|---|---|
| Arduino `loop()` (the UI loop) | core 1 | LVGL, touch, BOOT key, room-sensor UART, the non-blocking Wi-Fi state machine, settings bridge, dim and sleep schedule, dead-reckoning ticks, alert presentation | Any network or TLS work |
| Network task | core 0, priority 3, 16 KB stack (SigenStorPanel's figures) | **All** HTTPS: feed poll, follow request for a selected or tracked aircraft, route and metadata lookups, photo download and decode, update check and install, in that order of precedence. A feed poll that is due always goes before the next queued lookup | Touch LVGL |
| Sound task | core 1, priority 4, 4 KB stack | Synthesises cues to I2S from a short queue | |

Rules carried from SigenStorPanel:

- **One network task, and never two TLS sessions at once.** Internal RAM is the scarce resource
  on this platform (TLS handshakes and esp-hosted both need large contiguous internal blocks).
  The feed connection is kept alive between polls and is closed on purpose before any other
  host is contacted; the full connection policy is in section 4.8.
- **Mutex snapshot.** One mutex guards the shared aircraft snapshot and the feed status. It is
  held only long enough to swap or copy; each publish bumps a generation counter, and the UI
  loop rewrites LVGL objects only when a generation changes.
- UI-to-network requests are flags (`wake`, `lookup pending`, `check for update`); the work
  happens on the network task.
- HTTPS preconditions: Wi-Fi connected and the clock set (NTP, UTC). TLS validation fails on an
  unset clock and looks like a refused connection, so the "Setting the clock..." banner stays.
- Every deliberate restart goes through `net_restart()`, which shuts Wi-Fi down first so that
  the C6 is left clean.

### 3.5 Memory

| Item | Where | Size | Note |
|---|---|---|---|
| LVGL draw buffer | internal DMA RAM | 20 lines = 40 KB | Carried over; lent to PSRAM during an install |
| LVGL pool | PSRAM first, internal fallback | as SigenStorPanel | The simulator's fixed 512 KB pool is the gauge; `--shot` prints usage |
| Panel framebuffer | PSRAM | 1.2 MB | Owned by the DSI driver |
| Feed body buffer | PSRAM | twice the largest body measured at M1; 1.5 MB until then | The 250 nm body is estimated at 0.7 to 1.0 MB uncompressed (to verify). The body never lands in internal RAM (`writeToStream()` into the PSRAM buffer, which also de-chunks). A body that would overflow the buffer is a defined result, not a parse error (below) |
| Parsed JSON document | PSRAM, custom allocator | bounded by the filter | `DeserializationOption::Filter` keeps only the fields in section 4.4 |
| Aircraft store | PSRAM | up to 512 aircraft | Capped as described below: alert-relevant, selected and tracked aircraft are always kept |
| Trails | PSRAM | 64 points per aircraft; up to 2,048 for the tracked aircraft | Latitude, longitude, altitude, time. A point is stored at most every 5 s whatever the poll interval, so 64 points are a little over 5 minutes and 2,048 points nearly 3 hours |
| Scope background cache | PSRAM | 600 x 600 x 2 = 720 KB | Section 5.8 |
| Photo | PSRAM | JPEG capped at about 200 KB; decoded image at most 376 x 212 x 2 = 160 KB | One photo held at a time, with its source and photographer |
| Base map | flash | coastline a few hundred KB to about 2 MB; airports about 150 to 250 KB | Against application slots of about 6.5 MB |

Bulk-read-then-parse is chosen over parsing the socket stream: it avoids the per-byte stream
cost and the chunked-encoding trap that capsule-radar documents, and 32 MB of PSRAM makes it
affordable. Failure logs always include free internal heap and the largest free block.

**The store cap never hides an alert.** The plan's own estimate is 1,000 to 1,500 aircraft in a
250 nm query round London (to verify), far more than 512. So the cap is applied while parsing,
in this order:

1. For every record, before any cap, the parser evaluates the alert predicates (`dbFlags` bit 0;
   squawk 7500, 7600 or 7700) and checks the hex against the selected aircraft, the tracked
   aircraft and the alert memory (6.2).
2. Records that match any of those are **always retained**, however far away they are.
3. The cap applies only to the remainder, nearest first.

A selftest fixture holds more than 512 entries with its military entry the farthest of all, and
a second with the selected aircraft the farthest.

**A body larger than the buffer** is its own result, "body too large": reading stops at the cap
and the connection is closed; the result is not a transport failure and **does not cause
fail-over** (the other provider would return the same body); the query radius is stepped down
to the next lower range step for following polls (never below the displayed range, with the
"Within" widening dropped first) and the event is shown in the Data page's failures row. A body
that ends early for any other reason fails to parse and counts as a transport failure. Both
cases have selftest fixtures.

Caches (routes, metadata, photo references) live in PSRAM for the session, **not in NVS**: a
route cache in the settings partition can fill it and break every settings write.

### 3.6 Settings keys

Main NVS namespace: **`skyradar`**. Wi-Fi credentials stay in a namespace of their own,
`skyradarwifi` (keys `n`, `s0..s4`, `p0..p4`, as SigenStorPanel's `panelwifi`). Keys are 15
characters or fewer. Sliders write on release, switches at once; there is no Save button.

| Key | Type | Default | Page | Meaning |
|---|---|---|---|---|
| `bright` | UChar | 120 (47 %) | Display | Brightness in use, 0..255 |
| `dim_bright` | UChar | 60 (24 %) | Display | Brightness when dimmed |
| `dim_s` | UInt | 30 | Display | Dim after (0 = never) |
| `pres_off_s` | UInt | 300 | Display | Room sensor: off when empty for (0 = never) |
| `off_set` | Bool | false | Display | Overnight backlight-off window enabled |
| `off_start` | UShort | 0 (the sheet shows 22:30 until set) | Display | Window start, minutes after local midnight |
| `off_end` | UShort | 0 (the sheet shows 07:00 until set) | Display | Window end |
| `orient` | UChar | 0 | Display | 0 or 2 quarter turns (upside down); needs a restart |
| `tz` | String | `Europe/London` | Display | Time zone, chosen from a list (3.7) |
| `snd_vol` | UChar | 40 | Sound | Volume 0..100 in fives; 0 is Off |
| `snd_mask` | UChar | `0x0F` | Sound | Bit per cue: 0 When it starts, 1 Taps, 2 Military alert, 3 Emergency, 4 New aircraft (off by default). The Preview cue (6.6) has no switch |
| `range_nm` | UShort | 50 | Radar | Starting range; one of 5/10/25/50/100/150/250 |
| `units` | UChar | 0 | Radar | 0 Aviation (nm, ft, kt), 1 Metric, 2 Imperial |
| `show_rings` | Bool | true | Radar | Range rings |
| `show_sweep` | Bool | true | Radar | Sweep (default subject to the M5 measurement) |
| `show_coast` | Bool | true | Radar | Coastline |
| `show_apts` | Bool | true | Radar | Airports |
| `show_labels` | Bool | true | Radar | Aircraft labels |
| `trails` | UChar | 1 | Radar | 0 Off, 1 Short (1 minute), 2 Medium (3 minutes), 3 Long (5 minutes); all within the 64-point store |
| `hide_gnd` | Bool | false | Radar | Hide aircraft on the ground |
| `alt_min` | UInt | 0 | Radar | Lowest altitude shown, ft (0 = no limit) |
| `alt_max` | UInt | 0 | Radar | Highest altitude shown, ft (0 = no limit) |
| `mil_only` | Bool | false | Radar | Show military aircraft only |
| `max_ac` | UShort | 200 (provisional; frozen from the M5 frame-time measurement) | Radar | Most aircraft shown, nearest first (0 = no limit). SkyRadar does not inherit the caps of small-screen projects: a 9-inch scope and a scrolling list should show all the traffic the renderer can afford |
| `trk_auto` | Bool | true | Tracking panel | Auto range while tracking |
| `al_mil` | Bool | true | Alerts | Military aircraft alert |
| `al_mil_nm` | UShort | 25 | Alerts | "Within", 5..250 nm (0 = anywhere on the radar) |
| `al_rep_min` | UChar | 0 | Alerts | Repeat: 0 once per aircraft, else every 5, 15 or 30 minutes |
| `al_wake` | Bool | true | Alerts | Wake the screen for an alert |
| `al_quiet` | Bool | false | Alerts | Alert in quiet hours: alerts sound and light the screen inside the overnight window |
| `al_emerg` | Bool | true | Alerts | Emergency squawk alert |
| `home_set` | Bool | false | Data, set-up | Home location has been entered |
| `home_lat` | Double | none | Data, set-up | Home latitude, decimal degrees, north positive |
| `home_lon` | Double | none | Data, set-up | Home longitude, east positive |
| `feed` | UChar | 2 | Data | 0 adsb.fi, 1 adsb.lol, 2 Automatic |
| `feed_apl` | Bool | false | none in v1 | airplanes.live enabled (section 4.2; question 4 in section 10) |
| `poll_s` | UInt | 5 | Data | Refresh every, 2..30 s (subject to the floors of 4.2) |
| `lk_routes` | Bool | true | Data | Ask adsb.lol for routes for the list (4.5) |
| `lk_photos` | Bool | true (false if question 7 of section 10 is still open at M6) | Data | Fetch photographs |
| `updates` | Bool | false | Device | Check for updates automatically |
| `hostname` | String | `skyradar` | Device | Device name; needs a restart |

There is deliberately no default home location: nothing is asked of any provider until the
owner has entered one.

### 3.7 Time zone

The device clock is UTC from NTP (`pool.ntp.org`, `time.nist.gov`). SigenStorPanel takes its
local-time offset from the solar plant's reading; SkyRadar has no such source, so the Display
page gains a **Time zone** row that opens a pick-list (the modal list pattern from
SigenStorPanel). The chosen zone maps to a POSIX TZ string held in a small built-in table, so
daylight saving is handled on the device. The table has about forty entries covering every
region (UTC, the United Kingdom and Ireland first, then the common zones of Europe, the
Americas, Africa, Asia and Oceania), shown as "City (UTC offset)"; it is our own table written
from the public tz database rules. The overnight window and the quiet-hours rule use it.
The window is not applied until the clock is real, as in SigenStorPanel.

### 3.8 Update safety and rollback

SigenStorPanel has two application slots but no explicit "this image is good" call (none was
found in its sources), so its rollback rests on the core's default. In Arduino-ESP32 that
default is understood to be that `initArduino()` marks a pending image valid immediately unless
the sketch overrides `verifyRollbackLater()` (general knowledge of the core; **to verify on
3.3.8, together with whether the pioarduino bootloader is built with application rollback
enabled**). With that default only an image that dies before the Arduino runtime starts would
ever be rolled back.

SkyRadar's design, decided here and not left to M10:

- `verifyRollbackLater()` is overridden to return true.
- `esp_ota_mark_app_valid_cancel_rollback()` is called once the display is initialised and the
  UI loop has run for 30 s without a restart.
- The mark does **not** wait for Wi-Fi or for a feed success, so a provider outage, a changed
  Wi-Fi password or a router that is switched off cannot revert a good image.
- Consequence: an image that panics or restarts within its first 30 s is abandoned by the
  bootloader at the next reset and the previous version runs again. An image that draws but
  cannot reach the network is not rolled back; that case is recovered with the browser
  installer, and is accepted.
- If the bootloader turns out not to support rollback, this section and the M10 criterion are
  rewritten before any release, and the risk is recorded in 10.2.

The M10 test image is defined in section 8.

---

## 4. Data sources

All three community aggregators run `readsb` and return the same "ADSBExchange v2 compatible"
JSON, so one parser serves them all. They are volunteer services that change policy often
(three policy changes in the last 14 months are on record), so the client is a **provider
table**: host, path template, HTTP quirks and minimum gap per provider, with back-off kept per
host, so that providers can be reordered or disabled from settings.

### 4.1 Provider table

| | adsb.fi (primary) | adsb.lol (fallback) | airplanes.live (optional, off by default) |
|---|---|---|---|
| URL | `https://opendata.adsb.fi/api/v3/lat/{lat}/lon/{lon}/dist/{nm}` | `https://api.adsb.lol/v2/point/{lat}/{lon}/{nm}` | `https://api.airplanes.live/v2/point/{lat}/{lon}/{nm}` |
| Largest radius | 250 nm | 250 nm, clamped by the server; radius is cast to a whole number | 250 nm (second-hand) |
| Documented rate limit | 1 request per second | "dynamic based on the environment load"; no number published | 1 request per second (second-hand) |
| Access | no key | no key today; the provider says a key obtained by feeding will be required "in the future" | **contested**: one source says open, another says contributor-only by IP with 403 for everyone else. To verify from the owner's home address |
| Terms | personal, non-commercial; must cite adsb.fi and link to its home page | history data is ODbL 1.0; that the live API is too is a reasonable reading, to verify | non-commercial, no service guarantee (second-hand) |
| HTTP quirks | replies chunked (to verify); 400/401/403/404/429 responses count towards a temporary IP restriction | rejects a generic User-Agent with 403 and refuses HTTP/1.0 with 426 (both to verify) | to verify |
| Single aircraft | `/api/v2/hex/{hex}` | `/v2/hex/{hex}` (path to verify) | `/v2/hex/{hex}` |
| Military list | `/api/v2/mil` (size to verify) | `/v2/mil` (size to verify) | `/v2/mil` |

Notes:

- adsb.fi's older `/api/v2/lat/.../lon/.../dist/...` path is deprecated; v3 is used.
- "Automatic" (the default) reads adsb.fi and fails over to adsb.lol when adsb.fi is parked,
  cooling or has failed three polls in a row, and moves back when it recovers. Choosing a single provider disables the
  fallback.
- The provider actually serving is always shown on the scope ("adsb.fi · 2 s", the name and the
  age of the last reading), because attribution must follow the fallback.

### 4.2 Cadence, pacing and back-off

The documented limit of one request per second is a ceiling for a shared volunteer service, not
a target. Every number below is either taken from a primary source (the provider's own
published rule, SigenStorPanel's proven poller, an LVGL or HTTP fact) or is SkyRadar's own
starting value with its reason beside it, to be replaced by a measured value at the milestone
named. None is taken from another project's tuning.

**Cadence**

| Rule | Value | Reason |
|---|---|---|
| Area poll | Every `poll_s` seconds, default 5 s (SigenStorPanel's default poll interval), never below 2 s | adsb.fi publishes 1 request per second; 2 s leaves half of that unused for the follow request and for clock jitter |
| Floor by query radius | Up to 60 nm: none beyond `poll_s`. Above 60 nm and up to 120 nm: at least 10 s. Above 120 nm: at least 20 s | Keeps the estimated volume per day roughly level as the body grows (below). Starting values; re-set from the M1 measurements. The Data page says so under "Refresh every" |
| Query radius | The displayed range plus a margin of the greater of 20 % and 2 nm; widened if necessary to cover the military alert's "Within" distance plus the same margin; rounded up to whole nautical miles; capped at 250 | Aircraft are drawn only inside the outer ring (5.3), so the margin is not there to fill the corners of the square: it gives an arrival a track and a label before it crosses the ring, and it covers the rounded query centre (4.9), which at the 5 nm range would otherwise eat a 1 nm margin |
| Backlight on, in use | Normal cadence | |
| Backlight dimmed | The interval is at least 15 s (to tune at M4) | The panel is an ambient display and spends most of the day dimmed, so this matters more than the active rate. Dead reckoning keeps the picture moving. A touch restores the normal cadence with an immediate poll |
| Backlight off (room empty or overnight) | Polling stops, unless an alert is enabled with "Wake the screen", in which case one poll every 30 s (to tune) | At 30 s an aircraft at 400 kt moves about 3.3 nm between polls, so even a 5 nm "Within" circle (10 nm across) cannot be crossed unseen |
| Selected or tracked aircraft | **Followed, as a rule and not as an option.** Whenever the selected or tracked aircraft is outside the current query radius, or was missing from the last area response, a follow request to the serving provider's single-aircraft endpoint (`/hex/{hex}`) is sent once per area interval, between area polls | Otherwise zooming in past the aircraft, or switching Auto range off, would drop it from the area response and end tracking although it is well inside coverage. What the endpoint returns for an aircraft that is no longer seen (an empty array or a 404) is to verify; on a 404 the follow requests for that hex stop at once, because adsb.fi counts 404s against us |
| Expiry and stale threshold | The greater of 60 s and 2.5 times the current poll interval | The servers list an aircraft for 60 s after its last message. A fixed 60 s would expire every aircraft, and turn the feed stale, between two slow polls |
| "Left coverage" | The aircraft has been absent from both the area response and the follow response for the expiry time, or is beyond 250 nm from Home | 250 nm is the largest radius any provider serves |
| Timeouts | Feed poll: connect about 5 s, TLS handshake 10 s, 10 s in total. Lookups and photo requests: 5 s in total each | One task serialises all network I/O, so a lookup must not be able to hold the feed off for long. Revised once the handshake time is known (4.3) |

A follow request faster than the area poll, to make a tracked aircraft move more smoothly, is
not in version 1.

**Data volume (estimates, to verify).** With the defaults (50 nm range, so a 60 nm query, every
5 s) the unmeasured estimates of 4.3 give roughly 100 to 200 KB per poll, which is 2 to 3 GB a
day if the screen were never dimmed, and about a third of that with the dimmed cadence. A
250 nm query is estimated at 0.7 to 1.0 MB per poll: 3 to 4 GB a day at the 20 s floor. That is
a real load on a volunteer service, so:

- **gzip is a planned work item, not a test.** Arduino's `HTTPClient` does not inflate. The
  desk measurement at M1 records whether each provider honours `Accept-Encoding: gzip`; if one
  does, M4 sends the header and inflates the body into the PSRAM buffer with miniz or the ROM's
  `tinfl` (which of the two is available in the pinned core is to verify). The estimate is a
  four- to five-fold saving.
- **Bytes received today** are counted per host and shown on the Data page, and the M4 soak
  records bytes per day at the default settings.
- **The military list.** Before a "Within" distance larger than the displayed range is allowed
  to drive full-area queries in a release, the providers' `/mil` endpoint is measured at M4. If
  it is small, military aircraft beyond the query radius are taken from it (filtered by distance
  on the device, at an interval of at least 30 s) and the query radius is no longer widened.
  Until it is measured, widening with the floors above is the design.

**Pacing is by host, not by feature.** There is one pacing state per host name, and every
request of every kind goes through it: area poll, follow request and military list on the feed
host; the `routeset` request (which is on adsb.lol's API host, so it shares adsb.lol's state
whichever feed is chosen); adsbdb; the planespotters API; the image host. Each host has a
minimum gap between any two requests: 1.2 s on the feed hosts (adsb.fi's published limit plus
a fifth), 2 s on the lookup hosts (their limits are unpublished, so they are treated more
gently than the documented one). The state machine is pure and clock-injected (`now_ms` is a
parameter, arithmetic is rollover-safe) so that it is host-tested.

| Answer from a host | What SkyRadar does | Reason |
|---|---|---|
| 429 | Never an immediate retry. If a `Retry-After` header is present it is obeyed. Otherwise the host's gap becomes 30 s, and is tripled by each further 429 within 10 minutes, to a ceiling of 5 minutes. After 10 minutes without a 429 the normal gap returns | adsb.fi allows 1 request per second and counts every 429 towards an IP restriction. SkyRadar asks at most every 2 s, so a 429 means something is wrong (a shared address, a new limit), and the right response is to back well off at once |
| 403 (and 400, 401, 426) | The host is parked for 30 minutes; after a second such answer for 2 hours; after a third until the next restart or until the owner changes the Feed setting. A success clears the count | adsb.lol: "If you get 4xx errors, you are doing something wrong." adsb.fi counts these towards its restriction. A refusal is not transient, so repeating the request only adds to the count. A 403 on `routeset` therefore parks adsb.lol as a feed too: it is the same host and the same refusal |
| 404 on a single-aircraft or lookup request | Not retried; the negative is cached for the session | On adsb.fi a 404 counts against us |
| 200 that cannot be used (no aircraft array, or a body that does not parse) | Counted as a failed poll, like a transport failure | It is neither a refusal nor a rate limit |
| Transport failure (no connection, TLS failure, time-out) | The next attempt waits 2 s, 4 s, 8 s and so on, doubling to a ceiling of 60 s, and never less than the poll interval; the first usable answer clears it | SigenStorPanel's poller, carried over |
| Body too large | Section 3.5: no fail-over, the radius is stepped down | |
| Feed parked, cooling or failed three times running, with Feed on Automatic | Fail over to the other provider; return when the first is usable again | |
| Lookup host parked or cooling | The feature it serves shows "not available" (routes, details or photographs) and the Data page shows the host's state; nothing else is affected | |
| All feed providers parked or silent | Keep the last picture, mark the feed stale at the stale threshold, show a banner | |

**Feed watchdog.** This is SkyRadar's own ladder, built on the carried Wi-Fi manager. If Wi-Fi
is associated and no HTTPS request to any host has completed for 10 minutes (parked hosts
excepted: a park is a decision, not a fault), the network task first closes its connection and
asks the Wi-Fi manager to disconnect and rejoin. If 10 more minutes pass with still nothing
completed, the device logs free internal heap and the largest free block and restarts through
`net_restart()`. Both periods are starting values, re-set at M4 from what the soak shows.
### 4.3 Measurements owed before the numbers are fixed

Nothing below could be measured during research. Each item is assigned to exactly one
milestone. The **desk** measurements are taken at M1 with `curl` from a computer on the owner's
home network (the same public address the device will use), with the SkyRadar User-Agent,
requests at least 2 s apart, and the coordinates passed on the command line and never saved in
the repository. The **device** measurements need firmware. [`BRINGUP.md`](BRINGUP.md) step 13
lists the same items.

| # | Measurement | Where | Milestone |
|---|---|---|---|
| 1 | Body size and aircraft count at 50, 100 and 250 nm on adsb.fi and adsb.lol (estimates: 80 to 140 KB, 200 to 320 KB, 0.7 to 1.0 MB) | desk | M1 |
| 2 | Whether each server honours `Accept-Encoding: gzip`, and the compressed sizes | desk | M1 |
| 3 | That the adsb.fi v3 response uses the `ac` key, and which of `r`, `t`, `desc`, `ownOp`, `year`, `dst`, `dir` and **`dbFlags`** each provider sends | desk | M1 |
| 4 | **That a known military aircraft carries `dbFlags` bit 0 on both providers** (taken from each provider's `/mil` list and then found in a radius or `/hex` response). The military alert rests entirely on this bit | desk | M1 |
| 5 | airplanes.live from the owner's home address: 200 or 403 | desk | M1 |
| 6 | HTTP framing (chunked or `Content-Length`), keep-alive behaviour, and the User-Agent rules (a generic agent refused or not; checked once per provider, because a refusal counts against the address) | desk | M1 |
| 7 | The single-aircraft path on adsb.lol, what `/hex/{hex}` returns for an aircraft that is not being seen, and the size of each provider's `/mil` list | desk | M1 |
| 8 | TLS handshake time, and free internal heap and largest free block before, during and after one HTTPS GET at 25 nm, **with and without keep-alive** | device | M1 |
| 9 | Framing and de-chunking as seen through `HTTPClient`; whether the connection survives between polls at 2, 5, 15 and 30 s; inflate cost if gzip is used; bytes per day | device | M4 |
| 10 | Heap and largest-block figures over a 24-hour soak, and the watchdog periods | device | M4 |
### 4.4 The fields SkyRadar reads

Keys are omitted by the server when data is unavailable, so every field is optional.

| Key | Use | Trap |
|---|---|---|
| `hex` | Identity of the aircraft everywhere (selection, tracking, alerts) | A leading `~` marks a non-ICAO address |
| `flight` | Callsign | Eight characters, space padded: trim |
| `r`, `t`, `desc` | Registration, ICAO type code, long type name | From the provider's database; `desc` only on some servers (to verify) |
| `ownOp` | Owner or operator for the list's second line | Not in the readsb documentation; which providers send it is to verify. The row falls back to type only |
| `dbFlags` | **Bit 0 = military**; bit 1 interesting, bit 2 PIA, bit 3 LADD | |
| `alt_baro` | Altitude, ft | **A number or the string `"ground"`** |
| `alt_geom` | Fallback altitude | |
| `gs`, `track`, `baro_rate` | Ground speed (kt), true track, vertical rate (ft/min) | `true_heading` is the fallback when `track` is absent |
| `squawk` | Squawk | **A string** of four octal digits |
| `emergency`, `category` | Emergency state, emitter category (helicopter and light-aircraft symbols) | |
| `lat`, `lon`, `seen_pos`, `seen` | Position and its age | `seen_pos` feeds dead reckoning |
| `dst`, `dir` | Distance and bearing from the query point, added by the server on radius queries | Used only as a cross-check; see 4.9 |
| wrapper `now` | Server time | Milliseconds in the v2 wrapper |

The `dbFlags` row is the foundation of the military alert and comes from the readsb
documentation, not from a first-hand look at either provider: it is item 4 of section 4.3.

The server lists an aircraft only while a message arrived in the last 60 seconds, so the
device's expiry is 60 s at the normal cadence and longer only when polls are slower (4.2).

### 4.5 Routes, metadata and photographs

| Need | Source | When | Notes |
|---|---|---|---|
| Registration and type for every row | The live feed (`r`, `t`, `desc`, `dbFlags`) | Every poll | No extra request |
| Route for the list rows and the detail card | adsb.lol `POST /api/0/routeset` | When new callsigns appear, at most once per 30 to 60 s, up to 100 callsigns per request; only when `lk_routes` is on | Body `{"planes":[{"callsign","lat","lng"}]}` (the key is `lng`). Returns airport codes and a server-computed `plausible` flag. Underlying data is CC0. **This request goes to adsb.lol whichever feed is chosen** |
| Operator, manufacturer and place names for the detail card | adsbdb `GET https://api.adsbdb.com/v0/aircraft/{hex}?callsign={callsign}` | Once, when an aircraft is opened | One request returns `aircraft` and `flightroute`. Unknown returns 404. Rate limits are not published (to verify): the 2 s host gap applies |
| Photograph | planespotters.net `GET https://api.planespotters.net/pub/photos/hex/{hex}` | Once, when an aircraft is opened; only when `lk_photos` is on | Returns `photos[]` with `thumbnail.src`, `thumbnail_large.src`, `photographer`, `link`. Sizes are read from the JSON, not assumed |
| Photograph fallback | airport-data.com `ac_thumb.json?m={hex}` | Only if planespotters has none | 200 px wide thumbnails. **Disabled in the build until its terms have been found and read** (to verify); a photo from it would carry its own credit (4.7) |

**One route rule everywhere.** The list row and the detail card must never disagree:

1. If `routeset` has answered for the callsign, it decides both the airport pair and whether a
   route is shown at all: a route whose `plausible` flag is false is shown nowhere.
2. adsbdb then only supplies names (municipality, operator) for that same pair. If adsbdb's
   pair differs, routeset's pair is shown and adsbdb's is ignored.
3. Only when routeset has no answer (not asked yet, switched off, host parked, unknown callsign)
   is adsbdb's route shown, on the detail card alone, marked "unconfirmed".

Lookup rules:

- **On selection only** for adsbdb and photographs, never for the whole list.
- Every lookup goes through the per-host pacing of section 4.2, including its 429 and 403
  rules; a refused or rate-limited lookup host shows "not available" and is never retried on a
  4xx.
- Each lookup step (the adsbdb request, the planespotters request, the image download) has a
  budget of 5 s, and a feed poll that is due goes before the next step, so opening an aircraft
  delays the feed by one step at most.
- Caches for the session: route by callsign, metadata by hex (24 h or more), planespotters
  answers for less than 24 h. **Negative results are cached too.**
- A hex is only ever looked up if it came from the live feed, so that unknown-hex 404s do not
  count against us.
- adsbdb's route data may be displayed but must not be bundled or redistributed, so no route
  table derived from it ships in the firmware.
- **Text folding.** Names from lookups come from all over the world. Before display, each name
  is reduced to what the font subset holds (Basic Latin, Latin-1 Supplement, Latin Extended-A):
  other accented Latin letters are folded to their base letter, and a name that still contains
  anything outside the subset (a non-Latin script) is dropped, leaving the IATA code alone for
  a place and the ICAO type or callsign prefix for an operator. The step is pure and has a
  selftest.
The detail card's route line reads, for example, "LHR London → JFK New York": IATA code and
municipality for each end.

### 4.6 Photographs and progressive JPEG

capsule-radar reports that planespotters serves **progressive** JPEGs (to verify first-hand: the
start-of-frame marker of the first downloaded file is `FFC2` for progressive, `FFC0` for
baseline). Every lightweight decoder considered is baseline-only: TJpgDec, LVGL's built-in
decoders, and the ESP32-P4's hardware JPEG codec. capsule-radar works round this by sending the
image through a third-party resizing proxy; SkyRadar **does not do that**, because the terms
require the displaying device to fetch the image directly from the returned URL, and because it
would send the owner's lookups to another party.

The pipeline, all on the network task and never inside LVGL's draw path:

1. Fetch the JPEG into a PSRAM buffer (capped at about 200 KB).
2. Inspect the start-of-frame marker. Baseline goes to TJpgDec, straight to RGB565.
   Progressive goes to a progressive-capable software decoder (`stb_image.h`, public domain,
   single header), then is converted to RGB565. Speed on the P4 is to verify (estimated 100 to
   300 ms, which is acceptable for an on-demand picture).
3. Scale to fit inside the photo area (376 x 212) **without cropping**, letterboxed on the card
   colour, until the terms on altering an image have been read first-hand (4.7), and hand LVGL
   a ready-made RGB565 image
   descriptor (`LV_IMG_CF_TRUE_COLOR`), swapped in on the UI thread.
4. The hardware JPEG codec is left out of v1.

The same decoders compile unchanged in the simulator.

### 4.7 Attribution and terms

Every live source is **non-commercial**. The README states that SkyRadar is for personal,
non-commercial use and must not be sold pre-flashed against these feeds without contacting the
providers.

| Source | Obligation | Where SkyRadar meets it |
|---|---|---|
| adsb.fi | Mandatory: cite adsb.fi and link to its home page; personal, non-commercial use | Provider name on the scope; "About and credits" on the Device page with `https://adsb.fi/` |
| adsb.lol | Attribution under ODbL 1.0 (exact wording to verify) | Provider name on the scope; credits |
| airplanes.live | Non-commercial; credited only if enabled | Credits |
| planespotters.net | **Second-hand, to verify by reading `planespotters.net/photo/api` first-hand before M6:** the photographer's name beside the image, possibly in the form "© name"; a link from the thumbnail to the photo's page; fetch the image directly; cache answers for at most 24 hours; a descriptive User-Agent with a contact URL; whether resizing or letterboxing is permitted | The source travels with each photograph and the credit is built from it: "Photo: {photographer} · planespotters.net". If the terms require the "©" form, the string becomes "© {photographer} · planespotters.net". A device has no browser, so the photo page's `link` is offered as a QR code when the photo is tapped (the QR widget is carried over). Whether that satisfies the link requirement is a judgement for the owner (question 7). **If it cannot be met, version 1 ships with photographs off and the drawn silhouette in their place** |
| airport-data.com (disabled) | Terms not found (to verify) | Not fetched until they are. A photograph from it would be credited to airport-data.com, never to planespotters |
| adsbdb.com | Flight route data is the work of David Taylor, Edinburgh and Jim Mason, Glasgow, and may not be copied into other databases; aircraft data from PlaneBase | Credits; no bundling |
| VRS standing data (through adsb.lol routes) | CC0 | Credits (courtesy) |
| Natural Earth | Public domain; "Made with Natural Earth." suggested | Credits (courtesy) |
| OurAirports | Public domain (statement to verify at the source) | Credits (courtesy) |
| Mictronics / tar1090-db | Supplies registration, type and flags inside the feeds | Credits (courtesy) |
| capsule-radar | No obligation: no code, data or asset is used | Credited for ideas and field experience, in `NOTICE` and in "About and credits" (courtesy) |

The "About and credits" row on the Device page opens a modal with this list and the
non-commercial statement.

### 4.8 TLS, HTTP and User-Agent

- **TLS is validated** against the Arduino core's embedded certificate bundle
  (`setCACertBundle`), as SigenStorPanel does. `setInsecure()` is never used. At least seven
  hosts are involved (the feeds, adsbdb, the planespotters API, its image host, airport-data),
  so pinning single roots is impractical.
- HTTP/1.1 with a client that de-chunks (`HTTPClient` with `writeToStream()`).
- **User-Agent on every request**: `SkyRadar/<version> (+https://github.com/<owner>/SkyRadar)`,
  set with `setUserAgent()` (capsule-radar notes that `addHeader("User-Agent", ...)` is silently
  ignored by Arduino's `HTTPClient`). adsb.lol and planespotters are reported to reject generic
  agents.
- `Accept: application/json`; the `Retry-After` response header is collected.
- **Connection policy.** SigenStorPanel calls `setReuse(false)` on every client, which is right
  for its slow polls but here would mean a new TCP connection and a full TLS handshake through
  esp-hosted for every poll: 17,000 to 43,000 handshakes a day against a volunteer service, each
  needing the large contiguous internal block that is the scarce resource. So:
  1. The network task owns **one long-lived secure client and one persistent HTTP/1.1
     connection to the active feed host** (`setReuse(true)`). Area polls and follow requests
     reuse it.
  2. Before any other host is contacted (a lookup, a photograph, the update check, the other
     provider), the feed connection is **closed on purpose**; the other request runs on the
     same client; then the feed connection is opened again at the next poll. So there is still
     never more than one TLS session.
  3. A connection the server has closed in the meantime (likely at the 15 s and 30 s cadences)
     is simply reopened; that is not a failure and does not touch the back-off.
  4. **Fallback, if M1 shows that keep-alive does not hold or costs more heap than it saves:**
     reuse stays off and the shortest poll interval becomes at least ten times the measured
     handshake time.
  Handshake time and heap cost with and without keep-alive are measured at M1 (4.3 item 8), and
  the lookup budgets of 4.5 are revised if a handshake alone takes more than about 2 s.

### 4.9 Privacy

- The home location is stored only on the device (NVS). It never appears in the repository,
  in logs published by CI, or in screenshots: all sample data uses a fictional "Home" in
  southern England.
- **It is, unavoidably, sent to the feed provider as the centre of every radius query**, along
  with the device's public IP address. The set-up step and the Data page say so in plain words.
- Proposed mitigation: the query centre is rounded to two decimal places (about 0.6 nm), and
  distance and bearing are computed on the device from the exact home. The query margin
  (at least 2 nm, section 4.2) covers the offset. The server's `dst` and `dir` are then only a cross-check in tests.
- Route requests send each listed aircraft's callsign and position (not the home) to adsb.lol,
  **even when the Feed is set to adsb.fi only**. The Data page says so and has a switch for it
  (`lk_routes`). Opening an aircraft sends its hex and callsign to adsbdb and, when photographs
  are on (`lk_photos`), its hex to planespotters.
- Until the on-glass set-up exists (M2), bring-up builds take the Wi-Fi name, password and a
  test centre from an untracked local file (section 9.1). They are never committed.
- No telemetry, no accounts, no keys.
- Feed recordings made for debugging contain the query centre in nothing but the URL, but they
  still describe the sky over the owner's home; they are kept out of the repository and are
  listed in `.gitignore`.

---

## 5. User interface specification

The mock-ups in [`mocks/`](mocks/index.html) are the reference for layout. This section gives
the rules behind them.

### 5.1 Visual language (SigenStorPanel's, unchanged)

| Role | Colour |
|---|---|
| Background / sheet / card | `#000000` / `#0E0E10` / `#1C1C1E` |
| Control / hairline | `#3A3A3C` / `#2C2C2E` |
| Text / muted | `#F2F2F7` / `#8E8E93` |
| Accent (anything touchable) | `#0A84FF` |
| Good / warning / alarm | `#30D158` / `#FF9F0A` / `#FF453A` |
| Banner backgrounds: information / attention / problem | `#26262A` / `#2A1F0A` / `#2E0E0E` |

Type is Montserrat Medium only, at 14/18/20/24/28/32/48/52 px. Captions are 18 px capitals with
2 px letter-spacing in the muted colour. There are no emoji and no icon fonts; every symbol is
drawn from lines and polygons. The one exception is the arrow inside a run of text ("LHR → JFK",
the climb and descent arrows), which is a Montserrat glyph if the font has it and a drawn line
primitive if not (3.1). Cards have radius 20, padding 24 and a 24 px gap. Buttons have
radius 14 and padding 12 x 22. Sliders are a 10 px bar with a white knob. Switches are 64 x 34.
Round corner buttons are 56 px. Touch targets are at least 56 px: controls drawn smaller keep
SigenStorPanel's look and get an extended click area (2.4).

### 5.2 Colour and symbol legend

| What | Symbol | Colour |
|---|---|---|
| Aircraft on the ground | dart | `#8E8E93` |
| Below 5,000 ft | dart | `#FF9F0A` |
| Below 15,000 ft | dart | `#FFD60A` |
| Below 30,000 ft | dart | `#30D158` |
| 30,000 ft and above | dart | `#64D2FF` |
| Military | a distinct delta shape with a "MIL" tag | `#BF5AF2` |
| Emergency squawk 7500 / 7600 / 7700 | dart with a white core and a ring | `#FF453A` |
| Selected | ring round the symbol | `#0A84FF` |
| Helicopter, light aircraft | their own small symbols (from the emitter category) | by altitude |
| Coastline | thin line | faint grey, outside the altitude palette |
| Airport | small diamond with the IATA code | muted |
| Home | dot in a ring at the centre, labelled "Home" | text colour |

Darts are rotated to the track; an aircraft with no track points north. The amber used for low
aircraft must never read as an emergency: capsule-radar's users confused a red low-altitude
colour with an emergency, which is why the emergency symbol has a white core and its own ring.
The altitude legend (GND, <5k, <15k, <30k, 30k+) is always on the scope.

### 5.3 Main screen

![Main](mocks/img/Main.png)

- **Scope**: the left 600 x 600 square. North-up, Home at the centre, range rings labelled with
  their distance, N/E/S/W marks, coastline, airports, optional slow sweep (cosmetic: it does not
  reveal or hide aircraft). The outer ring is the displayed range. **Aircraft, their labels and
  their trails are drawn only inside the outer ring**, so the picture agrees with the header
  ("Within 50 nm of Home") and no part of it is ever emptier than the data allows. The corners
  of the square outside the ring carry the status, the legend and the range buttons, and the
  coastline and airports continue faintly into them (they are built-in data and cost no
  request). An aircraft between the ring and the query radius is held in the store, unseen,
  so that it arrives with a track.
- **On the scope**: feed status top-left ("adsb.fi · 2 s", green dot when fresh, amber when
  stale); altitude legend top-right; round "−" and "+" range buttons bottom-left with the range
  label between them.
- **Labels**: callsign and flight level (or altitude in feet below the transition used in the
  mock-up), with a climb or descent arrow. Labels are de-cluttered: each label tries a small set
  of positions round its symbol, is placed in priority order (selected, emergency, military,
  then nearest first), gets a leader line when displaced, and is dropped if no position is free
  (the symbol always stays).
- **Right panel**, 424 px wide: a header with the aircraft count, the range ("Within 50 nm of
  Home") and the feed. The count is the **total** inside the displayed range after the filters,
  for example "143 aircraft"; when the "most aircraft shown" cap is cutting it, the second line
  reads "Showing nearest 60 of 143" instead of the range; then a scrolling list with rows about 64 px high: altitude-coloured
  symbol, callsign, a second line with type and route (or operator), distance in nm with
  bearing, altitude with a climb or descent arrow.
- **Settings handle**: a 120 x 5 pill at the bottom centre, exactly as SigenStorPanel, inside
  its 200 x 44 invisible hit area. A tap on the handle, or a swipe up that starts on the scope
  or on the handle, opens the settings sheet. A drag on the right panel scrolls the list and
  never opens the sheet (5.7).

### 5.4 Detail (an aircraft is selected)

![Detail](mocks/img/Detail.png)

The right panel becomes the detail card: a photo area of about 376 x 212 with the credit
"Photo: [photographer] · planespotters.net" (built from the source that travels with the
photograph; wording to verify, 4.7) and distinct loading and no-photo states (the placeholder
is a drawn aircraft silhouette, which is also what is shown when photographs are switched off).
The photograph is fitted inside the area without cropping. Then callsign, registration, type, operator; the route;
a grid of ALT, SPEED, V/S, HEADING, SQUAWK and DISTANCE; a blue **Track** button and a Back
control. The scope keeps all traffic; the selected aircraft is ringed and shows a short trail.
The route follows the single rule of 4.5, so it is the same route as in the list row; a route
that only adsbdb supplied is marked "unconfirmed". If the selected aircraft lies outside the
outer ring (the range was reduced after selecting it), the card stays, the aircraft is followed
(4.2) and a direction hint at the ring shows where it is.

### 5.5 Tracking mode

![Tracking](mocks/img/Tracking.png)

The scope shows **only** the tracked aircraft, with its full track line, direction hints towards
its origin and destination, and the count of hidden traffic ("20 others hidden"). The right
panel shows live telemetry, a small altitude-over-time profile, the route and **Stop tracking**.
An "Auto range" option picks the smallest range step that keeps the aircraft comfortably inside
the scope. With Auto range off, or after a press on "−" or "+", the aircraft may lie outside the
ring: it is still followed (4.2), tracking does not end, and a direction hint at the ring shows
where it is.

**What "full track line" means.** The line is what SkyRadar itself has received: it starts with
the points already held when Track is pressed (up to 64, a little over five minutes) and grows
from there to 2,048 points, nearly three hours. It never begins before the device first saw the
aircraft, and the flight's earlier history is not available from these feeds.

**Alerts while tracking.** Military and emergency alerts are still raised in tracking mode. The
alerting aircraft is drawn on the scope, with its ring, as the one exception to "only the
tracked aircraft", and the banner works as usual (5.7).

### 5.6 Alert

![Alert](mocks/img/Alert.png)

A banner capsule at the top (y 28, height 46, red `#2E0E0E` background), for example "Military
aircraft · RRR4521 A400M · 18 nm NW"; the edge bar round the bezel pulses; the alert distance is
drawn on the scope as a dashed ring; the aircraft's row is pinned to the top of the list.
Tapping the banner opens that aircraft's detail. Rules are in section 6.

### 5.7 Interaction rules

| Rule | Specification |
|---|---|
| Tap on the scope | Selects the nearest *drawn* aircraft within 28 px of the touch (a 56 px target). A tap on empty scope clears the selection. (capsule-radar's 40 px radius was tuned for a tiny screen and is too coarse here.) |
| Tap on a list row | Selects that aircraft. The hex is captured at touch-down, because rows are rewritten in place on each poll |
| Selection identity | Always the ICAO hex, never a row index or a callsign, so that it survives polls and re-sorting |
| Selected aircraft leaves the feed | The detail card shows "Lost contact" once the aircraft is missing from both the area response and its follow request (4.2), and returns to the list when it expires. Reducing the range does not cause this: an aircraft outside the query radius is followed |
| Track | Enters tracking mode for the selected hex |
| Tracking ends | On Stop tracking; or automatically when the aircraft leaves coverage as defined in 4.2 (absent from both the area response and the follow response for the expiry time, or beyond 250 nm from Home). The panel returns to the main screen with a short toast. Zooming in or out never ends tracking |
| Range steps | 5, 10, 25, 50, 100, 150, 250 nm. "−" and "+" step through them; a change redraws at once from the current store and then re-queries with the new radius |
| Trails and zoom | Trails are stored as latitude and longitude, so they are re-projected, not discarded, when the range changes |
| List order | By distance from Home, nearest first. An aircraft with an active alert is pinned to the top. Rows are updated in place so that scroll position and presses are preserved |
| Filters | Hide on the ground, altitude minimum and maximum, military only, and the "most aircraft shown" cap apply to the scope and the list. **The selected aircraft, the tracked aircraft and any aircraft with an active alert (military or emergency) are always shown**, whatever the filters and the cap say |
| Units | Aviation (nm, ft, kt) by default; Metric and Imperial are applied consistently to the list, the card, labels, range and rings |
| Motion between polls | Each aircraft is dead-reckoned from its ground speed, track and position age, and corrected smoothly when the next fix arrives. Extrapolation stops after 30 s without a fix, and is not applied on the ground or when speed or track is missing |
| Expiry | An aircraft unseen for the expiry time of 4.2 (60 s at the normal cadence) is removed. A completely empty response is not believed until two polls running are empty. A failed poll leaves the picture in place and the feed status turns stale |
| Banners | One banner slot. Alert banners outrank system banners ("No WiFi. Tap to choose a network", "Setting the clock...", "Home location not set. Tap to set", "Cannot reach the feed"). Tapping a banner opens the thing that resolves it |
| BOOT key | Short press: step the range outwards, wrapping from 250 nm to 5 nm. Held 2 s (SigenStorPanel's "next screen" gesture): return to the main screen, which closes the settings sheet, clears the selection and stops tracking. Held 5 s: restart (carried over). A press while the backlight is off only wakes it. Reading BOOT after boot is to verify; the two short actions are confirmed with the owner (question 10) |
| Opening the settings sheet | A swipe up opens the sheet only when it **starts on the scope or on the handle's 200 x 44 hit area**. The right panel in all three of its states (list, detail card, tracking panel) does not pass gestures on, exactly as sliders inside the sheet do not: a vertical drag there scrolls the list or does nothing. SigenStorPanel's data screens had no permanent scrolling region, so this rule is new |
| Alert during tracking | The alert is raised and its aircraft drawn (5.5). Tapping the banner stops tracking, with the usual toast, and opens the alerting aircraft's detail card |

### 5.8 Rendering approach on the P4

The structure below is designed from how LVGL 8 redraws and from SigenStorPanel's experience
on this chip. capsule-radar's notes confirm that a much slower chip needs the same kind of
care; nothing of its renderer is used and its source is not consulted (9.3). How much of this
the P4 actually needs is **to verify by measurement**.

1. **Cached background layer.** One 600 x 600 RGB565 buffer in PSRAM holds the rings and their
   labels, the coastline and the airports. It is re-rendered only when the range, the home
   location or a "Show" switch changes, and is shown as an opaque image so that a repaint under
   the aircraft is a straight copy.
2. **Custom draw, not a widget per aircraft.** One LVGL object with a draw callback paints all
   trails, symbols and labels from the snapshot. No LVGL object is created per aircraft.
3. **Partial invalidation.** On each poll and each dead-reckoning tick, only the bounding boxes
   of what moved are invalidated (symbol, ring, label, trail). LVGL 8 holds at most
   `LV_INV_BUF_SIZE` (32) invalid areas and repaints the whole screen beyond that, so the
   renderer keeps its own count well under it; how areas are combined is designed and tuned at
   M5 against the 200-aircraft fixture.
4. **List economy.** Rows are plain objects with shared styles, updated in place; styles are
   added once, not on every poll.
5. **Base-map geometry** carries bounding boxes per polyline so that re-projection on a range
   change does not walk every point.
6. **Measure before optimising.** SigenStorPanel's `ui_perf` instrumentation (`Last redraw`,
   `Frames last second` on the Device page) is carried over, and per-work-type counters are
   added for the scope. The sweep, the dead-reckoning tick rate and the label de-cluttering are
   each switched on only after their cost has been measured on the device at M5. The sweep's
   default (on in the mock-ups) is decided then.

The device renders into a 20-line partial buffer that is copied into the DSI framebuffer in
PSRAM; there is no direct mode.

### 5.9 Settings sheet

The shell is SigenStorPanel's: a full-screen sheet (`#0E0E10`) sliding up in 220 ms; an 84 px
header with a centred row of tabs and a blue **Done**; swipe left and right between tabs; no
Save button; sliders preview while dragged and save on release; a restart bar for the few
settings that need one; destructive buttons need a second tap within 3 s ("Forget?", "Restart
now?", "Install now?"); the sheet closes itself after 60 s untouched; a green dot on the Device
tab when an update is waiting.

Shell behaviours carried over unchanged, listed so that none is lost by omission: the sheet
closes on a swipe down (not while a modal is open) as well as on Done; it reopens on the page
last used; tapping a system banner opens the sheet on the page that resolves it; the boot
splash shows the product name and version while Wi-Fi starts; during an install a full-screen
overlay shows "Updating to X" with a progress bar and "Keep the panel switched on"; releasing
the volume slider plays a short preview note at the new level; switching a cue on plays it
once. SigenStorPanel's "Screens" page is the one page not carried (1.2).

Tabs, in order: **Display, Sound, Radar, Alerts, WiFi, Data, Device**.

| Tab | Mock-up | Contents |
|---|---|---|
| Display | ![Display](mocks/img/SettingsDisplay.png) | Identical to SigenStorPanel: BRIGHTNESS (In use, Dimmed, Dim after), ROOM SENSOR ("Off when empty for", with a status hint such as "Someone here, 1.4 m away" or "No sensor answering..."), OVERNIGHT (Backlight off, FROM, UNTIL in 15-minute steps), MOUNTING (Upside down). **Added: a Time zone row.** |
| Sound | ![Sound](mocks/img/SettingsSound.png) | SPEAKER Volume (0 is Off; releasing the slider plays the Preview note); cue switches: When it starts, Taps, Military alert, Emergency, New aircraft (switching one on plays it); a **Test** button for each alert cue; the hint "Silent in the overnight hours, and while the room sensor sees nobody." |
| Radar | ![Radar](mocks/img/SettingsRadar.png) | Starting range; Units (Aviation / Metric / Imperial); Show: range rings, sweep, coastline, airports, labels; trails (Off / Short / Medium / Long: 1, 3 and 5 minutes); Filters: hide aircraft on the ground, altitude minimum and maximum, military only, most aircraft shown (20 to 500, then "No limit"). Until the base map exists (M9) the coastline and airports switches are hidden |
| Alerts | ![Alerts](mocks/img/SettingsAlerts.png) | MILITARY AIRCRAFT: switch, "Within" slider (5 to 250 nm; the end of the slider is "Anywhere on the radar"), Repeat (Once / 5 min / 15 min / 30 min), Wake the screen, Alert in quiet hours (off by default); EMERGENCY SQUAWK: switch; WATCH LIST: a row marked for a later version |
| WiFi | ![WiFi](mocks/img/SettingsWifi.png) | Identical to SigenStorPanel: CONNECTED TO (signal, IP address, channel), SAVED NETWORKS with Forget, **Add a network** |
| Data | ![Data](mocks/img/SettingsData.png) | HOME LOCATION latitude and longitude (the signed numeric keypad from SigenStorPanel's Solar page), with the hint "Kept on this device and sent only to the feed, to ask for the aircraft near it. A nearby town is close enough."; Feed (adsb.fi / adsb.lol / Automatic, default Automatic); "Refresh every" slider, 2 to 30 s, with the hint "Read less often when the screen is dimmed, and at ranges of 100 nm and more."; LOOKUPS with three rows, each showing its source and state: "Routes in the list" (adsb.lol, with a switch), "Aircraft details" (adsbdb.com), "Photos" (planespotters.net, with a switch), and the hint "Routes are asked for as aircraft appear, from adsb.lol whichever feed is chosen; details and photos when you open one."; last reading, failures and data received today |
| Device | ![Device](mocks/img/SettingsDevice.png) | Identical to SigenStorPanel: PERFORMANCE rows ("Last reading" and "Failures in a row" re-pointed at the feed), Restart, Crash details; FIRMWARE version, status, Check automatically, Check now, Install; ON THE NETWORK host, IP, MAC, Rename. **Added: an "About and credits" row.** |

About the name "radar": in SigenStorPanel the only radar is the optional mmWave presence sensor,
labelled **ROOM SENSOR**. SkyRadar keeps that label so that it cannot be confused with the
aircraft radar. There is no on/off switch as such: "off" is the slider's **Never** position, and
with no sensor fitted nothing changes (question 2 in section 10).

Room sensor behaviour, carried over unchanged: the backlight goes fully off when the sensor is
answering, sees nobody, has seen nobody for the set time, and there has been no touch for the
same time. Walking in lights it again, except inside the overnight window, where only a touch
(or BOOT) lights it, for 30 s. A sensor that has been silent for 10 s is ignored, so a loose
wire cannot leave the panel dark.

### 5.10 First boot

| Step | Mock-up | Behaviour |
|---|---|---|
| 1. Choose a network | ![SetupWifi](mocks/img/SetupWifi.png) | After the splash, with no saved network, the sheet opens on the WiFi page with the "CHOOSE A NETWORK" picker and a scan running: up to 16 networks, strongest first, each marked "saved", "password" or "open". Exactly as SigenStorPanel |
| 2. Join | ![SetupJoin](mocks/img/SetupJoin.png) | "Join <SSID>": password field with Show/Hide, the on-screen keyboard, Cancel and a blue Join that is disabled until eight characters are typed. A network is saved only after it actually connects. Exactly as SigenStorPanel |
| 3. Where are you? | ![SetupLocation](mocks/img/SetupLocation.png) | New: latitude and longitude in decimal degrees (north and east positive) on a full-width two-field panel with digit, sign and Next keys. This is a new widget built from the carried kit, not SigenStorPanel's keypad modal (3.3). The text is the Data page's: "Kept on this device and sent only to the feed, to ask for the aircraft near it. A nearby town is close enough." **Continue** is disabled until the latitude is within -90 to 90 and the longitude within -180 to 180; it saves both and starts the radar. **Back** returns to the WiFi page (the network stays saved). A grey **Not now** closes the step without saving |

If step 3 is left with "Not now", or the device restarts before it is completed, no feed is
polled and nothing is asked of any provider; an amber banner "Home location not set. Tap to
set" opens the Data page.

---

## 6. Alert engine

The alert engine is pure logic: it is given each new snapshot, the settings and the time, and it
returns at most one cue and the current banner. It is host-tested.

### 6.1 Rules

| Alert | Fires when | Setting |
|---|---|---|
| **Emergency** | An aircraft in the store has squawk 7500, 7600 or 7700, anywhere on the radar | `al_emerg` |
| **Military** | An aircraft has `dbFlags` bit 0 set, has a position, and its distance from Home is within `al_mil_nm` (or it is anywhere in the store when the setting is "Anywhere on the radar") | `al_mil`, `al_mil_nm` |
| **New aircraft** | An aircraft enters the displayed range that has not been in range within the re-arm time (6.2); sound only, at most one per poll | cue switch on the Sound page (off by default) |

Alerts are evaluated on the unfiltered store: display filters and the "most aircraft shown" cap
never hide an alert, and an alerting aircraft is always drawn and listed (5.7). **Nor does the
store's own cap:** the two alert predicates (`dbFlags` bit 0; squawk 7500, 7600 or 7700) are
evaluated for every record during parsing, before any cap, and aircraft that match, together
with the selected and tracked aircraft and those in the alert memory, are always retained (3.5).
"Anywhere on the radar" means anywhere in the response to the current query. So that a military aircraft can be seen at the alert distance when the
scope is zoomed in, the query radius is widened to cover `al_mil_nm` (section 4.2), unless the
M4 measurement shows that the providers' military list does the job more cheaply. The cost of
widening at large distances is a risk noted in section 10. An alerting aircraft that lies
outside the outer ring is listed and named in the banner, and a direction hint at the ring shows
where it is.

### 6.2 Debouncing and repeat

- **Memory.** The alert state (per alert kind: when the aircraft last alerted, and whether it
  is currently "inside") is kept with the aircraft in the store, which always retains
  alert-relevant aircraft (3.5). When an aircraft leaves the feed its state moves to a small
  side table keyed by hex, where it is held for the re-arm time and then dropped, so entries
  expire by time and nothing is evicted while it still matters.
- **Hysteresis.** An aircraft is "inside" when at or within the distance. It is "outside"
  again only when beyond the distance by a margin (the greater of 1 nm and 10 %), so that an
  aircraft flying along the boundary alerts once, not repeatedly.
- **Re-arm time.** One constant, 20 minutes to begin with: longer than a holding pattern or a
  training circuit that leaves the circle and comes back. Tuned at M8.
- **Repeat "Once"** (default): one alert per aircraft per visit. The aircraft is re-armed only
  after it has been outside, or absent from the feed, for the re-arm time; a brief drop-out does
  not re-alert.
- **Repeat "every N minutes"** (5, 15 or 30): the alert sounds again each N minutes while the
  aircraft stays inside.
- **Emergency** alerts once per aircraft per squawk code: again only if the code changes (7600
  to 7700, say) or after the re-arm time.
- **Seeding.** When the engine has no trustworthy idea of what was already there, the first
  poll fills the memory without announcing everything as new. There are two cases, and they
  differ on purpose:

  | Case | Sound | Wake the screen | Banner, pinned row, ring and edge bar |
  |---|---|---|---|
  | **Cold seed:** the first successful poll after boot, and the first after the alert distance, the home location or an alert switch is changed | none | no | **none**: aircraft already inside are recorded as already alerted |
  | **Resume seed:** the first successful poll after polling was paused (backlight off with "Wake the screen" off) or after a feed gap of more than five minutes | none | no | **shown** for every aircraft currently inside (the banner names the nearest), steady and without the pulse |

  So a restart or a changed setting never ends in a burst of alerts, and someone who walks
  back into the room still sees that a military aircraft is inside the distance, without being
  startled by a sound for something that may have been there for an hour. Aircraft that arrive
  after either seed alert normally.
### 6.3 Priority

Only the most urgent cue sounds per poll: **emergency > military > new aircraft**. The banner
shows the most urgent active alert; if several aircraft qualify, it names the nearest and adds a
count ("+2 more"). Alert banners outrank system banners.

### 6.4 Presentation

| Element | Behaviour |
|---|---|
| Banner | Capsule at y 28, height 46, radius 23, 20 px text, red `#2E0E0E` background with `#FF453A` text. "Military aircraft · RRR4521 A400M · 18 nm NW" or "Emergency · <callsign> squawking 7700 · 12 nm E". It stays while the condition holds (at least 10 s) and is cleared when the aircraft is opened or leaves |
| Tap on the banner | Opens that aircraft's detail. In tracking mode it stops tracking first (5.7) |
| Edge bar | SigenStorPanel's edge bar (inset 12 px, corner radius 36, stroke 8 px) pulses in the alarm colour for a few seconds, then stays lit while the banner is up |
| Scope | The alert distance is drawn as a dashed ring (when it lies inside the displayed range); the aircraft keeps its military or emergency symbol and gains a ring. It is drawn whatever the filters say, and in tracking mode too |
| List | The aircraft's row is pinned to the top and tinted |
| Sound | One cue (6.6), subject to 6.5 |

### 6.5 Quiet hours, the empty room and "Wake the screen"

| Situation | Sound | Backlight |
|---|---|---|
| Normal (someone present, outside the overnight window) | plays | already on; a dimmed screen is lifted to full |
| Overnight window, "Alert in quiet hours" off (default) | **silent** | stays off; the banner is waiting when the screen is next lit |
| Overnight window, "Alert in quiet hours" on | plays | lit for 30 s by the alert if "Wake the screen" is on |
| Room sensor answering and seeing nobody | **silent** | off; lit for 30 s by the alert only if "Wake the screen" is on |
| Volume 0, or the cue's switch off | silent | as above |
| During a firmware install | silent | held dark |
| The screen is lit again after polling was paused ("Wake the screen" off) | **silent** (resume seed, 6.2) | already lit by whatever woke it; the banner, pinned row and ring are shown for aircraft inside the distance |
| First poll after boot or after an alert setting is changed | **silent** (cold seed, 6.2) | no change; nothing is shown for aircraft already inside |

So SigenStorPanel's quiet rule ("Silent in the overnight hours, and while the room sensor sees
nobody") wins for sound unless the owner switches on "Alert in quiet hours" (decided by the owner
on 12 December 2026: whether alerts show in quiet hours is an option). "Wake the screen" governs
the backlight in an empty room, and overnight only when that option is on. A banner raised while nobody was there stays up while the
condition holds, so someone walking in sees it. While the backlight is off, alerts can only fire
at the slow background cadence of section 4.2 (one poll every 30 s), and only if "Wake the
screen" is on. With it off, polling stops; when the screen is next lit the first poll is a
resume seed (6.2), so aircraft then inside the distance get the banner, the pinned row and the
ring but no sound. This is the same rule in both sections, and it is a row of the alert-engine
tests (7.3).

### 6.6 Sound signatures

Cues are synthesised by the carried-over tone engine (sine plus a second partial, short attack,
exponential decay, 16 kHz I2S, its own task, alerts jump the queue). Each cue must be
recognisable without looking. The alert figures are SkyRadar's own and are deliberately unlike
each other in contour, not only in length:

| Cue | Signature (starting point; tuned by ear at M8) |
|---|---|
| When it starts | Four rising notes, as SigenStorPanel |
| Taps | A 45 ms tick per click |
| New aircraft | One soft note |
| Military alert | Three notes, low, high, low, played once |
| Emergency | Two notes a wide interval apart, alternating quickly four times: the most insistent of the set |
| Preview | The short note SigenStorPanel plays when the volume slider is released; not switchable |
| Test (Sound page) | Plays the cue at the current volume, ignoring the quiet rule |

Switching a cue on in the Sound page plays it once, as in SigenStorPanel. The cue enumeration
is stored in `snd_mask`, so it is append-only once released. On a V2.0 board
the codec and analogue amplifier may pop on enable; the amplifier settle time is checked at M1
and M8.

---

## 7. Simulator and testing

### 7.1 The `sim` environment

`pio run -e sim && .pio/build/sim/program` builds and runs a native SDL2 program that uses the
same LVGL, the same `lv_conf.h`, the same screens and the same logic as the device. Only the
display and input back ends differ. The window is exactly 1024 x 600 with no HiDPI scaling, so
one window pixel is one panel pixel. It needs SDL2 and libcurl.

| Flag | Purpose |
|---|---|
| (none) | Run with the mock traffic generator |
| `[fixture-dir]`, `--fixtures` | Replay JSON fixtures from `test/fixtures/` |
| `--shot <dir>` | Render every screen, every settings page and every modal for every fixture, save an image of each, exit non-zero on any failure, print LVGL pool usage |
| `--selftest` | Run all host tests before any SDL or LVGL set-up and return non-zero on failure |
| `--live` | Poll the real feeds with libcurl on a thread, using a home location saved under the user's own configuration directory (never in the repository) |

Keys step the range, select and track aircraft, open the settings sheet, raise each alert and
cycle banners.

### 7.2 Mock traffic and fixtures

- **Mock traffic generator.** About twenty aircraft moving plausibly round a fictional "Home" in
  southern England: airliners with realistic callsigns and types (BAW, EZY, RYR, VIR, DLH, UAE
  and others), a helicopter, a light aircraft, one military A400M with an RRR callsign, one
  aircraft on the ground. It is the same cast as the mock-ups, so the simulator's screenshots
  match them. Scripted events: an aircraft appears, one leaves coverage, the military aircraft
  crosses the alert distance, one aircraft squawks 7700.
- **Fixtures** in `test/fixtures/`, written by `tools/make_fixtures.py` in the documented
  response shape. They cover: a normal response; a military entry (`dbFlags` bit 0); a 7700; an
  aircraft with `alt_baro` equal to `"ground"`; entries with missing fields; a `~` hex; an empty
  `ac` array; a 200 with no array; the legacy `aircraft` key; a 200-aircraft response for
  timing; more than 512 entries with the military entry the farthest; the same with the
  selected aircraft the farthest; a truncated body; a body larger than the buffer; names with
  accented and non-Latin letters.
- **Recorded responses.** Real responses are recorded at M4 to check the fixtures against
  reality. They are kept locally and are not committed, because adsb.fi's data is for personal
  use only and a recording describes the sky over the owner's home. Any fixture derived
  from one is re-centred on the fictional Home and has its identities replaced.
- **Sample data rule.** All sample data is plausible fiction. No invented photographer and no
  real person is ever presented: the credit reads "Photo: [photographer] · planespotters.net"
  and the photo placeholder is a drawn silhouette.

### 7.3 Host-testable pure logic (`--selftest`)

SigenStorPanel has no unit-test framework; its tests are hand-rolled `check()` functions run by
`--selftest`, and SkyRadar follows that.

| Area | What is tested |
|---|---|
| Pacing | Per-host state shared by every request kind (area, follow, military list, routeset, adsbdb, planespotters API, image host); the minimum gap across kinds on one host; 429 with and without `Retry-After`, tripling and the return to normal; 403 parking steps; a 403 on routeset parking adsb.lol as a feed; lookup hosts parked without touching the feed; transport-failure gaps; "body too large" not causing fail-over; fail-over order; counter rollover |
| Parser | Every fixture; optional fields; `"ground"`; string squawks; callsign trimming; `dbFlags`; both array keys; truncated and oversized bodies; name folding |
| Geometry | Distance, bearing, destination, projection and its inverse, compass words, unit conversions, the antimeridian |
| Aircraft store | Merge, expiry scaled to the poll interval, the empty-response gate, nearest-first order, filters and their always-shown exceptions, the cap with military, emergency, selected and tracked aircraft retained, trail storage and thinning, dead reckoning and its limits |
| Alert engine | Each rule, hysteresis, repeat modes, the re-arm time, the cold seed and the resume seed (including "screen lit again with a military aircraft already inside": banner, no sound), priority, quiet hours and the empty room, alerts during tracking |
| Rendering helpers | Label de-cluttering, hit testing, clipping to the outer ring, invalidation-area counting |
| Feed selection | Query radius and margin, the interval floors, the dimmed and background cadences, when a follow request is sent, "left coverage" (track, zoom to 5 nm, tracking survives) |
| Photo | Start-of-frame detection; a baseline and a progressive test image |
| Carried over | Overnight window, room-sensor parser, button gestures, display rotation, settings clamping |

### 7.4 Screenshots for the documentation

Once M3 is reached, `--shot` output replaces the hand-made mock-ups as the images in the
documentation, so the documents always show what the firmware draws. Two points from
SigenStorPanel are **to verify**: whether `--shot` runs headless under SDL's dummy video driver
(a software-renderer fallback or a virtual display may be needed in CI and in cloud sessions),
and the conversion of its BMP output to PNG, which is not scripted there and gets a small tool
here.

### 7.5 Continuous integration

SigenStorPanel's workflow is reused with two jobs on every push and pull request: build the
firmware, and build the simulator and run `--selftest` (a separate job, so that a simulator
failure never blocks a firmware build). The `dev` branch is added to the triggers. On `dev`
and on pull requests CI builds and runs the selftest and nothing else: the packaging and Pages
jobs are conditioned on the branch being `main` **as well as** on `PAGES_ENABLED`, which is
checked in the workflow file when it is carried over at M2 (to verify against SigenStorPanel's
`build.yml`). Packaging and publishing are described in section 9; they stay switched off until
the first release is approved.

---

## 8. Milestones

Each milestone ends with a short note in this plan recording what was found, and with every "to
verify" it touched either confirmed or re-stated.

| # | Milestone | Acceptance criteria |
|---|---|---|
| **M0** | Plan and mock-ups (this) | `docs/PLAN.md`, `docs/BRINGUP.md`, the draft board header and the mock-ups for all fourteen screens exist; the owner has read the plan and answered, or deferred, the questions in section 10 |
| **M1** | Day-one hardware bring-up | Every step of `BRINGUP.md` done and its record sheet filled in; factory firmware backed up; board revision and chip revision known; `.gitignore` and `src/secrets_local.h.example` committed before any test build (9.1); a test build shows colour bars, reads touch at the four corners, joins Wi-Fi, survives a P4-only reset, completes one validated HTTPS GET at 25 nm with handshake time and heap figures logged with and without keep-alive, and plays a tone; `src/board_crowpanel_90.h` committed with dated confirmations; the desk measurements of 4.3 (items 1 to 7) and device item 8 recorded in this plan, including `dbFlags` bit 0 seen on a known military aircraft on both providers |
| **M2** | Platform port | SigenStorPanel's platform layer builds for the 9" under the new names (`skyradar` namespace, hostname, slugs); the settings sheet opens by a swipe up from the scope area and by the handle, closes by swipe down and Done, and reopens on the last page, with Display, WiFi and Device pages working on the glass; first-boot network picker and join panel work; the room sensor (if fitted), overnight window, upside-down mounting, tap sound and crash details work; **touch targets:** switches, Forget, Check now, Install, Rename, Restart, Crash details, Test, saved-network rows, the FROM and UNTIL steppers, tabs and Done each respond to a touch anywhere in a 56 px target centred on them (extended click areas, 2.4), checked on the glass at 132 ppi; the arrows U+2192, U+2191 and U+2193 confirmed present in the Montserrat TTF or replaced by drawn arrows; the rollback hook of 3.8 in place and the core's behaviour verified; the CI workflow carried with packaging conditioned on `main`; `UPSTREAM.md` and `NOTICE` written |
| **M3** | Simulator with mock traffic | `pio run -e sim` builds; the simulator shows the main screen with the mock cast; `--selftest` passes with geometry, parser and store tests; `--shot` produces every screen so far; CI runs both jobs on `dev` |
| **M4** | Live feed | The device polls adsb.fi at the set cadence with the User-Agent, validated TLS and the connection policy of 4.8, fails over to adsb.lol and back, and obeys the per-host pacing rules (demonstrated with a test double returning 429, 403 and an oversized body); the body is buffered in PSRAM, inflated if gzip is honoured, and parsed with the filter; feed status and banners are correct. **Soak:** over 24 hours at the default 5 s with the screen held in use, there are zero restarts and zero 4xx answers from any provider in the log, and the minimum free internal heap and the largest free internal block never fall below the limits set at M1 (largest block at least twice the measured TLS need; both limits are written into this row once M1 has the figures). Bytes per day and device items 9 and 10 of 4.3 are written into this plan |
| **M5** | Radar and list | Main screen as the mock-up, less the coastline and airports (they arrive at M9 and their switches are hidden until then), on the device: scope with rings, symbols by altitude, military and emergency symbols, de-cluttered labels, trails, range buttons through all seven steps, the legend; the list sorted by distance and updated in place; dead reckoning between polls; the Radar settings page with units and filters. **Performance, with the 20-aircraft cast and with the 200-aircraft fixture:** the UI loop is never blocked for more than 50 ms and the scope keeps at least 15 frames a second while dead-reckoning (provisional figures: they are re-set once after the first measurement on the device, written here, and then frozen as the pass condition); the sweep's default and the `max_ac` default are decided from the same measurement |
| **M6** | Detail, lookup and photograph | Tapping an aircraft on the scope or in the list opens the detail card; registration, type, operator and route appear with correct loading and "not available" states, and the route agrees with the list row; a photograph is shown with a credit built from its source, for both baseline and progressive files; **while a photograph downloads and decodes, a touch is answered within 100 ms and no feed poll is delayed by more than one poll interval**; negative results are cached; planespotters' API terms have been read first-hand and recorded in 4.7; the owner has decided question 7, and photographs ship switched off by default (`lk_photos` false) unless that decision allows them |
| **M7** | Tracking mode | Track shows only that aircraft with its recorded track line surviving range changes; the hidden count, auto range, telemetry and altitude profile work; tracking ends on Stop and automatically when the aircraft leaves coverage; **with Auto range off, tracking an aircraft at about 40 nm and stepping the range down to 5 nm, tracking is still running and the telemetry still updating five minutes later** (the follow request, 4.2); a military alert raised while tracking shows its banner and aircraft, and tapping the banner stops tracking and opens the detail |
| **M8** | Alerts and sounds | Military and emergency alerts behave as section 6 in the simulator's scripted scenarios and on the device, including the fixture with more than 512 aircraft and the resume-seed case; the banner, edge bar, pinned row and alert ring appear; tapping the banner opens the aircraft; quiet hours, the empty room and "Wake the screen" behave as the table in 6.5; the Alerts and Sound pages work, including Test; **the owner, not looking at the screen, names each of the three alert cues (Military, Emergency, New aircraft) correctly five times out of five in random order** |
| **M9** | Base map | Coastline and airports are generated at build time by our own scripts from Natural Earth 1:10m and OurAirports (large and medium airports with an IATA code), drawn in the cached background and toggled from settings; **a range change repaints the scope within 300 ms on the device** at every range step; flash use recorded |
| **M10** | OTA, CI, installer and first release | Packaging produces the firmware image, the merged image and the manifest per board slug; the browser installer flashes a blank board; a device updates itself from the staging manifest (9.2); **rollback test:** a correctly built and correctly sized image whose only change is a deliberate panic in `setup()` after the Arduino runtime has started is installed over the air, and the previous version is running again within two boots, with no cable (an image refused by the updater before it is written does not count as a rollback); "About and credits" is complete; README and screenshots come from the simulator. **The release itself (version bump, push to `main`, tag) happens only on the owner's explicit approval** |

Order and dependencies: M1 needs the board. M3 does not, and can run in parallel with M1 and M2.
M9 is independent of M6 to M8 and can be brought forward if a bare scope proves hard to read.

---

## 9. Working agreement

### 9.1 Branches and commits

- Development happens on a `dev` branch (or short-lived branches merged into it), in regular
  small commits, each of which builds. `dev` does not exist yet: M0 was written on a session
  branch, and **`dev` is created from the M0 commit** once the owner has accepted the plan.
- Commits are pushed to `dev` routinely, **without asking**. On `dev`, CI builds and runs the
  selftest only; it cannot package or publish (7.5).
- **Asked first, every time:** anything that touches the version constant, `main`, a tag or the
  `PAGES_ENABLED` variable (including the staging route of 9.2).
- **No version bump, no tag, no release and no push to `main` without the owner's explicit
  approval.**
- Why `main` is special: in SigenStorPanel's pipeline, which SkyRadar inherits, a push to `main`
  packages the firmware and publishes it to GitHub Pages, and devices check the manifest on
  Pages. **A push to `main` with a bumped version therefore already ships to devices**, with or
  without a tag; the tag only adds a GitHub Release. `main` is protected by convention, and
  until the first approved release the repository variable `PAGES_ENABLED` stays unset so that
  nothing can be published by accident.
- The firmware version lives in one place (`src/board_config.h`). It stays at a development
  value until the owner chooses the first release number.
- SigenStorPanel's `.gitignore` excludes `docs/PLAN.md` and `CLAUDE.md` as private notes. In
  SkyRadar this plan is tracked on purpose, so that line is not carried over. Pages on a free
  plan needs a public repository, so nothing private is ever committed: no home coordinates, no
  Wi-Fi credentials, no feed recordings, no factory firmware backup.
- **`.gitignore` comes before the first test build.** The repository has none yet (only
  `.gitattributes`). It is the first commit of M1, before any bring-up sketch is added, and
  lists: `.pio/`, `src/secrets_local.h`, feed recordings (`recordings/`, `*.feed.json`), the
  factory firmware backup (`*.factory.bin`, `backup/`), and the simulator's local
  configuration.
- **Bring-up secrets.** Until the on-glass set-up exists (M2), a test build has to be told the
  Wi-Fi name, the password and a query centre. They live in an untracked `src/secrets_local.h`.
  A committed `src/secrets_local.h.example` holds placeholders and the fictional centre of the
  sample data. The device query at M1 can use that fictional centre: it measures the handshake
  and the heap, not the owner's sky. From M2 the file is deleted and the values come from the
  glass.

### 9.2 Release procedure (for M10, on approval)

1. The owner approves the release and its version number.
2. Bump the version; run the device build, the simulator build and `--selftest`.
3. Merge to `main` and push: CI packages and Pages publishes, which offers the update to devices.
4. Tag `vX.Y.Z`; packaging refuses a tag that differs from the version in the source.

**Staging, for the M10 update and rollback tests.** The updater only accepts validated HTTPS,
and `PAGES_ENABLED` is unset until the first approved release, so the test needs a hosted
manifest before anything is released. The route: a **staging slug** on the same GitHub Pages
site (`panel-9.0-staging`, or `panel-9.0-v2-staging`), published by a manually started workflow
from `dev`. A staging build is the only firmware whose manifest address points at that slug;
released firmware never reads it. Because it needs Pages switched on, **it is done only when the
owner approves it** (question 11); no device in the field can be affected, since none has been
released. If the owner would sooner not publish anything before the release, the alternative is
to run the update and rollback tests as the first step of the approved release itself, against
the real slug, before the address is given to anyone.

### 9.3 Licensing and provenance

- **`NOTICE`** of SkyRadar's own: platform code derives from SigenStorPanel by the same author;
  esp-web-tools (Apache-2.0, vendored with its licence); Montserrat (SIL OFL 1.1); the EK79007
  init sequence used through GFX Library for Arduino, not copied; `stb_image` (public domain) if
  adopted; miniz (MIT) if gzip is adopted; Natural Earth and OurAirports data; and a credit to
  capsule-radar for ideas and field experience (no code, data or asset).
- **`UPSTREAM.md`** records the SigenStorPanel source commit **`7d116c8`** (version 0.2.7) and,
  for each carried file, whether it is verbatim or adapted.
- **Nothing is copied from capsule-radar**: no source, no generator script, no generated data
  header, no image. Endpoints, field names, rate limits and standard formulas (haversine,
  bearing, Douglas-Peucker) are facts and methods; the implementation is independent.
- **Clean-room rule.** capsule-radar is PolyForm Noncommercial and SkyRadar's own licence is
  undecided, so resemblance of structure matters as well as copying. Whoever implements host
  pacing, the feed watchdog, the alert engine and its memory, or the radar renderer **works from
  this plan only and does not open capsule-radar's source or tests**, before or during that
  work. The numbers in sections 4.2 and 6 are derived from the providers' own published rules,
  from SigenStorPanel, or are SkyRadar's own with their reasons given, and are tuned from
  SkyRadar's own measurements. The research notes on capsule-radar stay outside the repository.
- **Nothing is copied from Elecrow's examples**, which carry no licence; they are used for pins,
  timings and register facts only.
- SigenStorPanel has no `LICENSE` file, and SkyRadar's own licence is the owner's decision
  (section 10). Library licences (LVGL, ArduinoJson, SensorLib, GFX) are to verify when
  `NOTICE` is written.
- Data-source terms are obligations in their own right (section 4.7).

---

## 10. Risks and open questions

### 10.1 Questions for the owner

1. **Board revision (not yet known).** Is the unit V1.x or V2.0? It decides the build environment
   (`esp32-p4` or `esp32-p4_r3`), the sound driver and the OTA slug. Answered at M1 from the
   silkscreen and the chip revision.
2. **"Radar on/off". Answered:** it is the room sensor switching the screen off when nobody is
   around, as on SigenStorPanel's Display page.
3. **Home location, and a web page later.** Version 1 takes latitude and longitude on the keypad
   and stores them only on the device. Is typing decimal degrees acceptable? Is a web page for
   set-up (for example a map to pick the location) wanted in a later phase? Is rounding the
   query centre to about 0.6 nm (section 4.9) wanted?
4. **airplanes.live.** Does the owner feed airplanes.live, or want to? Its public access is
   contested, so it is off by default and has no control in the v1 mock-ups. If the owner feeds
   it, a third choice is added to the Feed control.
5. **Licence for SkyRadar.** SigenStorPanel has none stated. Which licence, if any, should
   SkyRadar carry? All live data sources are non-commercial whatever the code's licence.
6. **Units default.** Aviation units (nm, ft, kt) are the default. Is that the right default for
   the owner's use?
7. **Photograph link and credit.** planespotters' terms (second-hand, to be read first-hand
   before M6) ask for the photographer's credit and a link to the photo's page. Is a QR code
   shown on tapping the photo acceptable, and should planespotters be asked, given that the
   firmware will be distributed? Until this is decided, photographs ship switched off, with the
   drawn silhouette in their place.
8. **Alerts in quiet hours. Answered:** an option, "Alert in quiet hours" on the Alerts page,
   off by default (6.5).
9. **GitHub Pages address.** Updates are assumed to be served from the owner's GitHub Pages
   under `/SkyRadar/<slug>/`, as SigenStorPanel's are. To confirm before M10.
10. **BOOT key.** The plan gives a short press "step the range outwards" and a 2 s hold "back to
    the main screen" (5.7). Are those the wanted actions, or should the key do nothing but wake
    the screen and restart?
11. **Staging for the update test.** Testing over-the-air update and rollback before the first
    release needs a staging slug published on GitHub Pages (9.2). Approve that when M10 comes,
    or run those tests as the first step of the approved release?
12. **Routes and adsb.lol.** Routes for the list come from adsb.lol whichever feed is chosen,
    which sends each listed aircraft's callsign and position there. The Data page has a switch
    for it, on by default. Is on the right default?
13. **How often to read the feed.** To be a considerate user of volunteer feeds, the plan reads
    less often when the screen is dimmed (every 15 s) and at long ranges (10 s at 100 nm, 20 s
    above), and stops when the screen is off unless "Wake the screen" is on. Is a slower dimmed
    picture acceptable?
14. **"Full track line".** The track line can only cover what SkyRadar itself has received:
    about five minutes before Track is pressed, then everything until tracking ends. The
    feeds do not supply a flight's earlier path. Is that what was meant?
15. **Most aircraft shown.** The default is provisionally 200 (the list and scope show
    everything up to that), to be fixed from the M5 measurement. Is a lower default wanted for
    a calmer picture?
16. **"Not now" at set-up.** The "Where are you?" step gains a grey "Not now" so that a device
    can be set up before the coordinates are to hand; the radar then waits behind a banner. Or
    should the step be compulsory?

### 10.2 Risks

| Risk | Likelihood and effect | Mitigation |
|---|---|---|
| The board is V2.0 | Likely. A different board definition, an ES8311 driver to write, an unproven `esp32-p4_r3` build with esp-hosted | M1 settles it on day one; sound is behind a board-level switch; ES8311 work is confined to M1 and M8 |
| The 9" glass does not light with the 10.1" settings | Low; Elecrow's examples are byte-identical between the two sizes | Fallback timings in `BRINGUP.md` |
| I2C dead on a rev v3.x chip without LDO4 | Unknown | Acquire LDO channel 4 at 3300 mV |
| Internal RAM pressure from esp-hosted and TLS | Known from the 10.1"; a crash or a stuck feed | 20-line draw buffer, all large buffers in PSRAM, one TLS session at a time, heap figures in every failure log, a 24-hour soak at M4 |
| Feed bodies are larger than estimated, or polls time out near a hub | Unmeasured. Slow polls at 250 nm | Desk measurement at M1; interval floors by radius; buffer at twice the largest measured body; a defined "body too large" result that steps the radius down and does not fail over; gzip as a planned item; the store cap with alert-relevant aircraft retained |
| SkyRadar is a heavy user of volunteer feeds | Estimated 2 to 3 GB a day at the defaults if never dimmed (to verify) | Slower cadence when dimmed; floors by radius; gzip; bytes per day shown on the Data page and recorded at M4; one kept-alive connection instead of a handshake per poll |
| Keep-alive does not hold through esp-hosted, or handshakes are slow | Unmeasured | Measured at M1 (4.3 item 8); the fallback in 4.8 raises the shortest interval to ten times the handshake time |
| `dbFlags` bit 0 is missing or unreliable on a provider | Unverified first-hand; it would break the headline alert | Checked at the desk at M1 (4.3 item 4), not discovered at M8; if one provider lacks it, the military alert uses the other provider or the `/mil` list |
| A large military alert distance forces large queries | A 250 nm "Within" means a 250 nm query on every poll | The 20 s floor applies; the providers' `/mil` list is measured at M4 and replaces widening if it is cheaper (4.2) |
| A provider changes policy (key required, feeder-only, new limits) | Has happened three times in 14 months | Provider table with settings-level control; two independent providers; back-off that never hammers; airplanes.live held in reserve |
| The device is rate-limited or temporarily blocked | Possible if pacing is wrong | Pure, host-tested pacing keyed by host and shared by every request kind; 404-safe lookups; no retries on 4xx; three 403s park a host until restart |
| Photographs are progressive JPEG and slow to decode | Reported, unverified | Software decoder on the network task; measure at M6; the placeholder remains a valid state |
| Photograph terms cannot be met on a device | The link requirement, the credit wording, resizing | Terms read first-hand before M6; credit built from the photo's source; letterboxing, not cropping; QR code; ask planespotters; photographs have their own switch (`lk_photos`) and ship off if question 7 is not settled |
| Scope rendering is too slow at 1024x600 with many aircraft | Unmeasured on the P4 | Cache, custom draw and partial invalidation from the start; sweep and animation enabled only after measurement; a numeric pass condition at M5 with a 200-aircraft fixture; the "most aircraft shown" cap set from it |
| `--shot` does not run headless | Unverified in SigenStorPanel | Software renderer or virtual display; settle at M3 |
| An accidental release | A push to `main` with a bumped version ships to devices | Section 9: `dev` branch, packaging conditioned on `main` and on `PAGES_ENABLED`, which stays unset; approval required |
| A secret is committed during bring-up | The repository has no `.gitignore` yet and M1 needs Wi-Fi credentials | `.gitignore` and `secrets_local.h.example` are the first commit of M1 (9.1) |
| A bad update cannot be undone | The core's default may mark any image valid at once (to verify) | Section 3.8: delayed mark-valid; a defined rollback test at M10 |
| Third copy of the platform code drifts from SigenStorPanel | Certain, slowly | `UPSTREAM.md` records the source commit and file classes; fixes are compared by hand |
| Licence contamination | Low if the rules are kept | Nothing from capsule-radar or Elecrow is copied; the clean-room rule of 9.3 for the modules nearest to capsule-radar; numbers derived from primary sources or our own measurements; own generator scripts for map data |

### 10.3 Everything still marked "to verify", in one place

| Area | Item | Settled at |
|---|---|---|
| Hardware | Board and chip revision; `esp32-p4_r3` build; one image for both revisions; EK79007 table on this glass; touch address and orientation; LDO4; GPIO29; BOOT key after boot; C6 firmware version; speaker path and amplifier polarity; power draw; partition table contents | M1 |
| Feeds | Payload sizes and counts; gzip; adsb.fi v3 keys; which optional fields each provider sends; **`dbFlags` present, and bit 0 set on a known military aircraft, on both providers**; chunked framing and keep-alive; User-Agent rules; adsb.lol's HTTP/1.0 refusal; adsb.lol's single-aircraft path and what `/hex` returns for an unseen aircraft; the size of `/mil`; airplanes.live access; adsb.lol live-data licence wording | M1 (desk), per 4.3 |
| Feeds on the device | TLS handshake time and heap cost with and without keep-alive (M1); framing through `HTTPClient`, connection survival between polls, inflate (miniz or ROM `tinfl`) availability and cost, bytes per day, soak limits, watchdog periods (M4) | M1, M4 |
| Lookups | adsbdb rate limits; **planespotters' API terms read first-hand at `planespotters.net/photo/api`: credit wording ("©" or not), the link requirement, permitted resizing or letterboxing, the 24 h cache limit**; thumbnail sizes and progressive files; airport-data terms (it stays disabled until found) | before M6 |
| Decoding | Progressive decode time on the P4 | M6 |
| Map data | OurAirports' public-domain statement; generated sizes | M9 |
| Rendering | Redraw cost, frame rate, sweep cost on the P4; the frozen M5 figures; the `max_ac` default | M5 |
| Fonts | Whether Montserrat Medium contains U+2192, U+2191 and U+2193 | M2 |
| Cadence | The dimmed and background intervals, the radius floors, the re-arm time, the alert figures | M4, M8 |
| Tooling | `--shot` headless; BMP to PNG step; library licences; SigenStorPanel's `build.yml` job conditions | M2, M3, M10 |
| Updates | That Arduino-ESP32 3.3.8 marks a pending image valid in `initArduino()` unless `verifyRollbackLater()` is overridden, and that the pioarduino bootloader has application rollback enabled (3.8) | M2 |
