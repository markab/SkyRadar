# Plan: Follow's view, and a settings rejig

Reference: **PLAN-FS**. Each item has its own reference (F1, S1 …) so it can be approved,
changed or dropped by name. Written 15 December 2026, against 0.1.7.

**Status, 15 December 2026:** F2, F3, S1 and S2 are built on `dev`, as decided below. **F1 was
dropped:** Follow opens at 100 nm and 500 nm as before, since the Route button gives the wide
view in one tap. S3 was decided against. Still owed: how long the panel takes to draw the map
at a very long route's span, which the simulator cannot tell.

## Where things stand

**Follow.** The aircraft is always at the centre of the map. The map has seven zoom steps: 25,
50, 100, 250, 500, 1,000 and 2,500 nm. It opens at 100 nm when Follow is started from an
aircraft on the radar, and at 500 nm from Find a flight, whatever the flight. The route, when
known, is drawn as a great circle, but nothing uses it to choose the view.

**Settings.** Seven pages: Display, Sound, Radar, Alerts, WiFi, Data, Device. The Radar page is
full: the left card holds nine rows and has already had its spacing squeezed to fit, and the
right card holds eight. There is no room on it for a Follow setting, and Follow has no setting
anywhere.

## Part F: Follow's view

### F1. A starting zoom that suits the flight

When the route is known, open at the smallest zoom step that reaches the destination from the
aircraft (capped at 2,500 nm), so where it is going is on screen from the start. When the route
is not known, keep today's 100 nm (from the radar) and 500 nm (from Find a flight).

The route often arrives a moment after Follow opens. The zoom is set once, when the route
first arrives, and only if the owner has not touched **+** or **−** in the meantime.

Small, self-contained, no new setting. Worth doing whatever is decided about F2.

### F2. A whole-route view

A second way of looking at a followed flight: the map is centred on the middle of the route and
sized to hold both airports, and the aircraft moves along it instead of sitting in the centre.

- **How to reach it (recommended): one more step on the zoom ladder.** 25 … 2,500, then
  **Route**. **−** past 2,500 nm goes to Route; **+** from Route returns to the aircraft at the
  centre, at the zoom it had. The range label reads "Route". No new button, and it behaves
  like zooming out one more time, which is what it is.
- **Alternative:** a Route / Aircraft button on the Follow page. Clearer to find, but the page
  already has Stop following and Details, and the button would do something the zoom buttons
  could do.
- **Fit.** The frame holds the origin, the destination and the aircraft, with a margin. If the
  route on record is wrong and the aircraft is far off the line, the frame grows to keep the
  aircraft in view.
- **Route not known.** The Route step is not offered; the ladder ends at 2,500 nm as now.
- **Estimated positions** (mid-ocean) work unchanged: the estimate is already along the route.

Things to check before building, in the simulator:

- The map's projection and land fill are only exercised out to 2,500 nm today. The longest
  routes need a half-span of about 4,500 nm. The drawing code already skips land more than
  9,800 nm away, so this should hold, but it needs looking at on a London to Sydney route.
- Range rings mean nothing when the aircraft is not at the centre. In Route view they are
  left out; the great circle and the two airports carry the picture.
- Drawing time at that span with the coloured map on.

### F3. Which view Follow opens in

One setting, **Follow opens at**: **Aircraft** (F1's zoom, as now) or **Route** (F2, when the
route is known; otherwise Aircraft). Default: Aircraft, so nothing changes for anyone who does
not touch it. One new stored key; no existing key changes.

This is the setting that has no home today, which leads to Part S.

## Part S: Settings

### S1. Split the Radar page in two

The Radar page mixes two things: what the radar draws, and which aircraft it shows and how far.
Splitting on that line gives two pages that each have room to grow.

**Radar** (what is drawn)

| Card | Rows |
|---|---|
| MAP | Map (Off / Lines / Colour), Rain, Range rings, Airports, Military airfields |
| AIRCRAFT | Labels, Labels show, Symbols by type, Trails, On the ground |

**View** (how far, which aircraft, and Follow) — name open to change: "Traffic" or "Scope"
would also do.

| Card | Rows |
|---|---|
| SCOPE | Range at start, Units |
| FILTERS | Altitude, Most aircraft, Military only |
| FOLLOW | Follow opens at (F3) |

Every existing setting keeps its stored key and its meaning; only where it appears changes.
The tab bar goes from seven names to eight. That needs checking for width in a mock before
anything else, since it decides whether S1 is possible as drawn.

Room this leaves for later: a rain strength or icon style row on Radar (the icon mocks, parked),
more Follow options on View.

### S2. Time zone to the Display page (optional)

Time zone sits on the Data page, the most crowded after Radar (three places, feed, refresh,
routes, photographs, time zone). It exists for the overnight hours and the clock, which are on
Display. Moving it puts it beside what it controls and eases Data. Independent of S1.

### S3. Tab order (optional)

The order is inherited: Display, Sound, Radar, Alerts, WiFi, Data, Device. Putting the pages
most often opened first would read: Radar, View, Alerts, Display, Sound, Data, WiFi, Device.
Cosmetic; costs nothing once S1 is being done, but moves things people have learned.

## Order of work

1. **Mocks**, drawn by the simulator: the eight-tab bar, the new Radar and View pages, and
   Follow in Route view on a short and a very long route. Review before any of it is kept.
2. **F1**, on its own: small and safe.
3. **F2**, then **F3** with **S1** (F3 needs the page S1 makes).
4. **S2** and **S3** if wanted.
5. README tables and pictures, self-test cases for the zoom choice and the route frame.

Each step is a commit on `dev`. A release is a separate decision; given a new page and a new
view, 0.2.0 would be a fair number for it.

## Decisions made (15 December 2026)

| Ref | Question | Decided |
|---|---|---|
| D1 | F2: Route as an extra zoom step, or as a button? | **A button** on the Follow page. **+** and **−** work as now. |
| D2 | F3: default for Follow opens at? | **Aircraft** (the plane in the middle) |
| D3 | S1: name of the second page? | **View** |
| D4 | S2: move Time zone to Display? | **Yes** |
| D5 | S3: reorder the tabs? | **No.** Display, Sound, Radar, View, Alerts, WiFi, Data, Device |

D1 went against the recommendation above, so F2 changes: there is no "Route" step on the zoom
ladder. The Follow page gains a **Route** button beside Stop following and Details; tapping it
shows the whole route, and tapping it again (it then reads **Aircraft**) returns to the plane in
the middle at the zoom it had. The button is not shown when the route is not known. The foot of
the Follow page has to be laid out again for three buttons; that goes in the mocks.
