#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""DriveSim 2 v0.2.0 — OpenStreetMap + Terrarium DEM -> .dsmt v1 & routing graph builder.

Covers Baunatal <-> Kassel & surrounding North Hesse:
- Downloads open AWS Mapzen Terrarium DEM elevation tiles (z=12) for real hills/slopes
- Emits .dsmt v1 tiles with DEMH heightmaps, VEGT GPU-instanced trees/shrubs,
  PROP street lamps/Leitpfosten/Leitplanken, and 9-category POIS
- Builds rich global-hierarchy search_index.json (Country -> PLZ -> City -> Street -> HouseNumber + POIs)
- Detects real OSM Smart Training Teleports (roundabouts, autobahn ramps, steep hills >6%, rail crossings, Zone 30)
- Emits compact binary routing_graph.dsrg for pure C23 A* Route Advisor navigation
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
import urllib.request
import xml.etree.ElementTree as ET
import zipfile
from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path
from PIL import Image

ELEV_REF_M = 200.0
DEM_ZOOM = 12
DEM_GRID = 33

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

SURFACE_MAP = {
    "asphalt": 0, "paved": 0, "concrete": 0,
    "cobblestone": 1, "sett": 1,
    "paving_stones": 2,
    "gravel": 3, "unpaved": 3, "compacted": 3,
}

ROOF_MAP = {
    "flat": 0,
    "gabled": 1, "saltbox": 1, "skillion": 1,
    "hipped": 2, "half-hipped": 2, "gambrel": 2, "mansard": 2,
    "pyramidal": 3, "dome": 3,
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

# Public Transit (PTST chunk) constants matching src/map/dsmt_format.h
PT_BUS = 0
PT_TRAM = 1
PT_FLAG_DEDICATED_TRACK = 1 << 0
PT_FLAG_ONEWAY = 1 << 1
PT_DEFAULT_BUS_COLOR = 0x0A5699   # NVV blue
PT_DEFAULT_TRAM_COLOR = 0xF2BA16  # KVG yellow

BLDG_PALETTE = [
    0xECE6DC, 0xE5DDD0, 0xF0ECE4, 0xDFD5C4,
    0xD9CFC1, 0xE7D7C8, 0xDDE2E5, 0xECE5D2,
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
    """Fetches and seamlessly bilinearly samples open AWS Mapzen Terrarium elevation tiles (meters ASL)."""

    def __init__(self, zoom: int = DEM_ZOOM):
        self.zoom = zoom
        self.tiles: dict[tuple[int, int], tuple[int, int, bytes]] = {}
        self.tile_size = 256

    def prefetch_bbox(self, min_lat: float, min_lon: float, max_lat: float, max_lon: float) -> None:
        tx0, ty1 = geo_to_tile(min_lat, min_lon, self.zoom)
        tx1, ty0 = geo_to_tile(max_lat, max_lon, self.zoom)
        n_max = (1 << self.zoom) - 1
        # Include 1-tile ring around bbox so cross-tile bilinear interpolation has zero edge discontinuities.
        for tx in range(max(0, tx0 - 1), min(n_max, tx1 + 1) + 1):
            for ty in range(max(0, ty0 - 1), min(n_max, ty1 + 1) + 1):
                url = f"https://s3.amazonaws.com/elevation-tiles-prod/terrarium/{self.zoom}/{tx}/{ty}.png"
                try:
                    req = urllib.request.Request(url, headers={"User-Agent": "DriveSim2-MapBuilder/0.2.1"})
                    with urllib.request.urlopen(req, timeout=20) as resp:
                        raw = resp.read()
                    img = Image.open(io.BytesIO(raw)).convert("RGB")
                    self.tile_size = img.width
                    self.tiles[(tx, ty)] = (img.width, img.height, img.tobytes())
                    print(f"[map-builder] Fetched DEM tile {self.zoom}/{tx}/{ty} ({len(raw) // 1024} KiB)")
                except Exception as exc:
                    print(f"[map-builder] Warning: DEM fetch failed for {tx}/{ty}: {exc}", file=sys.stderr)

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
        idx = (py * w + px) * 3
        return (data[idx] * 256.0 + data[idx + 1] + data[idx + 2] / 256.0) - 32768.0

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
    return max(180, min(3600, secs if secs > 0 else default_s))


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
) -> None:
    min_lat, min_lon, max_lat, max_lon = bbox
    gtfs_info = load_gtfs_enrichment(gtfs_path)
    dem = TerrariumDEM(DEM_ZOOM)
    if use_dem:
        dem.prefetch_bbox(min_lat, min_lon, max_lat, max_lon)

    print(f"[map-builder] Parsing {osm_path} ...")
    (
        nodes, node_tags, roads, tram_ways, buildings, green_areas,
        pois_raw, addresses, rail_crossings, pt_stop_nodes, pt_relations
    ) = parse_osm_xml(osm_path)
    print(
        f"[map-builder] Loaded {len(nodes)} nodes, {len(roads)} roads, {len(tram_ways)} tram ways, "
        f"{len(pt_relations)} transit relations, {len(pt_stop_nodes)} transit stops, "
        f"{len(buildings)} buildings, {len(pois_raw)} POIs, {len(addresses)} addresses"
    )

    buckets: dict[tuple[int, int], TileBucket] = {}
    street_index: dict[tuple[str, str], tuple[float, float, str]] = {}  # (city, street) -> (lat, lon, postcode)
    node_approaches: dict[int, list[tuple[float, float, float, int, int]]] = defaultdict(list)

    tx_min, ty_max = geo_to_tile(min_lat, min_lon, zoom)
    tx_max, ty_min = geo_to_tile(max_lat, max_lon, zoom)

    def tile_in_region(tx: int, ty: int) -> bool:
        return tx_min <= tx <= tx_max and ty_min <= ty <= ty_max

    def get_bucket(tx: int, ty: int) -> TileBucket:
        key = (tx, ty)
        if key not in buckets:
            buckets[key] = TileBucket(tx=tx, ty=ty)
        return buckets[key]

    tile_origins: dict[tuple[int, int], tuple[float, float, float, float]] = {}
    for tx in range(tx_min, tx_max + 1):
        for ty in range(ty_min, ty_max + 1):
            olat, olon = tile_center(tx, ty, zoom)
            m_lat, m_lon = geo_origin_scales(olat)
            tile_origins[(tx, ty)] = (olat, olon, m_lat, m_lon)

    # Smart Training Teleport collectors
    smart_roundabouts: list[dict] = []
    smart_ramps: list[dict] = []
    smart_hills: list[dict] = []
    smart_zone30: list[dict] = []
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
        if lat < 51.280 and lon < 9.455:
            return "Baunatal", "34225"
        return "Kassel", "34117"

    # 1. Process Roads: Pass A — Parse OSM tags (full bridge=* & layer=*) and build abutment ramp graph
    parsed_roads: list[dict] = []
    node_bridge_clear: dict[int, float] = {}
    ground_adj: dict[int, list[tuple[int, float]]] = defaultdict(list)
    ground_nodes_set: set[int] = set()
    smart_bridges: list[dict] = []

    for r in roads:
        coords: list[tuple[float, float]] = []
        valid_nds: list[int] = []
        for nid in r["nds"]:
            if nid in nodes:
                coords.append(nodes[nid])
                valid_nds.append(nid)
        if len(coords) < 2:
            continue

        tags = r["tags"]
        hw = tags["highway"]
        rclass = ROAD_CLASS[hw]
        surf = SURFACE_MAP.get(tags.get("surface", "asphalt").lower(), 0)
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

        lane_w = 3.5 if rclass <= 3 else (3.1 if rclass <= 5 else 2.85)
        if rclass == 9:
            lane_w = 2.4
        width_m = max(3.2, min(28.0, parse_float(tags.get("width"), (lanes_fwd + lanes_bwd) * lane_w)))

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

        # Full OSM bridge=* (any value except "no"/"false"/"0") and signed layer=* support.
        bridge_val = tags.get("bridge", "").strip().lower()
        is_bridge_tag = bool(bridge_val) and bridge_val not in ("no", "false", "0")
        tunnel_val = tags.get("tunnel", "").strip().lower()
        is_tunnel = bool(tunnel_val) and tunnel_val not in ("no", "false", "0")
        layer = parse_signed_int(tags.get("layer"), 0)
        is_elevated = (is_bridge_tag or layer > 0) and not is_tunnel

        seg_lens: list[float] = []
        total_len = 0.0
        for i in range(len(coords) - 1):
            lat0, lon0 = coords[i]
            lat1, lon1 = coords[i + 1]
            m_lat_c, m_lon_c = geo_origin_scales(lat0)
            sd = math.hypot((lon1 - lon0) * m_lon_c, (lat1 - lat0) * m_lat_c)
            seg_lens.append(sd)
            total_len += sd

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
        has_urban_curb = rclass in (3, 4, 5, 6, 8) and not is_elevated
        if not is_elevated:
            if sw in ("both", "yes") or (sw == "" and has_urban_curb):
                flags |= FLAG_SIDEWALK_L | FLAG_SIDEWALK_R | FLAG_CURBS
            elif sw == "left":
                flags |= FLAG_SIDEWALK_L | FLAG_CURBS
            elif sw == "right":
                flags |= FLAG_SIDEWALK_R | FLAG_CURBS

        target_clear = 0.0
        if is_elevated:
            if layer >= 2:
                target_clear = 9.2
            elif layer >= 1:
                target_clear = 5.4
            elif total_len >= 38.0:
                target_clear = 5.2
            elif total_len >= 18.0:
                target_clear = 3.8
            else:
                target_clear = 2.2
            for nid in valid_nds:
                if target_clear > node_bridge_clear.get(nid, 0.0):
                    node_bridge_clear[nid] = target_clear
        elif not is_tunnel:
            for i in range(len(valid_nds) - 1):
                u, v = valid_nds[i], valid_nds[i + 1]
                sd = seg_lens[i]
                ground_nodes_set.add(u)
                ground_nodes_set.add(v)
                if sd >= 0.1:
                    ground_adj[u].append((v, sd))
                    ground_adj[v].append((u, sd))

        parsed_roads.append({
            "id": r["id"],
            "tags": tags,
            "hw": hw,
            "coords": coords,
            "nds": valid_nds,
            "seg_lens": seg_lens,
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
            "is_elevated": is_elevated,
            "is_tunnel": is_tunnel,
            "target_clear": target_clear,
            "name": sanitize_tab(tags.get("name")),
            "ref": sanitize_tab(tags.get("ref")),
        })

    # Pass B — Compute taut bridge deck elevations & propagate smooth cosine approach ramps along connected ground ways
    node_deck_y: dict[int, float] = {}
    for pr in parsed_roads:
        if not pr["is_elevated"]:
            continue
        coords = pr["coords"]
        nds = pr["nds"]
        seg_lens = pr["seg_lens"]
        total_len = pr["total_len"]
        base_dem = [dem.sample_rel_y(lat, lon) for (lat, lon) in coords]
        y_start = base_dem[0] + node_bridge_clear[nds[0]]
        y_end = base_dem[-1] + node_bridge_clear[nds[-1]]
        cum = 0.0
        raw_elevs: list[float] = []
        for i, nid in enumerate(nds):
            s = cum / max(total_len, 1e-3)
            deck_loc = base_dem[i] + node_bridge_clear[nid]
            if total_len <= 220.0:
                yi = max(deck_loc, y_start + (y_end - y_start) * s)
            else:
                yi = deck_loc
            raw_elevs.append(yi)
            if yi > node_deck_y.get(nid, -1e9):
                node_deck_y[nid] = yi
            if i < len(seg_lens):
                cum += seg_lens[i]
        pr["bridge_raw_elevs"] = raw_elevs

    # Multi-source Dijkstra from all bridge abutment nodes outward along connected ground roads (<= ~6.5% smooth grade).
    node_ramp_clear: dict[int, float] = {}
    pq: list[tuple[float, int, float, float]] = []
    for nid, clear in node_bridge_clear.items():
        if nid in ground_nodes_set:
            node_ramp_clear[nid] = clear
            budget = min(85.0, max(28.0, clear / 0.065))
            heapq.heappush(pq, (0.0, nid, clear, budget))

    while pq:
        dist_u, u, src_clear, budget = heapq.heappop(pq)
        for v, sd in ground_adj.get(u, ()):
            if v in node_bridge_clear:
                continue
            nd = dist_u + sd
            if nd < budget:
                c_v = src_clear * 0.5 * (1.0 + math.cos(math.pi * nd / budget))
                if c_v > node_ramp_clear.get(v, 0.0) + 0.02:
                    node_ramp_clear[v] = c_v
                    heapq.heappush(pq, (nd, v, src_clear, budget))

    # Record effective road elevation per OSM node for signals, signs & crossings on bridges/ramps.
    node_road_y: dict[int, float] = dict(node_deck_y)
    for nid, c_val in node_ramp_clear.items():
        if nid not in node_road_y and nid in nodes and c_val > 0.10:
            lat_n, lon_n = nodes[nid]
            node_road_y[nid] = dem.sample_rel_y(lat_n, lon_n) + c_val

    elevated_bridge_count = 0
    ramped_road_count = 0

    # Pass C — Emit subdivided 3D roads, routing graph, street furniture & smart teleports
    for pr in parsed_roads:
        coords = pr["coords"]
        valid_nds = pr["nds"]
        seg_lens = pr["seg_lens"]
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

        # Build final 3D (lat, lon, y) polyline with smooth subdivision on bridges and approach ramps.
        out_coords: list[tuple[float, float]] = []
        out_elevs: list[float] = []
        if is_elevated:
            elevated_bridge_count += 1
            raw_elevs = pr["bridge_raw_elevs"]
            min_clear = min(pr["target_clear"], 2.0)
            for i in range(len(coords) - 1):
                lat0, lon0 = coords[i]
                lat1, lon1 = coords[i + 1]
                y0 = node_deck_y.get(valid_nds[i], raw_elevs[i])
                y1 = node_deck_y.get(valid_nds[i + 1], raw_elevs[i + 1])
                sd = seg_lens[i]
                steps = max(1, int(math.ceil(sd / 10.0))) if sd > 12.0 else 1
                for si in range(steps):
                    f = si / steps
                    la = lat0 + (lat1 - lat0) * f
                    lo = lon0 + (lon1 - lon0) * f
                    yi = max(y0 + (y1 - y0) * f, dem.sample_rel_y(la, lo) + min_clear)
                    out_coords.append((la, lo))
                    out_elevs.append(yi)
            out_coords.append(coords[-1])
            out_elevs.append(node_deck_y.get(valid_nds[-1], raw_elevs[-1]))
        else:
            has_ramp = any(node_ramp_clear.get(nid, 0.0) > 0.08 for nid in valid_nds)
            if has_ramp and not pr["is_tunnel"]:
                flags |= FLAG_RAMP
                ramped_road_count += 1
                for i in range(len(coords) - 1):
                    u, v = valid_nds[i], valid_nds[i + 1]
                    lat0, lon0 = coords[i]
                    lat1, lon1 = coords[i + 1]
                    cu = node_ramp_clear.get(u, 0.0)
                    cv = node_ramp_clear.get(v, 0.0)
                    sd = seg_lens[i]
                    if cu > 0.05 or cv > 0.05:
                        steps = max(1, int(math.ceil(sd / 8.0)))
                        for si in range(steps):
                            f = si / steps
                            la = lat0 + (lat1 - lat0) * f
                            lo = lon0 + (lon1 - lon0) * f
                            if si == 0 and u in node_deck_y:
                                yi = node_deck_y[u]
                            else:
                                if cu > 0.05 and cv <= 0.05 and sd > 10.0:
                                    rlen = min(sd, min(85.0, max(25.0, cu / 0.065)))
                                    d_from_u = f * sd
                                    c_here = cu * 0.5 * (1.0 + math.cos(math.pi * d_from_u / rlen)) if d_from_u < rlen else 0.0
                                elif cv > 0.05 and cu <= 0.05 and sd > 10.0:
                                    rlen = min(sd, min(85.0, max(25.0, cv / 0.065)))
                                    d_from_v = (1.0 - f) * sd
                                    c_here = cv * 0.5 * (1.0 + math.cos(math.pi * d_from_v / rlen)) if d_from_v < rlen else 0.0
                                else:
                                    c_here = cu + (cv - cu) * f
                                yi = dem.sample_rel_y(la, lo) + c_here
                            out_coords.append((la, lo))
                            out_elevs.append(yi)
                    else:
                        out_coords.append((lat0, lon0))
                        out_elevs.append(dem.sample_rel_y(lat0, lon0))
                last_nid = valid_nds[-1]
                out_coords.append(coords[-1])
                if last_nid in node_deck_y:
                    out_elevs.append(node_deck_y[last_nid])
                else:
                    out_elevs.append(dem.sample_rel_y(coords[-1][0], coords[-1][1]) + node_ramp_clear.get(last_nid, 0.0))
            else:
                out_coords = coords
                out_elevs = [dem.sample_rel_y(lat, lon) for (lat, lon) in coords]

        # Street search index & Smart Teleport detection
        mid_i = len(out_coords) // 2
        mid_lat, mid_lon = out_coords[mid_i]
        city_guess, plz_guess = infer_city_plz(mid_lat, mid_lon)
        if name and (city_guess, name) not in street_index:
            street_index[(city_guess, name)] = (round(mid_lat, 6), round(mid_lon, 6), tags.get("addr:postcode", plz_guess))

        if roundabout and len(smart_roundabouts) < 30:
            smart_roundabouts.append({"lat": round(coords[0][0], 6), "lon": round(coords[0][1], 6), "label": name or f"Kreisverkehr ({city_guess})"})
        if hw == "motorway_link" and len(smart_ramps) < 25:
            smart_ramps.append({"lat": round(coords[0][0], 6), "lon": round(coords[0][1], 6), "label": ref or name or f"Autobahnauffahrt ({city_guess})"})
        if (is_zone30 or (rclass == 6 and speed == 30)) and name and len(smart_zone30) < 30 and (pr["id"] % 5 == 0):
            smart_zone30.append({"lat": round(mid_lat, 6), "lon": round(mid_lon, 6), "label": f"Zone 30 · {name} ({city_guess})"})
        if is_elevated and rclass <= 6 and pr["total_len"] >= 25.0 and len(smart_bridges) < 25:
            smart_bridges.append({"lat": round(mid_lat, 6), "lon": round(mid_lon, 6), "label": name or ref or f"Brücke ({city_guess})"})

        # Add to drivable routing graph & check real terrain steep hills (>6% slope)
        if rclass <= 8:
            g_flags = 1 if roundabout else 0
            raw_dem = [dem.sample_rel_y(lat, lon) for (lat, lon) in coords]
            for i in range(len(valid_nds) - 1):
                lat0, lon0 = coords[i]
                lat1, lon1 = coords[i + 1]
                seg_d = seg_lens[i]
                if seg_d < 0.2:
                    continue
                u = get_gnode(valid_nds[i], lat0, lon0)
                v = get_gnode(valid_nds[i + 1], lat1, lon1)
                g_edges.append((u, v, seg_d, speed, g_flags, rclass, name or ref))
                if not oneway:
                    g_edges.append((v, u, seg_d, speed, g_flags, rclass, name or ref))
                if not is_elevated and seg_d >= 18.0 and len(smart_hills) < 25:
                    grade = abs(raw_dem[i + 1] - raw_dem[i]) / seg_d
                    if 0.06 <= grade <= 0.22:
                        smart_hills.append({
                            "lat": round(0.5 * (lat0 + lat1), 6),
                            "lon": round(0.5 * (lon0 + lon1), 6),
                            "label": f"{int(round(grade * 100))}% · {name or city_guess}",
                        })

        # Node approaches for signal/sign orientation
        for i in range(len(valid_nds)):
            nid = valid_nds[i]
            lat_c, lon_c = coords[i]
            m_lat_c, m_lon_c = geo_origin_scales(lat_c)
            if i > 0:
                lat_p, lon_p = coords[i - 1]
                dx = (lon_c - lon_p) * m_lon_c
                dz = -(lat_c - lat_p) * m_lat_c
                ln = math.hypot(dx, dz)
                if ln > 0.5:
                    node_approaches[nid].append((dx / ln, dz / ln, width_m, rclass, speed))
            if i + 1 < len(valid_nds) and not oneway:
                lat_n, lon_n = coords[i + 1]
                dx = (lon_c - lon_n) * m_lon_c
                dz = -(lat_c - lat_n) * m_lat_c
                ln = math.hypot(dx, dz)
                if ln > 0.5:
                    node_approaches[nid].append((dx / ln, dz / ln, width_m, rclass, speed))

        touched_tiles: set[tuple[int, int]] = set()
        for lat, lon in out_coords:
            tx, ty = geo_to_tile(lat, lon, zoom)
            if tile_in_region(tx, ty):
                touched_tiles.add((tx, ty))

        for tx, ty in touched_tiles:
            olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
            local_pts = []
            for (lat, lon), el in zip(out_coords, out_elevs):
                lx, lz = to_local(lat, lon, olat, olon, m_lat, m_lon)
                local_pts.append((lx, el, lz))
            pts_str = ";".join(f"{x:.2f},{y:.3f},{z:.2f}" for (x, y, z) in local_pts)
            line = (
                f"ROAD\t{pr['id']}\t{rclass}\t{surf}\t{lanes_fwd}\t{lanes_bwd}\t"
                f"{speed}\t{flags}\t{width_m:.2f}\t{name}\t{ref}\t{len(local_pts)}\t{pts_str}"
            )
            bucket = get_bucket(tx, ty)
            bucket.roads.append(line)

            # Procedural German roadside props (Laternen, Leitpfosten, Leitplanken) & avenue trees
            dist_acc = 0.0
            next_lamp = 18.0
            next_post = 25.0
            next_tree = 22.0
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

                # Urban street lamps every 34m on lit urban roads (sit on bridge deck when elevated)
                if (flags & FLAG_LIT) and rclass in (3, 4, 5, 6):
                    lamp_off = (width_m * 0.5 + 0.35) if is_elevated else (width_m * 0.5 + 1.35)
                    while next_lamp < dist_acc + slen:
                        t = (next_lamp - dist_acc) / slen
                        px = x0 + dx * t + rx * lamp_off
                        py = y0 + dy * t
                        pz = z0 + dz * t + rz * lamp_off
                        if abs(px) < 385.0 and abs(pz) < 385.0:
                            bucket.props.append(f"PROP\t{px:.2f}\t{py:.2f}\t{pz:.2f}\t{seg_yaw:.3f}\t0")
                        next_lamp += 34.0

                # Leitpfosten every 50m on non-bridge rural highways/primary/secondary/trunk roads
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

                # Leitplanken (guardrails) on ground motorways/trunks (bridges render integrated 3D concrete parapets & railings)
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

                # Sparse street trees along non-bridge wide boulevards/secondary/tertiary roads
                if not is_elevated and (flags & FLAG_RAMP) == 0 and rclass in (3, 4, 5) and len(bucket.vegts) < 280:
                    while next_tree < dist_acc + slen:
                        t = (next_tree - dist_acc) / slen
                        px = x0 + dx * t - rx * (width_m * 0.5 + 2.8)
                        py = y0 + dy * t
                        pz = z0 + dz * t - rz * (width_m * 0.5 + 2.8)
                        if abs(px) < 380.0 and abs(pz) < 380.0:
                            sc = 0.85 + ((pr["id"] + int(next_tree)) % 35) * 0.01
                            bucket.vegts.append(f"VEGT\t{px:.2f}\t{py:.2f}\t{pz:.2f}\t{sc:.2f}\t{(next_tree * 0.7) % 6.28:.2f}\t3")
                        next_tree += 38.0

                dist_acc += slen

            # Synthesize German StVO signs at key road entries
            if not is_elevated and len(local_pts) >= 2 and rclass in (3, 4, 5, 6, 7):
                x0, y0, z0 = local_pts[0]
                x1, _, z1 = local_pts[1]
                dx, dz = x1 - x0, z1 - z0
                seg_len = math.hypot(dx, dz)
                if seg_len > 14.0 and abs(x0) < 385.0 and abs(z0) < 385.0:
                    ux, uz = dx / seg_len, dz / seg_len
                    rx, rz = -uz, ux
                    sx = x0 + ux * 6.0 + rx * (width_m * 0.5 + 1.1)
                    sz = z0 + uz * 6.0 + rz * (width_m * 0.5 + 1.1)
                    face_yaw = heading_yaw_from_vec(-ux, -uz)
                    if rclass == 7:
                        bucket.signs.append(f"SIGN\t{sx:.2f}\t{y0:.2f}\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_LIVING_STREET}\t7\t1\tDE:325.1")
                    elif roundabout:
                        bucket.signs.append(f"SIGN\t{sx:.2f}\t{y0:.2f}\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_ROUNDABOUT}\t0\t1\tDE:215")
                    elif speed in (30, 50, 70) and (pr["id"] % 3 == 0):
                        skind = SIGN_ZONE_30 if (speed == 30 and rclass == 6) else SIGN_SPEED_LIMIT
                        scode = "DE:274.1" if skind == SIGN_ZONE_30 else f"DE:274-{speed}"
                        bucket.signs.append(f"SIGN\t{sx:.2f}\t{y0:.2f}\t{sz:.2f}\t{face_yaw:.4f}\t{skind}\t{speed}\t1\t{scode}")
                    elif rclass in (3, 4) and (pr["id"] % 4 == 0):
                        bucket.signs.append(f"SIGN\t{sx:.2f}\t{y0:.2f}\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_PRIORITY}\t0\t1\tDE:306")

    print(f"[map-builder] Bridges/elevated ways: {elevated_bridge_count}, ramped approach ways: {ramped_road_count}")

    # 2. Buildings with real DEM base_y & roof:shape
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
        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        local_pts = [to_local(lat, lon, olat, olon, m_lat, m_lon) for (lat, lon) in coords]
        if polygon_signed_area(local_pts) < 0.0:
            local_pts.reverse()

        base_y = min(dem.sample_rel_y(lat, lon) for (lat, lon) in coords) - 0.6
        tags = b["tags"]
        levels = parse_int(tags.get("building:levels"), 0)
        height = parse_float(tags.get("height"), 0.0)
        btype_str = tags.get("building", "yes").lower()
        if levels <= 0:
            if btype_str in ("garage", "garages", "shed", "hut", "carport"):
                levels = 1
            elif btype_str in ("apartments", "commercial", "retail", "office", "public", "civic", "school"):
                levels = 3
            else:
                levels = 2
        if height <= 0.5:
            height = levels * 3.1 + (1.2 if levels >= 2 else 0.4)
        height = max(2.6, min(48.0, height))

        # Default to classic German gabled/hipped roofs on residential 1-3 story houses
        default_roof = 1 if (levels <= 3 and btype_str not in ("garage", "garages", "industrial", "warehouse", "retail")) else 0
        roof = ROOF_MAP.get(tags.get("roof:shape", "").lower(), default_roof)
        color_rgb = parse_color_hex(tags.get("building:colour"), b["id"])
        name = sanitize_tab(tags.get("name"))
        pts_str = ";".join(f"{x:.2f},{z:.2f}" for (x, z) in local_pts)
        get_bucket(tx, ty).bldgs.append(
            f"BLDG\t{base_y:.2f}\t{height:.2f}\t{min(255, levels)}\t{roof}\t0\t{color_rgb:06x}\t{name}\t{len(local_pts)}\t{pts_str}"
        )

    # 3. Vegetation (explicit OSM natural=tree nodes + forest/park polygon scatter)
    for nid, tags in node_tags.items():
        if tags.get("natural") == "tree" and nid in nodes:
            lat, lon = nodes[nid]
            tx, ty = geo_to_tile(lat, lon, zoom)
            if not tile_in_region(tx, ty):
                continue
            olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
            lx, lz = to_local(lat, lon, olat, olon, m_lat, m_lon)
            ly = dem.sample_rel_y(lat, lon)
            leaf = tags.get("leaf_type", "")
            kind = 1 if leaf == "needleleaved" else 0
            scale = 0.85 + (nid % 45) * 0.012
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
                    py = dem.sample_rel_y(plat, plon)
                    kind = (1 if (seed % 3 == 0) else 0) if is_forest else (2 if (seed % 3 == 0) else 0)
                    scale = 0.8 + ((seed >> 8) % 55) * 0.012
                    yaw = ((seed >> 16) % 628) * 0.01
                    bucket.vegts.append(f"VEGT\t{jx:.2f}\t{py:.2f}\t{jz:.2f}\t{scale:.2f}\t{yaw:.2f}\t{kind}")
                    added += 1
                gz += step
            gx += step

    # 4. Traffic Signals (grouped per intersection, DEM height)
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
        ny = node_road_y.get(nid, dem.sample_rel_y(lat, lon))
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

    # 5. Explicit Signs & Crossings
    for nid, tags in node_tags.items():
        if nid not in nodes:
            continue
        lat, lon = nodes[nid]
        tx, ty = geo_to_tile(lat, lon, zoom)
        if not tile_in_region(tx, ty):
            continue
        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        nx, nz = to_local(lat, lon, olat, olon, m_lat, m_lon)
        ny = node_road_y.get(nid, dem.sample_rel_y(lat, lon))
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
            get_bucket(tx, ty).xings.append(f"XING\t{nx:.2f}\t{ny:.2f}\t{nz:.2f}\t{heading_yaw_from_vec(ux, uz):.4f}\t{rw:.2f}\t{0 if is_zebra else 1}")
            if is_zebra:
                get_bucket(tx, ty).signs.append(f"SIGN\t{nx - ux * 3.5 + rx * (rw * 0.5 + 1.0):.2f}\t{ny:.2f}\t{nz - uz * 3.5 + rz * (rw * 0.5 + 1.0):.2f}\t{face_yaw:.4f}\t{SIGN_ZEBRA}\t0\t0\tDE:350")
        elif "274" in tsign:
            spd = parse_int(tsign.split("274")[-1], 50)
            if spd not in (10, 20, 30, 40, 50, 60, 70, 80, 100, 120):
                spd = 50
            get_bucket(tx, ty).signs.append(f"SIGN\t{nx + rx * (rw * 0.5 + 1.0):.2f}\t{ny:.2f}\t{nz + rz * (rw * 0.5 + 1.0):.2f}\t{face_yaw:.4f}\t{SIGN_SPEED_LIMIT}\t{spd}\t0\tDE:274-{spd}")
        elif "306" in tsign:
            get_bucket(tx, ty).signs.append(f"SIGN\t{nx + rx * (rw * 0.5 + 1.0):.2f}\t{ny:.2f}\t{nz + rz * (rw * 0.5 + 1.0):.2f}\t{face_yaw:.4f}\t{SIGN_PRIORITY}\t0\t0\tDE:306")

    # 6. Categorized POIs into tiles
    for po in pois_raw:
        tx, ty = geo_to_tile(po["lat"], po["lon"], zoom)
        if not tile_in_region(tx, ty):
            continue
        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        lx, lz = to_local(po["lat"], po["lon"], olat, olon, m_lat, m_lon)
        ly = dem.sample_rel_y(po["lat"], po["lon"])
        get_bucket(tx, ty).pois.append(f"POIS\t{lx:.2f}\t{ly:.2f}\t{lz:.2f}\t{po['cat']}\t{po['name']}")

    # 6b. Real Public Transit (PTST chunk): OSM route=tram / route=bus relations, railway=tram tracks & real Haltestellen
    road_way_nds: dict[int, list[int]] = {pr["id"]: pr["nds"] for pr in parsed_roads}
    tram_way_nds: dict[int, list[int]] = {}
    tram_node_y: dict[int, float] = {}
    for tw in tram_ways:
        valid = [nid for nid in tw["nds"] if nid in nodes]
        if len(valid) < 2:
            continue
        tram_way_nds[tw["id"]] = valid
        ttags = tw["tags"]
        bval = ttags.get("bridge", "").strip().lower()
        tlayer = parse_signed_int(ttags.get("layer"), 0)
        is_t_bridge = (bool(bval) and bval not in ("no", "false", "0")) or tlayer > 0
        for nid in valid:
            if nid in node_road_y:
                tram_node_y[nid] = node_road_y[nid]
            elif nid not in tram_node_y:
                lat_n, lon_n = nodes[nid]
                tram_node_y[nid] = dem.sample_rel_y(lat_n, lon_n) + (4.8 if is_t_bridge else 0.0)

    def node_pt_elev(nid: int, is_tram: bool) -> float:
        if is_tram and nid in tram_node_y:
            return tram_node_y[nid]
        if nid in node_road_y:
            return node_road_y[nid]
        lat_n, lon_n = nodes[nid]
        return dem.sample_rel_y(lat_n, lon_n)

    def emit_pt_chain_to_tiles(
        chain_nds: list[int],
        kind: int,
        flags: int,
        headway_s: int,
        color_rgb: int,
        ref: str,
        dest: str,
        tile_route_dedup: dict[tuple[int, int], set],
    ) -> int:
        # Build 3D geo polyline with gentle subdivision so bridge/hill elevation follows smoothly
        pts_geo: list[tuple[float, float, float]] = []
        for i in range(len(chain_nds) - 1):
            u, v = chain_nds[i], chain_nds[i + 1]
            if u not in nodes or v not in nodes:
                continue
            lat0, lon0 = nodes[u]
            lat1, lon1 = nodes[v]
            y0 = node_pt_elev(u, kind == PT_TRAM)
            y1 = node_pt_elev(v, kind == PT_TRAM)
            m_lat_c, m_lon_c = geo_origin_scales(lat0)
            sd = math.hypot((lon1 - lon0) * m_lon_c, (lat1 - lat0) * m_lat_c)
            steps = max(1, int(math.ceil(sd / 32.0))) if sd > 36.0 else 1
            for si in range(steps):
                f = si / steps
                la = lat0 + (lat1 - lat0) * f
                lo = lon0 + (lon1 - lon0) * f
                yi = y0 + (y1 - y0) * f if (u in node_road_y or v in node_road_y or u in tram_node_y or v in tram_node_y) else dem.sample_rel_y(la, lo)
                pts_geo.append((la, lo, yi))
        last_n = chain_nds[-1]
        if last_n in nodes:
            la, lo = nodes[last_n]
            pts_geo.append((la, lo, node_pt_elev(last_n, kind == PT_TRAM)))
        if len(pts_geo) < 2:
            return 0

        touched: set[tuple[int, int]] = set()
        for la, lo, _ in pts_geo:
            tx, ty = geo_to_tile(la, lo, zoom)
            if tile_in_region(tx, ty):
                touched.add((tx, ty))

        emitted = 0
        for tx, ty in touched:
            bucket = get_bucket(tx, ty)
            if len(bucket.pt_routes) >= 42:
                continue
            olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
            # Slice continuous local sub-chains within tile + 55m overlap margin for seamless tile transitions
            sub_chains: list[list[tuple[float, float, float]]] = []
            cur_sub: list[tuple[float, float, float]] = []
            for la, lo, yv in pts_geo:
                lx, lz = to_local(la, lo, olat, olon, m_lat, m_lon)
                if abs(lx) <= 445.0 and abs(lz) <= 445.0:
                    cur_sub.append((lx, yv, lz))
                else:
                    if len(cur_sub) >= 2:
                        sub_chains.append(cur_sub)
                    cur_sub = []
            if len(cur_sub) >= 2:
                sub_chains.append(cur_sub)

            seen_set = tile_route_dedup.setdefault((tx, ty), set())
            for sc in sub_chains:
                # Skip ultra-short stubs (< 14m)
                clen = sum(math.hypot(sc[i + 1][0] - sc[i][0], sc[i + 1][2] - sc[i][2]) for i in range(len(sc) - 1))
                if clen < 14.0:
                    continue
                dkey = (
                    kind, ref, dest,
                    int(round(sc[0][0] / 20.0)), int(round(sc[0][2] / 20.0)),
                    int(round(sc[-1][0] / 20.0)), int(round(sc[-1][2] / 20.0)),
                )
                if dkey in seen_set:
                    continue
                seen_set.add(dkey)
                pts_str = ";".join(f"{x:.2f},{y:.3f},{z:.2f}" for (x, y, z) in sc)
                bucket.pt_routes.append(
                    f"PTROUTE\t{kind}\t{flags}\t{headway_s}\t{color_rgb:06x}\t{ref}\t{dest}\t{len(sc)}\t{pts_str}"
                )
                emitted += 1
        return emitted

    tile_route_dedup: dict[tuple[int, int], set] = {}
    covered_tram_ways: set[int] = set()
    total_pt_route_segs = 0
    tram_ref_samples: list[tuple[float, float, str, str, int]] = []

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
        headway_s = parse_interval_seconds(rtags.get("interval"), 600 if is_tram else 900)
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
        if is_tram:
            for wid in rel["way_refs"]:
                if wid in tram_way_nds:
                    covered_tram_ways.add(wid)
                    nd0 = tram_way_nds[wid][0]
                    if nd0 in nodes:
                        tram_ref_samples.append((nodes[nd0][0], nodes[nd0][1], ref, dest or "Baunatal", col_hex))
        for ch in chains:
            total_pt_route_segs += emit_pt_chain_to_tiles(
                ch, kind, flags, headway_s, col_hex, ref, dest or "Baunatal", tile_route_dedup
            )

    # Ensure every real railway=tram way in the region gets steel rails + real KVG line metadata even if relation was clipped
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
        total_pt_route_segs += emit_pt_chain_to_tiles(
            nds, PT_TRAM, PT_FLAG_DEDICATED_TRACK, 600, col_hex, ref, dest, tile_route_dedup
        )

    # Emit deduplicated real OSM Haltestellen (bus & tram stops) into tiles
    tile_stop_pts: dict[tuple[int, int, int], list[tuple[float, float]]] = defaultdict(list)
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
        ly = node_pt_elev(sn["nid"], sn["kind"] == PT_TRAM) if sn["nid"] in nodes else dem.sample_rel_y(lat, lon)
        approaches = node_approaches.get(sn["nid"], [])
        yaw = heading_yaw_from_vec(approaches[0][0], approaches[0][1]) if approaches else 0.0
        get_bucket(tx, ty).pt_stops.append(
            f"PTSTOP\t{lx:.2f}\t{ly:.2f}\t{lz:.2f}\t{yaw:.3f}\t{sn['kind']}\t{sn['shelter']}\t{sn['name']}"
        )
        total_pt_stops += 1

    print(
        f"[map-builder] Public Transit (PTST): {len(pt_relations)} OSM route relations, "
        f"{total_pt_route_segs} tile route polylines, {total_pt_stops} real stops, {len(tram_way_nds)} tram tracks"
    )

    # 7. Compile all non-empty tiles with 33x33 seamless DEMH heightmap grids via native C23 dsmt_writer
    tiles_out = out_dir / "tiles" / str(zoom)
    tiles_out.mkdir(parents=True, exist_ok=True)
    manifest_tiles = []

    with tempfile.TemporaryDirectory() as tmpdir:
        tmp_path = Path(tmpdir)
        for (tx, ty), bucket in sorted(buckets.items()):
            if not bucket.roads and not bucket.bldgs and not bucket.pt_routes:
                continue
            olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
            b_min_lat, b_max_lat, b_min_lon, b_max_lon = tile_bounds(tx, ty, zoom)
            min_x, max_z = to_local(b_min_lat, b_min_lon, olat, olon, m_lat, m_lon)
            max_x, min_z = to_local(b_max_lat, b_max_lon, olat, olon, m_lat, m_lon)

            # Build 33x33 seamless DEMH grid spanning [min_x..max_x] x [min_z..max_z]
            dem_vals = []
            for iz in range(DEM_GRID):
                fz = iz / (DEM_GRID - 1)
                # min_z is max_lat (North), max_z is min_lat (South)
                lat = b_max_lat + (b_min_lat - b_max_lat) * fz
                for ix in range(DEM_GRID):
                    fx = ix / (DEM_GRID - 1)
                    lon = b_min_lon + (b_max_lon - b_min_lon) * fx
                    dem_vals.append(f"{dem.sample_rel_y(lat, lon):.3f}")

            txt_file = tmp_path / f"{tx}_{ty}.dsmt.txt"
            with open(txt_file, "w", encoding="utf-8") as f:
                f.write(
                    f"TILE\t{zoom}\t{tx}\t{ty}\t{country_iso}\t{olat:.8f}\t{olon:.8f}\t"
                    f"{min_x:.4f}\t{max_x:.4f}\t{min_z:.4f}\t{max_z:.4f}\n"
                )
                f.write(f"DEMH\t{DEM_GRID}\t{DEM_GRID}\t{','.join(dem_vals)}\n")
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
            })

    out_dir.mkdir(parents=True, exist_ok=True)
    write_routing_graph(out_dir / "routing_graph.dsrg", g_nodes, g_edges)

    manifest = {
        "format": "dsmt",
        "format_version": 1,
        "engine_version": "0.6.0",
        "zoom": zoom,
        "elev_ref_m": ELEV_REF_M,
        "routing_graph": "routing_graph.dsrg",
        "search_index": "search_index.json",
        "ptst_summary": {
            "osm_relations": len(pt_relations),
            "tile_routes": total_pt_route_segs,
            "stops": total_pt_stops,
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
                "name": "Baunatal & Kassel (Hesse, Germany)",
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

    # Compact search_index.json with streets, sampled house addresses, categorized POIs & smart teleports
    # Keep total JSON crisp (~1-2 MB, fast to load in browser!)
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
        if len(dedup_addr) >= 8000:
            break

    search_index = {
        "schema_version": 2,
        "country_iso": country_iso,
        "region_id": region_id,
        "streets": [
            {"c": country_iso, "p": pc, "city": city, "s": st, "lat": lat, "lon": lon}
            for (city, st), (lat, lon, pc) in sorted(street_index.items())
        ],
        "addresses": dedup_addr,
        "pois": pois_raw[:2500],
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
        f"[map-builder] Built {len(manifest_tiles)} .dsmt tiles ({total_bytes / 1024:.1f} KiB), "
        f"{len(street_index)} streets, {len(dedup_addr)} addresses, {len(pois_raw[:2500])} POIs, "
        f"{len(smart_bridges)} smart bridges -> {out_dir}"
    )


def main() -> int:
    ap = argparse.ArgumentParser(description="DriveSim 2 v0.6.0 Map Builder (OSM + GTFS + DEM -> .dsmt + DSRG)")
    ap.add_argument("--osm", required=True, type=Path)
    ap.add_argument("--writer", required=True, type=Path)
    ap.add_argument("--out", required=True, type=Path)
    ap.add_argument("--region", default="de-he-baunatal-kassel")
    ap.add_argument("--country", default="DE")
    ap.add_argument("--zoom", type=int, default=15)
    ap.add_argument("--bbox", default="51.235,9.380,51.335,9.530", help="min_lat,min_lon,max_lat,max_lon")
    ap.add_argument("--gtfs", type=Path, default=None, help="Optional static GTFS zip for headsign/color enrichment")
    ap.add_argument("--no-dem", action="store_true")
    args = ap.parse_args()

    parts = [float(x) for x in args.bbox.split(",")]
    if len(parts) != 4:
        return 2

    build_tiles(
        osm_path=args.osm,
        dsmt_writer=args.writer,
        out_dir=args.out,
        region_id=args.region,
        country_iso=args.country,
        zoom=args.zoom,
        bbox=(parts[0], parts[1], parts[2], parts[3]),
        use_dem=not args.no_dem,
        gtfs_path=args.gtfs,
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
