#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""DriveSim 2 — Synthetic multi-tile torture test for fetch_osm.py + dsmt_writer + validate_tiles.py.

Verifies end-to-end:
1. Noisy DEM with radar spikes & steep 30% hillsides is smoothed, grade-limited, and DEMH-conformed.
2. Multi-segment split bridge (short 6m + long 45m connected bridge ways) gets ONE uniform clearance
   with smooth approach ramps and zero vertical cliffs (regression test for Glogauer Strasse 160% bug).
3. Roads & PTST transit routes crossing 2x2 Slippy tile borders are cleanly clipped with 0.000m seams.
4. 4-way road junction (including near-duplicate OSM nodes) agrees to millimeter accuracy.
5. validate_tiles.py PASSES (exit 0) on the built tiles and FAILS (exit 1) when defects are injected!
"""

from __future__ import annotations

import argparse
import math
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(SCRIPT_DIR))

import fetch_osm  # noqa: E402
import validate_tiles  # noqa: E402


def build_noisy_synthetic_dem(bbox: tuple[float, float, float, float]) -> fetch_osm.TerrariumDEM:
    """Create a 64x64-per-tile synthetic DEM with a valley, 50% mountainside cliff, and sharp +14m radar spikes."""
    min_lat, min_lon, max_lat, max_lon = bbox
    dem = fetch_osm.TerrariumDEM(zoom=fetch_osm.DEM_ZOOM)
    tx0, ty1 = fetch_osm.geo_to_tile(min_lat, min_lon, dem.zoom)
    tx1, ty0 = fetch_osm.geo_to_tile(max_lat, max_lon, dem.zoom)
    # Place a steep 50% mountain cliff (45m vertical rise over ~80m) directly through the western tile
    b00 = fetch_osm.tile_bounds(17240, 10931, 15)
    cliff_lon = b00[3] - 0.0029  # ~200m west of border_lon, directly across cliff_nds!
    sz = 64
    for tx in range(tx0 - 1, tx1 + 2):
        for ty in range(ty0 - 1, ty1 + 2):
            elevs = []
            lon_w = fetch_osm.tile_x_to_lon(tx, dem.zoom)
            lon_e = fetch_osm.tile_x_to_lon(tx + 1, dem.zoom)
            for py in range(sz):
                for px in range(sz):
                    gx = tx * sz + px
                    gy = ty * sz + py
                    plon = lon_w + (lon_e - lon_w) * ((px + 0.5) / sz)
                    # Base rolling hills + steep ridge + high-frequency radar noise + sharp +14m spike
                    h = 215.0 + 18.0 * math.sin(gx * 0.14) + 12.0 * math.cos(gy * 0.16)
                    h += 3.5 * math.sin(gx * 1.1) * math.cos(gy * 1.1)
                    # Brutal 50%+ mountainside cliff directly across cliff_nds (mirrors Herkules switchbacks)
                    h += 24.0 * math.tanh((plon - cliff_lon) / 0.00045)
                    if (px % 11 == 5) and (py % 11 == 5):
                        h += 14.0  # Brutal DSM roof/treetop radar spike!
                    elevs.append(h)
            dem.load_float_tile(tx, ty, sz, sz, elevs)
    dem.smooth_tiles(passes=2)
    return dem


def write_torture_osm(path: Path) -> tuple[float, float, float, float]:
    """Generate a 2x2-tile Baunatal synthetic OSM XML covering all tricky elevation & seam cases."""
    zoom = 15
    # Pick exact tile border between (17240, 10931) / (17241, 10931) / (17240, 10932) / (17241, 10932)
    b00 = fetch_osm.tile_bounds(17240, 10931, zoom)  # (min_lat, max_lat, min_lon, max_lon)
    b11 = fetch_osm.tile_bounds(17241, 10932, zoom)
    border_lon = b00[3]  # Exact East/West border between tx=17240 and tx=17241
    border_lat = b00[0]  # Exact North/South border between ty=10931 and ty=10932

    bbox = (b11[0] + 0.001, b00[2] + 0.001, b00[1] - 0.001, b11[3] - 0.001)

    m_lat, m_lon = fetch_osm.geo_origin_scales(border_lat)
    dlat_m = 1.0 / m_lat
    dlon_m = 1.0 / m_lon

    def pt(dx_m: float, dz_m: float) -> tuple[float, float]:
        # dx_m East (+), dz_m South (+) relative to (border_lat, border_lon)
        return border_lat - dz_m * dlat_m, border_lon + dx_m * dlon_m

    nodes: dict[int, tuple[float, float]] = {}
    nid = 100

    def add_node(dx_m: float, dz_m: float) -> int:
        nonlocal nid
        nid += 1
        nodes[nid] = pt(dx_m, dz_m)
        return nid

    # 1. East-West secondary arterial crossing tx=17240 -> tx=17241 with a split bridge (short 6m + long 44m)
    #    crossing over a North-South ground underpass!
    ew_nodes = [add_node(x, -80.0) for x in (-260, -180, -100, -40, -24, 20, 26, 90, 170, 260)]
    # Ramp west: ew_nodes[0..3], Bridge long (44m): ew_nodes[3..5], Bridge short (6m): ew_nodes[5..6], Ramp east: ew_nodes[6..9]

    # 2. North-South ground underpass passing beneath the bridge at x=0 AND crossing ty=10931 -> ty=10932
    ns_under = [add_node(0.0, z) for z in (-240, -140, -80, -20, 60, 140, 240)]

    # 3. 4-way ground junction at (120, 90) with a near-duplicate OSM node 0.07m away!
    j_center = add_node(120.0, 90.0)
    j_near_dup = add_node(120.07, 90.0)
    j_w = add_node(30.0, 90.0)
    j_e = add_node(220.0, 90.0)
    j_n = add_node(120.0, 10.0)
    j_s = add_node(120.0, 180.0)

    # 4. Diagonal road crossing all 4 tiles near the 4-tile corner
    diag = [add_node(-180.0 + k * 45.0, -180.0 + k * 45.0) for k in range(9)]

    # 5. Real railway=tram track crossing tile border with a Haltestelle stop
    tram_nds = [add_node(-220.0 + k * 55.0, 140.0) for k in range(9)]

    # 6. Building near the junction
    bpts = [add_node(140.0, 105.0), add_node(156.0, 105.0), add_node(156.0, 120.0), add_node(140.0, 120.0)]

    # 7. Steep 55-node short-segment cliff path (1.4m segments climbing a 45% slope, mirrors Herkules)
    cliff_nds = [add_node(-240.0 + k * 1.4, 30.0 + 4.0 * math.sin(k * 0.3)) for k in range(56)]

    # 8. Stacked multi-storey indoor parking garage (should be filtered out cleanly!)
    pg_l0 = [add_node(80.0, -140.0), add_node(80.0, -125.0)]
    pg_l1 = [add_node(80.0, -140.0), add_node(80.0, -125.0)]
    pg_l2 = [add_node(80.0, -140.0), add_node(80.0, -125.0)]

    lines = ['<?xml version="1.0" encoding="UTF-8"?>', '<osm version="0.6">']
    for k_id, (la, lo) in nodes.items():
        if k_id == tram_nds[4]:
            lines.append(
                f'  <node id="{k_id}" lat="{la:.8f}" lon="{lo:.8f}">'
                f'<tag k="railway" v="tram_stop"/><tag k="name" v="Baunatal Mitte"/><tag k="shelter" v="yes"/>'
                f'</node>'
            )
        else:
            lines.append(f'  <node id="{k_id}" lat="{la:.8f}" lon="{lo:.8f}"/>')

    def emit_way(wid: int, nds: list[int], tags: dict[str, str]) -> None:
        lines.append(f'  <way id="{wid}">')
        for n in nds:
            lines.append(f'    <nd ref="{n}"/>')
        for k, v in tags.items():
            lines.append(f'    <tag k="{k}" v="{v}"/>')
        lines.append('  </way>')

    # Split bridge & approaches
    emit_way(1001, ew_nodes[0:4], {"highway": "secondary", "name": "Glogauer Strasse", "maxspeed": "50"})
    emit_way(1002, ew_nodes[3:6], {"highway": "secondary", "name": "Glogauer Strasse", "bridge": "yes", "layer": "1"})
    emit_way(1003, ew_nodes[5:7], {"highway": "secondary", "name": "Glogauer Strasse", "bridge": "yes", "layer": "1"})
    emit_way(1004, ew_nodes[6:10], {"highway": "secondary", "name": "Glogauer Strasse", "maxspeed": "50"})

    # Underpass road (does NOT share a node with the bridge!)
    emit_way(1005, ns_under, {"highway": "primary", "name": "Friedrich-Ebert-Allee", "maxspeed": "50"})

    # 4-way junction (second way touches j_near_dup 7cm from j_center)
    emit_way(1006, [j_w, j_center, j_e], {"highway": "residential", "name": "Kreuzweg", "maxspeed": "30"})
    emit_way(1007, [j_n, j_near_dup, j_s], {"highway": "residential", "name": "Quergasse", "maxspeed": "30"})

    # Diagonal multi-tile road
    emit_way(1008, diag, {"highway": "tertiary", "name": "Hangstrasse", "maxspeed": "50"})

    # Steep short-segment cliff path (must converge via exact dual-Dijkstra with 0 slope/step/poke defects!)
    emit_way(1009, cliff_nds, {"highway": "service", "name": "Herkulesweg"})

    # Multi-storey indoor parking garage (ground entrance kept, upper indoor levels filtered out)
    emit_way(1010, pg_l0, {"highway": "service", "service": "parking_aisle"})
    emit_way(1011, pg_l1, {"highway": "service", "service": "parking_aisle", "level": "1", "layer": "1", "bridge": "yes"})
    emit_way(1012, pg_l2, {"highway": "service", "indoor": "yes", "level": "2"})

    # Tram track & building
    emit_way(2001, tram_nds, {"railway": "tram", "name": "KVG Linie 5"})
    emit_way(3001, bpts + [bpts[0]], {"building": "residential", "building:levels": "3"})

    # Transit route relations
    lines.append('  <relation id="5001">')
    lines.append('    <member type="way" ref="2001" role=""/>')
    lines.append('    <tag k="type" v="route"/><tag k="route" v="tram"/><tag k="ref" v="5"/><tag k="to" v="Baunatal"/>')
    lines.append('  </relation>')
    lines.append('  <relation id="5002">')
    lines.append('    <member type="way" ref="1005" role=""/>')
    lines.append('    <tag k="type" v="route"/><tag k="route" v="bus"/><tag k="ref" v="61"/><tag k="to" v="Großenritte"/>')
    lines.append('  </relation>')
    lines.append('</osm>')

    path.write_text("\n".join(lines), encoding="utf-8")
    return bbox


def corrupt_road_spike(dsmt_path: Path) -> None:
    """Inject a +4.5m vertical cliff into the first road point and recompute CRC32 so validator MUST fail."""
    buf = bytearray(dsmt_path.read_bytes())
    chunk_count = struct.unpack_from("<I", buf, 52)[0]
    for i in range(chunk_count):
        eoff = 64 + i * 16
        code = buf[eoff : eoff + 4]
        if code == b"ROAD":
            _ver, coff, _clen = struct.unpack_from("<III", buf, eoff + 4)
            rcnt, pcnt = struct.unpack_from("<II", buf, coff)
            if rcnt > 0 and pcnt >= 2:
                pts_base = coff + 8 + rcnt * 40
                x0, y0, z0 = struct.unpack_from("<fff", buf, pts_base)
                struct.pack_into("<fff", buf, pts_base, x0, y0 + 4.5, z0)
            break
    crc = zlib.crc32(buf[64:]) & 0xFFFFFFFF
    struct.pack_into("<I", buf, 56, crc)
    dsmt_path.write_bytes(buf)


def corrupt_dem_seam(dsmt_path: Path) -> None:
    """Raise DEMH border by +1.5m and recompute CRC32 so DEMH seam & terrain-poke checks MUST fail."""
    buf = bytearray(dsmt_path.read_bytes())
    chunk_count = struct.unpack_from("<I", buf, 52)[0]
    for i in range(chunk_count):
        eoff = 64 + i * 16
        code = buf[eoff : eoff + 4]
        if code == b"DEMH":
            _ver, coff, _clen = struct.unpack_from("<III", buf, eoff + 4)
            dw, dh = struct.unpack_from("<HH", buf, coff)
            for k in range(dw * dh):
                v = struct.unpack_from("<f", buf, coff + 4 + k * 4)[0]
                struct.pack_into("<f", buf, coff + 4 + k * 4, v + 1.5)
            break
    crc = zlib.crc32(buf[64:]) & 0xFFFFFFFF
    struct.pack_into("<I", buf, 56, crc)
    dsmt_path.write_bytes(buf)


def main() -> int:
    ap = argparse.ArgumentParser(description="Synthetic multi-tile Map Builder & validator self-test")
    ap.add_argument("--writer", required=True, type=Path, help="Path to compiled native dsmt_writer binary")
    args = ap.parse_args()

    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = Path(tmp)
        osm_path = tmp_dir / "torture.osm"
        out_dir = tmp_dir / "out"
        bbox = write_torture_osm(osm_path)
        dem = build_noisy_synthetic_dem(bbox)

        fetch_osm.build_tiles(
            osm_path=osm_path,
            dsmt_writer=args.writer,
            out_dir=out_dir,
            region_id="test-synthetic",
            country_iso="DE",
            zoom=15,
            bbox=bbox,
            use_dem=False,
            custom_dem=dem,
        )

        # 1. Clean build MUST PASS validate_tiles.py with exit 0!
        ok, counts, lines = validate_tiles.validate_directory(out_dir)
        for line in lines:
            print(line)
        if not ok:
            print("FAIL: Clean synthetic torture tiles failed validation!", file=sys.stderr)
            return 1

        dsmt_files = sorted(out_dir.rglob("*.dsmt"))
        if len(dsmt_files) < 4:
            print(f"FAIL: Expected 4 tiles (2x2), got {len(dsmt_files)}", file=sys.stderr)
            return 1

        # 2. Injecting a 4.5m cliff spike MUST FAIL validate_tiles.py!
        broken1 = tmp_dir / "broken_spike"
        (broken1 / "tiles" / "15").mkdir(parents=True)
        for fp in dsmt_files:
            rel = fp.relative_to(out_dir)
            dst = broken1 / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(fp.read_bytes())
        corrupt_road_spike(sorted(broken1.rglob("*.dsmt"))[0])
        res1 = subprocess.run([sys.executable, str(SCRIPT_DIR / "validate_tiles.py"), "--dir", str(broken1)], capture_output=True, text=True)
        if res1.returncode == 0:
            print("FAIL: Validator failed to catch injected +4.5m road cliff spike!", file=sys.stderr)
            return 1
        print("[test_map_builder] Verified validator caught road cliff spike (exit=1)")

        # 3. Injecting a +1.5m DEMH bump MUST FAIL validate_tiles.py (both demh_seam & dem_above_road)!
        broken2 = tmp_dir / "broken_dem"
        for fp in dsmt_files:
            rel = fp.relative_to(out_dir)
            dst = broken2 / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(fp.read_bytes())
        corrupt_dem_seam(sorted(broken2.rglob("*.dsmt"))[0])
        ok2, counts2, _ = validate_tiles.validate_directory(broken2)
        if ok2 or "demh_seam" not in counts2 or "dem_above_road" not in counts2:
            print(f"FAIL: Validator did not catch both demh_seam and dem_above_road! counts={counts2}", file=sys.stderr)
            return 1
        print(f"[test_map_builder] Verified validator caught DEM seam & grass-on-road ({counts2})")

    print("[test_map_builder] ALL SYNTHETIC MULTI-TILE TORTURE TESTS PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
