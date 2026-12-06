#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Generate lightweight, tileable FOSS German architectural textures (facade + roof tiles)."""

from __future__ import annotations

import math
from pathlib import Path
from PIL import Image, ImageDraw


def gen_facade_texture(out_path: Path) -> None:
    """256x256 seamless 1-story German plaster facade with two crisp recessed windows.

    Base plaster is near-white so per-building vertex colors tint each house naturally
    (cream, warm ochre, pale grey, terracotta, sage) while windows stay crisp dark glass.
    """
    w, h = 256, 256
    img = Image.new("RGBA", (w, h), (236, 234, 230, 255))
    px = img.load()

    # Subtle plaster grain (deterministic hash, seamless)
    for y in range(h):
        for x in range(w):
            n = math.sin(x * 0.37 + y * 0.23) * math.cos(x * 0.19 - y * 0.41)
            g = int(n * 4.5)
            # Gentle horizontal floor slab band near top/bottom of each story
            band = -8 if (y < 10 or y > h - 8) else 0
            r = max(0, min(255, 238 + g + band))
            gr = max(0, min(255, 236 + g + band))
            b = max(0, min(255, 232 + g + band))
            px[x, y] = (r, gr, b, 255)

    d = ImageDraw.Draw(img)

    # Subtle architectural stringcourse line between stories
    d.rectangle([0, 0, w - 1, 7], fill=(214, 212, 208, 255))
    d.line([(0, 8), (w - 1, 8)], fill=(192, 190, 186, 255), width=2)

    # Two European casement windows per 4m x 3m bay
    for cx in (64, 192):
        wx0, wy0, wx1, wy1 = cx - 34, 48, cx + 34, 178
        # Outer recessed shadow reveal
        d.rectangle([wx0 - 4, wy0 - 4, wx1 + 4, wy1 + 4], fill=(168, 170, 174, 255))
        # Crisp white German PVC/wood frame
        d.rectangle([wx0, wy0, wx1, wy1], fill=(246, 247, 249, 255))
        # Dark reflective interior glass panes (left & right casement)
        gx0, gy0, gx1, gy1 = wx0 + 6, wy0 + 6, wx1 - 6, wy1 - 6
        d.rectangle([gx0, gy0, gx1, gy1], fill=(54, 72, 92, 255))
        # Subtle sky reflection diagonal highlight across glass
        d.polygon(
            [(gx0, gy0), (gx0 + 26, gy0), (gx0, gy0 + 48)],
            fill=(88, 114, 138, 255),
        )
        d.polygon(
            [(gx0 + 18, gy1), (gx1, gy0 + 36), (gx1, gy0 + 62), (gx0 + 34, gy1)],
            fill=(74, 96, 118, 255),
        )
        # Warm interior lower shadow gradient
        d.rectangle([gx0, gy1 - 22, gx1, gy1], fill=(40, 52, 66, 255))
        # Center vertical mullion & upper transom bar
        d.rectangle([cx - 2, gy0, cx + 2, gy1], fill=(238, 240, 242, 255))
        d.rectangle([gx0, gy0 + 34, gx1, gy0 + 38], fill=(238, 240, 242, 255))
        # Protruding stone/aluminum windowsill (Fensterbank)
        d.rectangle([wx0 - 7, wy1 + 2, wx1 + 7, wy1 + 11], fill=(208, 210, 214, 255))
        d.line([(wx0 - 7, wy1 + 12), (wx1 + 7, wy1 + 12)], fill=(140, 144, 150, 255), width=2)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    img.save(out_path, format="PNG", optimize=True)
    print(f"[asset-gen] Wrote {out_path} ({out_path.stat().st_size // 1024} KiB)")


def gen_roof_tiles_texture(out_path: Path) -> None:
    """256x256 seamless German terracotta/slate interlocking roof tile pattern (neutral-tinted)."""
    w, h = 256, 256
    img = Image.new("RGBA", (w, h), (225, 222, 218, 255))
    px = img.load()

    rows = 8
    cols = 12
    row_h = h / rows
    col_w = w / cols

    for y in range(h):
        ry = (y % row_h) / row_h
        row_idx = int(y // row_h)
        # Shadow cast under overlapping bottom lip of each tile row
        row_shade = 0.72 + 0.28 * math.sin(ry * math.pi * 0.85)
        if ry < 0.14:
            row_shade *= 0.74
        for x in range(w):
            # Interlocking corrugated ridge profile across each column
            cx = ((x + (row_idx % 2) * (col_w * 0.5)) % col_w) / col_w
            ridge = 0.88 + 0.12 * math.cos(cx * 2.0 * math.pi)
            grain = 0.98 + 0.02 * math.sin(x * 0.61 + y * 0.43)
            val = max(0.45, min(1.0, row_shade * ridge * grain))
            c = int(val * 244)
            px[x, y] = (c, int(c * 0.98), int(c * 0.96), 255)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    img.save(out_path, format="PNG", optimize=True)
    print(f"[asset-gen] Wrote {out_path} ({out_path.stat().st_size // 1024} KiB)")


def main() -> None:
    tex_dir = Path(__file__).resolve().parents[2] / "assets" / "textures"
    gen_facade_texture(tex_dir / "facade_de.png")
    gen_roof_tiles_texture(tex_dir / "roof_tiles_de.png")


if __name__ == "__main__":
    main()
