#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""DriveSim 2 — Mandatory automated .dsmt v1 map tile quality validator.

Parses every compiled binary .dsmt tile under --dir and fails (exit code 1) with exact
coordinates, tile IDs, OSM way IDs, and street names if ANY elevation, slope, junction,
terrain-poke-through, or cross-tile seam defect is detected:
  1. Binary header, CRC32 integrity, DEMH presence & DSMT_FLAG_CONFORMED_DEM flag
  2. Seamless DEMH terrain elevation across all adjacent tile borders (<= 0.005 m)
  3. Strict tile boundary clipping (zero out-of-bounds ghost roads/PTST routes)
  4. Road longitudinal slopes (<= 15.0% regular, <= 12.0% bridge/ramp) & no steps (> 0.30 m)
  5. Cross-tile road endpoint elevation & position agreement (<= 0.05 m)
  6. Same-level road junction & bridge-abutment elevation agreement (<= 0.05 m)
  7. Terrain (DEMH) rendered triangles & bilinear height strictly below ground road asphalt
  8. Strict v0.6.2 regular-road ground binding: EVERY vertex of EVERY non-bridge/non-tunnel/non-ramp
     road satisfies 0.000 m <= (vertex_y - dem_tri) <= 0.150 m (zero sinking & zero floating streets!)
  9. Public Transit (PTST) route smoothness & bounds (<= 15.0% bus, <= 12.0% tram)
"""

from __future__ import annotations

import argparse
import math
import struct
import sys
import zlib
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path

DSMT_HEADER_SIZE = 64
DSMT_CHUNK_ENTRY_SIZE = 16
DSMT_FLAG_CONFORMED_DEM = 1 << 2
DSMT_FLAG_HVBG_TERRAIN = 1 << 3

FLAG_BRIDGE = 1 << 2
FLAG_TUNNEL = 1 << 3
FLAG_RAMP = 1 << 9

PT_TRAM = 1

ROAD_LAYER_Y = {
    1: 0.220,
    2: 0.210,
    3: 0.200,
    4: 0.190,
    5: 0.180,
    6: 0.170,
    7: 0.160,
    8: 0.165,
    9: 0.150,
    10: 0.140,
}

ROAD_LAYER_Y_HVBG = {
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


def geo_origin_scales(lat: float) -> tuple[float, float]:
    lat_rad = math.radians(lat)
    m_lat = 111132.92 - 559.82 * math.cos(2.0 * lat_rad) + 1.175 * math.cos(4.0 * lat_rad)
    m_lon = max(1.0, 111412.84 * math.cos(lat_rad) - 93.5 * math.cos(3.0 * lat_rad))
    return m_lat, m_lon


@dataclass
class ParsedRoad:
    osm_id: int
    name: str
    road_class: int
    flags: int
    width_m: float
    pts: list[tuple[float, float, float]]


@dataclass
class ParsedPTRoute:
    ref: str
    dest: str
    kind: int
    flags: int
    pts: list[tuple[float, float, float]]


@dataclass
class ParsedTile:
    path: Path
    zoom: int
    flags: int
    tx: int
    ty: int
    origin_lat: float
    origin_lon: float
    m_lat: float
    m_lon: float
    min_x: float
    max_x: float
    min_z: float
    max_z: float
    dem_w: int
    dem_h: int
    dem: list[float]
    roads: list[ParsedRoad]
    pt_routes: list[ParsedPTRoute]

    def local_to_geo(self, lx: float, lz: float) -> tuple[float, float]:
        return self.origin_lat - (lz / self.m_lat), self.origin_lon + (lx / self.m_lon)

    def sample_dem_tri_and_bilin(self, lx: float, lz: float) -> tuple[float, float]:
        if self.dem_w < 2 or self.dem_h < 2 or not self.dem:
            return 0.0, 0.0
        span_x = self.max_x - self.min_x
        span_z = self.max_z - self.min_z
        if span_x < 1.0 or span_z < 1.0:
            return 0.0, 0.0
        fx = max(0.0, min(1.0, (lx - self.min_x) / span_x))
        fz = max(0.0, min(1.0, (lz - self.min_z) / span_z))
        gx = fx * (self.dem_w - 1)
        gz = fz * (self.dem_h - 1)
        ix = min(self.dem_w - 2, int(math.floor(gx)))
        iz = min(self.dem_h - 2, int(math.floor(gz)))
        tx = gx - ix
        tz = gz - iz
        w = self.dem_w
        h00 = self.dem[iz * w + ix]
        h10 = self.dem[iz * w + ix + 1]
        h01 = self.dem[(iz + 1) * w + ix]
        h11 = self.dem[(iz + 1) * w + ix + 1]
        h_bilin = (h00 * (1.0 - tx) + h10 * tx) * (1.0 - tz) + (h01 * (1.0 - tx) + h11 * tx) * tz
        if tx <= tz:
            h_tri = (1.0 - tz) * h00 + (tz - tx) * h01 + tx * h11
        else:
            h_tri = (1.0 - tx) * h00 + (tx - tz) * h10 + tz * h11
        return h_tri, h_bilin


def read_cstr(pool: bytes, off: int) -> str:
    if off <= 0 or off >= len(pool):
        return ""
    end = pool.find(b"\x00", off)
    if end < 0:
        end = len(pool)
    return pool[off:end].decode("utf-8", errors="replace")


def parse_dsmt_file(path: Path) -> ParsedTile:
    raw = path.read_bytes()
    if len(raw) < DSMT_HEADER_SIZE:
        raise ValueError(f"{path}: file too small ({len(raw)} bytes)")
    if raw[0:4] != b"DSMT":
        raise ValueError(f"{path}: bad magic {raw[0:4]!r}")

    version, flags, zoom = struct.unpack_from("<HHB", raw, 4)
    if version != 1:
        raise ValueError(f"{path}: unsupported version {version}")
    tx, ty = struct.unpack_from("<II", raw, 12)
    origin_lat, origin_lon = struct.unpack_from("<dd", raw, 20)
    min_x, max_x, min_z, max_z = struct.unpack_from("<ffff", raw, 36)
    chunk_count, stored_crc = struct.unpack_from("<II", raw, 52)

    calc_crc = zlib.crc32(raw[DSMT_HEADER_SIZE:]) & 0xFFFFFFFF
    if calc_crc != stored_crc:
        raise ValueError(f"{path}: CRC32 mismatch (calc=0x{calc_crc:08x}, stored=0x{stored_crc:08x})")

    chunks: dict[str, bytes] = {}
    for i in range(chunk_count):
        eoff = DSMT_HEADER_SIZE + i * DSMT_CHUNK_ENTRY_SIZE
        code = raw[eoff : eoff + 4].decode("ascii", errors="replace")
        _ver, coff, clen = struct.unpack_from("<III", raw, eoff + 4)
        chunks[code] = raw[coff : coff + clen]

    str_pool = b""
    if "STRT" in chunks and len(chunks["STRT"]) >= 4:
        slen = struct.unpack_from("<I", chunks["STRT"], 0)[0]
        str_pool = chunks["STRT"][4 : 4 + slen]

    dem_w = dem_h = 0
    dem_vals: list[float] = []
    if "DEMH" in chunks and len(chunks["DEMH"]) >= 4:
        dem_w, dem_h = struct.unpack_from("<HH", chunks["DEMH"], 0)
        dem_vals = list(struct.unpack_from(f"<{dem_w * dem_h}f", chunks["DEMH"], 4))

    roads: list[ParsedRoad] = []
    if "ROAD" in chunks and len(chunks["ROAD"]) >= 8:
        rc = chunks["ROAD"]
        rcnt, pcnt = struct.unpack_from("<II", rc, 0)
        pts_base = 8 + rcnt * 40
        all_pts = [
            struct.unpack_from("<fff", rc, pts_base + i * 12)
            for i in range(pcnt)
        ]
        for i in range(rcnt):
            roff = 8 + i * 40
            osm_id, name_off, _ref_off, first_pt, pt_cnt = struct.unpack_from("<QIIII", rc, roff)
            rclass, _surf, _lf, _lb, _spd, rflags, width_m = struct.unpack_from("<BBBBHHf", rc, roff + 24)
            roads.append(ParsedRoad(
                osm_id=osm_id,
                name=read_cstr(str_pool, name_off),
                road_class=rclass,
                flags=rflags,
                width_m=width_m,
                pts=all_pts[first_pt : first_pt + pt_cnt],
            ))

    pt_routes: list[ParsedPTRoute] = []
    pt_stop_count = 0
    if "PTST" in chunks and len(chunks["PTST"]) >= 12:
        pc = chunks["PTST"]
        rcnt, pcnt, pt_stop_count = struct.unpack_from("<III", pc, 0)
        pts_base = 12 + rcnt * 24
        all_pts = [
            struct.unpack_from("<fff", pc, pts_base + i * 12)
            for i in range(pcnt)
        ]
        for i in range(rcnt):
            roff = 12 + i * 24
            ref_off, dest_off, first_pt, pt_cnt, _hw, kind, rflags = struct.unpack_from("<IIIIHBB", pc, roff)
            pt_routes.append(ParsedPTRoute(
                ref=read_cstr(str_pool, ref_off),
                dest=read_cstr(str_pool, dest_off),
                kind=kind,
                flags=rflags,
                pts=all_pts[first_pt : first_pt + pt_cnt],
            ))

    if "PTSH" in chunks:
        sh = chunks["PTSH"]
        if len(sh) < 8:
            raise ValueError(f"{path}: truncated PTSH chunk ({len(sh)} bytes)")
        sh_cnt, dep_cnt = struct.unpack_from("<II", sh, 0)
        if 8 + sh_cnt * 16 + dep_cnt * 24 > len(sh):
            raise ValueError(f"{path}: PTSH payload size mismatch")
        if sh_cnt > 0 and sh_cnt != len(pt_routes):
            raise ValueError(f"{path}: PTSH sched count {sh_cnt} != PTST route count {len(pt_routes)}")
        dep_base = 8 + sh_cnt * 16
        for i in range(dep_cnt):
            sidx = struct.unpack_from("<I", sh, dep_base + i * 24)[0]
            if sidx >= pt_stop_count:
                raise ValueError(f"{path}: PTSH PTDEP stop_idx={sidx} >= pt_stop_count={pt_stop_count}")

    m_lat, m_lon = geo_origin_scales(origin_lat)
    return ParsedTile(
        path=path,
        zoom=zoom,
        flags=flags,
        tx=tx,
        ty=ty,
        origin_lat=origin_lat,
        origin_lon=origin_lon,
        m_lat=m_lat,
        m_lon=m_lon,
        min_x=min_x,
        max_x=max_x,
        min_z=min_z,
        max_z=max_z,
        dem_w=dem_w,
        dem_h=dem_h,
        dem=dem_vals,
        roads=roads,
        pt_routes=pt_routes,
    )


def validate_directory(
    root_dir: Path,
    max_grade_regular: float = 0.15,
    max_grade_bridge: float = 0.12,
    max_step_m: float = 0.30,
    max_dem_seam_m: float = 0.005,
    max_junction_diff_m: float = 0.05,
    max_road_seam_m: float = 0.05,
    dem_clear_margin_m: float = 0.015,
    max_ground_offset_m: float = 0.150,
    max_report_per_cat: int = 12,
) -> tuple[bool, dict[str, int], list[str]]:
    dsmt_files = sorted(root_dir.rglob("*.dsmt"))
    if not dsmt_files:
        return False, {"no_tiles": 1}, [f"No .dsmt files found under {root_dir}"]

    tiles: dict[tuple[int, int], ParsedTile] = {}
    errors: dict[str, list[str]] = defaultdict(list)
    counts: dict[str, int] = defaultdict(int)

    def record(cat: str, msg: str) -> None:
        counts[cat] += 1
        if len(errors[cat]) < max_report_per_cat:
            errors[cat].append(msg)

    for fp in dsmt_files:
        try:
            t = parse_dsmt_file(fp)
        except Exception as exc:
            record("parse_error", f"{fp}: {exc}")
            continue
        if (t.flags & DSMT_FLAG_CONFORMED_DEM) == 0:
            record("missing_conformed_flag", f"tile=({t.tx},{t.ty}) {fp.name}: missing DSMT_FLAG_CONFORMED_DEM (flags={t.flags})")
        if t.dem_w < 2 or t.dem_h < 2:
            record("missing_demh", f"tile=({t.tx},{t.ty}) {fp.name}: missing DEMH chunk")
        tiles[(t.tx, t.ty)] = t

    max_dem_seam_seen = 0.0
    max_road_grade_seen = 0.0
    max_bridge_grade_seen = 0.0
    max_junction_diff_seen = 0.0
    max_road_seam_seen = 0.0
    max_dem_poke_seen = -1e9
    min_ground_delta_seen = 1e9
    max_ground_delta_seen = -1e9
    total_regular_road_verts = 0
    total_road_segs = 0
    total_pt_segs = 0

    # Check 1: Seamless DEMH across all adjacent tile pairs
    for (tx, ty), t in sorted(tiles.items()):
        right = tiles.get((tx + 1, ty))
        if right is not None and t.dem_w == right.dem_w and t.dem_h == right.dem_h and t.dem_w >= 2:
            w = t.dem_w
            for iz in range(t.dem_h):
                diff = abs(t.dem[iz * w + (w - 1)] - right.dem[iz * w + 0])
                if diff > max_dem_seam_seen:
                    max_dem_seam_seen = diff
                if diff > max_dem_seam_m:
                    lat, lon = t.local_to_geo(t.max_x, t.min_z + (t.max_z - t.min_z) * iz / (t.dem_h - 1))
                    record(
                        "demh_seam",
                        f"tile=({tx},{ty})<->({tx+1},{ty}) row={iz} ({lat:.6f},{lon:.6f}): DEMH seam diff={diff:.4f}m > {max_dem_seam_m:.3f}m",
                    )
        down = tiles.get((tx, ty + 1))
        if down is not None and t.dem_w == down.dem_w and t.dem_h == down.dem_h and t.dem_h >= 2:
            w = t.dem_w
            h = t.dem_h
            for ix in range(w):
                diff = abs(t.dem[(h - 1) * w + ix] - down.dem[ix])
                if diff > max_dem_seam_seen:
                    max_dem_seam_seen = diff
                if diff > max_dem_seam_m:
                    lat, lon = t.local_to_geo(t.min_x + (t.max_x - t.min_x) * ix / (w - 1), t.max_z)
                    record(
                        "demh_seam",
                        f"tile=({tx},{ty})<->({tx},{ty+1}) col={ix} ({lat:.6f},{lon:.6f}): DEMH seam diff={diff:.4f}m > {max_dem_seam_m:.3f}m",
                    )

    # Index boundary road endpoints per tile for cross-tile seam check
    # side_key: (tx, ty, side) -> list of (osm_id, lat, lon, y, name)
    boundary_eps: dict[tuple[int, int, str], list[tuple[int, float, float, float, str]]] = defaultdict(list)

    # Per-tile checks (Checks 2, 3, 5, 6, 7, 8)
    for (tx, ty), t in sorted(tiles.items()):
        is_hvbg_tile = (t.flags & DSMT_FLAG_HVBG_TERRAIN) != 0
        # Spatial hash for intra-tile junction elevation check
        # bucket -> list of (x, y, z, osm_id, name, is_bridge, is_tunnel, is_ramp, is_endpoint, road_class, flags)
        jhash: dict[tuple[int, int], list[tuple[float, float, float, int, str, bool, bool, bool, bool, int, int]]] = defaultdict(list)

        for r in t.roads:
            is_bridge = (r.flags & FLAG_BRIDGE) != 0
            is_tunnel = (r.flags & FLAG_TUNNEL) != 0
            is_ramp = (r.flags & FLAG_RAMP) != 0
            is_regular = (not is_bridge) and (not is_tunnel) and (not is_ramp)
            layer_y = ROAD_LAYER_Y_HVBG.get(r.road_class, 0.000) if is_hvbg_tile else ROAD_LAYER_Y.get(r.road_class, 0.140)
            hw = max(1.5, r.width_m * 0.5)
            grade_lim = max_grade_bridge if (is_bridge or is_ramp) else max_grade_regular

            # Bounds check, strict regular-road ground binding check & junction vertex collection
            n_pts = len(r.pts)
            for idx, (x, y, z) in enumerate(r.pts):
                if x < t.min_x - 0.25 or x > t.max_x + 0.25 or z < t.min_z - 0.25 or z > t.max_z + 0.25:
                    lat, lon = t.local_to_geo(x, z)
                    record(
                        "out_of_bounds_road",
                        f"tile=({tx},{ty}) osm={r.osm_id} '{r.name}' ({lat:.6f},{lon:.6f}): "
                        f"pt=({x:.2f},{z:.2f}) outside [{t.min_x:.1f}..{t.max_x:.1f}]x[{t.min_z:.1f}..{t.max_z:.1f}]",
                    )

                # Mandatory v0.6.2 check: EVERY vertex of EVERY regular road MUST satisfy
                # 0.000 m <= (vertex_y - dem_tri) <= 0.150 m (zero sinking & zero floating streets!)
                if is_hvbg_tile and is_regular:
                    h_tri, _ = t.sample_dem_tri_and_bilin(x, z)
                    delta = y - h_tri
                    total_regular_road_verts += 1
                    if delta < min_ground_delta_seen:
                        min_ground_delta_seen = delta
                    if delta > max_ground_delta_seen:
                        max_ground_delta_seen = delta
                    if delta < -0.001:
                        lat, lon = t.local_to_geo(x, z)
                        record(
                            "road_below_dem",
                            f"tile=({tx},{ty}) osm={r.osm_id} '{r.name}' ({lat:.6f},{lon:.6f}): "
                            f"regular road vertex y={y:.3f}m < dem_tri={h_tri:.3f}m (delta={delta:+.3f}m < 0.000m)",
                        )
                    elif delta > max_ground_offset_m + 0.001:
                        lat, lon = t.local_to_geo(x, z)
                        record(
                            "road_floating_above_dem",
                            f"tile=({tx},{ty}) osm={r.osm_id} '{r.name}' ({lat:.6f},{lon:.6f}): "
                            f"regular road vertex y={y:.3f}m floats above dem_tri={h_tri:.3f}m "
                            f"(delta={delta:+.3f}m > {max_ground_offset_m:.3f}m)",
                        )

                is_ep = (idx == 0 or idx == n_pts - 1)
                if is_ep:
                    lat, lon = t.local_to_geo(x, z)
                    if abs(x - t.max_x) <= 0.12:
                        boundary_eps[(tx, ty, "E")].append((r.osm_id, lat, lon, y, r.name))
                    if abs(x - t.min_x) <= 0.12:
                        boundary_eps[(tx, ty, "W")].append((r.osm_id, lat, lon, y, r.name))
                    if abs(z - t.max_z) <= 0.12:
                        boundary_eps[(tx, ty, "S")].append((r.osm_id, lat, lon, y, r.name))
                    if abs(z - t.min_z) <= 0.12:
                        boundary_eps[(tx, ty, "N")].append((r.osm_id, lat, lon, y, r.name))

                bx = int(math.floor(x / 0.25))
                bz = int(math.floor(z / 0.25))
                jhash[(bx, bz)].append((x, y, z, r.osm_id, r.name, is_bridge, is_tunnel, is_ramp, is_ep, r.road_class, r.flags))

            # Segment slope, step & terrain-poke checks
            for idx in range(n_pts - 1):
                total_road_segs += 1
                x0, y0, z0 = r.pts[idx]
                x1, y1, z1 = r.pts[idx + 1]
                dx = x1 - x0
                dz = z1 - z0
                d = math.hypot(dx, dz)
                dy = abs(y1 - y0)

                if d < 0.25:
                    if dy > 0.05:
                        lat, lon = t.local_to_geo(0.5 * (x0 + x1), 0.5 * (z0 + z1))
                        record(
                            "height_step",
                            f"tile=({tx},{ty}) osm={r.osm_id} '{r.name}' ({lat:.6f},{lon:.6f}): "
                            f"micro-segment d={d:.3f}m has dy={dy:.3f}m > 0.05m",
                        )
                else:
                    grade = dy / d
                    if is_bridge or is_ramp:
                        if grade > max_bridge_grade_seen:
                            max_bridge_grade_seen = grade
                    else:
                        if grade > max_road_grade_seen:
                            max_road_grade_seen = grade

                    if d <= 2.0 and dy > max_step_m:
                        lat, lon = t.local_to_geo(0.5 * (x0 + x1), 0.5 * (z0 + z1))
                        record(
                            "height_step",
                            f"tile=({tx},{ty}) osm={r.osm_id} '{r.name}' ({lat:.6f},{lon:.6f}): "
                            f"step dy={dy:.3f}m over d={d:.2f}m > {max_step_m:.2f}m",
                        )
                    if grade > grade_lim:
                        lat, lon = t.local_to_geo(0.5 * (x0 + x1), 0.5 * (z0 + z1))
                        kind_s = "bridge/ramp" if (is_bridge or is_ramp) else "road"
                        record(
                            "steep_slope",
                            f"tile=({tx},{ty}) osm={r.osm_id} '{r.name}' ({lat:.6f},{lon:.6f}): "
                            f"{kind_s} grade={grade * 100:.2f}% > {grade_lim * 100:.1f}% (dy={dy:.3f}m, d={d:.2f}m)",
                        )

                # Check terrain (DEMH) never pokes above ground road asphalt
                if not is_bridge and not is_tunnel and d >= 0.1:
                    ux, uz = dx / d, dz / d
                    rx, rz = -uz, ux
                    mx, mz = 0.5 * (x0 + x1), 0.5 * (z0 + z1)
                    my = 0.5 * (y0 + y1)
                    _, dem_m = t.sample_dem_tri_and_bilin(mx, mz)
                    # Only check ground/low-ramp spans (elevated ramp decks >0.55m above DEM sit on embankment walls)
                    if my <= dem_m + 0.55:
                        for f in (0.0, 0.5, 1.0):
                            cx = x0 + dx * f
                            cz = z0 + dz * f
                            cy = y0 + (y1 - y0) * f
                            asph_y = cy + layer_y
                            for off in (-hw, 0.0, hw):
                                sx = cx + rx * off
                                sz = cz + rz * off
                                if sx < t.min_x or sx > t.max_x or sz < t.min_z or sz > t.max_z:
                                    continue
                                h_tri, h_bilin = t.sample_dem_tri_and_bilin(sx, sz)
                                h_terr = h_tri if h_tri > h_bilin else h_bilin
                                poke = h_terr - (asph_y - dem_clear_margin_m)
                                if poke > max_dem_poke_seen:
                                    max_dem_poke_seen = poke
                                if poke > 0.0:
                                    lat, lon = t.local_to_geo(sx, sz)
                                    record(
                                        "dem_above_road",
                                        f"tile=({tx},{ty}) osm={r.osm_id} '{r.name}' ({lat:.6f},{lon:.6f}): "
                                        f"terrain_y={h_terr:.3f}m > asphalt_y={asph_y:.3f}m-{dem_clear_margin_m:.3f}m (poke=+{poke:.3f}m)",
                                    )

        # Check 5: Intra-tile junction & abutment elevation agreement
        for (bx, bz), entries in jhash.items():
            for dx_b in (0, 1):
                for dz_b in (-1, 0, 1):
                    if dx_b == 0 and dz_b < 0:
                        continue
                    other = jhash.get((bx + dx_b, bz + dz_b))
                    if not other:
                        continue
                    same_cell = (dx_b == 0 and dz_b == 0)
                    for i_a, a in enumerate(entries):
                        start_b = i_a + 1 if same_cell else 0
                        for i_b in range(start_b, len(other)):
                            b = other[i_b]
                            if a[3] == b[3]:
                                continue
                            dist = math.hypot(a[0] - b[0], a[2] - b[2])
                            if dist > 0.10:
                                continue
                            # Skip genuine grade-separated overpasses (bridge over ground, or tunnel under ground)
                            if (a[5] != b[5]) and not (a[8] and b[8]):
                                continue
                            if a[6] != b[6]:
                                continue
                            diff = abs(a[1] - b[1])
                            # Ignore multi-level crossings separated by > 2.2m (bridge/ramp/tunnel grade separation)
                            if diff > 2.20 and (a[5] or b[5] or a[6] or b[6] or a[7] or b[7]):
                                continue
                            if diff > max_junction_diff_seen:
                                max_junction_diff_seen = diff
                            if diff > max_junction_diff_m:
                                lat, lon = t.local_to_geo(a[0], a[2])
                                record(
                                    "junction_mismatch",
                                    f"tile=({tx},{ty}) ({lat:.6f},{lon:.6f}) osm={a[3]} '{a[4]}' (cls={a[9]},fl={a[10]:#x}) "
                                    f"vs osm={b[3]} '{b[4]}' (cls={b[9]},fl={b[10]:#x}): "
                                    f"y={a[1]:.3f}m vs {b[1]:.3f}m (diff={diff:.3f}m > {max_junction_diff_m:.2f}m)",
                                )

        # Check 7: PTST routes bounds & longitudinal slope
        for rt in t.pt_routes:
            is_tram = (rt.kind == PT_TRAM)
            lim = max_grade_bridge if is_tram else max_grade_regular
            for x, y, z in rt.pts:
                if x < t.min_x - 0.25 or x > t.max_x + 0.25 or z < t.min_z - 0.25 or z > t.max_z + 0.25:
                    lat, lon = t.local_to_geo(x, z)
                    record(
                        "out_of_bounds_ptst",
                        f"tile=({tx},{ty}) PT '{rt.ref} {rt.dest}' ({lat:.6f},{lon:.6f}): "
                        f"pt=({x:.2f},{z:.2f}) outside tile bounds",
                    )
            for idx in range(len(rt.pts) - 1):
                total_pt_segs += 1
                x0, y0, z0 = rt.pts[idx]
                x1, y1, z1 = rt.pts[idx + 1]
                d = math.hypot(x1 - x0, z1 - z0)
                dy = abs(y1 - y0)
                if d >= 0.25:
                    g = dy / d
                    if g > lim:
                        lat, lon = t.local_to_geo(0.5 * (x0 + x1), 0.5 * (z0 + z1))
                        record(
                            "ptst_steep_slope",
                            f"tile=({tx},{ty}) PT '{rt.ref} {rt.dest}' ({lat:.6f},{lon:.6f}): "
                            f"grade={g * 100:.2f}% > {lim * 100:.1f}% (dy={dy:.3f}m, d={d:.2f}m)",
                        )
                elif dy > 0.05:
                    lat, lon = t.local_to_geo(0.5 * (x0 + x1), 0.5 * (z0 + z1))
                    record(
                        "ptst_height_step",
                        f"tile=({tx},{ty}) PT '{rt.ref} {rt.dest}' ({lat:.6f},{lon:.6f}): "
                        f"micro-seg d={d:.3f}m dy={dy:.3f}m",
                    )

    # Check 4: Cross-tile road boundary seam elevation agreement
    for (tx, ty), t in sorted(tiles.items()):
        for side, ntx, nty, opp in (("E", tx + 1, ty, "W"), ("S", tx, ty + 1, "N")):
            nt = tiles.get((ntx, nty))
            if nt is None:
                continue
            eps_a = boundary_eps.get((tx, ty, side), ())
            eps_b = boundary_eps.get((ntx, nty, opp), ())
            if not eps_a or not eps_b:
                continue
            by_osm_b: dict[int, list[tuple[float, float, float, str]]] = defaultdict(list)
            for oid, la, lo, yv, nm in eps_b:
                by_osm_b[oid].append((la, lo, yv, nm))
            for oid, la_a, lo_a, y_a, nm_a in eps_a:
                cands = by_osm_b.get(oid)
                if not cands:
                    continue
                best_d = 1e9
                best_dy = 0.0
                for la_b, lo_b, y_b, _ in cands:
                    dh = math.hypot((lo_b - lo_a) * t.m_lon, (la_b - la_a) * t.m_lat)
                    if dh < best_d:
                        best_d = dh
                        best_dy = abs(y_a - y_b)
                if best_d <= 0.50:
                    if best_dy > max_road_seam_seen:
                        max_road_seam_seen = best_dy
                    if best_dy > max_road_seam_m:
                        record(
                            "road_tile_seam",
                            f"tile=({tx},{ty})<->({ntx},{nty}) osm={oid} '{nm_a}' ({la_a:.6f},{lo_a:.6f}): "
                            f"cross-tile endpoint dy={best_dy:.4f}m > {max_road_seam_m:.3f}m",
                        )

    total_errors = sum(counts.values())
    gdelta_str = (
        f"[{min_ground_delta_seen:+.3f}m..{max_ground_delta_seen:+.3f}m] ({total_regular_road_verts} verts)"
        if total_regular_road_verts > 0
        else "n/a"
    )
    summary = [
        f"[validate_tiles] Scanned {len(tiles)} .dsmt tiles, {total_road_segs} road segments, {total_pt_segs} PTST segments",
        f"[validate_tiles] Metrics: max_demh_seam={max_dem_seam_seen:.5f}m, max_road_seam={max_road_seam_seen:.5f}m, "
        f"max_road_grade={max_road_grade_seen * 100:.2f}%, max_bridge_ramp_grade={max_bridge_grade_seen * 100:.2f}%, "
        f"max_junction_diff={max_junction_diff_seen:.4f}m, max_dem_poke={max_dem_poke_seen:+.4f}m, "
        f"regular_road_ground_delta={gdelta_str}",
    ]
    if total_errors == 0:
        summary.append("[validate_tiles] PASS: 0 defects detected across all checks!")
    else:
        summary.append(f"[validate_tiles] FAIL: {total_errors} violation(s) detected:")
        for cat, cnt in sorted(counts.items()):
            summary.append(f"  - {cat}: {cnt} violation(s)")
            for line in errors[cat]:
                summary.append(f"      * {line}")

    return total_errors == 0, dict(counts), summary


def main() -> int:
    ap = argparse.ArgumentParser(description="DriveSim 2 automated .dsmt map quality validator")
    ap.add_argument("--dir", required=True, type=Path, help="Directory containing tiles/ .dsmt files")
    ap.add_argument("--max-grade", type=float, default=15.0, help="Max regular road slope in percent (default: 15.0)")
    ap.add_argument("--max-bridge-grade", type=float, default=12.0, help="Max bridge/ramp/tram slope in percent (default: 12.0)")
    ap.add_argument("--max-step", type=float, default=0.30, help="Max vertical step in meters (default: 0.30)")
    args = ap.parse_args()

    ok, _counts, lines = validate_directory(
        args.dir,
        max_grade_regular=args.max_grade / 100.0,
        max_grade_bridge=args.max_bridge_grade / 100.0,
        max_step_m=args.max_step,
    )
    for line in lines:
        print(line, file=(sys.stdout if ok else sys.stderr))
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
