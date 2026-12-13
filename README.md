# SkyRadar

Firmware for the Elecrow CrowPanel Advanced 9" ESP32-P4 (1024x600 touch display) that shows
live ADS-B aircraft around your home, taken from free online community feeds: a radar scope
with a list of aircraft beside it, a lookup and photograph for any aircraft you tap, a tracking
mode that follows one aircraft, and an alert when a military aircraft comes within a chosen
range.

**Status: built, not yet on the panel.** The simulator runs every screen, against invented
traffic or the real feeds, and the firmware compiles for the ESP32-P4. It has not run on the
hardware, which has not arrived. [`docs/STATUS.md`](docs/STATUS.md) says exactly what exists,
what was checked and how to run it.

![The radar with a military aircraft alert, from the simulator](docs/img/sim-alert.png)

## Where to look

| Document | What it is |
|---|---|
| [`docs/STATUS.md`](docs/STATUS.md) | What is built, what was measured, where the build departs from the plan, and how to run it |
| [`UPSTREAM.md`](UPSTREAM.md) | Which files came from SigenStorPanel, and where the map and aircraft data come from |
| [`docs/PLAN.md`](docs/PLAN.md) | The project plan: scope, hardware, architecture, data sources, user interface specification, alert engine, testing, milestones, working agreement, risks and open questions |
| [`docs/mocks/`](docs/mocks/index.html) | Mock-ups of every screen at the panel's size. Open `docs/mocks/index.html` in a browser to click through them; the images are in `docs/mocks/img/` |
| [`docs/BRINGUP.md`](docs/BRINGUP.md) | The day-one hardware bring-up checklist for the 9-inch board |
| [`docs/board_crowpanel_90.h.draft`](docs/board_crowpanel_90.h.draft) | The draft board header (pins and tunables); nothing in it has been confirmed on hardware yet |
| [`mocks/README.md`](mocks/README.md) | How the mock-ups are generated. The generator's sources are in `mocks/`; its output is in `docs/mocks/` |

## Find a flight

"Find a flight" on the list takes a callsign (BAW117), a flight number (BA117) or a
registration (G-VIIX), finds it anywhere in the world and follows it on a moving map with its
route, the distance left and a rough arrival time. Where no receiver can hear it, over an
ocean for instance, its place is estimated along the route and marked as such.

![Following a flight](docs/img/sim-follow-wide.png)

## Data sources and terms

SkyRadar reads aircraft positions from [adsb.fi](https://adsb.fi/) and
[adsb.lol](https://adsb.lol), or from your own readsb, dump1090-fa or tar1090 receiver on the
home network (Settings, Data, Feed: Local), and routes and aircraft details from adsbdb.com. The photograph of
an aircraft you open comes from [planespotters.net](https://www.planespotters.net/) and is
credited on screen to its photographer. Its base map is made from Natural Earth and
OurAirports data. Some ideas and field experience come from the capsule-radar project; none
of its code, data or assets is used.

All of the live sources are for **personal, non-commercial use**. SkyRadar is a personal,
non-commercial project and must not be sold, or sold pre-flashed on a device, against these
feeds without contacting the providers first. The full list of obligations is in section 4.7 of
the plan.

Your home location is stored only on the device. It is sent to the feed provider as the centre
of each query, because that is how the feed is asked for the aircraft near you. Opening an aircraft asks adsbdb.com about it (this can be switched off).

## Working agreement

Development happens on the `dev` branch, with regular small commits pushed to it. There is no version bump, tag, release, push to `main` or change to the
publishing switch without the owner's explicit approval (section 9 of the plan). Nothing
private is committed: no home coordinates, no Wi-Fi credentials, no feed recordings.
