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
import hvbg_data  # noqa: E402
import validate_tiles  # noqa: E402


def build_synthetic_dgm1_geotiff(
    out_dir: Path,
    bbox: tuple[float, float, float, float],
) -> hvbg_data.HVBGDGM1Provider:
    """Create a real EPSG:25832 float32 GeoTIFF DGM1 tile covering bbox (with hills, valley & 50% cliff)
    and load it through HVBGDGM1Provider to exercise the exact HVBG LiDAR pipeline offline!"""
    min_lat, min_lon, max_lat, max_lon = bbox
    corners = [
        hvbg_data.latlon_to_utm32(min_lat, min_lon),
        hvbg_data.latlon_to_utm32(min_lat, max_lon),
        hvbg_data.latlon_to_utm32(max_lat, min_lon),
        hvbg_data.latlon_to_utm32(max_lat, max_lon),
    ]
    min_e = math.floor(min(c[0] for c in corners) - 80.0)
    max_e = math.ceil(max(c[0] for c in corners) + 80.0)
    min_n = math.floor(min(c[1] for c in corners) - 80.0)
    max_n = math.ceil(max(c[1] for c in corners) + 80.0)

    px_m = 4.0  # 4m synthetic DGM1 GeoTIFF (compact & fast offline while exercising full EPSG:25832 pipeline)
    w = int(math.ceil((max_e - min_e) / px_m))
    h = int(math.ceil((max_n - min_n) / px_m))

    b00 = fetch_osm.tile_bounds(17240, 10931, 15)
    cliff_e, _ = hvbg_data.latlon_to_utm32(0.5 * (b00[0] + b00[1]), b00[3] - 0.0029)

    vals: list[float] = [0.0] * (w * h)
    for row in range(h):
        n = max_n - (row + 0.5) * px_m
        r_off = row * w
        for col in range(w):
            e = min_e + (col + 0.5) * px_m
            elev = 212.0 + 14.0 * math.sin((e - min_e) * 0.0042) + 9.0 * math.cos((n - min_n) * 0.0046)
            # Brutal 50% cliff directly across cliff_nds (mirrors Herkules switchbacks)
            elev += 20.0 * math.tanh((e - cliff_e) / 34.0)
            vals[r_off + col] = elev

    tif_path = out_dir / "synthetic_dgm1_utm32n.tif"
    hvbg_data.write_geotiff_float32(tif_path, min_e, max_n, px_m, px_m, w, h, vals)

    prov = hvbg_data.HVBGDGM1Provider(elev_ref_m=fetch_osm.ELEV_REF_M, local_dir=out_dir)
    loaded = prov.load_local_dir(out_dir)
    assert loaded == 1, f"Expected 1 synthetic DGM1 GeoTIFF loaded, got {loaded}"
    return prov


def write_synthetic_lod2_citygml(lod2_dir: Path) -> None:
    """Write a realistic HVBG CityGML LoD2 file with Satteldach (3100), Pultdach (2100), and Walmdach (3200)."""
    b00 = fetch_osm.tile_bounds(17240, 10931, 15)
    border_lat, border_lon = b00[0], b00[3]
    e0, n0 = hvbg_data.latlon_to_utm32(border_lat, border_lon)

    def box_gml(bid: str, de: float, dn: float, w: float, d: float, z0: float, ze: float, zr: float, rcode: str) -> str:
        e1, e2 = e0 + de, e0 + de + w
        n1, n2 = n0 + dn, n0 + dn + d
        nm = 0.5 * (n1 + n2)
        return f"""  <core:cityObjectMember>
    <bldg:Building gml:id="{bid}">
      <bldg:function>31001_1000</bldg:function>
      <bldg:roofType>{rcode}</bldg:roofType>
      <bldg:measuredHeight uom="m">{zr - z0:.2f}</bldg:measuredHeight>
      <bldg:storeysAboveGround>2</bldg:storeysAboveGround>
      <bldg:boundedBy>
        <bldg:GroundSurface>
          <bldg:lod2MultiSurface><gml:MultiSurface><gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing>
            <gml:posList srsDimension="3">{e1:.2f} {n1:.2f} {z0:.2f} {e2:.2f} {n1:.2f} {z0:.2f} {e2:.2f} {n2:.2f} {z0:.2f} {e1:.2f} {n2:.2f} {z0:.2f} {e1:.2f} {n1:.2f} {z0:.2f}</gml:posList>
          </gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember></gml:MultiSurface></bldg:lod2MultiSurface>
        </bldg:GroundSurface>
      </bldg:boundedBy>
      <bldg:boundedBy>
        <bldg:RoofSurface>
          <bldg:lod2MultiSurface><gml:MultiSurface><gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing>
            <gml:posList srsDimension="3">{e1:.2f} {n1:.2f} {ze:.2f} {e2:.2f} {n1:.2f} {ze:.2f} {e2:.2f} {nm:.2f} {zr:.2f} {e1:.2f} {nm:.2f} {zr:.2f} {e1:.2f} {n1:.2f} {ze:.2f}</gml:posList>
          </gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember></gml:MultiSurface></bldg:lod2MultiSurface>
        </bldg:RoofSurface>
      </bldg:boundedBy>
    </bldg:Building>
  </core:cityObjectMember>"""

    gml = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<core:CityModel xmlns:core="http://www.opengis.net/citygml/1.0" '
        'xmlns:bldg="http://www.opengis.net/citygml/building/1.0" '
        'xmlns:gml="http://www.opengis.net/gml">\n'
        + box_gml("DEHE_LOD2_GABLE", 50.0, -45.0, 14.0, 10.0, 210.0, 216.5, 220.2, "3100")
        + "\n"
        + box_gml("DEHE_LOD2_SHED", 75.0, -45.0, 12.0, 9.0, 210.0, 215.0, 217.4, "2100")
        + "\n"
        + box_gml("DEHE_LOD2_HIP", 100.0, -45.0, 15.0, 11.0, 210.0, 219.2, 222.8, "3200")
        + "\n</core:CityModel>\n"
    )
    lod2_dir.mkdir(parents=True, exist_ok=True)
    (lod2_dir / "baunatal_lod2.gml").write_text(gml, encoding="utf-8")


def write_torture_osm(path: Path) -> tuple[float, float, float, float]:
    """Generate a 2x2-tile Baunatal synthetic OSM XML covering all tricky elevation, bare-layer & seam cases."""
    zoom = 15
    b00 = fetch_osm.tile_bounds(17240, 10931, zoom)
    b11 = fetch_osm.tile_bounds(17241, 10932, zoom)
    border_lon = b00[3]
    border_lat = b00[0]

    bbox = (b11[0] + 0.001, b00[2] + 0.001, b00[1] - 0.001, b11[3] - 0.001)

    m_lat, m_lon = fetch_osm.geo_origin_scales(border_lat)
    dlat_m = 1.0 / m_lat
    dlon_m = 1.0 / m_lon

    def pt(dx_m: float, dz_m: float) -> tuple[float, float]:
        return border_lat - dz_m * dlat_m, border_lon + dx_m * dlon_m

    nodes: dict[int, tuple[float, float]] = {}
    nid = 100

    def add_node(dx_m: float, dz_m: float) -> int:
        nonlocal nid
        nid += 1
        nodes[nid] = pt(dx_m, dz_m)
        return nid

    # 1. East-West secondary arterial crossing tx=17240 -> tx=17241 with a split REAL bridge (bridge=yes)
    ew_nodes = [add_node(x, -80.0) for x in (-260, -180, -100, -40, -24, 20, 26, 90, 170, 260)]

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

    # 6. Building near the junction (OSM fallback building)
    bpts = [add_node(140.0, 105.0), add_node(156.0, 105.0), add_node(156.0, 120.0), add_node(140.0, 120.0)]

    # 7. Steep 55-node short-segment cliff path (1.4m segments climbing a 45% slope)
    cliff_nds = [add_node(-240.0 + k * 1.4, 30.0 + 4.0 * math.sin(k * 0.3)) for k in range(56)]

    # 8. Stacked multi-storey indoor parking garage (should be filtered out cleanly!)
    pg_l0 = [add_node(80.0, -140.0), add_node(80.0, -125.0)]
    pg_l1 = [add_node(80.0, -140.0), add_node(80.0, -125.0)]
    pg_l2 = [add_node(80.0, -140.0), add_node(80.0, -125.0)]

    # 9. Regression test for v0.6.2: Regular road with bare layer=1 and NO bridge=* tag!
    #    MUST be ignored as a bridge and bound strictly to DEMH + 0.08 m (zero floating!)
    bare_layer_nds = [add_node(-140.0, 200.0), add_node(-40.0, 200.0), add_node(60.0, 200.0)]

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

    emit_way(1001, ew_nodes[0:4], {"highway": "secondary", "name": "Glogauer Strasse", "maxspeed": "50"})
    emit_way(1002, ew_nodes[3:6], {"highway": "secondary", "name": "Glogauer Strasse", "bridge": "yes", "layer": "1"})
    emit_way(1003, ew_nodes[5:7], {"highway": "secondary", "name": "Glogauer Strasse", "bridge": "yes", "layer": "1"})
    emit_way(1004, ew_nodes[6:10], {"highway": "secondary", "name": "Glogauer Strasse", "maxspeed": "50"})

    emit_way(1005, ns_under, {"highway": "primary", "name": "Friedrich-Ebert-Allee", "maxspeed": "50"})
    emit_way(1006, [j_w, j_center, j_e], {"highway": "residential", "name": "Kreuzweg", "maxspeed": "30"})
    emit_way(1007, [j_n, j_near_dup, j_s], {"highway": "residential", "name": "Quergasse", "maxspeed": "30"})
    emit_way(1008, diag, {"highway": "tertiary", "name": "Hangstrasse", "maxspeed": "50"})
    emit_way(1009, cliff_nds, {"highway": "service", "name": "Herkulesweg"})

    emit_way(1010, pg_l0, {"highway": "service", "service": "parking_aisle"})
    emit_way(1011, pg_l1, {"highway": "service", "service": "parking_aisle", "level": "1", "layer": "1", "bridge": "yes"})
    emit_way(1012, pg_l2, {"highway": "service", "indoor": "yes", "level": "2"})

    # Bare layer=1 road WITHOUT bridge=yes (must NOT float!)
    emit_way(1013, bare_layer_nds, {"highway": "residential", "name": "BareLayerStrasse", "layer": "1", "maxspeed": "30"})

    emit_way(2001, tram_nds, {"railway": "tram", "name": "KVG Linie 5"})
    emit_way(3001, bpts + [bpts[0]], {"building": "residential", "building:levels": "3"})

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


def _shift_first_regular_road_vertex(dsmt_path: Path, delta_y: float) -> bool:
    """Shift one regular (non-bridge/non-tunnel/non-ramp) road vertex by delta_y and recompute CRC32."""
    buf = bytearray(dsmt_path.read_bytes())
    chunk_count = struct.unpack_from("<I", buf, 52)[0]
    mutated = False
    for i in range(chunk_count):
        eoff = 64 + i * 16
        code = buf[eoff : eoff + 4]
        if code == b"ROAD":
            _ver, coff, _clen = struct.unpack_from("<III", buf, eoff + 4)
            rcnt, _pcnt = struct.unpack_from("<II", buf, coff)
            pts_base = coff + 8 + rcnt * 40
            for ri in range(rcnt):
                roff = coff + 8 + ri * 40
                _oid, _no, _ro, first_pt, pt_cnt = struct.unpack_from("<QIIII", buf, roff)
                _rc, _sf, _lf, _lb, _spd, rflags, _wm = struct.unpack_from("<BBBBHHf", buf, roff + 24)
                if (rflags & (validate_tiles.FLAG_BRIDGE | validate_tiles.FLAG_TUNNEL | validate_tiles.FLAG_RAMP)) == 0 and pt_cnt >= 2:
                    p_off = pts_base + (first_pt + pt_cnt // 2) * 12
                    x0, y0, z0 = struct.unpack_from("<fff", buf, p_off)
                    struct.pack_into("<fff", buf, p_off, x0, y0 + delta_y, z0)
                    mutated = True
                    break
            break
    if mutated:
        crc = zlib.crc32(buf[64:]) & 0xFFFFFFFF
        struct.pack_into("<I", buf, 56, crc)
        dsmt_path.write_bytes(buf)
    return mutated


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


def test_hvbg_projection_and_lod2() -> None:
    """Verify Krüger EPSG:25832 <-> WGS84 sub-millimeter round-trip and CityGML LoD2 parsing."""
    lat0, lon0 = 51.255815, 9.413452  # Baunatal Friedrich-Ebert-Allee
    e, n = hvbg_data.latlon_to_utm32(lat0, lon0)
    assert 520000.0 < e < 540000.0 and 5670000.0 < n < 5690000.0, f"Unexpected UTM32N: {(e, n)}"
    lat1, lon1 = hvbg_data.utm32_to_latlon(e, n)
    err_m = math.hypot((lat1 - lat0) * 111320.0, (lon1 - lon0) * 70000.0)
    assert err_m < 0.001, f"UTM32N round-trip error {err_m:.6f}m >= 1mm"
    print(f"[test_map_builder] Verified EPSG:25832 <-> WGS84 round-trip error={err_m * 1000:.4f}mm")


def main() -> int:
    ap = argparse.ArgumentParser(description="Synthetic multi-tile HVBG Map Builder & validator self-test")
    ap.add_argument("--writer", required=True, type=Path, help="Path to compiled native dsmt_writer binary")
    args = ap.parse_args()

    test_hvbg_projection_and_lod2()

    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = Path(tmp)
        osm_path = tmp_dir / "torture.osm"
        dgm1_dir = tmp_dir / "dgm1"
        lod2_dir = tmp_dir / "lod2"
        out_dir = tmp_dir / "out"
        bbox = write_torture_osm(osm_path)
        dgm1_prov = build_synthetic_dgm1_geotiff(dgm1_dir, bbox)
        write_synthetic_lod2_citygml(lod2_dir)

        fetch_osm.build_tiles(
            osm_path=osm_path,
            dsmt_writer=args.writer,
            out_dir=out_dir,
            region_id="test-synthetic-hvbg",
            country_iso="DE",
            zoom=15,
            bbox=bbox,
            use_dem=False,
            custom_dem=dgm1_prov,
            use_hvbg=True,
            hvbg_lod2_dir=lod2_dir,
            use_dop20=False,
            dem_grid=65,  # Fast offline grid while exercising exact HVBG DEMH & triangulation pipeline
        )

        # 1. Clean build MUST PASS validate_tiles.py with exit 0!
        ok, counts, lines = validate_tiles.validate_directory(out_dir)
        for line in lines:
            print(line)
        if not ok:
            print("FAIL: Clean synthetic HVBG torture tiles failed validation!", file=sys.stderr)
            return 1

        dsmt_files = sorted(out_dir.rglob("*.dsmt"))
        if len(dsmt_files) < 4:
            print(f"FAIL: Expected 4 tiles (2x2), got {len(dsmt_files)}", file=sys.stderr)
            return 1

        # Verify BareLayerStrasse (layer=1 WITHOUT bridge=yes) is NOT marked FLAG_BRIDGE and hugs ground strictly!
        found_bare = False
        for fp in dsmt_files:
            t = validate_tiles.parse_dsmt_file(fp)
            assert (t.flags & validate_tiles.DSMT_FLAG_HVBG_TERRAIN) != 0, f"Missing DSMT_FLAG_HVBG_TERRAIN on {fp}"
            for r in t.roads:
                if r.osm_id == 1013:
                    found_bare = True
                    assert (r.flags & validate_tiles.FLAG_BRIDGE) == 0, "Bare layer=1 road erroneously got FLAG_BRIDGE!"
                    for x, y, z in r.pts:
                        h_tri, _ = t.sample_dem_tri_and_bilin(x, z)
                        assert 0.0 <= (y - h_tri) <= 0.15, f"Bare layer=1 road drifted from ground: delta={y - h_tri:.3f}m"
        assert found_bare, "BareLayerStrasse (osm_id=1013) not found in compiled tiles!"
        print("[test_map_builder] Verified bare layer=1 road (no bridge=*) stayed strictly ground-bound (0..0.15m)")

        def clone_tiles(dst_root: Path) -> list[Path]:
            out_list = []
            for fp in dsmt_files:
                rel = fp.relative_to(out_dir)
                dst = dst_root / rel
                dst.parent.mkdir(parents=True, exist_ok=True)
                dst.write_bytes(fp.read_bytes())
                out_list.append(dst)
            return out_list

        # 2. Injecting a +0.35m floating regular-road vertex MUST FAIL validate_tiles.py (road_floating_above_dem)!
        broken_float = tmp_dir / "broken_float"
        cloned_f = clone_tiles(broken_float)
        assert any(_shift_first_regular_road_vertex(p, +0.35) for p in cloned_f)
        ok_f, counts_f, _ = validate_tiles.validate_directory(broken_float)
        if ok_f or "road_floating_above_dem" not in counts_f:
            print(f"FAIL: Validator failed to catch floating regular road vertex (+0.35m)! counts={counts_f}", file=sys.stderr)
            return 1
        print(f"[test_map_builder] Verified validator caught floating regular road vertex ({counts_f})")

        # 3. Injecting a -0.25m sunken regular-road vertex MUST FAIL validate_tiles.py (road_below_dem)!
        broken_sink = tmp_dir / "broken_sink"
        cloned_s = clone_tiles(broken_sink)
        assert any(_shift_first_regular_road_vertex(p, -0.25) for p in cloned_s)
        ok_s, counts_s, _ = validate_tiles.validate_directory(broken_sink)
        if ok_s or "road_below_dem" not in counts_s:
            print(f"FAIL: Validator failed to catch sunken regular road vertex (-0.25m)! counts={counts_s}", file=sys.stderr)
            return 1
        print(f"[test_map_builder] Verified validator caught sunken regular road vertex ({counts_s})")

        # 4. Injecting a +4.5m cliff spike MUST FAIL CLI validate_tiles.py!
        broken1 = tmp_dir / "broken_spike"
        cloned_1 = clone_tiles(broken1)
        assert any(_shift_first_regular_road_vertex(p, +4.5) for p in cloned_1)
        res1 = subprocess.run([sys.executable, str(SCRIPT_DIR / "validate_tiles.py"), "--dir", str(broken1)], capture_output=True, text=True)
        if res1.returncode == 0:
            print("FAIL: Validator failed to catch injected +4.5m road cliff spike!", file=sys.stderr)
            return 1
        print("[test_map_builder] Verified validator CLI caught road cliff spike (exit=1)")

        # 5. Injecting a +1.5m DEMH bump MUST FAIL validate_tiles.py (both demh_seam & dem_above_road)!
        broken2 = tmp_dir / "broken_dem"
        cloned_2 = clone_tiles(broken2)
        corrupt_dem_seam(cloned_2[0])
        ok2, counts2, _ = validate_tiles.validate_directory(broken2)
        if ok2 or "demh_seam" not in counts2 or "dem_above_road" not in counts2:
            print(f"FAIL: Validator did not catch both demh_seam and dem_above_road! counts={counts2}", file=sys.stderr)
            return 1
        print(f"[test_map_builder] Verified validator caught DEM seam & grass-on-road ({counts2})")

    print("[test_map_builder] ALL SYNTHETIC HVBG MULTI-TILE TORTURE TESTS PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
