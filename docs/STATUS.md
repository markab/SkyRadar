# Where the build stands

Last updated 2026-12-12, on the `dev` branch. [`PLAN.md`](PLAN.md) is the design; this page
says how much of it exists, what was measured, and where the build departs from the plan.

## In one paragraph

The simulator is complete enough to use: radar, list, detail, tracking, alerts and the whole
settings sheet run on a computer, against invented traffic or the real feeds. The firmware
compiles for the ESP32-P4 (2.1 MB, 32 % of its slot) but **has never run on the panel**, because
the panel has not arrived. Nothing about the 9-inch hardware is confirmed yet.

## What has been checked, and how

| Check | Result |
|---|---|
| Logic self-test (`skyradar-sim --selftest`) | 72 checks, 0 failed |
| Simulator screenshots (`--shot`) | 18 screens written and looked at; see `docs/img/` |
| Live feed through the simulator (`--live`) | adsb.fi read and drawn; a route looked up from adsbdb |
| Firmware build (`pio run -e panel`) | Compiles and links. RAM 23 %, flash 32 % |
| On the panel | **Nothing yet** |

## What is built

- **Radar scope**: north-up, range rings, coastline, **country borders**, airports, aircraft
  coloured by altitude, military and emergency symbols, trails, labels that avoid each other,
  seven range steps from 5 to 250 nm, tap an aircraft to open it.
- **List** beside it, nearest first, with distance and bearing. Alerting aircraft are pinned.
- **Detail**: operator, type, route (from adsbdb), altitude, speed, climb, heading, squawk,
  distance. A Track button.
- **Tracking**: only that aircraft, its whole track since it was selected, an altitude profile,
  and a range that follows it.
- **Alerts**: a military aircraft inside the chosen range (or anywhere on the radar), and
  emergency squawks 7500, 7600 and 7700. A banner, a pulsing edge, a sound, and the screen
  woken. Once for each aircraft, or repeated every 5, 15 or 30 minutes.
- **Settings sheet**, ported from SigenStorPanel: Display (brightness, dimming, room sensor,
  overnight hours, upside down), Sound, Radar, Alerts, WiFi (pick a network and type its
  password on the glass), Data (home location, feed, refresh, time zone) and Device (figures,
  updates, restart, crash details).
- **Firmware plumbing**: settings saved in flash, a network task for the feed and lookups,
  adsb.fi with adsb.lol as the fallback, back-off after failures, updates from GitHub Pages.

## Measured (central London, 2026-12-12)

| Request | Size | Aircraft |
|---|---|---|
| adsb.fi, 50 nm | 58,694 B | 97 |
| adsb.lol, 50 nm | 53,148 B | 90 |
| adsb.fi, 250 nm | 281,462 B | 432 (2 military) |

Smaller than the plan's estimates. The firmware's reply buffer is 600 KB, in PSRAM. Both feeds
send `dbFlags`, which the military alert rests on; adsb.fi also sends the long type name.

## Where the build departs from the plan

- **Country borders** were added at the owner's request, with their own switch. The base map is
  Natural Earth 1:50m rather than 1:10m: 45,000 coastline points and 11,600 border points for
  the whole world, about 230 KB in flash. It is plain at 5 nm and right at 50 nm and up.
- **The base map arrived early** (the plan had it at M9), so its switches are never hidden.
- **Photographs are not built.** The switch is off and not shown; the detail screen says so.
  The planespotters.net terms still need reading (plan, section 4.6).
- **The sweep is not built**, and its switch is not shown.
- **Time zone** is chosen from a short list with a stepper on the Data page, not from a
  scrolling list on the Display page.
- **Routes** come from adsbdb only, when an aircraft is opened. Nothing is asked for the
  aircraft in the list.
- **No watch list**, as planned for a later version.
- **Each reading opens a new HTTPS connection**, as SigenStorPanel does. Keeping one open would
  save a handshake every few seconds but holds internal RAM; to be decided on the panel
  (plan 4.3, measurement 8).

## Not done

- Bring-up on the panel ([`BRINGUP.md`](BRINGUP.md)). The board revision (V1.x or V2.0) is not
  known; the firmware is built for V1.x. V2.0 needs `board = esp32-p4_r3` and a different
  audio codec.
- Photographs.
- Publishing: no release workflow, no version bump, nothing on `main`. These wait for the
  owner's say-so.
- The route database is only as good as its callsign table: a callsign reused for another
  flight shows the old route.

## Running it

The simulator, on Linux or macOS with SDL2, CMake and libcurl:

```bash
tools/fetch_deps.sh
```

```bash
cmake -B build && cmake --build build -j
```

```bash
build/skyradar-sim
```

`--live LAT,LON` reads real traffic, `--emergency` adds a 7700 to the invented traffic,
`--shot DIR` writes a picture of every screen, `--selftest` runs the logic checks. Keys: `+`
`-` range, `L` list, `S` settings.

The firmware, with PlatformIO:

```bash
pio run -e panel
```

```bash
pio run -e panel -t upload
```
