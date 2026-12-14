#!/usr/bin/env python3
"""Generates src/core/basemap_data.cpp: a coarse world outline for the radar.

Inputs (public domain, not kept in the repository):
  ne_50m_land.geojson, ne_50m_admin_0_boundary_lines_land.geojson
      Natural Earth 1:50m, github.com/nvkelso/natural-earth-vector (geojson/)
  airports.csv
      OurAirports, github.com/davidmegginson/ourairports-data

Usage: tools/gen_basemap.py <dir holding the three files>

The coast is the edge of the land polygons, kept as closed rings so that the
device can shade the land as well as draw its outline: each ring is a chain of
runs, every run starting on the last point of the one before.

Coordinates are stored as int16 in units of 1/180 degree (about 0.33 nm of
latitude), which is ample for an outline that is meant to be plain. Lines are
simplified with Douglas-Peucker and cut into runs of at most 64 points, each
with a bounding box, so the device can skip everything out of range quickly.
"""
import csv, json, math, os, re, sys, unicodedata

SCALE = 180
TOL = 0.012          # degrees; about 0.7 nm
MAX_RUN = 64

def dp(pts, tol):
    if len(pts) < 3:
        return pts
    keep = [False] * len(pts)
    keep[0] = keep[-1] = True
    stack = [(0, len(pts) - 1)]
    while stack:
        a, b = stack.pop()
        ax, ay = pts[a]; bx, by = pts[b]
        dx, dy = bx - ax, by - ay
        n = math.hypot(dx, dy)
        worst, wi = 0.0, -1
        for i in range(a + 1, b):
            px, py = pts[i]
            d = abs(dy * (px - ax) - dx * (py - ay)) / n if n else math.hypot(px - ax, py - ay)
            if d > worst:
                worst, wi = d, i
        if worst > tol:
            keep[wi] = True
            stack.append((a, wi)); stack.append((wi, b))
    return [p for p, k in zip(pts, keep) if k]

def lines(path):
    for f in json.load(open(path))["features"]:
        g = f["geometry"]
        if g["type"] == "LineString":
            yield g["coordinates"]
        elif g["type"] == "MultiLineString":
            yield from g["coordinates"]

def quantise(pts):
    out = []
    for lon, lat in pts:
        q = (max(-32400, min(32400, round(lon * SCALE))), round(lat * SCALE))
        if not out or out[-1] != q:
            out.append(q)
    return out

def runs(path):
    for line in lines(path):
        q = quantise(dp([(p[0], p[1]) for p in line], TOL))
        if len(q) < 2:
            continue
        i = 0
        while i < len(q) - 1:
            yield q[i:i + MAX_RUN]
            i += MAX_RUN - 1

def rings(path):
    """Each closed ring of the land, outer edges and holes alike, as its runs."""
    for f in json.load(open(path))["features"]:
        g = f["geometry"]
        polys = g["coordinates"] if g["type"] == "MultiPolygon" else [g["coordinates"]]
        for poly in polys:
            for ring in poly:
                q = quantise(dp([(p[0], p[1]) for p in ring], TOL))
                if len(q) < 4 or q[0] != q[-1]:
                    continue
                chain, i = [], 0
                while i < len(q) - 1:
                    chain.append(q[i:i + MAX_RUN])
                    i += MAX_RUN - 1
                yield chain

def emit_layer(out, name, path, closed=False):
    pts, idx, ring_idx = [], [], []
    if closed:
        chains = list(rings(path))
        at = 0
        for chain in chains:
            ring_idx.append((at, len(chain)))
            at += len(chain)
        source = (r for chain in chains for r in chain)
    else:
        source = runs(path)
    for r in source:
        xs = [p[0] for p in r]; ys = [p[1] for p in r]
        idx.append((len(pts), len(r), min(xs), min(ys), max(xs), max(ys)))
        pts.extend(r)
    out.write(f"static const BasemapPoint k_{name}_points[] = {{\n")
    for i in range(0, len(pts), 8):
        out.write("  " + " ".join(f"{{{x},{y}}}," for x, y in pts[i:i + 8]) + "\n")
    out.write("};\n")
    out.write(f"static const BasemapRun k_{name}_runs[] = {{\n")
    for r in idx:
        out.write("  {%d,%d,%d,%d,%d,%d},\n" % r)
    out.write("};\n")
    out.write(f"const BasemapLayer basemap_{name} = {{k_{name}_points, k_{name}_runs, {len(idx)}}};\n\n")
    if closed:
        out.write("const BasemapRing basemap_land_rings[] = {\n")
        for r in ring_idx:
            out.write("  {%d,%d},\n" % r)
        out.write("};\n")
        out.write(f"const uint16_t basemap_land_ring_count = {len(ring_idx)};\n\n")
    return len(pts), len(idx)

def airports(path):
    rows = []
    for r in csv.DictReader(open(path, encoding="utf-8")):
        if r["type"] not in ("large_airport", "medium_airport") or not r["iata_code"]:
            continue
        if r["type"] == "medium_airport" and r["scheduled_service"] != "yes":
            continue
        code = r["iata_code"].strip().upper()
        if len(code) != 3 or not code.isalpha():
            continue
        rows.append((round(float(r["longitude_deg"]) * SCALE), round(float(r["latitude_deg"]) * SCALE),
                     code, 1 if r["type"] == "large_airport" else 0))
    rows.sort(key=lambda a: (a[1], a[0]))
    return rows

# Military airfields, picked out of OurAirports by name: it has no field that
# says so. Misses some and will include the odd former base still called one.
BASE_WORDS = re.compile(
    r"\b(air base|airbase|air force base|afb|raf |rnas |naval air|army air ?field|aaf\b|mcas\b|nas\b|"
    r"air station|joint base|military|air force|base aérienne|ba \d+|fliegerhorst|heeresflugplatz|"
    r"base aérea|base aerea|aeroporto militare|vliegbasis|flyvestation|flygflottilj|"
    r"air national guard|jrb\b|mod\b|aac\b|army aviation)", re.I)
# Bases the names give no sign of, by ICAO code, with the name to show.
BASE_EXTRA = {
    "EGUW": "Wattisham AAC", "EGVP": "Middle Wallop AAC", "EGQL": "Leuchars", "EGDN": "Netheravon",
    "EGDJ": "Upavon", "EGOV": "RAF Valley", "EGOE": "Tern Hill", "EGDO": "RNAS Predannack",
}
BASE_SHORTER = [(r"\s*\(.*?\)", ""), (r"\s*/.*$", ""), (r" Air Force Base\b", " AFB"), (r" Air Base\b", " AB"),
                (r" Airbase\b", " AB"), (r" Naval Air Station\b", " NAS"), (r"^Naval Air Station ", "NAS "),
                (r" Army Air ?[Ff]ield\b", " AAF"), (r" Air National Guard Base\b", " ANGB"),
                (r" Air Reserve Base\b", " ARB"), (r" Joint Reserve Base\b", " JRB"),
                (r" Marine Corps Air Station\b", " MCAS"), (r"^Marine Corps Air Station ", "MCAS "),
                (r" (International |Regional |Municipal )?Airport\b", ""), (r" Airfield\b", ""),
                (r" Military\b", ""), (r"\s+", " ")]
BASE_NAME = 24  # with the terminator

def bases(path):
    rows = []
    for r in csv.DictReader(open(path, encoding="utf-8")):
        if r["type"] not in ("large_airport", "medium_airport", "small_airport"):
            continue
        extra = BASE_EXTRA.get(r["ident"])
        if not extra and not BASE_WORDS.search(r["name"] + " "):
            continue
        # One with airline service and a code is on the airport layer already.
        if r["scheduled_service"] == "yes" and r["iata_code"]:
            continue
        name = extra or r["name"]
        for pattern, to in BASE_SHORTER:
            name = re.sub(pattern, to, name)
        # The panel's fonts carry ASCII.
        name = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode().strip()
        name = name.replace('"', "").replace("\\", "")
        if len(name) < 3:
            continue
        name = name[:BASE_NAME - 1].rstrip()
        rows.append((round(float(r["longitude_deg"]) * SCALE), round(float(r["latitude_deg"]) * SCALE),
                     name, 1 if r["type"] == "small_airport" else 0))
    rows.sort(key=lambda a: (a[1], a[0]))
    return rows

def emit_bases(root, src):
    rows = bases(os.path.join(src, "airports.csv"))
    with open(os.path.join(root, "src/core/basemap_bases.cpp"), "w") as out:
        out.write("// Generated by tools/gen_basemap.py. Do not edit.\n"
                  "// Military airfields: OurAirports (public domain), chosen by name.\n\n"
                  "#include \"basemap.h\"\n\n")
        out.write("const BasemapBase basemap_bases[] = {\n")
        for lon, lat, name, minor in rows:
            out.write(f"  {{{lon},{lat},{minor},\"{name}\"}},\n")
        out.write("};\n")
        out.write(f"const uint16_t basemap_base_count = {len(rows)};\n")
    print(f"{len(rows)} military airfields")

def main():
    src = sys.argv[1]
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    emit_bases(root, src)
    # The outlines are large downloads and change rarely: without them, only
    # the airfields above are written again.
    if not os.path.exists(os.path.join(src, "ne_50m_land.geojson")):
        return
    with open(os.path.join(root, "src/core/basemap_data.cpp"), "w") as out:
        out.write("// Generated by tools/gen_basemap.py. Do not edit.\n"
                  "// Coastline and country borders: Natural Earth 1:50m (public domain).\n"
                  "// Airports: OurAirports (public domain).\n\n#include \"basemap.h\"\n\n")
        c = emit_layer(out, "coast", os.path.join(src, "ne_50m_land.geojson"), closed=True)
        b = emit_layer(out, "borders", os.path.join(src, "ne_50m_admin_0_boundary_lines_land.geojson"))
        ap = airports(os.path.join(src, "airports.csv"))
        out.write("const BasemapAirport basemap_airports[] = {\n")
        for lon, lat, code, large in ap:
            out.write(f"  {{{lon},{lat},\"{code}\",{large}}},\n")
        out.write("};\n")
        out.write(f"const uint16_t basemap_airport_count = {len(ap)};\n")
    print(f"coast {c[0]} points in {c[1]} runs; borders {b[0]} points in {b[1]} runs; {len(ap)} airports")

if __name__ == "__main__":
    main()
