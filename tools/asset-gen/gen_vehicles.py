#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Generate 3 high-detail, debadged German-class Category B vehicle packages (.glb + vehicle.json).

Models (100% original procedural FOSS geometry under AGPL-3.0-only, zero trademark emblems):
1. compact_hatch — Wolfsburg Compact (Golf-Class): agile 5-door German hatchback with horizontal
   LED grille bar, thick forward-canted C-pillar, roof spoiler & 5-twin-spoke alloys.
2. city_sedan    — Munich Sport Sedan (3-Class): classic RWD-proportioned 3-box German sport sedan
   with twin kidney grilles, Hofmeister kink, sculpted trunk lip, L-shaped LED tails & Y-spoke alloys.
3. family_suv    — Stuttgart Luxury Crossover (GLC-Class): elevated German crossover SUV with
   wide twin-louvre chrome grille, flared arch cladding, roof rails, aluminum skid plates & 5-star alloys.

Each .glb includes:
- Smooth-shaded multi-station lofted bodywork with real wheel-arch cutouts & dark wheel wells
- Semi-transparent tinted curved glazing (alphaMode=BLEND) revealing sculpted cabin seats, dash & wheel
- Animated named wheel nodes (wheel_fl/fr/rl/rr) centered strictly on (0,0,0) for wobble-free spin/steer
- Named exterior light nodes (headlight_l/r, taillight_l/r, blinker_fl/fr/rl/rr)
- Animated steering_wheel node & cockpit_interior node for 1st-person cockpit camera
- Large, razor-sharp, high-contrast "maureranton.com" EU-style rear plate
"""

from __future__ import annotations

import io
import json
import math
import struct
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

FONT_BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"


def make_bumper_plate_png(text: str = "maureranton.com") -> bytes:
    """High-contrast 1024x256 Euro rear license plate texture for crisp chase-cam legibility."""
    w, h = 1024, 256
    img = Image.new("RGBA", (w, h), (18, 22, 29, 255))
    d = ImageDraw.Draw(img)

    # Outer glossy black plate holder + crisp white reflective plate surface
    d.rounded_rectangle([8, 8, w - 8, h - 8], radius=24, fill=(252, 253, 255, 255), outline=(22, 26, 34, 255), width=12)
    # German EU blue stripe on the left
    d.rounded_rectangle([20, 20, 92, h - 20], radius=12, fill=(18, 72, 174, 255))
    d.rectangle([62, 20, 92, h - 20], fill=(18, 72, 174, 255))

    # Subtle EU star ring above "D"
    scx, scy, sr = 56, 74, 20
    for i in range(12):
        ang = (2.0 * math.pi * i) / 12.0
        sx = scx + sr * math.cos(ang)
        sy = scy + sr * math.sin(ang)
        d.ellipse([sx - 3, sy - 3, sx + 3, sy + 3], fill=(250, 212, 36, 255))

    try:
        font_d = ImageFont.truetype(FONT_BOLD, 50)
        font_main = ImageFont.truetype(FONT_BOLD, 84)
    except OSError:
        font_d = ImageFont.load_default()
        font_main = ImageFont.load_default()

    db = d.textbbox((0, 0), "D", font=font_d)
    d.text(
        (56 - (db[2] - db[0]) / 2 - db[0], 174 - (db[3] - db[1]) / 2 - db[1]),
        "D",
        font=font_d,
        fill=(255, 255, 255, 255),
    )

    tb = d.textbbox((0, 0), text, font=font_main)
    tw = tb[2] - tb[0]
    th = tb[3] - tb[1]
    cx = 98 + (w - 118) / 2
    cy = h / 2
    d.text(
        (cx - tw / 2 - tb[0], cy - th / 2 - tb[1]),
        text,
        font=font_main,
        fill=(12, 16, 24, 255),
    )

    buf = io.BytesIO()
    img.save(buf, format="PNG", optimize=True)
    return buf.getvalue()


def v_sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def v_add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def v_cross(a, b):
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def v_dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def v_norm(a):
    ln = math.sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2])
    if ln < 1e-9:
        return (0.0, 1.0, 0.0)
    return (a[0] / ln, a[1] / ln, a[2] / ln)


class MeshBuilder:
    def __init__(self):
        self.positions: list[tuple[float, float, float]] = []
        self.normals: list[tuple[float, float, float]] = []
        self.uvs: list[tuple[float, float]] = []
        self.indices: list[int] = []

    def add_tri(self, p0, p1, p2, n0=None, n1=None, n2=None, uv0=(0, 0), uv1=(1, 0), uv2=(1, 1)):
        fn = v_norm(v_cross(v_sub(p1, p0), v_sub(p2, p0)))
        base = len(self.positions)
        for p, n, uv in ((p0, n0 or fn, uv0), (p1, n1 or fn, uv1), (p2, n2 or fn, uv2)):
            self.positions.append(p)
            self.normals.append(n)
            self.uvs.append(uv)
        self.indices.extend([base, base + 1, base + 2])

    def add_quad(self, p0, p1, p2, p3, uv0=(0, 0), uv1=(1, 0), uv2=(1, 1), uv3=(0, 1), n0=None, n1=None, n2=None, n3=None):
        e1 = v_sub(p1, p0)
        e2 = v_sub(p2, p0)
        c = v_cross(e1, e2)
        if v_dot(c, c) < 1e-12:
            c = v_cross(v_sub(p2, p0), v_sub(p3, p0))
        fn = v_norm(c)
        base = len(self.positions)
        for p, n, uv in ((p0, n0 or fn, uv0), (p1, n1 or fn, uv1), (p2, n2 or fn, uv2), (p3, n3 or fn, uv3)):
            self.positions.append(p)
            self.normals.append(n)
            self.uvs.append(uv)
        self.indices.extend([base, base + 1, base + 2, base, base + 2, base + 3])

    def add_quad_2sided(self, p0, p1, p2, p3, uv0=(0, 0), uv1=(1, 0), uv2=(1, 1), uv3=(0, 1)):
        self.add_quad(p0, p1, p2, p3, uv0, uv1, uv2, uv3)
        self.add_quad(p3, p2, p1, p0, uv3, uv2, uv1, uv0)

    def add_box(self, x0: float, y0: float, z0: float, x1: float, y1: float, z1: float):
        if x1 < x0:
            x0, x1 = x1, x0
        if y1 < y0:
            y0, y1 = y1, y0
        if z1 < z0:
            z0, z1 = z1, z0
        self.add_quad((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1))  # +Z
        self.add_quad((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0))  # -Z
        self.add_quad((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1))  # +X
        self.add_quad((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0))  # -X
        self.add_quad((x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0))  # +Y
        self.add_quad((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1))  # -Y

    def add_beveled_prism(
        self,
        bx0: float, bx1: float, bz0: float, bz1: float, y0: float,
        tx0: float, tx1: float, tz0: float, tz1: float, y1: float,
        cap_bottom: bool = True,
    ):
        b00, b10, b11, b01 = (bx0, y0, bz1), (bx1, y0, bz1), (bx1, y0, bz0), (bx0, y0, bz0)
        t00, t10, t11, t01 = (tx0, y1, tz1), (tx1, y1, tz1), (tx1, y1, tz0), (tx0, y1, tz0)
        self.add_quad(b00, b10, t10, t00)  # +Z
        self.add_quad(b11, b01, t01, t11)  # -Z
        self.add_quad(b10, b11, t11, t10)  # +X
        self.add_quad(b01, b00, t00, t01)  # -X
        self.add_quad(t00, t10, t11, t01)  # +Y
        if cap_bottom:
            self.add_quad(b01, b11, b10, b00)  # -Y

    def add_grid(
        self,
        grid: list[list[tuple[float, float, float]]],
        flip: bool = False,
        smooth: bool = True,
        closed_u: bool = False,
        closed_v: bool = False,
        double_sided: bool = False,
    ):
        """Emit a smooth-shaded surface from a 2D array grid[row][col].

        Outward CCW normal corresponds to (d/d_col) x (d/d_row) when flip=False.
        """
        rows = len(grid)
        cols = len(grid[0])
        if rows < 2 or cols < 2:
            return

        r_quads = rows if closed_v else rows - 1
        c_quads = cols if closed_u else cols - 1

        if not smooth:
            for r in range(r_quads):
                r1 = (r + 1) % rows
                for c in range(c_quads):
                    c1 = (c + 1) % cols
                    p00, p01, p11, p10 = grid[r][c], grid[r][c1], grid[r1][c1], grid[r1][c]
                    if flip:
                        self.add_quad(p00, p10, p11, p01)
                        if double_sided:
                            self.add_quad(p00, p01, p11, p10)
                    else:
                        self.add_quad(p00, p01, p11, p10)
                        if double_sided:
                            self.add_quad(p00, p10, p11, p01)
            return

        # Accumulate area-weighted smooth vertex normals
        acc = [[(0.0, 0.0, 0.0) for _ in range(cols)] for _ in range(rows)]
        for r in range(r_quads):
            r1 = (r + 1) % rows
            for c in range(c_quads):
                c1 = (c + 1) % cols
                p00, p01, p11, p10 = grid[r][c], grid[r][c1], grid[r1][c1], grid[r1][c]
                if flip:
                    n_a = v_cross(v_sub(p10, p00), v_sub(p11, p00))
                    n_b = v_cross(v_sub(p11, p00), v_sub(p01, p00))
                else:
                    n_a = v_cross(v_sub(p01, p00), v_sub(p11, p00))
                    n_b = v_cross(v_sub(p11, p00), v_sub(p10, p00))
                fn = v_add(n_a, n_b)
                acc[r][c] = v_add(acc[r][c], fn)
                acc[r][c1] = v_add(acc[r][c1], fn)
                acc[r1][c1] = v_add(acc[r1][c1], fn)
                acc[r1][c] = v_add(acc[r1][c], fn)

        norms = [[v_norm(acc[r][c]) for c in range(cols)] for r in range(rows)]

        def emit_pass(inv: bool):
            base = len(self.positions)
            for r in range(rows):
                v = r / max(1, rows - 1)
                for c in range(cols):
                    u = c / max(1, cols - 1)
                    self.positions.append(grid[r][c])
                    n = norms[r][c]
                    self.normals.append((-n[0], -n[1], -n[2]) if inv else n)
                    self.uvs.append((u, v))
            for r in range(r_quads):
                r1 = (r + 1) % rows
                for c in range(c_quads):
                    c1 = (c + 1) % cols
                    i00 = base + r * cols + c
                    i01 = base + r * cols + c1
                    i11 = base + r1 * cols + c1
                    i10 = base + r1 * cols + c
                    use_flip = flip ^ inv
                    if use_flip:
                        self.indices.extend([i00, i10, i11, i00, i11, i01])
                    else:
                        self.indices.extend([i00, i01, i11, i00, i11, i10])

        emit_pass(False)
        if double_sided:
            emit_pass(True)

    def add_cylinder_z(self, cx: float, cy: float, z0: float, z1: float, radius: float, segs: int = 16, cap0=True, cap1=True):
        """Smooth cylinder aligned along Z (e.g. exhaust pipes, projector lenses)."""
        if z1 < z0:
            z0, z1 = z1, z0
        ring0, ring1 = [], []
        for i in range(segs):
            a = (2.0 * math.pi * i) / segs
            x = cx + radius * math.cos(a)
            y = cy + radius * math.sin(a)
            ring0.append((x, y, z0))
            ring1.append((x, y, z1))
        self.add_grid([ring0, ring1], flip=False, smooth=True, closed_u=True)
        if cap1:
            for i in range(segs):
                self.add_tri((cx, cy, z1), ring1[i], ring1[(i + 1) % segs])
        if cap0:
            for i in range(segs):
                self.add_tri((cx, cy, z0), ring0[(i + 1) % segs], ring0[i])

    def add_lathe_x(self, profile: list[tuple[float, float]], segs: int = 24, flip: bool = False):
        """Revolve (x, radius) profile around X axis at origin — ideal for profiled tires & alloy rims."""
        grid = []
        for px, pr in profile:
            ring = []
            for i in range(segs):
                a = (2.0 * math.pi * i) / segs
                ring.append((px, pr * math.cos(a), pr * math.sin(a)))
            grid.append(ring)
        self.add_grid(grid, flip=flip, smooth=True, closed_u=True)

    def add_spoke_x(self, x_in: float, x_out: float, r_in: float, r_out: float, angle: float, w_in: float, w_out: float):
        """3D radial alloy wheel spoke centered around X axis at given angle."""
        ca, sa = math.cos(angle), math.sin(angle)
        ty, tz = -sa, ca  # tangent in YZ plane

        def pt(x, r, off):
            return (x, r * ca + off * ty, r * sa + off * tz)

        # Ensure x0 < x1 for clean outward normals
        x0, x1 = (x_in, x_out) if x_in < x_out else (x_out, x_in)
        p_il0, p_ir0 = pt(x0, r_in, -w_in), pt(x0, r_in, w_in)
        p_ol0, p_or0 = pt(x0, r_out, -w_out), pt(x0, r_out, w_out)
        p_il1, p_ir1 = pt(x1, r_in, -w_in), pt(x1, r_in, w_in)
        p_ol1, p_or1 = pt(x1, r_out, -w_out), pt(x1, r_out, w_out)

        # +X face, -X face, two tangent side walls, outer end
        self.add_quad(p_il1, p_ir1, p_or1, p_ol1)
        self.add_quad(p_ir0, p_il0, p_ol0, p_or0)
        self.add_quad(p_ir0, p_or0, p_or1, p_ir1)
        self.add_quad(p_ol0, p_il0, p_il1, p_ol1)
        self.add_quad(p_or0, p_ol0, p_ol1, p_or1)


def build_glb(materials: list[dict], nodes_spec: list[dict], png_images: list[bytes]) -> bytes:
    """Pack geometry + embedded PNG textures into a valid glTF 2.0 binary (.glb)."""
    bin_blob = bytearray()
    buffer_views = []
    accessors = []
    meshes = []
    nodes = []
    images = []
    textures = []
    samplers = [{"magFilter": 9729, "minFilter": 9987, "wrapS": 33071, "wrapT": 33071}]

    def pad4():
        while len(bin_blob) % 4 != 0:
            bin_blob.append(0)

    def add_view(data: bytes, target: int | None = None) -> int:
        pad4()
        off = len(bin_blob)
        bin_blob.extend(data)
        bv = {"buffer": 0, "byteOffset": off, "byteLength": len(data)}
        if target is not None:
            bv["target"] = target
        idx = len(buffer_views)
        buffer_views.append(bv)
        return idx

    for png in png_images:
        bv_idx = add_view(png, None)
        img_idx = len(images)
        images.append({"bufferView": bv_idx, "mimeType": "image/png"})
        textures.append({"sampler": 0, "source": img_idx})

    for nspec in nodes_spec:
        prims = []
        for mesh_builder, mat_idx in nspec["primitives"]:
            mb: MeshBuilder = mesh_builder
            if not mb.positions or not mb.indices:
                continue
            pos_bytes = b"".join(struct.pack("<3f", *p) for p in mb.positions)
            norm_bytes = b"".join(struct.pack("<3f", *n) for n in mb.normals)
            uv_bytes = b"".join(struct.pack("<2f", *u) for u in mb.uvs)
            use_u32 = len(mb.positions) > 65535
            idx_fmt = "<I" if use_u32 else "<H"
            idx_comp = 5125 if use_u32 else 5123
            idx_bytes = b"".join(struct.pack(idx_fmt, i) for i in mb.indices)

            bv_pos = add_view(pos_bytes, 34962)
            bv_norm = add_view(norm_bytes, 34962)
            bv_uv = add_view(uv_bytes, 34962)
            bv_idx = add_view(idx_bytes, 34963)

            xs = [p[0] for p in mb.positions]
            ys = [p[1] for p in mb.positions]
            zs = [p[2] for p in mb.positions]

            acc_pos = len(accessors)
            accessors.append({
                "bufferView": bv_pos,
                "componentType": 5126,
                "count": len(mb.positions),
                "type": "VEC3",
                "min": [min(xs), min(ys), min(zs)],
                "max": [max(xs), max(ys), max(zs)],
            })
            acc_norm = len(accessors)
            accessors.append({
                "bufferView": bv_norm,
                "componentType": 5126,
                "count": len(mb.normals),
                "type": "VEC3",
            })
            acc_uv = len(accessors)
            accessors.append({
                "bufferView": bv_uv,
                "componentType": 5126,
                "count": len(mb.uvs),
                "type": "VEC2",
            })
            acc_idx = len(accessors)
            accessors.append({
                "bufferView": bv_idx,
                "componentType": idx_comp,
                "count": len(mb.indices),
                "type": "SCALAR",
            })

            prims.append({
                "attributes": {"POSITION": acc_pos, "NORMAL": acc_norm, "TEXCOORD_0": acc_uv},
                "indices": acc_idx,
                "material": mat_idx,
            })

        mesh_idx = len(meshes)
        meshes.append({"name": nspec["name"], "primitives": prims})
        node_obj = {"name": nspec["name"], "mesh": mesh_idx}
        if "translation" in nspec:
            node_obj["translation"] = nspec["translation"]
        nodes.append(node_obj)

    pad4()
    gltf = {
        "asset": {"version": "2.0", "generator": "DriveSim 2 FOSS Automotive Sculptor v0.2.2"},
        "scene": 0,
        "scenes": [{"nodes": list(range(len(nodes)))}],
        "nodes": nodes,
        "meshes": meshes,
        "materials": materials,
        "buffers": [{"byteLength": len(bin_blob)}],
        "bufferViews": buffer_views,
        "accessors": accessors,
    }
    if images:
        gltf["images"] = images
        gltf["textures"] = textures
        gltf["samplers"] = samplers

    json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
    while len(json_bytes) % 4 != 0:
        json_bytes += b" "

    total_len = 12 + 8 + len(json_bytes) + 8 + len(bin_blob)
    header = struct.pack("<3I", 0x46546C67, 2, total_len)
    chunk_json = struct.pack("<2I", len(json_bytes), 0x4E4F534A) + json_bytes
    chunk_bin = struct.pack("<2I", len(bin_blob), 0x004E4942) + bytes(bin_blob)
    return header + chunk_json + chunk_bin


# 3 Iconic Debadged German Category B Vehicles
VEHICLES = [
    {
        "id": "compact_hatch",
        "style": "golf",
        "license_category": "B",
        "name": {
            "en": "Wolfsburg Compact (Golf-Class)",
            "de": "Wolfsburg Kompakt (Golf-Klasse)",
            "ru": "Вольфсбург Компакт (класс Golf)",
            "es": "Wolfsburg Compacto (clase Golf)",
            "fr": "Wolfsburg Compacte (classe Golf)",
        },
        "desc": {
            "en": "Agile 5-door German driving-school hatchback with crisp LED light-bar styling.",
            "de": "Wendiger 5-Türer der Kompaktklasse — ideal für Stadtverkehr und Einparken.",
            "ru": "Манёвренный немецкий 5-дверный хэтчбек автошколы в стиле Golf — идеален для города.",
            "es": "Compacto alemán ágil de 5 puertas con estilo LED moderno, ideal para ciudad.",
            "fr": "Compacte allemande agile 5 portes à signature LED, idéale en ville et au créneau.",
        },
        "body_rgb": [0.09, 0.29, 0.62],  # Atlantic Blue Metallic
        "paint_metallic": 0.68,
        "paint_roughness": 0.22,
        "caliper_rgb": [0.80, 0.10, 0.10],  # Sport red calipers
        "length": 4.28,
        "width": 1.79,
        "height": 1.46,
        "wheelbase": 2.63,
        "wheel_r": 0.32,
        "tire_hw": 0.108,
        "ground_y": 0.16,
        "belt_y": 0.90,
        "hood_nose_y": 0.66,
        "cabin_front_z": -0.78,
        "roof_front_z": -0.18,
        "roof_rear_z": 1.48,
        "cabin_rear_z": 1.98,
        "rear_deck_y": 0.96,
        "mass_kg": 1340,
        "power_kw": 110,
        "max_speed_kmh": 216,
        "accel_mps2": 4.5,
        "brake_mps2": 9.2,
        "drag_coeff": 0.275,
        "driven_front": True,
        "driven_rear": False,
    },
    {
        "id": "city_sedan",
        "style": "bmw3",
        "license_category": "B",
        "name": {
            "en": "Munich Sport Sedan (3-Class)",
            "de": "München Sport-Limousine (3er-Klasse)",
            "ru": "Мюнхен Спорт-Седан (класс 3-Series)",
            "es": "Múnich Berlina Sport (clase 3)",
            "fr": "Munich Berline Sport (classe 3)",
        },
        "desc": {
            "en": "Dynamic German 3-box sport sedan with long sculpted hood, twin kidney grilles & Autobahn poise.",
            "de": "Dynamische Mittelklasse-Sportlimousine mit langer Haube, Doppelniere und Autobahn-Stabilität.",
            "ru": "Динамичный немецкий спорт-седан в стиле BMW 3 с длинным капотом, двойными ноздрями и чётким ходом.",
            "es": "Berlina deportiva alemana con capó esculpido, parrilla doble y gran estabilidad en autopista.",
            "fr": "Berline sportive allemande au long capot sculpté, double calandre et tenue d'Autobahn.",
        },
        "body_rgb": [0.76, 0.80, 0.85],  # Mineral Silver Metallic
        "paint_metallic": 0.74,
        "paint_roughness": 0.20,
        "caliper_rgb": [0.10, 0.32, 0.78],  # Sport blue calipers
        "length": 4.71,
        "width": 1.83,
        "height": 1.44,
        "wheelbase": 2.85,
        "wheel_r": 0.335,
        "tire_hw": 0.116,
        "ground_y": 0.15,
        "belt_y": 0.88,
        "hood_nose_y": 0.62,
        "cabin_front_z": -0.64,
        "roof_front_z": 0.04,
        "roof_rear_z": 1.12,
        "cabin_rear_z": 1.72,
        "rear_deck_y": 0.93,
        "mass_kg": 1545,
        "power_kw": 135,
        "max_speed_kmh": 235,
        "accel_mps2": 5.1,
        "brake_mps2": 9.6,
        "drag_coeff": 0.23,
        "driven_front": False,
        "driven_rear": True,
    },
    {
        "id": "family_suv",
        "style": "merc_glc",
        "license_category": "B",
        "name": {
            "en": "Stuttgart Luxury Crossover (GLC-Class)",
            "de": "Stuttgart Premium-SUV (GLC-Klasse)",
            "ru": "Штутгарт Премиум-Кроссовер (класс GLC)",
            "es": "Stuttgart SUV Premium (clase GLC)",
            "fr": "Stuttgart SUV Premium (classe GLC)",
        },
        "desc": {
            "en": "Elevated German luxury crossover SUV with chrome twin-louvre grille, roof rails & commanding view.",
            "de": "Gehobenes deutsches Premium-SUV mit Chrom-Kühlergrill, Dachreling und souveräner Übersicht.",
            "ru": "Премиальный немецкий кроссовер в стиле Mercedes GLC с хромированной решёткой, рейлингами и высокой посадкой.",
            "es": "SUV alemán premium con parrilla cromada, barras de techo y gran visibilidad.",
            "fr": "SUV allemand premium à calandre chromée, barres de toit et position dominante.",
        },
        "body_rgb": [0.58, 0.10, 0.15],  # Hyacinth Red Metallic
        "paint_metallic": 0.72,
        "paint_roughness": 0.20,
        "caliper_rgb": [0.68, 0.70, 0.74],  # Brushed silver calipers
        "length": 4.66,
        "width": 1.89,
        "height": 1.64,
        "wheelbase": 2.87,
        "wheel_r": 0.365,
        "tire_hw": 0.124,
        "ground_y": 0.21,
        "belt_y": 1.04,
        "hood_nose_y": 0.79,
        "cabin_front_z": -0.70,
        "roof_front_z": -0.08,
        "roof_rear_z": 1.56,
        "cabin_rear_z": 2.12,
        "rear_deck_y": 1.08,
        "mass_kg": 1790,
        "power_kw": 150,
        "max_speed_kmh": 221,
        "accel_mps2": 4.8,
        "brake_mps2": 9.0,
        "drag_coeff": 0.29,
        "driven_front": True,
        "driven_rear": True,
    },
]


def lerp(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


def smoothstep(e0: float, e1: float, x: float) -> float:
    if abs(e1 - e0) < 1e-6:
        return 1.0 if x >= e1 else 0.0
    t = max(0.0, min(1.0, (x - e0) / (e1 - e0)))
    return t * t * (3.0 - 2.0 * t)


def build_wheel_meshes(wr: float, tire_hw: float, outer_sign: float, style: str):
    """Build profiled rubber tire + dark barrel + steel brake rotor + caliper + 3D multi-spoke alloy rim.

    Centered strictly at (0, 0, 0). `outer_sign` is -1 for left wheels (-X) and +1 for right wheels (+X).
    """
    tire_mb = MeshBuilder()
    barrel_mb = MeshBuilder()
    rim_mb = MeshBuilder()
    caliper_mb = MeshBuilder()

    rin = wr * 0.65
    rmid = wr * 0.94

    # Rounded-shoulder tire cross-section profile (x, r) from inner bead -> tread -> outer bead
    s = outer_sign
    # Order profile so outward normal points radially outward on tread & axially outward on sidewalls
    prof = [
        (-s * tire_hw * 0.88, rin),
        (-s * tire_hw * 1.00, wr * 0.80),
        (-s * tire_hw * 0.96, rmid),
        (-s * tire_hw * 0.74, wr),
        (0.0, wr * 1.004),
        (s * tire_hw * 0.74, wr),
        (s * tire_hw * 0.96, rmid),
        (s * tire_hw * 1.00, wr * 0.80),
        (s * tire_hw * 0.88, rin),
    ]
    tire_mb.add_lathe_x(prof, segs=24, flip=(s < 0))

    # Recessed dark inner wheel barrel & outer lip ring
    barrel_prof = [
        (-s * tire_hw * 0.86, rin * 0.98),
        (s * tire_hw * 0.72, rin * 0.98),
        (s * tire_hw * 0.84, rin * 0.86),
        (-s * tire_hw * 0.60, rin * 0.86),
    ]
    barrel_mb.add_lathe_x(barrel_prof, segs=20, flip=(s > 0))

    # Bright machined outer rim lip + center hub cap
    lip_prof = [
        (s * tire_hw * 0.88, rin * 1.01),
        (s * tire_hw * 0.96, rin * 0.99),
        (s * tire_hw * 0.95, rin * 0.87),
        (s * tire_hw * 0.78, rin * 0.85),
    ]
    rim_mb.add_lathe_x(lip_prof, segs=24, flip=(s < 0))

    # Center hub cap cylinder
    hub_r = rin * 0.25
    hub_prof = [
        (s * tire_hw * 0.25, hub_r * 1.05),
        (s * tire_hw * 0.84, hub_r),
        (s * tire_hw * 0.92, hub_r * 0.72),
        (s * tire_hw * 0.93, 0.002),
    ]
    rim_mb.add_lathe_x(hub_prof, segs=16, flip=(s < 0))

    # Brushed steel ventilated brake rotor disc tucked behind the spokes
    rotor_r = rin * 0.76
    rotor_x = s * tire_hw * 0.20
    rotor_prof = [
        (rotor_x - s * 0.015, rotor_r * 0.35),
        (rotor_x - s * 0.015, rotor_r),
        (rotor_x + s * 0.015, rotor_r),
        (rotor_x + s * 0.015, rotor_r * 0.35),
    ]
    rim_mb.add_lathe_x(rotor_prof, segs=18, flip=(s < 0))

    # Brake caliper block peeking through upper-rear quadrant
    cal_x0 = rotor_x - s * 0.032
    cal_x1 = rotor_x + s * 0.045
    caliper_mb.add_box(cal_x0, rotor_r * 0.38, rotor_r * 0.45, cal_x1, rotor_r * 0.96, rotor_r * 0.98)

    # Brand-signature 3D alloy spokes
    x_sp_in = s * tire_hw * 0.46
    x_sp_out = s * tire_hw * 0.86
    if style == "golf":
        # 5 twin-spokes (GTI/R-Line dynamic dual-spoke pattern)
        for i in range(5):
            base_a = (2.0 * math.pi * i) / 5.0
            for da in (-0.16, 0.16):
                rim_mb.add_spoke_x(x_sp_in, x_sp_out, hub_r * 0.82, rin * 0.92, base_a + da, 0.014, 0.011)
    elif style == "bmw3":
        # 5 Y-split M-Sport bi-color spokes (10 slim tapered spokes)
        for i in range(5):
            base_a = (2.0 * math.pi * i) / 5.0
            rim_mb.add_spoke_x(x_sp_in, x_sp_out, hub_r * 0.85, rin * 0.54, base_a, 0.020, 0.018)
            for da in (-0.20, 0.20):
                rim_mb.add_spoke_x(x_sp_in + s * 0.008, x_sp_out, rin * 0.46, rin * 0.92, base_a + da, 0.011, 0.009)
    else:
        # Mercedes AMG-style bold 5-star sculpted spokes with center ridge
        for i in range(5):
            base_a = (2.0 * math.pi * i) / 5.0
            rim_mb.add_spoke_x(x_sp_in, x_sp_out, hub_r * 0.80, rin * 0.92, base_a, 0.026, 0.020)

    return tire_mb, barrel_mb, rim_mb, caliper_mb


def eval_body_plan_hw(z: float, hl: float, hw: float, style: str) -> float:
    """Smooth aerodynamic half-width w(z) with rounded nose, slight door waist & muscular rear haunches."""
    u = (z + hl) / (2.0 * hl)  # 0 at front nose, 1 at rear bumper
    if u < 0.11:
        t = u / 0.11
        scale = 0.84 + 0.16 * (math.sin(t * math.pi * 0.5) ** 0.65)
    elif u > 0.89:
        t = (1.0 - u) / 0.11
        rear_min = 0.86 if style != "bmw3" else 0.84
        scale = rear_min + (1.0 - rear_min) * (math.sin(t * math.pi * 0.5) ** 0.68)
    else:
        flare_f = 0.020 * math.exp(-((u - 0.20) / 0.10) ** 2)
        flare_r = 0.028 * math.exp(-((u - 0.78) / 0.11) ** 2)
        scale = 0.985 + flare_f + flare_r
    return hw * scale


def eval_body_top_y(z: float, spec: dict) -> float:
    """Smooth upper body/hood/beltline/trunk height profile along Z."""
    hl = spec["length"] * 0.5
    belt_y = spec["belt_y"]
    nose_y = spec["hood_nose_y"]
    cf = spec["cabin_front_z"]
    cr = spec["cabin_rear_z"]
    deck_y = spec["rear_deck_y"]
    style = spec["style"]

    if z <= cf:
        t = max(0.0, min(1.0, (z + hl) / max(0.1, cf + hl)))
        if t < 0.09:
            y = lerp(nose_y - 0.045, nose_y, smoothstep(0.0, 0.09, t))
        else:
            ht = (t - 0.09) / 0.91
            curve = ht ** 0.72 if style == "bmw3" else ht ** 0.78
            y = lerp(nose_y, belt_y + 0.02, curve)
        return y
    elif z <= cr:
        t = (z - cf) / max(0.1, cr - cf)
        return lerp(belt_y + 0.02, deck_y, t)
    else:
        t = max(0.0, min(1.0, (z - cr) / max(0.1, hl - cr)))
        if style == "bmw3":
            if t < 0.84:
                return lerp(deck_y, deck_y + 0.014, t / 0.84)
            return lerp(deck_y + 0.014, deck_y - 0.035, (t - 0.84) / 0.16)
        else:
            return lerp(deck_y, deck_y - 0.04, t ** 1.3)


def eval_wheel_arch_lift(z: float, wz_front: float, wz_rear: float, wr: float, gy: float) -> float:
    """Compute smooth circular sill cutout lift over front & rear wheel arches."""
    arch_r = wr + 0.058
    lift = 0.0
    for wz in (wz_front, wz_rear):
        dz = abs(z - wz)
        if dz < arch_r:
            arch_top = wr + math.sqrt(max(0.0, arch_r * arch_r - dz * dz))
            lift = max(lift, max(0.0, arch_top - gy))
    return lift


def add_sculpted_body(body_mb: MeshBuilder, trim_mb: MeshBuilder, chrome_mb: MeshBuilder, spec: dict):
    """Build smooth multi-station lofted lower+upper German car fuselage with round wheel-arch cutouts."""
    hl = spec["length"] * 0.5
    hw = spec["width"] * 0.5
    gy = spec["ground_y"]
    wr = spec["wheel_r"]
    wz_front = -spec["wheelbase"] * 0.5
    wz_rear = spec["wheelbase"] * 0.5
    style = spec["style"]
    arch_r = wr + 0.058

    raw_zs = [
        -hl,
        -hl + 0.04,
        -hl + 0.12,
        -hl + 0.26,
        wz_front - arch_r - 0.04,
        wz_front - arch_r * 0.96,
        wz_front - arch_r * 0.78,
        wz_front - arch_r * 0.44,
        wz_front,
        wz_front + arch_r * 0.44,
        wz_front + arch_r * 0.78,
        wz_front + arch_r * 0.96,
        wz_front + arch_r + 0.04,
        spec["cabin_front_z"],
        lerp(spec["cabin_front_z"], spec["cabin_rear_z"], 0.34),
        lerp(spec["cabin_front_z"], spec["cabin_rear_z"], 0.66),
        wz_rear - arch_r - 0.04,
        wz_rear - arch_r * 0.96,
        wz_rear - arch_r * 0.78,
        wz_rear - arch_r * 0.44,
        wz_rear,
        wz_rear + arch_r * 0.44,
        wz_rear + arch_r * 0.78,
        wz_rear + arch_r * 0.96,
        wz_rear + arch_r + 0.04,
        spec["cabin_rear_z"],
        hl - 0.22,
        hl - 0.08,
        hl - 0.02,
        hl,
    ]
    zs = []
    for z in sorted(max(-hl, min(hl, v)) for v in raw_zs):
        if not zs or (z - zs[-1]) > 0.012:
            zs.append(z)
    if zs[0] != -hl:
        zs[0] = -hl
    if zs[-1] != hl:
        zs[-1] = hl

    def make_side_grid(side_sign: float):
        grid = []
        for z in zs:
            w = eval_body_plan_hw(z, hl, hw, style)
            top_y = eval_body_top_y(z, spec)
            lift = eval_wheel_arch_lift(z, wz_front, wz_rear, wr, gy)
            end_up = 0.0
            if z < -hl + 0.12:
                end_up = lerp(0.035, 0.0, (z + hl) / 0.12)
            elif z > hl - 0.14:
                end_up = lerp(0.0, 0.045, (z - (hl - 0.14)) / 0.14)
            bot_y = gy + max(lift, end_up)
            h = max(0.10, top_y - bot_y)

            p0 = (side_sign * w * 0.92, bot_y, z)
            p1 = (side_sign * w * 0.990, bot_y + h * 0.24, z)
            p2 = (side_sign * w * 1.005, bot_y + h * 0.56, z)
            p3 = (side_sign * w * 0.965, bot_y + h * 0.85, z)
            p4 = (side_sign * w * 0.895, top_y, z)
            grid.append([p0, p1, p2, p3, p4])
        return grid

    body_mb.add_grid(make_side_grid(1.0), flip=False, smooth=True)
    body_mb.add_grid(make_side_grid(-1.0), flip=True, smooth=True)

    def emit_deck_strip(z_list: list[float], crown_h: float):
        if len(z_list) < 2:
            return
        deck_grid = []
        for z in z_list:
            w = eval_body_plan_hw(z, hl, hw, style) * 0.895
            y_edge = eval_body_top_y(z, spec)
            row = []
            for s_frac in (-1.0, -0.72, -0.35, 0.0, 0.35, 0.72, 1.0):
                c = crown_h * (1.0 - s_frac * s_frac)
                if z < spec["cabin_front_z"] - 0.05 and abs(abs(s_frac) - 0.35) < 0.05:
                    c += 0.012
                row.append((s_frac * w, y_edge + c, z))
            deck_grid.append(row)
        body_mb.add_grid(deck_grid, flip=True, smooth=True)

    hood_zs = [z for z in zs if z <= spec["cabin_front_z"] + 0.04]
    if hood_zs[-1] < spec["cabin_front_z"] + 0.02:
        hood_zs.append(spec["cabin_front_z"] + 0.02)
    emit_deck_strip(hood_zs, 0.044)

    trunk_zs = [z for z in zs if z >= spec["cabin_rear_z"] - 0.04]
    if trunk_zs[0] > spec["cabin_rear_z"] - 0.02:
        trunk_zs.insert(0, spec["cabin_rear_z"] - 0.02)
    emit_deck_strip(trunk_zs, 0.026 if style == "bmw3" else 0.020)

    def emit_end_cap(z_end: float, is_front: bool):
        w = eval_body_plan_hw(z_end, hl, hw, style)
        y_top = eval_body_top_y(z_end, spec)
        y_bot = gy + (0.035 if is_front else 0.045)
        bulge = -0.052 if is_front else 0.042
        cap_grid = []
        for v_frac, w_sc, b_sc in ((0.0, 0.92, 0.38), (0.24, 0.990, 0.88), (0.56, 1.005, 1.0), (0.85, 0.965, 0.74), (1.0, 0.895, 0.18)):
            y = lerp(y_bot, y_top, v_frac)
            row = []
            for s_frac in (-1.0, -0.72, -0.36, 0.0, 0.36, 0.72, 1.0):
                arch_z = z_end + bulge * b_sc * (1.0 - s_frac * s_frac)
                row.append((s_frac * w * w_sc, y, arch_z))
            cap_grid.append(row)
        body_mb.add_grid(cap_grid, flip=is_front, smooth=True)

    emit_end_cap(-hl, True)
    emit_end_cap(hl, False)

    # Solid dark underbody belly pan + recessed dark wheel-well tubs behind all 4 wheel arches
    trim_mb.add_box(-hw * 0.76, gy + 0.01, -hl + 0.14, hw * 0.76, gy + 0.10, hl - 0.14)
    for wz in (wz_front, wz_rear):
        for sgn in (-1.0, 1.0):
            ax0 = sgn * (hw * 0.54)
            ax1 = sgn * (hw * 0.95)
            well_segs = 14
            ring_in, ring_out = [], []
            for i in range(well_segs + 1):
                a = math.pi * (i / well_segs)
                lz = wz - math.cos(a) * (arch_r - 0.006)
                ly = wr + math.sin(a) * (arch_r - 0.006)
                ring_in.append((ax0, ly, lz))
                ring_out.append((ax1, ly, lz))
            trim_mb.add_grid([ring_in, ring_out], flip=(sgn > 0), smooth=True)
            trim_mb.add_box(min(ax0, ax0 - sgn * 0.04), gy + 0.02, wz - arch_r * 0.95, max(ax0, ax0 - sgn * 0.04), wr + arch_r * 0.94, wz + arch_r * 0.95)

            # Flared wheel-arch eyebrow lip (SUV anthracite cladding on Mercedes GLC, body-colored subtle lip on Golf/BMW)
            lip_mb = trim_mb if style == "merc_glc" else body_mb
            lip_w = 0.056 if style == "merc_glc" else 0.028
            r_in = arch_r - 0.004
            r_out = arch_r + lip_w
            l_in, l_out = [], []
            for i in range(well_segs + 1):
                a = math.pi * (i / well_segs)
                lz_i = wz - math.cos(a) * r_in
                ly_i = wr + math.sin(a) * r_in
                lz_o = wz - math.cos(a) * r_out
                ly_o = wr + math.sin(a) * r_out
                w_at = eval_body_plan_hw(lz_i, hl, hw, style)
                l_in.append((sgn * (w_at + 0.015), ly_i, lz_i))
                l_out.append((sgn * (w_at + 0.002), ly_o, lz_o))
            lip_mb.add_grid([l_in, l_out], flip=(sgn < 0), smooth=True)

    # Lower dark rocker sills & door handles
    sill_z0 = wz_front + arch_r + 0.01
    sill_z1 = wz_rear - arch_r - 0.01
    for sgn in (-1.0, 1.0):
        sx0 = sgn * hw * 0.88
        sx1 = sgn * hw * 0.98
        trim_mb.add_box(sx0, gy, sill_z0, sx1, gy + (0.11 if style == "merc_glc" else 0.065), sill_z1)
        dh_y = spec["belt_y"] - 0.11
        dh_x0 = sgn * (hw * 0.975)
        dh_x1 = sgn * (hw * 1.012)
        for dz_h in (lerp(spec["cabin_front_z"], spec["cabin_rear_z"], 0.38), lerp(spec["cabin_front_z"], spec["cabin_rear_z"], 0.72)):
            body_mb.add_box(dh_x0, dh_y, dz_h - 0.07, dh_x1, dh_y + 0.032, dz_h + 0.07)

    if style in ("bmw3", "merc_glc"):
        for sgn in (-1.0, 1.0):
            cx = sgn * hw * 0.898
            chrome_mb.add_box(
                cx - sgn * 0.008, spec["belt_y"] + 0.005, spec["cabin_front_z"] + 0.06,
                cx + sgn * 0.012, spec["belt_y"] + 0.026, spec["cabin_rear_z"] - 0.06,
            )


def add_greenhouse_and_interior(
    body_mb: MeshBuilder,
    trim_mb: MeshBuilder,
    chrome_mb: MeshBuilder,
    glass_mb: MeshBuilder,
    interior_mb: MeshBuilder,
    spec: dict,
):
    """Build sleek open greenhouse with slim sculpted A/B/C pillars, crowned roof,
    semi-transparent curved tinted windows, aerodynamic side mirrors, roof spoiler,
    and visible two-tone interior cabin seats/dash/console.
    """
    hl = spec["length"] * 0.5
    hw = spec["width"] * 0.5
    gy = spec["ground_y"]
    belt_y = spec["belt_y"]
    roof_y = spec["height"]
    cf = spec["cabin_front_z"]
    cr = spec["cabin_rear_z"]
    rf = spec["roof_front_z"]
    rr = spec["roof_rear_z"]
    style = spec["style"]

    bot_hw = hw * 0.885
    top_hw = hw * (0.715 if style == "bmw3" else 0.740)
    roof_crown = 0.032

    # 1. Crowned metallic roof panel
    roof_zs = [lerp(rf, rr, i / 5.0) for i in range(6)]
    roof_grid = []
    for rz in roof_zs:
        t = (rz - rf) / max(0.1, rr - rf)
        long_crown = 0.018 * math.sin(t * math.pi)
        tw = top_hw * (1.0 - 0.035 * t)
        row = []
        for sf in (-1.0, -0.68, -0.34, 0.0, 0.34, 0.68, 1.0):
            lat_crown = roof_crown * (1.0 - sf * sf)
            row.append((sf * tw, roof_y - 0.022 + long_crown + lat_crown, rz))
        roof_grid.append(row)
    body_mb.add_grid(roof_grid, flip=True, smooth=True)
    trim_mb.add_box(-top_hw * 0.94, roof_y - 0.052, rf + 0.05, top_hw * 0.94, roof_y - 0.022, rr - 0.04)

    # Shark-fin roof antenna
    fin_z = rr - 0.24
    body_mb.add_beveled_prism(
        -0.026, 0.026, fin_z - 0.09, fin_z + 0.07, roof_y + 0.005,
        -0.010, 0.010, fin_z + 0.01, fin_z + 0.065, roof_y + 0.078,
        cap_bottom=False,
    )

    if style == "merc_glc":
        for sgn in (-1.0, 1.0):
            rx = sgn * (top_hw * 0.88)
            chrome_mb.add_box(rx - 0.022, roof_y + 0.026, rf + 0.14, rx + 0.022, roof_y + 0.055, rr - 0.08)
            for pz in (rf + 0.20, lerp(rf, rr, 0.52), rr - 0.14):
                trim_mb.add_box(rx - 0.020, roof_y - 0.01, pz - 0.04, rx + 0.020, roof_y + 0.030, pz + 0.04)

    if style in ("golf", "merc_glc"):
        sp_z0 = rr - 0.04
        sp_z1 = rr + (0.16 if style == "golf" else 0.13)
        body_mb.add_beveled_prism(
            -top_hw * 0.96, top_hw * 0.96, sp_z0, sp_z1, roof_y - 0.055,
            -top_hw * 0.92, top_hw * 0.92, sp_z0, sp_z1 - 0.02, roof_y + 0.004,
        )
        trim_mb.add_box(-0.18, roof_y - 0.062, sp_z1 - 0.04, 0.18, roof_y - 0.044, sp_z1 - 0.01)
    else:
        body_mb.add_beveled_prism(
            -hw * 0.74, hw * 0.74, hl - 0.18, hl - 0.04, spec["rear_deck_y"] + 0.005,
            -hw * 0.70, hw * 0.70, hl - 0.12, hl - 0.03, spec["rear_deck_y"] + 0.048,
        )

    def add_pillar(mb: MeshBuilder, sgn: float, bz0: float, bz1: float, tz0: float, tz1: float, thickness: float = 0.048):
        bx_out = sgn * bot_hw
        bx_in = sgn * (bot_hw - thickness)
        tx_out = sgn * top_hw
        tx_in = sgn * (top_hw - thickness)
        by = belt_y - 0.01
        ty = roof_y - 0.015
        if sgn > 0:
            mb.add_beveled_prism(bx_in, bx_out, bz0, bz1, by, tx_in, tx_out, tz0, tz1, ty)
        else:
            mb.add_beveled_prism(bx_out, bx_in, bz0, bz1, by, tx_out, tx_in, tz0, tz1, ty)

    bz_b = lerp(cf, cr, 0.44)
    tz_b = lerp(rf, rr, 0.44)
    for sgn in (-1.0, 1.0):
        add_pillar(body_mb, sgn, cf - 0.02, cf + 0.08, rf - 0.02, rf + 0.07, 0.052)
        add_pillar(trim_mb, sgn, bz_b - 0.05, bz_b + 0.05, tz_b - 0.045, tz_b + 0.045, 0.042)
        if style == "golf":
            add_pillar(body_mb, sgn, cr - 0.28, cr + 0.04, rr - 0.14, rr + 0.04, 0.072)
        elif style == "bmw3":
            add_pillar(body_mb, sgn, cr - 0.22, cr + 0.03, rr - 0.13, rr + 0.02, 0.062)
            add_pillar(chrome_mb, sgn, cr - 0.25, cr - 0.21, rr - 0.15, rr - 0.12, 0.026)
        else:
            cz_b = lerp(cf, cr, 0.74)
            cz_t = lerp(rf, rr, 0.74)
            add_pillar(trim_mb, sgn, cz_b - 0.035, cz_b + 0.035, cz_t - 0.03, cz_t + 0.03, 0.036)
            add_pillar(body_mb, sgn, cr - 0.22, cr + 0.03, rr - 0.14, rr + 0.03, 0.064)

        rx_out = sgn * top_hw
        rx_in = sgn * (top_hw - 0.05)
        body_mb.add_box(min(rx_in, rx_out), roof_y - 0.055, rf, max(rx_in, rx_out), roof_y - 0.012, rr)

    # Aerodynamic sculpted side mirrors on dark stalks
    mir_z = cf + 0.16
    mir_y = belt_y + 0.04
    for sgn in (-1.0, 1.0):
        trim_mb.add_box(
            min(sgn * bot_hw * 0.96, sgn * (hw + 0.04)), mir_y - 0.02, mir_z - 0.04,
            max(sgn * bot_hw * 0.96, sgn * (hw + 0.04)), mir_y + 0.03, mir_z + 0.05,
        )
        mx0 = sgn * (hw + 0.02)
        mx1 = sgn * (hw + 0.175)
        body_mb.add_beveled_prism(
            min(mx0, mx1), max(mx0, mx1), mir_z - 0.06, mir_z + 0.07, mir_y + 0.03,
            min(mx0, mx1) + (0.01 if sgn > 0 else 0.02), max(mx0, mx1) - (0.02 if sgn > 0 else 0.01),
            mir_z - 0.03, mir_z + 0.06, mir_y + 0.115,
        )
        trim_mb.add_box(min(mx0, mx1), mir_y + 0.005, mir_z - 0.05, max(mx0, mx1), mir_y + 0.035, mir_z + 0.065)

    # Curved Semi-Transparent Tinted Glazing
    ws_grid = []
    for v_i in range(4):
        vt = v_i / 3.0
        wz = lerp(cf + 0.03, rf + 0.02, vt)
        wy = lerp(belt_y + 0.02, roof_y - 0.035, vt)
        ww = lerp(bot_hw - 0.05, top_hw - 0.04, vt)
        row = []
        for sf in (-1.0, -0.5, 0.0, 0.5, 1.0):
            bow = -0.055 * (1.0 - sf * sf)
            row.append((sf * ww, wy + 0.014 * (1.0 - sf * sf), wz + bow))
        ws_grid.append(row)
    glass_mb.add_grid(ws_grid, flip=True, smooth=True, double_sided=True)

    rw_grid = []
    for v_i in range(4):
        vt = v_i / 3.0
        wz = lerp(cr - 0.02, rr - 0.02, vt)
        wy = lerp(spec["rear_deck_y"] + 0.01, roof_y - 0.04, vt)
        ww = lerp(bot_hw - 0.08, top_hw - 0.06, vt)
        row = []
        for sf in (-1.0, -0.5, 0.0, 0.5, 1.0):
            bow = 0.048 * (1.0 - sf * sf)
            row.append((sf * ww, wy + 0.012 * (1.0 - sf * sf), wz + bow))
        rw_grid.append(row)
    glass_mb.add_grid(rw_grid, flip=False, smooth=True, double_sided=True)

    for sgn in (-1.0, 1.0):
        sw_grid = []
        for u_i in range(6):
            ut = u_i / 5.0
            bz = lerp(cf + 0.08, cr - 0.22, ut)
            tz = lerp(rf + 0.07, rr - 0.14, ut)
            row = []
            for v_i in range(3):
                vt = v_i / 2.0
                z_pt = lerp(bz, tz, vt)
                y_pt = lerp(belt_y + 0.025, roof_y - 0.045, vt)
                x_base = lerp(bot_hw - 0.020, top_hw - 0.018, vt)
                x_bow = 0.016 * math.sin(vt * math.pi)
                row.append((sgn * (x_base + x_bow), y_pt, z_pt))
            sw_grid.append(row)
        glass_mb.add_grid(sw_grid, flip=(sgn < 0), smooth=True, double_sided=True)

    # Visible Sculpted Interior Cabin (contrasting upholstery visible through tinted windows!)
    floor_y = gy + 0.12
    trim_mb.add_box(-hw * 0.78, floor_y, cf + 0.04, hw * 0.78, floor_y + 0.06, cr - 0.08)
    trim_mb.add_box(-0.13, floor_y + 0.05, cf + 0.08, 0.13, belt_y - 0.16, lerp(cf, cr, 0.65))
    dash_z0 = cf + 0.02
    dash_z1 = cf + 0.40
    trim_mb.add_box(-hw * 0.80, belt_y - 0.24, dash_z0, hw * 0.80, belt_y - 0.02, dash_z1)
    trim_mb.add_box(-0.56, belt_y - 0.02, dash_z0 + 0.06, -0.17, belt_y + 0.07, dash_z1 - 0.04)
    chrome_mb.add_box(-0.10, belt_y - 0.01, dash_z1 - 0.06, 0.18, belt_y + 0.095, dash_z1 - 0.02)

    seat_z = lerp(cf, cr, 0.36)
    for sx in (-0.37, 0.37):
        interior_mb.add_box(sx - 0.23, floor_y + 0.12, seat_z - 0.22, sx + 0.23, floor_y + 0.25, seat_z + 0.20)
        interior_mb.add_beveled_prism(
            sx - 0.22, sx + 0.22, seat_z + 0.10, seat_z + 0.22, floor_y + 0.22,
            sx - 0.19, sx + 0.19, seat_z + 0.24, seat_z + 0.34, belt_y + 0.18,
        )
        interior_mb.add_box(sx - 0.11, belt_y + 0.20, seat_z + 0.25, sx + 0.11, belt_y + 0.34, seat_z + 0.34)

    rseat_z = lerp(cf, cr, 0.72)
    interior_mb.add_box(-hw * 0.66, floor_y + 0.14, rseat_z - 0.20, hw * 0.66, floor_y + 0.28, rseat_z + 0.20)
    interior_mb.add_beveled_prism(
        -hw * 0.64, hw * 0.64, rseat_z + 0.12, rseat_z + 0.24, floor_y + 0.26,
        -hw * 0.60, hw * 0.60, rseat_z + 0.24, rseat_z + 0.36, belt_y + 0.14,
    )
    for sx in (-0.40, 0.40):
        interior_mb.add_box(sx - 0.11, belt_y + 0.15, rseat_z + 0.26, sx + 0.11, belt_y + 0.29, rseat_z + 0.35)

    trim_mb.add_box(-0.085, roof_y - 0.135, rf + 0.04, 0.085, roof_y - 0.080, rf + 0.08)


def add_curved_fascia_panel(
    mb: MeshBuilder,
    x0: float, x1: float,
    y0: float, y1: float,
    z_end: float, bulge: float, w_end: float,
    outset: float, depth: float, is_front: bool,
):
    """Add a sleek curved flush panel (headlight, taillight, grille, DRL) that follows the nose/tail curve."""
    if x1 < x0:
        x0, x1 = x1, x0
    sgn_z = -1.0 if is_front else 1.0
    xs = [lerp(x0, x1, i / 4.0) for i in range(5)]

    def surf_z(x: float) -> float:
        sf = max(-1.0, min(1.0, x / max(0.1, w_end)))
        return z_end + bulge * (1.0 - sf * sf)

    # Outer front/rear face curved cleanly along nose/tail arc
    front_grid = []
    for y in (y0, y1):
        row = [(x, y, surf_z(x) + sgn_z * outset) for x in xs]
        front_grid.append(row)
    mb.add_grid(front_grid, flip=is_front, smooth=True)

    # Top, bottom, left, right return walls tucked cleanly into the body fascia
    back_z0 = surf_z(xs[0]) - sgn_z * depth
    back_z1 = surf_z(xs[-1]) - sgn_z * depth
    top_f = [(x, y1, surf_z(x) + sgn_z * outset) for x in xs]
    top_b = [(x, y1, surf_z(x) - sgn_z * depth) for x in xs]
    bot_f = [(x, y0, surf_z(x) + sgn_z * outset) for x in xs]
    bot_b = [(x, y0, surf_z(x) - sgn_z * depth) for x in xs]
    mb.add_grid([top_f, top_b], flip=(not is_front), smooth=False)
    mb.add_grid([bot_f, bot_b], flip=is_front, smooth=False)
    # Left & right end caps
    if is_front:
        mb.add_quad((xs[0], y0, back_z0), (xs[0], y0, surf_z(xs[0]) + sgn_z * outset), (xs[0], y1, surf_z(xs[0]) + sgn_z * outset), (xs[0], y1, back_z0))
        mb.add_quad((xs[-1], y0, surf_z(xs[-1]) + sgn_z * outset), (xs[-1], y0, back_z1), (xs[-1], y1, back_z1), (xs[-1], y1, surf_z(xs[-1]) + sgn_z * outset))
    else:
        mb.add_quad((xs[0], y0, surf_z(xs[0]) + sgn_z * outset), (xs[0], y0, back_z0), (xs[0], y1, back_z0), (xs[0], y1, surf_z(xs[0]) + sgn_z * outset))
        mb.add_quad((xs[-1], y0, back_z1), (xs[-1], y0, surf_z(xs[-1]) + sgn_z * outset), (xs[-1], y1, surf_z(xs[-1]) + sgn_z * outset), (xs[-1], y1, back_z1))


def add_brand_styling_and_lights(
    trim_mb: MeshBuilder,
    chrome_mb: MeshBuilder,
    drl_mb: MeshBuilder,
    spec: dict,
):
    """Build iconic debadged German front grilles, lower intakes, diffusers, exhausts, and flush curved light nodes."""
    hl = spec["length"] * 0.5
    hw = spec["width"] * 0.5
    gy = spec["ground_y"]
    nose_y = spec["hood_nose_y"]
    deck_y = spec["rear_deck_y"]
    style = spec["style"]

    wf = eval_body_plan_hw(-hl, hl, hw, style)
    wr_end = eval_body_plan_hw(hl, hl, hw, style)
    f_bulge = -0.052
    r_bulge = 0.042

    hl_l, hl_r = MeshBuilder(), MeshBuilder()
    tl_l, tl_r = MeshBuilder(), MeshBuilder()
    bl_fl, bl_fr = MeshBuilder(), MeshBuilder()
    bl_rl, bl_rr = MeshBuilder(), MeshBuilder()

    def fpanel(mb, x0, x1, y0, y1, out=0.012, dep=0.04):
        add_curved_fascia_panel(mb, x0, x1, y0, y1, -hl, f_bulge, wf, out, dep, True)

    def rpanel(mb, x0, x1, y0, y1, out=0.012, dep=0.04):
        add_curved_fascia_panel(mb, x0, x1, y0, y1, hl, r_bulge, wr_end, out, dep, False)

    if style == "golf":
        # VW Golf Mk8-inspired: sleek slim upper black grille + glowing white horizontal LED light bar
        g_y0, g_y1 = nose_y - 0.145, nose_y - 0.055
        fpanel(trim_mb, -wf * 0.50, wf * 0.50, g_y0, g_y1, out=0.010)
        fpanel(drl_mb, -wf * 0.52, wf * 0.52, g_y1 - 0.024, g_y1 - 0.004, out=0.017)
        # Wide sporty lower bumper intake with 3 crisp horizontal fins
        fpanel(trim_mb, -wf * 0.72, wf * 0.72, gy + 0.06, g_y0 - 0.06, out=0.008)
        for sl_y in (gy + 0.10, gy + 0.155, gy + 0.21):
            fpanel(chrome_mb, -wf * 0.66, wf * 0.66, sl_y, sl_y + 0.012, out=0.015)

        # Flush swept LED headlights + integrated outer corner blinkers
        fpanel(hl_l, -wf * 0.84, -wf * 0.48, g_y0 - 0.015, g_y1 + 0.01, out=0.014)
        fpanel(hl_r, wf * 0.48, wf * 0.84, g_y0 - 0.015, g_y1 + 0.01, out=0.014)
        fpanel(bl_fl, -wf * 0.94, -wf * 0.82, g_y0 - 0.01, g_y1 + 0.005, out=0.015)
        fpanel(bl_fr, wf * 0.82, wf * 0.94, g_y0 - 0.01, g_y1 + 0.005, out=0.015)

        # Wide modern segmented Golf LED taillights + rear diffuser & twin chrome exhaust tips
        ty0, ty1 = deck_y - 0.19, deck_y - 0.055
        rpanel(tl_l, -wr_end * 0.84, -wr_end * 0.36, ty0, ty1, out=0.014)
        rpanel(tl_r, wr_end * 0.36, wr_end * 0.84, ty0, ty1, out=0.014)
        rpanel(bl_rl, -wr_end * 0.94, -wr_end * 0.82, ty0 + 0.01, ty1 - 0.01, out=0.015)
        rpanel(bl_rr, wr_end * 0.82, wr_end * 0.94, ty0 + 0.01, ty1 - 0.01, out=0.015)

        rpanel(trim_mb, -wr_end * 0.78, wr_end * 0.78, gy + 0.05, gy + 0.20, out=0.009)
        for sgn in (-1.0, 1.0):
            ez = hl + r_bulge * (1.0 - 0.56 * 0.56)
            chrome_mb.add_cylinder_z(sgn * wr_end * 0.56, gy + 0.115, ez - 0.05, ez + 0.032, 0.042, 14)
            trim_mb.add_cylinder_z(sgn * wr_end * 0.56, gy + 0.115, ez - 0.03, ez + 0.036, 0.030, 12)

    elif style == "bmw3":
        # BMW 3-Series (G20)-inspired: iconic twin sculpted kidney grilles with satin chrome frames & vertical slats
        gy0, gy1 = gy + 0.21, nose_y - 0.04
        for sgn in (-1.0, 1.0):
            xa, xb = min(sgn * 0.032, sgn * 0.36), max(sgn * 0.032, sgn * 0.36)
            fpanel(chrome_mb, xa - 0.022, xb + 0.022, gy0 - 0.016, gy1 + 0.015, out=0.014)
            fpanel(trim_mb, xa, xb, gy0, gy1, out=0.019)
            for si in range(6):
                sx = lerp(xa + 0.028, xb - 0.028, si / 5.0)
                fpanel(chrome_mb, sx - 0.007, sx + 0.007, gy0 + 0.008, gy1 - 0.008, out=0.026, dep=0.012)

        # Aggressive M-Sport lower central trapezoidal air intake & angular corner air curtains
        fpanel(trim_mb, -wf * 0.44, wf * 0.44, gy + 0.05, gy0 - 0.035, out=0.009)
        for sgn in (-1.0, 1.0):
            cx0, cx1 = min(sgn * wf * 0.54, sgn * wf * 0.80), max(sgn * wf * 0.54, sgn * wf * 0.80)
            fpanel(trim_mb, cx0, cx1, gy + 0.07, gy0 + 0.02, out=0.010)

        # Swept twin-chevron BMW headlights + bright halo DRL underline
        hly0, hly1 = nose_y - 0.155, nose_y - 0.045
        fpanel(hl_l, -wf * 0.84, -wf * 0.45, hly0, hly1, out=0.015)
        fpanel(hl_r, wf * 0.45, wf * 0.84, hly0, hly1, out=0.015)
        fpanel(drl_mb, -wf * 0.80, -wf * 0.48, hly0 - 0.014, hly0 + 0.008, out=0.021)
        fpanel(drl_mb, wf * 0.48, wf * 0.80, hly0 - 0.014, hly0 + 0.008, out=0.021)
        fpanel(bl_fl, -wf * 0.94, -wf * 0.82, hly0, hly1 - 0.005, out=0.016)
        fpanel(bl_fr, wf * 0.82, wf * 0.94, hly0, hly1 - 0.005, out=0.016)

        # Signature 3D L-shaped BMW LED taillights
        ty0, ty1 = deck_y - 0.19, deck_y - 0.045
        rpanel(tl_l, -wr_end * 0.84, -wr_end * 0.34, ty0, ty0 + 0.072, out=0.016)
        rpanel(tl_l, -wr_end * 0.84, -wr_end * 0.60, ty0, ty1, out=0.016)
        rpanel(tl_r, wr_end * 0.34, wr_end * 0.84, ty0, ty0 + 0.072, out=0.016)
        rpanel(tl_r, wr_end * 0.60, wr_end * 0.84, ty0, ty1, out=0.016)
        rpanel(trim_mb, -wr_end * 0.60, -wr_end * 0.35, ty0 + 0.072, ty1 - 0.005, out=0.012)
        rpanel(trim_mb, wr_end * 0.35, wr_end * 0.60, ty0 + 0.072, ty1 - 0.005, out=0.012)
        rpanel(bl_rl, -wr_end * 0.94, -wr_end * 0.82, ty0 + 0.015, ty1 - 0.015, out=0.016)
        rpanel(bl_rr, wr_end * 0.82, wr_end * 0.94, ty0 + 0.015, ty1 - 0.015, out=0.016)

        # Sculpted sport rear diffuser + vertical fins + dual round chrome exhaust tailpipes
        rpanel(trim_mb, -wr_end * 0.80, wr_end * 0.80, gy + 0.05, gy + 0.21, out=0.010)
        for fx in (-0.26, -0.09, 0.09, 0.26):
            rpanel(trim_mb, fx - 0.014, fx + 0.014, gy + 0.04, gy + 0.18, out=0.025, dep=0.02)
        for sgn in (-1.0, 1.0):
            ez = hl + r_bulge * (1.0 - 0.58 * 0.58)
            chrome_mb.add_cylinder_z(sgn * wr_end * 0.58, gy + 0.115, ez - 0.05, ez + 0.042, 0.046, 16)
            trim_mb.add_cylinder_z(sgn * wr_end * 0.58, gy + 0.115, ez - 0.03, ez + 0.046, 0.034, 14)

    else:
        # Mercedes-Benz GLC-inspired: wide chrome-framed trapezoidal grille with twin horizontal louvre bars
        gy0, gy1 = gy + 0.25, nose_y - 0.045
        fpanel(chrome_mb, -wf * 0.48, wf * 0.48, gy0 - 0.018, gy1 + 0.016, out=0.014)
        fpanel(trim_mb, -wf * 0.44, wf * 0.44, gy0, gy1, out=0.019)
        gy_mid = 0.5 * (gy0 + gy1)
        fpanel(chrome_mb, -wf * 0.43, wf * 0.43, gy_mid + 0.016, gy_mid + 0.040, out=0.026, dep=0.012)
        fpanel(chrome_mb, -wf * 0.43, wf * 0.43, gy_mid - 0.040, gy_mid - 0.016, out=0.026, dep=0.012)
        # Debadged sculpted round chrome medallion ring at grille center (no 3-pointed star trademark)
        cz = -hl + f_bulge - 0.028
        chrome_mb.add_cylinder_z(0.0, gy_mid, cz - 0.008, cz + 0.025, 0.066, 18)
        trim_mb.add_cylinder_z(0.0, gy_mid, cz - 0.012, cz + 0.02, 0.046, 16)

        # Brushed-aluminum front SUV skid-plate underguard & lower air intake
        fpanel(chrome_mb, -wf * 0.52, wf * 0.52, gy + 0.04, gy + 0.14, out=0.013)
        fpanel(trim_mb, -wf * 0.76, wf * 0.76, gy + 0.13, gy0 - 0.035, out=0.008)

        # Swept Mercedes teardrop LED headlights with crisp upper eyebrow DRL
        hly0, hly1 = nose_y - 0.17, nose_y - 0.035
        fpanel(hl_l, -wf * 0.84, -wf * 0.48, hly0, hly1, out=0.014)
        fpanel(hl_r, wf * 0.48, wf * 0.84, hly0, hly1, out=0.014)
        fpanel(drl_mb, -wf * 0.80, -wf * 0.50, hly1 - 0.020, hly1 + 0.006, out=0.018)
        fpanel(drl_mb, wf * 0.50, wf * 0.80, hly1 - 0.020, hly1 + 0.006, out=0.018)
        fpanel(bl_fl, -wf * 0.94, -wf * 0.82, hly0 + 0.01, hly1 - 0.015, out=0.015)
        fpanel(bl_fr, wf * 0.82, wf * 0.94, hly0 + 0.01, hly1 - 0.015, out=0.015)

        # Sleek wrap-around horizontal Mercedes GLC LED taillights + gloss dark connecting trim
        ty0, ty1 = deck_y - 0.18, deck_y - 0.055
        rpanel(trim_mb, -wr_end * 0.40, wr_end * 0.40, ty0 + 0.028, ty1 - 0.028, out=0.011)
        rpanel(tl_l, -wr_end * 0.84, -wr_end * 0.34, ty0, ty1, out=0.015)
        rpanel(tl_r, wr_end * 0.34, wr_end * 0.84, ty0, ty1, out=0.015)
        rpanel(bl_rl, -wr_end * 0.94, -wr_end * 0.82, ty0 + 0.015, ty1 - 0.015, out=0.015)
        rpanel(bl_rr, wr_end * 0.82, wr_end * 0.94, ty0 + 0.015, ty1 - 0.015, out=0.015)

        # Brushed-aluminum rear SUV skid plate + chrome-framed dual integrated exhaust finishers
        rpanel(trim_mb, -wr_end * 0.82, wr_end * 0.82, gy + 0.05, gy + 0.24, out=0.010)
        rpanel(chrome_mb, -wr_end * 0.54, wr_end * 0.54, gy + 0.045, gy + 0.15, out=0.016)
        for sgn in (-1.0, 1.0):
            ex0, ex1 = min(sgn * wr_end * 0.48, sgn * wr_end * 0.72), max(sgn * wr_end * 0.48, sgn * wr_end * 0.72)
            rpanel(chrome_mb, ex0, ex1, gy + 0.09, gy + 0.19, out=0.020)
            rpanel(trim_mb, ex0 + 0.018, ex1 - 0.018, gy + 0.11, gy + 0.17, out=0.024, dep=0.01)

    return hl_l, hl_r, tl_l, tl_r, bl_fl, bl_fr, bl_rl, bl_rr


def build_steering_wheel() -> tuple[MeshBuilder, MeshBuilder]:
    """3-spoke flat-bottom German sport steering wheel with satin metallic lower spoke trim."""
    rim_mb = MeshBuilder()
    accent_mb = MeshBuilder()
    rim_r = 0.172
    tube = 0.017
    segs = 22
    for i in range(segs):
        a0 = (2.0 * math.pi * i) / segs
        a1 = (2.0 * math.pi * (i + 1)) / segs
        x0, y0 = rim_r * math.cos(a0), rim_r * math.sin(a0)
        x1, y1 = rim_r * math.cos(a1), rim_r * math.sin(a1)
        nx0, ny0 = math.cos(a0) * tube, math.sin(a0) * tube
        nx1, ny1 = math.cos(a1) * tube, math.sin(a1) * tube
        rim_mb.add_quad((x0 - nx0, y0 - ny0, tube), (x1 - nx1, y1 - ny1, tube), (x1 + nx1, y1 + ny1, tube), (x0 + nx0, y0 + ny0, tube))
        rim_mb.add_quad((x1 - nx1, y1 - ny1, -tube), (x0 - nx0, y0 - ny0, -tube), (x0 + nx0, y0 + ny0, -tube), (x1 + nx1, y1 + ny1, -tube))
        rim_mb.add_quad((x0 + nx0, y0 + ny0, -tube), (x0 + nx0, y0 + ny0, tube), (x1 + nx1, y1 + ny1, tube), (x1 + nx1, y1 + ny1, -tube))
        rim_mb.add_quad((x1 - nx1, y1 - ny1, -tube), (x1 - nx1, y1 - ny1, tube), (x0 - nx0, y0 - ny0, tube), (x0 - nx0, y0 - ny0, -tube))
    rim_mb.add_box(-0.056, -0.048, -0.024, 0.056, 0.048, 0.028)
    rim_mb.add_box(-rim_r + 0.01, -0.018, -0.012, rim_r - 0.01, 0.018, 0.012)
    rim_mb.add_box(-0.022, -rim_r + 0.01, -0.012, 0.022, -0.03, 0.012)
    accent_mb.add_box(-0.016, -rim_r + 0.02, 0.008, 0.016, -0.048, 0.016)
    return rim_mb, accent_mb


def build_cockpit_interior(spec: dict) -> tuple[MeshBuilder, MeshBuilder, MeshBuilder]:
    """Dedicated 1st-person cockpit interior (slim A-pillars, sleek dash, visible sculpted hood)."""
    hw = spec["width"] * 0.5
    hl = spec["length"] * 0.5
    gy = spec["ground_y"]
    belt_y = spec["belt_y"]
    roof_y = spec["height"]
    cf = spec["cabin_front_z"]
    rf = spec["roof_front_z"]

    cockpit_mb = MeshBuilder()
    screen_mb = MeshBuilder()
    hood_mb = MeshBuilder()

    dash_z0 = cf - 0.04
    dash_z1 = cf + 0.34
    dash_top = belt_y - 0.02
    cockpit_mb.add_box(-hw * 0.84, gy + 0.22, dash_z0, hw * 0.84, dash_top, dash_z1)
    cockpit_mb.add_box(-0.56, dash_top, dash_z0 + 0.05, -0.17, dash_top + 0.085, dash_z1 - 0.02)
    screen_mb.add_box(-0.10, dash_top - 0.01, dash_z1 - 0.04, 0.18, dash_top + 0.095, dash_z1 + 0.01)

    cockpit_mb.add_beveled_prism(-hw * 0.85, -hw * 0.79, dash_z0 + 0.02, dash_z0 + 0.09, dash_top, -hw * 0.74, -hw * 0.69, rf - 0.02, rf + 0.05, roof_y - 0.02)
    cockpit_mb.add_beveled_prism(hw * 0.79, hw * 0.85, dash_z0 + 0.02, dash_z0 + 0.09, dash_top, hw * 0.69, hw * 0.74, rf - 0.02, rf + 0.05, roof_y - 0.02)
    cockpit_mb.add_box(-hw * 0.74, roof_y - 0.045, rf - 0.03, hw * 0.74, roof_y, rf + 0.14)
    cockpit_mb.add_box(-0.085, roof_y - 0.125, rf + 0.03, 0.085, roof_y - 0.075, rf + 0.07)

    hood_mb.add_beveled_prism(
        -hw * 0.84, hw * 0.84, -hl + 0.14, dash_z0 + 0.02, spec["hood_nose_y"] - 0.02,
        -hw * 0.80, hw * 0.80, -hl + 0.30, dash_z0 + 0.04, belt_y - 0.03,
    )
    cockpit_mb.add_box(-hw * 0.86, gy + 0.28, dash_z0, -hw * 0.79, belt_y - 0.02, spec["cabin_rear_z"] - 0.35)
    cockpit_mb.add_box(hw * 0.79, gy + 0.28, dash_z0, hw * 0.86, belt_y - 0.02, spec["cabin_rear_z"] - 0.35)
    return cockpit_mb, screen_mb, hood_mb


def generate_vehicle(spec: dict, out_root: Path, plate_png: bytes) -> None:
    vdir = out_root / spec["id"]
    vdir.mkdir(parents=True, exist_ok=True)

    hw = spec["width"] * 0.5
    hl = spec["length"] * 0.5
    gy = spec["ground_y"]
    belt_y = spec["belt_y"]
    roof_y = spec["height"]
    wr = spec["wheel_r"]
    tire_hw = spec["tire_hw"]

    r, g, b = spec["body_rgb"]
    cr, cg, cb = spec["caliper_rgb"]

    # Materials with true PBR metallic/roughness & alphaMode=BLEND for semi-transparent tinted glazing:
    # 0: glossy metallic body paint, 1: matte/satin dark trim, 2: semi-transparent tinted glass (BLEND),
    # 3: tire rubber, 4: bright machined alloy / chrome, 5: headlight LED lens, 6: taillight LED red,
    # 7: amber LED blinker, 8: high-contrast "maureranton.com" rear plate, 9: contrasting slate leather seats,
    # 10: brake caliper accent, 11: bright white DRL bar
    materials = [
        {"name": "body_paint", "pbrMetallicRoughness": {"baseColorFactor": [r, g, b, 1.0], "metallicFactor": spec["paint_metallic"], "roughnessFactor": spec["paint_roughness"]}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.11, 0.12, 0.14, 1.0], "metallicFactor": 0.12, "roughnessFactor": 0.62}},
        {"name": "tinted_glass", "alphaMode": "BLEND", "pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.16, 0.23, 0.48], "metallicFactor": 0.20, "roughnessFactor": 0.05}},
        {"name": "tire_rubber", "pbrMetallicRoughness": {"baseColorFactor": [0.09, 0.10, 0.11, 1.0], "metallicFactor": 0.02, "roughnessFactor": 0.88}},
        {"name": "alloy_chrome", "pbrMetallicRoughness": {"baseColorFactor": [0.85, 0.88, 0.92, 1.0], "metallicFactor": 0.92, "roughnessFactor": 0.14}},
        {"name": "headlight_lens", "pbrMetallicRoughness": {"baseColorFactor": [0.95, 0.97, 1.00, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.08}},
        {"name": "taillight_led", "pbrMetallicRoughness": {"baseColorFactor": [0.86, 0.07, 0.07, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.12}},
        {"name": "blinker_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.96, 0.54, 0.04, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.05, "roughnessFactor": 0.28}},
        {"name": "cabin_upholstery", "pbrMetallicRoughness": {"baseColorFactor": [0.34, 0.36, 0.40, 1.0], "metallicFactor": 0.04, "roughnessFactor": 0.78}},
        {"name": "brake_caliper", "pbrMetallicRoughness": {"baseColorFactor": [cr, cg, cb, 1.0], "metallicFactor": 0.50, "roughnessFactor": 0.28}},
        {"name": "drl_accent", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.99, 1.00, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.08}},
    ]

    body_mb = MeshBuilder()
    trim_mb = MeshBuilder()
    chrome_mb = MeshBuilder()
    glass_mb = MeshBuilder()
    interior_mb = MeshBuilder()
    drl_mb = MeshBuilder()

    add_sculpted_body(body_mb, trim_mb, chrome_mb, spec)
    add_greenhouse_and_interior(body_mb, trim_mb, chrome_mb, glass_mb, interior_mb, spec)
    hl_l, hl_r, tl_l, tl_r, bl_fl, bl_fr, bl_rl, bl_rr = add_brand_styling_and_lights(trim_mb, chrome_mb, drl_mb, spec)

    # Large, razor-sharp, high-contrast "maureranton.com" rear bumper plate centered flush in rear pocket
    wr_end = eval_body_plan_hw(hl, hl, hw, spec["style"])
    badge_mb = MeshBuilder()
    plate_hw = min(0.64, wr_end * 0.84)
    plate_y0 = gy + (0.28 if spec["style"] == "merc_glc" else 0.25)
    plate_y1 = plate_y0 + 0.30
    pz = hl + 0.056
    trim_mb.add_box(-plate_hw - 0.022, plate_y0 - 0.016, hl - 0.01, plate_hw + 0.022, plate_y1 + 0.016, pz - 0.004)
    badge_mb.add_quad(
        (-plate_hw, plate_y0, pz),
        (plate_hw, plate_y0, pz),
        (plate_hw, plate_y1, pz),
        (-plate_hw, plate_y1, pz),
        uv0=(0.0, 1.0),
        uv1=(1.0, 1.0),
        uv2=(1.0, 0.0),
        uv3=(0.0, 0.0),
    )

    wt_l, wb_l, wr_l, wc_l = build_wheel_meshes(wr, tire_hw, -1.0, spec["style"])
    wt_r, wb_r, wr_r, wc_r = build_wheel_meshes(wr, tire_hw, 1.0, spec["style"])

    wx = hw - tire_hw - 0.012
    wz_front = -spec["wheelbase"] * 0.5
    wz_rear = spec["wheelbase"] * 0.5

    sw_rim, sw_acc = build_steering_wheel()
    cockpit_mb, screen_mb, hood_mb = build_cockpit_interior(spec)

    nodes_spec = [
        {
            "name": "chassis",
            "primitives": [
                (body_mb, 0),
                (trim_mb, 1),
                (chrome_mb, 4),
                (drl_mb, 11),
                (interior_mb, 9),
                (glass_mb, 2),
            ],
        },
        {"name": "bumper_badge", "primitives": [(badge_mb, 8)]},
        {"name": "wheel_fl", "translation": [-wx, wr, wz_front], "primitives": [(wt_l, 3), (wb_l, 1), (wr_l, 4), (wc_l, 10)]},
        {"name": "wheel_fr", "translation": [wx, wr, wz_front], "primitives": [(wt_r, 3), (wb_r, 1), (wr_r, 4), (wc_r, 10)]},
        {"name": "wheel_rl", "translation": [-wx, wr, wz_rear], "primitives": [(wt_l, 3), (wb_l, 1), (wr_l, 4), (wc_l, 10)]},
        {"name": "wheel_rr", "translation": [wx, wr, wz_rear], "primitives": [(wt_r, 3), (wb_r, 1), (wr_r, 4), (wc_r, 10)]},
        {"name": "headlight_l", "primitives": [(hl_l, 5)]},
        {"name": "headlight_r", "primitives": [(hl_r, 5)]},
        {"name": "taillight_l", "primitives": [(tl_l, 6)]},
        {"name": "taillight_r", "primitives": [(tl_r, 6)]},
        {"name": "blinker_fl", "primitives": [(bl_fl, 7)]},
        {"name": "blinker_fr", "primitives": [(bl_fr, 7)]},
        {"name": "blinker_rl", "primitives": [(bl_rl, 7)]},
        {"name": "blinker_rr", "primitives": [(bl_rr, 7)]},
        {"name": "steering_wheel", "translation": [-0.36, belt_y + 0.06, spec["cabin_front_z"] + 0.44], "primitives": [(sw_rim, 1), (sw_acc, 4)]},
        {"name": "cockpit_interior", "primitives": [(cockpit_mb, 1), (screen_mb, 4), (hood_mb, 0)]},
    ]

    total_tris = 0
    for ns in nodes_spec:
        for mb, _ in ns["primitives"]:
            total_tris += len(mb.indices) // 3
            for p in mb.positions:
                assert all(math.isfinite(v) for v in p), f"Non-finite vertex in {spec['id']}/{ns['name']}"
        if ns["name"].startswith("wheel_"):
            all_y = [p[1] for mb, _ in ns["primitives"] for p in mb.positions]
            all_z = [p[2] for mb, _ in ns["primitives"] for p in mb.positions]
            cy = 0.5 * (min(all_y) + max(all_y))
            cz = 0.5 * (min(all_z) + max(all_z))
            assert abs(cy) < 0.015 and abs(cz) < 0.015, f"Off-center wheel pivot {ns['name']}: ({cy}, {cz})"

    glb_bytes = build_glb(materials, nodes_spec, [plate_png])
    glb_path = vdir / "model.glb"
    glb_path.write_bytes(glb_bytes)

    vjson = {
        "id": spec["id"],
        "license_category": spec["license_category"],
        "name": spec["name"],
        "description": spec["desc"],
        "model": f"assets/vehicles/{spec['id']}/model.glb",
        "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {
            "length_m": spec["length"],
            "width_m": spec["width"],
            "height_m": spec["height"],
            "wheelbase_m": spec["wheelbase"],
            "track_width_m": round(wx * 2.0, 2),
            "ground_clearance_m": spec["ground_y"],
            "mass_kg": spec["mass_kg"],
        },
        "wheels": [
            {"node": "wheel_fl", "pos": [round(-wx, 3), wr, round(wz_front, 3)], "radius_m": wr, "steerable": True, "driven": spec["driven_front"]},
            {"node": "wheel_fr", "pos": [round(wx, 3), wr, round(wz_front, 3)], "radius_m": wr, "steerable": True, "driven": spec["driven_front"]},
            {"node": "wheel_rl", "pos": [round(-wx, 3), wr, round(wz_rear, 3)], "radius_m": wr, "steerable": False, "driven": spec["driven_rear"]},
            {"node": "wheel_rr", "pos": [round(wx, 3), wr, round(wz_rear, 3)], "radius_m": wr, "steerable": False, "driven": spec["driven_rear"]},
        ],
        "hitch": {
            "supported": True,
            "pos": [0.0, round(gy + 0.18, 2), round(hl + 0.15, 2)],
        },
        "cameras": {
            "chase": {"offset": [0.0, round(1.85 + (roof_y - 1.44) * 0.9, 2), round(hl + 4.15, 2)], "look_at": [0.0, round(belt_y + 0.12, 2), -2.2]},
            "hood": {"pos": [0.0, round(belt_y + 0.28, 2), round(spec["cabin_front_z"] + 0.16, 2)]},
            "cockpit": {"pos": [-0.36, round(roof_y - 0.24, 2), 0.16], "fov_deg": 68.0},
        },
        "physics": {
            "engine_power_kw": spec["power_kw"],
            "max_speed_kmh": spec["max_speed_kmh"],
            "max_steer_deg": 36.0 if spec["style"] == "golf" else 35.0,
            "accel_mps2": spec["accel_mps2"],
            "brake_mps2": spec["brake_mps2"],
            "drag_coeff": spec["drag_coeff"],
            "default_transmission": "auto",
            "supports_manual": True,
        },
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {glb_path.name} ({spec['id']}: {total_tris} tris, {len(glb_bytes) // 1024} KiB) & vehicle.json")


def generate_box_truck(out_root: Path, plate_png: bytes) -> dict:
    """Generate a sculpted 7.5t-12t German cab-over commercial distribution truck (Category C1/C, AGPLv3 debadged)."""
    vid = "box_truck_c"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)

    L = 7.60
    W = 2.48
    H = 3.32
    hl = L * 0.5
    hw = W * 0.5
    wr = 0.48
    tire_hw = 0.145
    wb = 4.30
    wz_front = -2.35
    wz_rear = wz_front + wb  # +1.95
    wx_f = hw - tire_hw - 0.03
    wx_r = hw - tire_hw - 0.04

    materials = [
        {"name": "cab_paint", "pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.25, 0.44, 1.0], "metallicFactor": 0.58, "roughnessFactor": 0.22}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.11, 0.12, 0.15, 1.0], "metallicFactor": 0.15, "roughnessFactor": 0.65}},
        {"name": "tinted_glass", "pbrMetallicRoughness": {"baseColorFactor": [0.14, 0.22, 0.30, 0.52], "metallicFactor": 0.10, "roughnessFactor": 0.08}, "alphaMode": "BLEND"},
        {"name": "tire_rubber", "pbrMetallicRoughness": {"baseColorFactor": [0.09, 0.095, 0.10, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.88}},
        {"name": "alloy_chrome", "pbrMetallicRoughness": {"baseColorFactor": [0.84, 0.86, 0.89, 1.0], "metallicFactor": 0.88, "roughnessFactor": 0.18}},
        {"name": "headlight_lens", "pbrMetallicRoughness": {"baseColorFactor": [0.96, 0.98, 1.00, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.08}},
        {"name": "taillight_red", "pbrMetallicRoughness": {"baseColorFactor": [0.86, 0.07, 0.07, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "blinker_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.56, 0.04, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.05, "roughnessFactor": 0.28}},
        {"name": "cargo_white", "pbrMetallicRoughness": {"baseColorFactor": [0.93, 0.95, 0.97, 1.0], "metallicFactor": 0.14, "roughnessFactor": 0.34}},
        {"name": "contour_yellow", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.78, 0.08, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.25}},
        {"name": "drl_accent", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.99, 1.00, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.08}},
    ]

    cab_mb = MeshBuilder()
    trim_mb = MeshBuilder()
    chrome_mb = MeshBuilder()
    glass_mb = MeshBuilder()
    cargo_mb = MeshBuilder()
    stripe_mb = MeshBuilder()
    drl_mb = MeshBuilder()
    hl_l, hl_r = MeshBuilder(), MeshBuilder()
    tl_l, tl_r = MeshBuilder(), MeshBuilder()
    bl_fl, bl_fr = MeshBuilder(), MeshBuilder()
    bl_rl, bl_rr = MeshBuilder(), MeshBuilder()

    # 1. Steel ladder frame chassis + fuel tank + air-brake reservoirs + side underrun bars
    trim_mb.add_box(-0.56, 0.68, -hl + 0.18, 0.56, 0.96, hl - 0.10)
    # Fuel tank (right) & battery/air-tank assembly (left)
    chrome_mb.add_box(0.58, 0.54, -0.90, 1.12, 1.00, 0.45)
    trim_mb.add_box(-1.12, 0.58, -0.85, -0.58, 0.98, 0.30)
    # Mandatory EU side underrun protection rails between axles
    for sgn in (-1.0, 1.0):
        x0 = sgn * (hw - 0.09)
        x1 = sgn * (hw - 0.02)
        chrome_mb.add_box(x0, 0.48, -1.30, x1, 0.58, 1.08)
        chrome_mb.add_box(x0, 0.68, -1.30, x1, 0.78, 1.08)
        # Rear mudguards & flaps
        trim_mb.add_box(sgn * (hw - 0.44), 0.94, wz_rear - 0.62, sgn * hw, 1.04, wz_rear + 0.62)
        trim_mb.add_box(sgn * (hw - 0.44), 0.30, wz_rear + 0.56, sgn * hw, 0.98, wz_rear + 0.62)

    # 2. German Cab-Over Day Cab (MAN TGL / Atego class, debadged)
    cab_hw = 1.14
    cab_z0, cab_z1 = -hl + 0.04, -1.68
    # Lower cab nose & door skirts
    cab_mb.add_beveled_prism(-cab_hw, cab_hw, cab_z0, cab_z1, 0.82, -cab_hw + 0.03, cab_hw - 0.03, cab_z0 + 0.08, cab_z1, 1.72)
    # Upper cab greenhouse pillars & roof
    cab_mb.add_box(-cab_hw + 0.05, 1.72, cab_z0 + 0.14, -cab_hw + 0.16, 2.58, cab_z0 + 0.28)  # A-pillar L
    cab_mb.add_box(cab_hw - 0.16, 1.72, cab_z0 + 0.14, cab_hw - 0.05, 2.58, cab_z0 + 0.28)   # A-pillar R
    cab_mb.add_box(-cab_hw + 0.04, 1.72, cab_z1 - 0.22, cab_hw - 0.04, 2.66, cab_z1)         # Cab rear wall
    cab_mb.add_beveled_prism(-cab_hw + 0.04, cab_hw - 0.04, cab_z0 + 0.16, cab_z1, 2.56, -cab_hw + 0.12, cab_hw - 0.12, cab_z0 + 0.28, cab_z1, 2.74)
    # Aerodynamic roof wind fairing bridging smoothly to 3.30m cargo box!
    cab_mb.add_beveled_prism(-cab_hw + 0.10, cab_hw - 0.10, cab_z0 + 0.65, cab_z1, 2.72, -1.06, 1.06, cab_z1 - 0.35, cab_z1 + 0.04, 3.28)
    # Dark sun visor above panoramic windshield + amber roof clearance marker lamps
    trim_mb.add_box(-cab_hw + 0.06, 2.48, cab_z0 + 0.02, cab_hw - 0.06, 2.60, cab_z0 + 0.24)
    for mx in (-0.86, 0.86):
        stripe_mb.add_box(mx - 0.06, 2.60, cab_z0 + 0.00, mx + 0.06, 2.66, cab_z0 + 0.08)

    # Panoramic windshield & side cab door windows
    glass_mb.add_quad((-cab_hw + 0.14, 1.72, cab_z0 + 0.09), (cab_hw - 0.14, 1.72, cab_z0 + 0.09),
                      (cab_hw - 0.14, 2.52, cab_z0 + 0.20), (-cab_hw + 0.14, 2.52, cab_z0 + 0.20))
    for sgn in (-1.0, 1.0):
        gx = sgn * (cab_hw - 0.03)
        if sgn < 0:
            glass_mb.add_quad((gx, 1.72, cab_z1 - 0.22), (gx, 1.72, cab_z0 + 0.24),
                              (gx, 2.50, cab_z0 + 0.28), (gx, 2.50, cab_z1 - 0.22))
        else:
            glass_mb.add_quad((gx, 1.72, cab_z0 + 0.24), (gx, 1.72, cab_z1 - 0.22),
                              (gx, 2.50, cab_z1 - 0.22), (gx, 2.50, cab_z0 + 0.28))

    # Front steel bumper, radiator grille louvers, chrome accent bar & side entry steps
    trim_mb.add_box(-cab_hw - 0.02, 0.42, -hl, cab_hw + 0.02, 0.86, cab_z0 + 0.24)
    trim_mb.add_box(-0.92, 0.92, -hl - 0.01, 0.92, 1.62, cab_z0 + 0.08)
    for gy_bar in (1.02, 1.18, 1.34, 1.50):
        chrome_mb.add_box(-0.86, gy_bar, -hl - 0.025, 0.86, gy_bar + 0.045, cab_z0 + 0.05)
    # Heavy commercial twin-arm side mirrors
    for sgn in (-1.0, 1.0):
        trim_mb.add_box(sgn * (cab_hw - 0.02), 2.30, cab_z0 + 0.30, sgn * (cab_hw + 0.26), 2.35, cab_z0 + 0.36)
        trim_mb.add_box(sgn * (cab_hw - 0.02), 1.76, cab_z0 + 0.30, sgn * (cab_hw + 0.26), 1.81, cab_z0 + 0.36)
        trim_mb.add_box(sgn * (cab_hw + 0.22), 1.76, cab_z0 + 0.28, sgn * (cab_hw + 0.30), 2.34, cab_z0 + 0.42)
        chrome_mb.add_box(sgn * (cab_hw + 0.24), 1.80, cab_z0 + 0.41, sgn * (cab_hw + 0.28), 2.30, cab_z0 + 0.44)

    # 3. Insulated White Euro Box Cargo Body (5.35m x 2.48m x 2.24m) + ECE R104 yellow contour stripes
    box_z0, box_z1 = -1.56, hl
    box_y0, box_y1 = 1.06, H
    cargo_mb.add_box(-hw, box_y0, box_z0, hw, box_y1, box_z1)
    # Brushed aluminum corner trim & frame edges
    chrome_mb.add_box(-hw - 0.015, box_y0, box_z0 - 0.015, hw + 0.015, box_y0 + 0.08, box_z1 + 0.015)
    chrome_mb.add_box(-hw - 0.015, box_y1 - 0.06, box_z0 - 0.015, hw + 0.015, box_y1 + 0.015, box_z1 + 0.015)
    # Yellow reflective ECE R104 side & rear contour stripes
    for sgn in (-1.0, 1.0):
        x_out = sgn * (hw + 0.012)
        stripe_mb.add_box(min(x_out, sgn * hw), box_y0 + 0.10, box_z0 + 0.12, max(x_out, sgn * hw), box_y0 + 0.17, box_z1 - 0.12)
    stripe_mb.add_box(-hw + 0.08, box_y0 + 0.08, box_z1, hw - 0.08, box_y0 + 0.15, box_z1 + 0.014)
    stripe_mb.add_box(-hw + 0.08, box_y1 - 0.14, box_z1, hw - 0.08, box_y1 - 0.07, box_z1 + 0.014)
    # Rear twin barn-door vertical seam & stainless locking bars
    trim_mb.add_box(-0.015, box_y0 + 0.14, box_z1, 0.015, box_y1 - 0.12, box_z1 + 0.016)
    for rx_bar in (-0.34, 0.34):
        chrome_mb.add_box(rx_bar - 0.02, box_y0 + 0.20, box_z1 + 0.01, rx_bar + 0.02, box_y1 - 0.20, box_z1 + 0.045)
    # Rear steel underrun bumper beam
    trim_mb.add_box(-hw + 0.04, 0.44, hl - 0.18, hw - 0.04, 0.72, hl + 0.04)

    # 4. Working Lights (Headlights, Taillights, Blinkers)
    hl_l.add_box(-1.02, 0.56, -hl - 0.02, -0.58, 0.78, cab_z0 + 0.04)
    hl_r.add_box(0.58, 0.56, -hl - 0.02, 1.02, 0.78, cab_z0 + 0.04)
    drl_mb.add_box(-1.00, 0.52, -hl - 0.025, -0.60, 0.56, cab_z0 + 0.03)
    drl_mb.add_box(0.60, 0.52, -hl - 0.025, 1.00, 0.56, cab_z0 + 0.03)
    bl_fl.add_box(-1.14, 0.56, -hl - 0.02, -1.02, 0.78, cab_z0 + 0.08)
    bl_fr.add_box(1.02, 0.56, -hl - 0.02, 1.14, 0.78, cab_z0 + 0.08)

    tl_l.add_box(-1.12, 0.48, hl + 0.02, -0.78, 0.68, hl + 0.07)
    tl_r.add_box(0.78, 0.48, hl + 0.02, 1.12, 0.68, hl + 0.07)
    bl_rl.add_box(-1.22, 0.48, hl + 0.02, -1.12, 0.68, hl + 0.07)
    bl_rr.add_box(1.12, 0.48, hl + 0.02, 1.22, 0.68, hl + 0.07)

    # 5. Crisp "maureranton.com" rear Euro bumper plate
    badge_mb = MeshBuilder()
    plate_hw = 0.66
    py0, py1 = 0.44, 0.74
    pz = hl + 0.062
    trim_mb.add_box(-plate_hw - 0.02, py0 - 0.015, hl + 0.02, plate_hw + 0.02, py1 + 0.015, pz - 0.005)
    badge_mb.add_quad(
        (-plate_hw, py0, pz), (plate_hw, py0, pz), (plate_hw, py1, pz), (-plate_hw, py1, pz),
        uv0=(0.0, 1.0), uv1=(1.0, 1.0), uv2=(1.0, 0.0), uv3=(0.0, 0.0),
    )

    # 6. Heavy Commercial Truck Wheels (front singles + dual rear heavy tires)
    wt_fl, wb_fl, wr_fl, wc_fl = build_wheel_meshes(wr, tire_hw, -1.0, "golf")
    wt_fr, wb_fr, wr_fr, wc_fr = build_wheel_meshes(wr, tire_hw, 1.0, "golf")
    wt_rl, wb_rl, wr_rl, wc_rl = build_wheel_meshes(wr, tire_hw * 1.48, -1.0, "golf")
    wt_rr, wb_rr, wr_rr, wc_rr = build_wheel_meshes(wr, tire_hw * 1.48, 1.0, "golf")

    # 7. High-vantage Cab Cockpit Interior + Steering Wheel
    sw_rim, sw_acc = build_steering_wheel()
    cockpit_mb = MeshBuilder()
    screen_mb = MeshBuilder()
    # Dashboard across front of tall cab
    cockpit_mb.add_box(-cab_hw + 0.14, 1.48, cab_z0 + 0.18, cab_hw - 0.14, 1.76, cab_z0 + 0.68)
    cockpit_mb.add_box(-cab_hw + 0.12, 1.72, cab_z0 + 0.16, -cab_hw + 0.22, 2.54, cab_z0 + 0.26)
    cockpit_mb.add_box(cab_hw - 0.22, 1.72, cab_z0 + 0.16, cab_hw - 0.12, 2.54, cab_z0 + 0.26)
    cockpit_mb.add_box(-cab_hw + 0.14, 2.48, cab_z0 + 0.20, cab_hw - 0.14, 2.56, cab_z0 + 0.56)
    screen_mb.add_box(-0.92, 1.66, cab_z0 + 0.42, -0.44, 1.80, cab_z0 + 0.52)

    nodes_spec = [
        {
            "name": "chassis",
            "primitives": [
                (cab_mb, 0),
                (trim_mb, 1),
                (chrome_mb, 4),
                (cargo_mb, 9),
                (stripe_mb, 10),
                (drl_mb, 11),
                (glass_mb, 2),
            ],
        },
        {"name": "bumper_badge", "primitives": [(badge_mb, 8)]},
        {"name": "wheel_fl", "translation": [-wx_f, wr, wz_front], "primitives": [(wt_fl, 3), (wb_fl, 1), (wr_fl, 4), (wc_fl, 1)]},
        {"name": "wheel_fr", "translation": [wx_f, wr, wz_front], "primitives": [(wt_fr, 3), (wb_fr, 1), (wr_fr, 4), (wc_fr, 1)]},
        {"name": "wheel_rl", "translation": [-wx_r, wr, wz_rear], "primitives": [(wt_rl, 3), (wb_rl, 1), (wr_rl, 4), (wc_rl, 1)]},
        {"name": "wheel_rr", "translation": [wx_r, wr, wz_rear], "primitives": [(wt_rr, 3), (wb_rr, 1), (wr_rr, 4), (wc_rr, 1)]},
        {"name": "headlight_l", "primitives": [(hl_l, 5)]},
        {"name": "headlight_r", "primitives": [(hl_r, 5)]},
        {"name": "taillight_l", "primitives": [(tl_l, 6)]},
        {"name": "taillight_r", "primitives": [(tl_r, 6)]},
        {"name": "blinker_fl", "primitives": [(bl_fl, 7)]},
        {"name": "blinker_fr", "primitives": [(bl_fr, 7)]},
        {"name": "blinker_rl", "primitives": [(bl_rl, 7)]},
        {"name": "blinker_rr", "primitives": [(bl_rr, 7)]},
        {"name": "steering_wheel", "translation": [-0.68, 1.84, cab_z0 + 0.72], "primitives": [(sw_rim, 1), (sw_acc, 4)]},
        {"name": "cockpit_interior", "primitives": [(cockpit_mb, 1), (screen_mb, 4)]},
    ]

    glb_bytes = build_glb(materials, nodes_spec, [plate_png])
    glb_path = vdir / "model.glb"
    glb_path.write_bytes(glb_bytes)

    name_i18n = {
        "en": "Munich Euro-6 Box Truck (12t LKW)",
        "de": "München Euro-6 Koffer-LKW (12 t)",
        "ru": "Мюнхен Фургон Euro-6 (12 т LKW)",
        "es": "Camión Caja Euro-6 Múnich (12 t)",
        "fr": "Camion Porteur Euro-6 Munich (12 t)",
    }
    desc_i18n = {
        "en": "Heavy 7.6 m German commercial distribution truck (C1/C) with cab-over cockpit, air brakes & 60/80 km/h StVO caps.",
        "de": "Schwerer 7,6 m Verteiler-LKW (Klasse C1/C) mit erhöhter Kabine, großem Wendekreis & 60/80-km/h-Tempolimit.",
        "ru": "Тяжёлый немецкий грузовик 7,6 м (категория C1/C) с высокой кабиной, большим радиусом разворота и лимитом 60/80 км/ч.",
        "es": "Camión alemán de 7,6 m (Clase C1/C) con cabina elevada, gran radio de giro y límites StVO de 60/80 km/h.",
        "fr": "Camion porteur allemand de 7,6 m (Cat. C1/C) à cabine avancée, grand rayon de braquage et limites 60/80 km/h.",
    }

    vjson = {
        "id": vid,
        "license_category": "C",
        "name": name_i18n,
        "description": desc_i18n,
        "model": f"assets/vehicles/{vid}/model.glb",
        "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {
            "length_m": L,
            "width_m": W,
            "height_m": H,
            "wheelbase_m": wb,
            "track_width_m": round(wx_f * 2.0, 2),
            "ground_clearance_m": 0.42,
            "mass_kg": 8400,
        },
        "wheels": [
            {"node": "wheel_fl", "pos": [round(-wx_f, 3), wr, round(wz_front, 3)], "radius_m": wr, "steerable": True, "driven": False},
            {"node": "wheel_fr", "pos": [round(wx_f, 3), wr, round(wz_front, 3)], "radius_m": wr, "steerable": True, "driven": False},
            {"node": "wheel_rl", "pos": [round(-wx_r, 3), wr, round(wz_rear, 3)], "radius_m": wr, "steerable": False, "driven": True},
            {"node": "wheel_rr", "pos": [round(wx_r, 3), wr, round(wz_rear, 3)], "radius_m": wr, "steerable": False, "driven": True},
        ],
        "hitch": {"supported": True, "pos": [0.0, 0.62, round(hl + 0.14, 2)]},
        "cameras": {
            "chase": {"offset": [0.0, 3.65, 10.6], "look_at": [0.0, 1.85, -1.8]},
            "hood": {"pos": [0.0, 2.22, -3.55]},
            "cockpit": {"pos": [-0.68, 2.24, -2.85], "fov_deg": 70.0},
        },
        "physics": {
            "engine_power_kw": 185,
            "max_speed_kmh": 92,
            "max_steer_deg": 38.0,
            "accel_mps2": 2.45,
            "brake_mps2": 6.8,
            "drag_coeff": 0.62,
            "default_transmission": "auto",
            "supports_manual": True,
        },
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {glb_path.name} ({vid}: {len(glb_bytes) // 1024} KiB) & vehicle.json")

    return {
        "id": vid,
        "license_category": "C",
        "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": f"assets/vehicles/{vid}/model.glb",
        "name": name_i18n,
        "description": desc_i18n,
        "power_kw": 185,
        "length_m": L,
        "mass_kg": 8400,
        "body_rgb": [0.10, 0.25, 0.44],
    }


def generate_suv_trailer(out_root: Path) -> dict:
    """Create Category BE vehicle package (Stuttgart Crossover + Tandem Box Trailer, reuses family_suv/model.glb)."""
    vid = "suv_trailer"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)

    name_i18n = {
        "en": "Stuttgart Crossover + Tandem Trailer (BE)",
        "de": "Stuttgart SUV + Tandem-Kofferanhänger (BE)",
        "ru": "Штутгарт Кроссовер + Двухосный прицеп (BE)",
        "es": "SUV Stuttgart + Remolque Tándem (BE)",
        "fr": "SUV Stuttgart + Remorque Tandem (BE)",
    }
    desc_i18n = {
        "en": "Real articulated tow-hitch physics with 4.2 m tandem box trailer, mirror visibility & StVO 80 km/h trailer limit.",
        "de": "Realistische Anhänger-Knickphysik mit 4,2 m Tandem-Kofferanhänger, Spiegelblick & 80 km/h StVO-Tempolimit.",
        "ru": "Реалистичная физика сцепки с двухосным прицепом 4,2 м, обзор в зеркалах F2 и лимит 80 км/ч по StVO.",
        "es": "Física real de enganche articulado con remolque de 4,2 m, visibilidad en espejos y límite de 80 km/h.",
        "fr": "Physique articulée d'attelage avec remorque tandem de 4,2 m, visibilité rétroviseurs et limite à 80 km/h.",
    }

    vjson = {
        "id": vid,
        "license_category": "BE",
        "name": name_i18n,
        "description": desc_i18n,
        "model": "assets/vehicles/family_suv/model.glb",
        "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {
            "length_m": 4.66,
            "width_m": 1.89,
            "height_m": 1.64,
            "wheelbase_m": 2.87,
            "track_width_m": 1.62,
            "ground_clearance_m": 0.21,
            "mass_kg": 3150,
        },
        "hitch": {"supported": True, "pos": [0.0, 0.39, 2.48]},
        "trailer": {
            "enabled": True,
            "length_m": 4.20,
            "width_m": 2.02,
            "height_m": 2.15,
            "axle_offset_m": 3.35,
        },
        "cameras": {
            "chase": {"offset": [0.0, 2.85, 10.4], "look_at": [0.0, 1.15, 0.8]},
            "hood": {"pos": [0.0, 1.32, -0.54]},
            "cockpit": {"pos": [-0.36, 1.40, 0.16], "fov_deg": 68.0},
        },
        "physics": {
            "engine_power_kw": 150,
            "max_speed_kmh": 110,
            "max_steer_deg": 35.0,
            "accel_mps2": 3.35,
            "brake_mps2": 7.6,
            "drag_coeff": 0.44,
            "default_transmission": "auto",
            "supports_manual": True,
        },
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {vid}/vehicle.json (reuses family_suv/model.glb + procedural 3D tandem trailer)")

    return {
        "id": vid,
        "license_category": "BE",
        "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": "assets/vehicles/family_suv/model.glb",
        "name": name_i18n,
        "description": desc_i18n,
        "power_kw": 150,
        "length_m": 8.9,
        "mass_kg": 3150,
        "body_rgb": [0.58, 0.10, 0.15],
    }


def generate_city_scooter(out_root: Path, plate_png: bytes) -> dict:
    """Generate a sleek European 45 km/h urban scooter / moped (Category AM, AGPLv3 debadged)."""
    vid = "city_scooter_am"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)

    L = 1.88
    W = 0.72
    H = 1.14
    wr = 0.25
    tire_hw = 0.055
    wz_front = -0.64
    wz_rear = 0.62

    materials = [
        {"name": "body_paint", "pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.56, 0.78, 1.0], "metallicFactor": 0.52, "roughnessFactor": 0.20}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.11, 0.12, 0.14, 1.0], "metallicFactor": 0.15, "roughnessFactor": 0.65}},
        {"name": "tinted_glass", "pbrMetallicRoughness": {"baseColorFactor": [0.18, 0.28, 0.36, 0.44], "metallicFactor": 0.08, "roughnessFactor": 0.08}, "alphaMode": "BLEND"},
        {"name": "tire_rubber", "pbrMetallicRoughness": {"baseColorFactor": [0.09, 0.095, 0.10, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.88}},
        {"name": "alloy_chrome", "pbrMetallicRoughness": {"baseColorFactor": [0.86, 0.88, 0.91, 1.0], "metallicFactor": 0.90, "roughnessFactor": 0.16}},
        {"name": "headlight_lens", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.99, 1.00, 1.0], "metallicFactor": 0.08, "roughnessFactor": 0.08}},
        {"name": "taillight_red", "pbrMetallicRoughness": {"baseColorFactor": [0.88, 0.08, 0.08, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "blinker_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.58, 0.04, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.05, "roughnessFactor": 0.28}},
        {"name": "saddle_tan", "pbrMetallicRoughness": {"baseColorFactor": [0.22, 0.16, 0.12, 1.0], "metallicFactor": 0.02, "roughnessFactor": 0.78}},
    ]

    body_mb = MeshBuilder()
    trim_mb = MeshBuilder()
    chrome_mb = MeshBuilder()
    glass_mb = MeshBuilder()
    saddle_mb = MeshBuilder()
    hl_l, hl_r = MeshBuilder(), MeshBuilder()
    tl_l, tl_r = MeshBuilder(), MeshBuilder()
    bl_fl, bl_fr = MeshBuilder(), MeshBuilder()
    bl_rl, bl_rr = MeshBuilder(), MeshBuilder()

    # 1. Step-through floorboard & lower frame pan
    trim_mb.add_box(-0.22, 0.22, -0.34, 0.22, 0.30, 0.34)
    body_mb.add_beveled_prism(-0.24, 0.24, -0.36, 0.34, 0.20, -0.22, 0.22, -0.34, 0.34, 0.26)
    # 2. Curved European front leg-shield apron & front mudguard
    body_mb.add_beveled_prism(-0.24, 0.24, -0.60, -0.32, 0.26, -0.21, 0.21, -0.50, -0.26, 0.94)
    body_mb.add_beveled_prism(-0.11, 0.11, -0.86, -0.44, 0.44, -0.09, 0.09, -0.78, -0.46, 0.54)
    chrome_mb.add_box(-0.04, 0.36, -0.62, 0.04, 0.88, -0.54)  # front decorative tie
    # Fork stanchion & steering stem
    chrome_mb.add_box(-0.075, 0.26, -0.66, -0.045, 0.96, -0.58)
    chrome_mb.add_box(0.045, 0.26, -0.66, 0.075, 0.96, -0.58)
    # Handlebar nacelle, grips, mirrors & compact clear windscreen
    body_mb.add_beveled_prism(-0.16, 0.16, -0.52, -0.34, 0.92, -0.14, 0.14, -0.48, -0.34, 1.04)
    trim_mb.add_box(-0.34, 0.95, -0.44, 0.34, 1.01, -0.38)
    chrome_mb.add_box(-0.26, 1.00, -0.42, -0.24, 1.15, -0.40)
    chrome_mb.add_box(0.24, 1.00, -0.42, 0.26, 1.15, -0.40)
    trim_mb.add_box(-0.31, 1.12, -0.43, -0.21, 1.19, -0.39)
    trim_mb.add_box(0.21, 1.12, -0.43, 0.31, 1.19, -0.39)
    glass_mb.add_quad((-0.18, 1.03, -0.50), (0.18, 1.03, -0.50), (0.15, 1.24, -0.42), (-0.15, 1.24, -0.42))
    glass_mb.add_quad((0.18, 1.03, -0.50), (-0.18, 1.03, -0.50), (-0.15, 1.24, -0.42), (0.15, 1.24, -0.42))
    # 3. Sculpted rear body side cowls, engine casing, exhaust & rear grab rail
    body_mb.add_beveled_prism(-0.23, 0.23, 0.16, 0.84, 0.30, -0.20, 0.20, 0.12, 0.88, 0.74)
    saddle_mb.add_beveled_prism(-0.17, 0.17, 0.08, 0.78, 0.73, -0.15, 0.15, 0.12, 0.74, 0.84)
    chrome_mb.add_box(-0.17, 0.76, 0.76, 0.17, 0.80, 0.88)
    trim_mb.add_box(-0.14, 0.22, 0.34, 0.14, 0.40, 0.68)  # CVT drivetrain
    chrome_mb.add_cylinder_z(0.16, 0.30, 0.30, 0.80, 0.045, segs=12)  # exhaust silencer
    trim_mb.add_box(-0.08, 0.36, 0.78, 0.08, 0.56, 0.88)  # rear fender bracket

    # 4. Lights (round headlamp + rear lamp + blinkers)
    hl_l.add_box(-0.08, 0.94, -0.55, 0.00, 1.03, -0.49)
    hl_r.add_box(0.00, 0.94, -0.55, 0.08, 1.03, -0.49)
    bl_fl.add_box(-0.22, 0.78, -0.56, -0.14, 0.84, -0.50)
    bl_fr.add_box(0.14, 0.78, -0.56, 0.22, 0.84, -0.50)
    tl_l.add_box(-0.09, 0.62, 0.85, 0.00, 0.71, 0.90)
    tl_r.add_box(0.00, 0.62, 0.85, 0.09, 0.71, 0.90)
    bl_rl.add_box(-0.17, 0.62, 0.84, -0.10, 0.69, 0.89)
    bl_rr.add_box(0.10, 0.62, 0.84, 0.17, 0.69, 0.89)

    # 5. Rear EU plate
    badge_mb = MeshBuilder()
    badge_mb.add_quad((-0.09, 0.42, 0.895), (0.09, 0.42, 0.895), (0.09, 0.52, 0.895), (-0.09, 0.52, 0.895),
                      uv0=(0.0, 1.0), uv1=(1.0, 1.0), uv2=(1.0, 0.0), uv3=(0.0, 0.0))

    # 6. Centered scooter wheels
    wt_f, wb_f, wr_f, wc_f = build_wheel_meshes(wr, tire_hw, 1.0, "golf")
    wt_r, wb_r, wr_r, wc_r = build_wheel_meshes(wr, tire_hw * 1.15, 1.0, "golf")

    # 7. Handlebar cockpit & dash
    cockpit_mb = MeshBuilder()
    cockpit_mb.add_box(-0.16, 0.92, -0.46, 0.16, 1.03, -0.34)
    sw_mb = MeshBuilder()
    sw_mb.add_box(-0.34, -0.02, -0.02, 0.34, 0.02, 0.02)

    nodes_spec = [
        {"name": "chassis", "primitives": [(body_mb, 0), (trim_mb, 1), (chrome_mb, 4), (saddle_mb, 9), (glass_mb, 2)]},
        {"name": "bumper_badge", "primitives": [(badge_mb, 8)]},
        {"name": "wheel_fl", "translation": [0.0, wr, wz_front], "primitives": [(wt_f, 3), (wb_f, 1), (wr_f, 4), (wc_f, 1)]},
        {"name": "wheel_rl", "translation": [0.0, wr, wz_rear], "primitives": [(wt_r, 3), (wb_r, 1), (wr_r, 4), (wc_r, 1)]},
        {"name": "headlight_l", "primitives": [(hl_l, 5)]},
        {"name": "headlight_r", "primitives": [(hl_r, 5)]},
        {"name": "taillight_l", "primitives": [(tl_l, 6)]},
        {"name": "taillight_r", "primitives": [(tl_r, 6)]},
        {"name": "blinker_fl", "primitives": [(bl_fl, 7)]},
        {"name": "blinker_fr", "primitives": [(bl_fr, 7)]},
        {"name": "blinker_rl", "primitives": [(bl_rl, 7)]},
        {"name": "blinker_rr", "primitives": [(bl_rr, 7)]},
        {"name": "steering_wheel", "translation": [0.0, 0.98, -0.41], "primitives": [(sw_mb, 1)]},
        {"name": "cockpit_interior", "primitives": [(cockpit_mb, 1)]},
    ]

    glb_bytes = build_glb(materials, nodes_spec, [plate_png])
    glb_path = vdir / "model.glb"
    glb_path.write_bytes(glb_bytes)

    name_i18n = {
        "en": "Berlin Urban Scooter (45 km/h · AM)",
        "de": "Berlin Stadtroller (45 km/h · AM)",
        "ru": "Берлин Городской скутер (45 км/ч · AM)",
        "es": "Scooter Urbano Berlín (45 km/h · AM)",
        "fr": "Scooter Urbain Berlin (45 km/h · AM)",
    }
    desc_i18n = {
        "en": "Nimble European 50 cc / electric city moped capped at 45 km/h for Category AM.",
        "de": "Wendiger Kleinkraftroller bis 45 km/h für die Führerscheinklasse AM.",
        "ru": "Лёгкий городской мопед/скутер до 45 км/ч для категории AM.",
        "es": "Ciclomotor urbano ágil limitado a 45 km/h para la categoría AM.",
        "fr": "Cyclomoteur urbain agile limité à 45 km/h pour la catégorie AM.",
    }
    vjson = {
        "id": vid, "license_category": "AM", "name": name_i18n, "description": desc_i18n,
        "model": f"assets/vehicles/{vid}/model.glb", "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {"length_m": L, "width_m": W, "height_m": H, "wheelbase_m": 1.26, "track_width_m": 0.40, "ground_clearance_m": 0.16, "mass_kg": 108},
        "wheels": [
            {"node": "wheel_fl", "pos": [0.0, wr, wz_front], "radius_m": wr, "steerable": True, "driven": False},
            {"node": "wheel_rl", "pos": [0.0, wr, wz_rear], "radius_m": wr, "steerable": False, "driven": True},
        ],
        "cameras": {
            "chase": {"offset": [0.0, 1.45, 3.9], "look_at": [0.0, 0.85, -1.2]},
            "hood": {"pos": [0.0, 1.10, -0.35]},
            "cockpit": {"pos": [0.0, 1.32, 0.12], "fov_deg": 72.0},
        },
        "physics": {"engine_power_kw": 3.5, "max_speed_kmh": 45, "max_steer_deg": 40.0, "accel_mps2": 3.2, "brake_mps2": 8.0, "drag_coeff": 0.42, "default_transmission": "auto", "supports_manual": False},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {glb_path.name} ({vid}: {len(glb_bytes) // 1024} KiB) & vehicle.json")
    return {
        "id": vid, "license_category": "AM", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": f"assets/vehicles/{vid}/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 4, "length_m": L, "mass_kg": 108, "body_rgb": [0.10, 0.56, 0.78],
    }


def generate_sport_moto(out_root: Path, plate_png: bytes) -> dict:
    """Generate a German naked/sport motorcycle (Categories A1 / A2 / A, AGPLv3 debadged)."""
    vid = "sport_moto_a"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)

    L = 2.12
    W = 0.80
    H = 1.12
    wr = 0.31
    tire_hw = 0.068
    wz_front = -0.73
    wz_rear = 0.72

    materials = [
        {"name": "body_paint", "pbrMetallicRoughness": {"baseColorFactor": [0.76, 0.10, 0.12, 1.0], "metallicFactor": 0.62, "roughnessFactor": 0.18}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.11, 0.14, 1.0], "metallicFactor": 0.20, "roughnessFactor": 0.60}},
        {"name": "tinted_glass", "pbrMetallicRoughness": {"baseColorFactor": [0.12, 0.16, 0.22, 0.55], "metallicFactor": 0.10, "roughnessFactor": 0.08}, "alphaMode": "BLEND"},
        {"name": "tire_rubber", "pbrMetallicRoughness": {"baseColorFactor": [0.085, 0.09, 0.095, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.88}},
        {"name": "alloy_chrome", "pbrMetallicRoughness": {"baseColorFactor": [0.85, 0.87, 0.90, 1.0], "metallicFactor": 0.90, "roughnessFactor": 0.16}},
        {"name": "headlight_lens", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.99, 1.00, 1.0], "metallicFactor": 0.08, "roughnessFactor": 0.08}},
        {"name": "taillight_red", "pbrMetallicRoughness": {"baseColorFactor": [0.88, 0.08, 0.08, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "blinker_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.58, 0.04, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.05, "roughnessFactor": 0.28}},
        {"name": "gold_fork", "pbrMetallicRoughness": {"baseColorFactor": [0.82, 0.64, 0.20, 1.0], "metallicFactor": 0.85, "roughnessFactor": 0.22}},
    ]

    body_mb = MeshBuilder()
    trim_mb = MeshBuilder()
    chrome_mb = MeshBuilder()
    glass_mb = MeshBuilder()
    gold_mb = MeshBuilder()
    hl_l, hl_r = MeshBuilder(), MeshBuilder()
    tl_l, tl_r = MeshBuilder(), MeshBuilder()
    bl_fl, bl_fr = MeshBuilder(), MeshBuilder()
    bl_rl, bl_rr = MeshBuilder(), MeshBuilder()

    # 1. Engine block, radiator, trellis frame & rear swingarm
    trim_mb.add_box(-0.18, 0.28, -0.26, 0.18, 0.68, 0.26)
    chrome_mb.add_box(-0.19, 0.34, -0.18, 0.19, 0.52, 0.14)  # cylinder fins / crankcase
    trim_mb.add_box(-0.16, 0.38, -0.44, 0.16, 0.66, -0.34)  # radiator
    trim_mb.add_box(-0.13, 0.29, 0.22, -0.08, 0.37, 0.74)   # swingarm L
    trim_mb.add_box(0.08, 0.29, 0.22, 0.13, 0.37, 0.74)     # swingarm R
    # Brushed aluminum sport exhaust canister
    chrome_mb.add_cylinder_z(0.18, 0.42, 0.16, 0.78, 0.055, segs=14)
    # 2. Sculpted fuel tank & sharp sport tail cowl
    body_mb.add_beveled_prism(-0.22, 0.22, -0.38, 0.16, 0.66, -0.16, 0.16, -0.28, 0.12, 0.96)
    body_mb.add_beveled_prism(-0.24, 0.24, -0.46, -0.12, 0.56, -0.18, 0.18, -0.38, -0.10, 0.80)  # side shrouds
    trim_mb.add_beveled_prism(-0.15, 0.15, 0.12, 0.54, 0.72, -0.14, 0.14, 0.14, 0.52, 0.81)     # rider saddle
    body_mb.add_beveled_prism(-0.16, 0.16, 0.48, 0.94, 0.78, -0.11, 0.11, 0.52, 0.98, 0.92)     # upswept sport tail
    trim_mb.add_box(-0.07, 0.58, 0.88, 0.07, 0.80, 0.96)  # tail tidy plate holder
    # 3. USD gold forks, front fender, headlamp cowl, handlebars & mirrors
    gold_mb.add_beveled_prism(-0.11, -0.07, -0.75, -0.70, 0.31, -0.11, -0.07, -0.48, -0.42, 0.92)
    gold_mb.add_beveled_prism(0.07, 0.11, -0.75, -0.70, 0.31, 0.07, 0.11, -0.48, -0.42, 0.92)
    body_mb.add_beveled_prism(-0.09, 0.09, -0.92, -0.56, 0.56, -0.08, 0.08, -0.84, -0.58, 0.64)  # front fender
    body_mb.add_beveled_prism(-0.15, 0.15, -0.68, -0.44, 0.76, -0.12, 0.12, -0.56, -0.42, 0.98)  # headlamp mask
    glass_mb.add_quad((-0.12, 0.94, -0.58), (0.12, 0.94, -0.58), (0.09, 1.12, -0.46), (-0.09, 1.12, -0.46))
    trim_mb.add_box(-0.38, 0.90, -0.48, 0.38, 0.95, -0.42)  # wide naked handlebars
    chrome_mb.add_box(-0.28, 0.94, -0.46, -0.26, 1.08, -0.44)
    chrome_mb.add_box(0.26, 0.94, -0.46, 0.28, 1.08, -0.44)
    trim_mb.add_box(-0.34, 1.05, -0.47, -0.23, 1.11, -0.43)
    trim_mb.add_box(0.23, 1.05, -0.47, 0.34, 1.11, -0.43)

    # 4. Lights
    hl_l.add_box(-0.10, 0.80, -0.70, -0.01, 0.90, -0.64)
    hl_r.add_box(0.01, 0.80, -0.70, 0.10, 0.90, -0.64)
    bl_fl.add_box(-0.24, 0.82, -0.58, -0.16, 0.86, -0.53)
    bl_fr.add_box(0.16, 0.82, -0.58, 0.24, 0.86, -0.53)
    tl_l.add_box(-0.08, 0.83, 0.94, 0.00, 0.89, 0.99)
    tl_r.add_box(0.00, 0.83, 0.94, 0.08, 0.89, 0.99)
    bl_rl.add_box(-0.18, 0.72, 0.91, -0.10, 0.76, 0.95)
    bl_rr.add_box(0.10, 0.72, 0.91, 0.18, 0.76, 0.95)

    # 5. Rear EU plate
    badge_mb = MeshBuilder()
    badge_mb.add_quad((-0.10, 0.62, 0.97), (0.10, 0.62, 0.97), (0.10, 0.73, 0.97), (-0.10, 0.73, 0.97),
                      uv0=(0.0, 1.0), uv1=(1.0, 1.0), uv2=(1.0, 0.0), uv3=(0.0, 0.0))

    # 6. Wide motorcycle alloy wheels
    wt_f, wb_f, wr_f, wc_f = build_wheel_meshes(wr, tire_hw, 1.0, "bmw")
    wt_r, wb_r, wr_r, wc_r = build_wheel_meshes(wr, tire_hw * 1.38, 1.0, "bmw")

    cockpit_mb = MeshBuilder()
    cockpit_mb.add_box(-0.14, 0.88, -0.50, 0.14, 0.98, -0.38)
    sw_mb = MeshBuilder()
    sw_mb.add_box(-0.38, -0.02, -0.02, 0.38, 0.02, 0.02)

    nodes_spec = [
        {"name": "chassis", "primitives": [(body_mb, 0), (trim_mb, 1), (chrome_mb, 4), (gold_mb, 9), (glass_mb, 2)]},
        {"name": "bumper_badge", "primitives": [(badge_mb, 8)]},
        {"name": "wheel_fl", "translation": [0.0, wr, wz_front], "primitives": [(wt_f, 3), (wb_f, 1), (wr_f, 4), (wc_f, 1)]},
        {"name": "wheel_rl", "translation": [0.0, wr, wz_rear], "primitives": [(wt_r, 3), (wb_r, 1), (wr_r, 4), (wc_r, 1)]},
        {"name": "headlight_l", "primitives": [(hl_l, 5)]},
        {"name": "headlight_r", "primitives": [(hl_r, 5)]},
        {"name": "taillight_l", "primitives": [(tl_l, 6)]},
        {"name": "taillight_r", "primitives": [(tl_r, 6)]},
        {"name": "blinker_fl", "primitives": [(bl_fl, 7)]},
        {"name": "blinker_fr", "primitives": [(bl_fr, 7)]},
        {"name": "blinker_rl", "primitives": [(bl_rl, 7)]},
        {"name": "blinker_rr", "primitives": [(bl_rr, 7)]},
        {"name": "steering_wheel", "translation": [0.0, 0.93, -0.45], "primitives": [(sw_mb, 1)]},
        {"name": "cockpit_interior", "primitives": [(cockpit_mb, 1)]},
    ]

    glb_bytes = build_glb(materials, nodes_spec, [plate_png])
    glb_path = vdir / "model.glb"
    glb_path.write_bytes(glb_bytes)

    name_i18n = {
        "en": "Bavaria Naked Sport (A1 / A2 / A)",
        "de": "Bayern Naked-Bike (A1 / A2 / A)",
        "ru": "Бавария Нейкед-Спорт (A1 / A2 / A)",
        "es": "Moto Naked Baviera (A1 / A2 / A)",
        "fr": "Roadster Bavière (A1 / A2 / A)",
    }
    desc_i18n = {
        "en": "Agile German naked roadster motorcycle with USD forks and responsive acceleration.",
        "de": "Dynamisches deutsches Naked-Bike mit USD-Gabel und direktem Handling.",
        "ru": "Динамичный немецкий дорожный мотоцикл с перевёрнутой вилкой и резким разгоном.",
        "es": "Motocicleta naked alemana ágil con horquilla invertida y gran respuesta.",
        "fr": "Roadster allemand agile à fourche inversée et accélération vive.",
    }
    vjson = {
        "id": vid, "license_category": "A", "name": name_i18n, "description": desc_i18n,
        "model": f"assets/vehicles/{vid}/model.glb", "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {"length_m": L, "width_m": W, "height_m": H, "wheelbase_m": 1.45, "track_width_m": 0.45, "ground_clearance_m": 0.18, "mass_kg": 198},
        "wheels": [
            {"node": "wheel_fl", "pos": [0.0, wr, wz_front], "radius_m": wr, "steerable": True, "driven": False},
            {"node": "wheel_rl", "pos": [0.0, wr, wz_rear], "radius_m": wr, "steerable": False, "driven": True},
        ],
        "cameras": {
            "chase": {"offset": [0.0, 1.50, 4.3], "look_at": [0.0, 0.90, -1.5]},
            "hood": {"pos": [0.0, 1.06, -0.38]},
            "cockpit": {"pos": [0.0, 1.28, 0.14], "fov_deg": 72.0},
        },
        "physics": {"engine_power_kw": 62, "max_speed_kmh": 195, "max_steer_deg": 35.0, "accel_mps2": 6.8, "brake_mps2": 9.8, "drag_coeff": 0.38, "default_transmission": "auto", "supports_manual": True},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {glb_path.name} ({vid}: {len(glb_bytes) // 1024} KiB) & vehicle.json")
    return {
        "id": vid, "license_category": "A", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": f"assets/vehicles/{vid}/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 62, "length_m": L, "mass_kg": 198, "body_rgb": [0.76, 0.10, 0.12],
    }


def generate_box_truck_ce(out_root: Path) -> dict:
    """Create Category C1E/CE vehicle package (reuses box_truck_c/model.glb + heavy 6.2m freight trailer)."""
    vid = "box_truck_ce"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)
    name_i18n = {
        "en": "Munich Euro-6 Truck + Freight Trailer (C1E / CE)",
        "de": "München Euro-6 LKW + Anhänger (C1E / CE)",
        "ru": "Мюнхен Фургон + Грузовой прицеп (C1E / CE)",
        "es": "Camión Múnich + Remolque Pesado (C1E / CE)",
        "fr": "Camion Porteur + Remorque Lourde (C1E / CE)",
    }
    desc_i18n = {
        "en": "Heavy commercial distribution truck coupled to a 6.2 m tandem box trailer (C1E / CE).",
        "de": "Schwerer Verteiler-LKW mit 6,2-m-Tandem-Kofferanhänger (Klasse C1E / CE).",
        "ru": "Тяжёлый автопоезд: фургон 12 т с двухосным грузовым прицепом 6,2 м (C1E / CE).",
        "es": "Camión comercial con remolque tándem de 6,2 m para categorías C1E / CE.",
        "fr": "Camion porteur attelé à une remorque tandem de 6,2 m (catégories C1E / CE).",
    }
    vjson = {
        "id": vid, "license_category": "CE", "name": name_i18n, "description": desc_i18n,
        "model": "assets/vehicles/box_truck_c/model.glb", "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {"length_m": 7.6, "width_m": 2.48, "height_m": 3.32, "wheelbase_m": 4.3, "track_width_m": 2.13, "ground_clearance_m": 0.42, "mass_kg": 14800},
        "hitch": {"supported": True, "pos": [0.0, 0.62, 3.94]},
        "trailer": {"enabled": True, "length_m": 6.20, "width_m": 2.48, "height_m": 3.25, "axle_offset_m": 4.65},
        "cameras": {
            "chase": {"offset": [0.0, 4.10, 14.5], "look_at": [0.0, 1.85, 1.2]},
            "hood": {"pos": [0.0, 2.22, -3.55]},
            "cockpit": {"pos": [-0.68, 2.24, -2.85], "fov_deg": 70.0},
        },
        "physics": {"engine_power_kw": 265, "max_speed_kmh": 88, "max_steer_deg": 38.0, "accel_mps2": 2.05, "brake_mps2": 6.2, "drag_coeff": 0.68, "default_transmission": "auto", "supports_manual": True},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {vid}/vehicle.json (reuses box_truck_c/model.glb + 6.2m trailer)")
    return {
        "id": vid, "license_category": "CE", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": "assets/vehicles/box_truck_c/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 265, "length_m": 14.2, "mass_kg": 14800, "body_rgb": [0.10, 0.25, 0.44],
    }


def generate_city_bus(out_root: Path, plate_png: bytes) -> dict:
    """Generate a German 11.4m low-floor city transit bus (Category D1 / D, AGPLv3 debadged)."""
    vid = "city_bus_d"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)

    L = 11.40
    W = 2.55
    H = 3.12
    hl = L * 0.5
    hw = W * 0.5
    wr = 0.50
    tire_hw = 0.145
    wz_front = -2.95
    wz_rear = 2.90
    wx_f = hw - tire_hw - 0.04
    wx_r = hw - tire_hw - 0.05

    materials = [
        {"name": "bus_white", "pbrMetallicRoughness": {"baseColorFactor": [0.93, 0.95, 0.97, 1.0], "metallicFactor": 0.28, "roughnessFactor": 0.24}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.11, 0.13, 0.16, 1.0], "metallicFactor": 0.15, "roughnessFactor": 0.62}},
        {"name": "tinted_glass", "pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.18, 0.26, 0.58], "metallicFactor": 0.12, "roughnessFactor": 0.06}, "alphaMode": "BLEND"},
        {"name": "tire_rubber", "pbrMetallicRoughness": {"baseColorFactor": [0.09, 0.095, 0.10, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.88}},
        {"name": "alloy_chrome", "pbrMetallicRoughness": {"baseColorFactor": [0.85, 0.87, 0.90, 1.0], "metallicFactor": 0.88, "roughnessFactor": 0.18}},
        {"name": "headlight_lens", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.99, 1.00, 1.0], "metallicFactor": 0.08, "roughnessFactor": 0.08}},
        {"name": "taillight_red", "pbrMetallicRoughness": {"baseColorFactor": [0.88, 0.08, 0.08, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "blinker_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.58, 0.04, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.05, "roughnessFactor": 0.28}},
        {"name": "livery_blue", "pbrMetallicRoughness": {"baseColorFactor": [0.06, 0.42, 0.78, 1.0], "metallicFactor": 0.44, "roughnessFactor": 0.24}},
        {"name": "led_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.72, 0.10, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.20}},
    ]

    body_mb = MeshBuilder()
    trim_mb = MeshBuilder()
    chrome_mb = MeshBuilder()
    glass_mb = MeshBuilder()
    blue_mb = MeshBuilder()
    amber_mb = MeshBuilder()
    hl_l, hl_r = MeshBuilder(), MeshBuilder()
    tl_l, tl_r = MeshBuilder(), MeshBuilder()
    bl_fl, bl_fr = MeshBuilder(), MeshBuilder()
    bl_rl, bl_rr = MeshBuilder(), MeshBuilder()

    # 1. Lower skirt, cobalt livery belt & body shell
    trim_mb.add_box(-hw + 0.04, 0.34, -hl + 0.08, hw - 0.04, 0.48, hl - 0.08)
    blue_mb.add_box(-hw, 0.46, -hl + 0.04, hw, 1.18, hl - 0.04)
    # Upper body pillar shell & roof header
    body_mb.add_beveled_prism(-hw, hw, -hl + 0.08, hl - 0.04, 2.54, -hw + 0.08, hw - 0.08, -hl + 0.22, hl - 0.12, 2.94)
    # Corner & window structural pillars
    for pz in (-hl + 0.12, -4.15, -2.05, -0.15, 1.65, 3.65, hl - 0.28):
        trim_mb.add_box(-hw + 0.01, 1.18, pz - 0.08, -hw + 0.09, 2.56, pz + 0.08)
        trim_mb.add_box(hw - 0.09, 1.18, pz - 0.08, hw - 0.01, 2.56, pz + 0.08)
    # Rear solid engine bulkhead wall
    body_mb.add_box(-hw, 1.16, hl - 0.32, hw, 2.58, hl)
    trim_mb.add_box(-0.95, 1.24, hl - 0.02, 0.95, 1.88, hl + 0.02)  # engine ventilation louver
    # Rooftop HVAC air-conditioning pod
    body_mb.add_beveled_prism(-0.88, 0.88, -2.20, 1.90, 2.92, -0.76, 0.76, -1.95, 1.68, 3.16)
    trim_mb.add_box(-0.74, 2.94, -1.80, 0.74, 3.12, 1.55)
    # Front LED destination matrix bar above windshield
    trim_mb.add_box(-0.98, 2.48, -hl + 0.01, 0.98, 2.78, -hl + 0.16)
    amber_mb.add_box(-0.82, 2.56, -hl - 0.005, 0.82, 2.70, -hl + 0.02)
    # Extended transit bus front mirrors ("rabbit-ear" arms)
    for sgn in (-1.0, 1.0):
        trim_mb.add_box(sgn * (hw - 0.04), 2.38, -hl - 0.18, sgn * (hw + 0.20), 2.44, -hl + 0.12)
        trim_mb.add_box(sgn * (hw + 0.14), 1.88, -hl - 0.24, sgn * (hw + 0.24), 2.42, -hl - 0.10)

    # 2. Panoramic wrap-around glass (windshield + left/right side windows + double doors)
    glass_mb.add_quad((-hw + 0.10, 1.18, -hl + 0.03), (hw - 0.10, 1.18, -hl + 0.03),
                      (hw - 0.10, 2.48, -hl + 0.08), (-hw + 0.10, 2.48, -hl + 0.08))
    for sgn in (-1.0, 1.0):
        gx = sgn * (hw - 0.02)
        if sgn < 0:
            glass_mb.add_quad((gx, 1.18, hl - 0.30), (gx, 1.18, -hl + 0.18), (gx, 2.54, -hl + 0.20), (gx, 2.54, hl - 0.30))
        else:
            glass_mb.add_quad((gx, 1.18, -hl + 0.18), (gx, 1.18, hl - 0.30), (gx, 2.54, hl - 0.30), (gx, 2.54, -hl + 0.20))

    # 3. Lights
    hl_l.add_box(-1.12, 0.62, -hl - 0.01, -0.74, 0.82, -hl + 0.05)
    hl_r.add_box(0.74, 0.62, -hl - 0.01, 1.12, 0.82, -hl + 0.05)
    bl_fl.add_box(-1.24, 0.62, -hl - 0.01, -1.12, 0.82, -hl + 0.08)
    bl_fr.add_box(1.12, 0.62, -hl - 0.01, 1.24, 0.82, -hl + 0.08)
    tl_l.add_box(-1.18, 0.72, hl, -0.96, 1.22, hl + 0.05)
    tl_r.add_box(0.96, 0.72, hl, 1.18, 1.22, hl + 0.05)
    bl_rl.add_box(-1.25, 0.72, hl, -1.18, 1.02, hl + 0.05)
    bl_rr.add_box(1.18, 0.72, hl, 1.25, 1.02, hl + 0.05)

    # 4. Rear EU plate
    badge_mb = MeshBuilder()
    badge_mb.add_quad((-0.62, 0.56, hl + 0.03), (0.62, 0.56, hl + 0.03), (0.62, 0.84, hl + 0.03), (-0.62, 0.84, hl + 0.03),
                      uv0=(0.0, 1.0), uv1=(1.0, 1.0), uv2=(1.0, 0.0), uv3=(0.0, 0.0))

    # 5. Commercial bus wheels
    wt_fl, wb_fl, wr_fl, wc_fl = build_wheel_meshes(wr, tire_hw, -1.0, "golf")
    wt_fr, wb_fr, wr_fr, wc_fr = build_wheel_meshes(wr, tire_hw, 1.0, "golf")
    wt_rl, wb_rl, wr_rl, wc_rl = build_wheel_meshes(wr, tire_hw * 1.45, -1.0, "golf")
    wt_rr, wb_rr, wr_rr, wc_rr = build_wheel_meshes(wr, tire_hw * 1.45, 1.0, "golf")

    # 6. Driver cab & steering wheel
    sw_rim, sw_acc = build_steering_wheel()
    cockpit_mb = MeshBuilder()
    cockpit_mb.add_box(-hw + 0.14, 1.16, -hl + 0.16, hw - 0.14, 1.46, -hl + 0.76)

    nodes_spec = [
        {"name": "chassis", "primitives": [(body_mb, 0), (trim_mb, 1), (chrome_mb, 4), (blue_mb, 9), (amber_mb, 10), (glass_mb, 2)]},
        {"name": "bumper_badge", "primitives": [(badge_mb, 8)]},
        {"name": "wheel_fl", "translation": [-wx_f, wr, wz_front], "primitives": [(wt_fl, 3), (wb_fl, 1), (wr_fl, 4), (wc_fl, 1)]},
        {"name": "wheel_fr", "translation": [wx_f, wr, wz_front], "primitives": [(wt_fr, 3), (wb_fr, 1), (wr_fr, 4), (wc_fr, 1)]},
        {"name": "wheel_rl", "translation": [-wx_r, wr, wz_rear], "primitives": [(wt_rl, 3), (wb_rl, 1), (wr_rl, 4), (wc_rl, 1)]},
        {"name": "wheel_rr", "translation": [wx_r, wr, wz_rear], "primitives": [(wt_rr, 3), (wb_rr, 1), (wr_rr, 4), (wc_rr, 1)]},
        {"name": "headlight_l", "primitives": [(hl_l, 5)]},
        {"name": "headlight_r", "primitives": [(hl_r, 5)]},
        {"name": "taillight_l", "primitives": [(tl_l, 6)]},
        {"name": "taillight_r", "primitives": [(tl_r, 6)]},
        {"name": "blinker_fl", "primitives": [(bl_fl, 7)]},
        {"name": "blinker_fr", "primitives": [(bl_fr, 7)]},
        {"name": "blinker_rl", "primitives": [(bl_rl, 7)]},
        {"name": "blinker_rr", "primitives": [(bl_rr, 7)]},
        {"name": "steering_wheel", "translation": [-0.74, 1.62, -hl + 0.78], "primitives": [(sw_rim, 1), (sw_acc, 4)]},
        {"name": "cockpit_interior", "primitives": [(cockpit_mb, 1)]},
    ]

    glb_bytes = build_glb(materials, nodes_spec, [plate_png])
    glb_path = vdir / "model.glb"
    glb_path.write_bytes(glb_bytes)

    name_i18n = {
        "en": "Hesse City Low-Floor Bus (11.4m · D1 / D)",
        "de": "Hessen Niederflur-Stadtbus (11,4 m · D1 / D)",
        "ru": "Гессен Низкопольный автобус (11,4 м · D1 / D)",
        "es": "Autobús Urbano Hesse (11,4 m · D1 / D)",
        "fr": "Bus Urbain Plancher Bas (11,4 m · D1 / D)",
    }
    desc_i18n = {
        "en": "Modern 11.4 m German city transit bus with panoramic glazing and long 5.85 m wheelbase.",
        "de": "Moderner 11,4-m-Linienbus mit Panoramaverglasung und langem 5,85-m-Radstand.",
        "ru": "Современный немецкий городской автобус 11,4 м с панорамным остеклением и длинной базой.",
        "es": "Autobús urbano alemán de 11,4 m con grandes ventanas panorámicas.",
        "fr": "Autobus urbain allemand de 11,4 m à vitrage panoramique et empattement long.",
    }
    vjson = {
        "id": vid, "license_category": "D", "name": name_i18n, "description": desc_i18n,
        "model": f"assets/vehicles/{vid}/model.glb", "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {"length_m": L, "width_m": W, "height_m": H, "wheelbase_m": 5.85, "track_width_m": round(wx_f * 2.0, 2), "ground_clearance_m": 0.34, "mass_kg": 12800},
        "wheels": [
            {"node": "wheel_fl", "pos": [round(-wx_f, 3), wr, wz_front], "radius_m": wr, "steerable": True, "driven": False},
            {"node": "wheel_fr", "pos": [round(wx_f, 3), wr, wz_front], "radius_m": wr, "steerable": True, "driven": False},
            {"node": "wheel_rl", "pos": [round(-wx_r, 3), wr, wz_rear], "radius_m": wr, "steerable": False, "driven": True},
            {"node": "wheel_rr", "pos": [round(wx_r, 3), wr, wz_rear], "radius_m": wr, "steerable": False, "driven": True},
        ],
        "hitch": {"supported": True, "pos": [0.0, 0.56, round(hl + 0.14, 2)]},
        "cameras": {
            "chase": {"offset": [0.0, 3.85, 13.8], "look_at": [0.0, 1.85, -2.5]},
            "hood": {"pos": [0.0, 2.05, -5.50]},
            "cockpit": {"pos": [-0.74, 2.05, -4.80], "fov_deg": 72.0},
        },
        "physics": {"engine_power_kw": 220, "max_speed_kmh": 100, "max_steer_deg": 42.0, "accel_mps2": 2.25, "brake_mps2": 6.6, "drag_coeff": 0.58, "default_transmission": "auto", "supports_manual": False},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {glb_path.name} ({vid}: {len(glb_bytes) // 1024} KiB) & vehicle.json")
    return {
        "id": vid, "license_category": "D", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": f"assets/vehicles/{vid}/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 220, "length_m": L, "mass_kg": 12800, "body_rgb": [0.06, 0.42, 0.78],
    }


def generate_city_bus_de(out_root: Path) -> dict:
    """Create Category D1E/DE vehicle package (reuses city_bus_d/model.glb + 3.8m luggage trailer)."""
    vid = "city_bus_de"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)
    name_i18n = {
        "en": "Hesse Bus + Luggage Trailer (D1E / DE)",
        "de": "Hessen Bus + Gepäckanhänger (D1E / DE)",
        "ru": "Гессен Автобус + Багажный прицеп (D1E / DE)",
        "es": "Autobús Hesse + Remolque (D1E / DE)",
        "fr": "Bus Hesse + Remorque Bagages (D1E / DE)",
    }
    desc_i18n = {
        "en": "11.4 m city/touring bus coupled with an articulated 3.8 m tandem luggage trailer (D1E / DE).",
        "de": "11,4-m-Bus mit 3,8-m-Gepäckanhänger (Klasse D1E / DE, StVO-Limit 80 km/h).",
        "ru": "Автобус 11,4 м с двухосным багажным прицепом 3,8 м (D1E / DE, лимит 80 км/ч).",
        "es": "Autobús de 11,4 m con remolque de equipaje de 3,8 m (D1E / DE).",
        "fr": "Autobus de 11,4 m attelé à une remorque à bagages de 3,8 m (D1E / DE).",
    }
    vjson = {
        "id": vid, "license_category": "DE", "name": name_i18n, "description": desc_i18n,
        "model": "assets/vehicles/city_bus_d/model.glb", "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {"length_m": 11.4, "width_m": 2.55, "height_m": 3.12, "wheelbase_m": 5.85, "track_width_m": 2.18, "ground_clearance_m": 0.34, "mass_kg": 15200},
        "hitch": {"supported": True, "pos": [0.0, 0.56, 5.84]},
        "trailer": {"enabled": True, "length_m": 3.80, "width_m": 2.15, "height_m": 2.05, "axle_offset_m": 3.05},
        "cameras": {
            "chase": {"offset": [0.0, 4.20, 16.5], "look_at": [0.0, 1.85, 0.6]},
            "hood": {"pos": [0.0, 2.05, -5.50]},
            "cockpit": {"pos": [-0.74, 2.05, -4.80], "fov_deg": 72.0},
        },
        "physics": {"engine_power_kw": 240, "max_speed_kmh": 85, "max_steer_deg": 42.0, "accel_mps2": 2.0, "brake_mps2": 6.2, "drag_coeff": 0.62, "default_transmission": "auto", "supports_manual": False},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {vid}/vehicle.json (reuses city_bus_d/model.glb + 3.8m trailer)")
    return {
        "id": vid, "license_category": "DE", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": "assets/vehicles/city_bus_d/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 240, "length_m": 15.6, "mass_kg": 15200, "body_rgb": [0.06, 0.42, 0.78],
    }


def generate_farm_tractor(out_root: Path, plate_png: bytes) -> dict:
    """Generate a German emerald-green agricultural tractor (Category L, AGPLv3 debadged)."""
    vid = "farm_tractor_l"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)

    L = 4.65
    W = 2.42
    H = 2.98
    wr_f = 0.52
    wr_r = 0.80
    tire_hw_f = 0.17
    tire_hw_r = 0.24
    wz_front = -1.48
    wz_rear = 1.30
    wx_f = 0.94
    wx_r = 0.97

    materials = [
        {"name": "tractor_green", "pbrMetallicRoughness": {"baseColorFactor": [0.12, 0.48, 0.16, 1.0], "metallicFactor": 0.42, "roughnessFactor": 0.26}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.12, 0.13, 0.15, 1.0], "metallicFactor": 0.22, "roughnessFactor": 0.62}},
        {"name": "tinted_glass", "pbrMetallicRoughness": {"baseColorFactor": [0.14, 0.24, 0.30, 0.48], "metallicFactor": 0.10, "roughnessFactor": 0.08}, "alphaMode": "BLEND"},
        {"name": "tire_rubber", "pbrMetallicRoughness": {"baseColorFactor": [0.09, 0.095, 0.10, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.90}},
        {"name": "rim_red", "pbrMetallicRoughness": {"baseColorFactor": [0.78, 0.12, 0.10, 1.0], "metallicFactor": 0.35, "roughnessFactor": 0.30}},
        {"name": "headlight_lens", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.99, 1.00, 1.0], "metallicFactor": 0.08, "roughnessFactor": 0.08}},
        {"name": "taillight_red", "pbrMetallicRoughness": {"baseColorFactor": [0.88, 0.08, 0.08, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "blinker_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.58, 0.04, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.05, "roughnessFactor": 0.28}},
        {"name": "alloy_chrome", "pbrMetallicRoughness": {"baseColorFactor": [0.82, 0.85, 0.88, 1.0], "metallicFactor": 0.88, "roughnessFactor": 0.20}},
    ]

    green_mb = MeshBuilder()
    trim_mb = MeshBuilder()
    chrome_mb = MeshBuilder()
    glass_mb = MeshBuilder()
    amber_mb = MeshBuilder()
    hl_l, hl_r = MeshBuilder(), MeshBuilder()
    tl_l, tl_r = MeshBuilder(), MeshBuilder()
    bl_fl, bl_fr = MeshBuilder(), MeshBuilder()
    bl_rl, bl_rr = MeshBuilder(), MeshBuilder()

    # 1. Heavy cast-iron tractor chassis, front ballast weight & axles
    trim_mb.add_box(-0.44, 0.62, -2.18, 0.44, 1.12, 1.98)
    trim_mb.add_box(-0.48, 0.66, -2.32, 0.48, 1.04, -2.14)  # front counterweight block
    trim_mb.add_box(-wx_f, 0.46, wz_front - 0.10, wx_f, 0.60, wz_front + 0.10)  # front axle
    trim_mb.add_box(-wx_r, 0.72, wz_rear - 0.14, wx_r, 0.90, wz_rear + 0.14)    # rear axle
    # 2. Tapered green diesel engine hood & side radiator louvers
    green_mb.add_beveled_prism(-0.48, 0.48, -2.12, -0.05, 1.10, -0.38, 0.38, -2.04, -0.05, 1.88)
    trim_mb.add_box(-0.40, 1.16, -2.15, 0.40, 1.72, -2.06)  # front grille
    for sgn in (-1.0, 1.0):
        trim_mb.add_box(sgn * 0.44, 1.24, -1.85, sgn * 0.47, 1.66, -0.55)  # side vents
        # Wide wrap-around rear fenders over big tractor tires
        green_mb.add_box(sgn * 0.68, 1.66, 0.45, sgn * 1.22, 1.78, 2.02)
        trim_mb.add_box(sgn * 0.68, 1.02, 1.96, sgn * 1.22, 1.72, 2.06)
        # Boarding steps
        trim_mb.add_box(sgn * 0.56, 0.56, -0.10, sgn * 0.88, 0.62, 0.32)
        trim_mb.add_box(sgn * 0.56, 0.88, -0.10, sgn * 0.88, 0.94, 0.32)
    # Vertical chrome exhaust stack (right A-pillar)
    trim_mb.add_box(0.50, 1.12, -0.26, 0.62, 2.05, -0.14)
    chrome_mb.add_box(0.52, 2.05, -0.24, 0.60, 2.84, -0.16)
    # 3. Tall panoramic 4-post ROPS safety cab + roof + amber beacon
    trim_mb.add_box(-0.72, 1.14, -0.06, 0.72, 1.68, 1.66)
    for px in (-0.68, 0.60):
        for pz in (-0.04, 1.54):
            trim_mb.add_box(px, 1.68, pz, px + 0.08, 2.74, pz + 0.08)
    green_mb.add_beveled_prism(-0.82, 0.82, -0.18, 1.78, 2.72, -0.72, 0.72, -0.10, 1.70, 2.94)
    amber_mb.add_box(-0.08, 2.94, 0.05, 0.08, 3.10, 0.21)  # roof warning beacon (Rundumleuchte)
    # Panoramic cab windows
    glass_mb.add_quad((-0.64, 1.68, -0.02), (0.64, 1.68, -0.02), (0.64, 2.70, -0.02), (-0.64, 2.70, -0.02))
    glass_mb.add_quad((0.64, 1.68, 1.62), (-0.64, 1.68, 1.62), (-0.64, 2.70, 1.62), (0.64, 2.70, 1.62))
    glass_mb.add_quad((-0.68, 1.68, 1.56), (-0.68, 1.68, 0.02), (-0.68, 2.70, 0.02), (-0.68, 2.70, 1.56))
    glass_mb.add_quad((0.68, 1.68, 0.02), (0.68, 1.68, 1.56), (0.68, 2.70, 1.56), (0.68, 2.70, 0.02))
    # Rear 3-point hitch arms
    trim_mb.add_box(-0.42, 0.56, 1.92, -0.32, 0.66, 2.34)
    trim_mb.add_box(0.32, 0.56, 1.92, 0.42, 0.66, 2.34)
    chrome_mb.add_box(-0.04, 0.96, 1.92, 0.04, 1.04, 2.28)

    # 4. Lights
    hl_l.add_box(-0.34, 1.38, -2.18, -0.14, 1.56, -2.11)
    hl_r.add_box(0.14, 1.38, -2.18, 0.34, 1.56, -2.11)
    bl_fl.add_box(-0.84, 1.72, -0.12, -0.72, 1.84, -0.04)
    bl_fr.add_box(0.72, 1.72, -0.12, 0.84, 1.84, -0.04)
    tl_l.add_box(-1.12, 1.54, 2.02, -0.92, 1.66, 2.08)
    tl_r.add_box(0.92, 1.54, 2.02, 1.12, 1.66, 2.08)
    bl_rl.add_box(-1.20, 1.54, 2.02, -1.12, 1.66, 2.08)
    bl_rr.add_box(1.12, 1.54, 2.02, 1.20, 1.66, 2.08)

    # 5. Rear EU plate
    badge_mb = MeshBuilder()
    badge_mb.add_quad((-0.34, 2.74, 1.78), (0.34, 2.74, 1.78), (0.34, 2.92, 1.78), (-0.34, 2.92, 1.78),
                      uv0=(0.0, 1.0), uv1=(1.0, 1.0), uv2=(1.0, 0.0), uv3=(0.0, 0.0))

    # 6. Iconic oversized rear wheels & smaller steerable front wheels with red agricultural rims
    wt_fl, wb_fl, wr_fl, wc_fl = build_wheel_meshes(wr_f, tire_hw_f, -1.0, "suv")
    wt_fr, wb_fr, wr_fr, wc_fr = build_wheel_meshes(wr_f, tire_hw_f, 1.0, "suv")
    wt_rl, wb_rl, wr_rl, wc_rl = build_wheel_meshes(wr_r, tire_hw_r, -1.0, "suv")
    wt_rr, wb_rr, wr_rr, wc_rr = build_wheel_meshes(wr_r, tire_hw_r, 1.0, "suv")

    # 7. Cab interior & steering wheel
    sw_rim, sw_acc = build_steering_wheel()
    cockpit_mb = MeshBuilder()
    cockpit_mb.add_box(-0.58, 1.48, 0.06, 0.58, 1.76, 0.44)

    nodes_spec = [
        {"name": "chassis", "primitives": [(green_mb, 0), (trim_mb, 1), (chrome_mb, 9), (amber_mb, 7), (glass_mb, 2)]},
        {"name": "bumper_badge", "primitives": [(badge_mb, 8)]},
        {"name": "wheel_fl", "translation": [-wx_f, wr_f, wz_front], "primitives": [(wt_fl, 3), (wb_fl, 1), (wr_fl, 4), (wc_fl, 1)]},
        {"name": "wheel_fr", "translation": [wx_f, wr_f, wz_front], "primitives": [(wt_fr, 3), (wb_fr, 1), (wr_fr, 4), (wc_fr, 1)]},
        {"name": "wheel_rl", "translation": [-wx_r, wr_r, wz_rear], "primitives": [(wt_rl, 3), (wb_rl, 1), (wr_rl, 4), (wc_rl, 1)]},
        {"name": "wheel_rr", "translation": [wx_r, wr_r, wz_rear], "primitives": [(wt_rr, 3), (wb_rr, 1), (wr_rr, 4), (wc_rr, 1)]},
        {"name": "headlight_l", "primitives": [(hl_l, 5)]},
        {"name": "headlight_r", "primitives": [(hl_r, 5)]},
        {"name": "taillight_l", "primitives": [(tl_l, 6)]},
        {"name": "taillight_r", "primitives": [(tl_r, 6)]},
        {"name": "blinker_fl", "primitives": [(bl_fl, 7)]},
        {"name": "blinker_fr", "primitives": [(bl_fr, 7)]},
        {"name": "blinker_rl", "primitives": [(bl_rl, 7)]},
        {"name": "blinker_rr", "primitives": [(bl_rr, 7)]},
        {"name": "steering_wheel", "translation": [0.0, 1.94, 0.34], "primitives": [(sw_rim, 1), (sw_acc, 9)]},
        {"name": "cockpit_interior", "primitives": [(cockpit_mb, 1)]},
    ]

    glb_bytes = build_glb(materials, nodes_spec, [plate_png])
    glb_path = vdir / "model.glb"
    glb_path.write_bytes(glb_bytes)

    name_i18n = {
        "en": "Allgäu Agro Tractor (40 km/h · L)",
        "de": "Allgäu Agrar-Traktor (40 km/h · L)",
        "ru": "Альгой Трактор (40 км/ч · L)",
        "es": "Tractor Agrícola Allgäu (40 km/h · L)",
        "fr": "Tracteur Agricole Allgäu (40 km/h · L)",
    }
    desc_i18n = {
        "en": "Heavy-torque German agricultural tractor with panoramic ROPS cab and 40 km/h Category L cap.",
        "de": "Drehmomentstarker deutscher Agrar-Traktor mit Panoramakabine (Klasse L bis 40 km/h).",
        "ru": "Тяговитый немецкий сельскохозяйственный трактор с высокой кабиной (категория L до 40 км/ч).",
        "es": "Tractor agrícola alemán con cabina panorámica limitado a 40 km/h (categoría L).",
        "fr": "Tracteur agricole allemand à cabine panoramique limité à 40 km/h (catégorie L).",
    }
    vjson = {
        "id": vid, "license_category": "LT", "name": name_i18n, "description": desc_i18n,
        "model": f"assets/vehicles/{vid}/model.glb", "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {"length_m": L, "width_m": W, "height_m": H, "wheelbase_m": 2.78, "track_width_m": 1.90, "ground_clearance_m": 0.48, "mass_kg": 6400},
        "wheels": [
            {"node": "wheel_fl", "pos": [-wx_f, wr_f, wz_front], "radius_m": wr_f, "steerable": True, "driven": True},
            {"node": "wheel_fr", "pos": [wx_f, wr_f, wz_front], "radius_m": wr_f, "steerable": True, "driven": True},
            {"node": "wheel_rl", "pos": [-wx_r, wr_r, wz_rear], "radius_m": wr_r, "steerable": False, "driven": True},
            {"node": "wheel_rr", "pos": [wx_r, wr_r, wz_rear], "radius_m": wr_r, "steerable": False, "driven": True},
        ],
        "hitch": {"supported": True, "pos": [0.0, 0.62, 2.38]},
        "cameras": {
            "chase": {"offset": [0.0, 3.30, 8.2], "look_at": [0.0, 1.65, -1.6]},
            "hood": {"pos": [0.0, 2.12, -0.45]},
            "cockpit": {"pos": [0.0, 2.30, 0.72], "fov_deg": 72.0},
        },
        "physics": {"engine_power_kw": 118, "max_speed_kmh": 40, "max_steer_deg": 45.0, "accel_mps2": 2.6, "brake_mps2": 6.5, "drag_coeff": 0.78, "default_transmission": "auto", "supports_manual": True},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {glb_path.name} ({vid}: {len(glb_bytes) // 1024} KiB) & vehicle.json")
    return {
        "id": vid, "license_category": "LT", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": f"assets/vehicles/{vid}/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 118, "length_m": L, "mass_kg": 6400, "body_rgb": [0.12, 0.48, 0.16],
    }


def generate_farm_tractor_t(out_root: Path) -> dict:
    """Create Category T vehicle package (reuses farm_tractor_l/model.glb + 5.2m tandem farm trailer, 60 km/h)."""
    vid = "farm_tractor_t"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)
    name_i18n = {
        "en": "Allgäu Heavy Tractor + Farm Trailer (60 km/h · T)",
        "de": "Allgäu Großtraktor + Agraranhänger (60 km/h · T)",
        "ru": "Альгой Трактор + Прицеп (60 км/ч · T)",
        "es": "Tractor Pesado + Remolque Agrícola (60 km/h · T)",
        "fr": "Tracteur Lourd + Remorque Agricole (60 km/h · T)",
    }
    desc_i18n = {
        "en": "High-speed 60 km/h agricultural tractor with articulated 5.2 m tandem trailer (Category T).",
        "de": "Schnelllaufender 60-km/h-Traktor mit 5,2-m-Tandemanhänger für Klasse T.",
        "ru": "Скоростной трактор (до 60 км/ч) с двухосным сельскохозяйственным прицепом 5,2 м (категория T).",
        "es": "Tractor rápido de 60 km/h con remolque agrícola tándem de 5,2 m (categoría T).",
        "fr": "Tracteur rapide 60 km/h avec remorque agricole tandem de 5,2 m (catégorie T).",
    }
    vjson = {
        "id": vid, "license_category": "LT", "name": name_i18n, "description": desc_i18n,
        "model": "assets/vehicles/farm_tractor_l/model.glb", "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {"length_m": 4.65, "width_m": 2.42, "height_m": 2.98, "wheelbase_m": 2.78, "track_width_m": 1.90, "ground_clearance_m": 0.48, "mass_kg": 11200},
        "hitch": {"supported": True, "pos": [0.0, 0.62, 2.38]},
        "trailer": {"enabled": True, "length_m": 5.20, "width_m": 2.32, "height_m": 2.38, "axle_offset_m": 3.95},
        "cameras": {
            "chase": {"offset": [0.0, 3.65, 11.8], "look_at": [0.0, 1.65, 0.8]},
            "hood": {"pos": [0.0, 2.12, -0.45]},
            "cockpit": {"pos": [0.0, 2.30, 0.72], "fov_deg": 72.0},
        },
        "physics": {"engine_power_kw": 165, "max_speed_kmh": 60, "max_steer_deg": 45.0, "accel_mps2": 2.3, "brake_mps2": 6.0, "drag_coeff": 0.82, "default_transmission": "auto", "supports_manual": True},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {vid}/vehicle.json (reuses farm_tractor_l/model.glb + 5.2m farm trailer)")
    return {
        "id": vid, "license_category": "LT", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": "assets/vehicles/farm_tractor_l/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 165, "length_m": 10.2, "mass_kg": 11200, "body_rgb": [0.12, 0.48, 0.16],
    }


def main() -> None:
    out_root = Path(__file__).resolve().parents[2] / "assets" / "vehicles"
    out_root.mkdir(parents=True, exist_ok=True)
    plate_png = make_bumper_plate_png("maureranton.com")

    catalog = {"schema_version": 1, "vehicles": []}
    catalog["vehicles"].append(generate_city_scooter(out_root, plate_png))
    catalog["vehicles"].append(generate_sport_moto(out_root, plate_png))
    for spec in VEHICLES:
        generate_vehicle(spec, out_root, plate_png)
        catalog["vehicles"].append({
            "id": spec["id"],
            "license_category": spec["license_category"],
            "config": f"assets/vehicles/{spec['id']}/vehicle.json",
            "model": f"assets/vehicles/{spec['id']}/model.glb",
            "name": spec["name"],
            "description": spec["desc"],
            "power_kw": spec["power_kw"],
            "length_m": spec["length"],
            "mass_kg": spec["mass_kg"],
            "body_rgb": spec["body_rgb"],
        })

    catalog["vehicles"].append(generate_suv_trailer(out_root))
    catalog["vehicles"].append(generate_box_truck(out_root, plate_png))
    catalog["vehicles"].append(generate_box_truck_ce(out_root))
    catalog["vehicles"].append(generate_city_bus(out_root, plate_png))
    catalog["vehicles"].append(generate_city_bus_de(out_root))
    catalog["vehicles"].append(generate_farm_tractor(out_root, plate_png))
    catalog["vehicles"].append(generate_farm_tractor_t(out_root))

    (out_root / "catalog.json").write_text(json.dumps(catalog, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Wrote {out_root / 'catalog.json'}")


if __name__ == "__main__":
    main()

