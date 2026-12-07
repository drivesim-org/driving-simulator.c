#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""DriveSim 2 v0.6.2 — Official Hesse Open Data (HVBG) provider module.

Data License: Data licence Germany – Zero – Version 2.0 (dl-de/zero-2-0)
Provider: Hessische Verwaltung für Bodenmanagement und Geoinformation (HVBG)
Portals: gds.hessen.de / opendata.hessen.de / inspire-hessen.de / geoportal.hessen.de

Provides three open-data services (zero authentication required):
  1. HVBGDGM1Provider — Official 1 m LiDAR bare-earth Digital Terrain Model (DGM1)
     via INSPIRE WCS 2.0.1 (ETRS89 / UTM 32N EPSG:25832, DHHN2016) or local GeoTIFF/XYZ.
  2. HVBGLoD2Provider — Official 3D Cadastral Buildings (LoD2) with true heights and
     pitched roof geometry via CityGML/INSPIRE GML (local or live INSPIRE bu-core3d WFS /
     Geoportal Hessen OGC API Features).
  3. HVBGDOP20Provider — Official 20 cm Digital Orthophotos (DOP20) via INSPIRE / HVBG WMS,
     encoded to compact WebP tiles for WebGL2 terrain texturing.
"""

from __future__ import annotations

import concurrent.futures
import io
import json
import math
import struct
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import xml.etree.ElementTree as ET
import zipfile
from dataclasses import dataclass
from pathlib import Path

try:
    import numpy as np
except ImportError:
    np = None  # Pure-Python fallback used when NumPy is unavailable

try:
    from osgeo import gdal
    gdal.UseExceptions()
except ImportError:
    gdal = None

try:
    from PIL import Image
except ImportError:
    Image = None

# GRS80 / WGS84 Ellipsoid & UTM Zone 32N (EPSG:25832) constants
_WGS84_A = 6378137.0
_WGS84_F = 1.0 / 298.257223563
_UTM_K0 = 0.9996
_UTM32_LON0_RAD = math.radians(9.0)
_UTM_FE = 500000.0
_UTM_FN = 0.0

# Precomputed Krüger series coefficients for GRS80/WGS84 (sub-millimeter accuracy)
_N1 = _WGS84_F / (2.0 - _WGS84_F)
_N2 = _N1 * _N1
_N3 = _N2 * _N1
_N4 = _N2 * _N2
_KRUGER_A = (_WGS84_A / (1.0 + _N1)) * (1.0 + _N2 / 4.0 + _N4 / 64.0)
_ALPHA = (
    0.0,
    0.5 * _N1 - (2.0 / 3.0) * _N2 + (5.0 / 16.0) * _N3 + (41.0 / 180.0) * _N4,
    (13.0 / 48.0) * _N2 - (3.0 / 5.0) * _N3 + (557.0 / 1440.0) * _N4,
    (61.0 / 240.0) * _N3 - (103.0 / 140.0) * _N4,
    (49561.0 / 161280.0) * _N4,
)
_BETA = (
    0.0,
    0.5 * _N1 - (2.0 / 3.0) * _N2 + (37.0 / 96.0) * _N3 - (1.0 / 360.0) * _N4,
    (1.0 / 48.0) * _N2 + (1.0 / 15.0) * _N3 - (437.0 / 1440.0) * _N4,
    (17.0 / 480.0) * _N3 - (37.0 / 840.0) * _N4,
    (4397.0 / 161280.0) * _N4,
)
_DELTA = (
    0.0,
    2.0 * _N1 - (2.0 / 3.0) * _N2 - 2.0 * _N3 + (116.0 / 45.0) * _N4,
    (7.0 / 3.0) * _N2 - (8.0 / 5.0) * _N3 - (227.0 / 45.0) * _N4,
    (56.0 / 15.0) * _N3 - (136.0 / 35.0) * _N4,
    (4279.0 / 630.0) * _N4,
)
_E_ECC = math.sqrt(2.0 * _WGS84_F - _WGS84_F * _WGS84_F)

# Official HVBG endpoints (dl-de/zero-2-0)
HVBG_DGM1_WCS_URL = "https://inspire-hessen.de/raster/dgm1/ows"
HVBG_LOD2_WFS_URL = "https://inspire-hessen.de/ows/services/org.2.ef07833e-78a6-4c2c-a895-e31de788aac3_wfs"
HVBG_LOD2_OAF_URL = "https://www.geoportal.hessen.de/spatial-objects/831/collections/bu-core3d:Building/items"
HVBG_DOP20_INSPIRE_WMS_URL = "https://inspire-hessen.de/raster/wms/dop20/ows"
HVBG_DOP20_LIKA_WMS_URL = "https://www.gds-srv.hessen.de/cgi-bin/lika-services/ogc-free-images.ows"

USER_AGENT = "DriveSim2-MapBuilder/0.6.2 (https://c.drivesim.org; AGPL-3.0)"

# Hesse bounding box (WGS84)
HESSE_MIN_LAT = 49.30
HESSE_MAX_LAT = 51.70
HESSE_MIN_LON = 7.70
HESSE_MAX_LON = 10.30

# AdV German CityGML LoD2 roofType codes -> DriveSim ds_roof_shape_t
# 0=FLAT, 1=GABLED, 2=HIPPED, 3=PYRAMIDAL, 4=SHED
ADV_ROOF_CODE_MAP = {
    "1000": 0,  # Flachdach
    "2100": 4,  # Pultdach (shed / monopitch)
    "2200": 4,  # Versetztes Pultdach
    "3100": 1,  # Satteldach (gabled)
    "3200": 2,  # Walmdach (hipped)
    "3300": 2,  # Krüppelwalmdach (half-hipped)
    "3400": 2,  # Mansarddach
    "3500": 1,  # Zeltdach/Mansard variant -> gabled
    "3600": 1,  # Tonnendach -> gabled approx
    "3700": 3,  # Zeltdach (pyramidal)
    "3800": 4,  # Sheddach
    "3900": 3,  # Kegeldach / Kuppel
    "4000": 0,  # Mischform -> flat/auto
    "5000": 1,  # Sonstiges -> gabled
    # INSPIRE / text synonyms
    "flat": 0,
    "flachdach": 0,
    "gabled": 1,
    "satteldach": 1,
    "hipped": 2,
    "walmdach": 2,
    "half-hipped": 2,
    "krüppelwalmdach": 2,
    "pyramidal": 3,
    "zeltdach": 3,
    "monopitch": 4,
    "shed": 4,
    "skillion": 4,
    "pultdach": 4,
}


def bbox_in_hesse(min_lat: float, min_lon: float, max_lat: float, max_lon: float) -> bool:
    return not (
        max_lat < HESSE_MIN_LAT
        or min_lat > HESSE_MAX_LAT
        or max_lon < HESSE_MIN_LON
        or min_lon > HESSE_MAX_LON
    )


def latlon_to_utm32(lat: float, lon: float) -> tuple[float, float]:
    """Convert WGS84 (lat, lon) degrees to ETRS89 / UTM Zone 32N (Easting, Northing) meters."""
    phi = math.radians(lat)
    lam = math.radians(lon) - _UTM32_LON0_RAD
    s_phi = math.sin(phi)
    t = math.sinh(math.atanh(s_phi) - _E_ECC * math.atanh(_E_ECC * s_phi))
    xi_p = math.atan2(t, math.cos(lam))
    eta_p = math.atanh(math.sin(lam) / math.hypot(1.0, t))

    xi = xi_p
    eta = eta_p
    for j in range(1, 5):
        a = _ALPHA[j]
        xi += a * math.sin(2.0 * j * xi_p) * math.cosh(2.0 * j * eta_p)
        eta += a * math.cos(2.0 * j * xi_p) * math.sinh(2.0 * j * eta_p)

    easting = _UTM_FE + _UTM_K0 * _KRUGER_A * eta
    northing = _UTM_FN + _UTM_K0 * _KRUGER_A * xi
    return easting, northing


def utm32_to_latlon(easting: float, northing: float) -> tuple[float, float]:
    """Convert ETRS89 / UTM Zone 32N (Easting, Northing) meters to WGS84 (lat, lon) degrees."""
    xi = (northing - _UTM_FN) / (_UTM_K0 * _KRUGER_A)
    eta = (easting - _UTM_FE) / (_UTM_K0 * _KRUGER_A)

    xi_p = xi
    eta_p = eta
    for j in range(1, 5):
        b = _BETA[j]
        xi_p -= b * math.sin(2.0 * j * xi) * math.cosh(2.0 * j * eta)
        eta_p -= b * math.cos(2.0 * j * xi) * math.sinh(2.0 * j * eta)

    chi = math.asin(max(-1.0, min(1.0, math.sin(xi_p) / math.cosh(eta_p))))
    phi = chi
    for j in range(1, 5):
        phi += _DELTA[j] * math.sin(2.0 * j * chi)
    lam = _UTM32_LON0_RAD + math.atan2(math.sinh(eta_p), math.cos(xi_p))
    return math.degrees(phi), math.degrees(lam)


def latlon_to_mercator(lat: float, lon: float) -> tuple[float, float]:
    """Convert WGS84 (lat, lon) degrees to Web Mercator EPSG:3857 (x, y) meters."""
    mx = lon * 20037508.342789244 / 180.0
    my = math.log(math.tan(math.pi * 0.25 + math.radians(lat) * 0.5)) * 6378137.0
    return mx, my


def _http_get(url: str, timeout: float = 30.0, retries: int = 3) -> bytes:
    last_exc: Exception | None = None
    for attempt in range(retries):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                return resp.read()
        except Exception as exc:
            last_exc = exc
            if attempt + 1 < retries:
                time.sleep(0.8 * (attempt + 1))
    assert last_exc is not None
    raise last_exc


# =============================================================================
# GeoTIFF Float32 Reader & Writer (GDAL primary + pure-Python fallback)
# =============================================================================

@dataclass
class GeoRasterTile:
    """Georeferenced float32 elevation raster in EPSG:25832 (North-up rows)."""
    min_e: float
    max_n: float
    px_w: float   # meters per pixel (+E)
    px_h: float   # meters per pixel (-N, positive value)
    width: int
    height: int
    nodata: float
    data: object  # numpy.ndarray (H, W) float32 OR list[float] of length W*H

    @property
    def max_e(self) -> float:
        return self.min_e + self.width * self.px_w

    @property
    def min_n(self) -> float:
        return self.max_n - self.height * self.px_h


def write_geotiff_float32(
    path: Path,
    min_e: float,
    max_n: float,
    px_w: float,
    px_h: float,
    width: int,
    height: int,
    values_row_major: list[float],
) -> None:
    """Write a minimal valid uncompressed 32-bit float GeoTIFF with ModelPixelScale & ModelTiepoint tags.

    Used by offline unit tests so the real GeoTIFF reader path is tested without network access.
    """
    assert len(values_row_major) == width * height
    pixel_bytes = struct.pack(f"<{width * height}f", *values_row_major)
    scale_bytes = struct.pack("<3d", px_w, px_h, 0.0)
    tie_bytes = struct.pack("<6d", 0.0, 0.0, 0.0, min_e, max_n, 0.0)

    # Header (8) + IFD (2 + 12*12 + 4 = 150) + extra values + pixel data
    ifd_off = 8
    n_entries = 12
    extra_off = ifd_off + 2 + n_entries * 12 + 4
    scale_off = extra_off
    tie_off = scale_off + len(scale_bytes)
    data_off = tie_off + len(tie_bytes)

    entries = [
        (256, 4, 1, width),             # ImageWidth
        (257, 4, 1, height),            # ImageLength
        (258, 3, 1, 32),                # BitsPerSample = 32
        (259, 3, 1, 1),                 # Compression = None
        (262, 3, 1, 1),                 # PhotometricInterpretation = MinIsBlack
        (273, 4, 1, data_off),          # StripOffsets
        (277, 3, 1, 1),                 # SamplesPerPixel = 1
        (278, 4, 1, height),            # RowsPerStrip
        (279, 4, 1, len(pixel_bytes)),  # StripByteCounts
        (339, 3, 1, 3),                 # SampleFormat = IEEE Float
        (33550, 12, 3, scale_off),      # ModelPixelScaleTag (DOUBLE[3])
        (33922, 12, 6, tie_off),        # ModelTiepointTag (DOUBLE[6])
    ]
    entries.sort(key=lambda e: e[0])

    buf = bytearray()
    buf.extend(struct.pack("<2sHI", b"II", 42, ifd_off))
    buf.extend(struct.pack("<H", n_entries))
    for tag, typ, cnt, val in entries:
        buf.extend(struct.pack("<HHII", tag, typ, cnt, val))
    buf.extend(struct.pack("<I", 0))
    buf.extend(scale_bytes)
    buf.extend(tie_bytes)
    buf.extend(pixel_bytes)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(bytes(buf))


def _read_geotiff_pure_python(raw: bytes) -> GeoRasterTile | None:
    """Minimal pure-Python reader for uncompressed Float32 GeoTIFF (used when GDAL is not installed)."""
    if len(raw) < 16:
        return None
    if raw[:2] == b"II":
        end = "<"
    elif raw[:2] == b"MM":
        end = ">"
    else:
        return None
    magic, ifd_off = struct.unpack_from(f"{end}HI", raw, 2)
    if magic != 42 or ifd_off + 2 > len(raw):
        return None

    n_ent = struct.unpack_from(f"{end}H", raw, ifd_off)[0]
    tags: dict[int, tuple[int, int, int, bytes]] = {}
    type_sizes = {1: 1, 2: 1, 3: 2, 4: 4, 5: 8, 11: 4, 12: 8}
    pos = ifd_off + 2
    for _ in range(n_ent):
        if pos + 12 > len(raw):
            break
        tag, typ, cnt = struct.unpack_from(f"{end}HHI", raw, pos)
        val_field = raw[pos + 8 : pos + 12]
        val_off = struct.unpack_from(f"{end}I", raw, pos + 8)[0]
        tags[tag] = (typ, cnt, val_off, val_field)
        pos += 12

    def read_vals(tag: int) -> list:
        if tag not in tags:
            return []
        typ, cnt, val_off, val_field = tags[tag]
        tsize = type_sizes.get(typ, 1)
        total = tsize * cnt
        src = val_field[:total] if total <= 4 else raw[val_off : val_off + total]
        fmt_ch = {1: "B", 3: "H", 4: "I", 11: "f", 12: "d"}.get(typ)
        if not fmt_ch or len(src) < total:
            return []
        return list(struct.unpack_from(f"{end}{cnt}{fmt_ch}", src, 0))

    w_l = read_vals(256)
    h_l = read_vals(257)
    bps_l = read_vals(258)
    comp_l = read_vals(259)
    offsets = read_vals(273)
    counts = read_vals(279)
    scale = read_vals(33550)
    tie = read_vals(33922)
    if not w_l or not h_l or not scale or not tie or len(scale) < 2 or len(tie) < 6:
        return None
    w, h = int(w_l[0]), int(h_l[0])
    comp = int(comp_l[0]) if comp_l else 1
    bps = int(bps_l[0]) if bps_l else 32
    px_w = float(scale[0])
    px_h = abs(float(scale[1]))
    min_e = float(tie[3]) - float(tie[0]) * px_w
    max_n = float(tie[4]) + float(tie[1]) * px_h

    if comp == 1 and bps == 32 and offsets and counts:
        pixels = bytearray()
        for off, cnt in zip(offsets, counts):
            pixels.extend(raw[off : off + cnt])
        if len(pixels) >= w * h * 4:
            vals = list(struct.unpack_from(f"{end}{w * h}f", pixels, 0))
            data = np.array(vals, dtype=np.float32).reshape((h, w)) if np is not None else vals
            return GeoRasterTile(min_e=min_e, max_n=max_n, px_w=px_w, px_h=px_h, width=w, height=h, nodata=-9999.0, data=data)

    # Try Pillow for compressed float32 TIFFs when GDAL is absent
    if Image is not None:
        try:
            img = Image.open(io.BytesIO(raw))
            if np is not None:
                arr = np.asarray(img, dtype=np.float32)
            else:
                arr = list(img.getdata())
            return GeoRasterTile(min_e=min_e, max_n=max_n, px_w=px_w, px_h=px_h, width=img.width, height=img.height, nodata=-9999.0, data=arr)
        except Exception:
            return None
    return None


def read_geotiff_float32(path_or_bytes: Path | bytes) -> GeoRasterTile | None:
    """Read a 32-bit float GeoTIFF (EPSG:25832) via GDAL (LZW/Deflate/tiled) or pure-Python fallback."""
    if gdal is not None:
        vsi_path: str | None = None
        try:
            if isinstance(path_or_bytes, Path):
                ds = gdal.Open(str(path_or_bytes))
            else:
                vsi_path = f"/vsimem/hvbg_{time.time_ns()}.tif"
                gdal.FileFromMemBuffer(vsi_path, path_or_bytes)
                ds = gdal.Open(vsi_path)
            if ds is not None:
                gt = ds.GetGeoTransform()
                band = ds.GetRasterBand(1)
                nd = band.GetNoDataValue()
                nodata = float(nd) if nd is not None else -9999.0
                w, h = ds.RasterXSize, ds.RasterYSize
                if np is not None:
                    arr = band.ReadAsArray().astype(np.float32)
                else:
                    raw_f = band.ReadRaster(0, 0, w, h, buf_type=gdal.GDT_Float32)
                    arr = list(struct.unpack(f"<{w * h}f", raw_f))
                ds = None
                if vsi_path is not None:
                    gdal.Unlink(vsi_path)
                min_e = float(gt[0])
                px_w = abs(float(gt[1]))
                max_n = float(gt[3])
                px_h = abs(float(gt[5]))
                if px_w > 0.0 and px_h > 0.0 and w >= 2 and h >= 2:
                    return GeoRasterTile(
                        min_e=min_e, max_n=max_n, px_w=px_w, px_h=px_h,
                        width=w, height=h, nodata=nodata, data=arr,
                    )
        except Exception as exc:
            if vsi_path is not None:
                try:
                    gdal.Unlink(vsi_path)
                except Exception:
                    pass
            print(f"[hvbg] GDAL GeoTIFF read warning: {exc}", file=sys.stderr)

    raw = path_or_bytes.read_bytes() if isinstance(path_or_bytes, Path) else path_or_bytes
    return _read_geotiff_pure_python(raw)


# =============================================================================
# 1. HVBG DGM1 Bare-Earth 1 m LiDAR Elevation Provider (INSPIRE WCS 2.0.1)
# =============================================================================

class HVBGDGM1Provider:
    """Fetches, caches, and area-averages official HVBG DGM1 (1 m LiDAR bare-earth) GeoTIFFs."""

    def __init__(
        self,
        elev_ref_m: float = 200.0,
        cache_dir: Path | None = None,
        local_dir: Path | None = None,
        fallback_dem=None,
    ):
        self.elev_ref_m = elev_ref_m
        self.cache_dir = (cache_dir / "dgm1") if cache_dir is not None else None
        self.local_dir = local_dir
        self.fallback_dem = fallback_dem
        self.rasters: list[GeoRasterTile] = []
        self.coverage_id = "he_dgm1"
        self.axis_e = "e"
        self.axis_n = "n"
        self.fetched_chunks = 0
        self.cached_chunks = 0

    def load_local_dir(self, dgm1_dir: Path) -> int:
        loaded = 0
        if not dgm1_dir.is_dir():
            return 0
        for fp in sorted(dgm1_dir.rglob("*.tif")) + sorted(dgm1_dir.rglob("*.tiff")):
            r = read_geotiff_float32(fp)
            if r is not None:
                self.rasters.append(r)
                loaded += 1
        if loaded:
            print(f"[hvbg-dgm1] Loaded {loaded} local DGM1 GeoTIFF tiles from {dgm1_dir}")
        return loaded

    def _probe_wcs_axes(self) -> None:
        """Auto-detect exact WCS 2.0.1 coverageId and axis labels if default probe fails."""
        try:
            url = f"{HVBG_DGM1_WCS_URL}?service=WCS&version=2.0.1&request=GetCapabilities"
            raw = _http_get(url, timeout=20.0, retries=2)
            root = ET.fromstring(raw)
            for el in root.iter():
                if el.tag.endswith("CoverageId") and el.text:
                    cid = el.text.strip()
                    if "dgm1" in cid.lower():
                        self.coverage_id = cid
                        break
            desc_url = (
                f"{HVBG_DGM1_WCS_URL}?service=WCS&version=2.0.1&request=DescribeCoverage"
                f"&coverageid={urllib.parse.quote(self.coverage_id)}"
            )
            raw_d = _http_get(desc_url, timeout=20.0, retries=2)
            root_d = ET.fromstring(raw_d)
            for el in root_d.iter():
                if el.tag.endswith("Envelope") and "axisLabels" in el.attrib:
                    parts = el.attrib["axisLabels"].split()
                    if len(parts) >= 2:
                        self.axis_e, self.axis_n = parts[0], parts[1]
                        break
            print(f"[hvbg-dgm1] WCS DescribeCoverage: id={self.coverage_id}, axes=({self.axis_e}, {self.axis_n})")
        except Exception as exc:
            print(f"[hvbg-dgm1] WCS capabilities probe warning: {exc}", file=sys.stderr)

    def _fetch_one_chunk(self, e0: int, n0: int, e1: int, n1: int) -> tuple[GeoRasterTile | None, bool]:
        cache_path = (self.cache_dir / f"dgm1_{e0}_{n0}_{e1}_{n1}.tif") if self.cache_dir else None
        if cache_path is not None and cache_path.is_file() and cache_path.stat().st_size > 1024:
            r = read_geotiff_float32(cache_path)
            if r is not None:
                return r, True

        url = (
            f"{HVBG_DGM1_WCS_URL}?request=GetCoverage&service=WCS&version=2.0.1"
            f"&coverageid={urllib.parse.quote(self.coverage_id)}"
            f"&FORMAT=GTIFF"
            f"&SUBSET={self.axis_e}({e0},{e1})&SUBSET={self.axis_n}({n0},{n1})"
        )
        raw = _http_get(url, timeout=45.0, retries=3)
        if not (raw[:2] in (b"II", b"MM") and len(raw) > 512):
            raise ValueError(f"Non-TIFF WCS response ({raw[:160]!r})")
        r = read_geotiff_float32(raw)
        if r is None:
            raise ValueError("Failed to decode HVBG DGM1 GeoTIFF")
        if cache_path is not None:
            cache_path.parent.mkdir(parents=True, exist_ok=True)
            cache_path.write_bytes(raw)
        return r, False

    def prefetch_bbox(
        self,
        min_lat: float,
        min_lon: float,
        max_lat: float,
        max_lon: float,
        chunk_m: int = 2000,
        overlap_m: int = 16,
        max_workers: int = 4,
    ) -> int:
        if self.local_dir is not None:
            self.load_local_dir(self.local_dir)
            if self.rasters:
                return len(self.rasters)

        if not bbox_in_hesse(min_lat, min_lon, max_lat, max_lon):
            print("[hvbg-dgm1] Region outside Hesse; skipping HVBG DGM1 WCS")
            return 0

        # Compute full UTM32N bounding envelope from all 4 geographic corners
        corners = [
            latlon_to_utm32(min_lat, min_lon),
            latlon_to_utm32(min_lat, max_lon),
            latlon_to_utm32(max_lat, min_lon),
            latlon_to_utm32(max_lat, max_lon),
        ]
        min_e = int(math.floor((min(c[0] for c in corners) - 64.0) / chunk_m)) * chunk_m
        max_e = int(math.ceil((max(c[0] for c in corners) + 64.0) / chunk_m)) * chunk_m
        min_n = int(math.floor((min(c[1] for c in corners) - 64.0) / chunk_m)) * chunk_m
        max_n = int(math.ceil((max(c[1] for c in corners) + 64.0) / chunk_m)) * chunk_m

        tasks: list[tuple[int, int, int, int]] = []
        for e0 in range(min_e, max_e, chunk_m):
            for n0 in range(min_n, max_n, chunk_m):
                tasks.append((e0 - overlap_m, n0 - overlap_m, e0 + chunk_m + overlap_m, n0 + chunk_m + overlap_m))

        if not tasks:
            return 0

        # Probe first chunk sequentially so we can auto-detect WCS axes if needed
        first = tasks[0]
        try:
            r0, from_cache = self._fetch_one_chunk(*first)
            if r0 is not None:
                self.rasters.append(r0)
                if from_cache:
                    self.cached_chunks += 1
                else:
                    self.fetched_chunks += 1
        except Exception as first_exc:
            print(f"[hvbg-dgm1] First WCS chunk failed ({first_exc}); probing DescribeCoverage...", file=sys.stderr)
            self._probe_wcs_axes()
            try:
                r0, from_cache = self._fetch_one_chunk(*first)
                if r0 is not None:
                    self.rasters.append(r0)
                    if from_cache:
                        self.cached_chunks += 1
                    else:
                        self.fetched_chunks += 1
            except Exception as exc2:
                print(f"[hvbg-dgm1] Warning: HVBG DGM1 WCS unavailable: {exc2}", file=sys.stderr)
                return 0

        remaining = tasks[1:]
        if remaining:
            with concurrent.futures.ThreadPoolExecutor(max_workers=max_workers) as pool:
                fut_map = {pool.submit(self._fetch_one_chunk, *t): t for t in remaining}
                for fut in concurrent.futures.as_completed(fut_map):
                    try:
                        r, from_cache = fut.result()
                        if r is not None:
                            self.rasters.append(r)
                            if from_cache:
                                self.cached_chunks += 1
                            else:
                                self.fetched_chunks += 1
                    except Exception as exc:
                        print(f"[hvbg-dgm1] Chunk {fut_map[fut]} failed: {exc}", file=sys.stderr)

        print(
            f"[hvbg-dgm1] Ready: {len(self.rasters)}/{len(tasks)} DGM1 1m LiDAR GeoTIFF chunks "
            f"(fetched={self.fetched_chunks}, cached={self.cached_chunks}, gdal={'yes' if gdal else 'no'})"
        )
        return len(self.rasters)

    def _sample_raster_avg(self, r: GeoRasterTile, e: float, n: float, half_win_px: int = 1) -> float | None:
        """Area-average (2*half_win_px+1)^2 window around (e, n) in 1m DGM1 raster, ignoring NoData."""
        fx = (e - r.min_e) / r.px_w - 0.5
        fy = (r.max_n - n) / r.px_h - 0.5
        if fx < -0.5 or fx > r.width - 0.5 or fy < -0.5 or fy > r.height - 0.5:
            return None

        cx = max(0, min(r.width - 1, int(round(fx))))
        cy = max(0, min(r.height - 1, int(round(fy))))
        x0 = max(0, cx - half_win_px)
        x1 = min(r.width - 1, cx + half_win_px)
        y0 = max(0, cy - half_win_px)
        y1 = min(r.height - 1, cy + half_win_px)

        if np is not None and isinstance(r.data, np.ndarray):
            sub = r.data[y0 : y1 + 1, x0 : x1 + 1]
            valid = sub[np.isfinite(sub) & (sub > -500.0) & (sub < 8900.0) & (np.abs(sub - r.nodata) > 1.0)]
            if valid.size == 0:
                return None
            return float(valid.mean())

        vals = r.data
        w = r.width
        s = 0.0
        cnt = 0
        for py in range(y0, y1 + 1):
            row = py * w
            for px in range(x0, x1 + 1):
                v = float(vals[row + px])
                if math.isfinite(v) and -500.0 < v < 8900.0 and abs(v - r.nodata) > 1.0:
                    s += v
                    cnt += 1
        return (s / cnt) if cnt > 0 else None

    def sample_rel_y(self, lat: float, lon: float) -> float:
        if self.rasters:
            e, n = latlon_to_utm32(lat, lon)
            for r in self.rasters:
                if r.min_e <= e <= r.max_e and r.min_n <= n <= r.max_n:
                    v = self._sample_raster_avg(r, e, n, half_win_px=1)
                    if v is not None:
                        return v - self.elev_ref_m
        if self.fallback_dem is not None:
            return self.fallback_dem.sample_rel_y(lat, lon)
        return 0.0

    def fill_grid_rel_y(self, grid_lat: list[float], grid_lon: list[float]) -> list[float]:
        """Fast vectorized downsampling of all loaded 1m DGM1 GeoTIFFs onto a (gh, gw) lat/lon grid.

        Uses area-averaged 3x3 box filtering (3m bare-earth kernel) on the 1m DGM1 rasters so
        downsampling to ~4-6m DEMH has zero aliasing or single-pixel spikes.
        """
        gh = len(grid_lat)
        gw = len(grid_lon)
        total = gw * gh

        if not self.rasters:
            out = [0.0] * total
            if self.fallback_dem is not None:
                for gz in range(gh):
                    la = grid_lat[gz]
                    row = gz * gw
                    for gx in range(gw):
                        out[row + gx] = self.fallback_dem.sample_rel_y(la, grid_lon[gx])
            return out

        if np is not None:
            # Vectorized Krüger WGS84 -> UTM32N for the entire (gh, gw) grid in ~0.08s!
            lat_rad = np.radians(np.asarray(grid_lat, dtype=np.float64))[:, None]
            lon_rad = np.radians(np.asarray(grid_lon, dtype=np.float64))[None, :] - _UTM32_LON0_RAD
            s_phi = np.sin(lat_rad)
            t = np.sinh(np.arctanh(s_phi) - _E_ECC * np.arctanh(_E_ECC * s_phi))
            xi_p = np.arctan2(t, np.cos(lon_rad))
            eta_p = np.arctanh(np.sin(lon_rad) / np.hypot(1.0, t))
            xi = xi_p.copy()
            eta = eta_p.copy()
            for j in range(1, 5):
                a = _ALPHA[j]
                xi += a * np.sin(2.0 * j * xi_p) * np.cosh(2.0 * j * eta_p)
                eta += a * np.cos(2.0 * j * xi_p) * np.sinh(2.0 * j * eta_p)
            grid_e = _UTM_FE + _UTM_K0 * _KRUGER_A * eta
            grid_n = _UTM_FN + _UTM_K0 * _KRUGER_A * xi

            sum_h = np.zeros((gh, gw), dtype=np.float64)
            cnt_h = np.zeros((gh, gw), dtype=np.int32)

            for r in self.rasters:
                if not isinstance(r.data, np.ndarray):
                    continue
                mask = (grid_e >= r.min_e) & (grid_e <= r.max_e) & (grid_n >= r.min_n) & (grid_n <= r.max_n)
                if not np.any(mask):
                    continue
                iy_idx, ix_idx = np.nonzero(mask)
                cx = np.clip(np.rint((grid_e[iy_idx, ix_idx] - r.min_e) / r.px_w - 0.5).astype(np.int32), 0, r.width - 1)
                cy = np.clip(np.rint((r.max_n - grid_n[iy_idx, ix_idx]) / r.px_h - 0.5).astype(np.int32), 0, r.height - 1)

                # 3x3 bare-earth box average around each target grid vertex
                acc = np.zeros(cx.shape, dtype=np.float64)
                vcnt = np.zeros(cx.shape, dtype=np.int32)
                arr = r.data
                for dy in (-1, 0, 1):
                    py = np.clip(cy + dy, 0, r.height - 1)
                    for dx in (-1, 0, 1):
                        px = np.clip(cx + dx, 0, r.width - 1)
                        v = arr[py, px]
                        ok = np.isfinite(v) & (v > -500.0) & (v < 8900.0) & (np.abs(v - r.nodata) > 1.0)
                        acc = np.where(ok, acc + v, acc)
                        vcnt = np.where(ok, vcnt + 1, vcnt)

                good = vcnt > 0
                if np.any(good):
                    sum_h[iy_idx[good], ix_idx[good]] += acc[good] / vcnt[good]
                    cnt_h[iy_idx[good], ix_idx[good]] += 1

            filled = cnt_h > 0
            covered = int(np.count_nonzero(filled))
            result = np.zeros((gh, gw), dtype=np.float64)
            result[filled] = (sum_h[filled] / cnt_h[filled]) - self.elev_ref_m
            if covered < total:
                miss_y, miss_x = np.nonzero(~filled)
                for my, mx in zip(miss_y.tolist(), miss_x.tolist()):
                    result[my, mx] = (
                        self.fallback_dem.sample_rel_y(grid_lat[my], grid_lon[mx])
                        if self.fallback_dem is not None
                        else 0.0
                    )
            print(
                f"[hvbg-dgm1] Sampled {gw}x{gh} DEMH grid from DGM1: "
                f"{covered}/{total} ({100.0 * covered / max(1, total):.1f}%) direct LiDAR coverage"
            )
            return result.ravel().tolist()

        # Pure-Python path (used in lightweight local synthetic tests without NumPy)
        out = [0.0] * total
        covered = 0
        for gz in range(gh):
            la = grid_lat[gz]
            row = gz * gw
            for gx in range(gw):
                e, n = latlon_to_utm32(la, grid_lon[gx])
                val = None
                for r in self.rasters:
                    if r.min_e <= e <= r.max_e and r.min_n <= n <= r.max_n:
                        val = self._sample_raster_avg(r, e, n, half_win_px=1)
                        if val is not None:
                            break
                if val is not None:
                    out[row + gx] = val - self.elev_ref_m
                    covered += 1
                elif self.fallback_dem is not None:
                    out[row + gx] = self.fallback_dem.sample_rel_y(la, grid_lon[gx])
        print(
            f"[hvbg-dgm1] Sampled {gw}x{gh} DEMH grid from DGM1 (pure-Python): "
            f"{covered}/{total} ({100.0 * covered / max(1, total):.1f}%) direct LiDAR coverage"
        )
        return out


# =============================================================================
# 2. HVBG LoD2 3D Cadastral Buildings Provider (CityGML + INSPIRE bu-core3d)
# =============================================================================

@dataclass
class LoD2Building:
    """Parsed HVBG LoD2 cadastral 3D building normalized to WGS84 footprint + exact eave/ridge metrics."""
    bldg_id: str
    coords: list[tuple[float, float]]  # WGS84 [(lat, lon), ...]
    eave_height_m: float               # Wall height from ground to roof eaves (m)
    ridge_rise_m: float                # Roof height above eaves (0.0 for flat roof)
    roof_shape: int                    # 0=FLAT, 1=GABLED, 2=HIPPED, 3=PYRAMIDAL, 4=SHED
    levels: int
    bldg_type: int                     # 1=residential, 2=commercial/industrial, 3=civic
    color_rgb: int
    name: str = ""


def _local_tag(tag: str) -> str:
    if "}" in tag:
        return tag.rsplit("}", 1)[1]
    if ":" in tag:
        return tag.rsplit(":", 1)[1]
    return tag


def _pair_to_latlon_hesse(a: float, b: float) -> tuple[float, float] | None:
    """Disjoint-range coordinate auto-detector for Hesse (immune to GML/WFS axis-order swaps)."""
    # Geographic WGS84 / ETRS89 (lat ~ 49..52, lon ~ 7..11)
    if 47.0 <= a <= 55.0 and 5.0 <= b <= 15.0:
        return a, b
    if 47.0 <= b <= 55.0 and 5.0 <= a <= 15.0:
        return b, a
    # UTM 32N (E ~ 350k..650k, N ~ 5.4M..5.8M)
    if 250000.0 <= a <= 750000.0 and 5200000.0 <= b <= 6000000.0:
        return utm32_to_latlon(a, b)
    if 250000.0 <= b <= 750000.0 and 5200000.0 <= a <= 6000000.0:
        return utm32_to_latlon(b, a)
    return None


def _parse_poslist_3d(text: str, dim: int = 3) -> list[tuple[float, float, float]]:
    parts = text.split()
    n = len(parts)
    if dim == 2:
        pts: list[tuple[float, float, float]] = []
        for i in range(0, n - 1, 2):
            try:
                pts.append((float(parts[i]), float(parts[i + 1]), 0.0))
            except ValueError:
                pass
        return pts
    pts = []
    for i in range(0, n - 2, 3):
        try:
            pts.append((float(parts[i]), float(parts[i + 1]), float(parts[i + 2])))
        except ValueError:
            pass
    return pts


def _poly_area_2d_utm(ring: list[tuple[float, float, float]]) -> float:
    n = len(ring)
    if n < 3:
        return 0.0
    area = 0.0
    for i in range(n):
        x1, y1, _ = ring[i]
        x2, y2, _ = ring[(i + 1) % n]
        area += x1 * y2 - x2 * y1
    return abs(0.5 * area)


def _poly_normal_3d(ring: list[tuple[float, float, float]]) -> tuple[float, float, float]:
    """Newell's method normal for a 3D polygon ring."""
    nx = ny = nz = 0.0
    n = len(ring)
    if n < 3:
        return 0.0, 0.0, 1.0
    for i in range(n):
        x1, y1, z1 = ring[i]
        x2, y2, z2 = ring[(i + 1) % n]
        nx += (y1 - y2) * (z1 + z2)
        ny += (z1 - z2) * (x1 + x2)
        nz += (x1 - x2) * (y1 + y2)
    ln = math.sqrt(nx * nx + ny * ny + nz * nz)
    if ln < 1e-6:
        return 0.0, 0.0, 1.0
    return nx / ln, ny / ln, nz / ln


def _simplify_ring_latlon(coords: list[tuple[float, float]], max_pts: int = 24) -> list[tuple[float, float]]:
    """Remove duplicate closing vertex and nearly-collinear vertices to keep .dsmt compact."""
    pts = list(coords)
    if len(pts) >= 2 and abs(pts[0][0] - pts[-1][0]) < 1e-7 and abs(pts[0][1] - pts[-1][1]) < 1e-7:
        pts = pts[:-1]
    if len(pts) < 3:
        return []

    # Remove consecutive duplicates
    dedup = [pts[0]]
    for p in pts[1:]:
        if abs(p[0] - dedup[-1][0]) > 1e-6 or abs(p[1] - dedup[-1][1]) > 1e-6:
            dedup.append(p)
    if len(dedup) < 3:
        return []

    # Remove collinear points (< ~0.12 m deviation)
    if len(dedup) > 4:
        cleaned: list[tuple[float, float]] = []
        n = len(dedup)
        for i in range(n):
            p0 = dedup[(i - 1) % n]
            p1 = dedup[i]
            p2 = dedup[(i + 1) % n]
            ax, ay = (p1[1] - p0[1]) * 70000.0, (p1[0] - p0[0]) * 111000.0
            bx, by = (p2[1] - p1[1]) * 70000.0, (p2[0] - p1[0]) * 111000.0
            la = math.hypot(ax, ay)
            lb = math.hypot(bx, by)
            if la < 0.15 or lb < 0.15:
                continue
            cross = abs(ax * by - ay * bx) / (la * lb)
            if cross > 0.06:
                cleaned.append(p1)
        if len(cleaned) >= 3:
            dedup = cleaned

    if len(dedup) > max_pts:
        step = len(dedup) / max_pts
        dedup = [dedup[int(i * step)] for i in range(max_pts)]
    return dedup


def _infer_roof_from_surfaces(
    roof_rings: list[list[tuple[float, float, float]]],
    ridge_rise_m: float,
    roof_code_raw: str,
) -> int:
    code = roof_code_raw.strip().lower()
    if code in ADV_ROOF_CODE_MAP:
        return ADV_ROOF_CODE_MAP[code]
    if ridge_rise_m < 0.45:
        return 0  # FLAT

    # Cluster distinct sloped roof plane azimuths
    az_bins: set[int] = set()
    for ring in roof_rings:
        nx, ny, nz = _poly_normal_3d(ring)
        if abs(nz) < 0.985 and abs(nz) > 0.10:
            if nz < 0.0:
                nx, ny = -nx, -ny
            ang = int(round((math.degrees(math.atan2(ny, nx)) % 360.0) / 45.0)) % 8
            az_bins.add(ang)
    n_planes = len(az_bins)
    if n_planes == 1:
        return 4  # SHED (Pultdach)
    if n_planes == 2:
        return 1  # GABLED (Satteldach)
    if n_planes >= 3:
        return 2  # HIPPED (Walmdach)
    return 1


def _lod2_color_and_type(func_str: str, eave_h: float, seed: int) -> tuple[int, int]:
    """Pick authentic German Hessian plaster/commercial/civic facade tint from AdV building function."""
    f = func_str.strip().lower()
    # AdV ALKIS function codes: 1000-1999 residential, 2000-2999 commercial/industrial, 3000+ public/civic
    if f.startswith("31001_1") or "resid" in f or "wohn" in f:
        btype = 1
    elif f.startswith("31001_2") or any(k in f for k in ("indus", "comm", "gew", "lager", "hall", "garage")):
        btype = 2
    elif f.startswith("31001_3") or any(k in f for k in ("school", "schul", "church", "kirch", "rathaus", "public", "civic")):
        btype = 3
    else:
        btype = 2 if eave_h >= 12.0 else 1

    res_pal = (0xEFE8DC, 0xE6DDD0, 0xF3EEE4, 0xE2D6C3, 0xEAD9C8, 0xEFE6CE, 0xDFD4C4)
    com_pal = (0xD6DCE2, 0xCBD3DB, 0xE0E4E8, 0xC8CDD2)
    civ_pal = (0xE8D8C4, 0xE3CEB4, 0xDCC7B0, 0xEFE4D0)
    pal = res_pal if btype == 1 else (com_pal if btype == 2 else civ_pal)
    return pal[seed % len(pal)], btype


def parse_lod2_gml_bytes(raw: bytes) -> list[LoD2Building]:
    """Parse HVBG CityGML 1.0/2.0 (bldg:Building) AND INSPIRE bu-core3d:Building GML into LoD2Building list."""
    out: list[LoD2Building] = []
    if not raw or b"<" not in raw:
        return out

    idx_seed = 0
    try:
        context = ET.iterparse(io.BytesIO(raw), events=("end",))
        for _, elem in context:
            ltag = _local_tag(elem.tag)
            if ltag not in ("Building", "BuildingPart"):
                continue

            idx_seed += 1
            bid = (
                elem.attrib.get("{http://www.opengis.net/gml}id")
                or elem.attrib.get("{http://www.opengis.net/gml/3.2}id")
                or elem.attrib.get("id")
                or f"lod2_{idx_seed}"
            )

            measured_h = 0.0
            roof_type_raw = ""
            func_raw = ""
            storeys = 0
            name = ""
            ground_rings: list[list[tuple[float, float, float]]] = []
            roof_rings: list[list[tuple[float, float, float]]] = []
            wall_rings: list[list[tuple[float, float, float]]] = []
            other_rings: list[list[tuple[float, float, float]]] = []

            def collect_rings(node: ET.Element, target: list[list[tuple[float, float, float]]]) -> None:
                for sub in node.iter():
                    st = _local_tag(sub.tag)
                    if st == "posList" and sub.text:
                        dim = int(sub.attrib.get("srsDimension", "3"))
                        ring = _parse_poslist_3d(sub.text, dim=dim)
                        if len(ring) >= 3:
                            target.append(ring)

            for child in elem.iter():
                ct = _local_tag(child.tag)
                if ct in ("measuredHeight", "value") and child.text:
                    # Handle both bldg:measuredHeight and bu-core2d/3d:heightAboveGround/value
                    try:
                        v = float(child.text.strip())
                        if 1.5 <= v <= 180.0 and measured_h <= 0.0:
                            measured_h = v
                    except ValueError:
                        pass
                elif ct == "roofType" and child.text:
                    roof_type_raw = child.text.strip()
                elif ct in ("function", "currentUse") and child.text and not func_raw:
                    func_raw = child.text.strip()
                elif ct in ("storeysAboveGround", "numberOfFloorsAboveGround") and child.text:
                    try:
                        storeys = max(storeys, int(float(child.text.strip())))
                    except ValueError:
                        pass
                elif ct == "name" and child.text and not name:
                    cand = child.text.strip()
                    if cand and not cand.startswith("DEHE") and len(cand) <= 64:
                        name = cand
                elif ct == "GroundSurface":
                    collect_rings(child, ground_rings)
                elif ct == "RoofSurface":
                    collect_rings(child, roof_rings)
                elif ct == "WallSurface":
                    collect_rings(child, wall_rings)

            # INSPIRE bu-core3d or CityGML lod2Solid without semantic GroundSurface/RoofSurface
            if not ground_rings and not roof_rings:
                collect_rings(elem, other_rings)
                for ring in other_rings:
                    _nx, _ny, nz = _poly_normal_3d(ring)
                    zs = [p[2] for p in ring]
                    z_span = max(zs) - min(zs)
                    if abs(nz) < 0.30:
                        wall_rings.append(ring)
                    elif nz < -0.5 or (z_span < 0.25 and nz < 0.0):
                        ground_rings.append(ring)
                    else:
                        roof_rings.append(ring)

            # Determine ground footprint polygon
            footprint_3d: list[tuple[float, float, float]] | None = None
            if ground_rings:
                footprint_3d = max(ground_rings, key=_poly_area_2d_utm)
            elif other_rings:
                # Pick lowest-elevation horizontal polygon with largest area
                min_z_all = min(p[2] for r in other_rings for p in r)
                low_polys = [r for r in other_rings if (sum(p[2] for p in r) / len(r)) <= min_z_all + 1.2]
                footprint_3d = max(low_polys or other_rings, key=_poly_area_2d_utm)
            elif roof_rings:
                footprint_3d = max(roof_rings, key=_poly_area_2d_utm)

            if footprint_3d is None or len(footprint_3d) < 3:
                elem.clear()
                continue

            coords_ll: list[tuple[float, float]] = []
            for px, py, _pz in footprint_3d:
                ll = _pair_to_latlon_hesse(px, py)
                if ll is not None:
                    coords_ll.append(ll)
            coords_ll = _simplify_ring_latlon(coords_ll)
            if len(coords_ll) < 3:
                elem.clear()
                continue

            # Extract exact ground, eave, and ridge elevations (meters ASL)
            all_zs = [p[2] for ring in (ground_rings + wall_rings + roof_rings + other_rings) for p in ring if p[2] > -200.0]
            roof_zs = [p[2] for ring in roof_rings for p in ring if p[2] > -200.0]
            ground_zs = [p[2] for ring in ground_rings for p in ring if p[2] > -200.0]

            z_ground = min(ground_zs) if ground_zs else (min(all_zs) if all_zs else 0.0)
            z_ridge = max(roof_zs) if roof_zs else (max(all_zs) if all_zs else z_ground)
            z_eave = min(roof_zs) if roof_zs else z_ridge

            total_h = (z_ridge - z_ground) if (z_ridge > z_ground + 1.5) else measured_h
            if total_h < 2.2:
                total_h = measured_h if measured_h >= 2.2 else (storeys * 3.1 if storeys > 0 else 6.5)
            total_h = max(2.4, min(85.0, total_h))

            if roof_zs and (z_eave > z_ground + 1.5):
                eave_h = max(2.2, min(total_h, z_eave - z_ground))
                ridge_rise = max(0.0, min(25.0, z_ridge - z_eave))
            else:
                roof_shape_pre = ADV_ROOF_CODE_MAP.get(roof_type_raw.lower(), 0)
                if roof_shape_pre != 0 and total_h > 4.5:
                    ridge_rise = min(4.2, max(1.5, total_h * 0.28))
                    eave_h = max(2.4, total_h - ridge_rise)
                else:
                    eave_h = total_h
                    ridge_rise = 0.0

            roof_shape = _infer_roof_from_surfaces(roof_rings, ridge_rise, roof_type_raw)
            if roof_shape == 0:
                eave_h = max(eave_h, total_h)
                ridge_rise = 0.0
            elif ridge_rise < 0.5:
                ridge_rise = min(3.8, max(1.4, eave_h * 0.28))

            levels = storeys if storeys > 0 else max(1, min(30, int(round(eave_h / 3.05))))
            seed = sum(ord(ch) for ch in bid) + idx_seed
            color_rgb, btype = _lod2_color_and_type(func_raw, eave_h, seed)

            out.append(LoD2Building(
                bldg_id=bid,
                coords=coords_ll,
                eave_height_m=round(eave_h, 2),
                ridge_rise_m=round(ridge_rise, 2),
                roof_shape=roof_shape,
                levels=levels,
                bldg_type=btype,
                color_rgb=color_rgb,
                name=name,
            ))
            elem.clear()
    except ET.ParseError as exc:
        print(f"[hvbg-lod2] GML parse warning: {exc}", file=sys.stderr)
    return out


def parse_lod2_geojson_bytes(raw: bytes) -> list[LoD2Building]:
    """Parse Geoportal Hessen OGC API Features GeoJSON for bu-core3d:Building."""
    out: list[LoD2Building] = []
    try:
        doc = json.loads(raw.decode("utf-8"))
    except Exception:
        return out
    feats = doc.get("features") or []
    for idx, feat in enumerate(feats):
        geom = feat.get("geometry") or {}
        props = feat.get("properties") or {}
        gtype = geom.get("type", "")
        raw_rings: list[list[tuple[float, float, float]]] = []
        if gtype == "Polygon":
            for r in geom.get("coordinates") or []:
                if len(r) >= 3:
                    raw_rings.append([(c[0], c[1], c[2] if len(c) > 2 else 0.0) for c in r])
        elif gtype == "MultiPolygon":
            for poly in geom.get("coordinates") or []:
                for r in poly:
                    if len(r) >= 3:
                        raw_rings.append([(c[0], c[1], c[2] if len(c) > 2 else 0.0) for c in r])
        if not raw_rings:
            continue
        best_r = max(raw_rings, key=_poly_area_2d_utm)
        coords_ll = []
        for px, py, _pz in best_r:
            ll = _pair_to_latlon_hesse(px, py)
            if ll is not None:
                coords_ll.append(ll)
        coords_ll = _simplify_ring_latlon(coords_ll)
        if len(coords_ll) < 3:
            continue

        h_val = 0.0
        for hk in ("heightAboveGround", "measuredHeight", "height", "hoehe"):
            val = props.get(hk)
            if isinstance(val, (int, float)) and val > 1.5:
                h_val = float(val)
                break
            if isinstance(val, dict) and isinstance(val.get("value"), (int, float)):
                h_val = float(val["value"])
                break
        if h_val < 2.2:
            h_val = 7.5
        h_val = max(2.4, min(85.0, h_val))
        rt_raw = str(props.get("roofType") or props.get("dachform") or "")
        roof_shape = ADV_ROOF_CODE_MAP.get(rt_raw.lower(), 1 if h_val <= 12.5 else 0)
        ridge_rise = min(4.0, max(1.5, h_val * 0.25)) if roof_shape != 0 else 0.0
        eave_h = max(2.4, h_val - ridge_rise * 0.5) if roof_shape != 0 else h_val
        levels = max(1, min(30, int(round(eave_h / 3.05))))
        bid = str(feat.get("id") or f"oaf_{idx}")
        color_rgb, btype = _lod2_color_and_type(str(props.get("currentUse") or props.get("function") or ""), eave_h, idx)
        out.append(LoD2Building(
            bldg_id=bid,
            coords=coords_ll,
            eave_height_m=round(eave_h, 2),
            ridge_rise_m=round(ridge_rise, 2),
            roof_shape=roof_shape,
            levels=levels,
            bldg_type=btype,
            color_rgb=color_rgb,
        ))
    return out


class HVBGLoD2Provider:
    """Fetches & parses official HVBG LoD2 3D cadastral buildings (CityGML / INSPIRE bu-core3d)."""

    def __init__(self, cache_dir: Path | None = None, local_dir: Path | None = None):
        self.cache_dir = (cache_dir / "lod2") if cache_dir is not None else None
        self.local_dir = local_dir
        self.buildings: list[LoD2Building] = []
        self.wfs_typename = "bu-core3d:Building"
        self.wfs_srs = "urn:ogc:def:crs:EPSG::25832"

    def _probe_wfs_typename(self) -> None:
        try:
            url = f"{HVBG_LOD2_WFS_URL}?SERVICE=WFS&VERSION=2.0.0&REQUEST=GetCapabilities"
            raw = _http_get(url, timeout=20.0, retries=2)
            root = ET.fromstring(raw)
            for el in root.iter():
                if _local_tag(el.tag) == "Name" and el.text:
                    nm = el.text.strip()
                    if "building" in nm.lower() and "part" not in nm.lower():
                        self.wfs_typename = nm
                        break
            print(f"[hvbg-lod2] WFS GetCapabilities typename={self.wfs_typename}")
        except Exception as exc:
            print(f"[hvbg-lod2] WFS GetCapabilities probe warning: {exc}", file=sys.stderr)

    def load_local_dir(self, lod2_dir: Path) -> int:
        if not lod2_dir.is_dir():
            return 0
        count = 0
        for fp in sorted(lod2_dir.rglob("*")):
            if not fp.is_file():
                continue
            suf = fp.suffix.lower()
            if suf in (".gml", ".xml"):
                bs = parse_lod2_gml_bytes(fp.read_bytes())
                self.buildings.extend(bs)
                count += len(bs)
            elif suf == ".zip":
                try:
                    with zipfile.ZipFile(fp, "r") as zf:
                        for name in zf.namelist():
                            if name.lower().endswith((".gml", ".xml")):
                                bs = parse_lod2_gml_bytes(zf.read(name))
                                self.buildings.extend(bs)
                                count += len(bs)
                except Exception as exc:
                    print(f"[hvbg-lod2] Zip read warning ({fp.name}): {exc}", file=sys.stderr)
        if count:
            print(f"[hvbg-lod2] Loaded {count} local LoD2 3D buildings from {lod2_dir}")
        return count

    def _serialize_buildings(self, bldgs: list[LoD2Building]) -> str:
        return json.dumps([
            [b.bldg_id, b.coords, b.eave_height_m, b.ridge_rise_m, b.roof_shape, b.levels, b.bldg_type, b.color_rgb, b.name]
            for b in bldgs
        ], separators=(",", ":"))

    def _deserialize_buildings(self, text: str) -> list[LoD2Building]:
        arr = json.loads(text)
        return [
            LoD2Building(
                bldg_id=it[0],
                coords=[(float(p[0]), float(p[1])) for p in it[1]],
                eave_height_m=float(it[2]),
                ridge_rise_m=float(it[3]),
                roof_shape=int(it[4]),
                levels=int(it[5]),
                bldg_type=int(it[6]),
                color_rgb=int(it[7]),
                name=str(it[8]) if len(it) > 8 else "",
            )
            for it in arr
        ]

    def _fetch_tile_lod2(self, e0: int, n0: int, e1: int, n1: int) -> tuple[list[LoD2Building], bool]:
        cache_path = (self.cache_dir / f"lod2_{e0}_{n0}_{e1}_{n1}.json") if self.cache_dir else None
        if cache_path is not None and cache_path.is_file():
            try:
                return self._deserialize_buildings(cache_path.read_text(encoding="utf-8")), True
            except Exception:
                pass

        # 1. Try official HVBG INSPIRE WFS 2.0.0 bu-core3d:Building (full 3D LoD2 geometry)
        bldgs: list[LoD2Building] = []
        wfs_ok = False
        for srs_cand in (self.wfs_srs, "EPSG:25832"):
            if wfs_ok:
                break
            for start_idx in range(0, 4500, 1500):
                url = (
                    f"{HVBG_LOD2_WFS_URL}?SERVICE=WFS&VERSION=2.0.0&REQUEST=GetFeature"
                    f"&TYPENAMES={urllib.parse.quote(self.wfs_typename)}"
                    f"&SRSNAME={urllib.parse.quote(srs_cand)}"
                    f"&BBOX={e0},{n0},{e1},{n1},{urllib.parse.quote(srs_cand)}"
                    f"&COUNT=1500&STARTINDEX={start_idx}"
                )
                try:
                    raw = _http_get(url, timeout=35.0, retries=2)
                    if b"ExceptionReport" in raw[:800]:
                        break
                    wfs_ok = True
                    self.wfs_srs = srs_cand
                    batch = parse_lod2_gml_bytes(raw)
                    bldgs.extend(batch)
                    if len(batch) < 1400:
                        break
                except Exception:
                    break

        # 2. Fallback: Geoportal Hessen OGC API Features JSON (for bu-core3d:Building)
        if not wfs_ok:
            lat0, lon0 = utm32_to_latlon(e0, n0)
            lat1, lon1 = utm32_to_latlon(e1, n1)
            oaf_url = (
                f"{HVBG_LOD2_OAF_URL}?bbox={lon0:.6f},{lat0:.6f},{lon1:.6f},{lat1:.6f}&limit=1000&f=json"
            )
            try:
                raw = _http_get(oaf_url, timeout=25.0, retries=2)
                bldgs = parse_lod2_geojson_bytes(raw)
            except Exception:
                pass

        if cache_path is not None and (wfs_ok or bldgs):
            cache_path.parent.mkdir(parents=True, exist_ok=True)
            cache_path.write_text(self._serialize_buildings(bldgs), encoding="utf-8")
        return bldgs, False

    def prefetch_bbox(
        self,
        min_lat: float,
        min_lon: float,
        max_lat: float,
        max_lon: float,
        chunk_m: int = 1000,
        max_workers: int = 6,
        time_budget_s: float = 240.0,
    ) -> int:
        if self.local_dir is not None:
            self.load_local_dir(self.local_dir)
            if self.buildings:
                return len(self.buildings)

        if not bbox_in_hesse(min_lat, min_lon, max_lat, max_lon):
            return 0

        corners = [
            latlon_to_utm32(min_lat, min_lon),
            latlon_to_utm32(min_lat, max_lon),
            latlon_to_utm32(max_lat, min_lon),
            latlon_to_utm32(max_lat, max_lon),
        ]
        min_e = int(math.floor(min(c[0] for c in corners) / chunk_m)) * chunk_m
        max_e = int(math.ceil(max(c[0] for c in corners) / chunk_m)) * chunk_m
        min_n = int(math.floor(min(c[1] for c in corners) / chunk_m)) * chunk_m
        max_n = int(math.ceil(max(c[1] for c in corners) / chunk_m)) * chunk_m

        tasks = [
            (e0, n0, e0 + chunk_m, n0 + chunk_m)
            for e0 in range(min_e, max_e, chunk_m)
            for n0 in range(min_n, max_n, chunk_m)
        ]
        if not tasks:
            return 0

        # Prioritize center tiles (Baunatal-Kassel core) first so even under tight timeouts core is 100% covered
        mid_e = 0.5 * (min_e + max_e)
        mid_n = 0.5 * (min_n + max_n)
        tasks.sort(key=lambda t: (0.5 * (t[0] + t[2]) - mid_e) ** 2 + (0.5 * (t[1] + t[3]) - mid_n) ** 2)

        t0 = time.monotonic()
        seen_ids: set[str] = set()
        cached_cnt = 0
        fetched_cnt = 0

        # Quick single probe first: if endpoint is unreachable, don't waste 100 timeouts
        try:
            b0, was_cached = self._fetch_tile_lod2(*tasks[0])
            if not b0 and not was_cached:
                self._probe_wfs_typename()
                b0, was_cached = self._fetch_tile_lod2(*tasks[0])
            for b in b0:
                if b.bldg_id not in seen_ids:
                    seen_ids.add(b.bldg_id)
                    self.buildings.append(b)
            if was_cached:
                cached_cnt += 1
            else:
                fetched_cnt += 1
            if not b0 and not was_cached:
                print("[hvbg-lod2] Probe tile returned 0 LoD2 buildings (endpoint may be empty/unreachable); keeping OSM fallback", file=sys.stderr)
                return 0
        except Exception as exc:
            print(f"[hvbg-lod2] Live WFS/OAF probe unavailable ({exc}); keeping OSM building fallback", file=sys.stderr)
            return 0

        remaining = tasks[1:]
        if remaining:
            with concurrent.futures.ThreadPoolExecutor(max_workers=max_workers) as pool:
                fut_map = {pool.submit(self._fetch_tile_lod2, *t): t for t in remaining}
                for fut in concurrent.futures.as_completed(fut_map):
                    if time.monotonic() - t0 > time_budget_s:
                        break
                    try:
                        bs, was_cached = fut.result()
                        if was_cached:
                            cached_cnt += 1
                        else:
                            fetched_cnt += 1
                        for b in bs:
                            if b.bldg_id not in seen_ids:
                                seen_ids.add(b.bldg_id)
                                self.buildings.append(b)
                    except Exception:
                        pass

        print(
            f"[hvbg-lod2] Ready: {len(self.buildings)} official HVBG LoD2 3D buildings "
            f"(chunks fetched={fetched_cnt}, cached={cached_cnt}/{len(tasks)})"
        )
        return len(self.buildings)


# =============================================================================
# 3. HVBG DOP20 Official Aerial Orthophotos -> Compact WebP Tile Exporter
# =============================================================================

class HVBGDOP20Provider:
    """Fetches official HVBG DOP20 20cm orthophotos via WMS and encodes compact WebP ground textures."""

    def __init__(self, cache_dir: Path | None = None, size_px: int = 512, quality: int = 76):
        self.cache_dir = (cache_dir / "dop20") if cache_dir is not None else None
        self.size_px = size_px
        self.quality = quality

    def _fetch_one_webp(
        self,
        zoom: int,
        tx: int,
        ty: int,
        bounds: tuple[float, float, float, float],
        out_webp: Path,
    ) -> tuple[bool, bool]:
        """Returns (ok, from_cache)."""
        if Image is None:
            return False, False
        cache_path = (self.cache_dir / f"{zoom}_{tx}_{ty}.webp") if self.cache_dir else None
        if cache_path is not None and cache_path.is_file() and cache_path.stat().st_size > 1024:
            out_webp.parent.mkdir(parents=True, exist_ok=True)
            out_webp.write_bytes(cache_path.read_bytes())
            return True, True

        min_lat, max_lat, min_lon, max_lon = bounds
        if not bbox_in_hesse(min_lat, min_lon, max_lat, max_lon):
            return False, False

        minx, miny = latlon_to_mercator(min_lat, min_lon)
        maxx, maxy = latlon_to_mercator(max_lat, max_lon)
        sz = self.size_px

        urls = (
            f"{HVBG_DOP20_INSPIRE_WMS_URL}?SERVICE=WMS&VERSION=1.1.1&REQUEST=GetMap"
            f"&LAYERS=OI.OrthoimageCoverage&STYLES=&SRS=EPSG:3857"
            f"&BBOX={minx:.2f},{miny:.2f},{maxx:.2f},{maxy:.2f}&WIDTH={sz}&HEIGHT={sz}&FORMAT=image/jpeg",
            f"{HVBG_DOP20_LIKA_WMS_URL}?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap"
            f"&LAYERS=he_dop_rgb&STYLES=&CRS=EPSG:3857"
            f"&BBOX={minx:.2f},{miny:.2f},{maxx:.2f},{maxy:.2f}&WIDTH={sz}&HEIGHT={sz}&FORMAT=image/jpeg",
        )

        for url in urls:
            try:
                raw = _http_get(url, timeout=25.0, retries=2)
                if len(raw) < 1500 or raw[:5].lower() in (b"<?xml", b"<html", b"<!doc"):
                    continue
                img = Image.open(io.BytesIO(raw)).convert("RGB")
                if img.width < 64 or img.height < 64:
                    continue
                buf = io.BytesIO()
                img.save(buf, format="WEBP", quality=self.quality, method=4)
                webp_bytes = buf.getvalue()
                if len(webp_bytes) < 512:
                    continue
                out_webp.parent.mkdir(parents=True, exist_ok=True)
                out_webp.write_bytes(webp_bytes)
                if cache_path is not None:
                    cache_path.parent.mkdir(parents=True, exist_ok=True)
                    cache_path.write_bytes(webp_bytes)
                return True, False
            except Exception:
                continue
        return False, False

    def export_tiles_webp(
        self,
        zoom: int,
        tile_bounds_map: dict[tuple[int, int], tuple[float, float, float, float]],
        tiles_out_dir: Path,
        max_workers: int = 6,
    ) -> tuple[int, int]:
        """Fetch & encode WebP orthophoto textures for all compiled Slippy tiles. Returns (written, total_bytes)."""
        if Image is None or not tile_bounds_map:
            return 0, 0

        items = sorted(tile_bounds_map.items())
        written = 0
        cached = 0
        total_bytes = 0

        # Probe first tile quickly so offline runs don't wait on 200 timeouts
        (tx0, ty0), b0 = items[0]
        p0 = tiles_out_dir / str(tx0) / f"{ty0}.webp"
        ok0, c0 = self._fetch_one_webp(zoom, tx0, ty0, b0, p0)
        if not ok0:
            print("[hvbg-dop20] DOP20 WMS probe unavailable; skipping static WebP generation (client will fallback cleanly)", file=sys.stderr)
            return 0, 0
        written += 1
        if c0:
            cached += 1
        total_bytes += p0.stat().st_size

        remaining = items[1:]
        if remaining:
            with concurrent.futures.ThreadPoolExecutor(max_workers=max_workers) as pool:
                futs = {}
                for (tx, ty), bnd in remaining:
                    out_p = tiles_out_dir / str(tx) / f"{ty}.webp"
                    futs[pool.submit(self._fetch_one_webp, zoom, tx, ty, bnd, out_p)] = out_p
                for fut in concurrent.futures.as_completed(futs):
                    out_p = futs[fut]
                    try:
                        ok, from_cache = fut.result()
                        if ok and out_p.is_file():
                            written += 1
                            if from_cache:
                                cached += 1
                            total_bytes += out_p.stat().st_size
                    except Exception:
                        pass

        print(
            f"[hvbg-dop20] Exported {written}/{len(items)} DOP20 WebP ground textures "
            f"({total_bytes / 1024:.1f} KiB, cached={cached})"
        )
        return written, total_bytes
