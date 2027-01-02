# SkyRadar

A radar of the aircraft overhead, on a 9-inch touchscreen. SkyRadar is firmware for the
Elecrow CrowPanel Advanced 9″ ESP32-P4 that reads live ADS-B positions from free community
feeds, or from your own receiver, and draws them around your chosen location: a radar scope with a
list beside it, the details and a photograph of any aircraft you tap, a mode that tracks
one aircraft, a moving map that follows one flight anywhere in the world, and an alert
when a military aircraft or an emergency comes into range.

<p align="center"><img src="docs/img/sim-main-fresh.png" width="820" alt="The radar, with the list of aircraft beside it"></p>

> **Status: in daily use on a V1.x board, and updated over WiFi from this repository's
> releases.** The V2.0 firmware is built by the same pipeline but has not yet been run on
> a V2.0 board. The pictures here are from the desktop simulator, which draws the same
> screens with the same code.

## Contents

- [What it does](#what-it-does)
- [The screens](#the-screens)
- [Installing](#installing)
- [Settings](#settings)
- [Using your own receiver](#using-your-own-receiver)
- [Alerts](#alerts)
- [Updates](#updates)
- [Room sensor (optional)](#room-sensor-optional)
- [Hardware](#hardware)
- [Data sources and their terms](#data-sources-and-their-terms)
- [Privacy](#privacy)
- [Troubleshooting](#troubleshooting)
- [Building it yourself](#building-it-yourself)
- [Where things are](#where-things-are)
- [Licence](#licence)
- [Credits](#credits)

## What it does

- **Radar** centred on the location you choose, north up, with range rings, a map of
  land, sea and country borders, and airports. Seven ranges from 5 to 250 nautical miles.
  Aircraft are coloured by altitude, drawn as an outline of their kind, and leave trails.
- **Rain radar** from RainViewer under the aircraft, if you switch it on.
- **List** of what is in range, nearest first, with altitude, speed, distance and bearing.
- **Details** of any aircraft: operator, type, registration, route, the altitude it is
  climbing or descending to, and a photograph credited to its photographer.
- **Track** one aircraft on the radar, with its whole path since you chose it and an
  altitude profile.
- **Follow** one flight on a moving map, from an aircraft on the radar or by searching
  for a callsign, flight number or registration anywhere in the world.
- **Alerts** for military aircraft within a range you choose, and for emergency squawks,
  with the aircraft pinned to the head of the list, a sound and the screen lit.
- **Six places** to centre the radar on, each with its own name and its own feed, picked
  from a small button on the radar.
- **Your own receiver** as the source, if you run one, with the community feed standing in
  when it stops answering.
- **Everything is set on the panel.** WiFi, home location and every option are entered on
  the touchscreen. There is no app, no web page and nothing to edit in a file.
- **Updates itself** over WiFi, when you ask it to.

## The screens

### Radar and list

The radar is on the left and the list on the right. **+** and **−** at the top of the
list change the range, on every screen, with the clock beside them. An aircraft's colour
is its altitude, from grey on the ground through orange, yellow and green to blue above
30,000 ft. Military aircraft are purple with a **MIL** tag; an emergency is red. Labels
move to avoid each other. Tap an aircraft, on the radar or in the list, to open it.

The outer ring is the range shown at the top of the list, and fills the radar's area. In
the corner below it are the feed being read and how long ago ("adsb.fi · 2 s") and, with
rain on, the age of the rain picture.

Only aircraft are shown. Masts and other fixed obstacles that broadcast a position, and
airport ground vehicles, are left out.

<table>
<tr>
<td><img src="docs/img/sim-main-10nm.png" alt="The radar at 10 nautical miles"></td>
<td><img src="docs/img/sim-main-250nm.png" alt="The radar at 250 nautical miles"></td>
</tr>
<tr><td align="center">10 nm</td><td align="center">250 nm</td></tr>
</table>

The map is shaded in **colour**, land against sea, or can be plain lines or off. **Rain**
from RainViewer can be drawn under the aircraft. Both are under Settings, Radar.

<p align="center"><img src="docs/img/sim-main-rain.png" width="720" alt="The radar with the coloured map and rain"></p>

Aircraft are drawn as **symbols by type**: narrow-body and wide-body airliners,
four-engined heavies, business jets, turboprops, light aircraft, gliders, helicopters,
fast jets, military transports and balloons. Switch that off for a plain arrowhead. The
second line of each label can be the flight level or the aircraft type. Both are under
Settings, Radar.

<table>
<tr>
<td><img src="docs/img/sim-main-symbols.png" alt="Aircraft drawn as symbols by type, labelled with their type"></td>
<td><img src="docs/img/sim-main.png" alt="Plain arrowheads on the line map"></td>
</tr>
<tr><td align="center">Symbols by type, labels showing the type</td><td align="center">Arrowheads on the line map</td></tr>
</table>

### An aircraft

<p align="center"><img src="docs/img/sim-detail.png" width="720" alt="The details of one aircraft, with its photograph"></p>

Operator, type, registration and route, then altitude, speed, climb or descent, heading,
squawk, and distance and bearing from home. Under the route, for an aircraft that
sends it, is where it is going next: "Climbing to 16,000 ft" is the altitude its crew has
dialled into the autopilot, which is usually the level it has been cleared to. About half of
aircraft send this, mostly airliners and business jets. The route and the airframe's details come
from adsbdb. Names with accented letters are shown in plain letters ("Napoli"), because the
panel's fonts carry no accents. The photograph comes from planespotters.net and carries its photographer's
credit; **tap the photograph** for a QR code that opens its page on planespotters.net.

<table>
<tr>
<td><img src="docs/img/sim-detail-military.png" alt="A military aircraft's details"></td>
<td><img src="docs/img/sim-photo-link.png" alt="The QR code linking to a photograph's page"></td>
</tr>
</table>

Two buttons lead on from here: **Track** and **Follow**.

### Track

<p align="center"><img src="docs/img/sim-tracking.png" width="720" alt="Tracking one aircraft on the radar"></p>

Track keeps the radar on your chosen location and shows only that aircraft: its whole path since you
chose it and an altitude profile. The range stays where you set it; switch on **Auto range** to have
it widen and narrow to keep the aircraft in view.

### Follow, and Find a flight

<p align="center"><img src="docs/img/sim-follow-wide.png" width="720" alt="Following a flight across the Atlantic on a moving map"></p>

Follow puts the aircraft at the centre of a moving map and goes with it, wherever it
goes, with its route drawn as a great circle, the distance left and a rough arrival time.
The map zooms from 25 to 2,500 nm. **Details** opens the aircraft's photograph and details
without stopping; the back arrow returns to the map's own page.

**Route**, when the flight's route is known, holds the map still on the whole route, both
airports in view, with the aircraft moving along it. The button then reads **Aircraft**,
which returns to the aircraft at the centre; so do **+** and **−**. Follow can open in either
view: Settings, View, **Opens at**.

<p align="center"><img src="docs/img/sim-follow-route.png" width="720" alt="The whole route of a followed flight, from London to New York"></p>

**Find a flight**, at the top of the list, starts the same thing for an aircraft that is
nowhere near you. Type a callsign (BAW117), a flight number (BA117) or a registration
(G-VIIX).

<table>
<tr>
<td><img src="docs/img/sim-follow-search.png" alt="Searching for a flight"></td>
<td><img src="docs/img/sim-follow-estimated.png" alt="A flight whose position is estimated"></td>
</tr>
</table>

Receivers on the ground cannot hear an aircraft in the middle of an ocean. When a flight
goes quiet, its position is **estimated** along its route at the speed it last had, and
the screen says so until it is heard again. While a flight is being followed, the home
radar and its alerts pause.

## Installing

### 1. Find out which board you have

The board comes in two generations that take different firmware. Look at the back:

| | V1.1, V1.2, V1.3 | V2.0 |
|---|---|---|
| Printed on the board | V1.1, V1.2 or V1.3 | V2.0 |
| Push-buttons | two: RESET and BOOT | three |
| Clock battery | none | a small button cell |
| Microphones | one | two |

A V1.0 board is not supported.

### 2. Flash the firmware

Plug the panel's UART USB-C port into a computer, switch it on, and open the installer in
**Chrome or Edge** on a desktop:

**[markab.github.io/SkyRadar](https://markab.github.io/SkyRadar/)**

Press the Install button for your board and choose its serial port. It flashes over
WebSerial, with no tool to download. Safari, Firefox and anything on an iPhone or iPad
cannot do this.

The panel's USB port goes through a WCH CH340 serial chip, and **a Mac needs WCH's driver
first**, or the serial port does not appear:

1. Download `CH34xVCPDriver.dmg` from WCH's
   [ch34xser_macos](https://github.com/WCHSoftGroup/ch34xser_macos) repository.
2. Drag **CH34xVCPDriver** into Applications, open it and click **Install**.
3. Allow it in **System Settings, General, Login Items & Extensions, Driver Extensions**.

Windows and Linux normally have the driver already. If the installer cannot connect, hold
**BOOT**, press and release **RST**, let go of BOOT, and try again.

Installing the other board's firmware does no lasting harm, but the panel will not work
properly. Flash the right one over it.

### 3. Join it to your WiFi

On first start the panel lists the networks it can see. Tap yours, type its password on
the on-screen keyboard and tap **Join**.

<table>
<tr>
<td><img src="docs/img/sim-settings-wifi_picker.png" alt="Choosing a network"></td>
<td><img src="docs/img/sim-settings-wifi_password.png" alt="Typing its password"></td>
</tr>
</table>

It remembers up to five networks and joins the strongest in range. It needs a **2.4 GHz**
network: the ESP32-C6 that provides the panel's WiFi does not do 5 GHz.

### 4. Choose the centre of the radar

Once it is on the network, the panel opens Settings at **Data**. Tap the two **Position**
buttons, latitude then longitude, and enter them on the keypad. It can be anywhere: your
home, an airport, somewhere you are visiting. Aircraft appear a few seconds later.

The panel keeps six places. The first is called Home; give the others a name and a
position and tap one at the top of the page to move the radar there. Each place also
keeps its own **Feed**, so home can read your own receiver and the others a public feed.
**Clear**, tapped twice, empties the place in use.

<p align="center"><img src="docs/img/sim-settings-keypad.png" width="480" alt="Entering the latitude"></p>

Once two places are set, a small button with a location arrow sits at the top left of the
radar. Tap it for a list of the places that are set, the one in use in blue. Tap a place
and the radar moves there at once; tap anywhere else to close the list. The button is not
shown while an aircraft is tracked or followed.

<p align="center"><img src="docs/img/sim-main-places.png" width="720" alt="The list of places dropped down from the button at the top left of the radar"></p>

## Settings

**Swipe up** anywhere, or tap the small bar at the foot of the screen. Swipe down or tap
**Done** to close. Changes take effect as you make them and are kept through restarts
and updates. A ↻ marks the one that needs a restart.

A new panel starts with the screen at 50% (20% dimmed after 30 seconds), the backlight off
overnight from 22:00 to 07:00, every sound on at 50%, a 100 nm radar on the coloured map
with symbols by type and aircraft on the ground hidden, the military alert within 25 nm
repeating every 15 seconds three times, and the Automatic feed read every 10 seconds.

### Display

<p align="center"><img src="docs/img/sim-settings-display.png" width="480" alt="The Display page"></p>

| Option | What it does |
|---|---|
| **In use** | Normal brightness, shown live while you drag. |
| **Dimmed** | How dim it goes when left alone. |
| **Dim after** | How long without a touch before it dims, or never. |
| **Off when empty for** | With the optional [room sensor](#room-sensor-optional): how long the room must be empty before the backlight goes off. Someone walking in brings it back. Below the slider is what the sensor sees now. |
| **Overnight: Backlight off, From, Until** | Hours when the backlight is off completely. Touch to wake it when off. |
| **Time zone** | For the clock, the overnight hours and arrival times. |

### Sound

<p align="center"><img src="docs/img/sim-settings-sound.png" width="480" alt="The Sound page"></p>

Short chimes through the panel's speakers. Switching one on plays it, so you know which
is which.

| Option | What it does |
|---|---|
| **Volume** | For all of them. Zero silences the panel. |
| **Military alert** | A two-tone call, twice. |
| **Emergency** | Three quick high notes, twice. |
| **When it starts** | Four rising notes at start-up. Heard when nobody restarted it, it means the panel restarted by itself. |
| **Taps** | A soft tick for each tap. |
| **New aircraft** | A soft tick each time an aircraft comes on to the radar. |

Sounds stay silent in the overnight hours, while the room sensor sees nobody, and during
an update, unless alerts are allowed then (see [Alerts](#alerts)).

### Radar

<p align="center"><img src="docs/img/sim-settings-radar.png" width="480" alt="The Radar page"></p>

What the radar draws: the aircraft, and the map under them.

| Option | What it does |
|---|---|
| **Labels** | The callsign beside each aircraft, and a second line under it. |
| **Labels show** | The second line of each label: flight level or aircraft type. |
| **Symbols by type** | Draw each aircraft as an outline of its kind in place of an arrowhead. |
| **Trails** | Off, short, medium or long. |
| **On the ground** | Show aircraft that are on the ground. |
| **Map** | Off, **Lines** (the coast and country borders) or **Colour** (the same, with the land and the sea faintly shaded). |
| **Rain** | Rain radar from [RainViewer](https://www.rainviewer.com/) laid over the map, light to heavy as dim blue to lilac. It is read every ten minutes; the line under the feed ("RainViewer · 7 min") says how old it is. Radar reaches land and coasts, not mid-ocean, and is coarse closer in than about 25 nm. Off until switched on. |
| **Range rings** | The distance rings and the cross through the centre. |
| **Airports** | Mark airports on the radar: the large ones at any range, the smaller ones at 100 nm and closer. |
| **Military airfields** | Mark military airfields on the radar. |

### View

<p align="center"><img src="docs/img/sim-settings-view.png" width="480" alt="The View page"></p>

How far the radar looks, which aircraft it shows, and how Follow opens.

| Option | What it does |
|---|---|
| **Range at start** | The range the radar opens at. |
| **Units** | Aviation (feet, knots, nautical miles), metric or imperial. |
| **Altitude** | Show only aircraft between two altitudes. |
| **Most aircraft** | A ceiling on how many are drawn and listed, nearest first, up to 500. When it is leaving some out, the list header says so ("nearest 200 shown"). |
| **Military only** | Hide everything else. |
| **Military first in the list** | Every military aircraft in range heads the list, nearest first, after any aircraft with an alert; the rest follow by distance. |
| **Follow: Opens at** | **Aircraft** keeps a followed flight at the centre of the map. **Route** opens on the whole route when it is known. Either way the Route button on the Follow page switches between the two. |

### Alerts

<p align="center"><img src="docs/img/sim-settings-alerts.png" width="480" alt="The Alerts page"></p>

See [Alerts](#alerts) below.

### WiFi

<p align="center"><img src="docs/img/sim-settings-wifi.png" width="480" alt="The WiFi page"></p>

The network in use with its signal, address and channel, the saved networks with a
**Forget** for each, and **Add a network**.

### Data

<p align="center"><img src="docs/img/sim-settings-data.png" width="480" alt="The Data page"></p>

| Option | What it does |
|---|---|
| **Location** | Six places the radar can be centred on. Tap one to use it. **Clear**, tapped twice, empties the one in use. A place with no position starts on the Automatic feed. |
| **Name** | What the place in use is called, in up to ten characters. |
| **Position** | Its latitude and longitude. Each shows as you enter it; the place is used once it has both. |
| **Feed** | Kept for each place, so home can read your own receiver and another place a public feed. Where positions come from: adsb.fi, adsb.lol, **Automatic** (adsb.fi, moving to adsb.lol when it cannot be reached) or **Local**, [your own receiver](#using-your-own-receiver). adsb.lol allows 500 readings a day without a key, which is about forty minutes at one every five seconds; when it says they are spent, the panel reads adsb.fi until the time adsb.lol names. |
| **Refresh every** | How often the feed is read: down to 2 seconds for your own receiver, and no faster than 5 seconds for the public feeds whatever is set. Below it, how long ago the last reading arrived, from where, and how many have failed in a row. |
| **Routes** | Look up the operator, type and route of an aircraft you open. |
| **Photographs** | Fetch a photograph of an aircraft you open. |

### Device

<p align="center"><img src="docs/img/sim-settings-device.png" width="480" alt="The Device page"></p>

| Option | What it does |
|---|---|
| **Performance** | How fast the screen is drawing, free memory, uptime, WiFi signal and the last reading. **Largest free block** is the biggest single piece of internal memory, which secure connections and the WiFi driver depend on. **Last restart** says why the panel last started. |
| **Restart** | Restarts the panel. Tap twice: the first tap asks you to confirm. |
| **Crash details** | The last crash the panel saved: which task, why, and the code addresses. Under it, where internal memory went since the last start: the lowest the largest free block fell, when, and how much each kind of network job has kept; after a restart or a crash, the same as it stood just before, and what was on the screen then: the view, the range, the filters, the map, the feed and any settings page open. If the panel has restarted by itself, photograph this screen and send it to the developer. |
| **Licence** | The licence SkyRadar is under, and those of the data and code it uses. |
| **Firmware** | The version running, **Check now**, **Install** and **Check automatically**. See [Updates](#updates). |
| **On the network** | The panel's name, IP address and WiFi MAC address. |
| **Rename** ↻ | What the panel calls itself on your network. The default is `skyradar`, which answers as `skyradar.local`. |

## Using your own receiver

If you run an ADS-B receiver at home (readsb, dump1090-fa, tar1090, or an image built on
them), the panel can read it directly.

<table>
<tr>
<td><img src="docs/img/sim-settings-data-local.png" alt="The Data page with the Local feed chosen"></td>
<td><img src="docs/img/sim-settings-receiver.png" alt="Typing the receiver's address"></td>
</tr>
</table>

1. In Settings, **Data**, set **Feed** to **Local**.
2. Tap **Receiver** and type its name or address with its port, for example
   `adsbpi.lan:8080` or `192.168.1.50:8080`.

The panel reads `http://<what you typed>/data/aircraft.json`. If your receiver serves the
file somewhere else, type the whole path, for example
`192.168.1.50/tar1090/data/aircraft.json`.

- Plain `http` on your own network only; `https` receivers are not read.
- A receiver reports everything it hears. The panel keeps what is within the radar's
  reach and drops the rest.
- After three failures in a row the panel reads adsb.fi, and tries the receiver again
  every five minutes.
- **Find a flight** always asks the community feeds, because a receiver hears only what
  is within its own range.
- If the panel cannot find the receiver by name, use its IP address: whether a name
  resolves depends on your router.
- The **MIL** tag and military alerts need the receiver to carry the aircraft database
  (readsb's `--db-file`, which tar1090-based images set up).

## Alerts

<p align="center"><img src="docs/img/sim-alert.png" width="720" alt="A military aircraft alert"></p>

| Option | What it does |
|---|---|
| **Military aircraft: Alert when one is near** | The alert distance ringed on the radar, the aircraft pinned to the head of the list and the military sound when a military aircraft comes within the distance set by **Within**. Slide Within to the end for anywhere on the radar. |
| **Repeat** | Once for each aircraft, or again every 15 or 30 seconds, or 1 or 5 minutes, while it stays in range. |
| **Times** | How many times it repeats: 1, 2, 3 or 5, or no limit. An aircraft that leaves and comes back starts afresh. |
| **Emergency squawk: Alert when seen** | The aircraft ringed on the radar and pinned to the head of the list with its squawk shown and the emergency sound, for an aircraft squawking 7500 (unlawful interference), 7600 (radio failure) or 7700 (general emergency), anywhere on the radar. |
| **Alert in quiet hours** | Off: in the overnight hours nothing alerts, and the feed is not read at all, so nothing is downloaded. On: the feed is read through the night, and an alert sounds and lights the screen, which goes dark again after a short while, as it does after a touch. |
| **Alert in an empty room** | The same choice for when the room sensor sees nobody and has turned the screen off. On: an alert lights the screen, which goes dark again once the room has stayed empty for the usual time. Reading starts again the moment the screen lights. |

Which aircraft count as military is decided by the feed's own database flag, not by the
panel. It is good but not complete, and it marks some civil-registered government
aircraft too.

## Updates

New versions are published on the [installer page](https://markab.github.io/SkyRadar/)
and on this repository's Releases page, and the panel installs them over WiFi:

- **Check now**, on the Device page, asks whether there is a newer version. **Install**
  appears when there is one.
- **Check automatically** is off by default, so the panel contacts nothing but its data
  sources unless you ask. With it on, it checks after it starts and every 12 hours, and a
  dot on the Device tab says an update is waiting. **Installing is always your choice.**
- During an install the panel shows its progress, writes the new version with the screen
  dark for a few seconds, and restarts into it. Sounds stay quiet throughout.
- **Settings are kept.**
- **The old version stays as a fallback.** The flash holds two copies of the firmware; if
  the new one fails to start, the panel goes back to the one it was running.
- **Each board fetches only its own firmware.** A V1.x panel and a V2.0 panel read
  different addresses, and each refuses an update built for the other.

## Room sensor (optional)

A [Waveshare HMMD mmWave sensor](https://www.waveshare.com/wiki/HMMD_mmWave_Sensor) lets
the panel switch its backlight off when nobody is in the room and back on when someone
walks in. It also keeps the sounds quiet while the room is empty. Without one, nothing
changes.

It plugs into the **UART1** socket beside the WiFi module, a 4-pin HY2.0 (2.0 mm)
connector. TX and RX cross over:

| UART1 pin | Sensor pin |
|---|---|
| 1 RX (GPIO48) | **TX** |
| 2 TX (GPIO47) | **RX** |
| 3 3V3 | **3V3** |
| 4 GND | **GND** |

The sensor's fifth pin, OT2, is not needed. A sensor that goes silent is ignored, so a
loose wire cannot leave the panel dark. Set how long the room must be empty under
**Display**.

## Hardware

| | |
|---|---|
| Board | Elecrow CrowPanel Advanced 9″ ESP32-P4 HMI AI Display, V1.1 to V1.3 or V2.0 |
| Display | 9″ 1024×600 IPS, EK79007 over 2-lane MIPI-DSI, PWM backlight |
| Touch | GT911 capacitive, I2C |
| Processor | ESP32-P4, 32 MB PSRAM, 16 MB flash. Silicon revision 1.x on V1.x boards, 3.x on V2.0 |
| WiFi | The on-board ESP32-C6 over SDIO (esp-hosted), WiFi 6, 2.4 GHz |
| Sound, V1.x | I2S straight into two NS4168 amplifiers |
| Sound, V2.0 | I2S into an ES8311 codec, then an NS4263B amplifier |
| USB serial | WCH CH340, needing WCH's driver on a Mac |
| Buttons | BOOT and RESET; a slide switch for power |
| Optional | Waveshare HMMD mmWave room sensor on UART1 |

The two generations differ, as far as SkyRadar is concerned, in the processor's silicon
revision (which takes a differently built image) and in the sound path. Elecrow's V2.0
schematic shows the display, backlight, touch, I2C, WiFi and UART1 on the same pins as
V1.2. V2.0 also adds a second microphone and a real-time clock, which SkyRadar does not
use.

Every pin and timing is in [`src/board_crowpanel_90.h`](src/board_crowpanel_90.h), and
[`docs/BRINGUP.md`](docs/BRINGUP.md) is the checklist for proving each on a real board.
The same family's 10.1″ board runs the same platform code in
[SigenStorPanel](https://github.com/markab/SigenStorPanel).

## Data sources and their terms

| What | From | Notes |
|---|---|---|
| Aircraft positions | [adsb.fi](https://adsb.fi/), [adsb.lol](https://adsb.lol/), or your own receiver | Community feeds, free for personal, non-commercial use. The panel reads them no faster than every 5 seconds; your own receiver down to every 2. |
| Operator, type and route | [adsbdb](https://www.adsbdb.com/) | Asked only about an aircraft you open, or a flight you search for. Routes come from a table of callsigns and are sometimes out of date. |
| Photographs | [planespotters.net](https://www.planespotters.net/) | Asked only about an aircraft you open. |
| Rain radar | [RainViewer](https://www.rainviewer.com/) | Asked only with **Rain** on, for the map tiles under the radar. Free for personal use, with its name shown beside the data. |
| Coastline and borders | [Natural Earth](https://www.naturalearthdata.com/) 1:50m | Public domain, built into the firmware. |
| Airports and military airfields | [OurAirports](https://ourairports.com/data/) | Public domain, built into the firmware. Military airfields are picked out by name, so the odd one is missed; they are off until switched on under Settings, Radar. |

**Photographs belong to their photographers.** As planespotters.net's terms of use ask,
each is shown as a thumbnail, whole, with the credit "© photographer's name" and a link
back to its page on planespotters.net (the QR code behind a tap). Photographs are fetched
when an aircraft is opened and are not stored. They can be switched off under Settings,
Data.

All of the live sources are for **personal, non-commercial use**. SkyRadar is a personal,
non-commercial project and must not be sold, or sold pre-flashed on a device, against
these feeds without contacting the providers first.

## Privacy

- **What the panel stores:** your WiFi passwords, your home location and your settings,
  in its own flash and nowhere else.
- **What the panel sends:** your home location to the chosen feed, as the centre of each
  request, because that is how a feed is asked for the aircraft near you. With **Local**
  chosen it goes nowhere while your receiver answers. An aircraft's identity goes to
  adsbdb and planespotters.net when you open it, unless Routes and Photographs are off.
  With **Rain** on, RainViewer is asked for the map tiles under the radar, which tells it
  roughly where the radar is centred (a square tens of miles across at the closest).
- **What else it contacts:** a public time server for the clock, and GitHub Pages only
  when checking for or installing an update.
- **Secure connections are checked** against a built-in set of public certificate
  authorities. The one plain connection is to your own receiver, on your own network.
- **No web interface.** The panel runs no server. It answers to its `.local` name on your
  network and nothing more.

## Troubleshooting

**No aircraft.** Open Settings, Data. **Last reading** and **Failures in a row** say
whether the feed is answering. Check that home is set, and that the range and the
altitude filter are not hiding everything.

**The banner says a feed is not answering.** *adsb.fi is not answering* or *adsb.lol is not
answering* names the one feed that has failed. *Cannot reach adsb.fi or adsb.lol* means
both have failed since the last good reading, which is most often the panel's own
connection: the WiFi or the internet behind it. *Cannot connect: memory low* means the
panel could not open a connection at all; it restarts itself if that lasts ten minutes.

**"Local" shows nothing.** Open `http://<your receiver>/data/aircraft.json` in a browser
on the same network; it should show a list of aircraft. If it does and the panel still
reads nothing, use the receiver's IP address in place of its name.

**No sound on a board that otherwise works.** It may be running the other generation's
firmware. Connected to a computer, the panel says so in its serial log at start-up.

**The panel restarts by itself.** Open Settings, Device. **Last restart** says what
started it: a *power dip* points at the supply or cable, a *crash* or *watchdog* at the
firmware. *Low memory* means the panel restarted itself: its internal memory had ended up
in pieces too small to open a secure connection, and no reading had worked for ten
minutes. **Crash details** shows where a crash happened, and under it where internal memory
went since the last start; photograph it and open an issue.

**Question marks in a name.** A name in a script the panel's fonts do not carry (Chinese,
Arabic, Cyrillic) shows one `?` for each character. Accented Latin letters are shown plain.

**An airport is missing.** Smaller airports are drawn at 100 nm and closer; zoom in.

**The wrong route for a flight.** adsbdb keys routes on the callsign, and airlines reuse
callsigns. The position is right; the route is the database's best guess.

## Building it yourself

The firmware builds with [PlatformIO](https://platformio.org/), on pioarduino
`55.03.38-1` (Arduino-ESP32 3.3.8), with LVGL 8.4, GFX Library for Arduino 1.6.8 and
ArduinoJson 7. The project keeps its own PlatformIO core in `~/.platformio-skyradar`, so
it cannot disturb other projects; the first build downloads the toolchain there.

For a V1.1 to V1.3 board, build, flash over USB and watch the serial log:

```bash
pio run -e panel -t upload -t monitor
```

For a V2.0 board:

```bash
pio run -e panel-v2 -t upload -t monitor
```

### The simulator

The same screens, parsers and logic, in a window on Linux or macOS. It needs SDL2, CMake
and libcurl.

```bash
tools/fetch_deps.sh
```

```bash
cmake -B build && cmake --build build -j
```

```bash
build/skyradar-sim
```

| Flag | What it does |
|---|---|
| *(none)* | Invented traffic around a fictional home |
| `--live LAT,LON` | Real traffic from adsb.fi around that point |
| `--local HOST` | With `--live`: read your own receiver |
| `--follow FLIGHT` | Start by following a flight |
| `--emergency` | Add a 7700 to the invented traffic |
| `--symbols` | Draw aircraft as symbols by type |
| `--colour` | The coloured map |
| `--rain` | Rain over the map |
| `--range NM` | Start at that range |
| `--shot DIR` | Write a picture of every screen and exit |
| `--selftest` | Run the logic checks and exit |

Keys: `+` and `-` change the range, `L` the list, `S` Settings.

### Releases

[`docs/RELEASING.md`](docs/RELEASING.md) describes the release workflow: a push to `main`
builds both images at the version in `src/board_config.h` and publishes them, with the
installer page, to GitHub Pages.

## Where things are

| Path | What it is |
|---|---|
| `src/core/` | Parsers, the aircraft store, alerts, flight following, symbols. No hardware; shared with the simulator |
| `src/ui/` | The radar, list, detail, tracking and moving-map screens |
| `src/ui_panel/` | The settings sheet |
| `src/device/` | WiFi, the network task, updates, sound, backlight, the room sensor. Firmware only |
| `src/sim/` | The simulator and the logic checks |
| `test/fixtures/` | Recorded and invented replies the checks run against |
| `web/installer/` | The installer page |
| [`docs/STATUS.md`](docs/STATUS.md) | What is built, what was checked and how |
| [`docs/BRINGUP.md`](docs/BRINGUP.md) | The first-day checklist for a new board |
| [`docs/RELEASING.md`](docs/RELEASING.md) | How a release is made |
| [`docs/PLAN.md`](docs/PLAN.md) | The original design |
| [`UPSTREAM.md`](UPSTREAM.md) | What came from SigenStorPanel, and where the data comes from |

## Working agreement

Development happens on the `dev` branch, in regular small commits. A version bump, a tag,
a release or a push to `main` happens only with the owner's explicit approval. Nothing
private is committed: no home coordinates, no WiFi credentials, no feed recordings.

## Licence

SkyRadar's own code is under the [MIT licence](LICENSE). That covers the code, not the
data it shows: the live feeds, routes and photographs stay under their providers' terms
([above](#data-sources-and-their-terms)), which are for personal, non-commercial use.

Files from other projects keep their own licences: `src/third_party/stb/` (MIT or public
domain), `web/installer/vendor/esp-web-tools/` (Apache-2.0), and the fonts in
`src/ui/fonts/`, generated from Montserrat (SIL Open Font Licence).

## Credits

- The platform code, the settings sheet and the release pipeline come from
  [SigenStorPanel](https://github.com/markab/SigenStorPanel).
- [LVGL](https://lvgl.io/), [GFX Library for Arduino](https://github.com/moononournation/Arduino_GFX),
  [SensorLib](https://github.com/lewisxhe/SensorLib), [ArduinoJson](https://arduinojson.org/),
  [stb_image](https://github.com/nothings/stb) and
  [ESP Web Tools](https://esphome.github.io/esp-web-tools/).
- [adsb.fi](https://adsb.fi/), [adsb.lol](https://adsb.lol/),
  [adsbdb](https://www.adsbdb.com/) and [planespotters.net](https://www.planespotters.net/),
  and the people who feed and photograph for them.
- [capsule-radar](https://github.com/socquique/capsule-radar) showed which public feeds
  exist. None of its code, artwork or layout is used.
