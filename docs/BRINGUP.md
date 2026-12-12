# SkyRadar: day-one hardware bring-up checklist

Board: Elecrow CrowPanel Advanced 9" ESP32-P4 HMI AI Display (1024x600 IPS, capacitive touch).

**Nothing in this document has been seen on the real 9-inch board.** Every value comes from
Elecrow's published example code and Eagle schematics, and from the owner's 10.1-inch sibling
board, which shares the P4 pin map and is proven on a V1.2 unit running SigenStorPanel. The
purpose of this checklist is to turn each "to verify" into a dated "confirmed on hardware" note
before any SkyRadar feature work depends on it.

Related files:

- [`board_crowpanel_90.h.draft`](board_crowpanel_90.h.draft): the draft board header, in the same
  style as SigenStorPanel's `src/board_crowpanel_101.h`. It becomes `src/board_crowpanel_90.h`
  in milestone M1, once its `TODO(confirm on hardware)` notes have been worked through.
- [`PLAN.md`](PLAN.md), section 2 (hardware) and milestone M1.

Elecrow's example code has no top-level licence file. Use it for facts (pins, timings, register
values) only; copy none of it.

## 1. Which revision is it? (decide this first)

The 9-inch board exists as V1.0, V1.1, V1.2 (V1.3 is electrically identical to V1.2) and V2.0.
V2.0 is marked "latest" by Elecrow, so a unit bought now may be V2.0. The revision decides the
build environment and the sound driver, so it is the first thing to establish.

| Sign | V1.1 / V1.2 / V1.3 | V2.0 |
|---|---|---|
| Silkscreen | V1.1, V1.2 or V1.3 | V2.0 |
| Push-buttons | two (RESET, BOOT) | three (adds K1, the ESP32-C6 BOOT button) |
| Backup cell for a real-time clock | none | present (ML414H) |
| Microphones | one | two |
| Chip revision in the boot log or from esptool | v1.x | v3.x ("P4 V3.2" per Elecrow) |
| I2C scan | 0x2F and the GT911 only | also 0x18 (ES8311), 0x41 (ES7210), 0x51 (PCF8563; datasheet address, to verify) |

Consequences of the answer:

| Item | V1.x | V2.0 |
|---|---|---|
| pioarduino `board` | `esp32-p4` | `esp32-p4_r3` (to verify that pioarduino 55.03.38-1 ships a working `esp32-p4_r3` with esp-hosted pin setting) |
| Speaker path | I2S straight into two NS4168 amplifiers, no MCLK | I2S into an ES8311 codec (I2C 0x18, MCLK on GPIO24), then an NS4263B amplifier; the direct-I2S code is silent |
| J7 header | IO2 on pin 9, IO3 on pin 11, GPIO25 on pin 17 | pin 9 is GND, IO2 on pin 11, IO3 on pin 13; GPIO25 is not on the header |
| One firmware image for both? | to verify; assume two build environments and two OTA slugs until proven otherwise | |

A V1.0 board (1-bit SDIO, different data-line order) is not supported.

## 2. Record sheet

Fill this in as the steps are done. It is copied into `docs/HARDWARE.md` at the end of M1.

| Fact | Expected | Observed | Date |
|---|---|---|---|
| Silkscreen revision | V1.2, V1.3 or V2.0 | | |
| Chip revision | v1.x or v3.x | | |
| MAC address | n/a | | |
| Flash size | 16 MB | | |
| PSRAM size | 32 MB | | |
| Factory firmware backup SHA-256 | n/a | | |
| I2C devices before touch reset is released | 0x2F (STC8 power MCU) | | |
| I2C devices after touch reset is released | 0x2F, and 0x5D or 0x14 (GT911); V2.0 adds 0x18, 0x41, 0x51 | | |
| LDO4 had to be acquired for I2C to work | no on the 10.1" (rev v1.3 chip); unknown on rev v3.x | | |
| DSI settings that gave a stable picture | 2 lanes, 1000 Mbps, 51 MHz, VFP 21 | | |
| Image orientation relative to the connectors | unknown | | |
| Touch address | 0x5D or 0x14 (the 10.1" answered 0x14) | | |
| Touch mirror X / Y | false / false | | |
| Lowest visible backlight duty (0..255) | unknown | | |
| GPIO29 affects the backlight | probably not (MOSFET marked not fitted) | | |
| esp-hosted host version / C6 slave firmware version | 10.1" shipped with slave V2.12.3 | | |
| Wi-Fi survives a P4-only reset | yes, with reset on GPIO32 | | |
| Free internal heap / largest block before, during and after an HTTPS GET | 10.1": about 390 KB free at boot | | |
| TLS handshake time; second GET on the same connection (keep-alive) works | unknown | | |
| `dbFlags` bit 0 seen on a known military aircraft: adsb.fi / adsb.lol | expected on both | | |
| Body size at 50 / 100 / 250 nm, plain and gzip: adsb.fi / adsb.lol | estimates 80 to 140 KB, 200 to 320 KB, 0.7 to 1.0 MB | | |
| Speaker path | direct I2S (V1.x) or ES8311 (V2.0) | | |
| Amplifier enable polarity on GPIO30 | LOW enables | | |
| BOOT key readable on GPIO35 after boot | pressed = LOW | | |
| Current at 5 V: backlight 100 % / 50 % / off | 10.1" measured 8 to 10 W with the screen on | | |

## 3. Before powering anything of ours

1. **Read the silkscreen revision** and note the number of push-buttons, whether there is a coin
   cell, and whether there are one or two microphone holes (table in section 1).
2. Connect the **"UART" USB-C port** (CH340K bridge, USB ID 1A86:7522; macOS needs the WCH
   driver). Use a 5 V 2 A supply or a powered hub. The other USB-C port ("USB 2.0") is the P4's
   native USB and is not used.
3. Run `esptool.py --chip esp32p4 read_mac`, `chip_id` and `flash_id`. Record the MAC, the
   **chip revision** and the flash size. Do this before every flash if other ESP32 boards share
   the desk.
4. **Back up the factory firmware**: 16 MB from offset 0x0, with its SHA-256, and capture the
   factory boot log at 115200 baud. On the 10.1" the full read needed 230400 baud in 1 MB pieces.
   Keep the backup outside the repository.
5. Watch the factory demo. It confirms that the panel, touch, speaker and (through its settings)
   Wi-Fi all work before our code is blamed for anything. Note the image orientation relative to
   the connectors.

## 4. First firmware (minimal, serial only)

**Before the first test build is committed:** the repository has no `.gitignore` yet. Add it
first (PLAN.md section 9.1), listing `.pio/`, `src/secrets_local.h`, feed recordings and the
factory firmware backup. The test builds of steps 11 to 13 need a Wi-Fi name, a password and a
query centre before the on-glass set-up exists; they are read from an untracked
`src/secrets_local.h`, and a committed `src/secrets_local.h.example` holds placeholders and the
fictional centre used by the sample data. Nothing real is ever committed.

6. Pick the board definition from step 3 (`esp32-p4` or `esp32-p4_r3`). Boot a hello-world that
   logs the chip revision, PSRAM size (expect 32 MB) and free internal heap. Upload at 460800
   baud (921600 dropped on the 10.1").
7. **I2C scan** on SDA GPIO45 / SCL GPIO46 at 400 kHz, once before and once after releasing the
   GT911 reset (GPIO40). Expect 0x2F always; 0x5D or 0x14 after reset; 0x18, 0x41 and 0x51 only on
   V2.0. If the scan is empty, acquire **P4 LDO channel 4 at 3300 mV** and scan again. LDO4 feeds
   the pull-ups of the touch I2C bus; the 10.1" works without acquiring it, but that is unproven
   on a rev v3.x chip.

## 5. Display and touch

8. Bring up the DSI panel with the 10.1" settings: EK79007 init table as shipped in GFX Library
   for Arduino 1.6.8, 2 lanes, 1000 Mbps, 51 MHz pixel clock, horizontal 70/160/160, vertical
   10/23/21, reset GPIO41, DSI PHY on LDO channel 3 at 2500 mV. Show colour bars and a 1-pixel
   border to check for offset, wrap, colour order (RGB or BGR) and tearing. If the picture is
   unstable, try **900 Mbps and a vertical front porch of 12** (the values in Elecrow's ESP-IDF
   example).
9. Backlight: PWM on GPIO31 at 30 kHz. Sweep 0..255; note the lowest visible duty and any
   audible whine. Toggle GPIO29 and note whether it does anything.
10. Touch: confirm the GT911 address (probe 0x5D and 0x14), then tap the four corners and record
    the raw coordinates to set the mirror flags. Check the multi-touch count.

## 6. Wi-Fi

11. Call `WiFi.setPins(18, 19, 17, 16, 15, 14, 32)` (CLK, CMD, D0..D3, reset) before the first
    Wi-Fi call, then scan and join. Log the esp-hosted host version and the **C6 slave firmware
    version**. The C6 is 2.4 GHz only.
12. Reset the P4 alone (RST key, `ESP.restart()`, a re-flash) while Wi-Fi is busy and confirm that
    Wi-Fi comes back each time. This proves the C6 reset on GPIO32. With the wrong pin the 10.1"
    rebooted every 14 s until power-cycled.
13. **Feed measurements.** This step has a device half and a desk half. Together they are
    exactly the items of PLAN.md section 4.3 that belong to M1 (items 1 to 8); items 9 and 10
    are taken at M4.

    **13a. On the device: one validated request (4.3 item 8).** Preconditions, all mandatory:
    - the clock is set by NTP first (TLS validation fails on an unset clock and looks like a
      refused connection);
    - TLS is validated with the core's certificate bundle (`setCACertBundle`), never
      `setInsecure()`;
    - `setUserAgent("SkyRadar/0.0-bringup (+<repository URL>)")` (Arduino's default generic
      agent is reported to be refused by adsb.lol with 403, and adsb.fi counts refusals
      towards a temporary restriction of the address);
    - HTTP/1.1, and a whole-number radius.

    Then make **one** GET to the adsb.fi radius endpoint at **25 nm**, reading the body into a
    PSRAM buffer. The fictional centre from `secrets_local.h.example` is good enough: this
    measures the connection, not the owner's sky. Record the TLS handshake time, and free
    internal heap and the largest free block before, during and after, with the 20-line LVGL
    draw buffer in place. esp-hosted needs a large contiguous block of internal DMA RAM, and
    that was the dominant constraint on the 10.1". Then repeat with `setReuse(true)`: two GETs
    5 s apart on one connection, recording whether the second reuses it and the heap held
    between them. No large-radius request is made from the test firmware.

    **13b. At a desk: sizes, fields and rules (4.3 items 1 to 7).** With `curl` from a computer
    on the home network (the same public address the device will use), with the same
    User-Agent, **at least 2 s between requests**, and the home coordinates passed on the
    command line and never saved in the repository or in shell scripts kept there:
    1. Body size and aircraft count at 50, 100 and 250 nm on adsb.fi and adsb.lol.
    2. The same with `Accept-Encoding: gzip`: honoured or not, and the compressed sizes.
    3. That adsb.fi's v3 response uses the `ac` key, and which of `r`, `t`, `desc`, `ownOp`,
       `year`, `dst`, `dir` and `dbFlags` each provider sends.
    4. **`dbFlags` bit 0 on a known military aircraft**, on both providers: take a hex from
       each provider's `/mil` list and find it in a radius or `/hex` response. The military
       alert depends on this bit.
    5. airplanes.live from the home address: 200 or 403.
    6. Framing (chunked or `Content-Length`), whether the connection is kept alive, and the
       User-Agent rule (one request per provider with a generic agent, no more, because a
       refusal counts against the address).
    7. adsb.lol's single-aircraft path, what `/hex/{hex}` returns for an aircraft that is not
       being seen (an empty array or 404), and the size of each provider's `/mil` list.

    Write the results into the record sheet and into PLAN.md section 4.3.
## 7. Sound

14. V1.x: I2S on LRCLK GPIO21 / BCLK GPIO22 / DOUT GPIO23 at 16 kHz, GPIO30 LOW, play a tone on
    both speaker sockets. V2.0: add MCLK on GPIO24 and the ES8311 set-up at I2C 0x18 first
    (written from the ES8311 datasheet or Espressif's Apache-2.0 `esp_codec_dev`, not copied from
    Elecrow). Confirm the amplifier-enable polarity and listen for pops on enable and disable.

## 8. Remaining checks

15. BOOT key: read GPIO35 after boot (pressed = LOW). Confirm that holding it at power-on still
    enters download mode and that reading it causes no boot trouble.
16. Optional: read the STC8 power MCU at 0x2F (battery millivolts and level) to see what it
    reports with no battery fitted. On V2.0, read the PCF8563 real-time clock.
17. Measure current at 5 V with the backlight at 100 %, 50 % and off.
18. Optional presence sensor on socket J2 (GPIO48 receive, GPIO47 transmit, 115200 baud), as on
    the 10.1".
19. Update the board header: replace each `TODO(confirm on hardware)` with a dated "confirmed on
    hardware" note, and record the board revision, chip revision and C6 firmware version in
    `docs/HARDWARE.md`.

## 9. Fallbacks at a glance

| Symptom | First thing to try |
|---|---|
| Empty I2C scan | Acquire LDO channel 4 at 3300 mV before `Wire.begin()` |
| Unstable or offset picture | 900 Mbps lane rate and vertical front porch 12 |
| Touch does not answer at 0x5D | Probe 0x14 |
| Board reboots about every 14 s after a P4-only reset | The C6 reset pin is wrong; it must be GPIO32, not the core's default GPIO54 |
| Silence from the speaker on an otherwise working board | The board is V2.0: the ES8311 codec needs MCLK and its I2C set-up |
| Build boots on one board revision but not the other | Wrong `board` (`esp32-p4` for rev below 3, `esp32-p4_r3` for rev 3) |
| Upload drops | 460800 baud, not 921600 |

## 10. Things that cannot be settled from the desk

These remain open after bring-up unless the unit itself answers them:

- Whether one firmware image can run on both chip revisions.
- The panel datasheet values (active area, exact controller part).
- The licence of Elecrow's example code.
- Package contents, battery connector polarity and whether speakers are included (the product
  page could not be read during research).
