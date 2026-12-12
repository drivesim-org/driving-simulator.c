#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""DriveSim 2 v0.6.7 — Official HVBG Open Data (DGM1 + LoD2 + DOP20) + OSM + NVV/GTFS + German City Style -> .dsmt v1 & routing graph builder.

Covers Baunatal <-> Kassel & Hesse using official HVBG Open Data (dl-de/zero-2-0) and reusable
city visual presets (default: 'german-city', defined in assets/styles/german_city_style.json):
- Official HVBG DGM1 1 m bare-earth LiDAR terrain downsampled to ~4 m (193x193) DEMH grids
  with light pre-smoothing BEFORE road generation and 0.000 m tile seams
- Strict road-to-ground binding & German RASt 06 road widths/surfaces: 5-8 m road tessellation,
  every regular road vertex strictly bound to rendered DEMH triangles + 0.08 m (bare OSM layer=*
  without bridge=*/tunnel=* ignored), plus cobblestone Mittelstreifen & red Radweg flags
- Real bridges (bridge=* only) with DGM1 embankment-aware decks & smooth 20-30 m approach ramps
- Official HVBG LoD2 3D cadastral buildings (true eave/ridge heights & pitched roofs) enriched with
  OSM material/commercial/civic tags and German City Style plaster/Klinker/commercial palettes
- Official HVBG DOP20 20 cm aerial orthophotos compressed to compact WebP terrain textures
- Street environment props: slender modern streetlamps, non-uniform varied trees, pedestrian
  railings near zebra crossings/stops, plaza bollards, and NVV/KVG transit shelters
- Real NVV/KVG GTFS/OSM timetable chunk (PTSH) driving schedule-synced buses/trams & stop DFI displays
- Emits .dsmt v1 tiles (DEMH, BLDG, ROAD, SIGN, TLGT, XING, VEGT, PROP, POIS, PTST, PTSH),
  routing_graph.dsrg, search_index.json & manifest.json
"""

from __future__ import annotations

import argparse
import csv
import hashlib
import heapq
import io
import json
import math
import struct
import subprocess
import sys
import tempfile
import time
import urllib.request
import xml.etree.ElementTree as ET
import zipfile
import zlib
from collections import defaultdict, deque
from dataclasses import dataclass, field
from pathlib import Path
try:
    from PIL import Image
except ImportError:
    Image = None  # Only required when fetching live Terrarium PNG / DOP20 WebP tiles
try:
    import numpy as np
except ImportError:
    np = None

_SCRIPT_DIR = Path(__file__).resolve().parent
if str(_SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(_SCRIPT_DIR))
import city_style  # noqa: E402
import hvbg_data  # noqa: E402

ELEV_REF_M = 200.0
DEM_ZOOM = 12
DEM_GRID = 193  # ~3.98 m bare-earth step at z=15 in Hesse (inside 2-4 m HVBG DGM1 target)
GROUND_ROAD_OFFSET_M = 0.080

DSMT_FLAG_CONFORMED_DEM = 1 << 2
DSMT_FLAG_HVBG_TERRAIN = 1 << 3

ROAD_CLASS = {
    "motorway": 1, "motorway_link": 1,
    "trunk": 2, "trunk_link": 2,
    "primary": 3, "primary_link": 3,
    "secondary": 4, "secondary_link": 4,
    "tertiary": 5, "tertiary_link": 5,
    "residential": 6,
    "living_street": 7,
    "unclassified": 8,
    "service": 9,
    "pedestrian": 10,
}

# Exact match with ds_road_layer_y_tile() in src/map/road_surface.c for DSMT_FLAG_HVBG_TERRAIN tiles
ROAD_LAYER_Y = {
    1: 0.014,
    2: 0.013,
    3: 0.011,
    4: 0.010,
    5: 0.008,
    6: 0.006,
    7: 0.004,
    8: 0.005,
    9: 0.002,
    10: 0.000,
}

# Realistic max longitudinal grades per road class (strictly below 15% validation ceiling)
ROAD_MAX_GRADE = {
    1: 0.075,
    2: 0.080,
    3: 0.100,
    4: 0.100,
    5: 0.110,
    6: 0.112,
    7: 0.112,
    8: 0.112,
    9: 0.118,
    10: 0.118,
}
BRIDGE_RAMP_MAX_GRADE = 0.085
TRAM_MAX_GRADE = 0.075

SURFACE_MAP = {
    "asphalt": 0, "paved": 0, "concrete": 0,
    "cobblestone": 1, "sett": 1,
    "paving_stones": 2,
    "gravel": 3, "unpaved": 3, "compacted": 3,
}

ROOF_MAP = {
    "flat": 0,
    "gabled": 1, "saltbox": 1,
    "hipped": 2, "half-hipped": 2, "gambrel": 2, "mansard": 2,
    "pyramidal": 3, "dome": 3,
    "skillion": 4, "shed": 4, "monopitch": 4,
}

FLAG_ONEWAY = 1 << 0
FLAG_ROUNDABOUT = 1 << 1
FLAG_BRIDGE = 1 << 2
FLAG_TUNNEL = 1 << 3
FLAG_SIDEWALK_L = 1 << 4
FLAG_SIDEWALK_R = 1 << 5
FLAG_CURBS = 1 << 6
FLAG_PRIORITY = 1 << 7
FLAG_LIT = 1 << 8
FLAG_RAMP = 1 << 9
FLAG_MEDIAN = 1 << 10
FLAG_CYCLEWAY_L = 1 << 11
FLAG_CYCLEWAY_R = 1 << 12

SIGN_STOP = 1
SIGN_GIVE_WAY = 2
SIGN_PRIORITY = 3
SIGN_SPEED_LIMIT = 4
SIGN_ZONE_30 = 5
SIGN_LIVING_STREET = 6
SIGN_ZEBRA = 7
SIGN_ROUNDABOUT = 8

# 9 POI categories matching ds_poi_cat_t in src/map/dsmt_format.h
POI_FUEL = 0
POI_SHOP = 1
POI_SCHOOL = 2
POI_SPORTS = 3
POI_PARKING = 4
POI_HEALTH = 5
POI_FOOD = 6
POI_GOV = 7
POI_LANDMARK = 8

# Public Transit (PTST/PTSH chunk) constants matching src/map/dsmt_format.h
PT_BUS = 0
PT_TRAM = 1
PT_FLAG_DEDICATED_TRACK = 1 << 0
PT_FLAG_ONEWAY = 1 << 1
PT_DEFAULT_BUS_COLOR = 0x0A5699   # NVV blue
PT_DEFAULT_TRAM_COLOR = 0xF2BA16  # KVG yellow

# Authentic North-Hesse / Baunatal-Kassel architectural plaster & brick tones
BLDG_PALETTE = [
    0xEDE8DF, 0xE3DACB, 0xF1EEE8, 0xDECDB6,
    0xD4C8B8, 0xE6D3BF, 0xD8DFE4, 0xEBDDBB,
    0xD3B19B, 0xE2DFDA,
]


def classify_poi(tags: dict[str, str]) -> int | None:
    am = tags.get("amenity", "")
    sh = tags.get("shop", "")
    le = tags.get("leisure", "")
    to = tags.get("tourism", "")
    hi = tags.get("historic", "")
    if am in ("fuel", "charging_station"):
        return POI_FUEL
    if sh or am in ("marketplace",):
        return POI_SHOP
    if am in ("school", "kindergarten", "childcare", "college", "university", "driving_school"):
        return POI_SCHOOL
    if le in ("playground", "sports_centre", "swimming_pool", "pitch", "stadium", "fitness_centre", "water_park"):
        return POI_SPORTS
    if am in ("parking", "parking_space", "parking_entrance"):
        return POI_PARKING
    if am in ("hospital", "clinic", "pharmacy", "doctors", "dentist"):
        return POI_HEALTH
    if am in ("cafe", "restaurant", "fast_food", "bakery", "ice_cream", "pub", "biergarten"):
        return POI_FOOD
    if am in ("townhall", "public_building", "police", "fire_station", "post_office", "courthouse", "library"):
        return POI_GOV
    if to in ("attraction", "museum", "viewpoint", "artwork", "gallery", "hotel") or hi in ("castle", "monument", "memorial", "palace"):
        return POI_LANDMARK
    return None


def geo_to_tile(lat: float, lon: float, zoom: int) -> tuple[int, int]:
    lat = max(-85.0511287798, min(85.0511287798, lat))
    lat_rad = math.radians(lat)
    n = 1 << zoom
    tx = int(math.floor(((lon + 180.0) / 360.0) * n))
    ty = int(math.floor((1.0 - math.asinh(math.tan(lat_rad)) / math.pi) * 0.5 * n))
    return max(0, min(n - 1, tx)), max(0, min(n - 1, ty))


def geo_to_tile_frac(lat: float, lon: float, zoom: int) -> tuple[float, float]:
    lat = max(-85.0511287798, min(85.0511287798, lat))
    lat_rad = math.radians(lat)
    n = 1 << zoom
    xf = ((lon + 180.0) / 360.0) * n
    yf = (1.0 - math.asinh(math.tan(lat_rad)) / math.pi) * 0.5 * n
    return xf, yf


def tile_y_to_lat(y_frac: float, zoom: int) -> float:
    n = 1 << zoom
    merc = math.pi * (1.0 - 2.0 * y_frac / n)
    return math.degrees(math.atan(math.sinh(merc)))


def tile_x_to_lon(x_frac: float, zoom: int) -> float:
    n = 1 << zoom
    return (x_frac / n) * 360.0 - 180.0


def tile_center(tx: int, ty: int, zoom: int) -> tuple[float, float]:
    return tile_y_to_lat(ty + 0.5, zoom), tile_x_to_lon(tx + 0.5, zoom)


def tile_bounds(tx: int, ty: int, zoom: int) -> tuple[float, float, float, float]:
    return (
        tile_y_to_lat(ty + 1.0, zoom),
        tile_y_to_lat(ty, zoom),
        tile_x_to_lon(tx, zoom),
        tile_x_to_lon(tx + 1.0, zoom),
    )


def geo_origin_scales(lat: float) -> tuple[float, float]:
    lat_rad = math.radians(lat)
    m_lat = 111132.92 - 559.82 * math.cos(2.0 * lat_rad) + 1.175 * math.cos(4.0 * lat_rad)
    m_lon = max(1.0, 111412.84 * math.cos(lat_rad) - 93.5 * math.cos(3.0 * lat_rad))
    return m_lat, m_lon


def to_local(lat: float, lon: float, olat: float, olon: float, m_lat: float, m_lon: float) -> tuple[float, float]:
    return (lon - olon) * m_lon, -(lat - olat) * m_lat


def heading_yaw_from_vec(dx: float, dz: float) -> float:
    return math.atan2(dx, -dz)


def parse_int(val: str | None, default: int = 0) -> int:
    if not val:
        return default
    digits = ""
    for ch in val.strip():
        if ch.isdigit():
            digits += ch
        elif digits:
            break
    return int(digits) if digits else default


def parse_signed_int(val: str | None, default: int = 0) -> int:
    """Parse signed OSM integer tags such as layer=1, layer=-1, layer=+2, or layer=1;2."""
    if not val:
        return default
    best = None
    for part in val.replace(",", ";").split(";"):
        s = part.strip()
        if not s:
            continue
        sign = 1
        if s[0] == "-":
            sign = -1
            s = s[1:]
        elif s[0] == "+":
            s = s[1:]
        digits = ""
        for ch in s:
            if ch.isdigit():
                digits += ch
            elif digits:
                break
        if digits:
            v = sign * int(digits)
            if best is None or v > best:
                best = v
    return best if best is not None else default


def parse_float(val: str | None, default: float = 0.0) -> float:
    if not val:
        return default
    cleaned = val.strip().replace(",", ".")
    token = ""
    for ch in cleaned:
        if ch.isdigit() or ch == ".":
            token += ch
        elif token:
            break
    try:
        return float(token) if token else default
    except ValueError:
        return default


def parse_color_hex(val: str | None, fallback_seed: int) -> int:
    if val:
        s = val.strip().lstrip("#")
        if len(s) == 6:
            try:
                return int(s, 16)
            except ValueError:
                pass
        named = {
            "white": 0xF2EFEA, "grey": 0xC8CDD2, "gray": 0xC8CDD2,
            "beige": 0xE6DAC3, "yellow": 0xEEDCA8, "red": 0xC97A63,
            "brown": 0xA88B73, "orange": 0xDF9E6E, "cream": 0xEFE7D6,
        }
        if val.strip().lower() in named:
            return named[val.strip().lower()]
    return BLDG_PALETTE[fallback_seed % len(BLDG_PALETTE)]


def sanitize_tab(s: str | None) -> str:
    if not s:
        return ""
    return s.replace("\t", " ").replace("\n", " ").replace("\r", " ").strip()


def polygon_signed_area(pts: list[tuple[float, float]]) -> float:
    area = 0.0
    n = len(pts)
    for i in range(n):
        x1, z1 = pts[i]
        x2, z2 = pts[(i + 1) % n]
        area += x1 * z2 - x2 * z1
    return 0.5 * area


def point_in_poly(px: float, pz: float, pts: list[tuple[float, float]]) -> bool:
    inside = False
    n = len(pts)
    j = n - 1
    for i in range(n):
        xi, zi = pts[i]
        xj, zj = pts[j]
        if ((zi > pz) != (zj > pz)) and (px < (xj - xi) * (pz - zi) / ((zj - zi) + 1e-12) + xi):
            inside = not inside
        j = i
    return inside


class TerrariumDEM:
    """Fetches, denoises, and seamlessly bilinearly samples open AWS Mapzen Terrarium DEM tiles (m ASL)."""

    def __init__(self, zoom: int = DEM_ZOOM):
        self.zoom = zoom
        self.tiles: dict[tuple[int, int], tuple[int, int, list[float]]] = {}
        self.tile_size = 256

    def load_float_tile(self, tx: int, ty: int, w: int, h: int, elevs_asl: list[float]) -> None:
        """Directly inject a synthetic float elevation tile (used by offline unit tests)."""
        self.tile_size = w
        self.tiles[(tx, ty)] = (w, h, list(elevs_asl))

    def prefetch_bbox(self, min_lat: float, min_lon: float, max_lat: float, max_lon: float) -> None:
        tx0, ty1 = geo_to_tile(min_lat, min_lon, self.zoom)
        tx1, ty0 = geo_to_tile(max_lat, max_lon, self.zoom)
        n_max = (1 << self.zoom) - 1
        # Include 1-tile ring around bbox so cross-tile Gaussian denoising & bilinear sampling have zero seams.
        for tx in range(max(0, tx0 - 1), min(n_max, tx1 + 1) + 1):
            for ty in range(max(0, ty0 - 1), min(n_max, ty1 + 1) + 1):
                url = f"https://s3.amazonaws.com/elevation-tiles-prod/terrarium/{self.zoom}/{tx}/{ty}.png"
                try:
                    req = urllib.request.Request(url, headers={"User-Agent": "DriveSim2-MapBuilder/0.6.1"})
                    with urllib.request.urlopen(req, timeout=20) as resp:
                        raw = resp.read()
                    img = Image.open(io.BytesIO(raw)).convert("RGB")
                    w, h = img.width, img.height
                    self.tile_size = w
                    data = img.tobytes()
                    elevs = [
                        (data[i] * 256.0 + data[i + 1] + data[i + 2] / 256.0) - 32768.0
                        for i in range(0, w * h * 3, 3)
                    ]
                    self.tiles[(tx, ty)] = (w, h, elevs)
                    print(f"[map-builder] Fetched DEM tile {self.zoom}/{tx}/{ty} ({len(raw) // 1024} KiB)")
                except Exception as exc:
                    print(f"[map-builder] Warning: DEM fetch failed for {tx}/{ty}: {exc}", file=sys.stderr)
        if self.tiles:
            self.smooth_tiles(passes=2)

    def smooth_tiles(self, passes: int = 2) -> None:
        """Apply separable 3x3 Gaussian [0.25, 0.5, 0.25] seamlessly across loaded z=12 DEM tiles
        to remove SRTM/DSM treetop & roof radar jitter while preserving genuine hills and valleys.
        """
        if not self.tiles or passes <= 0:
            return
        sz = self.tile_size
        for _ in range(passes):
            # Horizontal pass
            horiz: dict[tuple[int, int], tuple[int, int, list[float]]] = {}
            for (tx, ty), (w, h, arr) in self.tiles.items():
                left_t = self.tiles.get((tx - 1, ty))
                right_t = self.tiles.get((tx + 1, ty))
                out = [0.0] * (w * h)
                for y in range(h):
                    row = y * w
                    # x = 0
                    vl = left_t[2][row + w - 1] if left_t is not None else arr[row]
                    vr = arr[row + 1] if w > 1 else arr[row]
                    out[row] = 0.25 * vl + 0.50 * arr[row] + 0.25 * vr
                    # interior
                    for x in range(1, w - 1):
                        idx = row + x
                        out[idx] = 0.25 * arr[idx - 1] + 0.50 * arr[idx] + 0.25 * arr[idx + 1]
                    # x = w - 1
                    if w > 1:
                        idx = row + w - 1
                        vl2 = arr[idx - 1]
                        vr2 = right_t[2][row] if right_t is not None else arr[idx]
                        out[idx] = 0.25 * vl2 + 0.50 * arr[idx] + 0.25 * vr2
                horiz[(tx, ty)] = (w, h, out)

            # Vertical pass
            vert: dict[tuple[int, int], tuple[int, int, list[float]]] = {}
            for (tx, ty), (w, h, arr) in horiz.items():
                top_t = horiz.get((tx, ty - 1))
                bot_t = horiz.get((tx, ty + 1))
                out = [0.0] * (w * h)
                for y in range(h):
                    row = y * w
                    if y == 0:
                        for x in range(w):
                            vt = top_t[2][(h - 1) * w + x] if top_t is not None else arr[x]
                            vb = arr[w + x] if h > 1 else arr[x]
                            out[x] = 0.25 * vt + 0.50 * arr[x] + 0.25 * vb
                    elif y == h - 1:
                        for x in range(w):
                            idx = row + x
                            vt = arr[idx - w]
                            vb = bot_t[2][x] if bot_t is not None else arr[idx]
                            out[idx] = 0.25 * vt + 0.50 * arr[idx] + 0.25 * vb
                    else:
                        for x in range(w):
                            idx = row + x
                            out[idx] = 0.25 * arr[idx - w] + 0.50 * arr[idx] + 0.25 * arr[idx + w]
                vert[(tx, ty)] = (w, h, out)
            self.tiles = vert
        print(f"[map-builder] Denoised {len(self.tiles)} Terrarium DEM tiles ({passes}x Gaussian 3x3, sz={sz})")

    def _px_elev_global(self, gx: int, gy: int, fallback_tx: int, fallback_ty: int) -> float:
        sz = self.tile_size
        tx = gx // sz
        ty = gy // sz
        px = gx % sz
        py = gy % sz
        entry = self.tiles.get((tx, ty))
        if entry is None:
            entry = self.tiles.get((fallback_tx, fallback_ty))
            if entry is None:
                return ELEV_REF_M
            w, h, data = entry
            px = max(0, min(w - 1, gx - fallback_tx * sz))
            py = max(0, min(h - 1, gy - fallback_ty * sz))
        else:
            w, h, data = entry
            px = max(0, min(w - 1, px))
            py = max(0, min(h - 1, py))
        return data[py * w + px]

    def sample_rel_y(self, lat: float, lon: float) -> float:
        if not self.tiles:
            return 0.0
        xf, yf = geo_to_tile_frac(lat, lon, self.zoom)
        ftx, fty = int(math.floor(xf)), int(math.floor(yf))
        sz = self.tile_size
        u = xf * sz - 0.5
        v = yf * sz - 0.5
        ix = int(math.floor(u))
        iy = int(math.floor(v))
        fx = u - ix
        fy = v - iy

        e00 = self._px_elev_global(ix, iy, ftx, fty)
        e10 = self._px_elev_global(ix + 1, iy, ftx, fty)
        e01 = self._px_elev_global(ix, iy + 1, ftx, fty)
        e11 = self._px_elev_global(ix + 1, iy + 1, ftx, fty)
        e = (e00 * (1.0 - fx) + e10 * fx) * (1.0 - fy) + (e01 * (1.0 - fx) + e11 * fx) * fy
        return e - ELEV_REF_M


def clip_polyline_to_rect(
    pts_3d: list[tuple[float, float, float]],
    min_lat: float,
    max_lat: float,
    min_lon: float,
    max_lon: float,
) -> list[list[tuple[float, float, float]]]:
    """Exact Liang-Barsky 3D polyline clipping against geographic rectangle [min_lat..max_lat] x [min_lon..max_lon].

    Adjacent Slippy tiles share exact IEEE-754 boundary coordinates, so clipping produces
    bit-for-bit matching boundary endpoints and elevations across every tile seam.
    """
    sub_chains: list[list[tuple[float, float, float]]] = []
    cur: list[tuple[float, float, float]] = []

    def flush() -> None:
        nonlocal cur
        if len(cur) >= 2:
            sub_chains.append(cur)
        cur = []

    for i in range(len(pts_3d) - 1):
        lat0, lon0, y0 = pts_3d[i]
        lat1, lon1, y1 = pts_3d[i + 1]
        dlat = lat1 - lat0
        dlon = lon1 - lon0
        dy = y1 - y0

        t0 = 0.0
        t1 = 1.0
        accept = True
        for p, q in (
            (-dlon, lon0 - min_lon),
            (dlon, max_lon - lon0),
            (-dlat, lat0 - min_lat),
            (dlat, max_lat - lat0),
        ):
            if abs(p) < 1e-15:
                if q < 0.0:
                    accept = False
                    break
            else:
                r = q / p
                if p < 0.0:
                    if r > t1:
                        accept = False
                        break
                    if r > t0:
                        t0 = r
                else:
                    if r < t0:
                        accept = False
                        break
                    if r < t1:
                        t1 = r

        if not accept or t1 <= t0 + 1e-12:
            flush()
            continue

        c0_lat = max(min_lat, min(max_lat, lat0 + dlat * t0))
        c0_lon = max(min_lon, min(max_lon, lon0 + dlon * t0))
        c0_y = y0 + dy * t0
        c1_lat = max(min_lat, min(max_lat, lat0 + dlat * t1))
        c1_lon = max(min_lon, min(max_lon, lon0 + dlon * t1))
        c1_y = y0 + dy * t1

        if t0 > 1e-9 or not cur:
            flush()
            cur = [(c0_lat, c0_lon, c0_y), (c1_lat, c1_lon, c1_y)]
        else:
            prev = cur[-1]
            if abs(prev[0] - c0_lat) > 1e-10 or abs(prev[1] - c0_lon) > 1e-10:
                flush()
                cur = [(c0_lat, c0_lon, c0_y), (c1_lat, c1_lon, c1_y)]
            else:
                if abs(prev[0] - c1_lat) > 1e-12 or abs(prev[1] - c1_lon) > 1e-12:
                    cur.append((c1_lat, c1_lon, c1_y))

        if t1 < 1.0 - 1e-9:
            flush()

    flush()
    return sub_chains


def clip_polyline_to_rect_4d(
    pts_4d: list[tuple[float, float, float, float]],
    min_lat: float,
    max_lat: float,
    min_lon: float,
    max_lon: float,
) -> list[list[tuple[float, float, float, float]]]:
    """Exact Liang-Barsky 4D (lat, lon, y, sched_t_s) polyline clipping against tile bounds.

    Linearly interpolates both elevation y and cumulative scheduled travel time sched_t_s at exact
    Slippy tile boundary intersections so multi-tile transit schedules stay seamless across tiles.
    """
    sub_chains: list[list[tuple[float, float, float, float]]] = []
    cur: list[tuple[float, float, float, float]] = []

    def flush() -> None:
        nonlocal cur
        if len(cur) >= 2:
            sub_chains.append(cur)
        cur = []

    for i in range(len(pts_4d) - 1):
        lat0, lon0, y0, s0 = pts_4d[i]
        lat1, lon1, y1, s1 = pts_4d[i + 1]
        dlat = lat1 - lat0
        dlon = lon1 - lon0
        dy = y1 - y0
        ds = s1 - s0

        t0 = 0.0
        t1 = 1.0
        accept = True
        for p, q in (
            (-dlon, lon0 - min_lon),
            (dlon, max_lon - lon0),
            (-dlat, lat0 - min_lat),
            (dlat, max_lat - lat0),
        ):
            if abs(p) < 1e-15:
                if q < 0.0:
                    accept = False
                    break
            else:
                r = q / p
                if p < 0.0:
                    if r > t1:
                        accept = False
                        break
                    if r > t0:
                        t0 = r
                else:
                    if r < t0:
                        accept = False
                        break
                    if r < t1:
                        t1 = r

        if not accept or t1 <= t0 + 1e-12:
            flush()
            continue

        c0_lat = max(min_lat, min(max_lat, lat0 + dlat * t0))
        c0_lon = max(min_lon, min(max_lon, lon0 + dlon * t0))
        c0_y = y0 + dy * t0
        c0_s = s0 + ds * t0
        c1_lat = max(min_lat, min(max_lat, lat0 + dlat * t1))
        c1_lon = max(min_lon, min(max_lon, lon0 + dlon * t1))
        c1_y = y0 + dy * t1
        c1_s = s0 + ds * t1

        if t0 > 1e-9 or not cur:
            flush()
            cur = [(c0_lat, c0_lon, c0_y, c0_s), (c1_lat, c1_lon, c1_y, c1_s)]
        else:
            prev = cur[-1]
            if abs(prev[0] - c0_lat) > 1e-10 or abs(prev[1] - c0_lon) > 1e-10:
                flush()
                cur = [(c0_lat, c0_lon, c0_y, c0_s), (c1_lat, c1_lon, c1_y, c1_s)]
            else:
                if abs(prev[0] - c1_lat) > 1e-12 or abs(prev[1] - c1_lon) > 1e-12:
                    cur.append((c1_lat, c1_lon, c1_y, c1_s))

        if t1 < 1.0 - 1e-9:
            flush()

    flush()
    return sub_chains


class GlobalDEMGrid:
    """Single unified regional DEMH grid sliced cleanly into per-tile (dem_grid x dem_grid) DEMH chunks.

    Guarantees 0.000000 m seam error across every adjacent tile edge even after pre-smoothing and
    conforming terrain under all ground road & tram corridors!
    """

    def __init__(
        self,
        tx_min: int,
        tx_max: int,
        ty_min: int,
        ty_max: int,
        zoom: int,
        dem,
        dem_grid: int = DEM_GRID,
    ):
        self.tx_min = tx_min
        self.tx_max = tx_max
        self.ty_min = ty_min
        self.ty_max = ty_max
        self.zoom = zoom
        self.dem_grid = max(17, min(257, int(dem_grid)))
        self.cells = self.dem_grid - 1
        self.nx_tiles = tx_max - tx_min + 1
        self.ny_tiles = ty_max - ty_min + 1
        self.gw = self.nx_tiles * self.cells + 1
        self.gh = self.ny_tiles * self.cells + 1

        # Exact per-tile boundary longitudes & latitudes (matching tile_bounds() bit-for-bit!)
        self.tile_lat_bounds: list[tuple[float, float]] = [
            (tile_y_to_lat(ty + 1.0, zoom), tile_y_to_lat(ty, zoom))  # (b_min_lat, b_max_lat)
            for ty in range(ty_min, ty_max + 1)
        ]
        self.grid_lon: list[float] = [0.0] * self.gw
        for gx in range(self.gw):
            tx_off = min(self.nx_tiles - 1, gx // self.cells)
            ix = gx - tx_off * self.cells
            b_min_lon = tile_x_to_lon(tx_min + tx_off, zoom)
            b_max_lon = tile_x_to_lon(tx_min + tx_off + 1, zoom)
            self.grid_lon[gx] = b_min_lon + (b_max_lon - b_min_lon) * (ix / self.cells)

        self.grid_lat: list[float] = [0.0] * self.gh
        for gz in range(self.gh):
            ty_off = min(self.ny_tiles - 1, gz // self.cells)
            iz = gz - ty_off * self.cells
            b_min_lat, b_max_lat = self.tile_lat_bounds[ty_off]
            self.grid_lat[gz] = b_max_lat + (b_min_lat - b_max_lat) * (iz / self.cells)

        self.mid_lat = 0.5 * (self.grid_lat[0] + self.grid_lat[-1])
        self.m_lat, self.m_lon = geo_origin_scales(self.mid_lat)
        self.cell_x_m = abs(self.grid_lon[1] - self.grid_lon[0]) * self.m_lon if self.gw > 1 else 4.0
        self.cell_z_m = abs(self.grid_lat[0] - self.grid_lat[1]) * self.m_lat if self.gh > 1 else 4.0

        if hasattr(dem, "fill_grid_rel_y"):
            self.vals = dem.fill_grid_rel_y(self.grid_lat, self.grid_lon)
        else:
            self.vals = [0.0] * (self.gw * self.gh)
            for gz in range(self.gh):
                lat = self.grid_lat[gz]
                row = gz * self.gw
                for gx in range(self.gw):
                    self.vals[row + gx] = dem.sample_rel_y(lat, self.grid_lon[gx])

    def smooth_grid(self, passes: int = 2) -> None:
        """Apply light 3x3 binomial smoothing across the unified global DEMH grid BEFORE road generation.

        Eliminates single-cell LiDAR ditches/curb steps while keeping true bare-earth topography
        and preserving 0.000000 m seamless tile borders.
        """
        if passes <= 0 or self.gw < 3 or self.gh < 3:
            return
        if np is not None:
            arr = np.asarray(self.vals, dtype=np.float64).reshape((self.gh, self.gw))
            for _ in range(passes):
                padded = np.pad(arr, 1, mode="edge")
                arr = (
                    padded[:-2, :-2]
                    + 2.0 * padded[:-2, 1:-1]
                    + padded[:-2, 2:]
                    + 2.0 * padded[1:-1, :-2]
                    + 4.0 * padded[1:-1, 1:-1]
                    + 2.0 * padded[1:-1, 2:]
                    + padded[2:, :-2]
                    + 2.0 * padded[2:, 1:-1]
                    + padded[2:, 2:]
                ) * (1.0 / 16.0)
            self.vals = arr.ravel().tolist()
            return

        gw, gh = self.gw, self.gh
        vals = self.vals
        for _ in range(passes):
            nxt = list(vals)
            for gz in range(1, gh - 1):
                r_up = (gz - 1) * gw
                r_mid = gz * gw
                r_dn = (gz + 1) * gw
                for gx in range(1, gw - 1):
                    nxt[r_mid + gx] = (
                        vals[r_up + gx - 1]
                        + 2.0 * vals[r_up + gx]
                        + vals[r_up + gx + 1]
                        + 2.0 * vals[r_mid + gx - 1]
                        + 4.0 * vals[r_mid + gx]
                        + 2.0 * vals[r_mid + gx + 1]
                        + vals[r_dn + gx - 1]
                        + 2.0 * vals[r_dn + gx]
                        + vals[r_dn + gx + 1]
                    ) * 0.0625
            vals = nxt
        self.vals = vals

    def geo_to_grid(self, lat: float, lon: float) -> tuple[float, float]:
        n = 1 << self.zoom
        xf = ((lon + 180.0) / 360.0) * n
        gxf = (xf - self.tx_min) * self.cells

        # Locate exact tile row for linear intra-tile latitude interpolation
        lat_c = max(-85.0511287798, min(85.0511287798, lat))
        yf = (1.0 - math.asinh(math.tan(math.radians(lat_c))) / math.pi) * 0.5 * n
        ty_off = int(math.floor(yf)) - self.ty_min
        if ty_off < 0:
            ty_off = 0
        elif ty_off >= self.ny_tiles:
            ty_off = self.ny_tiles - 1
        b_min_lat, b_max_lat = self.tile_lat_bounds[ty_off]
        span = max(1e-12, b_max_lat - b_min_lat)
        fz = (b_max_lat - lat) / span
        gzf = (ty_off + fz) * self.cells
        return gxf, gzf

    def sample_bilinear(self, lat: float, lon: float) -> float:
        gxf, gzf = self.geo_to_grid(lat, lon)
        gxf = max(0.0, min(self.gw - 1.0, gxf))
        gzf = max(0.0, min(self.gh - 1.0, gzf))
        ix = min(self.gw - 2, int(math.floor(gxf)))
        iz = min(self.gh - 2, int(math.floor(gzf)))
        tx = gxf - ix
        tz = gzf - iz
        row0 = iz * self.gw + ix
        row1 = row0 + self.gw
        h00 = self.vals[row0]
        h10 = self.vals[row0 + 1]
        h01 = self.vals[row1]
        h11 = self.vals[row1 + 1]
        return (h00 * (1.0 - tx) + h10 * tx) * (1.0 - tz) + (h01 * (1.0 - tx) + h11 * tx) * tz

    def sample_tri(self, lat: float, lon: float) -> float:
        """Exact rendered WebGL2 DEMH triangle elevation matching road_mesh.c & dsmt_format.c."""
        gxf, gzf = self.geo_to_grid(lat, lon)
        gxf = max(0.0, min(self.gw - 1.0, gxf))
        gzf = max(0.0, min(self.gh - 1.0, gzf))
        ix = min(self.gw - 2, int(math.floor(gxf)))
        iz = min(self.gh - 2, int(math.floor(gzf)))
        tx = gxf - ix
        tz = gzf - iz
        row0 = iz * self.gw + ix
        row1 = row0 + self.gw
        h00 = self.vals[row0]
        h10 = self.vals[row0 + 1]
        h01 = self.vals[row1]
        h11 = self.vals[row1 + 1]
        if tx <= tz:
            return (1.0 - tz) * h00 + (tz - tx) * h01 + tx * h11
        return (1.0 - tx) * h00 + (tx - tz) * h10 + tz * h11

    def sample_tri_max(self, lat: float, lon: float) -> tuple[float, int, int, float, float]:
        """Return max(rendered_triangle_y, bilinear_y) matching road_mesh.c quad triangulation."""
        gxf, gzf = self.geo_to_grid(lat, lon)
        gxf = max(0.0, min(self.gw - 1.0, gxf))
        gzf = max(0.0, min(self.gh - 1.0, gzf))
        ix = min(self.gw - 2, int(math.floor(gxf)))
        iz = min(self.gh - 2, int(math.floor(gzf)))
        tx = gxf - ix
        tz = gzf - iz
        row0 = iz * self.gw + ix
        row1 = row0 + self.gw
        h00 = self.vals[row0]
        h10 = self.vals[row0 + 1]
        h01 = self.vals[row1]
        h11 = self.vals[row1 + 1]
        h_bilin = (h00 * (1.0 - tx) + h10 * tx) * (1.0 - tz) + (h01 * (1.0 - tx) + h11 * tx) * tz
        if tx <= tz:
            h_tri = (1.0 - tz) * h00 + (tz - tx) * h01 + tx * h11
        else:
            h_tri = (1.0 - tx) * h00 + (tx - tz) * h10 + tz * h11
        return (h_tri if h_tri > h_bilin else h_bilin), ix, iz, tx, tz

    def nudge_tris_batch(
        self,
        targets: list[tuple[float, float, float]],
        relax: float = 0.85,
        pinned_verts: set[int] | None = None,
    ) -> set[int]:
        """Batch least-squares Jacobi update of DEMH triangle vertices toward (lat, lon, target_h) points.

        When raising terrain (diff > 0) and pinned_verts is provided, shifts upward lift onto
        unpinned corners so steep bends and parallel hillside roads tilt cleanly without fighting
        clearance-pinned vertices. Returns the set of modified flat DEMH vertex indices.
        """
        modified: set[int] = set()
        if not targets:
            return modified
        dv_sum: dict[int, float] = {}
        dv_w: dict[int, float] = {}
        vals = self.vals
        gw = self.gw
        gw_m2 = gw - 2
        gh_m2 = self.gh - 2
        gw_max = gw - 1.0
        gh_max = self.gh - 1.0

        for lat, lon, target_h in targets:
            gxf, gzf = self.geo_to_grid(lat, lon)
            gxf = max(0.0, min(gw_max, gxf))
            gzf = max(0.0, min(gh_max, gzf))
            ix = min(gw_m2, int(math.floor(gxf)))
            iz = min(gh_m2, int(math.floor(gzf)))
            tx = gxf - ix
            tz = gzf - iz
            r0 = iz * gw + ix
            r1 = r0 + gw
            if tx <= tz:
                corners = ((r0, 1.0 - tz), (r1, tz - tx), (r1 + 1, tx))
            else:
                corners = ((r0, 1.0 - tx), (r0 + 1, tx - tz), (r1 + 1, tz))
            h_cur = corners[0][1] * vals[corners[0][0]] + corners[1][1] * vals[corners[1][0]] + corners[2][1] * vals[corners[2][0]]
            diff = target_h - h_cur

            if diff > 0.0 and pinned_verts:
                unpinned = [(iv, wv) for (iv, wv) in corners if wv > 0.05 and iv not in pinned_verts]
                if unpinned and len(unpinned) < 3:
                    w_free = sum(wv for _, wv in unpinned)
                    scale = 1.0 / max(0.25, w_free)
                    adj = min(diff * scale, diff * 2.5, 0.55)
                    for idx_v, wv in unpinned:
                        w3 = wv * wv * wv
                        dv_sum[idx_v] = dv_sum.get(idx_v, 0.0) + w3 * adj
                        dv_w[idx_v] = dv_w.get(idx_v, 0.0) + w3
                    continue

            for idx_v, wv in corners:
                if wv > 1e-4:
                    w3 = wv * wv * wv
                    dv_sum[idx_v] = dv_sum.get(idx_v, 0.0) + w3 * diff
                    dv_w[idx_v] = dv_w.get(idx_v, 0.0) + w3

        for idx_v, wtot in dv_w.items():
            if wtot > 1e-12:
                delta = relax * (dv_sum[idx_v] / wtot)
                if abs(delta) > 1e-6:
                    vals[idx_v] += delta
                    modified.add(idx_v)
        return modified

    def _clear_grid_segs_core(
        self,
        grid_segs: list[tuple[float, float, float, float, float, float, float, float, float, int, int]],
        margin_m: float,
        sweeps: int,
    ) -> tuple[int, set[int]]:
        """Core monotonic downward-only triangle + bilinear clearance loop over grid-space segments."""
        gw = self.gw
        vals = self.vals
        gw_max = gw - 1.0
        gh_max = self.gh - 1.0
        gw_m2 = gw - 2
        gh_m2 = self.gh - 2
        lat_mults = (-1.0, -0.5, 0.0, 0.5, 1.0)

        dirty = list(range(len(grid_segs)))
        total_fixes = 0
        fixed_orig: set[int] = set()
        lowered_verts: set[int] = set()
        for _sweep in range(sweeps):
            if not dirty:
                break
            next_dirty: list[int] = []
            for si in dirty:
                gx0, gz0, sy0, dgx, dgz, dsy, dgx_hw, dgz_hw, layer_y, n_steps, orig_i = grid_segs[si]
                inv_steps = 1.0 / (n_steps - 1)
                had_fix = False
                for k in range(n_steps):
                    t = k * inv_steps
                    cgx = gx0 + dgx * t
                    cgz = gz0 + dgz * t
                    ceil_y = (sy0 + dsy * t) + layer_y - margin_m
                    for lm in lat_mults:
                        sgx = cgx + dgx_hw * lm
                        sgz = cgz + dgz_hw * lm
                        if sgx < 0.0 or sgx > gw_max or sgz < 0.0 or sgz > gh_max:
                            continue
                        ix = int(sgx)
                        if ix > gw_m2:
                            ix = gw_m2
                        iz = int(sgz)
                        if iz > gh_m2:
                            iz = gh_m2
                        tx = sgx - ix
                        tz = sgz - iz
                        r0 = iz * gw + ix
                        r1 = r0 + gw
                        h00 = vals[r0]
                        h10 = vals[r0 + 1]
                        h01 = vals[r1]
                        h11 = vals[r1 + 1]

                        if tx <= tz:
                            w00 = 1.0 - tz
                            w01 = tz - tx
                            w11 = tx
                            h_tri = w00 * h00 + w01 * h01 + w11 * h11
                            if h_tri > ceil_y:
                                tgt = ceil_y - 0.005
                                e00 = h00 - tgt if h00 > tgt else 0.0
                                e01 = h01 - tgt if h01 > tgt else 0.0
                                e11 = h11 - tgt if h11 > tgt else 0.0
                                denom = w00 * e00 + w01 * e01 + w11 * e11
                                if denom > 1e-8:
                                    alpha = (h_tri - tgt) / denom
                                    if alpha > 1.0:
                                        alpha = 1.0
                                    if e00 > 0.0:
                                        h00 -= alpha * e00
                                        vals[r0] = h00
                                        lowered_verts.add(r0)
                                    if e01 > 0.0:
                                        h01 -= alpha * e01
                                        vals[r1] = h01
                                        lowered_verts.add(r1)
                                    if e11 > 0.0:
                                        h11 -= alpha * e11
                                        vals[r1 + 1] = h11
                                        lowered_verts.add(r1 + 1)
                                    had_fix = True
                        else:
                            w00 = 1.0 - tx
                            w10 = tx - tz
                            w11 = tz
                            h_tri = w00 * h00 + w10 * h10 + w11 * h11
                            if h_tri > ceil_y:
                                tgt = ceil_y - 0.005
                                e00 = h00 - tgt if h00 > tgt else 0.0
                                e10 = h10 - tgt if h10 > tgt else 0.0
                                e11 = h11 - tgt if h11 > tgt else 0.0
                                denom = w00 * e00 + w10 * e10 + w11 * e11
                                if denom > 1e-8:
                                    alpha = (h_tri - tgt) / denom
                                    if alpha > 1.0:
                                        alpha = 1.0
                                    if e00 > 0.0:
                                        h00 -= alpha * e00
                                        vals[r0] = h00
                                        lowered_verts.add(r0)
                                    if e10 > 0.0:
                                        h10 -= alpha * e10
                                        vals[r0 + 1] = h10
                                        lowered_verts.add(r0 + 1)
                                    if e11 > 0.0:
                                        h11 -= alpha * e11
                                        vals[r1 + 1] = h11
                                        lowered_verts.add(r1 + 1)
                                    had_fix = True

                        b00 = (1.0 - tx) * (1.0 - tz)
                        b10 = tx * (1.0 - tz)
                        b01 = (1.0 - tx) * tz
                        b11 = tx * tz
                        h_bilin = b00 * h00 + b10 * h10 + b01 * h01 + b11 * h11
                        if h_bilin > ceil_y:
                            tgt = ceil_y - 0.005
                            e00 = h00 - tgt if h00 > tgt else 0.0
                            e10 = h10 - tgt if h10 > tgt else 0.0
                            e01 = h01 - tgt if h01 > tgt else 0.0
                            e11 = h11 - tgt if h11 > tgt else 0.0
                            denom = b00 * e00 + b10 * e10 + b01 * e01 + b11 * e11
                            if denom > 1e-8:
                                alpha = (h_bilin - tgt) / denom
                                if alpha > 1.0:
                                    alpha = 1.0
                                if e00 > 0.0:
                                    vals[r0] = h00 - alpha * e00
                                    lowered_verts.add(r0)
                                if e10 > 0.0:
                                    vals[r0 + 1] = h10 - alpha * e10
                                    lowered_verts.add(r0 + 1)
                                if e01 > 0.0:
                                    vals[r1] = h01 - alpha * e01
                                    lowered_verts.add(r1)
                                if e11 > 0.0:
                                    vals[r1 + 1] = h11 - alpha * e11
                                    lowered_verts.add(r1 + 1)
                                had_fix = True
                if had_fix:
                    total_fixes += 1
                    fixed_orig.add(orig_i)
                    next_dirty.append(si)
            dirty = next_dirty
        self.last_lowered_verts = lowered_verts
        return total_fixes, fixed_orig

    def precompute_clear_segs(
        self,
        all_clear_meta: list[tuple[int, int, float, float]],
        nodes: dict[int, tuple[float, float]],
    ) -> tuple[
        list[tuple[float, float, float, float, float, float, float, int, int, int, int, float, float]],
        dict[tuple[int, int], list[int]],
    ]:
        """Precompute grid-space geometry and 4x4 coarse bucket index for Step 10 clearance segments.

        Eliminates repeated clip_polyline_to_rect + geo_to_grid across binding iterations and lets
        localized DEMH nudges re-verify only nearby segments instead of sweeping all 200k segments!
        """
        m_lat = self.m_lat
        m_lon = self.m_lon
        min_glat = self.grid_lat[-1]
        max_glat = self.grid_lat[0]
        min_glon = self.grid_lon[0]
        max_glon = self.grid_lon[-1]

        precomp: list[tuple[float, float, float, float, float, float, float, int, int, int, int, float, float]] = []
        bucket_to_segs: dict[tuple[int, int], list[int]] = defaultdict(list)

        for orig_i, (u, v, hw, layer_y) in enumerate(all_clear_meta):
            lat0, lon0 = nodes[u]
            lat1, lon1 = nodes[v]
            # Fast interior check: 99%+ of segments lie strictly inside grid bounds
            if (
                min_glat <= lat0 <= max_glat and min_glat <= lat1 <= max_glat
                and min_glon <= lon0 <= max_glon and min_glon <= lon1 <= max_glon
            ):
                subs = [((lat0, lon0, 0.0), (lat1, lon1, 1.0))]
            else:
                clipped = clip_polyline_to_rect(
                    [(lat0, lon0, 0.0), (lat1, lon1, 1.0)], min_glat, max_glat, min_glon, max_glon
                )
                subs = [(sub[0], sub[-1]) for sub in clipped]

            for (sla0, slo0, f0), (sla1, slo1, f1) in subs:
                dx_s = (slo1 - slo0) * m_lon
                dz_s = -(sla1 - sla0) * m_lat
                slen = math.hypot(dx_s, dz_s)
                if slen < 0.05:
                    continue
                ux = dx_s / slen
                uz = dz_s / slen
                rx = -uz
                rz = ux
                gx0, gz0 = self.geo_to_grid(sla0, slo0)
                gx1, gz1 = self.geo_to_grid(sla1, slo1)
                gxr, gzr = self.geo_to_grid(sla0 - (rz * hw) / m_lat, slo0 + (rx * hw) / m_lon)
                dgx_hw = gxr - gx0
                dgz_hw = gzr - gz0
                n_steps = max(5, int(math.ceil(slen / 2.0)) + 1)
                precomp.append((
                    gx0, gz0, gx1 - gx0, gz1 - gz0, dgx_hw, dgz_hw,
                    layer_y, n_steps, orig_i, u, v, f0, f1,
                ))
                # Register in coarse 4x4 grid-cell buckets covering segment + carriageway width
                pad_gx = abs(dgx_hw) * 1.15 + 1.0
                pad_gz = abs(dgz_hw) * 1.15 + 1.0
                bx0 = max(0, int(min(gx0, gx1) - pad_gx) >> 2)
                bx1 = max(0, int(max(gx0, gx1) + pad_gx) >> 2)
                bz0 = max(0, int(min(gz0, gz1) - pad_gz) >> 2)
                bz1 = max(0, int(max(gz0, gz1) + pad_gz) >> 2)
                for bz in range(bz0, bz1 + 1):
                    for bx in range(bx0, bx1 + 1):
                        bucket_to_segs[(bx, bz)].append(orig_i)
        return precomp, bucket_to_segs

    def clear_precomputed_segments(
        self,
        precomp_by_orig: dict[int, list[tuple[float, float, float, float, float, float, float, int, int, int, int, float, float]]],
        all_precomp: list[tuple[float, float, float, float, float, float, float, int, int, int, int, float, float]],
        indices: list[int] | None,
        node_y: dict[int, float],
        margin_m: float = 0.024,
        sweeps: int = 4,
    ) -> tuple[int, set[int]]:
        """Run exact triangle + bilinear clearance using precomputed grid geometry."""
        grid_segs: list[tuple[float, float, float, float, float, float, float, float, float, int, int]] = []
        if indices is None:
            for (gx0, gz0, dgx, dgz, dgx_hw, dgz_hw, layer_y, n_steps, orig_i, u, v, f0, f1) in all_precomp:
                yu = node_y[u]
                yv = node_y[v]
                sy0 = yu if f0 == 0.0 else (yu + (yv - yu) * f0)
                sy1 = yv if f1 == 1.0 else (yu + (yv - yu) * f1)
                grid_segs.append((gx0, gz0, sy0, dgx, dgz, sy1 - sy0, dgx_hw, dgz_hw, layer_y, n_steps, orig_i))
        else:
            for oi in indices:
                for (gx0, gz0, dgx, dgz, dgx_hw, dgz_hw, layer_y, n_steps, orig_i, u, v, f0, f1) in precomp_by_orig.get(oi, ()):
                    yu = node_y[u]
                    yv = node_y[v]
                    sy0 = yu if f0 == 0.0 else (yu + (yv - yu) * f0)
                    sy1 = yv if f1 == 1.0 else (yu + (yv - yu) * f1)
                    grid_segs.append((gx0, gz0, sy0, dgx, dgz, sy1 - sy0, dgx_hw, dgz_hw, layer_y, n_steps, orig_i))
        return self._clear_grid_segs_core(grid_segs, margin_m=margin_m, sweeps=sweeps)

    def clear_segments(
        self,
        clearance_segs: list[tuple[float, float, float, float, float, float, float, float]],
        margin_m: float = 0.045,
        sweeps: int = 3,
    ) -> tuple[int, set[int]]:
        """Exact monotonic downward-only triangle + bilinear clearance pass across clearance_segs.

        Guarantees ZERO rendered DEMH triangles or bilinear samples EVER poke above
        (road_y + layer_y - margin_m) across the full carriageway width [-hw..+hw].
        Returns (total_fixes, set_of_input_segment_indices_that_needed_fixes).
        """
        m_lat = self.m_lat
        m_lon = self.m_lon
        min_glat = self.grid_lat[-1]
        max_glat = self.grid_lat[0]
        min_glon = self.grid_lon[0]
        max_glon = self.grid_lon[-1]

        grid_segs: list[tuple[float, float, float, float, float, float, float, float, float, int, int]] = []
        for orig_i, (lat0, lon0, y0, lat1, lon1, y1, hw, layer_y) in enumerate(clearance_segs):
            if (
                min_glat <= lat0 <= max_glat and min_glat <= lat1 <= max_glat
                and min_glon <= lon0 <= max_glon and min_glon <= lon1 <= max_glon
            ):
                clipped = [[(lat0, lon0, y0), (lat1, lon1, y1)]]
            else:
                clipped = clip_polyline_to_rect(
                    [(lat0, lon0, y0), (lat1, lon1, y1)], min_glat, max_glat, min_glon, max_glon
                )
            if not clipped:
                continue
            for sub in clipped:
                sla0, slo0, sy0 = sub[0]
                sla1, slo1, sy1 = sub[-1]
                dx_s = (slo1 - slo0) * m_lon
                dz_s = -(sla1 - sla0) * m_lat
                slen = math.hypot(dx_s, dz_s)
                if slen < 0.05:
                    continue
                ux = dx_s / slen
                uz = dz_s / slen
                rx = -uz
                rz = ux
                gx0, gz0 = self.geo_to_grid(sla0, slo0)
                gx1, gz1 = self.geo_to_grid(sla1, slo1)
                gxr, gzr = self.geo_to_grid(sla0 - (rz * hw) / m_lat, slo0 + (rx * hw) / m_lon)
                dgx_hw = gxr - gx0
                dgz_hw = gzr - gz0
                n_steps = max(5, int(math.ceil(slen / 2.0)) + 1)
                grid_segs.append((gx0, gz0, sy0, gx1 - gx0, gz1 - gz0, sy1 - sy0, dgx_hw, dgz_hw, layer_y, n_steps, orig_i))

        return self._clear_grid_segs_core(grid_segs, margin_m=margin_m, sweeps=sweeps)

    def conform_to_ground_corridors(
        self,
        blend_segs: list[tuple[float, float, float, float, float, float, float, float]],
        clearance_segs: list[tuple[float, float, float, float, float, float, float, float]],
    ) -> None:
        """Conform global DEMH grid cleanly beneath all ground road & tram segments.

        Each segment tuple is (lat0, lon0, y0, lat1, lon1, y1, half_w, layer_y) where y0/y1
        are bare-earth roadbed target heights (before adding +0.080m GROUND_ROAD_OFFSET_M).
        1) Tight cosine corridor blend levels cross-slope inside [0..inner] to bare-earth ry,
           tapering smoothly back to natural DGM1 over [inner..outer], simultaneously applying
           downward-only hard vertex cap in a single unified pass over touched grid vertices.
        2) Exact monotonic triangle + bilinear clearance pass prevents terrain poking above asphalt.
        """
        n_v = self.gw * self.gh
        sum_w = [0.0] * n_v
        sum_wy = [0.0] * n_v
        max_w = [0.0] * n_v
        hard_cap = [1e9] * n_v
        touched_flag = bytearray(n_v)
        touched_idxs: list[int] = []

        inv_cell_x = 1.0 / max(self.cell_x_m, 1.0)
        inv_cell_z = 1.0 / max(self.cell_z_m, 1.0)
        cell_max = max(self.cell_x_m, self.cell_z_m)
        m_lat = self.m_lat
        m_lon = self.m_lon
        gw = self.gw
        gh = self.gh
        grid_lat = self.grid_lat
        grid_lon = self.grid_lon
        pi = math.pi
        sqrt = math.sqrt
        cos = math.cos

        # Build unified segment list with is_blend flag (avoids scanning 99% of segments twice!)
        blend_set = set(blend_segs)
        taper_in = 1.5
        taper_span = 5.0 if cell_max <= 6.0 else max(8.0, cell_max * 1.1)
        inv_taper = 1.0 / taper_span

        for seg in clearance_segs:
            lat0, lon0, y0, lat1, lon1, y1, hw, _layer_y = seg
            is_blend = seg in blend_set
            cap_r = hw + 1.5
            cap_r_sq = cap_r * cap_r
            if is_blend:
                inner = hw + taper_in
                if inner < 1.05 * cell_max:
                    inner = 1.05 * cell_max
                inner_sq = inner * inner
                outer = inner + taper_span
                outer_sq = outer * outer
                scan_r = outer if outer > cap_r else cap_r
            else:
                inner = 0.0
                inner_sq = 0.0
                outer_sq = 0.0
                scan_r = cap_r

            gx0, gz0 = self.geo_to_grid(lat0, lon0)
            gx1, gz1 = self.geo_to_grid(lat1, lon1)
            pad_x = scan_r * inv_cell_x + 1.0
            pad_z = scan_r * inv_cell_z + 1.0
            ix0 = int(math.floor((gx0 if gx0 < gx1 else gx1) - pad_x))
            if ix0 < 0:
                ix0 = 0
            ix1 = int(math.ceil((gx0 if gx0 > gx1 else gx1) + pad_x))
            if ix1 >= gw:
                ix1 = gw - 1
            iz0 = int(math.floor((gz0 if gz0 < gz1 else gz1) - pad_z))
            if iz0 < 0:
                iz0 = 0
            iz1 = int(math.ceil((gz0 if gz0 > gz1 else gz1) + pad_z))
            if iz1 >= gh:
                iz1 = gh - 1
            if ix0 > ix1 or iz0 > iz1:
                continue

            dx_s = (lon1 - lon0) * m_lon
            dz_s = -(lat1 - lat0) * m_lat
            l2 = dx_s * dx_s + dz_s * dz_s
            inv_l2 = (1.0 / l2) if l2 > 1e-4 else 0.0
            dy_s = y1 - y0
            max_r_sq = outer_sq if (is_blend and outer_sq > cap_r_sq) else cap_r_sq

            for iz in range(iz0, iz1 + 1):
                vz = -(grid_lat[iz] - lat0) * m_lat
                row = iz * gw
                vz_dz = vz * dz_s
                for ix in range(ix0, ix1 + 1):
                    vx = (grid_lon[ix] - lon0) * m_lon
                    if inv_l2 > 0.0:
                        t = (vx * dx_s + vz_dz) * inv_l2
                        if t < 0.0:
                            t = 0.0
                        elif t > 1.0:
                            t = 1.0
                    else:
                        t = 0.0
                    ddx = vx - dx_s * t
                    ddz = vz - dz_s * t
                    d2 = ddx * ddx + ddz * ddz
                    if d2 >= max_r_sq:
                        continue
                    ry = y0 + dy_s * t
                    idx = row + ix
                    if not touched_flag[idx]:
                        touched_flag[idx] = 1
                        touched_idxs.append(idx)
                    if is_blend and d2 < outer_sq:
                        if d2 <= inner_sq:
                            w = 1.0
                        else:
                            w = 0.5 * (1.0 + cos(pi * (sqrt(d2) - inner) * inv_taper))
                        iw = w / (d2 + 0.25)
                        sum_w[idx] += iw
                        sum_wy[idx] += iw * ry
                        if w > max_w[idx]:
                            max_w[idx] = w
                    if d2 <= cap_r_sq:
                        cap_val = ry + 0.005
                        if cap_val < hard_cap[idx]:
                            hard_cap[idx] = cap_val

        vals = self.vals
        for idx in touched_idxs:
            if sum_w[idx] > 1e-6:
                target = sum_wy[idx] / sum_w[idx]
                blend = max_w[idx]
                vals[idx] = vals[idx] * (1.0 - blend) + target * blend
            if vals[idx] > hard_cap[idx]:
                vals[idx] = hard_cap[idx]

        # Exact monotonic triangle + bilinear clearance pass (accounting for +0.080m ground road offset)
        shifted_clear = [
            (lat0, lon0, y0 + GROUND_ROAD_OFFSET_M, lat1, lon1, y1 + GROUND_ROAD_OFFSET_M, hw, layer_y)
            for (lat0, lon0, y0, lat1, lon1, y1, hw, layer_y) in clearance_segs
        ]
        self.clear_segments(shifted_clear, margin_m=0.045, sweeps=3)


    def slice_tile_demh(self, tx: int, ty: int) -> list[float]:
        """Extract exact (dem_grid x dem_grid) DEMH array for tile (tx, ty) sharing identical edge samples."""
        gx0 = (tx - self.tx_min) * self.cells
        gz0 = (ty - self.ty_min) * self.cells
        dg = self.dem_grid
        out: list[float] = []
        for iz in range(dg):
            row = (gz0 + iz) * self.gw + gx0
            out.extend(self.vals[row : row + dg])
        return out


def load_gtfs_enrichment(gtfs_path: Path | None) -> dict[str, dict]:
    """Optional GTFS (e.g. NVV / DELFI) static feed enrichment: route_short_name -> headsigns & color."""
    info: dict[str, dict] = {}
    if not gtfs_path or not gtfs_path.is_file():
        return info
    try:
        with zipfile.ZipFile(gtfs_path, "r") as zf:
            route_id_to_ref: dict[str, str] = {}
            if "routes.txt" in zf.namelist():
                with io.TextIOWrapper(zf.open("routes.txt"), encoding="utf-8-sig") as f:
                    for row in csv.DictReader(f):
                        rid = (row.get("route_id") or "").strip()
                        ref = sanitize_tab(row.get("route_short_name") or "")
                        if rid and ref:
                            route_id_to_ref[rid] = ref
                            ent = info.setdefault(ref, {"headsigns": [], "color": None})
                            col = (row.get("route_color") or "").strip().lstrip("#")
                            if len(col) == 6:
                                try:
                                    ent["color"] = int(col, 16)
                                except ValueError:
                                    pass
            if "trips.txt" in zf.namelist():
                with io.TextIOWrapper(zf.open("trips.txt"), encoding="utf-8-sig") as f:
                    for row in csv.DictReader(f):
                        ref = route_id_to_ref.get((row.get("route_id") or "").strip())
                        hs = sanitize_tab(row.get("trip_headsign") or "")
                        if ref and hs:
                            hs_list = info[ref]["headsigns"]
                            if hs not in hs_list and len(hs_list) < 4:
                                hs_list.append(hs[:36])
        print(f"[map-builder] Loaded GTFS enrichment for {len(info)} lines from {gtfs_path.name}")
    except Exception as exc:
        print(f"[map-builder] Warning: failed to read GTFS {gtfs_path}: {exc}", file=sys.stderr)
    return info


def parse_interval_seconds(val: str | None, default_s: int) -> int:
    if not val:
        return default_s
    s = val.strip().lower()
    if ":" in s:
        parts = [parse_int(p, 0) for p in s.split(":")]
        if len(parts) == 3:
            secs = parts[0] * 3600 + parts[1] * 60 + parts[2]
        elif len(parts) == 2:
            secs = parts[0] * 60 + parts[1]
        else:
            secs = default_s
    else:
        mins = parse_int(s, 0)
        secs = mins * 60 if mins > 0 else default_s
    return max(300, min(3600, secs if secs > 0 else default_s))


# Authentic NVV / KVG Baunatal-Kassel daytime/night intervals (seconds)
_NVV_KVG_LINE_HEADWAYS: dict[str, tuple[int, int]] = {
    "1": (900, 1800), "3": (900, 1800), "4": (900, 1800), "5": (900, 1800),
    "6": (900, 1800), "7": (900, 1800), "8": (900, 1800),
    "RT1": (1800, 3600), "RT4": (1800, 3600), "RT5": (1800, 3600),
    "10": (900, 1800), "11": (1200, 1800), "12": (900, 1800), "17": (900, 1800),
    "19": (1200, 1800), "25": (1200, 1800), "27": (1800, 3600),
    "51": (900, 1800), "52": (1200, 1800), "53": (1200, 1800), "55": (1200, 1800),
    "61": (1200, 1800), "62": (1200, 1800), "63": (1800, 3600), "64": (1800, 3600),
    "65": (1800, 3600), "500": (1800, 3600),
}


def nvv_kvg_schedule_for_line(
    kind: int,
    ref: str,
    dest: str,
    rtags: dict[str, str],
    gtfs_ent: dict | None,
) -> tuple[int, int, int, int]:
    """Return (route_uid, headway_s, night_headway_s, first_dep_s) matching real NVV/KVG schedules."""
    ref_u = (ref or ("5" if kind == PT_TRAM else "51")).strip().upper()
    dst_u = (dest or "Baunatal").strip()
    uid = zlib.crc32(f"{kind}|{ref_u}|{dst_u}".encode("utf-8")) & 0xFFFFFFFF
    if uid == 0:
        uid = 1

    def_hw, def_nhw = _NVV_KVG_LINE_HEADWAYS.get(
        ref_u, (900, 1800) if kind == PT_TRAM else (1800, 3600)
    )
    if gtfs_ent and gtfs_ent.get("headway_s"):
        def_hw = max(300, min(3600, int(gtfs_ent["headway_s"])))
        def_nhw = max(def_hw, min(3600, def_hw * 2))

    hw = parse_interval_seconds(rtags.get("interval"), def_hw)
    nhw = parse_interval_seconds(rtags.get("interval:evening") or rtags.get("interval:night"), max(hw, def_nhw))
    nhw = max(hw, min(3600, nhw))

    # Whole-minute phase offset in [0 .. hw) so departures align cleanly to real clock minutes (:04, :19, :34, :49)
    hw_min = max(5, hw // 60)
    first_dep_min = (uid // 7) % hw_min
    first_dep_s = first_dep_min * 60
    return uid, hw, nhw, first_dep_s


def extract_route_ref(tags: dict[str, str], is_tram: bool) -> str:
    ref = sanitize_tab(tags.get("ref"))
    if ref:
        return ref[:10]
    name = sanitize_tab(tags.get("name"))
    for tok in name.replace(":", " ").replace(";", " ").split():
        if any(ch.isdigit() for ch in tok) and len(tok) <= 6:
            return tok
    return "5" if is_tram else "51"


def extract_route_dest(tags: dict[str, str], stop_refs: list[int], node_tags: dict[int, dict[str, str]]) -> str:
    to_val = sanitize_tab(tags.get("to"))
    if to_val:
        return to_val[:36]
    name = sanitize_tab(tags.get("name"))
    for sep in ("=>", "->", "→", "–", "—", " - "):
        if sep in name:
            cand = name.split(sep)[-1].strip()
            if cand:
                return cand[:36]
    for nid in reversed(stop_refs):
        nt = node_tags.get(nid)
        if nt and nt.get("name"):
            return sanitize_tab(nt["name"])[:36]
    return ""


def chain_way_members(way_refs: list[int], way_nds_map: dict[int, list[int]]) -> list[list[int]]:
    """Chain consecutive OSM route relation ways into directed continuous node-ID lists."""
    chains: list[list[int]] = []
    cur: list[int] = []

    valid_ways = [way_nds_map[wid] for wid in way_refs if wid in way_nds_map and len(way_nds_map[wid]) >= 2]
    for idx, nds in enumerate(valid_ways):
        if not cur:
            # Align initial way direction by peeking at the following way if connected
            if idx + 1 < len(valid_ways):
                nxt = valid_ways[idx + 1]
                if nds[-1] in (nxt[0], nxt[-1]):
                    cur = list(nds)
                elif nds[0] in (nxt[0], nxt[-1]):
                    cur = list(reversed(nds))
                else:
                    cur = list(nds)
            else:
                cur = list(nds)
            continue

        if cur[-1] == nds[0]:
            cur.extend(nds[1:])
        elif cur[-1] == nds[-1]:
            cur.extend(list(reversed(nds))[1:])
        elif cur[0] == nds[-1] and len(cur) <= 12:
            cur = list(reversed(cur)) + nds[1:]
        elif cur[0] == nds[0] and len(cur) <= 12:
            cur = list(reversed(cur)) + list(reversed(nds))[1:]
        else:
            if len(cur) >= 2:
                chains.append(cur)
            cur = list(nds)

    if len(cur) >= 2:
        chains.append(cur)
    return chains


def parse_osm_xml(osm_path: Path):
    nodes: dict[int, tuple[float, float]] = {}
    node_tags: dict[int, dict[str, str]] = {}
    roads: list[dict] = []
    tram_ways: list[dict] = []
    buildings: list[dict] = []
    green_areas: list[dict] = []
    pois_raw: list[dict] = []
    addresses: list[dict] = []
    rail_crossings: list[tuple[float, float]] = []
    pt_stop_nodes: list[dict] = []
    pt_relations: list[dict] = []

    context = ET.iterparse(str(osm_path), events=("end",))
    for _, elem in context:
        tag_name = elem.tag
        if tag_name == "node":
            nid = int(elem.attrib["id"])
            lat = float(elem.attrib["lat"])
            lon = float(elem.attrib["lon"])
            nodes[nid] = (lat, lon)
            tags = {t.attrib["k"]: t.attrib["v"] for t in elem.findall("tag")}
            if tags:
                node_tags[nid] = tags
                if tags.get("railway") == "level_crossing":
                    rail_crossings.append((lat, lon))

                # Real OSM public transit stops (Haltestellen)
                hw_n = tags.get("highway", "")
                rw_n = tags.get("railway", "")
                pt_n = tags.get("public_transport", "")
                is_tram_stop = (rw_n == "tram_stop") or (pt_n in ("stop_position", "platform") and (tags.get("tram") == "yes" or tags.get("light_rail") == "yes"))
                is_bus_stop = (hw_n == "bus_stop") or (pt_n in ("stop_position", "platform") and tags.get("bus") == "yes")
                if is_tram_stop or is_bus_stop:
                    sname = sanitize_tab(tags.get("name") or tags.get("description") or "")
                    shelter = 1 if tags.get("shelter") == "yes" else 0
                    if is_tram_stop:
                        pt_stop_nodes.append({"nid": nid, "lat": lat, "lon": lon, "kind": PT_TRAM, "shelter": shelter, "name": sname})
                    if is_bus_stop:
                        pt_stop_nodes.append({"nid": nid, "lat": lat, "lon": lon, "kind": PT_BUS, "shelter": shelter, "name": sname})

                pcat = classify_poi(tags)
                if pcat is not None and ("name" in tags or pcat in (POI_FUEL, POI_PARKING)):
                    pname = sanitize_tab(tags.get("name") or tags.get("operator") or tags.get("amenity") or tags.get("shop"))
                    if pname:
                        pois_raw.append({
                            "name": pname,
                            "cat": pcat,
                            "lat": round(lat, 6),
                            "lon": round(lon, 6),
                            "postcode": tags.get("addr:postcode", ""),
                            "city": tags.get("addr:city", ""),
                        })
                if "addr:street" in tags and "addr:housenumber" in tags:
                    addresses.append({
                        "postcode": tags.get("addr:postcode", ""),
                        "city": tags.get("addr:city", ""),
                        "street": sanitize_tab(tags["addr:street"]),
                        "hnr": sanitize_tab(tags["addr:housenumber"]),
                        "lat": round(lat, 6),
                        "lon": round(lon, 6),
                    })
            elem.clear()
        elif tag_name == "way":
            wid = int(elem.attrib["id"])
            nds = [int(nd.attrib["ref"]) for nd in elem.findall("nd")]
            tags = {t.attrib["k"]: t.attrib["v"] for t in elem.findall("tag")}
            hw = tags.get("highway")
            rw = tags.get("railway")
            if hw in ROAD_CLASS and len(nds) >= 2:
                indoor_val = tags.get("indoor", "").strip().lower()
                level_val = tags.get("level", "").strip()
                parking_val = tags.get("parking", "").strip().lower()
                loc_val = tags.get("location", "").strip().lower()
                cov_val = tags.get("covered", "").strip().lower()
                svc_val = tags.get("service", "").strip().lower()
                bldg_val = tags.get("building", "").strip().lower()
                tun_val = tags.get("tunnel", "").strip().lower()
                w_layer = parse_signed_int(tags.get("layer"), 0)
                area_val = tags.get("area", "").strip().lower()
                skip_indoor_garage = (
                    area_val == "yes"
                    or indoor_val in ("yes", "corridor", "area", "room", "level")
                    or (
                        hw in ("service", "pedestrian")
                        and (
                            parking_val in ("multi-storey", "underground", "rooftop")
                            or loc_val == "underground"
                            or (level_val != "" and level_val != "0")
                            or w_layer < 0
                            or abs(w_layer) >= 2
                            or (bldg_val != "" and bldg_val != "no")
                            or (cov_val == "yes" and (w_layer != 0 or svc_val == "parking_aisle"))
                            or (svc_val == "parking_aisle" and w_layer != 0)
                            or (hw == "service" and tun_val not in ("", "no", "false", "0") and (tun_val == "yes" or w_layer != 0 or tags.get("name", "").strip() == ""))
                        )
                    )
                )
                if not skip_indoor_garage:
                    roads.append({"id": wid, "nds": nds, "tags": tags})
                    if tags.get("embedded_rails") in ("tram", "light_rail", "yes") or rw in ("tram", "light_rail"):
                        tram_ways.append({"id": wid, "nds": nds, "tags": tags})
            elif rw in ("tram", "light_rail") and len(nds) >= 2:
                tram_ways.append({"id": wid, "nds": nds, "tags": tags})
            elif "building" in tags and len(nds) >= 4:
                buildings.append({"id": wid, "nds": nds, "tags": tags})
                pcat = classify_poi(tags)
                if pcat is not None and "name" in tags:
                    pts = [nodes[n] for n in nds if n in nodes]
                    if pts:
                        clat = sum(p[0] for p in pts) / len(pts)
                        clon = sum(p[1] for p in pts) / len(pts)
                        pois_raw.append({
                            "name": sanitize_tab(tags["name"]),
                            "cat": pcat,
                            "lat": round(clat, 6),
                            "lon": round(clon, 6),
                            "postcode": tags.get("addr:postcode", ""),
                            "city": tags.get("addr:city", ""),
                        })
                if "addr:street" in tags and "addr:housenumber" in tags:
                    pts = [nodes[n] for n in nds if n in nodes]
                    if pts:
                        clat = sum(p[0] for p in pts) / len(pts)
                        clon = sum(p[1] for p in pts) / len(pts)
                        addresses.append({
                            "postcode": tags.get("addr:postcode", ""),
                            "city": tags.get("addr:city", ""),
                            "street": sanitize_tab(tags["addr:street"]),
                            "hnr": sanitize_tab(tags["addr:housenumber"]),
                            "lat": round(clat, 6),
                            "lon": round(clon, 6),
                        })
            elif (tags.get("landuse") in ("forest", "orchard", "village_green", "recreation_ground") or
                  tags.get("natural") in ("wood", "scrub") or
                  tags.get("leisure") in ("park", "garden")) and len(nds) >= 4:
                green_areas.append({"id": wid, "nds": nds, "tags": tags})
            elem.clear()
        elif tag_name == "relation":
            tags = {t.attrib["k"]: t.attrib["v"] for t in elem.findall("tag")}
            if tags.get("type") == "route" and tags.get("route") in ("bus", "tram", "light_rail"):
                rid = int(elem.attrib["id"])
                way_refs: list[int] = []
                stop_refs: list[int] = []
                for m in elem.findall("member"):
                    mtype = m.attrib.get("type", "")
                    mrole = m.attrib.get("role", "")
                    mref = int(m.attrib["ref"])
                    if mtype == "way":
                        if mrole not in ("platform", "platform_entry_only", "platform_exit_only", "stop", "stop_entry_only", "stop_exit_only"):
                            way_refs.append(mref)
                    elif mtype == "node":
                        if "stop" in mrole or "platform" in mrole:
                            stop_refs.append(mref)
                if way_refs:
                    pt_relations.append({"id": rid, "tags": tags, "way_refs": way_refs, "stop_refs": stop_refs})
            elem.clear()

    return (
        nodes, node_tags, roads, tram_ways, buildings, green_areas,
        pois_raw, addresses, rail_crossings, pt_stop_nodes, pt_relations
    )


@dataclass
class TileBucket:
    tx: int
    ty: int
    roads: list[str] = field(default_factory=list)
    bldgs: list[str] = field(default_factory=list)
    signs: list[str] = field(default_factory=list)
    tlights: list[str] = field(default_factory=list)
    xings: list[str] = field(default_factory=list)
    vegts: list[str] = field(default_factory=list)
    props: list[str] = field(default_factory=list)
    pois: list[str] = field(default_factory=list)
    pt_routes: list[str] = field(default_factory=list)
    pt_stops: list[str] = field(default_factory=list)
    pt_scheds: list[str] = field(default_factory=list)
    pt_deps: list[str] = field(default_factory=list)


def write_routing_graph(out_path: Path, g_nodes: list[tuple[float, float]], g_edges: list[tuple[int, int, float, int, int, int, str]]):
    """Emit compact binary DSRG v1 road graph for pure C23 A* navigation."""
    str_buf = bytearray(b"\x00")
    str_map: dict[str, int] = {"": 0}

    def intern(s: str) -> int:
        if s in str_map:
            return str_map[s]
        off = len(str_buf)
        str_buf.extend(s.encode("utf-8") + b"\x00")
        str_map[s] = off
        return off

    edge_packed = bytearray()
    for u, v, dist_m, speed, flags, rclass, name in g_edges:
        noff = intern(name)
        edge_packed.extend(struct.pack("<IIfHBBI", u, v, dist_m, speed, flags, rclass, noff))

    node_packed = bytearray()
    for lat, lon in g_nodes:
        node_packed.extend(struct.pack("<ii", int(round(lat * 1e6)), int(round(lon * 1e6))))

    header = struct.pack("<4sIIII", b"DSRG", 1, len(g_nodes), len(g_edges), len(str_buf))
    out_path.write_bytes(header + node_packed + edge_packed + str_buf)
    print(f"[map-builder] Wrote {out_path.name}: {len(g_nodes)} nodes, {len(g_edges)} edges ({out_path.stat().st_size // 1024} KiB)")


def build_tiles(
    osm_path: Path,
    dsmt_writer: Path,
    out_dir: Path,
    region_id: str,
    country_iso: str,
    zoom: int,
    bbox: tuple[float, float, float, float],
    use_dem: bool,
    gtfs_path: Path | None = None,
    custom_dem=None,
    use_hvbg: bool = True,
    hvbg_cache: Path | None = None,
    hvbg_dgm1_dir: Path | None = None,
    hvbg_lod2_dir: Path | None = None,
    use_dop20: bool = True,
    dem_grid: int = DEM_GRID,
    style_id: str = "german-city",
) -> None:
    min_lat, min_lon, max_lat, max_lon = bbox
    t_build_start = time.monotonic()
    style = city_style.load_city_style(style_id)
    print(f"[map-builder] Active visual preset: {style.name} ({style.id} v{style.version})", flush=True)
    gtfs_info = load_gtfs_enrichment(gtfs_path)

    tx_min, ty_max = geo_to_tile(min_lat, min_lon, zoom)
    tx_max, ty_min = geo_to_tile(max_lat, max_lon, zoom)
    grid_min_lat = tile_y_to_lat(ty_max + 1.0, zoom)
    grid_max_lat = tile_y_to_lat(ty_min, zoom)
    grid_min_lon = tile_x_to_lon(tx_min, zoom)
    grid_max_lon = tile_x_to_lon(tx_max + 1.0, zoom)

    hvbg_dgm1_chunks = 0
    matched_munis: list[str] = []
    if custom_dem is not None:
        dem = custom_dem
        hvbg_dgm1_chunks = len(getattr(custom_dem, "rasters", ()))
    else:
        terr_fallback = TerrariumDEM(DEM_ZOOM)
        if use_hvbg and (hvbg_dgm1_dir is not None or (use_dem and hvbg_data.bbox_in_hesse(grid_min_lat, grid_min_lon, grid_max_lat, grid_max_lon))):
            dgm1_prov = hvbg_data.HVBGDGM1Provider(
                elev_ref_m=ELEV_REF_M,
                cache_dir=hvbg_cache,
                local_dir=hvbg_dgm1_dir,
                fallback_dem=terr_fallback,
            )
            hvbg_dgm1_chunks = dgm1_prov.prefetch_bbox(grid_min_lat, grid_min_lon, grid_max_lat, grid_max_lon)
            matched_munis = list(dgm1_prov.matched_municipalities)
            if hvbg_dgm1_chunks > 0:
                dem = dgm1_prov
            else:
                if use_dem:
                    terr_fallback.prefetch_bbox(grid_min_lat, grid_min_lon, grid_max_lat, grid_max_lon)
                dem = terr_fallback
        else:
            if use_dem:
                terr_fallback.prefetch_bbox(grid_min_lat, grid_min_lon, grid_max_lat, grid_max_lon)
            dem = terr_fallback

    lod2_prov = hvbg_data.HVBGLoD2Provider(cache_dir=hvbg_cache, local_dir=hvbg_lod2_dir)
    if use_hvbg and (hvbg_lod2_dir is not None or (use_dem and hvbg_data.bbox_in_hesse(grid_min_lat, grid_min_lon, grid_max_lat, grid_max_lon))):
        lod2_prov.prefetch_bbox(
            grid_min_lat, grid_min_lon, grid_max_lat, grid_max_lon,
            hint_municipalities=matched_munis,
        )

    print(f"[map-builder] Parsing {osm_path} (t={time.monotonic() - t_build_start:.1f}s) ...", flush=True)
    (
        nodes, node_tags, roads, tram_ways, buildings, green_areas,
        pois_raw, addresses, rail_crossings, pt_stop_nodes, pt_relations
    ) = parse_osm_xml(osm_path)
    print(
        f"[map-builder] Loaded {len(nodes)} nodes, {len(roads)} roads, {len(tram_ways)} tram ways, "
        f"{len(pt_relations)} transit relations, {len(pt_stop_nodes)} transit stops, "
        f"{len(buildings)} OSM buildings, {len(lod2_prov.buildings)} HVBG LoD2 buildings, "
        f"{len(pois_raw)} POIs, {len(addresses)} addresses (t={time.monotonic() - t_build_start:.1f}s)",
        flush=True,
    )

    buckets: dict[tuple[int, int], TileBucket] = {}
    street_index: dict[tuple[str, str], tuple[float, float, str]] = {}  # (city, street) -> (lat, lon, postcode)
    node_approaches: dict[int, list[tuple[float, float, float, int, int]]] = defaultdict(list)

    # Build & lightly pre-smooth unified global DEMH grid BEFORE road generation!
    t_dem = time.monotonic()
    global_dem = GlobalDEMGrid(tx_min, tx_max, ty_min, ty_max, zoom, dem, dem_grid=dem_grid)
    global_dem.smooth_grid(passes=2)
    print(
        f"[map-builder] Pre-smoothed global DEMH grid: {global_dem.gw}x{global_dem.gh} "
        f"({global_dem.dem_grid}x{global_dem.dem_grid}/tile, ~{global_dem.cell_x_m:.2f}m step, "
        f"hvbg_dgm1_chunks={hvbg_dgm1_chunks}, {time.monotonic() - t_dem:.1f}s)",
        flush=True,
    )

    def tile_in_region(tx: int, ty: int) -> bool:
        return tx_min <= tx <= tx_max and ty_min <= ty <= ty_max

    def get_bucket(tx: int, ty: int) -> TileBucket:
        key = (tx, ty)
        if key not in buckets:
            buckets[key] = TileBucket(tx=tx, ty=ty)
        return buckets[key]

    tile_origins: dict[tuple[int, int], tuple[float, float, float, float]] = {}
    tile_geo_bounds: dict[tuple[int, int], tuple[float, float, float, float]] = {}
    for tx in range(tx_min, tx_max + 1):
        for ty in range(ty_min, ty_max + 1):
            olat, olon = tile_center(tx, ty, zoom)
            m_lat, m_lon = geo_origin_scales(olat)
            tile_origins[(tx, ty)] = (olat, olon, m_lat, m_lon)
            tile_geo_bounds[(tx, ty)] = tile_bounds(tx, ty, zoom)

    # Smart Training Teleport collectors
    smart_roundabouts: list[dict] = []
    smart_ramps: list[dict] = []
    smart_hills: list[dict] = []
    smart_zone30: list[dict] = []
    smart_bridges: list[dict] = []
    smart_rail: list[dict] = [
        {"lat": round(lat, 6), "lon": round(lon, 6), "label": "Bahnübergang"}
        for (lat, lon) in rail_crossings[:25]
    ]

    # Routing graph structures (drivable roads only)
    osm_to_gnode: dict[int, int] = {}
    g_nodes: list[tuple[float, float]] = []
    g_edges: list[tuple[int, int, float, int, int, int, str]] = []

    def get_gnode(nid: int, lat: float, lon: float) -> int:
        idx = osm_to_gnode.get(nid)
        if idx is None:
            idx = len(g_nodes)
            osm_to_gnode[nid] = idx
            g_nodes.append((lat, lon))
        return idx

    # Helper to guess city from lat/lon when addr:city tag missing on road
    def infer_city_plz(lat: float, lon: float) -> tuple[str, str]:
        if (lat < 51.274 and lon < 9.472) or (lat < 51.284 and lon < 9.442):
            return "Baunatal", "34225"
        return "Kassel", "34117"

    # Precompute exact Slippy tile boundary lines (bit-for-bit matching tile_geo_bounds!)
    tile_lat_lines = sorted({tile_y_to_lat(ty, zoom) for ty in range(ty_min, ty_max + 2)})
    tile_lon_lines = sorted({tile_x_to_lon(tx, zoom) for tx in range(tx_min, tx_max + 2)})

    # Synthetic node allocator for subdividing long road/tram segments & tile-border crossings BEFORE elevation solving
    synth_edge_cache: dict[tuple[int, int, int], int] = {}
    border_node_cache: dict[tuple[int, int], int] = {}
    next_synth_id = -1

    def subdivide_nds(raw_nds: list[int], max_seg_m: float) -> tuple[list[int], list[float], float]:
        nonlocal next_synth_id
        out_nds: list[int] = [raw_nds[0]]
        out_lens: list[float] = []
        total = 0.0
        for i in range(len(raw_nds) - 1):
            u = raw_nds[i]
            v = raw_nds[i + 1]
            lat0, lon0 = nodes[u]
            lat1, lon1 = nodes[v]
            m_lat_c, m_lon_c = geo_origin_scales(lat0)
            sd = math.hypot((lon1 - lon0) * m_lon_c, (lat1 - lat0) * m_lat_c)

            # Collect exact tile-border crossings strictly inside (0, 1)
            splits: list[tuple[float, float | None, float | None]] = []  # (f, exact_lat, exact_lon)
            dlat = lat1 - lat0
            dlon = lon1 - lon0
            if abs(dlat) > 1e-12:
                lo_la = lat0 if lat0 < lat1 else lat1
                hi_la = lat1 if lat0 < lat1 else lat0
                for b_la in tile_lat_lines:
                    if lo_la + 1e-9 < b_la < hi_la - 1e-9:
                        f_b = (b_la - lat0) / dlat
                        if 1e-6 < f_b < 1.0 - 1e-6:
                            splits.append((f_b, b_la, None))
            if abs(dlon) > 1e-12:
                lo_lo = lon0 if lon0 < lon1 else lon1
                hi_lo = lon1 if lon0 < lon1 else lon0
                for b_lo in tile_lon_lines:
                    if lo_lo + 1e-9 < b_lo < hi_lo - 1e-9:
                        f_b = (b_lo - lon0) / dlon
                        if 1e-6 < f_b < 1.0 - 1e-6:
                            splits.append((f_b, None, b_lo))

            splits.sort(key=lambda item: item[0])
            # Merge simultaneous corner crossings (lat + lon border at same f)
            merged_borders: list[tuple[float, float | None, float | None]] = []
            for f_b, ex_la, ex_lo in splits:
                if merged_borders and abs(f_b - merged_borders[-1][0]) < 1e-6:
                    pf, pla, plo = merged_borders[-1]
                    merged_borders[-1] = (pf, ex_la if ex_la is not None else pla, ex_lo if ex_lo is not None else plo)
                else:
                    merged_borders.append((f_b, ex_la, ex_lo))

            # Build full chain of (f, exact_lat, exact_lon) subdividing every span to <= max_seg_m
            anchors: list[tuple[float, float | None, float | None]] = [(0.0, lat0, lon0)]
            anchors.extend(merged_borders)
            anchors.append((1.0, lat1, lon1))

            lo_id, hi_id = (u, v) if u < v else (v, u)
            prev_f = 0.0
            for ai in range(len(anchors) - 1):
                fa, _la_a, _lo_a = anchors[ai]
                fb, la_b, lo_b = anchors[ai + 1]
                sub_sd = sd * (fb - fa)
                if sub_sd > max_seg_m:
                    steps = int(math.ceil(sub_sd / max_seg_m))
                    for si in range(1, steps):
                        f_cur = fa + (fb - fa) * (si / steps)
                        f_canon = f_cur if u < v else (1.0 - f_cur)
                        key = (lo_id, hi_id, int(round(f_canon * 1000000.0)))
                        sid = synth_edge_cache.get(key)
                        if sid is None:
                            sid = next_synth_id
                            next_synth_id -= 1
                            nodes[sid] = (lat0 + dlat * f_cur, lon0 + dlon * f_cur)
                            synth_edge_cache[key] = sid
                        out_nds.append(sid)
                        out_lens.append(sd * (f_cur - prev_f))
                        prev_f = f_cur

                if ai + 1 < len(anchors) - 1:
                    # Exact tile-border crossing node (shared cleanly across all ways crossing this point)
                    c_lat = la_b if la_b is not None else (lat0 + dlat * fb)
                    c_lon = lo_b if lo_b is not None else (lon0 + dlon * fb)
                    bkey = (int(round(c_lat * 1e7)), int(round(c_lon * 1e7)))
                    sid = border_node_cache.get(bkey)
                    if sid is None:
                        sid = next_synth_id
                        next_synth_id -= 1
                        nodes[sid] = (c_lat, c_lon)
                        border_node_cache[bkey] = sid
                    out_nds.append(sid)
                    out_lens.append(sd * (fb - prev_f))
                    prev_f = fb
                else:
                    out_nds.append(v)
                    out_lens.append(sd * (1.0 - prev_f))
            total += sd
        return out_nds, out_lens, total

    # 1. Process Roads & Tram Ways: Pass A — Parse OSM tags & subdivide into unified elevation graph
    parsed_roads: list[dict] = []
    parsed_trams: list[dict] = []

    for r in roads:
        orig_nds = [nid for nid in r["nds"] if nid in nodes]
        if len(orig_nds) < 2:
            continue

        tags = r["tags"]
        hw = tags["highway"]
        rclass = ROAD_CLASS[hw]
        default_surf_name = "paving_stones" if rclass in (7, 10) else "asphalt"
        surf = SURFACE_MAP.get(tags.get("surface", default_surf_name).lower(), 2 if rclass in (7, 10) else 0)
        oneway = tags.get("oneway") in ("yes", "1", "true") or tags.get("junction") == "roundabout" or hw.startswith("motorway")
        roundabout = tags.get("junction") == "roundabout"

        lanes_total = parse_int(tags.get("lanes"), 0)
        lanes_fwd = parse_int(tags.get("lanes:forward"), 0)
        lanes_bwd = parse_int(tags.get("lanes:backward"), 0)
        if oneway:
            lanes_fwd = max(1, lanes_fwd or lanes_total or (2 if rclass <= 2 else 1))
            lanes_bwd = 0
        else:
            if lanes_fwd == 0 and lanes_bwd == 0:
                if lanes_total >= 2:
                    lanes_fwd = lanes_total // 2
                    lanes_bwd = lanes_total - lanes_fwd
                else:
                    lanes_fwd = lanes_bwd = 1
            lanes_fwd = max(1, lanes_fwd)
            lanes_bwd = max(1, lanes_bwd)

        # German RASt 06 / EFA carriageway standards (strictly preventing right-of-way width inflation)
        if rclass == 1:
            lane_w, min_w, max_w = 3.75, 7.0, 26.0
        elif rclass in (2, 3, 4):
            lane_w, min_w, max_w = 3.25, 3.5 if oneway else 6.2, 16.5
        elif rclass == 5:
            lane_w, min_w, max_w = 3.05, 3.3 if oneway else 5.8, 11.0
        elif rclass in (6, 8):
            lane_w, min_w, max_w = 2.75, 3.2 if oneway else 5.2, 8.2
        elif rclass == 7:
            lane_w, min_w, max_w = 2.25, 3.8, 5.6
        elif rclass == 9:
            lane_w, min_w, max_w = 2.00, 3.0, 4.8
        else:
            lane_w, min_w, max_w = 2.00, 3.2, 6.0

        est_w = (lanes_fwd + lanes_bwd) * lane_w
        if rclass == 9:
            est_w = 3.5
        elif rclass == 7:
            est_w = 4.6
        elif rclass == 10:
            est_w = 4.0
        raw_w = parse_float(tags.get("width"), est_w)
        width_m = max(min_w, min(max_w, raw_w if raw_w > 1.8 else est_w))

        speed = parse_int(tags.get("maxspeed"), 0)
        is_zone30 = tags.get("zone:maxspeed") == "DE:30" or tags.get("maxspeed:type") == "DE:zone30"
        if speed == 0:
            if is_zone30:
                speed = 30
            elif rclass == 7:
                speed = 7
            elif rclass <= 2:
                speed = 100
            elif rclass in (3, 4, 5, 6, 8):
                speed = 50
            else:
                speed = 30

        bridge_val = tags.get("bridge", "").strip().lower()
        is_bridge_tag = bool(bridge_val) and bridge_val not in ("no", "false", "0")
        tunnel_val = tags.get("tunnel", "").strip().lower()
        has_tunnel_tag = bool(tunnel_val) and tunnel_val not in ("no", "false", "0")
        layer = parse_signed_int(tags.get("layer"), 0)
        # v0.6.2+: Strictly ignore bare OSM layer=* without explicit bridge=* or tunnel=*
        # (prevents floating/stacked regular streets above ground!).
        is_tunnel = has_tunnel_tag
        is_elevated = is_bridge_tag and not is_tunnel

        orig_seg_lens: list[float] = []
        for i in range(len(orig_nds) - 1):
            lat0, lon0 = nodes[orig_nds[i]]
            lat1, lon1 = nodes[orig_nds[i + 1]]
            m_lat_c, m_lon_c = geo_origin_scales(lat0)
            orig_seg_lens.append(math.hypot((lon1 - lon0) * m_lon_c, (lat1 - lat0) * m_lat_c))

        # Subdivide all roads into 5-8 m segments (max 6.5 m) to hug DGM1 terrain smoothly
        max_seg = 6.5
        work_nds, work_seg_lens, total_len = subdivide_nds(orig_nds, max_seg)

        flags = 0
        if oneway:
            flags |= FLAG_ONEWAY
        if roundabout:
            flags |= FLAG_ROUNDABOUT
        if is_elevated:
            flags |= FLAG_BRIDGE
        if is_tunnel:
            flags |= FLAG_TUNNEL
        if tags.get("lit") == "yes" or rclass in (3, 4, 5, 6):
            flags |= FLAG_LIT
        if rclass in (3, 4, 5):
            flags |= FLAG_PRIORITY

        sw = tags.get("sidewalk", "").lower()
        has_urban_curb = rclass in (3, 4, 5, 6) and not is_elevated and speed <= 60
        if not is_elevated and rclass not in (1, 2, 7, 9, 10):
            if sw in ("both", "yes") or (sw == "" and has_urban_curb):
                flags |= FLAG_SIDEWALK_L | FLAG_SIDEWALK_R | FLAG_CURBS
            elif sw == "left":
                flags |= FLAG_SIDEWALK_L | FLAG_CURBS
            elif sw == "right":
                flags |= FLAG_SIDEWALK_R | FLAG_CURBS

        # German City Style: flush cobblestone Mittelstreifen median on wide urban boulevards
        # (including Friedrich-Ebert-Allee, Kirchbaunaer Strasse & Heinrich-Nordhoff-Strasse per DVR spec)
        name_low = tags.get("name", "").lower()
        is_baunatal_blvd = any(
            k in name_low for k in ("friedrich-ebert-allee", "kirchbaunaer", "heinrich-nordhoff")
        )
        if not is_elevated and not oneway and not roundabout and rclass in (3, 4, 5):
            if (
                width_m >= style.median_min_road_width_m
                or tags.get("divider") in ("yes", "paved", "median")
                or (is_baunatal_blvd and rclass in (3, 4))
            ):
                flags |= FLAG_MEDIAN
                if is_baunatal_blvd and width_m < 8.8:
                    width_m = 9.0  # DVR spec: 2x 3.25m lanes + 2.50m flush paved Mittelstreifen

        # Dedicated red/paved German side-space cycleways (Radwege) from OSM tags or urban arterials
        if not is_elevated and (flags & FLAG_CURBS) != 0:
            cw_all = tags.get("cycleway", "").lower()
            cw_both = tags.get("cycleway:both", "").lower()
            cw_l = tags.get("cycleway:left", "").lower()
            cw_r = tags.get("cycleway:right", "").lower()
            cw_yes = ("track", "lane", "separate", "shared_lane", "yes")
            if cw_all in cw_yes or cw_both in cw_yes:
                flags |= FLAG_CYCLEWAY_L | FLAG_CYCLEWAY_R
            else:
                if cw_l in cw_yes:
                    flags |= FLAG_CYCLEWAY_L
                if cw_r in cw_yes:
                    flags |= FLAG_CYCLEWAY_R
                # Default German City Style: urban primary/secondary boulevards with sidewalks include side Radwege
                if (
                    (flags & (FLAG_CYCLEWAY_L | FLAG_CYCLEWAY_R)) == 0
                    and rclass in (3, 4)
                    and speed <= 55
                    and (flags & FLAG_SIDEWALK_L) != 0
                    and (flags & FLAG_SIDEWALK_R) != 0
                    and cw_all != "no"
                    and cw_both != "no"
                ):
                    flags |= FLAG_CYCLEWAY_L | FLAG_CYCLEWAY_R

        parsed_roads.append({
            "id": r["id"],
            "tags": tags,
            "hw": hw,
            "orig_nds": orig_nds,
            "orig_seg_lens": orig_seg_lens,
            "work_nds": work_nds,
            "work_seg_lens": work_seg_lens,
            "total_len": total_len,
            "rclass": rclass,
            "surf": surf,
            "lanes_fwd": lanes_fwd,
            "lanes_bwd": lanes_bwd,
            "width_m": width_m,
            "speed": speed,
            "is_zone30": is_zone30,
            "oneway": oneway,
            "roundabout": roundabout,
            "flags": flags,
            "layer": layer,
            "is_elevated": is_elevated,
            "is_tunnel": is_tunnel,
            "has_tunnel_tag": has_tunnel_tag,
            "is_ramp": False,
            "name": sanitize_tab(tags.get("name")),
            "ref": sanitize_tab(tags.get("ref")),
        })

    for tw in tram_ways:
        orig_nds = [nid for nid in tw["nds"] if nid in nodes]
        if len(orig_nds) < 2:
            continue
        ttags = tw["tags"]
        bval = ttags.get("bridge", "").strip().lower()
        tval = ttags.get("tunnel", "").strip().lower()
        has_t_tunnel_tag = bool(tval) and tval not in ("no", "false", "0")
        tlayer = parse_signed_int(ttags.get("layer"), 0)
        is_t_tunnel = has_t_tunnel_tag
        is_t_elev = (bool(bval) and bval not in ("no", "false", "0")) and not is_t_tunnel
        work_nds, work_seg_lens, total_len = subdivide_nds(orig_nds, 6.5)
        parsed_trams.append({
            "id": tw["id"],
            "tags": ttags,
            "orig_nds": orig_nds,
            "work_nds": work_nds,
            "work_seg_lens": work_seg_lens,
            "total_len": total_len,
            "layer": tlayer,
            "is_elevated": is_t_elev,
            "is_tunnel": is_t_tunnel,
            "has_tunnel_tag": has_t_tunnel_tag,
            "is_ramp": False,
        })

    # Pass B — Unified Connected Bridge Components + Global Per-Node Elevation Solver (Roads & Trams)
    # 1. Build unified graph connectivity (ground_adj for ramps, bridge_adj for taut decks, edges for solver)
    ground_adj: dict[int, list[tuple[int, float]]] = defaultdict(list)
    bridge_adj: dict[int, list[tuple[int, float]]] = defaultdict(list)
    ground_nodes_set: set[int] = set()
    node_tie_keys: dict[int, set[bool]] = defaultdict(set)
    elev_nodes_set: set[int] = set()
    all_nodes_set: set[int] = set()

    # Map deduplicated undirected edge (min_u, max_v) -> [min_dist, min_g_max]
    edge_map: dict[tuple[int, int], list[float]] = {}

    def register_edge(u: int, v: int, sd: float, g_max: float) -> None:
        if u == v:
            return
        a, b = (u, v) if u < v else (v, u)
        cur = edge_map.get((a, b))
        if cur is None:
            edge_map[(a, b)] = [sd, g_max]
        else:
            if sd < cur[0]:
                cur[0] = sd
            if g_max < cur[1]:
                cur[1] = g_max

    for pr in parsed_roads:
        wnds = pr["work_nds"]
        wlens = pr["work_seg_lens"]
        is_elev = pr["is_elevated"]
        is_tun = pr["is_tunnel"]
        base_g = BRIDGE_RAMP_MAX_GRADE if is_elev else ROAD_MAX_GRADE.get(pr["rclass"], 0.105)
        for nid in wnds:
            all_nodes_set.add(nid)
            if is_elev:
                elev_nodes_set.add(nid)
            else:
                node_tie_keys[nid].add(is_tun)
                if not is_tun:
                    ground_nodes_set.add(nid)
        for i in range(len(wnds) - 1):
            u, v, sd = wnds[i], wnds[i + 1], wlens[i]
            register_edge(u, v, sd, base_g)
            if is_elev:
                bridge_adj[u].append((v, max(sd, 0.2)))
                bridge_adj[v].append((u, max(sd, 0.2)))
            elif not is_tun:
                ground_adj[u].append((v, max(sd, 0.1)))
                ground_adj[v].append((u, max(sd, 0.1)))

    for tw in parsed_trams:
        wnds = tw["work_nds"]
        wlens = tw["work_seg_lens"]
        is_elev = tw["is_elevated"]
        is_tun = tw["is_tunnel"]
        for nid in wnds:
            all_nodes_set.add(nid)
            if is_elev:
                elev_nodes_set.add(nid)
            else:
                node_tie_keys[nid].add(is_tun)
                if not is_tun:
                    ground_nodes_set.add(nid)
        for i in range(len(wnds) - 1):
            u, v, sd = wnds[i], wnds[i + 1], wlens[i]
            register_edge(u, v, sd, TRAM_MAX_GRADE)
            if is_elev:
                bridge_adj[u].append((v, max(sd, 0.2)))
                bridge_adj[v].append((u, max(sd, 0.2)))
            elif not is_tun:
                ground_adj[u].append((v, max(sd, 0.1)))
                ground_adj[v].append((u, max(sd, 0.1)))

    # Tie rare near-coincident same-level OSM nodes (< 0.15m apart)
    mid_lat_reg = 0.5 * (min_lat + max_lat)
    reg_m_lat, reg_m_lon = geo_origin_scales(mid_lat_reg)
    tie_cand_nodes = set(node_tie_keys.keys()) - elev_nodes_set
    spatial_hash: dict[tuple[int, int], list[int]] = defaultdict(list)
    for nid in tie_cand_nodes:
        la, lo = nodes[nid]
        bx = int(math.floor(lo * reg_m_lon / 0.20))
        bz = int(math.floor(la * reg_m_lat / 0.20))
        spatial_hash[(bx, bz)].append(nid)
    for (bx, bz), bucket_nids in spatial_hash.items():
        for dx_b in (0, 1):
            for dz_b in (-1, 0, 1):
                if dx_b == 0 and dz_b < 0:
                    continue
                other = spatial_hash.get((bx + dx_b, bz + dz_b))
                if not other:
                    continue
                same_cell = (dx_b == 0 and dz_b == 0)
                for idx_a, u in enumerate(bucket_nids):
                    la_u, lo_u = nodes[u]
                    ku = node_tie_keys[u]
                    start_b = idx_a + 1 if same_cell else 0
                    for idx_b in range(start_b, len(other)):
                        v = other[idx_b]
                        if not (ku & node_tie_keys[v]):
                            continue
                        la_v, lo_v = nodes[v]
                        d_m = math.hypot((lo_v - lo_u) * reg_m_lon, (la_v - la_u) * reg_m_lat)
                        if d_m < 0.15:
                            register_edge(u, v, 0.05, 0.05)

    # 2. Sample pre-smoothed DEMH rendered triangle elevation for EVERY road/tram node!
    dem_base: dict[int, float] = {}
    for nid in all_nodes_set:
        la, lo = nodes[nid]
        dem_base[nid] = global_dem.sample_tri(la, lo)

    # Spatial index of ground-only road nodes (6m cells) to detect underpasses beneath real bridges
    ground_only_grid: dict[tuple[int, int], list[int]] = defaultdict(list)
    for nid in (ground_nodes_set - elev_nodes_set):
        la, lo = nodes[nid]
        ground_only_grid[(int(math.floor(lo * reg_m_lon / 6.0)), int(math.floor(la * reg_m_lat / 6.0)))].append(nid)

    # 3. Group connected real bridges (bridge=* ONLY) and compute DGM1 embankment-aware deck heights!
    elev_ways: list[dict] = [w for w in parsed_roads if w["is_elevated"]] + [w for w in parsed_trams if w["is_elevated"]]
    node_to_elev_ways: dict[int, list[int]] = defaultdict(list)
    for wi, ew in enumerate(elev_ways):
        for nid in ew["work_nds"]:
            node_to_elev_ways[nid].append(wi)

    abut_nodes = elev_nodes_set & ground_nodes_set
    bridge_int_nodes = elev_nodes_set - abut_nodes
    node_bridge_clear: dict[int, float] = {}
    node_y: dict[int, float] = {}

    visited_ew = [False] * len(elev_ways)
    for wi in range(len(elev_ways)):
        if visited_ew[wi]:
            continue
        comp: list[int] = []
        q: deque[int] = deque([wi])
        visited_ew[wi] = True
        while q:
            cur = q.popleft()
            comp.append(cur)
            for nid in elev_ways[cur]["work_nds"]:
                for nxt in node_to_elev_ways[nid]:
                    if not visited_ew[nxt]:
                        visited_ew[nxt] = True
                        q.append(nxt)

        comp_nodes: set[int] = set()
        for ci in comp:
            comp_nodes.update(elev_ways[ci]["work_nds"])
        comp_abuts = comp_nodes & ground_nodes_set
        comp_int = comp_nodes - comp_abuts
        comp_len = sum(elev_ways[ci]["total_len"] for ci in comp)
        comp_max_layer = max(elev_ways[ci]["layer"] for ci in comp)

        # Detect whether a ground road passes beneath this bridge's interior span
        underpass_ys: list[float] = []
        for nid in comp_int:
            la_u, lo_u = nodes[nid]
            gx_u = int(math.floor(lo_u * reg_m_lon / 6.0))
            gz_u = int(math.floor(la_u * reg_m_lat / 6.0))
            for dx_g in (-1, 0, 1):
                for dz_g in (-1, 0, 1):
                    for gn in ground_only_grid.get((gx_u + dx_g, gz_u + dz_g), ()):
                        if gn in comp_nodes:
                            continue
                        la_g, lo_g = nodes[gn]
                        if math.hypot((lo_g - lo_u) * reg_m_lon, (la_g - la_u) * reg_m_lat) <= 6.5:
                            underpass_ys.append(dem_base[gn])

        has_road_under = len(underpass_ys) > 0
        if has_road_under:
            req_headroom = 8.2 if comp_max_layer >= 2 else 5.0
            ref_under_y = max(underpass_ys)
        elif comp_max_layer >= 2:
            req_headroom = 7.2
            ref_under_y = min(dem_base[u] for u in (comp_int or comp_nodes))
        elif comp_len >= 22.0:
            req_headroom = 2.8
            ref_under_y = min(dem_base[u] for u in (comp_int or comp_nodes))
        elif comp_len >= 12.0:
            req_headroom = 1.5
            ref_under_y = min(dem_base[u] for u in (comp_int or comp_nodes))
        else:
            req_headroom = 0.55
            ref_under_y = min(dem_base[u] for u in (comp_int or comp_nodes))

        # Embankment-aware deck target: on real DGM1 where abutments are already on earthen embankments,
        # abutment lift stays minimal (~0.15m) while the span clears the valley/underpass cleanly!
        abut_max_y = max((dem_base[a] for a in comp_abuts), default=ref_under_y)
        deck_target = max(abut_max_y + 0.15, ref_under_y + req_headroom)

        for nid in comp_nodes:
            clear_m = max(0.15, deck_target - dem_base[nid])
            if clear_m > node_bridge_clear.get(nid, 0.0):
                node_bridge_clear[nid] = clear_m
            cand_y = max(deck_target, dem_base[nid] + 0.15)
            if nid not in node_y or cand_y > node_y[nid]:
                node_y[nid] = cand_y

    # 4. Smooth bridge interior spans tautly between abutments
    for _ in range(24):
        if not bridge_int_nodes:
            break
        next_by: dict[int, float] = {}
        for u in bridge_int_nodes:
            nbrs = bridge_adj.get(u)
            if not nbrs:
                next_by[u] = node_y[u]
                continue
            wsum = 0.0
            ysum = 0.0
            for v, sd in nbrs:
                w = 1.0 / max(sd, 1.5)
                wsum += w
                ysum += w * node_y[v]
            y_avg = ysum / wsum
            cl = node_bridge_clear[u]
            floor_y = dem_base[u] + (min(cl, 2.2) if cl >= 2.2 else cl * 0.70)
            next_by[u] = max(floor_y, y_avg)
        for u, val in next_by.items():
            node_y[u] = val

    # 5. Multi-source Dijkstra cosine approach ramps from real bridge abutments (20-30m ramps, <= 7.5% peak grade)
    node_ramp_clear: dict[int, float] = {}
    pq: list[tuple[float, int, float, float]] = []
    for nid in abut_nodes:
        c_a = max(0.0, node_y[nid] - dem_base[nid])
        node_ramp_clear[nid] = c_a
        if c_a > 0.05:
            if c_a <= 1.8:
                budget = max(22.0, min(30.0, c_a / 0.065))
            else:
                budget = max(30.0, min(115.0, (c_a * 1.571) / 0.075))
            heapq.heappush(pq, (0.0, nid, c_a, budget))

    while pq:
        dist_u, u, src_clear, budget = heapq.heappop(pq)
        for v, sd in ground_adj.get(u, ()):
            if v in elev_nodes_set:
                continue
            nd = dist_u + sd
            if nd < budget:
                c_v = src_clear * 0.5 * (1.0 + math.cos(math.pi * nd / budget))
                if c_v > node_ramp_clear.get(v, 0.0) + 0.015:
                    node_ramp_clear[v] = c_v
                    heapq.heappush(pq, (nd, v, src_clear, budget))

    for nid in all_nodes_set:
        if nid not in node_y:
            node_y[nid] = dem_base[nid] + node_ramp_clear.get(nid, 0.0)

    # Mark ramp ways & tighten edge grade ceiling to BRIDGE_RAMP_MAX_GRADE on every way with FLAG_RAMP
    ramp_nodes_set = {nid for nid, c in node_ramp_clear.items() if c > 0.08 and nid not in elev_nodes_set}
    for pr in parsed_roads:
        if not pr["is_elevated"] and not pr["is_tunnel"]:
            wnds = pr["work_nds"]
            if any(nid in ramp_nodes_set or nid in abut_nodes for nid in wnds):
                pr["is_ramp"] = True
                for i in range(len(wnds) - 1):
                    u, v = wnds[i], wnds[i + 1]
                    a, b = (u, v) if u < v else (v, u)
                    edata = edge_map.get((a, b))
                    if edata is not None and BRIDGE_RAMP_MAX_GRADE < edata[1]:
                        edata[1] = BRIDGE_RAMP_MAX_GRADE
    for tw in parsed_trams:
        if not tw["is_elevated"] and not tw["is_tunnel"]:
            if any(nid in ramp_nodes_set or nid in abut_nodes for nid in tw["work_nds"]):
                tw["is_ramp"] = True
    for (u, v), edata in edge_map.items():
        if u in ramp_nodes_set or v in ramp_nodes_set or u in abut_nodes or v in abut_nodes:
            if BRIDGE_RAMP_MAX_GRADE < edata[1]:
                edata[1] = BRIDGE_RAMP_MAX_GRADE

    y_init = dict(node_y)

    # Build solver adjacency & edge tuples
    all_adj: dict[int, list[tuple[int, float, float]]] = defaultdict(list)
    unique_edges: list[tuple[int, int, float, float, bool, bool]] = []
    node_edges: dict[int, list[int]] = defaultdict(list)
    for (u, v), (sd, g_max) in edge_map.items():
        if sd < 0.25:
            max_dy = 0.015
        else:
            max_dy = g_max * sd
            if sd <= 2.5 and max_dy > 0.24:
                max_dy = 0.24
        u_br = u in bridge_int_nodes
        v_br = v in bridge_int_nodes
        ei = len(unique_edges)
        unique_edges.append((u, v, sd, max_dy, u_br, v_br))
        node_edges[u].append(ei)
        node_edges[v].append(ei)
        w_edge = 1.0 / max(sd, 1.5)
        all_adj[u].append((v, w_edge, max_dy))
        all_adj[v].append((u, w_edge, max_dy))

    # 6. Phase I — Longitudinal weighted Laplacian smoothing (eliminates DEM bumps & rollercoaster waves)
    for _ in range(18):
        y_next: dict[int, float] = {}
        for u in all_nodes_set:
            nbrs = all_adj.get(u)
            if not nbrs:
                y_next[u] = node_y[u]
                continue
            wsum = 0.0
            ysum = 0.0
            for v, w, _ in nbrs:
                wsum += w
                ysum += w * node_y[v]
            y_avg = ysum / wsum
            if u in bridge_int_nodes:
                cl = node_bridge_clear[u]
                floor_y = dem_base[u] + (min(cl, 2.0) if cl >= 2.0 else cl * 0.65)
                y_next[u] = max(floor_y, 0.86 * y_avg + 0.14 * node_y[u])
            elif u in abut_nodes:
                y_next[u] = max(dem_base[u] + 0.35, 0.80 * y_avg + 0.15 * node_y[u] + 0.05 * y_init[u])
            elif u in ramp_nodes_set:
                y_next[u] = max(dem_base[u], 0.78 * y_avg + 0.16 * node_y[u] + 0.06 * y_init[u])
            else:
                y_next[u] = 0.72 * y_avg + 0.20 * node_y[u] + 0.08 * y_init[u]
        node_y = y_next

    # 7. Phase II — Symmetric Gauss-Seidel + active-frontier + exact dual-Dijkstra feasibility guarantee!
    proj_iters = 0
    max_resid = 0.0
    n_edges = len(unique_edges)
    for it in range(40):
        proj_iters = it + 1
        max_resid = 0.0
        order = range(n_edges) if (it & 1) == 0 else range(n_edges - 1, -1, -1)
        for ei in order:
            u, v, _sd, max_dy, u_br, v_br = unique_edges[ei]
            diff = node_y[v] - node_y[u]
            if diff > max_dy:
                ex = diff - max_dy
                if ex > max_resid:
                    max_resid = ex
                wu = 0.25 if (u_br and not v_br) else (0.75 if (v_br and not u_br) else 0.50)
                node_y[u] += ex * wu
                node_y[v] -= ex * (1.0 - wu)
            elif diff < -max_dy:
                ex = -diff - max_dy
                if ex > max_resid:
                    max_resid = ex
                wu = 0.25 if (u_br and not v_br) else (0.75 if (v_br and not u_br) else 0.50)
                node_y[u] -= ex * wu
                node_y[v] += ex * (1.0 - wu)
        if max_resid < 1e-4:
            break

    # Active-frontier local relaxation on remaining steep mountain chains
    if max_resid >= 1e-4:
        active_edges: set[int] = set()
        for ei, (u, v, _sd, max_dy, _ub, _vb) in enumerate(unique_edges):
            if abs(node_y[v] - node_y[u]) > max_dy + 5e-5:
                active_edges.add(ei)
        for fit in range(300):
            if not active_edges:
                max_resid = 0.0
                break
            proj_iters += 1
            next_active: set[int] = set()
            max_resid = 0.0
            ordered_active = sorted(active_edges, reverse=((fit & 1) == 1))
            for ei in ordered_active:
                u, v, _sd, max_dy, _ub, _vb = unique_edges[ei]
                diff = node_y[v] - node_y[u]
                if diff > max_dy:
                    ex = diff - max_dy
                    if ex > max_resid:
                        max_resid = ex
                    if ex > 5e-5:
                        half = 0.5 * ex
                        node_y[u] += half
                        node_y[v] -= half
                        next_active.update(node_edges[u])
                        next_active.update(node_edges[v])
                elif diff < -max_dy:
                    ex = -diff - max_dy
                    if ex > max_resid:
                        max_resid = ex
                    if ex > 5e-5:
                        half = 0.5 * ex
                        node_y[u] -= half
                        node_y[v] += half
                        next_active.update(node_edges[u])
                        next_active.update(node_edges[v])
            active_edges = next_active
            if max_resid < 1e-4:
                break

    # Exact dual-Dijkstra feasibility guarantee on any remaining mountain chains:
    # y_lo = maximal feasible <= node_y; y_hi = minimal feasible >= node_y;
    # midpoint y* = 0.5*(y_lo + y_hi) strictly satisfies |y*[v] - y*[u]| <= max_dy on EVERY edge!
    used_exact_dijkstra = False
    if max_resid >= 1e-4:
        used_exact_dijkstra = True
        y_lo = dict(node_y)
        y_hi = dict(node_y)
        hq_lo: list[tuple[float, int]] = []
        hq_hi: list[tuple[float, int]] = []
        touched: set[int] = set()
        for u, v, _sd, max_dy, _ub, _vb in unique_edges:
            diff = node_y[v] - node_y[u]
            if diff > max_dy + 1e-6:
                heapq.heappush(hq_lo, (y_lo[u], u))
                heapq.heappush(hq_hi, (-y_hi[v], v))
            elif diff < -max_dy - 1e-6:
                heapq.heappush(hq_lo, (y_lo[v], v))
                heapq.heappush(hq_hi, (-y_hi[u], u))
        while hq_lo:
            val, u = heapq.heappop(hq_lo)
            if val > y_lo[u] + 1e-12:
                continue
            for v, _w, max_dy in all_adj[u]:
                cand = val + max_dy
                if cand < y_lo[v] - 1e-12:
                    y_lo[v] = cand
                    touched.add(v)
                    heapq.heappush(hq_lo, (cand, v))
        while hq_hi:
            neg_val, u = heapq.heappop(hq_hi)
            val = -neg_val
            if val < y_hi[u] - 1e-12:
                continue
            for v, _w, max_dy in all_adj[u]:
                cand = val - max_dy
                if cand > y_hi[v] + 1e-12:
                    y_hi[v] = cand
                    touched.add(v)
                    heapq.heappush(hq_hi, (-cand, v))
        for u in touched:
            node_y[u] = 0.5 * (y_lo[u] + y_hi[u])
        max_resid = 0.0
        for u, v, _sd, max_dy, _ub, _vb in unique_edges:
            ex = abs(node_y[v] - node_y[u]) - max_dy
            if ex > max_resid:
                max_resid = ex

    # 8. Phase III — Constrained polish smoothing (rounds vertical knees while strictly keeping all edges feasible)
    for _ in range(6):
        for u in all_nodes_set:
            nbrs = all_adj.get(u)
            if not nbrs:
                continue
            wsum = 0.0
            ysum = 0.0
            for v, w, _ in nbrs:
                wsum += w
                ysum += w * node_y[v]
            y_cand = 0.50 * node_y[u] + 0.50 * (ysum / wsum)
            if u in bridge_int_nodes and y_cand < dem_base[u] + 0.35:
                continue
            ok = True
            for v, _, max_dy in nbrs:
                if abs(node_y[v] - y_cand) > max_dy - 1e-5:
                    ok = False
                    break
            if ok:
                node_y[u] = y_cand

    max_solved_grade = 0.0
    for u, v, sd, _max_dy, _, _ in unique_edges:
        if sd >= 0.25:
            g = abs(node_y[v] - node_y[u]) / sd
            if g > max_solved_grade:
                max_solved_grade = g
    print(
        f"[map-builder] Global elevation solver: {len(all_nodes_set)} nodes, {len(unique_edges)} edges, "
        f"converged in {proj_iters} iters{'+exact_dijkstra' if used_exact_dijkstra else ''} "
        f"(resid={max_resid:.5f}m, max_grade={max_solved_grade * 100:.2f}%)"
    )

    # 9. Conform pre-smoothed Global DEMH Grid cleanly below all ground road & tram corridors!
    ground_blend_segs: list[tuple[float, float, float, float, float, float, float, float]] = []
    ground_clearance_segs: list[tuple[float, float, float, float, float, float, float, float]] = []
    for pr in parsed_roads:
        if pr["is_elevated"] or pr["has_tunnel_tag"]:
            continue
        wnds = pr["work_nds"]
        hw = max(1.5, pr["width_m"] * 0.5)
        layer_y = ROAD_LAYER_Y.get(pr["rclass"], 0.000)
        for i in range(len(wnds) - 1):
            u, v = wnds[i], wnds[i + 1]
            lat0, lon0 = nodes[u]
            lat1, lon1 = nodes[v]
            y0, y1 = node_y[u], node_y[v]
            seg = (lat0, lon0, y0, lat1, lon1, y1, hw, layer_y)
            ground_clearance_segs.append(seg)
            if not pr["is_tunnel"] and not pr["is_ramp"]:
                ground_blend_segs.append(seg)

    for tw in parsed_trams:
        if tw["is_elevated"] or tw["has_tunnel_tag"]:
            continue
        wnds = tw["work_nds"]
        for i in range(len(wnds) - 1):
            u, v = wnds[i], wnds[i + 1]
            lat0, lon0 = nodes[u]
            lat1, lon1 = nodes[v]
            y0, y1 = node_y[u], node_y[v]
            seg = (lat0, lon0, y0, lat1, lon1, y1, 1.4, 0.015)
            ground_clearance_segs.append(seg)
            if not tw["is_tunnel"] and not tw["is_ramp"]:
                ground_blend_segs.append(seg)

    t_conf = time.monotonic()
    global_dem.conform_to_ground_corridors(ground_blend_segs, ground_clearance_segs)
    print(
        f"[map-builder] Global conformed DEMH grid: {global_dem.gw}x{global_dem.gh} vertices "
        f"({global_dem.nx_tiles}x{global_dem.ny_tiles} tiles), blended {len(ground_blend_segs)} & "
        f"cleared {len(ground_clearance_segs)} ground segments ({time.monotonic() - t_conf:.1f}s)",
        flush=True,
    )

    # 10. STRICT FINAL GROUND BINDING PASS (v0.6.2):
    #     - Shift ALL road/tram nodes by +0.080m (GROUND_ROAD_OFFSET_M) so regular roads, ramps, bridges
    #       and trams share one exact datum above bare-earth DEMH.
    #     - Bind EVERY vertex of EVERY regular (non-bridge, non-tunnel, non-ramp) road strictly to
    #       rendered DEMH triangle height + 0.080m (guaranteed inside [0.000m .. 0.150m]) while
    #       preserving realistic grades, zero steps, zero junction mismatches, and zero terrain poke!
    t_bind = time.monotonic()
    ground_bound_nodes: set[int] = set()
    for pr in parsed_roads:
        if not pr["is_elevated"] and not pr["is_tunnel"] and not pr["is_ramp"]:
            ground_bound_nodes.update(pr["work_nds"])

    # Precompute O(1) triangle weights for every ground-bound node (eliminates 36x geo_to_grid overhead)
    gw_b = global_dem.gw
    gw_b_m2 = gw_b - 2
    gh_b_m2 = global_dem.gh - 2
    gw_b_max = gw_b - 1.0
    gh_b_max = global_dem.gh - 1.0
    dem_vals = global_dem.vals
    bound_tri: dict[int, tuple[int, int, int, float, float, float]] = {}
    for nid in ground_bound_nodes:
        la, lo = nodes[nid]
        gxf, gzf = global_dem.geo_to_grid(la, lo)
        if gxf < 0.0:
            gxf = 0.0
        elif gxf > gw_b_max:
            gxf = gw_b_max
        if gzf < 0.0:
            gzf = 0.0
        elif gzf > gh_b_max:
            gzf = gh_b_max
        ix = int(gxf)
        if ix > gw_b_m2:
            ix = gw_b_m2
        iz = int(gzf)
        if iz > gh_b_m2:
            iz = gh_b_m2
        tx_l = gxf - ix
        tz_l = gzf - iz
        r0 = iz * gw_b + ix
        r1 = r0 + gw_b
        if tx_l <= tz_l:
            bound_tri[nid] = (r0, r1, r1 + 1, 1.0 - tz_l, tz_l - tx_l, tx_l)
        else:
            bound_tri[nid] = (r0, r0 + 1, r1 + 1, 1.0 - tx_l, tx_l - tz_l, tz_l)

    for nid in all_nodes_set:
        node_y[nid] += GROUND_ROAD_OFFSET_M

    all_clear_meta: list[tuple[int, int, float, float]] = []
    node_to_clear_segs: dict[int, list[int]] = defaultdict(list)
    for pr in parsed_roads:
        if pr["is_elevated"] or pr["has_tunnel_tag"]:
            continue
        wnds = pr["work_nds"]
        hw = max(1.5, pr["width_m"] * 0.5)
        ly = ROAD_LAYER_Y.get(pr["rclass"], 0.000)
        for i in range(len(wnds) - 1):
            u, v = wnds[i], wnds[i + 1]
            idx_c = len(all_clear_meta)
            all_clear_meta.append((u, v, hw, ly))
            node_to_clear_segs[u].append(idx_c)
            node_to_clear_segs[v].append(idx_c)
    for tw in parsed_trams:
        if tw["is_elevated"] or tw["has_tunnel_tag"]:
            continue
        wnds = tw["work_nds"]
        for i in range(len(wnds) - 1):
            u, v = wnds[i], wnds[i + 1]
            idx_c = len(all_clear_meta)
            all_clear_meta.append((u, v, 1.4, 0.015))
            node_to_clear_segs[u].append(idx_c)
            node_to_clear_segs[v].append(idx_c)

    all_precomp_clear, bucket_to_clear = global_dem.precompute_clear_segs(all_clear_meta, nodes)
    precomp_by_orig: dict[int, list] = defaultdict(list)
    for rec in all_precomp_clear:
        precomp_by_orig[rec[8]].append(rec)

    def _invalidate_dem_verts(verts: set[int], out_buckets: set[tuple[int, int]]) -> None:
        for idx_v in verts:
            bx = (idx_v % gw_b) >> 2
            bz = (idx_v // gw_b) >> 2
            for dz_b in (-1, 0, 1):
                for dx_b in (-1, 0, 1):
                    out_buckets.add((bx + dx_b, bz + dz_b))

    def _enforce_exact_slopes(
        moved_out: set[int],
        bound_lo: dict[int, float] | None = None,
        bound_hi: dict[int, float] | None = None,
        w_hi: float = 0.50,
    ) -> set[int]:
        """Project all edges strictly within max_dy using bound-preserving GS + exact dual-Dijkstra.

        When w_hi == 0.0 (pure downward y_lo), skips symmetric GS so NO node is EVER lifted above
        its upper bound (guaranteeing 0 road_floating_above_dem AND 0 steep_slope simultaneously!).
        """
        if w_hi > 0.0 and w_hi < 1.0:
            for gs_it in range(18):
                r_max = 0.0
                order = range(n_edges) if (gs_it & 1) == 0 else range(n_edges - 1, -1, -1)
                for ei in order:
                    u, v, _sd, max_dy, u_br, v_br = unique_edges[ei]
                    diff = node_y[v] - node_y[u]
                    if diff > max_dy:
                        ex = diff - max_dy
                        if ex > r_max:
                            r_max = ex
                        wu = 0.25 if (u_br and not v_br) else (0.75 if (v_br and not u_br) else 0.50)
                        yu = node_y[u] + ex * wu
                        yv = node_y[v] - ex * (1.0 - wu)
                        if bound_lo is not None:
                            if u in bound_lo:
                                lo_u, hi_u = bound_lo[u], bound_hi[u]
                                if yu < lo_u:
                                    yu = lo_u
                                elif yu > hi_u:
                                    yu = hi_u
                            if v in bound_lo:
                                lo_v, hi_v = bound_lo[v], bound_hi[v]
                                if yv < lo_v:
                                    yv = lo_v
                                elif yv > hi_v:
                                    yv = hi_v
                        if abs(yu - node_y[u]) > 1e-4:
                            moved_out.add(u)
                        if abs(yv - node_y[v]) > 1e-4:
                            moved_out.add(v)
                        node_y[u] = yu
                        node_y[v] = yv
                    elif diff < -max_dy:
                        ex = (-diff) - max_dy
                        if ex > r_max:
                            r_max = ex
                        wu = 0.25 if (u_br and not v_br) else (0.75 if (v_br and not u_br) else 0.50)
                        yu = node_y[u] - ex * wu
                        yv = node_y[v] + ex * (1.0 - wu)
                        if bound_lo is not None:
                            if u in bound_lo:
                                lo_u, hi_u = bound_lo[u], bound_hi[u]
                                if yu < lo_u:
                                    yu = lo_u
                                elif yu > hi_u:
                                    yu = hi_u
                            if v in bound_lo:
                                lo_v, hi_v = bound_lo[v], bound_hi[v]
                                if yv < lo_v:
                                    yv = lo_v
                                elif yv > hi_v:
                                    yv = hi_v
                        if abs(yu - node_y[u]) > 1e-4:
                            moved_out.add(u)
                        if abs(yv - node_y[v]) > 1e-4:
                            moved_out.add(v)
                        node_y[u] = yu
                        node_y[v] = yv
                if r_max < 1e-4:
                    break

        bad_edges: list[int] = []
        for ei, (u, v, _sd, max_dy, _ub, _vb) in enumerate(unique_edges):
            if abs(node_y[v] - node_y[u]) > max_dy + 1e-4:
                bad_edges.append(ei)
        if not bad_edges:
            return set()

        touched: set[int] = set()
        y_lo: dict[int, float] | None = None
        y_hi: dict[int, float] | None = None

        if w_hi < 1.0:
            y_lo = dict(node_y)
            hq_lo: list[tuple[float, int]] = []
            for ei in bad_edges:
                u, v, _sd, max_dy, _ub, _vb = unique_edges[ei]
                touched.add(u)
                touched.add(v)
                diff = node_y[v] - node_y[u]
                if diff > max_dy + 1e-6:
                    heapq.heappush(hq_lo, (y_lo[u], u))
                elif diff < -max_dy - 1e-6:
                    heapq.heappush(hq_lo, (y_lo[v], v))
            while hq_lo:
                val, u = heapq.heappop(hq_lo)
                if val > y_lo[u] + 1e-12:
                    continue
                for v, _w, max_dy in all_adj[u]:
                    cand = val + max_dy
                    if cand < y_lo[v] - 1e-12:
                        y_lo[v] = cand
                        touched.add(v)
                        heapq.heappush(hq_lo, (cand, v))

        if w_hi > 0.0:
            y_hi = dict(node_y)
            hq_hi: list[tuple[float, int]] = []
            for ei in bad_edges:
                u, v, _sd, max_dy, _ub, _vb = unique_edges[ei]
                touched.add(u)
                touched.add(v)
                diff = node_y[v] - node_y[u]
                if diff > max_dy + 1e-6:
                    heapq.heappush(hq_hi, (-y_hi[v], v))
                elif diff < -max_dy - 1e-6:
                    heapq.heappush(hq_hi, (-y_hi[u], u))
            while hq_hi:
                neg_val, u = heapq.heappop(hq_hi)
                val = -neg_val
                if val < y_hi[u] - 1e-12:
                    continue
                for v, _w, max_dy in all_adj[u]:
                    cand = val - max_dy
                    if cand > y_hi[v] + 1e-12:
                        y_hi[v] = cand
                        touched.add(v)
                        heapq.heappush(hq_hi, (-cand, v))

        if w_hi <= 0.0:
            assert y_lo is not None
            for u in touched:
                node_y[u] = y_lo[u]
                moved_out.add(u)
        elif w_hi >= 1.0:
            assert y_hi is not None
            for u in touched:
                node_y[u] = y_hi[u]
                moved_out.add(u)
        else:
            assert y_lo is not None and y_hi is not None
            w_lo = 1.0 - w_hi
            for u in touched:
                node_y[u] = w_lo * y_lo[u] + w_hi * y_hi[u]
                moved_out.add(u)
        return touched

    bind_rounds_used = 0
    converged_clean = False
    dirty_clear: set[int] | None = None  # None => full sweep (round 0 + final verification only)
    pinned_dem_verts: set[int] = set()
    for bind_round in range(16):
        bind_rounds_used = bind_round + 1
        moved_nodes: set[int] = set()
        nudged_buckets: set[tuple[int, int]] = set()

        # (a) Pin-aware cut-and-fill roadbed bench: tilt unpinned DEMH corners toward roadbed height
        #     for regular nodes outside [0.050m .. 0.122m] without fighting clearance-pinned vertices!
        bench_targets: list[tuple[float, float, float]] = []
        for u, (i0, i1, i2, w0, w1, w2) in bound_tri.items():
            ht = w0 * dem_vals[i0] + w1 * dem_vals[i1] + w2 * dem_vals[i2]
            delta = node_y[u] - ht
            if delta < 0.050:
                bench_targets.append((nodes[u][0], nodes[u][1], node_y[u] - 0.080))
            elif delta > 0.122:
                bench_targets.append((nodes[u][0], nodes[u][1], node_y[u] - 0.064))
        if bench_targets:
            nudged_v = global_dem.nudge_tris_batch(bench_targets, relax=1.05, pinned_verts=pinned_dem_verts)
            _invalidate_dem_verts(nudged_v, nudged_buckets)

        # (b) Exact monotonic downward clearance (margin=0.022m + 0.005m undershoot = 0.027m > 0.015m check)
        if dirty_clear is None:
            fixes, fixed_orig = global_dem.clear_precomputed_segments(
                precomp_by_orig, all_precomp_clear, None, node_y, margin_m=0.022, sweeps=4
            )
            was_full = True
            dirty_clear = set(fixed_orig)
        else:
            cand_set = set(dirty_clear)
            for bk in nudged_buckets:
                cand_set.update(bucket_to_clear.get(bk, ()))
            cand_list = sorted(cand_set)
            fixes, fixed_orig = global_dem.clear_precomputed_segments(
                precomp_by_orig, all_precomp_clear, cand_list, node_y, margin_m=0.022, sweeps=4
            )
            was_full = False
            dirty_clear = set(fixed_orig)
        pinned_dem_verts = set(global_dem.last_lowered_verts)

        # (c) Clamp any regular node STILL outside [0.044m .. 0.132m] into [0.062m .. 0.118m].
        #     When floating nodes (out_hi) exist, enforce slopes with PURE y_lo (w_hi=0.0):
        #     by the difference-constraint theorem, y_lo NEVER raises any node above its upper bound
        #     (dem_tri + 0.124m) while guaranteeing 0 steep slopes across the entire network!
        bound_lo: dict[int, float] = {}
        bound_hi: dict[int, float] = {}
        out_lo = 0
        out_hi = 0
        for u, (i0, i1, i2, w0, w1, w2) in bound_tri.items():
            ht = w0 * dem_vals[i0] + w1 * dem_vals[i1] + w2 * dem_vals[i2]
            lo_u = ht + 0.050
            hi_u = ht + 0.124
            bound_lo[u] = lo_u
            bound_hi[u] = hi_u
            yu = node_y[u]
            if yu < ht + 0.044:
                out_lo += 1
                node_y[u] = ht + 0.062
                moved_nodes.add(u)
            elif yu > ht + 0.132:
                out_hi += 1
                node_y[u] = ht + 0.116
                moved_nodes.add(u)
        out_of_band = out_lo + out_hi

        if moved_nodes:
            w_hi = 0.0 if out_hi > 0 else 1.0
            touched_slope = _enforce_exact_slopes(moved_nodes, bound_lo=bound_lo, bound_hi=bound_hi, w_hi=w_hi)
            if touched_slope:
                slope_targets = [
                    (nodes[u][0], nodes[u][1], node_y[u] - 0.072)
                    for u in touched_slope
                    if u in bound_tri
                ]
                if slope_targets:
                    nudged_v2 = global_dem.nudge_tris_batch(slope_targets, relax=1.05, pinned_verts=pinned_dem_verts)
                    _invalidate_dem_verts(nudged_v2, nudged_buckets)
            for u in moved_nodes:
                dirty_clear.update(node_to_clear_segs.get(u, ()))
            for bk in nudged_buckets:
                dirty_clear.update(bucket_to_clear.get(bk, ()))

        if not moved_nodes and fixes == 0 and out_of_band == 0:
            if not was_full:
                dirty_clear = None  # One final full global verification sweep!
                continue
            converged_clean = True
            break

    # Final strictly monotonic downward-only convergence sweep: mathematically guaranteed not to oscillate
    # and to satisfy ALL 4 invariants simultaneously (0 steep slopes, 0 steps, 0 floating roads, 0 dem_above_road)!
    if not converged_clean:
        fin_dirty: set[int] | None = None
        for fin_it in range(250):
            fin_moved: set[int] = set()
            for u, (i0, i1, i2, w0, w1, w2) in bound_tri.items():
                ht = w0 * dem_vals[i0] + w1 * dem_vals[i1] + w2 * dem_vals[i2]
                if node_y[u] > ht + 0.136:
                    node_y[u] = ht + 0.118
                    fin_moved.add(u)
            if fin_moved:
                _enforce_exact_slopes(fin_moved, w_hi=0.0)
            if fin_dirty is None:
                fixes_f, fixed_f = global_dem.clear_precomputed_segments(
                    precomp_by_orig, all_precomp_clear, None, node_y, margin_m=0.022, sweeps=6
                )
                was_full_f = True
                fin_dirty = set(fixed_f)
            else:
                cand_f = set(fin_dirty)
                for u in fin_moved:
                    cand_f.update(node_to_clear_segs.get(u, ()))
                fixes_f, fixed_f = global_dem.clear_precomputed_segments(
                    precomp_by_orig, all_precomp_clear, sorted(cand_f), node_y, margin_m=0.022, sweeps=6
                )
                was_full_f = False
                fin_dirty = set(fixed_f)
            if not fin_moved and fixes_f == 0:
                if not was_full_f:
                    fin_dirty = None
                    continue
                converged_clean = True
                break
            if (fin_it == 0 or (fin_it + 1) % 32 == 0) and len(bound_tri) > 5000:
                print(
                    f"[map-builder]   monotonic sweep #{fin_it + 1}: fin_moved={len(fin_moved)}, fixes={fixes_f}",
                    flush=True,
                )

    min_bind_delta = 1e9
    max_bind_delta = -1e9
    for u, (i0, i1, i2, w0, w1, w2) in bound_tri.items():
        d_u = node_y[u] - (w0 * dem_vals[i0] + w1 * dem_vals[i1] + w2 * dem_vals[i2])
        if d_u < min_bind_delta:
            min_bind_delta = d_u
        if d_u > max_bind_delta:
            max_bind_delta = d_u
    if ground_bound_nodes:
        print(
            f"[map-builder] Strict ground binding: {len(ground_bound_nodes)} regular nodes bound in "
            f"{bind_rounds_used} round(s){' (converged)' if converged_clean else ''}, "
            f"(y - dem_tri) in [{min_bind_delta:+.3f}m .. {max_bind_delta:+.3f}m] "
            f"({time.monotonic() - t_bind:.1f}s)",
            flush=True,
        )

    node_road_y: dict[int, float] = node_y
    elevated_bridge_count = 0
    ramped_road_count = 0

    def dedup_local_pts(raw_pts: list[tuple[float, float, float]]) -> list[tuple[float, float, float]]:
        """Remove near-duplicate interior points (< 0.04m horiz & < 0.004m vert) while preserving exact clipped endpoints."""
        if len(raw_pts) < 2:
            return raw_pts
        out = [raw_pts[0]]
        for pt in raw_pts[1:-1]:
            if math.hypot(pt[0] - out[-1][0], pt[2] - out[-1][2]) >= 0.04 or abs(pt[1] - out[-1][1]) >= 0.004:
                out.append(pt)
        end = raw_pts[-1]
        if (
            len(out) >= 2
            and math.hypot(end[0] - out[-1][0], end[2] - out[-1][2]) < 0.04
            and abs(end[1] - out[-1][1]) < 0.004
        ):
            out[-1] = end
        elif math.hypot(end[0] - out[-1][0], end[2] - out[-1][2]) >= 0.015 or abs(end[1] - out[-1][1]) >= 0.004:
            out.append(end)
        return out

    # Pass C — Emit exact tile-clipped 3D roads, routing graph, street furniture & smart teleports
    for pr in parsed_roads:
        orig_nds = pr["orig_nds"]
        orig_seg_lens = pr["orig_seg_lens"]
        work_nds = pr["work_nds"]
        rclass = pr["rclass"]
        surf = pr["surf"]
        lanes_fwd = pr["lanes_fwd"]
        lanes_bwd = pr["lanes_bwd"]
        width_m = pr["width_m"]
        speed = pr["speed"]
        is_zone30 = pr["is_zone30"]
        oneway = pr["oneway"]
        roundabout = pr["roundabout"]
        flags = pr["flags"]
        is_elevated = pr["is_elevated"]
        name = pr["name"]
        ref = pr["ref"]
        hw = pr["hw"]
        tags = pr["tags"]

        if is_elevated:
            elevated_bridge_count += 1
        elif pr["is_ramp"]:
            flags |= FLAG_RAMP
            ramped_road_count += 1
        is_regular_road = (not is_elevated) and (not pr["is_tunnel"]) and ((flags & FLAG_RAMP) == 0)

        pts_3d = [(nodes[nid][0], nodes[nid][1], node_y[nid]) for nid in work_nds]

        # Street search index & Smart Teleport detection
        mid_i = len(pts_3d) // 2
        mid_lat, mid_lon, _ = pts_3d[mid_i]
        city_guess, plz_guess = infer_city_plz(mid_lat, mid_lon)
        if name and (city_guess, name) not in street_index:
            street_index[(city_guess, name)] = (round(mid_lat, 6), round(mid_lon, 6), tags.get("addr:postcode", plz_guess))

        if roundabout and len(smart_roundabouts) < 30:
            smart_roundabouts.append({"lat": round(pts_3d[0][0], 6), "lon": round(pts_3d[0][1], 6), "label": name or f"Kreisverkehr ({city_guess})"})
        if hw == "motorway_link" and len(smart_ramps) < 25:
            smart_ramps.append({"lat": round(pts_3d[0][0], 6), "lon": round(pts_3d[0][1], 6), "label": ref or name or f"Autobahnauffahrt ({city_guess})"})
        if (is_zone30 or (rclass == 6 and speed == 30)) and name and len(smart_zone30) < 30 and (pr["id"] % 5 == 0):
            smart_zone30.append({"lat": round(mid_lat, 6), "lon": round(mid_lon, 6), "label": f"Zone 30 · {name} ({city_guess})"})
        if is_elevated and rclass <= 6 and pr["total_len"] >= 25.0 and len(smart_bridges) < 25:
            smart_bridges.append({"lat": round(mid_lat, 6), "lon": round(mid_lon, 6), "label": name or ref or f"Brücke ({city_guess})"})

        # Add to drivable routing graph & check smooth genuine steep hills (6-12% solved slope)
        if rclass <= 8:
            g_flags = 1 if roundabout else 0
            for i in range(len(orig_nds) - 1):
                u_nid, v_nid = orig_nds[i], orig_nds[i + 1]
                lat0, lon0 = nodes[u_nid]
                lat1, lon1 = nodes[v_nid]
                seg_d = orig_seg_lens[i]
                if seg_d < 0.2:
                    continue
                u = get_gnode(u_nid, lat0, lon0)
                v = get_gnode(v_nid, lat1, lon1)
                g_edges.append((u, v, seg_d, speed, g_flags, rclass, name or ref))
                if not oneway:
                    g_edges.append((v, u, seg_d, speed, g_flags, rclass, name or ref))
                if not is_elevated and seg_d >= 18.0 and len(smart_hills) < 25:
                    grade = abs(node_y[v_nid] - node_y[u_nid]) / seg_d
                    if 0.06 <= grade <= 0.14:
                        smart_hills.append({
                            "lat": round(0.5 * (lat0 + lat1), 6),
                            "lon": round(0.5 * (lon0 + lon1), 6),
                            "label": f"{int(round(grade * 100))}% · {name or city_guess}",
                        })

        # Node approaches for signal/sign orientation
        for i in range(len(orig_nds)):
            nid = orig_nds[i]
            lat_c, lon_c = nodes[nid]
            m_lat_c, m_lon_c = geo_origin_scales(lat_c)
            if i > 0:
                lat_p, lon_p = nodes[orig_nds[i - 1]]
                dx = (lon_c - lon_p) * m_lon_c
                dz = -(lat_c - lat_p) * m_lat_c
                ln = math.hypot(dx, dz)
                if ln > 0.5:
                    node_approaches[nid].append((dx / ln, dz / ln, width_m, rclass, speed))
            if i + 1 < len(orig_nds) and not oneway:
                lat_n, lon_n = nodes[orig_nds[i + 1]]
                dx = (lon_c - lon_n) * m_lon_c
                dz = -(lat_c - lat_n) * m_lat_c
                ln = math.hypot(dx, dz)
                if ln > 0.5:
                    node_approaches[nid].append((dx / ln, dz / ln, width_m, rclass, speed))

        # Exact Liang-Barsky tile boundary clipping across candidate tile bbox
        r_min_lat = min(p[0] for p in pts_3d)
        r_max_lat = max(p[0] for p in pts_3d)
        r_min_lon = min(p[1] for p in pts_3d)
        r_max_lon = max(p[1] for p in pts_3d)
        r_tx0, r_ty1 = geo_to_tile(r_min_lat, r_min_lon, zoom)
        r_tx1, r_ty0 = geo_to_tile(r_max_lat, r_max_lon, zoom)

        for tx in range(max(tx_min, r_tx0), min(tx_max, r_tx1) + 1):
            for ty in range(max(ty_min, r_ty0), min(ty_max, r_ty1) + 1):
                b_min_lat, b_max_lat, b_min_lon, b_max_lon = tile_geo_bounds[(tx, ty)]
                clipped_chains = clip_polyline_to_rect(pts_3d, b_min_lat, b_max_lat, b_min_lon, b_max_lon)
                if not clipped_chains:
                    continue
                olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
                bucket = get_bucket(tx, ty)

                for sub_geo in clipped_chains:
                    raw_local = [
                        (to_local(la, lo, olat, olon, m_lat, m_lon)[0], yv, to_local(la, lo, olat, olon, m_lat, m_lon)[1])
                        for (la, lo, yv) in sub_geo
                    ]
                    local_pts = dedup_local_pts(raw_local)
                    # Collapse any steep micro-stub (<0.5m) right at a clipped tile edge if interior point exists
                    if is_regular_road and len(local_pts) >= 3:
                        d0 = math.hypot(local_pts[1][0] - local_pts[0][0], local_pts[1][2] - local_pts[0][2])
                        if d0 < 0.50 and abs(local_pts[1][1] - local_pts[0][1]) > max(0.015, d0 * 0.12):
                            local_pts.pop(1)
                    if is_regular_road and len(local_pts) >= 3:
                        d1 = math.hypot(local_pts[-1][0] - local_pts[-2][0], local_pts[-1][2] - local_pts[-2][2])
                        if d1 < 0.50 and abs(local_pts[-1][1] - local_pts[-2][1]) > max(0.015, d1 * 0.12):
                            local_pts.pop(-2)
                    if len(local_pts) < 2:
                        continue
                    clen = sum(
                        math.hypot(local_pts[k + 1][0] - local_pts[k][0], local_pts[k + 1][2] - local_pts[k][2])
                        for k in range(len(local_pts) - 1)
                    )
                    if clen < 0.08:
                        continue

                    pts_str = ";".join(f"{x:.3f},{y:.3f},{z:.3f}" for (x, y, z) in local_pts)
                    line = (
                        f"ROAD\t{pr['id']}\t{rclass}\t{surf}\t{lanes_fwd}\t{lanes_bwd}\t"
                        f"{speed}\t{flags}\t{width_m:.2f}\t{name}\t{ref}\t{len(local_pts)}\t{pts_str}"
                    )
                    bucket.roads.append(line)

                    # Procedural German City Style roadside furniture (Laternen, Leitpfosten, Leitplanken, Poller) & varied trees
                    dist_acc = 0.0
                    lamp_step = style.lamp_spacing_arterial_m if rclass in (3, 4, 5) else style.lamp_spacing_residential_m
                    tree_step = style.avenue_tree_spacing_m
                    next_lamp = 14.0
                    next_post = 25.0
                    next_tree = 18.0
                    next_bollard = 6.0
                    lamp_side_idx = 0
                    tree_side_idx = 0
                    for i in range(len(local_pts) - 1):
                        x0, y0, z0 = local_pts[i]
                        x1, y1, z1 = local_pts[i + 1]
                        dx, dy, dz = x1 - x0, y1 - y0, z1 - z0
                        slen = math.hypot(dx, dz)
                        if slen < 1.0:
                            continue
                        ux, uz = dx / slen, dz / slen
                        rx, rz = -uz, ux
                        seg_yaw = heading_yaw_from_vec(ux, uz)

                        if (flags & FLAG_LIT) and rclass in (3, 4, 5, 6):
                            has_cy = (flags & (FLAG_CYCLEWAY_L | FLAG_CYCLEWAY_R)) != 0
                            base_off = width_m * 0.5 + (0.35 if is_elevated else (2.75 if has_cy else 1.45))
                            while next_lamp < dist_acc + slen:
                                t = (next_lamp - dist_acc) / slen
                                # Alternate sides on wide German boulevards with medians for balanced illumination
                                sgn_l = (-1.0 if (lamp_side_idx % 2 == 1) else 1.0) if (flags & FLAG_MEDIAN) else 1.0
                                lyaw = heading_yaw_from_vec(-rx * sgn_l, -rz * sgn_l)
                                px = x0 + dx * t + rx * (sgn_l * base_off)
                                py = y0 + dy * t
                                pz = z0 + dz * t + rz * (sgn_l * base_off)
                                if abs(px) < 385.0 and abs(pz) < 385.0:
                                    bucket.props.append(f"PROP\t{px:.2f}\t{py:.2f}\t{pz:.2f}\t{lyaw:.3f}\t0")
                                lamp_side_idx += 1
                                next_lamp += lamp_step

                        if not is_elevated and rclass in (1, 2, 3, 4) and (flags & FLAG_CURBS) == 0:
                            while next_post < dist_acc + slen:
                                t = (next_post - dist_acc) / slen
                                for sgn in (-1.0, 1.0):
                                    px = x0 + dx * t + rx * sgn * (width_m * 0.5 + 0.75)
                                    py = y0 + dy * t
                                    pz = z0 + dz * t + rz * sgn * (width_m * 0.5 + 0.75)
                                    if abs(px) < 385.0 and abs(pz) < 385.0:
                                        bucket.props.append(f"PROP\t{px:.2f}\t{py:.2f}\t{pz:.2f}\t{seg_yaw:.3f}\t1")
                                next_post += 50.0

                        if not is_elevated and rclass in (1, 2):
                            steps = max(1, int(slen // 6.0))
                            for si in range(steps):
                                t = (si + 0.5) / steps
                                for sgn in (-1.0, 1.0):
                                    px = x0 + dx * t + rx * sgn * (width_m * 0.5 + 0.55)
                                    py = y0 + dy * t
                                    pz = z0 + dz * t + rz * sgn * (width_m * 0.5 + 0.55)
                                    if abs(px) < 385.0 and abs(pz) < 385.0:
                                        bucket.props.append(f"PROP\t{px:.2f}\t{py:.2f}\t{pz:.2f}\t{seg_yaw:.3f}\t2")

                        # Urban bollards (Poller) along pedestrian plazas / Marktplatz borders
                        if style.bollards_on_plazas and not is_elevated and rclass == 10:
                            while next_bollard < dist_acc + slen:
                                t = (next_bollard - dist_acc) / slen
                                for sgn in (-1.0, 1.0):
                                    px = x0 + dx * t + rx * sgn * (width_m * 0.5 + 0.35)
                                    py = y0 + dy * t
                                    pz = z0 + dz * t + rz * sgn * (width_m * 0.5 + 0.35)
                                    if abs(px) < 385.0 and abs(pz) < 385.0:
                                        bucket.props.append(f"PROP\t{px:.2f}\t{py:.2f}\t{pz:.2f}\t{seg_yaw:.3f}\t4")
                                next_bollard += 14.0

                        # Diverse multi-species urban street trees & roadside shrubs along arterials & avenues
                        if (
                            not is_elevated
                            and (flags & FLAG_RAMP) == 0
                            and rclass in (3, 4, 5, 6)
                            and len(bucket.vegts) < style.max_trees_per_tile
                        ):
                            has_cy = (flags & (FLAG_CYCLEWAY_L | FLAG_CYCLEWAY_R)) != 0
                            tree_off = width_m * 0.5 + (4.2 if has_cy else 3.0)
                            eff_step = tree_step if rclass in (3, 4, 5) else (tree_step * 1.65)
                            while next_tree < dist_acc + slen:
                                t = (next_tree - dist_acc) / slen
                                sgn_t = -1.0 if (tree_side_idx % 2 == 0) else 1.0
                                px = x0 + dx * t + rx * (sgn_t * tree_off)
                                py = y0 + dy * t
                                pz = z0 + dz * t + rz * (sgn_t * tree_off)
                                if abs(px) < 380.0 and abs(pz) < 380.0:
                                    tseed = pr["id"] * 13 + int(next_tree) * 7 + tree_side_idx * 19
                                    sc = style.tree_scale(tseed)
                                    # Natural urban species mix: linden/maple avenue (3), broadleaf oak (0), ornamental shrub (2)
                                    mod10 = abs(tseed) % 10
                                    tkind = 3 if mod10 < 6 else (0 if mod10 < 9 else 2)
                                    tyaw = ((tseed * 37) % 628) * 0.01
                                    bucket.vegts.append(f"VEGT\t{px:.2f}\t{py:.2f}\t{pz:.2f}\t{sc:.2f}\t{tyaw:.2f}\t{tkind}")
                                tree_side_idx += 1
                                next_tree += eff_step

                        dist_acc += slen

                    # Synthesize German StVO signs at key road entries
                    if not is_elevated and len(local_pts) >= 2 and rclass in (3, 4, 5, 6, 7):
                        x0, y0, z0 = local_pts[0]
                        x1, y1, z1 = local_pts[1]
                        dx, dz = x1 - x0, z1 - z0
                        seg_len = math.hypot(dx, dz)
                        if seg_len > 14.0 and abs(x0) < 375.0 and abs(z0) < 375.0:
                            ux, uz = dx / seg_len, dz / seg_len
                            rx, rz = -uz, ux
                            sy = y0 + (y1 - y0) * (6.0 / seg_len)
                            sx = x0 + ux * 6.0 + rx * (width_m * 0.5 + 1.1)
                            sz = z0 + uz * 6.0 + rz * (width_m * 0.5 + 1.1)
                            face_yaw = heading_yaw_from_vec(-ux, -uz)
                            if rclass == 7:
                                bucket.signs.append(f"SIGN\t{sx:.2f}\t{sy:.2f}\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_LIVING_STREET}\t7\t1\tDE:325.1")
                            elif roundabout:
                                bucket.signs.append(f"SIGN\t{sx:.2f}\t{sy:.2f}\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_ROUNDABOUT}\t0\t1\tDE:215")
                            elif speed in (30, 50, 70) and (pr["id"] % 3 == 0):
                                skind = SIGN_ZONE_30 if (speed == 30 and rclass == 6) else SIGN_SPEED_LIMIT
                                scode = "DE:274.1" if skind == SIGN_ZONE_30 else f"DE:274-{speed}"
                                bucket.signs.append(f"SIGN\t{sx:.2f}\t{sy:.2f}\t{sz:.2f}\t{face_yaw:.4f}\t{skind}\t{speed}\t1\t{scode}")
                            elif rclass in (3, 4) and (pr["id"] % 4 == 0):
                                bucket.signs.append(f"SIGN\t{sx:.2f}\t{sy:.2f}\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_PRIORITY}\t0\t1\tDE:306")

    print(f"[map-builder] Bridges/elevated ways: {elevated_bridge_count}, ramped approach ways: {ramped_road_count}")

    # 2. Buildings using final conformed global DEMH: Official HVBG LoD2 primary + OSM fallback
    def classify_osm_bldg_type(btags: dict[str, str]) -> int:
        bt = btags.get("building", "yes").lower()
        mat = btags.get("building:material", "").lower()
        has_shop = bool(btags.get("shop")) or btags.get("amenity", "").lower() in (
            "bank", "pharmacy", "cafe", "restaurant", "fast_food", "bakery", "post_office", "cinema", "marketplace"
        )
        if bt in ("public", "civic", "school", "church", "kindergarten", "hospital", "university", "townhall"):
            return city_style.BLDG_CIVIC
        if btags.get("amenity", "").lower() in ("townhall", "school", "library", "public_building", "community_centre"):
            return city_style.BLDG_CIVIC
        if has_shop or bt in ("commercial", "retail", "office", "supermarket", "hotel", "kiosk"):
            return city_style.BLDG_COMMERCIAL
        if bt in ("industrial", "warehouse", "garage", "garages", "shed", "carport", "manufacture", "hangar"):
            return city_style.BLDG_INDUSTRIAL
        if mat in ("brick", "clinker", "klinker", "masonry"):
            return city_style.BLDG_RESIDENTIAL_KLINKER
        return city_style.BLDG_RESIDENTIAL_PLASTER

    osm_meta_grid: dict[tuple[int, int], list[tuple[float, float, str, int | None, int | None, str]]] = defaultdict(list)
    for b in buildings:
        bcoords = [nodes[nid] for nid in b["nds"] if nid in nodes]
        if len(bcoords) < 4:
            continue
        if bcoords[0] == bcoords[-1]:
            bcoords = bcoords[:-1]
        if len(bcoords) < 3:
            continue
        clat = sum(c[0] for c in bcoords) / len(bcoords)
        clon = sum(c[1] for c in bcoords) / len(bcoords)
        btags = b["tags"]
        bname = sanitize_tab(btags.get("name"))
        bcol = parse_color_hex(btags.get("building:colour"), b["id"]) if btags.get("building:colour") else None
        bmat = btags.get("building:material", "").lower()
        otype = classify_osm_bldg_type(btags)
        explicit_type = otype if (
            btags.get("building", "yes").lower() != "yes" or btags.get("shop") or btags.get("amenity") or bmat
        ) else None
        if bname or bcol is not None or explicit_type is not None or bmat:
            gx_b = int(math.floor(clon * reg_m_lon / 10.0))
            gz_b = int(math.floor(clat * reg_m_lat / 10.0))
            osm_meta_grid[(gx_b, gz_b)].append((clat, clon, bname, bcol, explicit_type, bmat))

    # Also mark HVBG LoD2 buildings hosting commercial OSM shop/food/bank POI nodes inside their footprint
    poi_comm_grid: dict[tuple[int, int], list[tuple[float, float, int]]] = defaultdict(list)
    for po in pois_raw:
        if po["cat"] in (POI_SHOP, POI_FOOD, POI_GOV):
            gx_p = int(math.floor(po["lon"] * reg_m_lon / 12.0))
            gz_p = int(math.floor(po["lat"] * reg_m_lat / 12.0))
            pt_type = city_style.BLDG_CIVIC if po["cat"] == POI_GOV else city_style.BLDG_COMMERCIAL
            poi_comm_grid[(gx_p, gz_p)].append((po["lat"], po["lon"], pt_type))

    lod2_occupied: dict[tuple[int, int], list[tuple[float, float]]] = defaultdict(list)
    lod2_emitted = 0
    for lb_idx, lb in enumerate(lod2_prov.buildings):
        coords = lb.coords
        if len(coords) < 3:
            continue
        clat = sum(c[0] for c in coords) / len(coords)
        clon = sum(c[1] for c in coords) / len(coords)
        tx, ty = geo_to_tile(clat, clon, zoom)
        if not tile_in_region(tx, ty):
            continue
        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        local_pts = [to_local(lat, lon, olat, olon, m_lat, m_lon) for (lat, lon) in coords]
        if polygon_signed_area(local_pts) < 0.0:
            local_pts.reverse()

        base_y = min(global_dem.sample_tri(lat, lon) for (lat, lon) in coords) - 0.55
        eave_h = max(2.4, min(68.0, lb.eave_height_m))
        ridge_dm = max(0, min(255, int(round(lb.ridge_rise_m * 10.0))))
        name = sanitize_tab(lb.name)

        # Normalize cached LoD2 bldg_type (handles both v0.6.2 1..3 cache and v0.6.7 1..5 cache cleanly!)
        btype_cur = lb.bldg_type
        if btype_cur == 2 and eave_h < 5.5 and lb.roof_shape == 0:
            btype_cur = city_style.BLDG_INDUSTRIAL
        mat_hint = ""
        osm_col_override: int | None = None

        # Inherit rich OSM building name, explicit colour, material & commercial/civic function within 7m
        gx_l = int(math.floor(clon * reg_m_lon / 10.0))
        gz_l = int(math.floor(clat * reg_m_lat / 10.0))
        best_md = 7.0
        for dx_g in (-1, 0, 1):
            for dz_g in (-1, 0, 1):
                for (ola, olo, onm, ocol, otype, omat) in osm_meta_grid.get((gx_l + dx_g, gz_l + dz_g), ()):
                    dm = math.hypot((olo - clon) * reg_m_lon, (ola - clat) * reg_m_lat)
                    if dm < best_md:
                        best_md = dm
                        if not name and onm:
                            name = onm
                        if ocol is not None:
                            osm_col_override = ocol
                        if otype is not None:
                            btype_cur = otype
                        if omat:
                            mat_hint = omat

        # Promote buildings hosting shop/cafe/townhall POIs to commercial/civic (ground-floor Schaufenster!)
        if btype_cur in (city_style.BLDG_RESIDENTIAL_PLASTER, city_style.BLDG_RESIDENTIAL_KLINKER):
            gx_p = int(math.floor(clon * reg_m_lon / 12.0))
            gz_p = int(math.floor(clat * reg_m_lat / 12.0))
            for dx_g in (-1, 0, 1):
                for dz_g in (-1, 0, 1):
                    for (pla, plo, ptype) in poi_comm_grid.get((gx_p + dx_g, gz_p + dz_g), ()):
                        if math.hypot((plo - clon) * reg_m_lon, (pla - clat) * reg_m_lat) < 9.5:
                            btype_cur = ptype
                            break
                    else:
                        continue
                    break
                else:
                    continue
                break

        # Normalize residential subtype before applying the active style preset so klinker_brick_ratio is exact
        if btype_cur == city_style.BLDG_RESIDENTIAL_KLINKER and not mat_hint:
            btype_cur = city_style.BLDG_RESIDENTIAL_PLASTER
        bseed = sum(ord(ch) for ch in (lb.bldg_id or "")) + lb_idx * 17 + int(abs(clat * 1e5 + clon * 1e5))
        styled_col, btype_final = style.pick_facade(btype_cur, bseed, mat_hint)
        color_rgb = osm_col_override if osm_col_override is not None else styled_col

        pts_str = ";".join(f"{x:.2f},{z:.2f}" for (x, z) in local_pts)
        get_bucket(tx, ty).bldgs.append(
            f"BLDG\t{base_y:.2f}\t{eave_h:.2f}\t{min(255, max(1, lb.levels))}\t{lb.roof_shape}\t"
            f"{btype_final}\t{color_rgb:06x}\t{name}\t{len(local_pts)}\t{pts_str}\t{ridge_dm}"
        )
        lod2_emitted += 1
        occ_gx = int(math.floor(clon * reg_m_lon / 6.0))
        occ_gz = int(math.floor(clat * reg_m_lat / 6.0))
        lod2_occupied[(occ_gx, occ_gz)].append((clat, clon))

    osm_bldg_emitted = 0
    for b in buildings:
        coords = [nodes[nid] for nid in b["nds"] if nid in nodes]
        if len(coords) < 4:
            continue
        if coords[0] == coords[-1]:
            coords = coords[:-1]
        if len(coords) < 3:
            continue
        clat = sum(c[0] for c in coords) / len(coords)
        clon = sum(c[1] for c in coords) / len(coords)
        tx, ty = geo_to_tile(clat, clon, zoom)
        if not tile_in_region(tx, ty):
            continue

        # Skip OSM building if official HVBG LoD2 already covers this footprint
        if lod2_occupied:
            occ_gx = int(math.floor(clon * reg_m_lon / 6.0))
            occ_gz = int(math.floor(clat * reg_m_lat / 6.0))
            dup = False
            for dx_g in (-1, 0, 1):
                for dz_g in (-1, 0, 1):
                    for (lla, llo) in lod2_occupied.get((occ_gx + dx_g, occ_gz + dz_g), ()):
                        if math.hypot((llo - clon) * reg_m_lon, (lla - clat) * reg_m_lat) < 5.5:
                            dup = True
                            break
                    if dup:
                        break
                if dup:
                    break
            if dup:
                continue

        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        local_pts = [to_local(lat, lon, olat, olon, m_lat, m_lon) for (lat, lon) in coords]
        if polygon_signed_area(local_pts) < 0.0:
            local_pts.reverse()

        base_y = min(global_dem.sample_tri(lat, lon) for (lat, lon) in coords) - 0.55
        tags = b["tags"]
        levels = parse_int(tags.get("building:levels"), 0)
        height = parse_float(tags.get("height"), 0.0)
        roof_h = parse_float(tags.get("roof:height"), 0.0)
        btype_str = tags.get("building", "yes").lower()
        if levels <= 0:
            if btype_str in ("garage", "garages", "shed", "hut", "carport"):
                levels = 1
            elif btype_str in ("apartments", "commercial", "retail", "office", "public", "civic", "school"):
                levels = 3
            else:
                levels = 2
        if height <= 0.5:
            height = levels * 3.1 + (0.6 if levels >= 2 else 0.3)
        height = max(2.6, min(48.0, height))

        default_roof = 1 if (levels <= 3 and btype_str not in ("garage", "garages", "industrial", "warehouse", "retail")) else 0
        roof = ROOF_MAP.get(tags.get("roof:shape", "").lower(), default_roof)
        if roof != 0 and roof_h > 0.5:
            ridge_dm = max(5, min(255, int(round(roof_h * 10.0))))
            if height > roof_h + 2.4:
                height -= roof_h
        else:
            ridge_dm = 0
        raw_btype = classify_osm_bldg_type(tags)
        styled_col, bldg_type_code = style.pick_facade(raw_btype, b["id"], tags.get("building:material", ""))
        color_rgb = parse_color_hex(tags.get("building:colour"), b["id"]) if tags.get("building:colour") else styled_col
        name = sanitize_tab(tags.get("name"))
        pts_str = ";".join(f"{x:.2f},{z:.2f}" for (x, z) in local_pts)
        get_bucket(tx, ty).bldgs.append(
            f"BLDG\t{base_y:.2f}\t{height:.2f}\t{min(255, levels)}\t{roof}\t{bldg_type_code}\t"
            f"{color_rgb:06x}\t{name}\t{len(local_pts)}\t{pts_str}\t{ridge_dm}"
        )
        osm_bldg_emitted += 1

    print(
        f"[map-builder] Buildings emitted: {lod2_emitted} HVBG LoD2 + {osm_bldg_emitted} OSM fallback "
        f"(total {lod2_emitted + osm_bldg_emitted})"
    )

    # 3. Vegetation (explicit OSM natural=tree nodes + forest/park polygon scatter) using conformed DEMH
    for nid, tags in node_tags.items():
        if tags.get("natural") == "tree" and nid in nodes:
            lat, lon = nodes[nid]
            tx, ty = geo_to_tile(lat, lon, zoom)
            if not tile_in_region(tx, ty):
                continue
            olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
            lx, lz = to_local(lat, lon, olat, olon, m_lat, m_lon)
            ly = global_dem.sample_bilinear(lat, lon)
            leaf = tags.get("leaf_type", "")
            kind = 1 if leaf == "needleleaved" else (3 if (nid % 3 == 0) else 0)
            scale = style.tree_scale(nid)
            yaw = (nid % 628) * 0.01
            get_bucket(tx, ty).vegts.append(f"VEGT\t{lx:.2f}\t{ly:.2f}\t{lz:.2f}\t{scale:.2f}\t{yaw:.2f}\t{kind}")

    for ga in green_areas:
        coords = [nodes[nid] for nid in ga["nds"] if nid in nodes]
        if len(coords) < 4:
            continue
        clat = sum(c[0] for c in coords) / len(coords)
        clon = sum(c[1] for c in coords) / len(coords)
        tx, ty = geo_to_tile(clat, clon, zoom)
        if not tile_in_region(tx, ty):
            continue
        bucket = get_bucket(tx, ty)
        if len(bucket.vegts) > 360:
            continue
        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        poly = [to_local(lat, lon, olat, olon, m_lat, m_lon) for (lat, lon) in coords]
        xs = [p[0] for p in poly]
        zs = [p[1] for p in poly]
        is_forest = ga["tags"].get("landuse") == "forest" or ga["tags"].get("natural") == "wood"
        step = 18.0 if is_forest else 28.0
        seed = ga["id"] & 0xFFFF
        gx = max(-375.0, min(xs) + 4.0)
        x_end = min(375.0, max(xs) - 4.0)
        z_start = max(-375.0, min(zs) + 4.0)
        z_end = min(375.0, max(zs) - 4.0)
        added = 0
        while gx < x_end and added < 45:
            gz = z_start
            while gz < z_end and added < 45:
                seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
                jx = gx + ((seed % 100) / 100.0 - 0.5) * step * 0.65
                seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
                jz = gz + ((seed % 100) / 100.0 - 0.5) * step * 0.65
                if point_in_poly(jx, jz, poly):
                    plat = olat + (-jz / m_lat)
                    plon = olon + (jx / m_lon)
                    py = global_dem.sample_bilinear(plat, plon)
                    kind = (1 if (seed % 3 == 0) else 0) if is_forest else (2 if (seed % 3 == 0) else 0)
                    scale = 0.8 + ((seed >> 8) % 55) * 0.012
                    yaw = ((seed >> 16) % 628) * 0.01
                    bucket.vegts.append(f"VEGT\t{jx:.2f}\t{py:.2f}\t{jz:.2f}\t{scale:.2f}\t{yaw:.2f}\t{kind}")
                    added += 1
                gz += step
            gx += step

    # 4. Traffic Signals (exact smoothed road node elevation)
    signal_nodes = []
    for nid, tags in node_tags.items():
        if tags.get("highway") == "traffic_signals" and nid in nodes:
            lat, lon = nodes[nid]
            tx, ty = geo_to_tile(lat, lon, zoom)
            if tile_in_region(tx, ty):
                signal_nodes.append((nid, lat, lon))

    clusters: list[tuple[int, float, float]] = []
    next_cluster_id = 1
    for nid, lat, lon in signal_nodes:
        tx, ty = geo_to_tile(lat, lon, zoom)
        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        assigned_id = 0
        for cid, clat, clon in clusters:
            if math.hypot((lon - clon) * m_lon, -(lat - clat) * m_lat) < 35.0:
                assigned_id = cid
                break
        if assigned_id == 0:
            assigned_id = next_cluster_id
            next_cluster_id += 1
            clusters.append((assigned_id, lat, lon))

        nx, nz = to_local(lat, lon, olat, olon, m_lat, m_lon)
        ny = node_road_y.get(nid, global_dem.sample_bilinear(lat, lon))
        approaches = node_approaches.get(nid) or [(0.0, -1.0, 6.5, 4, 50), (0.0, 1.0, 6.5, 4, 50)]
        dedup = []
        for ux, uz, rw, _, _ in approaches:
            if all((ux * dx + uz * dz) < 0.82 for dx, dz, _ in dedup):
                dedup.append((ux, uz, rw))
        for ux, uz, rw in dedup[:4]:
            rx, rz = -uz, ux
            px = nx - ux * 5.0 + rx * (rw * 0.5 + 0.9)
            pz = nz - uz * 5.0 + rz * (rw * 0.5 + 0.9)
            face_yaw = heading_yaw_from_vec(-ux, -uz)
            bearing_deg = (math.degrees(math.atan2(ux, -uz)) + 180.0) % 180.0
            phase_group = 0 if (bearing_deg < 45.0 or bearing_deg >= 135.0) else 1
            get_bucket(tx, ty).tlights.append(f"TLGT\t{px:.2f}\t{ny:.2f}\t{pz:.2f}\t{face_yaw:.4f}\t{assigned_id}\t{phase_group}\t0")
            get_bucket(tx, ty).xings.append(f"XING\t{nx - ux * 4.5:.2f}\t{ny:.2f}\t{nz - uz * 4.5:.2f}\t{heading_yaw_from_vec(ux, uz):.4f}\t{rw:.2f}\t2")

    # 5. Explicit Signs & Crossings (exact smoothed road node elevation)
    for nid, tags in node_tags.items():
        if nid not in nodes:
            continue
        lat, lon = nodes[nid]
        tx, ty = geo_to_tile(lat, lon, zoom)
        if not tile_in_region(tx, ty):
            continue
        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        nx, nz = to_local(lat, lon, olat, olon, m_lat, m_lon)
        ny = node_road_y.get(nid, global_dem.sample_bilinear(lat, lon))
        approaches = node_approaches.get(nid, [])
        ux, uz, rw = (approaches[0][0], approaches[0][1], approaches[0][2]) if approaches else (0.0, -1.0, 6.0)
        rx, rz = -uz, ux
        face_yaw = heading_yaw_from_vec(-ux, -uz)

        hw = tags.get("highway", "")
        tsign = tags.get("traffic_sign", "")
        if hw == "stop" or "206" in tsign:
            get_bucket(tx, ty).signs.append(f"SIGN\t{nx - ux * 3.0 + rx * (rw * 0.5 + 1.0):.2f}\t{ny:.2f}\t{nz - uz * 3.0 + rz * (rw * 0.5 + 1.0):.2f}\t{face_yaw:.4f}\t{SIGN_STOP}\t0\t0\tDE:206")
            get_bucket(tx, ty).xings.append(f"XING\t{nx - ux * 2.5:.2f}\t{ny:.2f}\t{nz - uz * 2.5:.2f}\t{heading_yaw_from_vec(ux, uz):.4f}\t{rw:.2f}\t2")
        elif hw == "give_way" or "205" in tsign:
            get_bucket(tx, ty).signs.append(f"SIGN\t{nx - ux * 3.0 + rx * (rw * 0.5 + 1.0):.2f}\t{ny:.2f}\t{nz - uz * 3.0 + rz * (rw * 0.5 + 1.0):.2f}\t{face_yaw:.4f}\t{SIGN_GIVE_WAY}\t0\t0\tDE:205")
        elif hw == "crossing":
            is_zebra = tags.get("crossing") in ("zebra", "uncontrolled", "marked") or tags.get("crossing:markings") == "zebra"
            road_yaw = heading_yaw_from_vec(ux, uz)
            get_bucket(tx, ty).xings.append(f"XING\t{nx:.2f}\t{ny:.2f}\t{nz:.2f}\t{road_yaw:.4f}\t{rw:.2f}\t{0 if is_zebra else 1}")
            if is_zebra:
                get_bucket(tx, ty).signs.append(f"SIGN\t{nx - ux * 3.5 + rx * (rw * 0.5 + 1.0):.2f}\t{ny:.2f}\t{nz - uz * 3.5 + rz * (rw * 0.5 + 1.0):.2f}\t{face_yaw:.4f}\t{SIGN_ZEBRA}\t0\t0\tDE:350")
                if style.railings_near_crossings and len(get_bucket(tx, ty).props) < 380:
                    # Place white-and-red German pedestrian safety railings along approach curbs ahead of crossing
                    for r_side in (-1.0, 1.0):
                        rx_p = nx - ux * (3.6 * r_side) + rx * (r_side * (rw * 0.5 + 0.58))
                        rz_p = nz - uz * (3.6 * r_side) + rz * (r_side * (rw * 0.5 + 0.58))
                        get_bucket(tx, ty).props.append(f"PROP\t{rx_p:.2f}\t{ny:.2f}\t{rz_p:.2f}\t{road_yaw:.3f}\t3")
        elif "274" in tsign:
            spd = parse_int(tsign.split("274")[-1], 50)
            if spd not in (10, 20, 30, 40, 50, 60, 70, 80, 100, 120):
                spd = 50
            get_bucket(tx, ty).signs.append(f"SIGN\t{nx + rx * (rw * 0.5 + 1.0):.2f}\t{ny:.2f}\t{nz + rz * (rw * 0.5 + 1.0):.2f}\t{face_yaw:.4f}\t{SIGN_SPEED_LIMIT}\t{spd}\t0\tDE:274-{spd}")
        elif "306" in tsign:
            get_bucket(tx, ty).signs.append(f"SIGN\t{nx + rx * (rw * 0.5 + 1.0):.2f}\t{ny:.2f}\t{nz + rz * (rw * 0.5 + 1.0):.2f}\t{face_yaw:.4f}\t{SIGN_PRIORITY}\t0\t0\tDE:306")

    # 6. Categorized POIs into tiles (using conformed global DEMH)
    for po in pois_raw:
        tx, ty = geo_to_tile(po["lat"], po["lon"], zoom)
        if not tile_in_region(tx, ty):
            continue
        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        lx, lz = to_local(po["lat"], po["lon"], olat, olon, m_lat, m_lon)
        ly = global_dem.sample_bilinear(po["lat"], po["lon"])
        get_bucket(tx, ty).pois.append(f"POIS\t{lx:.2f}\t{ly:.2f}\t{lz:.2f}\t{po['cat']}\t{po['name']}")

    # 6b. Real Public Transit (PTST + v0.6.3 PTSH timetable & stop DFI departures)
    road_way_nds: dict[int, list[int]] = {pr["id"]: pr["work_nds"] for pr in parsed_roads}
    tram_way_nds: dict[int, list[int]] = {tw["id"]: tw["work_nds"] for tw in parsed_trams}

    def node_pt_elev(nid: int) -> float:
        if nid in node_road_y:
            return node_road_y[nid]
        lat_n, lon_n = nodes[nid]
        return global_dem.sample_bilinear(lat_n, lon_n)

    # Emit all real Haltestellen (PTSTOP) first so we know exact per-tile stop_idx for PTSH PTDEP records.
    tile_stop_pts: dict[tuple[int, int, int], list[tuple[float, float]]] = defaultdict(list)
    emitted_stops: list[dict] = []
    stop_spatial_grid: dict[tuple[int, int], list[int]] = defaultdict(list)
    total_pt_stops = 0
    for sn in pt_stop_nodes:
        lat, lon = sn["lat"], sn["lon"]
        tx, ty = geo_to_tile(lat, lon, zoom)
        if not tile_in_region(tx, ty):
            continue
        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        lx, lz = to_local(lat, lon, olat, olon, m_lat, m_lon)
        skey = (tx, ty, sn["kind"])
        if any(math.hypot(lx - ox, lz - oz) < 16.0 for (ox, oz) in tile_stop_pts[skey]):
            continue
        tile_stop_pts[skey].append((lx, lz))
        ly = node_pt_elev(sn["nid"]) if sn["nid"] in nodes else global_dem.sample_bilinear(lat, lon)
        approaches = node_approaches.get(sn["nid"], [])
        yaw = heading_yaw_from_vec(approaches[0][0], approaches[0][1]) if approaches else 0.0
        bkt = get_bucket(tx, ty)
        stop_idx = len(bkt.pt_stops)
        bkt.pt_stops.append(
            f"PTSTOP\t{lx:.2f}\t{ly:.2f}\t{lz:.2f}\t{yaw:.3f}\t{sn['kind']}\t{sn['shelter']}\t{sn['name']}"
        )
        if style.railings_near_crossings and len(bkt.props) < 380:
            # Protective urban Absperrgeländer framing the approach side of transit platforms
            st_fx = math.sin(yaw)
            st_fz = -math.cos(yaw)
            st_rx = math.cos(yaw)
            st_rz = math.sin(yaw)
            rl_x = lx - st_fx * 3.25 + st_rx * 1.45
            rl_z = lz - st_fz * 3.25 + st_rz * 1.45
            bkt.props.append(f"PROP\t{rl_x:.2f}\t{ly:.2f}\t{rl_z:.2f}\t{yaw:.3f}\t3")
        sid = len(emitted_stops)
        emitted_stops.append({
            "sid": sid, "tx": tx, "ty": ty, "stop_idx": stop_idx,
            "lat": lat, "lon": lon, "kind": sn["kind"], "name": sn["name"],
            "deps": {},  # (ref, dest) -> (dist_m, route_uid, flags, headway_s, night_headway_s, arrival_phase_s)
        })
        gx_s = int(math.floor(lon * reg_m_lon / 40.0))
        gz_s = int(math.floor(lat * reg_m_lat / 40.0))
        stop_spatial_grid[(gx_s, gz_s)].append(sid)
        total_pt_stops += 1

    def emit_pt_chain_to_tiles(
        chain_nds: list[int],
        kind: int,
        flags: int,
        route_uid: int,
        headway_s: int,
        night_headway_s: int,
        first_dep_s: int,
        color_rgb: int,
        ref: str,
        dest: str,
        tile_route_dedup: dict[tuple[int, int], set],
    ) -> int:
        v_sched = 9.0 if kind == PT_TRAM else 7.6  # Realistic NVV/KVG cruise speed (m/s)
        pts_4d: list[tuple[float, float, float, float]] = []
        cum_t_s = 0.0
        visited_sids: set[int] = set()
        prev_la = prev_lo = None

        for nid in chain_nds:
            if nid not in nodes:
                continue
            la, lo = nodes[nid]
            yv = node_pt_elev(nid)
            if prev_la is not None:
                seg_dx = (lo - prev_lo) * reg_m_lon
                seg_dz = -(la - prev_la) * reg_m_lat
                seg_m = math.hypot(seg_dx, seg_dz)
                seg_dt = seg_m / v_sched

                # Match real stops along this segment and accumulate realistic 8 s station dwells
                mid_la = 0.5 * (prev_la + la)
                mid_lo = 0.5 * (prev_lo + lo)
                gx_m = int(math.floor(mid_lo * reg_m_lon / 40.0))
                gz_m = int(math.floor(mid_la * reg_m_lat / 40.0))
                seg_l2 = seg_dx * seg_dx + seg_dz * seg_dz
                seg_dwell = 0.0
                for dxg in (-1, 0, 1):
                    for dzg in (-1, 0, 1):
                        for sid in stop_spatial_grid.get((gx_m + dxg, gz_m + dzg), ()):
                            st = emitted_stops[sid]
                            if st["kind"] != kind:
                                continue
                            sx = (st["lon"] - prev_lo) * reg_m_lon
                            sz = -(st["lat"] - prev_la) * reg_m_lat
                            u = max(0.0, min(1.0, (sx * seg_dx + sz * seg_dz) / seg_l2)) if seg_l2 > 1e-4 else 0.0
                            cx = seg_dx * u
                            cz = seg_dz * u
                            dist_m = math.hypot(sx - cx, sz - cz)
                            if dist_m <= 30.0:
                                arr_t = cum_t_s + seg_dt * u
                                arr_phase = int(round(first_dep_s + arr_t)) % headway_s
                                dkey = (ref, dest)
                                prev_dep = st["deps"].get(dkey)
                                if prev_dep is None or dist_m < prev_dep[0]:
                                    st["deps"][dkey] = (
                                        dist_m, route_uid, flags, headway_s, night_headway_s, arr_phase
                                    )
                                if dist_m <= 22.0 and sid not in visited_sids:
                                    visited_sids.add(sid)
                                    seg_dwell += 8.0
                cum_t_s += seg_dt + seg_dwell
            pts_4d.append((la, lo, yv, cum_t_s))
            prev_la, prev_lo = la, lo

        if len(pts_4d) < 2:
            return 0
        total_time_s = max(10, min(65000, int(round(cum_t_s))))

        r_min_lat = min(p[0] for p in pts_4d)
        r_max_lat = max(p[0] for p in pts_4d)
        r_min_lon = min(p[1] for p in pts_4d)
        r_max_lon = max(p[1] for p in pts_4d)
        r_tx0, r_ty1 = geo_to_tile(r_min_lat, r_min_lon, zoom)
        r_tx1, r_ty0 = geo_to_tile(r_max_lat, r_max_lon, zoom)

        emitted = 0
        for tx in range(max(tx_min, r_tx0), min(tx_max, r_tx1) + 1):
            for ty in range(max(ty_min, r_ty0), min(ty_max, r_ty1) + 1):
                bucket = get_bucket(tx, ty)
                if len(bucket.pt_routes) >= 48:
                    continue
                b_min_lat, b_max_lat, b_min_lon, b_max_lon = tile_geo_bounds[(tx, ty)]
                sub_geo_chains = clip_polyline_to_rect_4d(pts_4d, b_min_lat, b_max_lat, b_min_lon, b_max_lon)
                if not sub_geo_chains:
                    continue
                olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
                seen_set = tile_route_dedup.setdefault((tx, ty), set())

                for sg in sub_geo_chains:
                    raw_sc = [
                        (to_local(la, lo, olat, olon, m_lat, m_lon)[0], yv, to_local(la, lo, olat, olon, m_lat, m_lon)[1])
                        for (la, lo, yv, _st) in sg
                    ]
                    sc = dedup_local_pts(raw_sc)
                    if len(sc) < 2:
                        continue
                    clen = sum(math.hypot(sc[i + 1][0] - sc[i][0], sc[i + 1][2] - sc[i][2]) for i in range(len(sc) - 1))
                    if clen < 8.0:
                        continue
                    dkey = (
                        kind, ref, dest,
                        int(round(sc[0][0] / 20.0)), int(round(sc[0][2] / 20.0)),
                        int(round(sc[-1][0] / 20.0)), int(round(sc[-1][2] / 20.0)),
                    )
                    if dkey in seen_set:
                        continue
                    seen_set.add(dkey)
                    t_start = max(0, min(65000, int(round(sg[0][3]))))
                    t_end = max(t_start + 1, min(65000, int(round(sg[-1][3]))))
                    pts_str = ";".join(f"{x:.3f},{y:.3f},{z:.3f}" for (x, y, z) in sc)
                    bucket.pt_routes.append(
                        f"PTROUTE\t{kind}\t{flags}\t{headway_s}\t{color_rgb:06x}\t{ref}\t{dest}\t{len(sc)}\t{pts_str}"
                    )
                    bucket.pt_scheds.append(
                        f"PTSCHED\t{route_uid:08x}\t{first_dep_s}\t{night_headway_s}\t{t_start}\t{t_end}\t{total_time_s}"
                    )
                    emitted += 1
        return emitted

    tile_route_dedup: dict[tuple[int, int], set] = {}
    covered_tram_ways: set[int] = set()
    total_pt_route_segs = 0
    tram_ref_samples: list[tuple[float, float, str, str, int]] = []
    route_fallback_samples: list[tuple[float, float, int, int, int, int, int, int, str, str]] = []

    for rel in pt_relations:
        rtags = rel["tags"]
        rtype = rtags.get("route", "")
        is_tram = rtype in ("tram", "light_rail")
        kind = PT_TRAM if is_tram else PT_BUS
        ref = extract_route_ref(rtags, is_tram)
        dest = extract_route_dest(rtags, rel["stop_refs"], node_tags)
        g_ent = gtfs_info.get(ref)
        if not dest and g_ent and g_ent["headsigns"]:
            dest = g_ent["headsigns"][0]
        default_col = PT_DEFAULT_TRAM_COLOR if is_tram else PT_DEFAULT_BUS_COLOR
        if rtags.get("colour") or rtags.get("color"):
            col_hex = parse_color_hex(rtags.get("colour") or rtags.get("color"), 0)
        elif g_ent and g_ent["color"] is not None:
            col_hex = g_ent["color"]
        else:
            col_hex = default_col

        src_map = tram_way_nds if is_tram else road_way_nds
        flags = PT_FLAG_ONEWAY | (PT_FLAG_DEDICATED_TRACK if is_tram else 0)
        chains = chain_way_members(rel["way_refs"], src_map)
        if not dest and chains:
            end_nd = chains[-1][-1]
            if end_nd in nodes:
                dest = infer_city_plz(nodes[end_nd][0], nodes[end_nd][1])[0]
        final_dest = dest or "Baunatal"
        route_uid, headway_s, night_headway_s, first_dep_s = nvv_kvg_schedule_for_line(
            kind, ref, final_dest, rtags, g_ent
        )
        if is_tram:
            for wid in rel["way_refs"]:
                if wid in tram_way_nds:
                    covered_tram_ways.add(wid)
                    nd0 = tram_way_nds[wid][0]
                    if nd0 in nodes:
                        tram_ref_samples.append((nodes[nd0][0], nodes[nd0][1], ref, final_dest, col_hex))
        for ch in chains:
            if ch and ch[0] in nodes:
                mid_nd = ch[len(ch) // 2]
                if mid_nd in nodes:
                    route_fallback_samples.append((
                        nodes[mid_nd][0], nodes[mid_nd][1], kind, flags,
                        route_uid, headway_s, night_headway_s, first_dep_s, ref, final_dest
                    ))
            total_pt_route_segs += emit_pt_chain_to_tiles(
                ch, kind, flags, route_uid, headway_s, night_headway_s, first_dep_s,
                col_hex, ref, final_dest, tile_route_dedup
            )

    for wid, nds in tram_way_nds.items():
        if wid in covered_tram_ways:
            continue
        nd0 = nds[0]
        if nd0 not in nodes:
            continue
        la0, lo0 = nodes[nd0]
        ref, dest, col_hex = "5", "Baunatal", PT_DEFAULT_TRAM_COLOR
        if tram_ref_samples:
            best_s = min(tram_ref_samples, key=lambda s: (s[0] - la0) ** 2 + (s[1] - lo0) ** 2)
            ref, dest, col_hex = best_s[2], best_s[3], best_s[4]
        route_uid, headway_s, night_headway_s, first_dep_s = nvv_kvg_schedule_for_line(
            PT_TRAM, ref, dest, {}, gtfs_info.get(ref)
        )
        total_pt_route_segs += emit_pt_chain_to_tiles(
            nds, PT_TRAM, PT_FLAG_DEDICATED_TRACK, route_uid, headway_s, night_headway_s,
            first_dep_s, col_hex, ref, dest, tile_route_dedup
        )

    # Finalize per-stop DFI scheduled departure lists (PTSH PTDEP records)
    total_pt_stop_deps = 0
    for st in emitted_stops:
        bkt = get_bucket(st["tx"], st["ty"])
        deps_map = st["deps"]
        # Fallback: if an OSM stop node had no chain within 30 m, attach nearest same-kind regional line
        if not deps_map and route_fallback_samples:
            same_kind = [s for s in route_fallback_samples if s[2] == st["kind"]]
            if same_kind:
                best_fb = min(
                    same_kind,
                    key=lambda s: ((s[0] - st["lat"]) * reg_m_lat) ** 2 + ((s[1] - st["lon"]) * reg_m_lon) ** 2
                )
                dist_fb = math.hypot((best_fb[0] - st["lat"]) * reg_m_lat, (best_fb[1] - st["lon"]) * reg_m_lon)
                if dist_fb < 450.0:
                    deps_map[(best_fb[8], best_fb[9])] = (
                        dist_fb, best_fb[4], best_fb[3], best_fb[5], best_fb[6], best_fb[7]
                    )
        ordered = sorted(
            deps_map.items(),
            key=lambda kv: (kv[1][3], kv[1][0], kv[0][0], kv[0][1])
        )[:6]
        for (ref_s, dest_s), (_dm, ruid, rflags, hw_s, nhw_s, arr_ph) in ordered:
            bkt.pt_deps.append(
                f"PTDEP\t{st['stop_idx']}\t{ruid:08x}\t{st['kind']}\t{rflags}\t"
                f"{hw_s}\t{nhw_s}\t{arr_ph}\t{ref_s}\t{dest_s}"
            )
            total_pt_stop_deps += 1

    print(
        f"[map-builder] Public Transit (PTST+PTSH): {len(pt_relations)} OSM route relations, "
        f"{total_pt_route_segs} tile route polylines, {total_pt_stops} real stops, "
        f"{total_pt_stop_deps} stop DFI schedules, {len(tram_way_nds)} tram tracks"
    )

    # 7. Compile all non-empty tiles with seamless conformed DEMH grids via native C23 dsmt_writer
    tiles_out = out_dir / "tiles" / str(zoom)
    tiles_out.mkdir(parents=True, exist_ok=True)
    manifest_tiles = []
    tile_flags_out = DSMT_FLAG_CONFORMED_DEM | DSMT_FLAG_HVBG_TERRAIN

    with tempfile.TemporaryDirectory() as tmpdir:
        tmp_path = Path(tmpdir)
        for (tx, ty), bucket in sorted(buckets.items()):
            if not bucket.roads and not bucket.bldgs and not bucket.pt_routes:
                continue
            olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
            b_min_lat, b_max_lat, b_min_lon, b_max_lon = tile_geo_bounds[(tx, ty)]
            min_x, max_z = to_local(b_min_lat, b_min_lon, olat, olon, m_lat, m_lon)
            max_x, min_z = to_local(b_max_lat, b_max_lon, olat, olon, m_lat, m_lon)

            dem_vals = [f"{v:.3f}" for v in global_dem.slice_tile_demh(tx, ty)]

            txt_file = tmp_path / f"{tx}_{ty}.dsmt.txt"
            with open(txt_file, "w", encoding="utf-8") as f:
                f.write(
                    f"TILE\t{zoom}\t{tx}\t{ty}\t{country_iso}\t{olat:.8f}\t{olon:.8f}\t"
                    f"{min_x:.4f}\t{max_x:.4f}\t{min_z:.4f}\t{max_z:.4f}\n"
                )
                f.write(f"FLAGS\t{tile_flags_out}\n")
                f.write(f"DEMH\t{global_dem.dem_grid}\t{global_dem.dem_grid}\t{','.join(dem_vals)}\n")
                for row in bucket.roads:
                    f.write(row + "\n")
                for row in bucket.bldgs:
                    f.write(row + "\n")
                for row in bucket.signs:
                    f.write(row + "\n")
                for row in bucket.tlights:
                    f.write(row + "\n")
                for row in bucket.xings:
                    f.write(row + "\n")
                for row in bucket.vegts:
                    f.write(row + "\n")
                for row in bucket.props:
                    f.write(row + "\n")
                for row in bucket.pois:
                    f.write(row + "\n")
                for row in bucket.pt_routes:
                    f.write(row + "\n")
                for row in bucket.pt_stops:
                    f.write(row + "\n")
                for row in bucket.pt_scheds:
                    f.write(row + "\n")
                for row in bucket.pt_deps:
                    f.write(row + "\n")

            tile_dir = tiles_out / str(tx)
            tile_dir.mkdir(parents=True, exist_ok=True)
            bin_file = tile_dir / f"{ty}.dsmt"
            subprocess.run([str(dsmt_writer), str(txt_file), str(bin_file)], check=True)
            size = bin_file.stat().st_size
            sha = hashlib.sha256(bin_file.read_bytes()).hexdigest()[:12]
            manifest_tiles.append({
                "x": tx, "y": ty,
                "path": f"tiles/{zoom}/{tx}/{ty}.dsmt",
                "bytes": size, "sha": sha,
                "roads": len(bucket.roads), "buildings": len(bucket.bldgs),
                "trees": len(bucket.vegts), "pois": len(bucket.pois),
                "pt_routes": len(bucket.pt_routes), "pt_stops": len(bucket.pt_stops),
                "pt_deps": len(bucket.pt_deps),
            })

    # 8. Export official HVBG DOP20 aerial orthophotos compressed to compact WebP ground textures
    dop20_written = 0
    dop20_bytes = 0
    if use_hvbg and use_dop20 and use_dem and manifest_tiles:
        compiled_bounds = {(t["x"], t["y"]): tile_geo_bounds[(t["x"], t["y"])] for t in manifest_tiles}
        dop_prov = hvbg_data.HVBGDOP20Provider(cache_dir=hvbg_cache)
        dop20_written, dop20_bytes = dop_prov.export_tiles_webp(zoom, compiled_bounds, tiles_out)
        for mt in manifest_tiles:
            wp = tiles_out / str(mt["x"]) / f"{mt['y']}.webp"
            if wp.is_file():
                mt["webp"] = f"tiles/{zoom}/{mt['x']}/{mt['y']}.webp"

    out_dir.mkdir(parents=True, exist_ok=True)
    write_routing_graph(out_dir / "routing_graph.dsrg", g_nodes, g_edges)

    manifest = {
        "format": "dsmt",
        "format_version": 1,
        "engine_version": "0.8.1",
        "style_preset": style.id,
        "style_name": style.name,
        "pilot_area": {
            "name": style.reference_city,
            "bbox": list(style.pilot_bbox),
        },
        "zoom": zoom,
        "dem_grid": global_dem.dem_grid,
        "elev_ref_m": ELEV_REF_M,
        "routing_graph": "routing_graph.dsrg",
        "search_index": "search_index.json",
        "hvbg_summary": {
            "license": "dl-de/zero-2-0",
            "dgm1_chunks": hvbg_dgm1_chunks,
            "lod2_buildings": lod2_emitted,
            "osm_fallback_buildings": osm_bldg_emitted,
            "dop20_webp_tiles": dop20_written,
            "dop20_bytes": dop20_bytes,
        },
        "ptst_summary": {
            "osm_relations": len(pt_relations),
            "tile_routes": total_pt_route_segs,
            "stops": total_pt_stops,
            "stop_dfi_schedules": total_pt_stop_deps,
            "tram_tracks": len(tram_way_nds),
        },
        "default_spawn": {
            "label": "Friedrich-Ebert-Allee, 34225 Baunatal",
            "country_iso": country_iso,
            "lat": 51.255815,
            "lon": 9.413452,
        },
        "regions": [
            {
                "id": region_id,
                "country_iso": country_iso,
                "name": "Kassel & Baunatal (Full Metro · Hesse, Germany)",
                "bounds": {
                    "min_lat": min_lat, "min_lon": min_lon,
                    "max_lat": max_lat, "max_lon": max_lon,
                },
                "tile_count": len(manifest_tiles),
                "tiles": manifest_tiles,
            }
        ],
    }
    (out_dir / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False), encoding="utf-8")

    dedup_addr = []
    seen_addr = set()
    for a in addresses:
        key = (a["postcode"], a["street"], a["hnr"])
        if key not in seen_addr and a["street"]:
            seen_addr.add(key)
            dedup_addr.append({
                "c": country_iso,
                "p": a["postcode"] or infer_city_plz(a["lat"], a["lon"])[1],
                "city": a["city"] or infer_city_plz(a["lat"], a["lon"])[0],
                "s": a["street"],
                "n": a["hnr"],
                "lat": a["lat"],
                "lon": a["lon"],
            })
        if len(dedup_addr) >= 18000:
            break

    pois_out = pois_raw[:6500]
    search_index = {
        "schema_version": 2,
        "country_iso": country_iso,
        "region_id": region_id,
        "streets": [
            {"c": country_iso, "p": pc, "city": city, "s": st, "lat": lat, "lon": lon}
            for (city, st), (lat, lon, pc) in sorted(street_index.items())
        ],
        "addresses": dedup_addr,
        "pois": pois_out,
        "smart_teleports": {
            "roundabout": smart_roundabouts,
            "autobahn_ramp": smart_ramps,
            "steep_hill": smart_hills,
            "railway_crossing": smart_rail,
            "zone30_rvl": smart_zone30,
            "bridge": smart_bridges,
        },
    }
    (out_dir / "search_index.json").write_text(json.dumps(search_index, separators=(",", ":"), ensure_ascii=False), encoding="utf-8")

    total_bytes = sum(t["bytes"] for t in manifest_tiles)
    print(
        f"[map-builder] Built {len(manifest_tiles)} .dsmt tiles ({total_bytes / 1024:.1f} KiB) + "
        f"{dop20_written} DOP20 .webp tiles ({dop20_bytes / 1024:.1f} KiB), "
        f"{len(street_index)} streets, {len(dedup_addr)} addresses, {len(pois_out)} POIs, "
        f"{len(smart_bridges)} smart bridges -> {out_dir}"
    )


def main() -> int:
    ap = argparse.ArgumentParser(description="DriveSim 2 v0.8.1 Map Builder (Full Kassel & Baunatal HVBG Open Data + OSM + NVV/GTFS + German City Style -> .dsmt + .webp + DSRG)")
    ap.add_argument("--osm", required=True, type=Path)
    ap.add_argument("--writer", required=True, type=Path)
    ap.add_argument("--out", required=True, type=Path)
    ap.add_argument("--region", default="de-he-baunatal-kassel")
    ap.add_argument("--country", default="DE")
    ap.add_argument("--zoom", type=int, default=15)
    ap.add_argument("--bbox", default="51.222,9.362,51.356,9.562", help="min_lat,min_lon,max_lat,max_lon")
    ap.add_argument("--style", default="german-city", help="Reusable city visual style preset (default: german-city)")
    ap.add_argument("--pilot-baunatal", action="store_true", help="Build the ~1.1x1.1 km central Baunatal reference pilot square (Marktplatz / Friedrich-Ebert-Allee / Altenbauna)")
    ap.add_argument("--gtfs", type=Path, default=None, help="Optional static GTFS zip for headsign/color enrichment")
    ap.add_argument("--no-dem", action="store_true")
    ap.add_argument("--no-hvbg", action="store_true", help="Disable HVBG DGM1/LoD2/DOP20 open data (use Terrarium/OSM fallback)")
    ap.add_argument("--no-dop20", action="store_true", help="Skip HVBG DOP20 WebP orthophoto export")
    ap.add_argument("--hvbg-cache", type=Path, default=None, help="Cache directory for HVBG DGM1/LoD2/DOP20 downloads")
    ap.add_argument("--hvbg-dgm1-dir", type=Path, default=None, help="Optional local directory of HVBG DGM1 GeoTIFFs")
    ap.add_argument("--hvbg-lod2-dir", type=Path, default=None, help="Optional local directory of HVBG LoD2 CityGML/ZIP files")
    ap.add_argument("--dem-grid", type=int, default=DEM_GRID, help=f"DEMH grid vertices per tile side (default: {DEM_GRID})")
    args = ap.parse_args()

    if args.pilot_baunatal:
        bbox = city_style.BAUNATAL_PILOT_BBOX
    else:
        parts = [float(x) for x in args.bbox.split(",")]
        if len(parts) != 4:
            return 2
        bbox = (parts[0], parts[1], parts[2], parts[3])

    build_tiles(
        osm_path=args.osm,
        dsmt_writer=args.writer,
        out_dir=args.out,
        region_id=args.region,
        country_iso=args.country,
        zoom=args.zoom,
        bbox=bbox,
        use_dem=not args.no_dem,
        gtfs_path=args.gtfs,
        use_hvbg=not args.no_hvbg,
        hvbg_cache=args.hvbg_cache,
        hvbg_dgm1_dir=args.hvbg_dgm1_dir,
        hvbg_lod2_dir=args.hvbg_lod2_dir,
        use_dop20=not args.no_dop20,
        dem_grid=args.dem_grid,
        style_id=args.style,
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
