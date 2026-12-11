#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Reusable city visual style presets for DriveSim 2 Map Builder (default: 'german-city').

Loads assets/styles/german_city_style.json (with built-in fallback) so the same architectural
palettes, Klinker/plaster material ratios, road median/cycleway rules, streetlamp & avenue tree
spacings, and pilot coordinates can be applied to Baunatal, Kassel, Frankfurt, or any German city
with a single `--style german-city` flag.
"""

from __future__ import annotations

import json
from dataclasses import dataclass
from pathlib import Path

# Building type codes shared with src/render/city_style.h & src/map/road_mesh.c
BLDG_RESIDENTIAL_PLASTER = 1
BLDG_COMMERCIAL = 2
BLDG_CIVIC = 3
BLDG_INDUSTRIAL = 4
BLDG_RESIDENTIAL_KLINKER = 5

# Central Baunatal reference pilot square (~1.1 x 1.1 km: Marktplatz / Friedrich-Ebert-Allee / Altenbauna)
BAUNATAL_PILOT_BBOX = (51.2505, 9.4060, 51.2615, 9.4235)

_REPO_ROOT = Path(__file__).resolve().parents[2]
_STYLES_DIR = _REPO_ROOT / "assets" / "styles"

_BUILTIN_GERMAN_CITY = {
    "id": "german-city",
    "name": "German City Style",
    "version": "0.6.7",
    "reference_city": "Baunatal (Marktplatz / Friedrich-Ebert-Allee / Altenbauna)",
    "pilot_bbox": list(BAUNATAL_PILOT_BBOX),
    "buildings": {
        "klinker_brick_ratio": 0.28,
        "palettes": {
            "residential_plaster": [
                "#EAE3D4", "#E4DAC9", "#F0ECE4", "#DFD0B8",
                "#E8D8BE", "#D5D4CE", "#C9C8C3", "#E6DEC8",
            ],
            "residential_klinker": [
                "#9A5542", "#87483A", "#A65E47", "#B0886B",
            ],
            "commercial_civic": [
                "#DBDDE0", "#E5E1D8", "#CFD4D9", "#DDD6C8",
                "#C8C7C1", "#D6C8B4",
            ],
            "industrial": [
                "#C4C9CE", "#B8BFC6", "#D0D3D6", "#AEB4BA",
            ],
        },
    },
    "roads": {
        "median_min_road_width_m": 8.4,
    },
    "street_environment": {
        "streetlamp_spacing_arterial_m": 28.0,
        "streetlamp_spacing_residential_m": 32.0,
        "avenue_tree_spacing_m": 28.0,
        "tree_scale_min": 0.74,
        "tree_scale_max": 1.38,
        "max_trees_per_tile": 380,
        "railings_near_crossings": True,
        "bollards_on_plazas": True,
    },
}


def _hex_list(items: list[str]) -> tuple[int, ...]:
    out = []
    for s in items:
        s_clean = s.strip().lstrip("#")
        if len(s_clean) == 6:
            out.append(int(s_clean, 16))
    return tuple(out) or (0xEAE3D4,)


@dataclass(frozen=True)
class CityStylePreset:
    id: str
    name: str
    version: str
    reference_city: str
    pilot_bbox: tuple[float, float, float, float]
    klinker_brick_ratio: float
    pal_res_plaster: tuple[int, ...]
    pal_res_klinker: tuple[int, ...]
    pal_commercial: tuple[int, ...]
    pal_industrial: tuple[int, ...]
    median_min_road_width_m: float
    lamp_spacing_arterial_m: float
    lamp_spacing_residential_m: float
    avenue_tree_spacing_m: float
    tree_scale_min: float
    tree_scale_max: float
    max_trees_per_tile: int
    railings_near_crossings: bool
    bollards_on_plazas: bool

    def pick_facade(self, bldg_type: int, seed: int, material_hint: str = "") -> tuple[int, int]:
        """Return (color_rgb, refined_bldg_type) consistent with German City Style."""
        mat = material_hint.strip().lower()
        btype = bldg_type
        if btype == BLDG_RESIDENTIAL_PLASTER:
            if mat in ("brick", "clinker", "klinker", "masonry"):
                btype = BLDG_RESIDENTIAL_KLINKER
            elif mat == "" and ((seed % 100) < int(round(self.klinker_brick_ratio * 100))):
                btype = BLDG_RESIDENTIAL_KLINKER

        if btype == BLDG_RESIDENTIAL_KLINKER:
            pal = self.pal_res_klinker
        elif btype in (BLDG_COMMERCIAL, BLDG_CIVIC):
            pal = self.pal_commercial
        elif btype == BLDG_INDUSTRIAL:
            pal = self.pal_industrial
        else:
            pal = self.pal_res_plaster
        return pal[abs(seed) % len(pal)], btype

    def tree_scale(self, seed: int) -> float:
        span = max(0.05, self.tree_scale_max - self.tree_scale_min)
        frac = ((abs(seed) * 2654435761) & 0xFFFF) / 65535.0
        return round(self.tree_scale_min + frac * span, 2)


def load_city_style(style_id: str = "german-city") -> CityStylePreset:
    """Load a reusable city style preset from assets/styles/<name>.json or built-in defaults."""
    norm = (style_id or "german-city").strip().lower()
    raw = _BUILTIN_GERMAN_CITY
    fname = f"{norm.replace('-', '_')}_style.json"
    candidates = [_STYLES_DIR / fname, _STYLES_DIR / f"{norm.replace('-', '_')}.json", _STYLES_DIR / "german_city_style.json"]
    for p in candidates:
        if p.is_file():
            try:
                raw = json.loads(p.read_text(encoding="utf-8"))
                break
            except Exception:
                pass

    b = raw.get("buildings", {})
    pals = b.get("palettes", {})
    r = raw.get("roads", {})
    se = raw.get("street_environment", {})
    pb = raw.get("pilot_bbox", list(BAUNATAL_PILOT_BBOX))
    pilot = (float(pb[0]), float(pb[1]), float(pb[2]), float(pb[3])) if len(pb) == 4 else BAUNATAL_PILOT_BBOX

    return CityStylePreset(
        id=str(raw.get("id", "german-city")),
        name=str(raw.get("name", "German City Style")),
        version=str(raw.get("version", "0.6.7")),
        reference_city=str(raw.get("reference_city", "Baunatal")),
        pilot_bbox=pilot,
        klinker_brick_ratio=float(b.get("klinker_brick_ratio", 0.28)),
        pal_res_plaster=_hex_list(pals.get("residential_plaster", _BUILTIN_GERMAN_CITY["buildings"]["palettes"]["residential_plaster"])),
        pal_res_klinker=_hex_list(pals.get("residential_klinker", _BUILTIN_GERMAN_CITY["buildings"]["palettes"]["residential_klinker"])),
        pal_commercial=_hex_list(pals.get("commercial_civic", _BUILTIN_GERMAN_CITY["buildings"]["palettes"]["commercial_civic"])),
        pal_industrial=_hex_list(pals.get("industrial", _BUILTIN_GERMAN_CITY["buildings"]["palettes"]["industrial"])),
        median_min_road_width_m=float(r.get("median_min_road_width_m", 8.4)),
        lamp_spacing_arterial_m=float(se.get("streetlamp_spacing_arterial_m", 28.0)),
        lamp_spacing_residential_m=float(se.get("streetlamp_spacing_residential_m", 32.0)),
        avenue_tree_spacing_m=float(se.get("avenue_tree_spacing_m", 28.0)),
        tree_scale_min=float(se.get("tree_scale_min", 0.74)),
        tree_scale_max=float(se.get("tree_scale_max", 1.38)),
        max_trees_per_tile=int(se.get("max_trees_per_tile", 380)),
        railings_near_crossings=bool(se.get("railings_near_crossings", True)),
        bollards_on_plazas=bool(se.get("bollards_on_plazas", True)),
    )
