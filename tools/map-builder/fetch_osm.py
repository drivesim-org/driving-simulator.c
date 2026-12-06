#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""DriveSim 2: Your Streets — OpenStreetMap -> .dsmt v1 tile pipeline.

Parses an OpenStreetMap XML extract (typically clipped from Geofabrik
hessen-latest.osm.pbf via `osmium extract`), buckets real roads, buildings,
German traffic signs, synchronized traffic signals, and crossings into global
Slippy Map tiles (z=15), compiles binary .dsmt tiles via the native C23
`dsmt_writer` binary, and writes `manifest.json` + `search_index.json`.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path

# Road classes matching src/map/dsmt_format.h
ROAD_CLASS = {
    "motorway": 1,
    "motorway_link": 1,
    "trunk": 2,
    "trunk_link": 2,
    "primary": 3,
    "primary_link": 3,
    "secondary": 4,
    "secondary_link": 4,
    "tertiary": 5,
    "tertiary_link": 5,
    "residential": 6,
    "living_street": 7,
    "unclassified": 8,
    "service": 9,
    "pedestrian": 10,
}

SURFACE_MAP = {
    "asphalt": 0,
    "paved": 0,
    "concrete": 0,
    "cobblestone": 1,
    "sett": 1,
    "paving_stones": 2,
    "gravel": 3,
    "unpaved": 3,
    "compacted": 3,
}

ROOF_MAP = {
    "flat": 0,
    "gabled": 1,
    "hipped": 2,
    "half-hipped": 2,
    "pyramidal": 3,
}

# Flags matching ds_road_flags_t
FLAG_ONEWAY = 1 << 0
FLAG_ROUNDABOUT = 1 << 1
FLAG_BRIDGE = 1 << 2
FLAG_TUNNEL = 1 << 3
FLAG_SIDEWALK_L = 1 << 4
FLAG_SIDEWALK_R = 1 << 5
FLAG_CURBS = 1 << 6
FLAG_PRIORITY = 1 << 7
FLAG_LIT = 1 << 8

# Sign kinds matching ds_sign_kind_t
SIGN_GENERIC = 0
SIGN_STOP = 1
SIGN_GIVE_WAY = 2
SIGN_PRIORITY = 3
SIGN_SPEED_LIMIT = 4
SIGN_ZONE_30 = 5
SIGN_LIVING_STREET = 6
SIGN_ZEBRA = 7
SIGN_ROUNDABOUT = 8
SIGN_ONEWAY = 9
SIGN_NO_ENTRY = 10
SIGN_TOWN_SIGN = 11

# German architectural plaster/brick tones for warm realistic buildings
BLDG_PALETTE = [
    0xECE6DC,
    0xE4DDD1,
    0xEFECE6,
    0xDFD5C5,
    0xD8CFC2,
    0xE7D7C9,
    0xD5DCE0,
    0xEAE4D3,
]


def geo_to_tile(lat: float, lon: float, zoom: int) -> tuple[int, int]:
    lat = max(-85.0511287798, min(85.0511287798, lat))
    lat_rad = math.radians(lat)
    n = 1 << zoom
    tx = int(math.floor(((lon + 180.0) / 360.0) * n))
    ty = int(math.floor((1.0 - math.asinh(math.tan(lat_rad)) / math.pi) * 0.5 * n))
    return max(0, min(n - 1, tx)), max(0, min(n - 1, ty))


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
    x = (lon - olon) * m_lon
    z = -(lat - olat) * m_lat
    return x, z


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
            "white": 0xF2EFEA,
            "grey": 0xC8CDD2,
            "gray": 0xC8CDD2,
            "beige": 0xE6DAC3,
            "yellow": 0xEEDCA8,
            "red": 0xC97A63,
            "brown": 0xA88B73,
            "orange": 0xDF9E6E,
            "cream": 0xEFE7D6,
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


def parse_osm_xml(osm_path: Path):
    nodes: dict[int, tuple[float, float]] = {}
    node_tags: dict[int, dict[str, str]] = {}
    roads: list[dict] = []
    buildings: list[dict] = []
    pois: list[dict] = []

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
                if any(k in tags for k in ("amenity", "shop", "leisure", "tourism")) and "name" in tags:
                    pois.append({
                        "name": tags["name"],
                        "lat": round(lat, 6),
                        "lon": round(lon, 6),
                        "category": tags.get("amenity") or tags.get("shop") or tags.get("leisure") or tags.get("tourism", ""),
                    })
            elem.clear()
        elif tag_name == "way":
            wid = int(elem.attrib["id"])
            nds = [int(nd.attrib["ref"]) for nd in elem.findall("nd")]
            tags = {t.attrib["k"]: t.attrib["v"] for t in elem.findall("tag")}
            hw = tags.get("highway")
            if hw in ROAD_CLASS and len(nds) >= 2:
                roads.append({"id": wid, "nds": nds, "tags": tags})
            elif "building" in tags and len(nds) >= 4:
                buildings.append({"id": wid, "nds": nds, "tags": tags})
            elem.clear()
        elif tag_name == "relation":
            elem.clear()

    return nodes, node_tags, roads, buildings, pois


@dataclass
class TileBucket:
    tx: int
    ty: int
    roads: list[str] = field(default_factory=list)
    bldgs: list[str] = field(default_factory=list)
    signs: list[str] = field(default_factory=list)
    tlights: list[str] = field(default_factory=list)
    xings: list[str] = field(default_factory=list)


def heading_yaw_from_vec(dx: float, dz: float) -> float:
    # Yaw angle in radians in OpenGL ENU (+X East, -Z North):
    # yaw=0 faces -Z (North), yaw=+pi/2 faces +X (East).
    return math.atan2(dx, -dz)


def build_tiles(
    osm_path: Path,
    dsmt_writer: Path,
    out_dir: Path,
    region_id: str,
    country_iso: str,
    zoom: int,
    bbox: tuple[float, float, float, float],
) -> None:
    min_lat, min_lon, max_lat, max_lon = bbox
    print(f"[map-builder] Parsing {osm_path} ...")
    nodes, node_tags, roads, buildings, pois = parse_osm_xml(osm_path)
    print(f"[map-builder] Loaded {len(nodes)} nodes, {len(roads)} roads, {len(buildings)} buildings")

    buckets: dict[tuple[int, int], TileBucket] = {}
    street_index: dict[str, tuple[float, float, str]] = {}

    # Track road adjacency per node for orienting signs, traffic lights, and crossings.
    # Maps node_id -> list of (approach_dx, approach_dz, road_width, road_class, speed_limit)
    node_approaches: dict[int, list[tuple[float, float, float, int, int]]] = defaultdict(list)

    def get_bucket(tx: int, ty: int) -> TileBucket:
        key = (tx, ty)
        if key not in buckets:
            buckets[key] = TileBucket(tx=tx, ty=ty)
        return buckets[key]

    # Collect valid tile range inside bbox
    tx_min, ty_max = geo_to_tile(min_lat, min_lon, zoom)
    tx_max, ty_min = geo_to_tile(max_lat, max_lon, zoom)

    def tile_in_region(tx: int, ty: int) -> bool:
        return tx_min <= tx <= tx_max and ty_min <= ty <= ty_max

    # Precompute tile origins
    tile_origins: dict[tuple[int, int], tuple[float, float, float, float]] = {}
    for tx in range(tx_min, tx_max + 1):
        for ty in range(ty_min, ty_max + 1):
            olat, olon = tile_center(tx, ty, zoom)
            m_lat, m_lon = geo_origin_scales(olat)
            tile_origins[(tx, ty)] = (olat, olon, m_lat, m_lon)

    # 1. Process Roads
    friedrich_candidates: list[tuple[float, float]] = []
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
                elif rclass in (6, 7, 8, 9, 10):
                    lanes_fwd = 1
                    lanes_bwd = 1
                else:
                    lanes_fwd = 1
                    lanes_bwd = 1
            lanes_fwd = max(1, lanes_fwd)
            lanes_bwd = max(1, lanes_bwd)

        lane_w = 3.5 if rclass <= 3 else (3.1 if rclass <= 5 else 2.85)
        if rclass == 9:
            lane_w = 2.4
        width_m = parse_float(tags.get("width"), (lanes_fwd + lanes_bwd) * lane_w)
        width_m = max(3.2, min(28.0, width_m))

        speed = parse_int(tags.get("maxspeed"), 0)
        if speed == 0:
            if tags.get("zone:maxspeed") == "DE:30" or tags.get("maxspeed:type") == "DE:zone30":
                speed = 30
            elif rclass == 7:
                speed = 7
            elif rclass <= 2:
                speed = 100
            elif rclass in (3, 4, 5, 6, 8):
                speed = 50
            else:
                speed = 30

        flags = 0
        if oneway:
            flags |= FLAG_ONEWAY
        if roundabout:
            flags |= FLAG_ROUNDABOUT
        if tags.get("bridge") in ("yes", "viaduct"):
            flags |= FLAG_BRIDGE
        if tags.get("tunnel") in ("yes", "building_passage"):
            flags |= FLAG_TUNNEL
        if tags.get("lit") == "yes" or rclass in (3, 4, 5, 6):
            flags |= FLAG_LIT
        if rclass in (3, 4, 5):
            flags |= FLAG_PRIORITY

        sw = tags.get("sidewalk", "").lower()
        has_urban_curb = rclass in (3, 4, 5, 6, 8)
        if sw in ("both", "yes") or (sw == "" and has_urban_curb):
            flags |= FLAG_SIDEWALK_L | FLAG_SIDEWALK_R | FLAG_CURBS
        elif sw == "left":
            flags |= FLAG_SIDEWALK_L | FLAG_CURBS
        elif sw == "right":
            flags |= FLAG_SIDEWALK_R | FLAG_CURBS

        name = sanitize_tab(tags.get("name"))
        ref = sanitize_tab(tags.get("ref"))
        if name and name not in street_index:
            mid = coords[len(coords) // 2]
            street_index[name] = (round(mid[0], 6), round(mid[1], 6), tags.get("addr:postcode", "34225"))
        if "Friedrich-Ebert-Allee" in name:
            for c in coords:
                friedrich_candidates.append(c)

        # Record approaches at nodes for orienting traffic lights/signs/crossings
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

        # Assign road to every tile touched by its vertices (slightly extended so cross-tile roads stay seamless)
        touched_tiles: set[tuple[int, int]] = set()
        for lat, lon in coords:
            tx, ty = geo_to_tile(lat, lon, zoom)
            if tile_in_region(tx, ty):
                touched_tiles.add((tx, ty))

        for tx, ty in touched_tiles:
            olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
            pts_str = ";".join(
                f"{x:.2f},0.00,{z:.2f}"
                for (lat, lon) in coords
                for (x, z) in [to_local(lat, lon, olat, olon, m_lat, m_lon)]
            )
            line = (
                f"ROAD\t{r['id']}\t{rclass}\t{surf}\t{lanes_fwd}\t{lanes_bwd}\t"
                f"{speed}\t{flags}\t{width_m:.2f}\t{name}\t{ref}\t{len(coords)}\t{pts_str}"
            )
            get_bucket(tx, ty).roads.append(line)

            # Synthesize realistic German StVO signs at road starts for key tagged roads
            if len(coords) >= 2 and rclass in (3, 4, 5, 6, 7):
                lat0, lon0 = coords[0]
                lat1, lon1 = coords[1]
                x0, z0 = to_local(lat0, lon0, olat, olon, m_lat, m_lon)
                x1, z1 = to_local(lat1, lon1, olat, olon, m_lat, m_lon)
                dx, dz = x1 - x0, z1 - z0
                seg_len = math.hypot(dx, dz)
                if seg_len > 14.0 and abs(x0) < 390.0 and abs(z0) < 390.0:
                    ux, uz = dx / seg_len, dz / seg_len
                    # Right-hand offset (+X is East, -Z is North -> right of (ux, uz) is (-uz, ux))
                    rx, rz = -uz, ux
                    sx = x0 + ux * 6.0 + rx * (width_m * 0.5 + 1.1)
                    sz = z0 + uz * 6.0 + rz * (width_m * 0.5 + 1.1)
                    # Sign faces oncoming traffic (opposite of road travel vector)
                    face_yaw = heading_yaw_from_vec(-ux, -uz)
                    if rclass == 7:
                        get_bucket(tx, ty).signs.append(
                            f"SIGN\t{sx:.2f}\t0.00\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_LIVING_STREET}\t7\t1\tDE:325.1"
                        )
                    elif roundabout:
                        get_bucket(tx, ty).signs.append(
                            f"SIGN\t{sx:.2f}\t0.00\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_ROUNDABOUT}\t0\t1\tDE:215"
                        )
                    elif speed in (30, 50, 70) and (r["id"] % 3 == 0):
                        skind = SIGN_ZONE_30 if (speed == 30 and rclass == 6) else SIGN_SPEED_LIMIT
                        scode = "DE:274.1" if skind == SIGN_ZONE_30 else f"DE:274-{speed}"
                        get_bucket(tx, ty).signs.append(
                            f"SIGN\t{sx:.2f}\t0.00\t{sz:.2f}\t{face_yaw:.4f}\t{skind}\t{speed}\t1\t{scode}"
                        )
                    elif rclass in (3, 4) and (r["id"] % 4 == 0):
                        get_bucket(tx, ty).signs.append(
                            f"SIGN\t{sx:.2f}\t0.00\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_PRIORITY}\t0\t1\tDE:306"
                        )

    # 2. Process Buildings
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
        # Ensure consistent winding (CCW in XZ plane)
        if polygon_signed_area(local_pts) < 0.0:
            local_pts.reverse()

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

        roof = ROOF_MAP.get(tags.get("roof:shape", "").lower(), 1 if levels <= 3 else 0)
        color_rgb = parse_color_hex(tags.get("building:colour"), b["id"])
        name = sanitize_tab(tags.get("name"))
        pts_str = ";".join(f"{x:.2f},{z:.2f}" for (x, z) in local_pts)

        line = (
            f"BLDG\t0.00\t{height:.2f}\t{min(255, levels)}\t{roof}\t0\t"
            f"{color_rgb:06x}\t{name}\t{len(local_pts)}\t{pts_str}"
        )
        get_bucket(tx, ty).bldgs.append(line)

    # 3. Process Traffic Signals (grouped by intersection cluster within ~32m)
    signal_nodes: list[tuple[int, float, float]] = []
    for nid, tags in node_tags.items():
        if tags.get("highway") == "traffic_signals" and nid in nodes:
            lat, lon = nodes[nid]
            tx, ty = geo_to_tile(lat, lon, zoom)
            if tile_in_region(tx, ty):
                signal_nodes.append((nid, lat, lon))

    # Cluster nearby signal nodes into shared intersection IDs
    clusters: list[tuple[int, float, float]] = []  # (cluster_id, lat, lon)
    next_cluster_id = 1
    for nid, lat, lon in signal_nodes:
        tx, ty = geo_to_tile(lat, lon, zoom)
        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        assigned_id = 0
        for cid, clat, clon in clusters:
            dx = (lon - clon) * m_lon
            dz = -(lat - clat) * m_lat
            if math.hypot(dx, dz) < 35.0:
                assigned_id = cid
                break
        if assigned_id == 0:
            assigned_id = next_cluster_id
            next_cluster_id += 1
            clusters.append((assigned_id, lat, lon))

        nx, nz = to_local(lat, lon, olat, olon, m_lat, m_lon)
        approaches = node_approaches.get(nid, [])
        if not approaches:
            approaches = [(0.0, -1.0, 6.5, 4, 50), (0.0, 1.0, 6.5, 4, 50)]

        # Deduplicate similar approach headings (within 35 deg)
        dedup_dirs: list[tuple[float, float, float]] = []
        for ux, uz, rw, _, _ in approaches:
            if all((ux * dx + uz * dz) < 0.82 for dx, dz, _ in dedup_dirs):
                dedup_dirs.append((ux, uz, rw))

        for ux, uz, rw in dedup_dirs[:4]:
            # Place signal pole on right curb slightly before intersection center
            rx, rz = -uz, ux
            px = nx - ux * 5.0 + rx * (rw * 0.5 + 0.9)
            pz = nz - uz * 5.0 + rz * (rw * 0.5 + 0.9)
            face_yaw = heading_yaw_from_vec(-ux, -uz)
            # Phase group 0 for N/S axes, 1 for E/W axes -> perpendicular streets never share green
            bearing_deg = (math.degrees(math.atan2(ux, -uz)) + 180.0) % 180.0
            phase_group = 0 if (bearing_deg < 45.0 or bearing_deg >= 135.0) else 1
            get_bucket(tx, ty).tlights.append(
                f"TLGT\t{px:.2f}\t0.00\t{pz:.2f}\t{face_yaw:.4f}\t{assigned_id}\t{phase_group}\t0"
            )
            # Add matching stop line ahead of the signal
            slx = nx - ux * 4.5
            slz = nz - uz * 4.5
            get_bucket(tx, ty).xings.append(
                f"XING\t{slx:.2f}\t0.00\t{slz:.2f}\t{heading_yaw_from_vec(ux, uz):.4f}\t{rw:.2f}\t2"
            )

    # 4. Process Explicit OSM Traffic Signs & Crossings
    for nid, tags in node_tags.items():
        if nid not in nodes:
            continue
        lat, lon = nodes[nid]
        tx, ty = geo_to_tile(lat, lon, zoom)
        if not tile_in_region(tx, ty):
            continue
        olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
        nx, nz = to_local(lat, lon, olat, olon, m_lat, m_lon)
        approaches = node_approaches.get(nid, [])
        ux, uz, rw = (approaches[0][0], approaches[0][1], approaches[0][2]) if approaches else (0.0, -1.0, 6.0)
        rx, rz = -uz, ux
        face_yaw = heading_yaw_from_vec(-ux, -uz)

        hw = tags.get("highway", "")
        tsign = tags.get("traffic_sign", "")
        if hw == "stop" or "206" in tsign:
            sx = nx - ux * 3.0 + rx * (rw * 0.5 + 1.0)
            sz = nz - uz * 3.0 + rz * (rw * 0.5 + 1.0)
            get_bucket(tx, ty).signs.append(
                f"SIGN\t{sx:.2f}\t0.00\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_STOP}\t0\t0\tDE:206"
            )
            get_bucket(tx, ty).xings.append(
                f"XING\t{nx - ux * 2.5:.2f}\t0.00\t{nz - uz * 2.5:.2f}\t{heading_yaw_from_vec(ux, uz):.4f}\t{rw:.2f}\t2"
            )
        elif hw == "give_way" or "205" in tsign:
            sx = nx - ux * 3.0 + rx * (rw * 0.5 + 1.0)
            sz = nz - uz * 3.0 + rz * (rw * 0.5 + 1.0)
            get_bucket(tx, ty).signs.append(
                f"SIGN\t{sx:.2f}\t0.00\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_GIVE_WAY}\t0\t0\tDE:205"
            )
        elif hw == "crossing":
            is_zebra = tags.get("crossing") in ("zebra", "uncontrolled", "marked") or tags.get("crossing:markings") == "zebra"
            xkind = 0 if is_zebra else 1
            get_bucket(tx, ty).xings.append(
                f"XING\t{nx:.2f}\t0.00\t{nz:.2f}\t{heading_yaw_from_vec(ux, uz):.4f}\t{rw:.2f}\t{xkind}"
            )
            if is_zebra:
                sx = nx - ux * 3.5 + rx * (rw * 0.5 + 1.0)
                sz = nz - uz * 3.5 + rz * (rw * 0.5 + 1.0)
                get_bucket(tx, ty).signs.append(
                    f"SIGN\t{sx:.2f}\t0.00\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_ZEBRA}\t0\t0\tDE:350"
                )
        elif "274" in tsign:
            spd = parse_int(tsign.split("274")[-1], 50)
            if spd not in (10, 20, 30, 40, 50, 60, 70, 80, 100, 120):
                spd = 50
            sx = nx + rx * (rw * 0.5 + 1.0)
            sz = nz + rz * (rw * 0.5 + 1.0)
            get_bucket(tx, ty).signs.append(
                f"SIGN\t{sx:.2f}\t0.00\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_SPEED_LIMIT}\t{spd}\t0\tDE:274-{spd}"
            )
        elif "306" in tsign:
            sx = nx + rx * (rw * 0.5 + 1.0)
            sz = nz + rz * (rw * 0.5 + 1.0)
            get_bucket(tx, ty).signs.append(
                f"SIGN\t{sx:.2f}\t0.00\t{sz:.2f}\t{face_yaw:.4f}\t{SIGN_PRIORITY}\t0\t0\tDE:306"
            )

    # 5. Compile all non-empty tiles via native C23 dsmt_writer
    tiles_out = out_dir / "tiles" / str(zoom)
    tiles_out.mkdir(parents=True, exist_ok=True)
    manifest_tiles = []

    with tempfile.TemporaryDirectory() as tmpdir:
        tmp_path = Path(tmpdir)
        for (tx, ty), bucket in sorted(buckets.items()):
            if not bucket.roads and not bucket.bldgs:
                continue
            olat, olon, m_lat, m_lon = tile_origins[(tx, ty)]
            b_min_lat, b_max_lat, b_min_lon, b_max_lon = tile_bounds(tx, ty, zoom)
            min_x, max_z = to_local(b_min_lat, b_min_lon, olat, olon, m_lat, m_lon)
            max_x, min_z = to_local(b_max_lat, b_max_lon, olat, olon, m_lat, m_lon)

            txt_file = tmp_path / f"{tx}_{ty}.dsmt.txt"
            with open(txt_file, "w", encoding="utf-8") as f:
                f.write(
                    f"TILE\t{zoom}\t{tx}\t{ty}\t{country_iso}\t{olat:.8f}\t{olon:.8f}\t"
                    f"{min_x:.2f}\t{max_x:.2f}\t{min_z:.2f}\t{max_z:.2f}\n"
                )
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

            tile_dir = tiles_out / str(tx)
            tile_dir.mkdir(parents=True, exist_ok=True)
            bin_file = tile_dir / f"{ty}.dsmt"
            subprocess.run([str(dsmt_writer), str(txt_file), str(bin_file)], check=True)
            size = bin_file.stat().st_size
            sha = hashlib.sha256(bin_file.read_bytes()).hexdigest()[:12]
            manifest_tiles.append({
                "x": tx,
                "y": ty,
                "path": f"tiles/{zoom}/{tx}/{ty}.dsmt",
                "bytes": size,
                "sha": sha,
                "roads": len(bucket.roads),
                "buildings": len(bucket.bldgs),
                "signs": len(bucket.signs),
                "traffic_lights": len(bucket.tlights),
            })

    # Choose verified Rathaus / Friedrich-Ebert-Allee spawn point closest to Baunatal center
    spawn_lat, spawn_lon = 51.258180, 9.419350
    if friedrich_candidates:
        best = min(
            friedrich_candidates,
            key=lambda p: (p[0] - 51.2582) ** 2 + (p[1] - 9.4194) ** 2,
        )
        spawn_lat, spawn_lon = round(best[0], 6), round(best[1], 6)

    manifest = {
        "format": "dsmt",
        "format_version": 1,
        "zoom": zoom,
        "default_spawn": {
            "label": "Friedrich-Ebert-Allee, 34225 Baunatal",
            "country_iso": country_iso,
            "lat": spawn_lat,
            "lon": spawn_lon,
        },
        "regions": [
            {
                "id": region_id,
                "country_iso": country_iso,
                "name": "Baunatal (Hesse, Germany)",
                "bounds": {
                    "min_lat": min_lat,
                    "min_lon": min_lon,
                    "max_lat": max_lat,
                    "max_lon": max_lon,
                },
                "tile_count": len(manifest_tiles),
                "tiles": manifest_tiles,
            }
        ],
    }

    out_dir.mkdir(parents=True, exist_ok=True)
    (out_dir / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False), encoding="utf-8")

    search_index = {
        "schema_version": 1,
        "country_iso": country_iso,
        "region_id": region_id,
        "streets": [
            {"country": country_iso, "postcode": pc, "city": "Baunatal", "street": st, "lat": lat, "lon": lon}
            for st, (lat, lon, pc) in sorted(street_index.items())
        ],
        "pois": pois[:500],
    }
    (out_dir / "search_index.json").write_text(json.dumps(search_index, ensure_ascii=False), encoding="utf-8")

    total_bytes = sum(t["bytes"] for t in manifest_tiles)
    print(
        f"[map-builder] Built {len(manifest_tiles)} .dsmt tiles "
        f"({total_bytes / 1024:.1f} KiB total), {len(street_index)} streets, {len(pois)} POIs -> {out_dir}"
    )


def main() -> int:
    ap = argparse.ArgumentParser(description="DriveSim 2 OSM -> .dsmt v1 Map Builder")
    ap.add_argument("--osm", required=True, type=Path, help="Input OSM XML file")
    ap.add_argument("--writer", required=True, type=Path, help="Path to native C23 dsmt_writer executable")
    ap.add_argument("--out", required=True, type=Path, help="Output directory for tiles/ and manifest.json")
    ap.add_argument("--region", default="de-he-baunatal")
    ap.add_argument("--country", default="DE")
    ap.add_argument("--zoom", type=int, default=15)
    ap.add_argument("--bbox", default="51.238,9.392,51.278,9.448", help="min_lat,min_lon,max_lat,max_lon")
    args = ap.parse_args()

    parts = [float(x) for x in args.bbox.split(",")]
    if len(parts) != 4:
        print("Invalid --bbox", file=sys.stderr)
        return 2

    build_tiles(
        osm_path=args.osm,
        dsmt_writer=args.writer,
        out_dir=args.out,
        region_id=args.region,
        country_iso=args.country,
        zoom=args.zoom,
        bbox=(parts[0], parts[1], parts[2], parts[3]),
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
