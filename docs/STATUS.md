# Where the build stands

Last updated 2026-12-18, at version 0.2.10. [`PLAN.md`](PLAN.md) is the
original design; this page says where the build stands. The README is the up-to-date
description of what the panel does; the list under "What is built" below was written
before the first release and is kept as a record.

## In one paragraph

SkyRadar runs daily on a V1.x CrowPanel Advanced 9-inch and updates itself over WiFi from
the releases in this repository. The V2.0 firmware is built by the same pipeline and
**has not been run on a V2.0 board**.

## What has been checked, and how

| Check | Result |
|---|---|
| Logic self-test (`skyradar-sim --selftest`) | 215 checks, 0 failed |
| Simulator screenshots (`--shot`) | Every screen written, with tap checks on the range and Route buttons; see `docs/img/` |
| Live feed through the simulator (`--live`) | adsb.fi read and drawn; routes from adsbdb; rain from RainViewer |
| Firmware build (`pio run -e panel -e panel-v2`) | Both compile and link. RAM 24 %, flash 34 % |
| On a V1.x panel | In daily use; releases installed over WiFi |
| On a V2.0 panel | **Nothing yet** |

## What is built

- **Radar scope**: north-up, range rings, coastline, **country borders**, airports, aircraft
  coloured by altitude, military and emergency symbols, trails, labels that avoid each other,
  seven range steps from 5 to 250 nm, tap an aircraft to open it.
- **List** beside it, nearest first, with distance and bearing. Alerting aircraft are pinned.
- **Detail**: operator, type, route (from adsbdb), altitude, speed, climb, heading, squawk,
  distance. A photograph from planespotters.net, shown whole with "© photographer" and a QR
  code linking back to its page. Track and Follow buttons.
- **Tracking**: only that aircraft, its whole track since it was selected, an altitude profile,
  and a range that follows it.
- **Alerts**: a military aircraft inside the chosen range (or anywhere on the radar), and
  emergency squawks 7500, 7600 and 7700. A banner, a pulsing edge, a sound, and the screen
  woken. Once for each aircraft, or repeated every 5, 15 or 30 minutes.
- **Settings sheet**, ported from SigenStorPanel: Display (brightness, dimming, room sensor,
  overnight hours), Sound, Radar, Alerts, WiFi (pick a network and type its
  password on the glass), Data (home location, feed, refresh, time zone) and Device (figures,
  updates, restart, crash details).
- **Your own receiver** as the feed: "Local" on the Data page, and the receiver's name or
  address typed on the glass (`adsbpi.lan:8080`; `/data/aircraft.json` is added unless a path
  is given). Plain http, on the home network only. The receiver sends everything it hears,
  so what lies beyond the radar's reach is dropped on the panel. After three failures in a
  row adsb.fi stands in, and the receiver is tried again every five minutes. Find a flight
  always asks the cloud feeds, since a receiver at home hears only what is overhead.
- **Firmware plumbing**: settings saved in flash, a network task for the feed and lookups,
  adsb.fi with airplanes.live as the fallback (adsb.lol until 0.2.10), back-off after failures, updates from GitHub Pages.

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
- **Photographs** come from planespotters.net when an aircraft is opened, and only then. The
  large thumbnail is decoded with `stb_image` (they are progressive JPEGs), cropped to fill the
  picture area rather than letterboxed, and held in memory only while that aircraft is open.
  The photographer's name and "planespotters.net" are drawn on the picture. Only pictures on
  planespotters' own image host are fetched. There is a switch on the Data page.
  **The planespotters.net terms have not been read first-hand** (their page would not load
  from the build machine). The plan (4.7) lists what they are thought to ask for; of that,
  the link to the photo's page (a QR code when the picture is tapped) and a User-Agent with a
  contact address are not built. The owner should read
  <https://www.planespotters.net/photo/api> before publishing, and switch photographs off by
  default if the terms cannot be met.
- **Find a flight** (not in the plan; added at the owner's request). A button on the list opens
  a keyboard; a callsign, a flight number or a registration is searched for anywhere in the
  world and the one aircraft is then followed on a map that moves with it, out to 2,500 nm,
  with its route drawn as a great circle, the distance and time left, and the track flown
  since it was found.
  - The feeds' own search is used (by callsign, registration or address). A
    flight number (BA117) is turned into the callsign it is flown under (BAW117) by asking
    adsbdb. Airlines that fly under scrambled callsigns cannot be found by flight number;
    their callsign or registration works.
  - The feeds hear aircraft through receivers on the ground. Over an ocean a flight drops
    out; it is then shown, marked "estimated", where it should be along its route at the
    speed last seen, and no further than its destination. With no route known the guess is
    on its last heading and is given up after half an hour.
  - While a flight is followed the aircraft near home are **not** read, so there are no
    military or emergency alerts until following stops.
  - An aircraft open on the radar has a "Follow" button beside "Track": the map takes over
    from where the radar was, with no search and with the track already held.
  - Nothing is remembered across a restart.
- **Symbols by type** (not in the plan; added at the owner's request). A switch on the Radar
  page, off by default, draws an outline for the kind of aircraft in place of the dart:
  narrow-body, wide-body and four-engine jets, small jets, turboprops, light aircraft,
  gliders, helicopters, fast jets, military transports, balloons and ground vehicles. The
  kind comes from the type the feed gives and, failing that, the category the aircraft
  sends; one that is neither keeps the dart. The outlines are our own, in
  `src/core/symbols.cpp`. Each is several filled pieces where the dart is two, so how a
  full sky of them draws on the panel is to be seen there.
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
- Find a flight on the panel itself: run in the simulator against the live feeds, compiled
  for the panel, never run on it. How long the wide map takes to draw there is not known.
- The local receiver feed against a real receiver: read in the simulator from a stand-in
  web server serving a sample of the owner's readsb output, compiled for the panel, never
  run against the receiver itself or on the panel. Whether the panel can resolve the
  receiver's name depends on the home network's DNS; its IP address always works. The
  military flag there needs the receiver to carry the aircraft database (`dbFlags`).
- Photographs: planespotters.net's terms define a thumbnail as at most 200 pixels on its
  longest side. The panel asks their API for its "large" thumbnail (420 by 280) and scales it
  to fit; whether that is within the terms is the owner's call. The small one is a one-line
  change in `src/core/photo.cpp`.
- Photographs on the panel itself: downloaded and decoded in the simulator against the live
  service, compiled for the panel, never run on it.
- The V2.0 board: its build (`panel-v2`) compiles, with the revision 3 chip target and an
  ES8311 codec set-up written from Espressif's driver. Never run. Whether LOW still enables
  the amplifier on V2.0 is taken from the schematic's net names, not proven.
- Publishing: the release workflow, packaging and installer page are in place and the
  packaging has been run by hand (each `merged.bin` matches PlatformIO's own image). The
  workflow publishes from `main`, and its publish step has never run: Pages has to be
  switched on in the repository's settings before the first release. No version bump, nothing on
  `main`. These wait for the owner's say-so
  ([`RELEASING.md`](RELEASING.md)).
- The updater on the panel: SigenStorPanel's code with its memory handling, compiled, never
  run here. How much internal RAM is free when an install starts is not measured.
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
