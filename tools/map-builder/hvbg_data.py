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
import hashlib
import http.client
import io
import json
import math
import os
import re
import ssl
import struct
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
import xml.etree.ElementTree as ET
import zipfile
import zlib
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
HVBG_GDS_HOST = "https://gds.hessen.de"
HVBG_GDS_REST = "/INTERSHOP/rest/WFS/HLBG-Geodaten-Site/-/downloadcenter"
HVBG_DGM1_WCS_URL = "https://inspire-hessen.de/raster/dgm1/ows"
HVBG_LOD2_WFS_URL = "https://inspire-hessen.de/ows/services/org.2.ef07833e-78a6-4c2c-a895-e31de788aac3_wfs"
HVBG_LOD2_OAF_URL = "https://www.geoportal.hessen.de/spatial-objects/831/collections/bu-core3d:Building/items"
HVBG_DOP20_LIKA_WMS_URL = "https://www.gds-srv.hessen.de/cgi-bin/lika-services/ogc-free-images.ows"
HVBG_DOP20_INSPIRE_WMS_URL = "https://inspire-hessen.de/raster/wms/dop20/ows"

import city_style  # noqa: E402

_DEFAULT_STYLE = city_style.load_city_style("german-city")
USER_AGENT = "DriveSim2-MapBuilder/0.6.7 (https://c.drivesim.org; AGPL-3.0)"

# Hesse bounding box (WGS84)
HESSE_MIN_LAT = 49.30
HESSE_MAX_LAT = 51.70
HESSE_MIN_LON = 7.70
HESSE_MAX_LON = 10.30

# Coarse bounding boxes (min_lat, min_lon, max_lat, max_lon) for Hessian Kreise / kreisfreie Städte
# used to narrow gds.hessen.de Downloadcenter queries cleanly to intersecting counties.
_HESSE_COUNTY_BBOXES: dict[str, tuple[float, float, float, float]] = {
    "Kreisfreie Stadt Kassel": (51.255, 9.345, 51.375, 9.575),
    "Landkreis Kassel": (51.205, 9.090, 51.665, 9.720),
    "Schwalm-Eder-Kreis": (50.810, 9.050, 51.270, 9.710),
    "Werra-Meißner-Kreis": (50.970, 9.600, 51.420, 10.250),
    "Landkreis Waldeck-Frankenberg": (50.930, 8.510, 51.540, 9.280),
    "Landkreis Hersfeld-Rotenburg": (50.740, 9.420, 51.140, 10.120),
    "Landkreis Marburg-Biedenkopf": (50.650, 8.330, 51.050, 9.150),
    "Landkreis Fulda": (50.340, 9.360, 50.820, 10.090),
    "Vogelsbergkreis": (50.400, 8.880, 50.840, 9.610),
    "Landkreis Gießen": (50.440, 8.530, 50.760, 9.060),
    "Lahn-Dill-Kreis": (50.440, 8.080, 50.900, 8.680),
    "Kreisfreie Stadt Frankfurt am Main": (50.010, 8.470, 50.230, 8.810),
    "Kreisfreie Stadt Wiesbaden": (49.990, 8.110, 50.170, 8.400),
    "Kreisfreie Stadt Darmstadt": (49.800, 8.560, 49.960, 8.750),
    "Kreisfreie Stadt Offenbach am Main": (50.050, 8.710, 50.130, 8.840),
}

# Priority municipality prefixes around Baunatal & Kassel so ZIP central-directory probing hits
# core intersecting municipalities immediately instead of scanning distant rural villages first.
_KASSEL_PRIORITY_MUNIS = (
    "kassel", "baunatal", "fuldabrueck", "lohfelden", "schauenburg",
    "edermuende", "guxhagen", "vellmar", "niestetal", "habichtswald",
    "ahnatal", "kaufungen", "fuldatal", "soehrewald",
)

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


def _norm_german_slug(name: str) -> str:
    s = name.strip().lower()
    for src, dst in (("ä", "ae"), ("ö", "oe"), ("ü", "ue"), ("ß", "ss")):
        s = s.replace(src, dst)
    s = re.sub(r"-(?:dgm1|lod2|dom1)$", "", s)
    s = re.sub(r"\s*-\s*(?:dgm1|lod2|dom1)$", "", s)
    return re.sub(r"[^a-z0-9]+", "_", s).strip("_")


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


_TLS_HTTP = threading.local()
_SSL_CTX = ssl.create_default_context()


def _get_ka_conn(scheme: str, host: str, port: int, timeout: float) -> tuple[http.client.HTTPConnection, int]:
    pool: dict[tuple[str, str, int], list] = getattr(_TLS_HTTP, "pool", None)
    if pool is None:
        pool = {}
        _TLS_HTTP.pool = pool
    key = (scheme, host, port)
    entry = pool.get(key)
    if entry is not None:
        conn, uses = entry
        if uses < 85 and conn.sock is not None:
            conn.timeout = timeout
            try:
                conn.sock.settimeout(timeout)
            except Exception:
                pass
            return conn, uses
        try:
            conn.close()
        except Exception:
            pass
    if scheme == "https":
        conn = http.client.HTTPSConnection(host, port, timeout=timeout, context=_SSL_CTX)
    else:
        conn = http.client.HTTPConnection(host, port, timeout=timeout)
    pool[key] = [conn, 0]
    return conn, 0


def _drop_ka_conn(scheme: str, host: str, port: int) -> None:
    pool = getattr(_TLS_HTTP, "pool", None)
    if not pool:
        return
    entry = pool.pop((scheme, host, port), None)
    if entry is not None:
        try:
            entry[0].close()
        except Exception:
            pass


def _bump_ka_conn(scheme: str, host: str, port: int, will_close: bool) -> None:
    pool = getattr(_TLS_HTTP, "pool", None)
    if not pool:
        return
    if will_close:
        _drop_ka_conn(scheme, host, port)
        return
    entry = pool.get((scheme, host, port))
    if entry is not None:
        entry[1] += 1


def _http_get_once_ka(
    url: str,
    timeout: float,
    hdrs: dict[str, str],
) -> tuple[int, dict[str, str], bytes]:
    cur_url = url
    for _redir in range(6):
        pu = urllib.parse.urlsplit(cur_url)
        scheme = pu.scheme.lower()
        host = pu.hostname or ""
        port = pu.port or (443 if scheme == "https" else 80)
        path = pu.path or "/"
        if pu.query:
            path = f"{path}?{pu.query}"

        req_hdrs = dict(hdrs)
        req_hdrs.setdefault("Connection", "keep-alive")

        # Try once on reused socket, and if stale/closed silently reconnect once
        resp = None
        body = b""
        for sock_try in range(2):
            conn, uses = _get_ka_conn(scheme, host, port, timeout)
            try:
                conn.request("GET", path, headers=req_hdrs)
                resp = conn.getresponse()
                body = resp.read()
                _bump_ka_conn(scheme, host, port, bool(resp.will_close))
                break
            except (http.client.RemoteDisconnected, http.client.BadStatusLine,
                    http.client.CannotSendRequest, BrokenPipeError, ConnectionResetError):
                _drop_ka_conn(scheme, host, port)
                if uses > 0 and sock_try == 0:
                    continue
                raise
            except Exception:
                _drop_ka_conn(scheme, host, port)
                raise

        assert resp is not None
        status = int(resp.status)
        resp_hdrs = {k.lower(): v for k, v in resp.getheaders()}
        if status in (301, 302, 303, 307, 308) and "location" in resp_hdrs:
            cur_url = urllib.parse.urljoin(cur_url, resp_hdrs["location"])
            continue
        if status >= 400:
            raise urllib.error.HTTPError(cur_url, status, resp.reason, resp.msg, io.BytesIO(body))
        return status, resp_hdrs, body
    raise urllib.error.URLError(f"Too many redirects for {url}")


def _http_get_full(
    url: str,
    timeout: float = 30.0,
    retries: int = 4,
    extra_headers: dict[str, str] | None = None,
) -> tuple[int, dict[str, str], bytes]:
    last_exc: Exception | None = None
    hdrs = {"User-Agent": USER_AGENT, "Connection": "keep-alive"}
    if extra_headers:
        hdrs.update(extra_headers)
    for attempt in range(retries):
        try:
            return _http_get_once_ka(url, timeout=timeout, hdrs=hdrs)
        except urllib.error.HTTPError as exc:
            last_exc = exc
            # Don't waste retries on permanent 404/400/403/405
            if exc.code in (400, 401, 403, 404, 405, 410):
                raise
            if attempt + 1 < retries:
                time.sleep(min(12.0, 1.5 * (2 ** attempt)))
        except Exception as exc:
            last_exc = exc
            if attempt + 1 < retries:
                # Longer polite backoff on connection refusal / rate limiting
                is_refused = isinstance(exc, ConnectionRefusedError) or "111" in str(exc) or "refused" in str(exc).lower()
                delay = (2.5 * (2 ** attempt)) if is_refused else (1.0 * (attempt + 1))
                time.sleep(min(15.0, delay))
    assert last_exc is not None
    raise last_exc


def _http_get(url: str, timeout: float = 30.0, retries: int = 4) -> bytes:
    _, _, body = _http_get_full(url, timeout=timeout, retries=retries)
    return body


def _gds_get_json(uri: str, timeout: float = 25.0) -> dict:
    url = uri if uri.startswith("http") else (HVBG_GDS_HOST + uri)
    _, _, body = _http_get_full(
        url, timeout=timeout, retries=4, extra_headers={"Accept": "application/json"}
    )
    return json.loads(body.decode("utf-8"))


def _gds_list_county_downloads(
    product_path: str,
    min_lat: float,
    min_lon: float,
    max_lat: float,
    max_lon: float,
) -> list[tuple[str, str, str]]:
    """Query gds.hessen.de Downloadcenter REST API for (county_name, item_name, download_url)
    across Hessian counties intersecting the given WGS84 bbox."""
    root_uri = f"{HVBG_GDS_REST}?path={urllib.parse.quote(product_path, safe='')}"
    root = _gds_get_json(root_uri)
    nav_items = root.get("navigation") or []

    # Filter counties by known coarse bboxes; if none matched, include all counties as fallback
    selected = []
    for nav in nav_items:
        cname = str(nav.get("name") or "")
        cb = _HESSE_COUNTY_BBOXES.get(cname)
        if cb is None:
            continue
        if not (max_lat < cb[0] or min_lat > cb[2] or max_lon < cb[1] or min_lon > cb[3]):
            selected.append(nav)
    if not selected:
        selected = list(nav_items)

    results: list[tuple[str, str, str]] = []
    for nav in selected:
        cname = str(nav.get("name") or "")
        curi = str(nav.get("uri") or "")
        if not curi:
            continue
        page = 1
        seen_count = 0
        while True:
            pu = curi + (f"&page={page}" if page > 1 else "")
            try:
                doc = _gds_get_json(pu)
            except Exception as exc:
                print(f"[hvbg-gds] County listing warning ({cname} p{page}): {exc}", file=sys.stderr)
                break
            sr = doc.get("searchresult") or {}
            dls = sr.get("downloads") or []
            for dl in dls:
                dlink = (dl.get("downloadLink") or {}).get("uri")
                if dlink:
                    full_url = HVBG_GDS_HOST + urllib.parse.quote(str(dlink), safe="/:")
                    results.append((cname, str(dl.get("name") or ""), full_url))
            seen_count += len(dls)
            total = int((sr.get("paging") or {}).get("total") or 0)
            if seen_count >= total or not dls:
                break
            page += 1
    return results


def _gds_read_zip_cd(zip_url: str) -> tuple[int, list[tuple[str, int, int, int, int]]]:
    """Read ZIP Central Directory via HTTP Range requests without downloading the archive body.

    Returns (total_bytes, [(filename, comp_method, comp_size, uncomp_size, local_hdr_offset), ...]).
    """
    status, hdrs, _ = _http_get_full(
        zip_url, timeout=20.0, retries=3, extra_headers={"Range": "bytes=0-0"}
    )
    cr = hdrs.get("content-range", "")
    if status != 206 or "/" not in cr:
        raise ValueError(f"Server did not honor HTTP Range on {zip_url} (status={status})")
    total = int(cr.split("/")[-1])
    tail_sz = min(total, 65536)
    _, _, tail = _http_get_full(
        zip_url, timeout=20.0, retries=3, extra_headers={"Range": f"bytes={total - tail_sz}-{total - 1}"}
    )
    eocd = tail.rfind(b"PK\x05\x06")
    if eocd < 0:
        raise ValueError(f"EOCD signature missing in {zip_url}")
    _cd_cnt, cd_sz, cd_off = struct.unpack_from("<HII", tail, eocd + 10)
    _, _, cd = _http_get_full(
        zip_url, timeout=25.0, retries=3, extra_headers={"Range": f"bytes={cd_off}-{cd_off + cd_sz - 1}"}
    )
    entries: list[tuple[str, int, int, int, int]] = []
    pos = 0
    cd_len = len(cd)
    while pos + 46 <= cd_len and cd[pos : pos + 4] == b"PK\x01\x02":
        comp_meth = struct.unpack_from("<H", cd, pos + 10)[0]
        comp_sz, uncomp_sz, fn_len, ex_len, cm_len = struct.unpack_from("<IIHHH", cd, pos + 20)
        local_off = struct.unpack_from("<I", cd, pos + 42)[0]
        fn = cd[pos + 46 : pos + 46 + fn_len].decode("utf-8", errors="replace")
        entries.append((fn, comp_meth, comp_sz, uncomp_sz, local_off))
        pos += 46 + fn_len + ex_len + cm_len
    return total, entries


def _gds_range_extract_entry(
    zip_url: str,
    total_bytes: int,
    fn: str,
    comp_meth: int,
    comp_sz: int,
    local_off: int,
) -> bytes:
    """Fetch and decompress a single member from a remote ZIP archive using one HTTP Range GET."""
    end_byte = min(total_bytes - 1, local_off + 30 + len(fn.encode("utf-8")) + 512 + comp_sz - 1)
    _, _, chunk = _http_get_full(
        zip_url, timeout=45.0, retries=3, extra_headers={"Range": f"bytes={local_off}-{end_byte}"}
    )
    if len(chunk) < 30 or chunk[:4] != b"PK\x03\x04":
        raise ValueError(f"Invalid local ZIP header for {fn}")
    fn_len, ex_len = struct.unpack_from("<HH", chunk, 26)
    data_off = 30 + fn_len + ex_len
    comp_data = chunk[data_off : data_off + comp_sz]
    if len(comp_data) < comp_sz:
        # Rare extra field longer than 512 bytes — fetch exact remaining bytes
        miss_start = local_off + len(chunk)
        miss_end = local_off + data_off + comp_sz - 1
        _, _, extra = _http_get_full(
            zip_url, timeout=45.0, retries=3, extra_headers={"Range": f"bytes={miss_start}-{miss_end}"}
        )
        comp_data = (chunk + extra)[data_off : data_off + comp_sz]
    if comp_meth == 0:
        return comp_data
    if comp_meth == 8:
        return zlib.decompress(comp_data, -15)
    raise ValueError(f"Unsupported ZIP compression method {comp_meth} for {fn}")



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
# 1. HVBG DGM1 Bare-Earth 1 m LiDAR Elevation Provider (gds.hessen.de + WCS)
# =============================================================================

_DGM1_TILE_RE = re.compile(r"DGM1_32_(\d{3})_(\d{4})_1_he\.tif$", re.I)


class HVBGDGM1Provider:
    """Fetches, caches, and area-averages official HVBG DGM1 (1 m LiDAR bare-earth) GeoTIFFs.

    Primary source: Official HVBG Downloadcenter (gds.hessen.de) via HTTP Range extraction of
    only the exact 1 km x 1 km GeoTIFF tiles intersecting the target region (dl-de/zero-2-0).
    Secondary fallback: INSPIRE WCS 2.0.1 (inspire-hessen.de/raster/dgm1/ows).
    """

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
        self.matched_municipalities: list[str] = []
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
            print(f"[hvbg-dgm1] Loaded {loaded} local DGM1 GeoTIFF tiles from {dgm1_dir}", flush=True)
        return loaded

    def _probe_wcs_axes(self) -> None:
        """Auto-detect exact WCS 2.0.1 coverageId and axis labels if default probe fails."""
        try:
            url = f"{HVBG_DGM1_WCS_URL}?service=WCS&version=2.0.1&request=GetCapabilities"
            raw = _http_get(url, timeout=15.0, retries=2)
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
            raw_d = _http_get(desc_url, timeout=15.0, retries=2)
            root_d = ET.fromstring(raw_d)
            for el in root_d.iter():
                if el.tag.endswith("Envelope") and "axisLabels" in el.attrib:
                    parts = el.attrib["axisLabels"].split()
                    if len(parts) >= 2:
                        self.axis_e, self.axis_n = parts[0], parts[1]
                        break
            print(f"[hvbg-dgm1] WCS DescribeCoverage: id={self.coverage_id}, axes=({self.axis_e}, {self.axis_n})", flush=True)
        except Exception as exc:
            print(f"[hvbg-dgm1] WCS capabilities probe warning: {exc}", file=sys.stderr, flush=True)

    def _fetch_one_wcs_chunk(self, e0: int, n0: int, e1: int, n1: int) -> tuple[GeoRasterTile | None, bool]:
        cache_path = (self.cache_dir / f"dgm1_wcs_{e0}_{n0}_{e1}_{n1}.tif") if self.cache_dir else None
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
        raw = _http_get(url, timeout=35.0, retries=2)
        if not (raw[:2] in (b"II", b"MM") and len(raw) > 512):
            raise ValueError(f"Non-TIFF WCS response ({raw[:160]!r})")
        r = read_geotiff_float32(raw)
        if r is None:
            raise ValueError("Failed to decode HVBG DGM1 GeoTIFF")
        if cache_path is not None:
            cache_path.parent.mkdir(parents=True, exist_ok=True)
            cache_path.write_bytes(raw)
        return r, False

    def _fetch_from_gds_downloadcenter(
        self,
        min_lat: float,
        min_lon: float,
        max_lat: float,
        max_lon: float,
        needed_squares: set[tuple[int, int]],
        max_workers: int = 6,
    ) -> int:
        """Fetch exact intersecting 1 km x 1 km DGM1 GeoTIFFs from gds.hessen.de Downloadcenter ZIPs."""
        t0 = time.monotonic()
        missing = set(needed_squares)

        # 1. Load any already-cached 1 km DGM1 GeoTIFFs first
        if self.cache_dir is not None:
            for e_km, n_km in sorted(list(missing)):
                cp = self.cache_dir / f"dgm1_32_{e_km}_{n_km}.tif"
                if cp.is_file() and cp.stat().st_size > 1024:
                    r = read_geotiff_float32(cp)
                    if r is not None:
                        self.rasters.append(r)
                        self.cached_chunks += 1
                        missing.discard((e_km, n_km))
            muni_cache = self.cache_dir / "matched_municipalities.json"
            if muni_cache.is_file():
                try:
                    self.matched_municipalities = json.loads(muni_cache.read_text(encoding="utf-8"))
                except Exception:
                    pass

        if not missing:
            print(
                f"[hvbg-dgm1] Loaded all {self.cached_chunks}/{len(needed_squares)} DGM1 1m LiDAR GeoTIFFs "
                f"from cache in {time.monotonic() - t0:.1f}s",
                flush=True,
            )
            return len(self.rasters)

        # 2. Discover live Downloadcenter ZIP URLs for intersecting Hessian counties
        try:
            dls = _gds_list_county_downloads(
                "3D-Daten/Digitales Geländemodell (DGM1)",
                min_lat, min_lon, max_lat, max_lon,
            )
        except Exception as exc:
            print(f"[hvbg-dgm1] gds.hessen.de Downloadcenter listing unavailable ({exc})", file=sys.stderr, flush=True)
            return len(self.rasters)

        if not dls:
            return len(self.rasters)

        # Order priority municipalities around Baunatal/Kassel first for instant coverage
        prio_idx = {slug: i for i, slug in enumerate(_KASSEL_PRIORITY_MUNIS)}
        dls.sort(key=lambda item: (prio_idx.get(_norm_german_slug(item[1]), 999), item[1]))

        # 3. Peek ZIP Central Directories in tiny Range requests until all missing 1 km squares are mapped
        tile_sources: dict[tuple[int, int], tuple[str, int, str, int, int, int]] = {}
        matched_slugs: set[str] = set(self.matched_municipalities)
        for _cname, mname, zurl in dls:
            if not missing:
                break
            try:
                total_sz, entries = _gds_read_zip_cd(zurl)
            except Exception as exc:
                print(f"[hvbg-dgm1] ZIP CD peek warning ({mname}): {exc}", file=sys.stderr, flush=True)
                continue
            hit_any = False
            for fn, cm, csz, _usz, loff in entries:
                m = _DGM1_TILE_RE.search(fn)
                if not m:
                    continue
                sq = (int(m.group(1)), int(m.group(2)))
                if sq in missing:
                    tile_sources[sq] = (zurl, total_sz, fn, cm, csz, loff)
                    missing.discard(sq)
                    hit_any = True
                elif sq in needed_squares:
                    hit_any = True
            if hit_any:
                slug = _norm_german_slug(mname)
                if slug:
                    matched_slugs.add(slug)

        self.matched_municipalities = sorted(matched_slugs)
        if self.cache_dir is not None and self.matched_municipalities:
            self.cache_dir.mkdir(parents=True, exist_ok=True)
            (self.cache_dir / "matched_municipalities.json").write_text(
                json.dumps(self.matched_municipalities), encoding="utf-8"
            )

        print(
            f"[hvbg-dgm1] gds.hessen.de index mapped {len(tile_sources)} new + {self.cached_chunks} cached "
            f"/ {len(needed_squares)} 1km LiDAR tiles across {len(self.matched_municipalities)} municipalities "
            f"in {time.monotonic() - t0:.1f}s",
            flush=True,
        )

        # 4. Download & decode ONLY the needed 1 km GeoTIFFs in parallel via HTTP Range requests
        def _fetch_one(sq: tuple[int, int], src: tuple[str, int, str, int, int, int]) -> tuple[tuple[int, int], GeoRasterTile | None]:
            e_km, n_km = sq
            zurl, total_sz, fn, cm, csz, loff = src
            raw = _gds_range_extract_entry(zurl, total_sz, fn, cm, csz, loff)
            if not (raw[:2] in (b"II", b"MM") and len(raw) > 512):
                raise ValueError(f"Non-TIFF payload for {fn}")
            r = read_geotiff_float32(raw)
            if r is None:
                raise ValueError(f"GeoTIFF decode failed for {fn}")
            if self.cache_dir is not None:
                self.cache_dir.mkdir(parents=True, exist_ok=True)
                (self.cache_dir / f"dgm1_32_{e_km}_{n_km}.tif").write_bytes(raw)
            return sq, r

        if tile_sources:
            done_cnt = 0
            total_fetch = len(tile_sources)
            ordered_sources = sorted(tile_sources.items(), key=lambda kv: (kv[1][0], kv[1][5]))
            with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, min(3, max_workers))) as pool:
                fut_map = {pool.submit(_fetch_one, sq, src): sq for sq, src in ordered_sources}
                for fut in concurrent.futures.as_completed(fut_map):
                    sq = fut_map[fut]
                    try:
                        _, r = fut.result()
                        if r is not None:
                            self.rasters.append(r)
                            self.fetched_chunks += 1
                    except Exception as exc:
                        print(f"[hvbg-dgm1] Range extract failed for {sq}: {exc}", file=sys.stderr, flush=True)
                    done_cnt += 1
                    if done_cnt % 30 == 0 or done_cnt == total_fetch:
                        print(
                            f"[hvbg-dgm1] Downloaded {done_cnt}/{total_fetch} 1m LiDAR GeoTIFFs "
                            f"({time.monotonic() - t0:.1f}s)",
                            flush=True,
                        )
        return len(self.rasters)

    def prefetch_bbox(
        self,
        min_lat: float,
        min_lon: float,
        max_lat: float,
        max_lon: float,
        chunk_m: int = 2000,
        overlap_m: int = 16,
        max_workers: int = 3,
    ) -> int:
        if self.local_dir is not None:
            self.load_local_dir(self.local_dir)
            if self.rasters:
                return len(self.rasters)

        if not bbox_in_hesse(min_lat, min_lon, max_lat, max_lon):
            print("[hvbg-dgm1] Region outside Hesse; skipping HVBG DGM1", flush=True)
            return 0

        # Compute exact UTM32N envelope covering all 4 WGS84 corners (with 64 m margin)
        corners = [
            latlon_to_utm32(min_lat, min_lon),
            latlon_to_utm32(min_lat, max_lon),
            latlon_to_utm32(max_lat, min_lon),
            latlon_to_utm32(max_lat, max_lon),
        ]
        e_lo = min(c[0] for c in corners) - 64.0
        e_hi = max(c[0] for c in corners) + 64.0
        n_lo = min(c[1] for c in corners) - 64.0
        n_hi = max(c[1] for c in corners) + 64.0

        e_km0 = int(math.floor(e_lo / 1000.0))
        e_km1 = int(math.floor(e_hi / 1000.0))
        n_km0 = int(math.floor(n_lo / 1000.0))
        n_km1 = int(math.floor(n_hi / 1000.0))
        needed_squares = {
            (ek, nk)
            for ek in range(e_km0, e_km1 + 1)
            for nk in range(n_km0, n_km1 + 1)
        }

        # Primary: Official HVBG Downloadcenter (gds.hessen.de) via HTTP Range extraction
        self._fetch_from_gds_downloadcenter(min_lat, min_lon, max_lat, max_lon, needed_squares, max_workers=max_workers)
        if len(self.rasters) >= max(1, int(len(needed_squares) * 0.80)):
            print(
                f"[hvbg-dgm1] Ready: {len(self.rasters)}/{len(needed_squares)} official HVBG DGM1 1m LiDAR GeoTIFFs "
                f"(fetched={self.fetched_chunks}, cached={self.cached_chunks}, gdal={'yes' if gdal else 'no'})",
                flush=True,
            )
            return len(self.rasters)

        # Secondary fallback: INSPIRE WCS 2.0.1 (inspire-hessen.de/raster/dgm1/ows)
        min_e = int(math.floor(e_lo / chunk_m)) * chunk_m
        max_e = int(math.ceil(e_hi / chunk_m)) * chunk_m
        min_n = int(math.floor(n_lo / chunk_m)) * chunk_m
        max_n = int(math.ceil(n_hi / chunk_m)) * chunk_m
        tasks: list[tuple[int, int, int, int]] = [
            (e0 - overlap_m, n0 - overlap_m, e0 + chunk_m + overlap_m, n0 + chunk_m + overlap_m)
            for e0 in range(min_e, max_e, chunk_m)
            for n0 in range(min_n, max_n, chunk_m)
        ]
        if not tasks:
            return len(self.rasters)

        try:
            r0, from_cache = self._fetch_one_wcs_chunk(*tasks[0])
            if r0 is not None:
                self.rasters.append(r0)
                if from_cache:
                    self.cached_chunks += 1
                else:
                    self.fetched_chunks += 1
        except Exception as first_exc:
            print(f"[hvbg-dgm1] WCS fallback probe failed ({first_exc}); trying DescribeCoverage...", file=sys.stderr, flush=True)
            self._probe_wcs_axes()
            try:
                r0, from_cache = self._fetch_one_wcs_chunk(*tasks[0])
                if r0 is not None:
                    self.rasters.append(r0)
                    if from_cache:
                        self.cached_chunks += 1
                    else:
                        self.fetched_chunks += 1
            except Exception as exc2:
                print(f"[hvbg-dgm1] Warning: HVBG DGM1 WCS fallback unavailable: {exc2}", file=sys.stderr, flush=True)
                return len(self.rasters)

        remaining = tasks[1:]
        if remaining:
            with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
                fut_map = {pool.submit(self._fetch_one_wcs_chunk, *t): t for t in remaining}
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
                        print(f"[hvbg-dgm1] WCS chunk {fut_map[fut]} failed: {exc}", file=sys.stderr, flush=True)

        print(
            f"[hvbg-dgm1] Ready: {len(self.rasters)} DGM1 1m LiDAR GeoTIFF chunks "
            f"(fetched={self.fetched_chunks}, cached={self.cached_chunks}, gdal={'yes' if gdal else 'no'})",
            flush=True,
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
    """Pick German City Style facade color & type (1=plaster, 2=commercial, 3=civic, 4=industrial, 5=Klinker)."""
    f = func_str.strip().lower()
    # AdV ALKIS function codes:
    # 31001_1xxx = residential (1000-1999)
    # 31001_20xx = commercial/retail/office/hotel (2000-2099)
    # 31001_21xx..27xx = industrial/warehouse/garage/agriculture
    # 31001_3xxx = civic/public/school/church/Rathaus
    if f.startswith("31001_1") or "resid" in f or "wohn" in f:
        btype = city_style.BLDG_RESIDENTIAL_PLASTER
    elif f.startswith("31001_20") or any(k in f for k in ("shop", "retail", "comm", "handel", "kauf", "office", "büro", "hotel", "gast")):
        btype = city_style.BLDG_COMMERCIAL
    elif f.startswith("31001_2") or any(k in f for k in ("indus", "gew", "lager", "hall", "garage", "werk", "scheune")):
        btype = city_style.BLDG_INDUSTRIAL
    elif f.startswith("31001_3") or any(k in f for k in ("school", "schul", "church", "kirch", "rathaus", "public", "civic")):
        btype = city_style.BLDG_CIVIC
    else:
        btype = city_style.BLDG_COMMERCIAL if eave_h >= 11.5 else city_style.BLDG_RESIDENTIAL_PLASTER

    return _DEFAULT_STYLE.pick_facade(btype, seed)


def parse_lod2_gml_stream(
    stream,
    bbox_utm: tuple[float, float, float, float] | None = None,
) -> list[LoD2Building]:
    """Constant-memory streaming Expat parser for HVBG CityGML 1.0/2.0 & INSPIRE bu-core3d:Building GML.

    Skips WallSurface coordinates completely (~70% of CityGML XML volume) and rejects buildings
    outside bbox_utm before trigonometric UTM->WGS84 conversion, handling 2+ GB CityGML files
    in seconds using < 10 MB RAM.
    """
    import xml.parsers.expat as expat

    out: list[LoD2Building] = []
    min_e = max_e = min_n = max_n = 0.0
    if bbox_utm is not None:
        min_e, min_n, max_e, max_n = bbox_utm

    # Stack of active Building/BuildingPart records (handles nested consistsOfBuildingPart cleanly)
    bldg_stack: list[dict] = []
    # Surface mode stack: 0=other, 1=GroundSurface, 2=RoofSurface, 3=WallSurface
    surf_stack: list[int] = [0]
    capture_field: str | None = None
    capture_dim: int = 3
    capture_chunks: list[str] = []
    idx_seed = 0

    def _ltag(name: str) -> str:
        i = name.rfind(":")
        if i >= 0:
            return name[i + 1 :]
        j = name.rfind("}")
        return name[j + 1 :] if j >= 0 else name

    def _finalize_building(rec: dict) -> None:
        nonlocal idx_seed
        idx_seed += 1
        ground_rings = rec["ground"]
        roof_rings = rec["roof"]
        other_rings = rec["other"]

        # INSPIRE bu-core3d or lod2Solid without semantic GroundSurface/RoofSurface
        if not ground_rings and not roof_rings and other_rings:
            for ring in other_rings:
                _nx, _ny, nz = _poly_normal_3d(ring)
                zs = [p[2] for p in ring]
                z_span = max(zs) - min(zs)
                if abs(nz) < 0.30:
                    continue
                if nz < -0.5 or (z_span < 0.25 and nz < 0.0):
                    ground_rings.append(ring)
                else:
                    roof_rings.append(ring)

        footprint_3d: list[tuple[float, float, float]] | None = None
        if ground_rings:
            footprint_3d = max(ground_rings, key=_poly_area_2d_utm)
        elif other_rings:
            min_z_all = min(p[2] for r in other_rings for p in r)
            low_polys = [r for r in other_rings if (sum(p[2] for p in r) / len(r)) <= min_z_all + 1.2]
            footprint_3d = max(low_polys or other_rings, key=_poly_area_2d_utm)
        elif roof_rings:
            footprint_3d = max(roof_rings, key=_poly_area_2d_utm)

        if footprint_3d is None or len(footprint_3d) < 3:
            return

        # Fast UTM bbox reject BEFORE trigonometric UTM->WGS84 conversion
        if bbox_utm is not None:
            px0, py0, _ = footprint_3d[0]
            if 250000.0 <= px0 <= 750000.0 and 5200000.0 <= py0 <= 6000000.0:
                if not (min_e <= px0 <= max_e and min_n <= py0 <= max_n):
                    return
            elif 250000.0 <= py0 <= 750000.0 and 5200000.0 <= px0 <= 6000000.0:
                if not (min_e <= py0 <= max_e and min_n <= px0 <= max_n):
                    return

        coords_ll: list[tuple[float, float]] = []
        for px, py, _pz in footprint_3d:
            ll = _pair_to_latlon_hesse(px, py)
            if ll is not None:
                coords_ll.append(ll)
        coords_ll = _simplify_ring_latlon(coords_ll)
        if len(coords_ll) < 3:
            return

        ground_zs = [p[2] for ring in ground_rings for p in ring if p[2] > -200.0]
        roof_zs = [p[2] for ring in roof_rings for p in ring if p[2] > -200.0]
        all_zs = ground_zs + roof_zs
        if not all_zs and other_rings:
            all_zs = [p[2] for ring in other_rings for p in ring if p[2] > -200.0]

        z_ground = min(ground_zs) if ground_zs else (min(all_zs) if all_zs else 0.0)
        z_ridge = max(roof_zs) if roof_zs else (max(all_zs) if all_zs else z_ground)
        z_eave = min(roof_zs) if roof_zs else z_ridge

        measured_h = rec["measured_h"]
        storeys = rec["storeys"]
        roof_type_raw = rec["roof_type"]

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
        bid = rec["bid"] or f"lod2_{idx_seed}"
        seed = sum(ord(ch) for ch in bid) + idx_seed
        color_rgb, btype = _lod2_color_and_type(rec["func"], eave_h, seed)

        out.append(LoD2Building(
            bldg_id=bid,
            coords=coords_ll,
            eave_height_m=round(eave_h, 2),
            ridge_rise_m=round(ridge_rise, 2),
            roof_shape=roof_shape,
            levels=levels,
            bldg_type=btype,
            color_rgb=color_rgb,
            name=rec["name"],
        ))

    parser = expat.ParserCreate()
    parser.buffer_text = True

    def on_char(data: str) -> None:
        capture_chunks.append(data)

    def on_start(name: str, attrs: dict[str, str]) -> None:
        nonlocal capture_field, capture_dim
        if surf_stack[-1] == 3:
            return  # Fast-path skip all tags inside WallSurface without parsing prefix!
        lt = _ltag(name)
        if lt in ("Building", "BuildingPart"):
            bid = attrs.get("gml:id") or attrs.get("id") or ""
            bldg_stack.append({
                "bid": bid,
                "measured_h": 0.0,
                "roof_type": "",
                "func": "",
                "storeys": 0,
                "name": "",
                "ground": [],
                "roof": [],
                "other": [],
            })
            surf_stack.append(0)
            return

        if not bldg_stack:
            return

        cur_surf = surf_stack[-1]
        if lt == "WallSurface":
            surf_stack.append(3)
            return
        if lt == "GroundSurface":
            surf_stack.append(1)
            return
        if lt == "RoofSurface":
            surf_stack.append(2)
            return

        if lt == "posList":
            capture_field = "posList"
            try:
                capture_dim = int(attrs.get("srsDimension", "3"))
            except ValueError:
                capture_dim = 3
            capture_chunks.clear()
            parser.CharacterDataHandler = on_char
        elif lt in ("measuredHeight", "value", "roofType", "function", "currentUse",
                    "storeysAboveGround", "numberOfFloorsAboveGround", "name"):
            if lt == "name" and cur_surf != 0:
                return
            capture_field = lt
            capture_chunks.clear()
            parser.CharacterDataHandler = on_char

    def on_end(name: str) -> None:
        nonlocal capture_field
        if surf_stack[-1] == 3:
            if name.endswith("WallSurface"):
                surf_stack.pop()
            return
        lt = _ltag(name)
        if capture_field is not None and lt == capture_field:
            parser.CharacterDataHandler = None
            text = "".join(capture_chunks).strip()
            capture_chunks.clear()
            field = capture_field
            capture_field = None
            if text and bldg_stack:
                rec = bldg_stack[-1]
                cur_surf = surf_stack[-1]
                if field == "posList":
                    ring = _parse_poslist_3d(text, dim=capture_dim)
                    if len(ring) >= 3:
                        if cur_surf == 1:
                            rec["ground"].append(ring)
                        elif cur_surf == 2:
                            rec["roof"].append(ring)
                        elif cur_surf == 0:
                            rec["other"].append(ring)
                elif field in ("measuredHeight", "value"):
                    if rec["measured_h"] <= 0.0:
                        try:
                            v = float(text)
                            if 1.5 <= v <= 180.0:
                                rec["measured_h"] = v
                        except ValueError:
                            pass
                elif field == "roofType":
                    rec["roof_type"] = text
                elif field in ("function", "currentUse"):
                    if not rec["func"]:
                        rec["func"] = text
                elif field in ("storeysAboveGround", "numberOfFloorsAboveGround"):
                    try:
                        rec["storeys"] = max(rec["storeys"], int(float(text)))
                    except ValueError:
                        pass
                elif field == "name":
                    if not rec["name"] and not text.startswith("DEHE") and len(text) <= 64:
                        rec["name"] = text
            return

        if not bldg_stack:
            return
        if lt in ("WallSurface", "GroundSurface", "RoofSurface"):
            if len(surf_stack) > 1:
                surf_stack.pop()
            return
        if lt in ("Building", "BuildingPart"):
            rec = bldg_stack.pop()
            if len(surf_stack) > 1:
                surf_stack.pop()
            _finalize_building(rec)

    parser.StartElementHandler = on_start
    parser.EndElementHandler = on_end

    try:
        while True:
            chunk = stream.read(1 << 18)  # 256 KiB streaming reads
            if not chunk:
                break
            parser.Parse(chunk, False)
        parser.Parse(b"", True)
    except expat.ExpatError as exc:
        print(f"[hvbg-lod2] GML parse warning: {exc}", file=sys.stderr, flush=True)
    return out


def parse_lod2_gml_bytes(
    raw: bytes,
    bbox_utm: tuple[float, float, float, float] | None = None,
) -> list[LoD2Building]:
    """Parse HVBG CityGML 1.0/2.0 (bldg:Building) AND INSPIRE bu-core3d:Building GML into LoD2Building list."""
    if not raw or b"<" not in raw:
        return []
    return parse_lod2_gml_stream(io.BytesIO(raw), bbox_utm=bbox_utm)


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


_ENVELOPE_RE = re.compile(
    r"<gml:lowerCorner[^>]*>\s*([0-9.]+)\s+([0-9.]+).*?"
    r"<gml:upperCorner[^>]*>\s*([0-9.]+)\s+([0-9.]+)",
    re.S,
)


def _gds_peek_lod2_envelope(zip_url: str) -> tuple[float, float, float, float] | None:
    """Read only the first 16 KiB of a remote LoD2 CityGML ZIP to extract its <gml:Envelope> UTM32N bounds."""
    try:
        _, _, hdr = _http_get_full(
            zip_url, timeout=15.0, retries=2, extra_headers={"Range": "bytes=0-16383"}
        )
        if len(hdr) < 30 or hdr[:4] != b"PK\x03\x04":
            return None
        comp_meth = struct.unpack_from("<H", hdr, 8)[0]
        fn_len, ex_len = struct.unpack_from("<HH", hdr, 26)
        payload = hdr[30 + fn_len + ex_len :]
        if comp_meth == 8:
            raw_head = zlib.decompressobj(-15).decompress(payload, 16384)
        elif comp_meth == 0:
            raw_head = payload[:16384]
        else:
            return None
        txt = raw_head.decode("utf-8", errors="ignore")
        m = _ENVELOPE_RE.search(txt)
        if not m:
            return None
        return float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4))
    except Exception:
        return None


def _serialize_lod2_buildings(bldgs: list[LoD2Building]) -> str:
    return json.dumps([
        [b.bldg_id, b.coords, b.eave_height_m, b.ridge_rise_m, b.roof_shape, b.levels, b.bldg_type, b.color_rgb, b.name]
        for b in bldgs
    ], separators=(",", ":"))


def _deserialize_lod2_buildings(text: str) -> list[LoD2Building]:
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


def _gds_lod2_worker(
    mname: str,
    zip_url: str,
    bbox_utm: tuple[float, float, float, float],
    cache_path_str: str | None,
) -> tuple[str, list[LoD2Building], bool, float, float]:
    """Top-level picklable worker: downloads & stream-parses one HVBG LoD2 municipality ZIP."""
    cache_path = Path(cache_path_str) if cache_path_str else None
    if cache_path is not None and cache_path.is_file():
        try:
            return mname, _deserialize_lod2_buildings(cache_path.read_text(encoding="utf-8")), True, 0.0, 0.0
        except Exception:
            pass

    t0 = time.monotonic()
    with tempfile.NamedTemporaryFile(suffix=".zip", delete=True) as tmpf:
        last_exc: Exception | None = None
        for attempt in range(4):
            try:
                tmpf.seek(0)
                tmpf.truncate(0)
                req = urllib.request.Request(zip_url, headers={"User-Agent": USER_AGENT})
                with urllib.request.urlopen(req, timeout=120.0) as resp:
                    while True:
                        buf = resp.read(1 << 20)
                        if not buf:
                            break
                        tmpf.write(buf)
                tmpf.flush()
                last_exc = None
                break
            except Exception as exc:
                last_exc = exc
                if attempt + 1 < 4:
                    time.sleep(min(16.0, 2.5 * (2 ** attempt)))
        if last_exc is not None:
            raise last_exc

        dl_s = time.monotonic() - t0
        bldgs: list[LoD2Building] = []
        with zipfile.ZipFile(tmpf.name, "r") as zf:
            for member in zf.namelist():
                if member.lower().endswith((".gml", ".xml")):
                    with zf.open(member, "r") as mstream:
                        bldgs.extend(parse_lod2_gml_stream(mstream, bbox_utm=bbox_utm))
        parse_s = time.monotonic() - t0 - dl_s

    if cache_path is not None:
        cache_path.parent.mkdir(parents=True, exist_ok=True)
        cache_path.write_text(_serialize_lod2_buildings(bldgs), encoding="utf-8")
    return mname, bldgs, False, dl_s, parse_s


class HVBGLoD2Provider:
    """Fetches & parses official HVBG LoD2 3D cadastral buildings (CityGML / INSPIRE bu-core3d).

    Primary source: Official HVBG Downloadcenter (gds.hessen.de) CityGML LoD2 ZIPs streamed
    directly with constant RAM and compact per-municipality JSON caching (dl-de/zero-2-0).
    Secondary fallback: INSPIRE bu-core3d WFS / Geoportal Hessen OGC API Features.
    """

    def __init__(self, cache_dir: Path | None = None, local_dir: Path | None = None):
        self.cache_dir = (cache_dir / "lod2") if cache_dir is not None else None
        self.local_dir = local_dir
        self.buildings: list[LoD2Building] = []
        self.wfs_typename = "bu-core3d:Building"
        self.wfs_srs = "urn:ogc:def:crs:EPSG::25832"

    def _probe_wfs_typename(self) -> None:
        try:
            url = f"{HVBG_LOD2_WFS_URL}?SERVICE=WFS&VERSION=2.0.0&REQUEST=GetCapabilities"
            raw = _http_get(url, timeout=15.0, retries=2)
            root = ET.fromstring(raw)
            for el in root.iter():
                if _local_tag(el.tag) == "Name" and el.text:
                    nm = el.text.strip()
                    if "building" in nm.lower() and "part" not in nm.lower():
                        self.wfs_typename = nm
                        break
            print(f"[hvbg-lod2] WFS GetCapabilities typename={self.wfs_typename}", flush=True)
        except Exception as exc:
            print(f"[hvbg-lod2] WFS GetCapabilities probe warning: {exc}", file=sys.stderr, flush=True)

    def load_local_dir(self, lod2_dir: Path, bbox_utm: tuple[float, float, float, float] | None = None) -> int:
        if not lod2_dir.is_dir():
            return 0
        count = 0
        for fp in sorted(lod2_dir.rglob("*")):
            if not fp.is_file():
                continue
            suf = fp.suffix.lower()
            if suf in (".gml", ".xml"):
                with fp.open("rb") as fh:
                    bs = parse_lod2_gml_stream(fh, bbox_utm=bbox_utm)
                self.buildings.extend(bs)
                count += len(bs)
            elif suf == ".zip":
                try:
                    with zipfile.ZipFile(fp, "r") as zf:
                        for name in zf.namelist():
                            if name.lower().endswith((".gml", ".xml")):
                                with zf.open(name, "r") as member_stream:
                                    bs = parse_lod2_gml_stream(member_stream, bbox_utm=bbox_utm)
                                self.buildings.extend(bs)
                                count += len(bs)
                except Exception as exc:
                    print(f"[hvbg-lod2] Zip read warning ({fp.name}): {exc}", file=sys.stderr, flush=True)
        if count:
            print(f"[hvbg-lod2] Loaded {count} local LoD2 3D buildings from {lod2_dir}", flush=True)
        return count

    def _serialize_buildings(self, bldgs: list[LoD2Building]) -> str:
        return _serialize_lod2_buildings(bldgs)

    def _deserialize_buildings(self, text: str) -> list[LoD2Building]:
        return _deserialize_lod2_buildings(text)

    def _download_and_parse_gds_zip(
        self,
        mname: str,
        zip_url: str,
        bbox_utm: tuple[float, float, float, float],
        bbox_tag: str,
    ) -> tuple[list[LoD2Building], bool]:
        slug = _norm_german_slug(mname) or "muni"
        cache_path = (self.cache_dir / f"gds_lod2_{slug}_{bbox_tag}.json") if self.cache_dir else None
        _nm, bldgs, was_cached, dl_s, parse_s = _gds_lod2_worker(
            mname, zip_url, bbox_utm, str(cache_path) if cache_path is not None else None
        )
        if not was_cached:
            print(
                f"[hvbg-lod2] {mname}: parsed {len(bldgs)} LoD2 buildings in bbox "
                f"(dl={dl_s:.1f}s, parse={parse_s:.1f}s)",
                flush=True,
            )
        return bldgs, was_cached

    def _fetch_from_gds_downloadcenter(
        self,
        min_lat: float,
        min_lon: float,
        max_lat: float,
        max_lon: float,
        bbox_utm: tuple[float, float, float, float],
        hint_municipalities: list[str] | None = None,
        time_budget_s: float = 360.0,
    ) -> int:
        t0 = time.monotonic()
        min_e, min_n, max_e, max_n = bbox_utm
        bbox_tag = hashlib.sha1(f"{int(min_e)}_{int(min_n)}_{int(max_e)}_{int(max_n)}".encode()).hexdigest()[:10]

        try:
            dls = _gds_list_county_downloads(
                "3D-Daten/3D-Gebäudemodelle/3D-Gebäudemodelle LoD2",
                min_lat, min_lon, max_lat, max_lon,
            )
        except Exception as exc:
            print(f"[hvbg-lod2] gds.hessen.de Downloadcenter listing unavailable ({exc})", file=sys.stderr, flush=True)
            return 0

        if not dls:
            return 0

        hint_set = {_norm_german_slug(h) for h in (hint_municipalities or ()) if h}
        prio_idx = {slug: i for i, slug in enumerate(_KASSEL_PRIORITY_MUNIS)}

        # Select matching municipalities: prefer DGM1-confirmed intersection slugs; otherwise
        # peek each ZIP's 16 KiB <gml:Envelope> header to select strictly intersecting towns!
        targets: list[tuple[str, str]] = []
        if hint_set:
            for _cname, mname, zurl in dls:
                slug = _norm_german_slug(mname)
                if slug in hint_set:
                    targets.append((mname, zurl))

        if not targets:
            ordered = sorted(dls, key=lambda item: (prio_idx.get(_norm_german_slug(item[1]), 999), item[1]))
            for _cname, mname, zurl in ordered:
                env = _gds_peek_lod2_envelope(zurl)
                if env is None:
                    continue
                if not (env[2] < min_e or env[0] > max_e or env[3] < min_n or env[1] > max_n):
                    targets.append((mname, zurl))

        # Order targets so Kassel & Baunatal (largest files) start immediately on parallel cores
        targets.sort(key=lambda item: (prio_idx.get(_norm_german_slug(item[0]), 999), item[0]))
        if not targets:
            return 0

        seen_ids: set[str] = set()
        cached_cnt = 0
        fetched_cnt = 0

        def _ingest(mname: str, bs: list[LoD2Building], was_cached: bool, dl_s: float, parse_s: float) -> None:
            nonlocal cached_cnt, fetched_cnt
            if was_cached:
                cached_cnt += 1
            else:
                fetched_cnt += 1
                print(
                    f"[hvbg-lod2] {mname}: parsed {len(bs)} LoD2 buildings in bbox "
                    f"(dl={dl_s:.1f}s, parse={parse_s:.1f}s)",
                    flush=True,
                )
            for b in bs:
                if b.bldg_id not in seen_ids:
                    seen_ids.add(b.bldg_id)
                    self.buildings.append(b)

        jobs: list[tuple[str, str, str | None]] = []
        for mname, zurl in targets:
            slug = _norm_german_slug(mname) or "muni"
            cpath = (self.cache_dir / f"gds_lod2_{slug}_{bbox_tag}.json") if self.cache_dir else None
            jobs.append((mname, zurl, str(cpath) if cpath is not None else None))

        workers = min(3, max(1, os.cpu_count() or 2), len(jobs))
        ran_parallel = False
        if workers > 1:
            try:
                pool = concurrent.futures.ProcessPoolExecutor(max_workers=workers)
                ran_parallel = True
                try:
                    futs = {
                        pool.submit(_gds_lod2_worker, mname, zurl, bbox_utm, cpath_str): mname
                        for mname, zurl, cpath_str in jobs
                    }
                    deadline = t0 + time_budget_s
                    pending = set(futs.keys())
                    while pending:
                        rem = deadline - time.monotonic()
                        if rem <= 0.0:
                            print(
                                f"[hvbg-lod2] Time budget ({time_budget_s:.0f}s) reached; stopping after "
                                f"{len(self.buildings)} buildings",
                                flush=True,
                            )
                            break
                        done, pending = concurrent.futures.wait(
                            pending, timeout=min(rem, 5.0), return_when=concurrent.futures.FIRST_COMPLETED
                        )
                        for fut in done:
                            mname = futs[fut]
                            try:
                                _nm, bs, was_cached, dl_s, parse_s = fut.result()
                                _ingest(mname, bs, was_cached, dl_s, parse_s)
                            except Exception as exc:
                                print(f"[hvbg-lod2] Municipality {mname} warning: {exc}", file=sys.stderr, flush=True)
                finally:
                    pool.shutdown(wait=not pending, cancel_futures=bool(pending))
            except (OSError, PermissionError):
                ran_parallel = False

        if not ran_parallel:
            for mname, zurl, cpath_str in jobs:
                if time.monotonic() - t0 > time_budget_s:
                    print(
                        f"[hvbg-lod2] Time budget ({time_budget_s:.0f}s) reached; stopping after "
                        f"{len(self.buildings)} buildings",
                        flush=True,
                    )
                    break
                try:
                    _nm, bs, was_cached, dl_s, parse_s = _gds_lod2_worker(mname, zurl, bbox_utm, cpath_str)
                    _ingest(mname, bs, was_cached, dl_s, parse_s)
                except Exception as exc:
                    print(f"[hvbg-lod2] Municipality {mname} warning: {exc}", file=sys.stderr, flush=True)

        print(
            f"[hvbg-lod2] Ready (gds.hessen.de): {len(self.buildings)} official HVBG LoD2 3D buildings "
            f"from {fetched_cnt} downloaded + {cached_cnt} cached / {len(targets)} municipalities "
            f"in {time.monotonic() - t0:.1f}s",
            flush=True,
        )
        return len(self.buildings)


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
                    raw = _http_get(url, timeout=25.0, retries=2)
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
                raw = _http_get(oaf_url, timeout=20.0, retries=2)
                bldgs = parse_lod2_geojson_bytes(raw)
            except Exception:
                pass

        if cache_path is not None and bldgs:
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
        time_budget_s: float = 360.0,
        hint_municipalities: list[str] | None = None,
    ) -> int:
        corners = [
            latlon_to_utm32(min_lat, min_lon),
            latlon_to_utm32(min_lat, max_lon),
            latlon_to_utm32(max_lat, min_lon),
            latlon_to_utm32(max_lat, max_lon),
        ]
        bbox_utm = (
            min(c[0] for c in corners) - 80.0,
            min(c[1] for c in corners) - 80.0,
            max(c[0] for c in corners) + 80.0,
            max(c[1] for c in corners) + 80.0,
        )

        if self.local_dir is not None:
            self.load_local_dir(self.local_dir, bbox_utm=bbox_utm)
            if self.buildings:
                return len(self.buildings)

        if not bbox_in_hesse(min_lat, min_lon, max_lat, max_lon):
            return 0

        # Primary: Official HVBG Downloadcenter CityGML LoD2 ZIPs (fast, complete, zero WFS rate-limit)
        gds_cnt = self._fetch_from_gds_downloadcenter(
            min_lat, min_lon, max_lat, max_lon, bbox_utm,
            hint_municipalities=hint_municipalities,
            time_budget_s=time_budget_s,
        )
        if gds_cnt > 0:
            return gds_cnt

        # Secondary fallback: INSPIRE bu-core3d WFS / OGC API Features (with bounded sliding window!)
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

        mid_e = 0.5 * (min_e + max_e)
        mid_n = 0.5 * (min_n + max_n)
        tasks.sort(key=lambda t: (0.5 * (t[0] + t[2]) - mid_e) ** 2 + (0.5 * (t[1] + t[3]) - mid_n) ** 2)

        t0 = time.monotonic()
        seen_ids: set[str] = set()
        cached_cnt = 0
        fetched_cnt = 0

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
            if not b0:
                print("[hvbg-lod2] WFS/OAF probe returned 0 LoD2 buildings; keeping OSM fallback", file=sys.stderr, flush=True)
                return 0
        except Exception as exc:
            print(f"[hvbg-lod2] Live WFS/OAF probe unavailable ({exc}); keeping OSM building fallback", file=sys.stderr, flush=True)
            return 0

        # Bounded sliding-window executor: never queues 150 tasks up front, so time_budget_s is strictly enforced!
        remaining = iter(tasks[1:])
        pool = concurrent.futures.ThreadPoolExecutor(max_workers=max_workers)
        try:
            in_flight: dict[concurrent.futures.Future, tuple[int, int, int, int]] = {}
            for _ in range(max_workers * 2):
                nxt = next(remaining, None)
                if nxt is None:
                    break
                in_flight[pool.submit(self._fetch_tile_lod2, *nxt)] = nxt

            while in_flight:
                rem_s = time_budget_s - (time.monotonic() - t0)
                if rem_s <= 0.0:
                    break
                done, _ = concurrent.futures.wait(
                    in_flight.keys(), timeout=min(5.0, rem_s),
                    return_when=concurrent.futures.FIRST_COMPLETED,
                )
                for fut in done:
                    in_flight.pop(fut, None)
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
                    if time.monotonic() - t0 < time_budget_s:
                        nxt = next(remaining, None)
                        if nxt is not None:
                            in_flight[pool.submit(self._fetch_tile_lod2, *nxt)] = nxt
        finally:
            pool.shutdown(wait=False, cancel_futures=True)

        print(
            f"[hvbg-lod2] Ready (WFS/OAF): {len(self.buildings)} official HVBG LoD2 3D buildings "
            f"(chunks fetched={fetched_cnt}, cached={cached_cnt}/{len(tasks)})",
            flush=True,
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

        # Primary: Official HVBG LIKA ogc-free-images WMS (verified fast 200 OK JPEG);
        # Secondary: INSPIRE DOP20 WMS fallback.
        urls = (
            f"{HVBG_DOP20_LIKA_WMS_URL}?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap"
            f"&LAYERS=he_dop_rgb&STYLES=&CRS=EPSG:3857"
            f"&BBOX={minx:.2f},{miny:.2f},{maxx:.2f},{maxy:.2f}&WIDTH={sz}&HEIGHT={sz}&FORMAT=image/jpeg",
            f"{HVBG_DOP20_INSPIRE_WMS_URL}?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap"
            f"&LAYERS=OI.OrthoimageCoverage&STYLES=&CRS=EPSG:3857"
            f"&BBOX={minx:.2f},{miny:.2f},{maxx:.2f},{maxy:.2f}&WIDTH={sz}&HEIGHT={sz}&FORMAT=image/jpeg",
        )

        for url in urls:
            try:
                raw = _http_get(url, timeout=30.0, retries=3)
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
        max_workers: int = 4,
    ) -> tuple[int, int]:
        """Fetch & encode WebP orthophoto textures for all compiled Slippy tiles. Returns (written, total_bytes)."""
        if Image is None or not tile_bounds_map:
            return 0, 0

        t0 = time.monotonic()
        items = sorted(tile_bounds_map.items())
        written = 0
        cached = 0
        total_bytes = 0

        # Probe first tile quickly so offline runs don't wait on 200 timeouts
        (tx0, ty0), b0 = items[0]
        p0 = tiles_out_dir / str(tx0) / f"{ty0}.webp"
        ok0, c0 = self._fetch_one_webp(zoom, tx0, ty0, b0, p0)
        if not ok0:
            print("[hvbg-dop20] DOP20 WMS probe unavailable; skipping static WebP generation (client will fallback cleanly)", file=sys.stderr, flush=True)
            return 0, 0
        written += 1
        if c0:
            cached += 1
        total_bytes += p0.stat().st_size

        remaining = items[1:]
        if remaining:
            done_cnt = 1
            total_items = len(items)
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
                    done_cnt += 1
                    if done_cnt % 50 == 0 or done_cnt == total_items:
                        print(
                            f"[hvbg-dop20] Progress: {done_cnt}/{total_items} tiles "
                            f"(ok={written}, cached={cached}, {time.monotonic() - t0:.1f}s)",
                            flush=True,
                        )

        print(
            f"[hvbg-dop20] Exported {written}/{len(items)} DOP20 WebP ground textures "
            f"({total_bytes / 1024:.1f} KiB, cached={cached}, {time.monotonic() - t0:.1f}s)",
            flush=True,
        )
        return written, total_bytes

