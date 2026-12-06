#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Generate 3 replaceable FOSS Category B vehicle packages (.glb + vehicle.json).

Each .glb includes:
- Sculpted chassis, cabin greenhouse, bumpers, mirrors, and grille
- Crisp high-contrast rear bumper plate with large readable "maureranton.com"
- Animated named wheel nodes (wheel_fl, wheel_fr, wheel_rl, wheel_rr)
- Named light nodes (headlight_l/r, taillight_l/r, blinker_fl/fr/rl/rr)
- Interior steering_wheel node for cockpit camera view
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
    """High-contrast 1024x256 rear bumper inscription texture for razor-sharp readability."""
    w, h = 1024, 256
    img = Image.new("RGBA", (w, h), (22, 26, 34, 255))
    d = ImageDraw.Draw(img)

    # Clean white border frame + subtle EU-blue left stripe accent
    d.rounded_rectangle([12, 12, w - 12, h - 12], radius=22, fill=(250, 251, 253, 255), outline=(28, 34, 44, 255), width=10)
    d.rectangle([22, 22, 84, h - 22], fill=(22, 78, 176, 255))

    try:
        font_d = ImageFont.truetype(FONT_BOLD, 44)
        font_main = ImageFont.truetype(FONT_BOLD, 82)
    except OSError:
        font_d = ImageFont.load_default()
        font_main = ImageFont.load_default()

    # "D" country mark on left blue band
    db = d.textbbox((0, 0), "D", font=font_d)
    d.text((53 - (db[2] - db[0]) / 2 - db[0], h * 0.68 - (db[3] - db[1]) / 2 - db[1]), "D", font=font_d, fill=(255, 255, 255, 255))

    # Bold, maximally large centered "maureranton.com"
    tb = d.textbbox((0, 0), text, font=font_main)
    tw = tb[2] - tb[0]
    th = tb[3] - tb[1]
    cx = 92 + (w - 114) / 2
    cy = h / 2
    d.text((cx - tw / 2 - tb[0], cy - th / 2 - tb[1]), text, font=font_main, fill=(14, 18, 26, 255))

    buf = io.BytesIO()
    img.save(buf, format="PNG", optimize=True)
    return buf.getvalue()


class MeshBuilder:
    def __init__(self):
        self.positions: list[tuple[float, float, float]] = []
        self.normals: list[tuple[float, float, float]] = []
        self.uvs: list[tuple[float, float]] = []
        self.indices: list[int] = []

    def add_quad(self, p0, p1, p2, p3, uv0=(0, 0), uv1=(1, 0), uv2=(1, 1), uv3=(0, 1)):
        # Compute outward normal from (p1 - p0) x (p2 - p0)
        ux, uy, uz = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
        vx, vy, vz = p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]
        nx = uy * vz - uz * vy
        ny = uz * vx - ux * vz
        nz = ux * vy - uy * vx
        ln = math.sqrt(nx * nx + ny * ny + nz * nz) or 1.0
        n = (nx / ln, ny / ln, nz / ln)
        base = len(self.positions)
        for p, uv in ((p0, uv0), (p1, uv1), (p2, uv2), (p3, uv3)):
            self.positions.append(p)
            self.normals.append(n)
            self.uvs.append(uv)
        self.indices.extend([base, base + 1, base + 2, base, base + 2, base + 3])

    def add_box(self, x0: float, y0: float, z0: float, x1: float, y1: float, z1: float):
        # +Z (rear)
        self.add_quad((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1))
        # -Z (front)
        self.add_quad((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0))
        # +X (right)
        self.add_quad((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1))
        # -X (left)
        self.add_quad((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0))
        # +Y (top)
        self.add_quad((x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0))
        # -Y (bottom)
        self.add_quad((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1))

    def add_trapezoid(
        self,
        bx0: float, bx1: float, bz0: float, bz1: float, y0: float,
        tx0: float, tx1: float, tz0: float, tz1: float, y1: float,
    ):
        """Sloped cabin / hood prism with bottom rect (bx0..bx1, bz0..bz1, y0) and top rect (tx0..tx1, tz0..tz1, y1)."""
        b00 = (bx0, y0, bz1)
        b10 = (bx1, y0, bz1)
        b11 = (bx1, y0, bz0)
        b01 = (bx0, y0, bz0)
        t00 = (tx0, y1, tz1)
        t10 = (tx1, y1, tz1)
        t11 = (tx1, y1, tz0)
        t01 = (tx0, y1, tz0)
        # Rear (+Z), Front (-Z), Right (+X), Left (-X), Top (+Y)
        self.add_quad(b00, b10, t10, t00)
        self.add_quad(b11, b01, t01, t11)
        self.add_quad(b10, b11, t11, t10)
        self.add_quad(b01, b00, t00, t01)
        self.add_quad(t00, t10, t11, t01)

    def add_cylinder_x(self, radius: float, half_w: float, segs: int = 16):
        """Wheel cylinder aligned along X axis, centered at origin."""
        for i in range(segs):
            a0 = (2.0 * math.pi * i) / segs
            a1 = (2.0 * math.pi * (i + 1)) / segs
            y0, z0 = radius * math.cos(a0), radius * math.sin(a0)
            y1, z1 = radius * math.cos(a1), radius * math.sin(a1)
            # Tread quad
            self.add_quad((-half_w, y0, z0), (-half_w, y1, z1), (half_w, y1, z1), (half_w, y0, z0))
            # Outer cap (+X)
            base = len(self.positions)
            for p in ((half_w, 0.0, 0.0), (half_w, y0, z0), (half_w, y1, z1)):
                self.positions.append(p)
                self.normals.append((1.0, 0.0, 0.0))
                self.uvs.append((0.5, 0.5))
            self.indices.extend([base, base + 2, base + 1])
            # Inner cap (-X)
            base = len(self.positions)
            for p in ((-half_w, 0.0, 0.0), (-half_w, y0, z0), (-half_w, y1, z1)):
                self.positions.append(p)
                self.normals.append((-1.0, 0.0, 0.0))
                self.uvs.append((0.5, 0.5))
            self.indices.extend([base, base + 1, base + 2])


def build_glb(
    materials: list[dict],
    nodes_spec: list[dict],
    png_images: list[bytes],
) -> bytes:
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
            pos_bytes = b"".join(struct.pack("<3f", *p) for p in mb.positions)
            norm_bytes = b"".join(struct.pack("<3f", *n) for n in mb.normals)
            uv_bytes = b"".join(struct.pack("<2f", *u) for u in mb.uvs)
            idx_bytes = b"".join(struct.pack("<H", i) for i in mb.indices)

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
                "componentType": 5123,
                "count": len(mb.indices),
                "type": "SCALAR",
            })

            prims.append({
                "attributes": {
                    "POSITION": acc_pos,
                    "NORMAL": acc_norm,
                    "TEXCOORD_0": acc_uv,
                },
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
        "asset": {"version": "2.0", "generator": "DriveSim 2 FOSS Asset Generator"},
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


VEHICLES = [
    {
        "id": "compact_hatch",
        "license_category": "B",
        "name": {
            "en": "Baunatal Compact",
            "de": "Baunatal Kompakt",
            "ru": "Баунаталь Компакт",
            "es": "Baunatal Compacto",
            "fr": "Baunatal Compacte",
        },
        "desc": {
            "en": "Agile German driving-school hatchback — ideal for city streets and parking.",
            "de": "Wendiger Fahrschul-Kompaktwagen — ideal für die Stadt.",
            "ru": "Манёвренный хэтчбек автошколы — идеален для городских улиц.",
            "es": "Compacto ágil de autoescuela, ideal para ciudad.",
            "fr": "Compacte agile d'auto-école, idéale en ville.",
        },
        "body_rgb": [0.14, 0.42, 0.80],
        "length": 4.28,
        "width": 1.80,
        "height": 1.48,
        "wheelbase": 2.63,
        "wheel_r": 0.32,
        "ground_y": 0.24,
        "hood_z": -1.05,
        "cabin_front_z": -0.78,
        "cabin_rear_z": 1.62,
        "roof_front_z": -0.35,
        "roof_rear_z": 1.25,
        "mass_kg": 1340,
        "power_kw": 96,
        "max_speed_kmh": 195,
    },
    {
        "id": "city_sedan",
        "license_category": "B",
        "name": {
            "en": "Hessen Touring Sedan",
            "de": "Hessen Limousine",
            "ru": "Гессен Седан",
            "es": "Hessen Berlina",
            "fr": "Hessen Berline",
        },
        "desc": {
            "en": "Balanced mid-size sedan with smooth highway composure.",
            "de": "Ausgewogene Mittelklasse-Limousine mit ruhigem Fahrverhalten.",
            "ru": "Сбалансированный седан среднего класса с плавным ходом.",
            "es": "Berlina equilibrada de conducción suave.",
            "fr": "Berline équilibrée au comportement routier fluide.",
        },
        "body_rgb": [0.82, 0.85, 0.89],
        "length": 4.68,
        "width": 1.84,
        "height": 1.46,
        "wheelbase": 2.82,
        "wheel_r": 0.33,
        "ground_y": 0.22,
        "hood_z": -1.18,
        "cabin_front_z": -0.85,
        "cabin_rear_z": 1.38,
        "roof_front_z": -0.32,
        "roof_rear_z": 0.96,
        "mass_kg": 1520,
        "power_kw": 118,
        "max_speed_kmh": 210,
    },
    {
        "id": "family_suv",
        "license_category": "B",
        "name": {
            "en": "Kassel Cross SUV",
            "de": "Kassel Cross SUV",
            "ru": "Кассель Кросс SUV",
            "es": "Kassel Cross SUV",
            "fr": "Kassel Cross SUV",
        },
        "desc": {
            "en": "Elevated driving position and extra stability for urban & rural roads.",
            "de": "Erhöhte Sitzposition und hohe Übersicht für Stadt und Landstraße.",
            "ru": "Высокая посадка и отличный обзор на городских и загородных дорогах.",
            "es": "Posición elevada y excelente visibilidad.",
            "fr": "Position de conduite surélevée et excellente visibilité.",
        },
        "body_rgb": [0.68, 0.16, 0.22],
        "length": 4.52,
        "width": 1.88,
        "height": 1.66,
        "wheelbase": 2.72,
        "wheel_r": 0.36,
        "ground_y": 0.29,
        "hood_z": -1.12,
        "cabin_front_z": -0.78,
        "cabin_rear_z": 1.86,
        "roof_front_z": -0.34,
        "roof_rear_z": 1.48,
        "mass_kg": 1680,
        "power_kw": 125,
        "max_speed_kmh": 200,
    },
]


def generate_vehicle(spec: dict, out_root: Path, plate_png: bytes) -> None:
    vdir = out_root / spec["id"]
    vdir.mkdir(parents=True, exist_ok=True)

    hw = spec["width"] * 0.5
    hl = spec["length"] * 0.5
    gy = spec["ground_y"]
    belt_y = gy + (spec["height"] - gy) * 0.52
    roof_y = spec["height"]

    # Materials:
    # 0: body paint, 1: dark trim/bumper, 2: tinted glass, 3: tire rubber, 4: alloy rim,
    # 5: headlight glass, 6: taillight red, 7: blinker amber, 8: rear bumper "maureranton.com" plate
    r, g, b = spec["body_rgb"]
    materials = [
        {"name": "body_paint", "pbrMetallicRoughness": {"baseColorFactor": [r, g, b, 1.0], "metallicFactor": 0.3, "roughnessFactor": 0.35}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.14, 0.16, 0.19, 1.0], "metallicFactor": 0.1, "roughnessFactor": 0.7}},
        {"name": "glass", "pbrMetallicRoughness": {"baseColorFactor": [0.12, 0.18, 0.25, 1.0], "metallicFactor": 0.2, "roughnessFactor": 0.15}},
        {"name": "tire", "pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.11, 0.13, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.85}},
        {"name": "rim", "pbrMetallicRoughness": {"baseColorFactor": [0.76, 0.79, 0.83, 1.0], "metallicFactor": 0.7, "roughnessFactor": 0.25}},
        {"name": "headlight", "pbrMetallicRoughness": {"baseColorFactor": [0.96, 0.97, 0.90, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.1}},
        {"name": "taillight", "pbrMetallicRoughness": {"baseColorFactor": [0.85, 0.10, 0.10, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.2}},
        {"name": "blinker", "pbrMetallicRoughness": {"baseColorFactor": [0.95, 0.58, 0.06, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.2}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.0, "roughnessFactor": 0.35}},
    ]

    # 1. Chassis body + dark lower bumpers + mirrors + cabin glass
    body_mb = MeshBuilder()
    # Main sculpted body belt
    body_mb.add_box(-hw, gy + 0.14, -hl + 0.08, hw, belt_y, hl - 0.06)
    # Sloped nose/hood
    body_mb.add_trapezoid(
        -hw * 0.96, hw * 0.96, -hl + 0.04, spec["hood_z"], gy + 0.18,
        -hw * 0.90, hw * 0.90, -hl + 0.20, spec["cabin_front_z"], belt_y + 0.04,
    )
    # Cabin pillars/roof frame (slightly narrower than belt)
    body_mb.add_trapezoid(
        -hw * 0.88, hw * 0.88, spec["cabin_front_z"], spec["cabin_rear_z"], belt_y,
        -hw * 0.76, hw * 0.76, spec["roof_front_z"], spec["roof_rear_z"], roof_y,
    )
    # Side mirrors
    body_mb.add_box(-hw - 0.14, belt_y + 0.02, spec["cabin_front_z"] + 0.10, -hw, belt_y + 0.12, spec["cabin_front_z"] + 0.26)
    body_mb.add_box(hw, belt_y + 0.02, spec["cabin_front_z"] + 0.10, hw + 0.14, belt_y + 0.12, spec["cabin_front_z"] + 0.26)

    trim_mb = MeshBuilder()
    # Lower front/rear bumpers & rocker sills
    trim_mb.add_box(-hw * 1.01, gy, -hl, hw * 1.01, gy + 0.16, hl)
    # Front grille
    trim_mb.add_box(-hw * 0.48, gy + 0.22, -hl - 0.01, hw * 0.48, belt_y - 0.12, -hl + 0.09)

    glass_mb = MeshBuilder()
    # Slightly outset glazed greenhouse windows for realistic contrast
    glass_mb.add_trapezoid(
        -hw * 0.89, hw * 0.89, spec["cabin_front_z"] + 0.02, spec["cabin_rear_z"] - 0.02, belt_y + 0.04,
        -hw * 0.77, hw * 0.77, spec["roof_front_z"] + 0.02, spec["roof_rear_z"] - 0.02, roof_y - 0.06,
    )

    # 2. Rear bumper "maureranton.com" plate (wide, large, crisp, facing +Z directly to follow camera)
    # Note UV orientation: image top (y=0) maps to top of plate (y1), image left (x=0) maps to left (-X) when viewed from behind!
    # Looking from behind (+Z looking toward -Z): left is -X, right is +X.
    badge_mb = MeshBuilder()
    plate_hw = min(0.76, hw * 0.84)
    plate_y0 = gy + 0.15
    plate_y1 = plate_y0 + 0.34
    pz = hl + 0.02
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

    # 3. Wheel meshes (tire + alloy rim centered at origin)
    wr = spec["wheel_r"]
    wheel_tire = MeshBuilder()
    wheel_tire.add_cylinder_x(wr, 0.115, 18)
    wheel_rim = MeshBuilder()
    wheel_rim.add_cylinder_x(wr * 0.62, 0.122, 12)

    wx = hw - 0.08
    wz_front = -spec["wheelbase"] * 0.5
    wz_rear = spec["wheelbase"] * 0.5

    # 4. Lights (separate named nodes so C23 renderer drives dynamic glow!)
    def light_box(x0, y0, z0, x1, y1, z1):
        mb = MeshBuilder()
        mb.add_box(x0, y0, z0, x1, y1, z1)
        return mb

    hl_y0, hl_y1 = belt_y - 0.22, belt_y - 0.06
    tl_y0, tl_y1 = belt_y - 0.18, belt_y - 0.02

    # 5. Circular multi-spoke steering wheel (for cockpit camera view)
    sw_mb = MeshBuilder()
    rim_r = 0.175
    tube = 0.017
    segs = 20
    for i in range(segs):
        a0 = (2.0 * math.pi * i) / segs
        a1 = (2.0 * math.pi * (i + 1)) / segs
        x0, y0 = rim_r * math.cos(a0), rim_r * math.sin(a0)
        x1, y1 = rim_r * math.cos(a1), rim_r * math.sin(a1)
        nx0, ny0 = math.cos(a0) * tube, math.sin(a0) * tube
        nx1, ny1 = math.cos(a1) * tube, math.sin(a1) * tube
        # Front, rear, outer, inner strip around ring
        sw_mb.add_quad((x0 - nx0, y0 - ny0, tube), (x1 - nx1, y1 - ny1, tube), (x1 + nx1, y1 + ny1, tube), (x0 + nx0, y0 + ny0, tube))
        sw_mb.add_quad((x1 - nx1, y1 - ny1, -tube), (x0 - nx0, y0 - ny0, -tube), (x0 + nx0, y0 + ny0, -tube), (x1 + nx1, y1 + ny1, -tube))
        sw_mb.add_quad((x0 + nx0, y0 + ny0, -tube), (x0 + nx0, y0 + ny0, tube), (x1 + nx1, y1 + ny1, tube), (x1 + nx1, y1 + ny1, -tube))
        sw_mb.add_quad((x1 - nx1, y1 - ny1, -tube), (x1 - nx1, y1 - ny1, tube), (x0 - nx0, y0 - ny0, tube), (x0 - nx0, y0 - ny0, -tube))
    # Center airbag hub & 3 spokes
    sw_mb.add_box(-0.055, -0.048, -0.024, 0.055, 0.048, 0.026)
    sw_mb.add_box(-rim_r + 0.01, -0.018, -0.012, rim_r - 0.01, 0.018, 0.012)
    sw_mb.add_box(-0.020, -rim_r + 0.01, -0.012, 0.020, -0.03, 0.012)

    # 6. 3D Cockpit interior (dashboard, instrument hood, A-pillars, roof header, center console, interior mirror)
    cockpit_mb = MeshBuilder()
    cockpit_accent_mb = MeshBuilder()
    dash_z0 = spec["cabin_front_z"] - 0.05
    dash_z1 = spec["cabin_front_z"] + 0.42
    dash_top = belt_y + 0.04
    # Main sculpted dashboard shelf
    cockpit_mb.add_box(-hw * 0.86, gy + 0.25, dash_z0, hw * 0.86, dash_top, dash_z1)
    # Instrument cluster cowl hood above steering column (driver side -X)
    cockpit_mb.add_box(-0.56, dash_top, dash_z0 + 0.06, -0.14, dash_top + 0.12, dash_z1 - 0.02)
    # Center infotainment bezel + air vent bar
    cockpit_accent_mb.add_box(-0.10, dash_top - 0.02, dash_z1 - 0.04, 0.20, dash_top + 0.14, dash_z1 + 0.02)
    # Center console tunnel between seats
    cockpit_mb.add_box(-0.13, gy + 0.18, dash_z1 - 0.04, 0.13, dash_top - 0.14, spec["cabin_rear_z"] - 0.45)
    # Left & Right A-pillars framing windshield cleanly
    cockpit_mb.add_trapezoid(
        -hw * 0.86, -hw * 0.77, dash_z0 + 0.02, dash_z0 + 0.13, dash_top,
        -hw * 0.75, -hw * 0.67, spec["roof_front_z"] - 0.04, spec["roof_front_z"] + 0.07, roof_y - 0.03,
    )
    cockpit_mb.add_trapezoid(
        hw * 0.77, hw * 0.86, dash_z0 + 0.02, dash_z0 + 0.13, dash_top,
        hw * 0.67, hw * 0.75, spec["roof_front_z"] - 0.04, spec["roof_front_z"] + 0.07, roof_y - 0.03,
    )
    # Upper windshield header & sun visor trim + rear-view mirror housing
    cockpit_mb.add_box(-hw * 0.75, roof_y - 0.08, spec["roof_front_z"] - 0.05, hw * 0.75, roof_y - 0.01, spec["roof_front_z"] + 0.18)
    cockpit_mb.add_box(-0.11, roof_y - 0.19, spec["roof_front_z"] + 0.02, 0.11, roof_y - 0.12, spec["roof_front_z"] + 0.08)
    # Visible hood strip through windshield in body color
    hood_vis_mb = MeshBuilder()
    hood_vis_mb.add_trapezoid(
        -hw * 0.88, hw * 0.88, -hl + 0.12, dash_z0 + 0.02, belt_y - 0.12,
        -hw * 0.84, hw * 0.84, -hl + 0.25, dash_z0 + 0.05, belt_y - 0.01,
    )
    # Door window sills left & right + side mirror pods visible from cockpit
    cockpit_mb.add_box(-hw * 0.88, gy + 0.30, dash_z0, -hw * 0.78, belt_y + 0.02, spec["cabin_rear_z"] - 0.35)
    cockpit_mb.add_box(hw * 0.78, gy + 0.30, dash_z0, hw * 0.88, belt_y + 0.02, spec["cabin_rear_z"] - 0.35)
    cockpit_accent_mb.add_box(-hw - 0.14, belt_y + 0.02, spec["cabin_front_z"] + 0.10, -hw, belt_y + 0.12, spec["cabin_front_z"] + 0.24)
    cockpit_accent_mb.add_box(hw, belt_y + 0.02, spec["cabin_front_z"] + 0.10, hw + 0.14, belt_y + 0.12, spec["cabin_front_z"] + 0.24)

    nodes_spec = [
        {"name": "chassis", "primitives": [(body_mb, 0), (trim_mb, 1), (glass_mb, 2)]},
        {"name": "bumper_badge", "primitives": [(badge_mb, 8)]},
        {"name": "wheel_fl", "translation": [-wx, wr, wz_front], "primitives": [(wheel_tire, 3), (wheel_rim, 4)]},
        {"name": "wheel_fr", "translation": [wx, wr, wz_front], "primitives": [(wheel_tire, 3), (wheel_rim, 4)]},
        {"name": "wheel_rl", "translation": [-wx, wr, wz_rear], "primitives": [(wheel_tire, 3), (wheel_rim, 4)]},
        {"name": "wheel_rr", "translation": [wx, wr, wz_rear], "primitives": [(wheel_tire, 3), (wheel_rim, 4)]},
        {"name": "headlight_l", "primitives": [(light_box(-hw * 0.88, hl_y0, -hl - 0.01, -hw * 0.52, hl_y1, -hl + 0.08), 5)]},
        {"name": "headlight_r", "primitives": [(light_box(hw * 0.52, hl_y0, -hl - 0.01, hw * 0.88, hl_y1, -hl + 0.08), 5)]},
        {"name": "taillight_l", "primitives": [(light_box(-hw * 0.88, tl_y0, hl - 0.06, -hw * 0.50, tl_y1, hl + 0.015), 6)]},
        {"name": "taillight_r", "primitives": [(light_box(hw * 0.50, tl_y0, hl - 0.06, hw * 0.88, tl_y1, hl + 0.015), 6)]},
        {"name": "blinker_fl", "primitives": [(light_box(-hw * 0.99, hl_y0, -hl + 0.01, -hw * 0.86, hl_y1, -hl + 0.16), 7)]},
        {"name": "blinker_fr", "primitives": [(light_box(hw * 0.86, hl_y0, -hl + 0.01, hw * 0.99, hl_y1, -hl + 0.16), 7)]},
        {"name": "blinker_rl", "primitives": [(light_box(-hw * 0.98, tl_y0, hl - 0.14, -hw * 0.86, tl_y1, hl + 0.015), 7)]},
        {"name": "blinker_rr", "primitives": [(light_box(hw * 0.86, tl_y0, hl - 0.14, hw * 0.98, tl_y1, hl + 0.015), 7)]},
        {"name": "steering_wheel", "translation": [-0.36, belt_y + 0.05, spec["cabin_front_z"] + 0.50], "primitives": [(sw_mb, 1)]},
        {"name": "cockpit_interior", "primitives": [(cockpit_mb, 1), (cockpit_accent_mb, 4), (hood_vis_mb, 0)]},
    ]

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
            {"node": "wheel_fl", "pos": [-wx, wr, wz_front], "radius_m": wr, "steerable": True, "driven": True},
            {"node": "wheel_fr", "pos": [wx, wr, wz_front], "radius_m": wr, "steerable": True, "driven": True},
            {"node": "wheel_rl", "pos": [-wx, wr, wz_rear], "radius_m": wr, "steerable": False, "driven": False},
            {"node": "wheel_rr", "pos": [wx, wr, wz_rear], "radius_m": wr, "steerable": False, "driven": False},
        ],
        "hitch": {
            "supported": True,
            "pos": [0.0, gy + 0.18, hl + 0.15],
        },
        "cameras": {
            "chase": {"offset": [0.0, 2.35, hl + 4.35], "look_at": [0.0, 1.05, -2.0]},
            "hood": {"pos": [0.0, belt_y + 0.28, spec["cabin_front_z"] + 0.15]},
            "cockpit": {"pos": [-0.36, roof_y - 0.24, 0.18], "fov_deg": 68.0},
        },
        "physics": {
            "engine_power_kw": spec["power_kw"],
            "max_speed_kmh": spec["max_speed_kmh"],
            "max_steer_deg": 35.0,
            "accel_mps2": 4.2,
            "brake_mps2": 8.8,
            "drag_coeff": 0.30,
            "default_transmission": "auto",
            "supports_manual": True,
        },
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {glb_path} ({len(glb_bytes) // 1024} KiB) & vehicle.json")


def main() -> None:
    out_root = Path(__file__).resolve().parents[2] / "assets" / "vehicles"
    out_root.mkdir(parents=True, exist_ok=True)
    plate_png = make_bumper_plate_png("maureranton.com")

    catalog = {"schema_version": 1, "vehicles": []}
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

    (out_root / "catalog.json").write_text(json.dumps(catalog, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Wrote {out_root / 'catalog.json'}")


if __name__ == "__main__":
    main()
