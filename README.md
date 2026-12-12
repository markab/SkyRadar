# SkyRadar

Firmware for the Elecrow CrowPanel Advanced 9" ESP32-P4 (1024x600 touch display) that shows
live ADS-B aircraft around your home, taken from free online community feeds: a radar scope
with a list of aircraft beside it, a lookup and photograph for any aircraft you tap, a tracking
mode that follows one aircraft, and an alert when a military aircraft comes within a chosen
range.

**Status: planning.** There is no firmware yet. The repository currently holds the project plan
and the screen mock-ups.

![The main screen (mock-up)](docs/mocks/img/Main.png)

## Where to look

| Document | What it is |
|---|---|
| [`docs/PLAN.md`](docs/PLAN.md) | The project plan: scope, hardware, architecture, data sources, user interface specification, alert engine, testing, milestones, working agreement, risks and open questions |
| [`docs/mocks/`](docs/mocks/index.html) | Mock-ups of every screen at the panel's size. Open `docs/mocks/index.html` in a browser to click through them; the images are in `docs/mocks/img/` |
| [`docs/BRINGUP.md`](docs/BRINGUP.md) | The day-one hardware bring-up checklist for the 9-inch board |
| [`docs/board_crowpanel_90.h.draft`](docs/board_crowpanel_90.h.draft) | The draft board header (pins and tunables); nothing in it has been confirmed on hardware yet |
| [`mocks/README.md`](mocks/README.md) | How the mock-ups are generated. The generator's sources are in `mocks/`; its output is in `docs/mocks/` |

## Data sources and terms

SkyRadar will read aircraft positions from [adsb.fi](https://adsb.fi/) and
[adsb.lol](https://adsb.lol), routes and aircraft details from adsb.lol and
adsbdb.com, and photographs from
planespotters.net. Its base map will be made with Natural Earth
and OurAirports data. Some ideas and field experience come from the capsule-radar project; none
of its code, data or assets is used.

All of the live sources are for **personal, non-commercial use**. SkyRadar is a personal,
non-commercial project and must not be sold, or sold pre-flashed on a device, against these
feeds without contacting the providers first. The full list of obligations is in section 4.7 of
the plan.

Your home location is stored only on the device. It is sent to the feed provider as the centre
of each query, because that is how the feed is asked for the aircraft near you. Routes for the
aircraft in the list are asked of adsb.lol whichever feed is chosen (this can be switched off),
and opening an aircraft asks adsbdb.com and planespotters.net about it.

## Working agreement

Development happens on a `dev` branch, created once the plan is accepted, with regular small
commits pushed to it. There is no version bump, tag, release, push to `main` or change to the
publishing switch without the owner's explicit approval (section 9 of the plan). Nothing
private is committed: no home coordinates, no Wi-Fi credentials, no feed recordings.
