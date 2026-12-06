#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Generate crisp German StVO traffic sign texture atlas (assets/signs/DE/atlas.png) and signs.json."""

from __future__ import annotations

import json
import math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

FONT_BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
CELL = 256
COLS = 4
ROWS = 3

RED = (205, 28, 36, 255)
BLUE = (18, 86, 168, 255)
YELLOW = (247, 202, 24, 255)
WHITE = (248, 248, 248, 255)
BLACK = (24, 24, 28, 255)


def load_font(size: int) -> ImageFont.FreeTypeFont:
    try:
        return ImageFont.truetype(FONT_BOLD, size)
    except OSError:
        return ImageFont.load_default()


def draw_centered_text(draw: ImageDraw.ImageDraw, cx: float, cy: float, text: str, size: int, fill):
    font = load_font(size)
    bbox = draw.textbbox((0, 0), text, font=font)
    tw = bbox[2] - bbox[0]
    th = bbox[3] - bbox[1]
    draw.text((cx - tw / 2 - bbox[0], cy - th / 2 - bbox[1]), text, font=font, fill=fill)


def regular_polygon(cx: float, cy: float, r: float, sides: int, rot_deg: float) -> list[tuple[float, float]]:
    pts = []
    for i in range(sides):
        ang = math.radians(rot_deg + i * 360.0 / sides)
        pts.append((cx + r * math.cos(ang), cy + r * math.sin(ang)))
    return pts


def render_cell(kind: str) -> Image.Image:
    # Supersample 2x for razor-sharp antialiased edges
    s = CELL * 2
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    cx = cy = s / 2

    if kind == "DE:206":  # STOP octagon
        d.polygon(regular_polygon(cx, cy, s * 0.46, 8, 22.5), fill=WHITE)
        d.polygon(regular_polygon(cx, cy, s * 0.43, 8, 22.5), fill=RED)
        draw_centered_text(d, cx, cy, "STOP", int(s * 0.24), WHITE)

    elif kind == "DE:205":  # Give Way inverted triangle
        outer = [(cx, s * 0.90), (s * 0.08, s * 0.14), (s * 0.92, s * 0.14)]
        inner = [(cx, s * 0.72), (s * 0.23, s * 0.24), (s * 0.77, s * 0.24)]
        d.polygon(outer, fill=RED)
        d.polygon(inner, fill=WHITE)

    elif kind == "DE:306":  # Priority road diamond
        d.polygon([(cx, s * 0.04), (s * 0.96, cy), (cx, s * 0.96), (s * 0.04, cy)], fill=BLACK)
        d.polygon([(cx, s * 0.07), (s * 0.93, cy), (cx, s * 0.93), (s * 0.07, cy)], fill=WHITE)
        d.polygon([(cx, s * 0.20), (s * 0.80, cy), (cx, s * 0.80), (s * 0.20, cy)], fill=BLACK)
        d.polygon([(cx, s * 0.22), (s * 0.78, cy), (cx, s * 0.78), (s * 0.22, cy)], fill=YELLOW)

    elif kind.startswith("DE:274-"):  # Speed limit circle
        val = kind.split("-")[-1]
        d.ellipse([s * 0.05, s * 0.05, s * 0.95, s * 0.95], fill=RED)
        d.ellipse([s * 0.17, s * 0.17, s * 0.83, s * 0.83], fill=WHITE)
        fsize = int(s * (0.31 if len(val) <= 2 else 0.24))
        draw_centered_text(d, cx, cy, val, fsize, BLACK)

    elif kind == "DE:274.1":  # Zone 30
        d.rounded_rectangle([s * 0.06, s * 0.06, s * 0.94, s * 0.94], radius=24, fill=WHITE, outline=BLACK, width=10)
        d.ellipse([s * 0.20, s * 0.12, s * 0.80, s * 0.72], fill=RED)
        d.ellipse([s * 0.28, s * 0.20, s * 0.72, s * 0.64], fill=WHITE)
        draw_centered_text(d, cx, s * 0.42, "30", int(s * 0.21), BLACK)
        draw_centered_text(d, cx, s * 0.82, "ZONE", int(s * 0.15), BLACK)

    elif kind == "DE:325.1":  # Living street / Spielstraße
        d.rounded_rectangle([s * 0.05, s * 0.16, s * 0.95, s * 0.84], radius=22, fill=WHITE)
        d.rounded_rectangle([s * 0.08, s * 0.19, s * 0.92, s * 0.81], radius=16, fill=BLUE)
        # House silhouette
        d.polygon([(s * 0.16, s * 0.46), (s * 0.26, s * 0.30), (s * 0.36, s * 0.46)], fill=WHITE)
        d.rectangle([s * 0.19, s * 0.46, s * 0.33, s * 0.66], fill=WHITE)
        # Car silhouette on right
        d.rounded_rectangle([s * 0.60, s * 0.50, s * 0.84, s * 0.64], radius=10, fill=WHITE)
        d.rounded_rectangle([s * 0.65, s * 0.38, s * 0.79, s * 0.52], radius=8, fill=WHITE)
        # Pedestrian figure in center
        d.ellipse([s * 0.44, s * 0.34, s * 0.52, s * 0.42], fill=WHITE)
        d.line([(s * 0.48, s * 0.42), (s * 0.48, s * 0.60)], fill=WHITE, width=12)
        d.line([(s * 0.48, s * 0.60), (s * 0.42, s * 0.72)], fill=WHITE, width=10)
        d.line([(s * 0.48, s * 0.60), (s * 0.54, s * 0.72)], fill=WHITE, width=10)

    elif kind == "DE:350":  # Zebra crossing
        d.rounded_rectangle([s * 0.06, s * 0.06, s * 0.94, s * 0.94], radius=24, fill=WHITE)
        d.rounded_rectangle([s * 0.09, s * 0.09, s * 0.91, s * 0.91], radius=18, fill=BLUE)
        d.polygon([(cx, s * 0.16), (s * 0.16, s * 0.84), (s * 0.84, s * 0.84)], fill=WHITE)
        # Zebra stripes & pedestrian
        for i in range(4):
            x0 = s * (0.28 + i * 0.12)
            d.rectangle([x0, s * 0.73, x0 + s * 0.06, s * 0.82], fill=BLACK)
        d.ellipse([s * 0.45, s * 0.34, s * 0.53, s * 0.42], fill=BLACK)
        d.line([(s * 0.49, s * 0.42), (s * 0.49, s * 0.58)], fill=BLACK, width=14)
        d.line([(s * 0.49, s * 0.58), (s * 0.41, s * 0.72)], fill=BLACK, width=12)
        d.line([(s * 0.49, s * 0.58), (s * 0.57, s * 0.72)], fill=BLACK, width=12)

    elif kind == "DE:215":  # Roundabout
        d.ellipse([s * 0.05, s * 0.05, s * 0.95, s * 0.95], fill=WHITE)
        d.ellipse([s * 0.09, s * 0.09, s * 0.91, s * 0.91], fill=BLUE)
        r = s * 0.28
        for start_deg in (20, 140, 260):
            d.arc([cx - r, cy - r, cx + r, cy + r], start=start_deg, end=start_deg + 72, fill=WHITE, width=28)
            # Counter-clockwise arrowhead at start_deg (Pillow y increases downward -> smaller angle is CCW)
            rad = math.radians(start_deg - 4)
            px = cx + r * math.cos(rad)
            py = cy + r * math.sin(rad)
            tx = math.sin(rad)
            ty = -math.cos(rad)
            nx = math.cos(rad)
            ny = math.sin(rad)
            tip = (px + tx * 28, py + ty * 28)
            left = (px - tx * 16 + nx * 24, py - ty * 16 + ny * 24)
            right = (px - tx * 16 - nx * 24, py - ty * 16 - ny * 24)
            d.polygon([tip, left, right], fill=WHITE)

    elif kind == "DE:220":  # One-way arrow
        d.rounded_rectangle([s * 0.05, s * 0.25, s * 0.95, s * 0.75], radius=18, fill=WHITE)
        d.rounded_rectangle([s * 0.08, s * 0.28, s * 0.92, s * 0.72], radius=14, fill=BLUE)
        d.rectangle([s * 0.18, s * 0.44, s * 0.68, s * 0.56], fill=WHITE)
        d.polygon([(s * 0.64, s * 0.34), (s * 0.86, cy), (s * 0.64, s * 0.66)], fill=WHITE)

    elif kind == "DE:267":  # No Entry
        d.ellipse([s * 0.05, s * 0.05, s * 0.95, s * 0.95], fill=WHITE)
        d.ellipse([s * 0.09, s * 0.09, s * 0.91, s * 0.91], fill=RED)
        d.rectangle([s * 0.18, s * 0.42, s * 0.82, s * 0.58], fill=WHITE)

    return img.resize((CELL, CELL), Image.Resampling.LANCZOS)


SIGNS = [
    ("DE:206", 1, "STOP", "Stop", "Halt. Vorfahrt gewähren.", "Движение без остановки запрещено", "Anlage 2 StVO"),
    ("DE:205", 2, "GIVE_WAY", "Give Way", "Vorfahrt gewähren", "Уступите дорогу", "Anlage 2 StVO"),
    ("DE:306", 3, "PRIORITY", "Priority Road", "Vorfahrtstraße", "Главная дорога", "Anlage 3 StVO"),
    ("DE:274-30", 4, "SPEED_30", "Speed Limit 30", "Zulässige Höchstgeschwindigkeit 30", "Ограничение скорости 30 км/ч", "Anlage 2 StVO"),
    ("DE:274-50", 4, "SPEED_50", "Speed Limit 50", "Zulässige Höchstgeschwindigkeit 50", "Ограничение скорости 50 км/ч", "Anlage 2 StVO"),
    ("DE:274-70", 4, "SPEED_70", "Speed Limit 70", "Zulässige Höchstgeschwindigkeit 70", "Ограничение скорости 70 км/ч", "Anlage 2 StVO"),
    ("DE:274.1", 5, "ZONE_30", "Zone 30", "Beginn einer Tempo 30-Zone", "Зона ограничения скорости 30", "Anlage 2 StVO"),
    ("DE:325.1", 6, "LIVING_STREET", "Living Street", "Verkehrsberuhigter Bereich", "Жилая зона (шаговая скорость)", "Anlage 3 StVO"),
    ("DE:350", 7, "ZEBRA", "Pedestrian Crossing", "Fußgängerüberweg", "Пешеходный переход", "Anlage 3 StVO"),
    ("DE:215", 8, "ROUNDABOUT", "Roundabout", "Kreisverkehr", "Круговое движение", "Anlage 2 StVO"),
    ("DE:220", 9, "ONEWAY", "One-Way Street", "Einbahnstraße", "Одностороннее движение", "Anlage 2 StVO"),
    ("DE:267", 10, "NO_ENTRY", "No Entry", "Verbot der Einfahrt", "Въезд запрещён", "Anlage 2 StVO"),
]


def main() -> None:
    out_dir = Path(__file__).resolve().parents[2] / "assets" / "signs" / "DE"
    out_dir.mkdir(parents=True, exist_ok=True)

    atlas = Image.new("RGBA", (COLS * CELL, ROWS * CELL), (0, 0, 0, 0))
    catalog = {
        "country_iso": "DE",
        "law_code": "StVO",
        "atlas": "assets/signs/DE/atlas.png",
        "cols": COLS,
        "rows": ROWS,
        "signs": [],
    }

    for idx, (code, kind_id, key, en, de, ru, law) in enumerate(SIGNS):
        col = idx % COLS
        row = idx // COLS
        tile = render_cell(code)
        atlas.paste(tile, (col * CELL, row * CELL))
        catalog["signs"].append({
            "code": code,
            "kind_id": kind_id,
            "key": key,
            "slot": idx,
            "col": col,
            "row": row,
            "law_ref": law,
            "name": {"en": en, "de": de, "ru": ru},
        })

    atlas_path = out_dir / "atlas.png"
    atlas.save(atlas_path, optimize=True)
    (out_dir / "signs.json").write_text(json.dumps(catalog, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {atlas_path} ({atlas_path.stat().st_size // 1024} KiB) & signs.json")


if __name__ == "__main__":
    main()
