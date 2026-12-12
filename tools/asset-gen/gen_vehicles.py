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

    def add_cylinder_y(self, cx: float, cz: float, y0: float, y1: float, r0: float, r1: float | None = None, segs: int = 14, cap0=True, cap1=True):
        """Smooth vertical cylinder/frustum aligned along Y (beacons, exhaust stacks, fork collars)."""
        if y1 < y0:
            y0, y1 = y1, y0
        if r1 is None:
            r1 = r0
        ring0, ring1 = [], []
        for i in range(segs):
            a = (2.0 * math.pi * i) / segs
            ca, sa = math.cos(a), math.sin(a)
            ring0.append((cx + r0 * ca, y0, cz + r0 * sa))
            ring1.append((cx + r1 * ca, y1, cz + r1 * sa))
        self.add_grid([ring0, ring1], flip=True, smooth=True, closed_u=True)
        if cap1:
            for i in range(segs):
                self.add_tri((cx, y1, cz), ring1[(i + 1) % segs], ring1[i])
        if cap0:
            for i in range(segs):
                self.add_tri((cx, y0, cz), ring0[i], ring0[(i + 1) % segs])

    def add_tube(self, p0: tuple[float, float, float], p1: tuple[float, float, float], r0: float, r1: float | None = None, segs: int = 12, cap0=True, cap1=True):
        """Smooth tapered cylinder tube between arbitrary 3D points p0 and p1."""
        if r1 is None:
            r1 = r0
        d = v_sub(p1, p0)
        ln = math.sqrt(v_dot(d, d))
        if ln < 1e-6:
            return
        axis = (d[0] / ln, d[1] / ln, d[2] / ln)
        ref = (0.0, 1.0, 0.0) if abs(axis[1]) < 0.9 else (1.0, 0.0, 0.0)
        u = v_norm(v_cross(ref, axis))
        v = v_norm(v_cross(axis, u))
        ring0, ring1 = [], []
        for i in range(segs):
            a = (2.0 * math.pi * i) / segs
            ca, sa = math.cos(a), math.sin(a)
            nx = u[0] * ca + v[0] * sa
            ny = u[1] * ca + v[1] * sa
            nz = u[2] * ca + v[2] * sa
            ring0.append((p0[0] + r0 * nx, p0[1] + r0 * ny, p0[2] + r0 * nz))
            ring1.append((p1[0] + r1 * nx, p1[1] + r1 * ny, p1[2] + r1 * nz))
        self.add_grid([ring0, ring1], flip=False, smooth=True, closed_u=True)
        if cap1:
            for i in range(segs):
                self.add_tri(p1, ring1[i], ring1[(i + 1) % segs])
        if cap0:
            for i in range(segs):
                self.add_tri(p0, ring0[(i + 1) % segs], ring0[i])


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


# 3 Iconic Debadged Modern German Category B Vehicles (VW Golf Mk8.5/ID, Mercedes C/E-Class, Mercedes GLC / Tiguan)
VEHICLES = [
    {
        "id": "compact_hatch",
        "style": "golf",
        "license_category": "B",
        "name": {
            "en": "Wolfsburg Compact (Golf-Class)",
            "de": "Wolfsburg Kompakt (Golf-Klasse)",
            "ru": "Вольфсбург Компакт (класс VW Golf)",
            "es": "Wolfsburg Compacto (clase Golf)",
            "fr": "Wolfsburg Compacte (classe Golf)",
        },
        "desc": {
            "en": "Modern 5-door German driving-school hatchback with full-width LED light bar, IQ-style matrix headlamps & 10-spoke diamond-cut alloys.",
            "de": "Moderner 5-Türer der Kompaktklasse mit durchgehender LED-Lichtleiste, Matrix-Optik & 10-Speichen-Alufelgen.",
            "ru": "Современный 5-дверный немецкий хэтчбек в стиле актуального VW Golf с LED-полосой спереди и сзади и 10-спицевыми дисками.",
            "es": "Compacto alemán moderno de 5 puertas con barra LED delantera/trasera y llantas de aleación de 10 radios.",
            "fr": "Compacte allemande moderne 5 portes à bandeau LED avant/arrière et jantes alliage 10 branches.",
        },
        "body_rgb": [0.07, 0.28, 0.66],  # Lapiz / Atlantic Blue Metallic
        "paint_metallic": 0.78,
        "paint_roughness": 0.16,
        "caliper_rgb": [0.84, 0.09, 0.09],  # GTI/R-Line sport red calipers
        "length": 4.28,
        "width": 1.81,
        "height": 1.45,
        "wheelbase": 2.64,
        "wheel_r": 0.325,
        "tire_hw": 0.110,
        "ground_y": 0.155,
        "belt_y": 0.90,
        "hood_nose_y": 0.635,
        "cabin_front_z": -0.78,
        "roof_front_z": -0.16,
        "roof_rear_z": 1.48,
        "cabin_rear_z": 1.97,
        "rear_deck_y": 0.955,
        "mass_kg": 1340,
        "power_kw": 110,
        "max_speed_kmh": 216,
        "accel_mps2": 4.6,
        "brake_mps2": 9.3,
        "drag_coeff": 0.270,
        "driven_front": True,
        "driven_rear": False,
    },
    {
        "id": "city_sedan",
        "style": "merc_sedan",
        "license_category": "B",
        "name": {
            "en": "Stuttgart Executive Sedan (C/E-Class)",
            "de": "Stuttgart Business-Limousine (C/E-Klasse)",
            "ru": "Штутгарт Бизнес-Седан (класс C/E-Class)",
            "es": "Stuttgart Berlina Ejecutiva (clase C/E)",
            "fr": "Stuttgart Berline Affaires (classe C/E)",
        },
        "desc": {
            "en": "Sleek modern German executive sedan with sculptural bodywork, diamond-pin chrome grille, brow LED DRLs & turbine alloys.",
            "de": "Elegante moderne Limousine mit fließender Silhouette, Chrom-Diamantgrill, LED-Lichtsignatur & Turbinenfelgen.",
            "ru": "Современный немецкий седан в стиле Mercedes C/E-Class с плавными линиями кузова, хромированной решёткой, LED-оптикой и турбинными дисками.",
            "es": "Berlina ejecutiva alemana moderna con líneas fluidas, parrilla cromada tipo diamante, faros LED y llantas turbina.",
            "fr": "Berline allemande moderne aux lignes sculpturales, calandre chromée diamant, signature LED et jantes turbine.",
        },
        "body_rgb": [0.74, 0.78, 0.84],  # High-Tech Selenite Silver Metallic
        "paint_metallic": 0.82,
        "paint_roughness": 0.15,
        "caliper_rgb": [0.14, 0.36, 0.78],  # Sport satin blue calipers
        "length": 4.75,
        "width": 1.84,
        "height": 1.43,
        "wheelbase": 2.86,
        "wheel_r": 0.335,
        "tire_hw": 0.118,
        "ground_y": 0.145,
        "belt_y": 0.88,
        "hood_nose_y": 0.615,
        "cabin_front_z": -0.62,
        "roof_front_z": 0.05,
        "roof_rear_z": 1.12,
        "cabin_rear_z": 1.74,
        "rear_deck_y": 0.925,
        "mass_kg": 1560,
        "power_kw": 150,
        "max_speed_kmh": 240,
        "accel_mps2": 5.2,
        "brake_mps2": 9.7,
        "drag_coeff": 0.225,
        "driven_front": False,
        "driven_rear": True,
    },
    {
        "id": "family_suv",
        "style": "merc_glc",
        "license_category": "B",
        "name": {
            "en": "Stuttgart Luxury Crossover (GLC / Tiguan-Class)",
            "de": "Stuttgart Premium-SUV (GLC / Tiguan-Klasse)",
            "ru": "Штутгарт Премиум-Кроссовер (класс GLC / Tiguan)",
            "es": "Stuttgart SUV Premium (clase GLC / Tiguan)",
            "fr": "Stuttgart SUV Premium (classe GLC / Tiguan)",
        },
        "desc": {
            "en": "Modern German luxury crossover SUV with sculpted haunches, chrome-framed grille, wrap-around LED tailbar & 5-twin-spoke alloys.",
            "de": "Modernes deutsches Premium-SUV mit markanten Schultern, Chrom-Kühlergrill, LED-Heckband & Doppelspeichen-Alufelgen.",
            "ru": "Современный немецкий кроссовер в стиле Mercedes GLC / VW Tiguan со сквозной задней LED-полосой, рейлингами и литыми дисками.",
            "es": "SUV alemán moderno con parrilla cromada, barra trasera LED envolvente, barras de techo y llantas bitono.",
            "fr": "SUV allemand moderne à calandre chromée, bandeau LED arrière, barres de toit et jantes alliage biton.",
        },
        "body_rgb": [0.62, 0.09, 0.14],  # Patagonia / Hyacinth Red Metallic
        "paint_metallic": 0.76,
        "paint_roughness": 0.16,
        "caliper_rgb": [0.72, 0.75, 0.80],  # Brushed silver calipers
        "length": 4.68,
        "width": 1.89,
        "height": 1.63,
        "wheelbase": 2.88,
        "wheel_r": 0.365,
        "tire_hw": 0.125,
        "ground_y": 0.205,
        "belt_y": 1.03,
        "hood_nose_y": 0.775,
        "cabin_front_z": -0.70,
        "roof_front_z": -0.06,
        "roof_rear_z": 1.56,
        "cabin_rear_z": 2.10,
        "rear_deck_y": 1.07,
        "mass_kg": 1790,
        "power_kw": 155,
        "max_speed_kmh": 225,
        "accel_mps2": 4.9,
        "brake_mps2": 9.1,
        "drag_coeff": 0.285,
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

    Centered strictly at (0, 0, 0) so bottom of tire touches y = -wr (and node translation y = wr sits strictly on y = 0).
    Supports styles: 'golf', 'merc_sedan', 'merc_glc', 'truck', 'moto', 'tractor'.
    """
    tire_mb = MeshBuilder()
    barrel_mb = MeshBuilder()
    rim_mb = MeshBuilder()
    caliper_mb = MeshBuilder()

    if style == "tractor":
        rin = wr * 0.54
    elif style == "truck":
        rin = wr * 0.56
    elif style == "moto":
        rin = wr * 0.70
    else:
        rin = wr * 0.67
    rmid = wr * 0.945

    s = outer_sign
    # Smoothly rounded modern tire cross-section (x, r) from inner bead -> tread -> outer bead
    tread_peak = wr * (0.978 if style == "tractor" else 1.000)
    prof = [
        (-s * tire_hw * 0.88, rin),
        (-s * tire_hw * 1.00, wr * 0.80),
        (-s * tire_hw * 0.96, rmid),
        (-s * tire_hw * 0.76, tread_peak),
        (0.0, tread_peak),
        (s * tire_hw * 0.76, tread_peak),
        (s * tire_hw * 0.96, rmid),
        (s * tire_hw * 1.00, wr * 0.80),
        (s * tire_hw * 0.88, rin),
    ]
    tire_mb.add_lathe_x(prof, segs=24, flip=(s < 0))

    # Tractor deep chevron agricultural tread lugs strictly bounded within radius <= wr!
    if style == "tractor":
        lug_count = 18
        for i in range(lug_count):
            a = (2.0 * math.pi * i) / lug_count
            for side_l in (-1.0, 1.0):
                la = a + (0.09 if side_l > 0 else 0.0)
                x_in_l = side_l * (tire_hw * 0.08)
                x_out_l = side_l * (tire_hw * 0.86)
                a_in = la
                a_out = la + 0.14
                r_base = tread_peak - 0.008
                r_tip = wr
                # Build crisp chevron lug prism
                da_w = 0.065
                c_i0, s_i0 = math.cos(a_in - da_w), math.sin(a_in - da_w)
                c_i1, s_i1 = math.cos(a_in + da_w), math.sin(a_in + da_w)
                c_o0, s_o0 = math.cos(a_out - da_w), math.sin(a_out - da_w)
                c_o1, s_o1 = math.cos(a_out + da_w), math.sin(a_out + da_w)
                t0 = (x_in_l, r_tip * c_i0, r_tip * s_i0)
                t1 = (x_in_l, r_tip * c_i1, r_tip * s_i1)
                t2 = (x_out_l, r_tip * c_o1, r_tip * s_o1)
                t3 = (x_out_l, r_tip * c_o0, r_tip * s_o0)
                b0 = (x_in_l, r_base * c_i0, r_base * s_i0)
                b1 = (x_in_l, r_base * c_i1, r_base * s_i1)
                b2 = (x_out_l, r_base * c_o1, r_base * s_o1)
                b3 = (x_out_l, r_base * c_o0, r_base * s_o0)
                if side_l > 0:
                    tire_mb.add_quad(t0, t3, t2, t1)
                    tire_mb.add_quad(b0, b3, t3, t0)
                    tire_mb.add_quad(b1, t1, t2, b2)
                    tire_mb.add_quad(b3, b2, t2, t3)
                else:
                    tire_mb.add_quad(t0, t1, t2, t3)
                    tire_mb.add_quad(b0, t0, t3, b3)
                    tire_mb.add_quad(b1, b2, t2, t1)
                    tire_mb.add_quad(b2, b3, t3, t2)

    # Recessed dark inner wheel barrel
    barrel_prof = [
        (-s * tire_hw * 0.86, rin * 0.98),
        (s * tire_hw * 0.72, rin * 0.98),
        (s * tire_hw * 0.84, rin * 0.86),
        (-s * tire_hw * 0.62, rin * 0.86),
    ]
    barrel_mb.add_lathe_x(barrel_prof, segs=20, flip=(s > 0))

    # Bright machined outer rim lip
    lip_prof = [
        (s * tire_hw * 0.86, rin * 1.015),
        (s * tire_hw * 0.96, rin * 0.99),
        (s * tire_hw * 0.95, rin * 0.87),
        (s * tire_hw * 0.74, rin * 0.84),
    ]
    rim_mb.add_lathe_x(lip_prof, segs=24, flip=(s < 0))

    # For motorcycles, build symmetrical dual-side rim lip so both sides of open wheels look finished!
    if style == "moto":
        lip_prof_l = [(-px, pr) for px, pr in lip_prof]
        rim_mb.add_lathe_x(lip_prof_l, segs=24, flip=(s > 0))

    # Center hub cap cylinder
    hub_r = rin * (0.34 if style in ("truck", "tractor") else 0.25)
    hub_prof = [
        (s * tire_hw * 0.22, hub_r * 1.06),
        (s * tire_hw * 0.84, hub_r),
        (s * tire_hw * 0.94, hub_r * 0.72),
        (s * tire_hw * 0.95, 0.002),
    ]
    rim_mb.add_lathe_x(hub_prof, segs=18, flip=(s < 0))

    # Ventilated steel brake rotor disc + caliper tucked cleanly behind spokes
    rotor_r = rin * (0.82 if style == "moto" else 0.76)
    rotor_x = s * tire_hw * (0.42 if style == "moto" else 0.20)
    rotor_prof = [
        (rotor_x - s * 0.012, rotor_r * 0.35),
        (rotor_x - s * 0.012, rotor_r),
        (rotor_x + s * 0.012, rotor_r),
        (rotor_x + s * 0.012, rotor_r * 0.35),
    ]
    rim_mb.add_lathe_x(rotor_prof, segs=18, flip=(s < 0))
    if style == "moto":
        # Dual brake discs on both sides of sport motorcycle wheels
        rotor_prof_l = [(-px, pr) for px, pr in rotor_prof]
        rim_mb.add_lathe_x(rotor_prof_l, segs=18, flip=(s > 0))

    cal_x0 = rotor_x - s * 0.030
    cal_x1 = rotor_x + s * 0.042
    caliper_mb.add_box(cal_x0, rotor_r * 0.36, rotor_r * 0.44, cal_x1, rotor_r * 0.95, rotor_r * 0.97)

    # Signature 3D multi-spoke alloy / commercial / agricultural rims
    x_sp_in = s * tire_hw * 0.44
    x_sp_out = s * tire_hw * 0.88
    if style == "golf":
        # Modern VW GTI / R-Line 5 twin-spokes diamond-cut turbine pattern
        for i in range(5):
            base_a = (2.0 * math.pi * i) / 5.0
            for da in (-0.17, 0.17):
                rim_mb.add_spoke_x(x_sp_in, x_sp_out, hub_r * 0.80, rin * 0.92, base_a + da, 0.015, 0.010)
            # Inner triangular dark accent vane
            barrel_mb.add_spoke_x(x_sp_in - s * 0.012, x_sp_out - s * 0.018, hub_r * 0.92, rin * 0.86, base_a, 0.018, 0.012)
    elif style == "merc_sedan":
        # Modern Mercedes-Benz AMG-Line 10-spoke multi-spoke turbine alloys
        for i in range(10):
            base_a = (2.0 * math.pi * i) / 10.0
            w_s = 0.013 if (i % 2 == 0) else 0.010
            rim_mb.add_spoke_x(x_sp_in, x_sp_out, hub_r * 0.84, rin * 0.92, base_a, w_s, w_s * 0.78)
    elif style == "merc_glc":
        # Modern Mercedes GLC / VW Tiguan 5 sculpted twin-star Y-spokes
        for i in range(5):
            base_a = (2.0 * math.pi * i) / 5.0
            rim_mb.add_spoke_x(x_sp_in, x_sp_out, hub_r * 0.78, rin * 0.56, base_a, 0.022, 0.018)
            for da in (-0.19, 0.19):
                rim_mb.add_spoke_x(x_sp_in + s * 0.008, x_sp_out, rin * 0.48, rin * 0.92, base_a + da, 0.013, 0.010)
    elif style == "truck":
        # Heavy European 10-lug commercial truck/bus dish wheel with ventilation slots
        dish_prof = [
            (s * tire_hw * 0.30, rin * 0.86),
            (s * tire_hw * 0.62, rin * 0.74),
            (s * tire_hw * 0.78, hub_r * 1.10),
        ]
        rim_mb.add_lathe_x(dish_prof, segs=20, flip=(s < 0))
        for i in range(10):
            a = (2.0 * math.pi * i) / 10.0
            rim_mb.add_spoke_x(s * tire_hw * 0.60, s * tire_hw * 0.86, hub_r * 1.05, rin * 0.82, a, 0.018, 0.014)
            # Lug bolt nub
            cy, cz = (hub_r * 1.18) * math.cos(a), (hub_r * 1.18) * math.sin(a)
            barrel_mb.add_box(s * tire_hw * 0.76, cy - 0.016, cz - 0.016, s * tire_hw * 0.92, cy + 0.016, cz + 0.016)
    elif style == "moto":
        # Lightweight 5-Y-spoke symmetrical cast sport motorcycle alloy rim
        for i in range(5):
            base_a = (2.0 * math.pi * i) / 5.0
            rim_mb.add_spoke_x(-tire_hw * 0.48, tire_hw * 0.48, hub_r * 0.75, rin * 0.54, base_a, 0.012, 0.010)
            for da in (-0.18, 0.18):
                rim_mb.add_spoke_x(-tire_hw * 0.42, tire_hw * 0.42, rin * 0.48, rin * 0.92, base_a + da, 0.008, 0.007)
    elif style == "tractor":
        # Heavy agricultural bolted flanged dish rim (painted red/silver)
        dish_prof = [
            (s * tire_hw * 0.18, rin * 0.86),
            (s * tire_hw * 0.52, rin * 0.64),
            (s * tire_hw * 0.64, hub_r * 1.05),
        ]
        rim_mb.add_lathe_x(dish_prof, segs=20, flip=(s < 0))
        for i in range(8):
            a = (2.0 * math.pi * i) / 8.0
            rim_mb.add_spoke_x(s * tire_hw * 0.40, s * tire_hw * 0.74, hub_r * 0.95, rin * 0.85, a, 0.032, 0.024)
            cy, cz = (hub_r * 1.15) * math.cos(a), (hub_r * 1.15) * math.sin(a)
            barrel_mb.add_box(s * tire_hw * 0.62, cy - 0.022, cz - 0.022, s * tire_hw * 0.82, cy + 0.022, cz + 0.022)
    else:
        for i in range(5):
            base_a = (2.0 * math.pi * i) / 5.0
            rim_mb.add_spoke_x(x_sp_in, x_sp_out, hub_r * 0.80, rin * 0.92, base_a, 0.024, 0.018)

    return tire_mb, barrel_mb, rim_mb, caliper_mb


def eval_body_plan_hw(z: float, hl: float, hw: float, style: str) -> float:
    """Smooth aerodynamic half-width w(z) with rounded nose, sculpted door waist & athletic rear haunches."""
    u = (z + hl) / (2.0 * hl)  # 0 at front nose, 1 at rear bumper
    if u < 0.12:
        t = u / 0.12
        scale = 0.82 + 0.18 * (math.sin(t * math.pi * 0.5) ** 0.62)
    elif u > 0.88:
        t = (1.0 - u) / 0.12
        rear_min = 0.85 if style != "merc_sedan" else 0.83
        scale = rear_min + (1.0 - rear_min) * (math.sin(t * math.pi * 0.5) ** 0.65)
    else:
        flare_f = 0.024 * math.exp(-((u - 0.20) / 0.10) ** 2)
        flare_r = 0.034 * math.exp(-((u - 0.78) / 0.11) ** 2)
        waist = -0.012 * math.exp(-((u - 0.50) / 0.18) ** 2)
        scale = 0.985 + flare_f + flare_r + waist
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
        if t < 0.10:
            y = lerp(nose_y - 0.048, nose_y, smoothstep(0.0, 0.10, t))
        else:
            ht = (t - 0.10) / 0.90
            curve = ht ** 0.70 if style == "merc_sedan" else ht ** 0.76
            y = lerp(nose_y, belt_y + 0.02, curve)
        return y
    elif z <= cr:
        t = (z - cf) / max(0.1, cr - cf)
        return lerp(belt_y + 0.02, deck_y, t)
    else:
        t = max(0.0, min(1.0, (z - cr) / max(0.1, hl - cr)))
        if style == "merc_sedan":
            if t < 0.82:
                return lerp(deck_y, deck_y + 0.012, t / 0.82)
            return lerp(deck_y + 0.012, deck_y - 0.042, (t - 0.82) / 0.18)
        else:
            return lerp(deck_y, deck_y - 0.042, t ** 1.28)


def eval_wheel_arch_lift(z: float, wz_front: float, wz_rear: float, wr: float, gy: float) -> float:
    """Compute smooth circular sill cutout lift over front & rear wheel arches."""
    arch_r = wr + 0.056
    lift = 0.0
    for wz in (wz_front, wz_rear):
        dz = abs(z - wz)
        if dz < arch_r:
            arch_top = wr + math.sqrt(max(0.0, arch_r * arch_r - dz * dz))
            lift = max(lift, max(0.0, arch_top - gy))
    return lift


def add_sculpted_body(body_mb: MeshBuilder, trim_mb: MeshBuilder, chrome_mb: MeshBuilder, spec: dict):
    """Build smooth multi-station lofted lower+upper German car fuselage with sculpted shoulder crease & wheel arches."""
    hl = spec["length"] * 0.5
    hw = spec["width"] * 0.5
    gy = spec["ground_y"]
    wr = spec["wheel_r"]
    wz_front = -spec["wheelbase"] * 0.5
    wz_rear = spec["wheelbase"] * 0.5
    style = spec["style"]
    arch_r = wr + 0.056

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
            if z < -hl + 0.14:
                end_up = lerp(0.038, 0.0, (z + hl) / 0.14)
            elif z > hl - 0.14:
                end_up = lerp(0.0, 0.048, (z - (hl - 0.14)) / 0.14)
            bot_y = gy + max(lift, end_up)
            h = max(0.10, top_y - bot_y)

            # 7-point sculpted cross-section: lower rocker undercut -> sculpted door flank -> crisp shoulder line -> belt tumblehome
            door_sculpt = 0.014 if (wz_front + arch_r < z < wz_rear - arch_r) else 0.0
            p0 = (side_sign * w * 0.91, bot_y, z)
            p1 = (side_sign * (w * 0.985 - door_sculpt * 0.6), bot_y + h * 0.18, z)
            p2 = (side_sign * (w * 1.008 - door_sculpt * 0.3), bot_y + h * 0.42, z)
            p3 = (side_sign * w * 1.004, bot_y + h * 0.66, z)
            p4 = (side_sign * w * 0.988, bot_y + h * 0.80, z)
            p5 = (side_sign * w * 0.952, bot_y + h * 0.92, z)
            p6 = (side_sign * w * 0.892, top_y, z)
            grid.append([p0, p1, p2, p3, p4, p5, p6])
        return grid

    body_mb.add_grid(make_side_grid(1.0), flip=False, smooth=True)
    body_mb.add_grid(make_side_grid(-1.0), flip=True, smooth=True)

    def emit_deck_strip(z_list: list[float], crown_h: float):
        if len(z_list) < 2:
            return
        deck_grid = []
        for z in z_list:
            w = eval_body_plan_hw(z, hl, hw, style) * 0.892
            y_edge = eval_body_top_y(z, spec)
            row = []
            for s_frac in (-1.0, -0.72, -0.36, 0.0, 0.36, 0.72, 1.0):
                c = crown_h * (1.0 - s_frac * s_frac)
                # Modern German hood power domes (Mercedes / VW sculpted creases)
                if z < spec["cabin_front_z"] - 0.05 and abs(abs(s_frac) - 0.36) < 0.05:
                    c += 0.016 if style in ("merc_sedan", "merc_glc") else 0.013
                row.append((s_frac * w, y_edge + c, z))
            deck_grid.append(row)
        body_mb.add_grid(deck_grid, flip=True, smooth=True)

    hood_zs = [z for z in zs if z <= spec["cabin_front_z"] + 0.04]
    if hood_zs[-1] < spec["cabin_front_z"] + 0.02:
        hood_zs.append(spec["cabin_front_z"] + 0.02)
    emit_deck_strip(hood_zs, 0.048)

    trunk_zs = [z for z in zs if z >= spec["cabin_rear_z"] - 0.04]
    if trunk_zs[0] > spec["cabin_rear_z"] - 0.02:
        trunk_zs.insert(0, spec["cabin_rear_z"] - 0.02)
    emit_deck_strip(trunk_zs, 0.028 if style == "merc_sedan" else 0.022)

    def emit_end_cap(z_end: float, is_front: bool):
        w = eval_body_plan_hw(z_end, hl, hw, style)
        y_top = eval_body_top_y(z_end, spec)
        y_bot = gy + (0.038 if is_front else 0.048)
        bulge = -0.058 if is_front else 0.046
        cap_grid = []
        for v_frac, w_sc, b_sc in (
            (0.0, 0.91, 0.36),
            (0.18, 0.985, 0.82),
            (0.42, 1.008, 1.0),
            (0.66, 1.004, 0.94),
            (0.80, 0.988, 0.78),
            (0.92, 0.952, 0.50),
            (1.0, 0.892, 0.16),
        ):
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

            # Flared wheel-arch eyebrow lip (SUV anthracite cladding on GLC/Tiguan, sculpted body-colored lip on Golf/Sedan)
            lip_mb = trim_mb if style == "merc_glc" else body_mb
            lip_w = 0.056 if style == "merc_glc" else 0.030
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
                l_in.append((sgn * (w_at + 0.016), ly_i, lz_i))
                l_out.append((sgn * (w_at + 0.002), ly_o, lz_o))
            lip_mb.add_grid([l_in, l_out], flip=(sgn < 0), smooth=True)

    # Lower rocker sills with satin-chrome insert + sleek flush modern door handles
    sill_z0 = wz_front + arch_r + 0.01
    sill_z1 = wz_rear - arch_r - 0.01
    for sgn in (-1.0, 1.0):
        sx0 = sgn * hw * 0.88
        sx1 = sgn * hw * 0.985
        trim_mb.add_box(sx0, gy, sill_z0, sx1, gy + (0.11 if style == "merc_glc" else 0.068), sill_z1)
        if style in ("merc_sedan", "merc_glc"):
            chrome_mb.add_box(sgn * hw * 0.95, gy + 0.025, sill_z0 + 0.06, sgn * hw * 0.992, gy + 0.048, sill_z1 - 0.06)
        dh_y = spec["belt_y"] - 0.115
        dh_x0 = sgn * (hw * 0.978)
        dh_x1 = sgn * (hw * 1.012)
        for dz_h in (lerp(spec["cabin_front_z"], spec["cabin_rear_z"], 0.38), lerp(spec["cabin_front_z"], spec["cabin_rear_z"], 0.72)):
            body_mb.add_box(dh_x0, dh_y, dz_h - 0.072, dh_x1, dh_y + 0.028, dz_h + 0.072)
            chrome_mb.add_box(dh_x0 + sgn * 0.004, dh_y + 0.022, dz_h - 0.068, dh_x1 + sgn * 0.004, dh_y + 0.031, dz_h + 0.068)

    if style in ("merc_sedan", "merc_glc"):
        for sgn in (-1.0, 1.0):
            cx = sgn * hw * 0.896
            chrome_mb.add_box(
                cx - sgn * 0.008, spec["belt_y"] + 0.005, spec["cabin_front_z"] + 0.06,
                cx + sgn * 0.012, spec["belt_y"] + 0.028, spec["cabin_rear_z"] - 0.06,
            )


def add_greenhouse_and_interior(
    body_mb: MeshBuilder,
    trim_mb: MeshBuilder,
    chrome_mb: MeshBuilder,
    glass_mb: MeshBuilder,
    interior_mb: MeshBuilder,
    spec: dict,
):
    """Build sleek modern greenhouse with slim A/B/C pillars, crowned roof, semi-transparent curved tinted windows,
    aerodynamic wing mirrors with LED accent, roof spoiler, and visible sculpted interior cabin.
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
    top_hw = hw * (0.708 if style == "merc_sedan" else 0.735)
    roof_crown = 0.034

    # 1. Crowned metallic roof panel (with dark panoramic sunroof insert on Mercedes Sedan & GLC)
    roof_zs = [lerp(rf, rr, i / 5.0) for i in range(6)]
    roof_grid = []
    for rz in roof_zs:
        t = (rz - rf) / max(0.1, rr - rf)
        long_crown = 0.020 * math.sin(t * math.pi)
        tw = top_hw * (1.0 - 0.038 * t)
        row = []
        for sf in (-1.0, -0.68, -0.34, 0.0, 0.34, 0.68, 1.0):
            lat_crown = roof_crown * (1.0 - sf * sf)
            row.append((sf * tw, roof_y - 0.022 + long_crown + lat_crown, rz))
        roof_grid.append(row)
    body_mb.add_grid(roof_grid, flip=True, smooth=True)
    trim_mb.add_box(-top_hw * 0.94, roof_y - 0.052, rf + 0.05, top_hw * 0.94, roof_y - 0.022, rr - 0.04)
    # Glossy panoramic glass sunroof panel inset
    if style in ("merc_sedan", "merc_glc", "golf"):
        trim_mb.add_box(-top_hw * 0.68, roof_y + 0.008, rf + 0.14, top_hw * 0.68, roof_y + 0.018, lerp(rf, rr, 0.62))

    # Shark-fin roof antenna
    fin_z = rr - 0.22
    body_mb.add_beveled_prism(
        -0.024, 0.024, fin_z - 0.09, fin_z + 0.07, roof_y + 0.005,
        -0.009, 0.009, fin_z + 0.01, fin_z + 0.065, roof_y + 0.076,
        cap_bottom=False,
    )

    if style == "merc_glc":
        for sgn in (-1.0, 1.0):
            rx = sgn * (top_hw * 0.88)
            chrome_mb.add_box(rx - 0.020, roof_y + 0.024, rf + 0.12, rx + 0.020, roof_y + 0.052, rr - 0.06)
            for pz in (rf + 0.18, lerp(rf, rr, 0.52), rr - 0.12):
                trim_mb.add_box(rx - 0.018, roof_y - 0.01, pz - 0.04, rx + 0.018, roof_y + 0.028, pz + 0.04)

    if style in ("golf", "merc_glc"):
        sp_z0 = rr - 0.04
        sp_z1 = rr + (0.17 if style == "golf" else 0.14)
        body_mb.add_beveled_prism(
            -top_hw * 0.96, top_hw * 0.96, sp_z0, sp_z1, roof_y - 0.055,
            -top_hw * 0.92, top_hw * 0.92, sp_z0, sp_z1 - 0.02, roof_y + 0.006,
        )
        # Gloss-black side aero winglets on Golf/GLC rear hatch spoiler
        for sgn in (-1.0, 1.0):
            trim_mb.add_box(sgn * (top_hw * 0.94), roof_y - 0.22, rr - 0.02, sgn * (top_hw * 0.99), roof_y - 0.04, sp_z1 - 0.01)
        trim_mb.add_box(-0.20, roof_y - 0.060, sp_z1 - 0.04, 0.20, roof_y - 0.042, sp_z1 - 0.01)
    else:
        # Subtle AMG-Line aerodynamic trunk lip spoiler on Mercedes C/E-Class sedan
        body_mb.add_beveled_prism(
            -hw * 0.74, hw * 0.74, hl - 0.18, hl - 0.04, spec["rear_deck_y"] + 0.004,
            -hw * 0.70, hw * 0.70, hl - 0.12, hl - 0.03, spec["rear_deck_y"] + 0.044,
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
        add_pillar(body_mb, sgn, cf - 0.02, cf + 0.08, rf - 0.02, rf + 0.07, 0.050)
        add_pillar(trim_mb, sgn, bz_b - 0.05, bz_b + 0.05, tz_b - 0.045, tz_b + 0.045, 0.040)
        if style == "golf":
            add_pillar(body_mb, sgn, cr - 0.28, cr + 0.04, rr - 0.14, rr + 0.04, 0.072)
        elif style == "merc_sedan":
            # Sweeping Mercedes coupé-like C-pillar with full chrome greenhouse surround
            add_pillar(body_mb, sgn, cr - 0.24, cr + 0.04, rr - 0.13, rr + 0.03, 0.060)
            add_pillar(chrome_mb, sgn, cr - 0.27, cr - 0.23, rr - 0.16, rr - 0.12, 0.026)
            chrome_mb.add_box(sgn * (top_hw - 0.012), roof_y - 0.048, rf + 0.02, sgn * (top_hw + 0.010), roof_y - 0.024, rr - 0.04)
        else:
            cz_b = lerp(cf, cr, 0.74)
            cz_t = lerp(rf, rr, 0.74)
            add_pillar(trim_mb, sgn, cz_b - 0.035, cz_b + 0.035, cz_t - 0.03, cz_t + 0.03, 0.036)
            add_pillar(body_mb, sgn, cr - 0.22, cr + 0.03, rr - 0.14, rr + 0.03, 0.064)
            chrome_mb.add_box(sgn * (top_hw - 0.012), roof_y - 0.048, rf + 0.02, sgn * (top_hw + 0.010), roof_y - 0.024, rr - 0.04)

        rx_out = sgn * top_hw
        rx_in = sgn * (top_hw - 0.05)
        body_mb.add_box(min(rx_in, rx_out), roof_y - 0.055, rf, max(rx_in, rx_out), roof_y - 0.012, rr)

    # Aerodynamic sculpted side mirrors on sleek dark stalks with chrome/LED accent strip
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
        chrome_mb.add_box(min(mx0, mx1), mir_y + 0.045, mir_z - 0.064, max(mx0, mx1), mir_y + 0.058, mir_z - 0.042)

    # Curved Semi-Transparent Tinted Glazing
    ws_grid = []
    for v_i in range(4):
        vt = v_i / 3.0
        wz = lerp(cf + 0.03, rf + 0.02, vt)
        wy = lerp(belt_y + 0.02, roof_y - 0.035, vt)
        ww = lerp(bot_hw - 0.05, top_hw - 0.04, vt)
        row = []
        for sf in (-1.0, -0.5, 0.0, 0.5, 1.0):
            bow = -0.058 * (1.0 - sf * sf)
            row.append((sf * ww, wy + 0.015 * (1.0 - sf * sf), wz + bow))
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
            bow = 0.050 * (1.0 - sf * sf)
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
                x_bow = 0.018 * math.sin(vt * math.pi)
                row.append((sgn * (x_base + x_bow), y_pt, z_pt))
            sw_grid.append(row)
        glass_mb.add_grid(sw_grid, flip=(sgn < 0), smooth=True, double_sided=True)

    # Visible Sculpted Interior Cabin
    floor_y = gy + 0.12
    trim_mb.add_box(-hw * 0.78, floor_y, cf + 0.04, hw * 0.78, floor_y + 0.06, cr - 0.08)
    trim_mb.add_box(-0.13, floor_y + 0.05, cf + 0.08, 0.13, belt_y - 0.16, lerp(cf, cr, 0.65))
    dash_z0 = cf + 0.02
    dash_z1 = cf + 0.40
    trim_mb.add_box(-hw * 0.80, belt_y - 0.24, dash_z0, hw * 0.80, belt_y - 0.02, dash_z1)
    trim_mb.add_box(-0.56, belt_y - 0.02, dash_z0 + 0.06, -0.17, belt_y + 0.07, dash_z1 - 0.04)
    chrome_mb.add_box(-0.12, belt_y - 0.01, dash_z1 - 0.06, 0.20, belt_y + 0.105, dash_z1 - 0.02)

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

    front_grid = []
    for y in (y0, y1):
        row = [(x, y, surf_z(x) + sgn_z * outset) for x in xs]
        front_grid.append(row)
    mb.add_grid(front_grid, flip=is_front, smooth=True)

    back_z0 = surf_z(xs[0]) - sgn_z * depth
    back_z1 = surf_z(xs[-1]) - sgn_z * depth
    top_f = [(x, y1, surf_z(x) + sgn_z * outset) for x in xs]
    top_b = [(x, y1, surf_z(x) - sgn_z * depth) for x in xs]
    bot_f = [(x, y0, surf_z(x) + sgn_z * outset) for x in xs]
    bot_b = [(x, y0, surf_z(x) - sgn_z * depth) for x in xs]
    mb.add_grid([top_f, top_b], flip=(not is_front), smooth=False)
    mb.add_grid([bot_f, bot_b], flip=is_front, smooth=False)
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
    """Build iconic debadged modern German front grilles, lower intakes, diffusers, exhausts & modern LED optics."""
    hl = spec["length"] * 0.5
    hw = spec["width"] * 0.5
    gy = spec["ground_y"]
    nose_y = spec["hood_nose_y"]
    deck_y = spec["rear_deck_y"]
    style = spec["style"]

    wf = eval_body_plan_hw(-hl, hl, hw, style)
    wr_end = eval_body_plan_hw(hl, hl, hw, style)
    f_bulge = -0.058
    r_bulge = 0.046

    hl_l, hl_r = MeshBuilder(), MeshBuilder()
    tl_l, tl_r = MeshBuilder(), MeshBuilder()
    bl_fl, bl_fr = MeshBuilder(), MeshBuilder()
    bl_rl, bl_rr = MeshBuilder(), MeshBuilder()

    def fpanel(mb, x0, x1, y0, y1, out=0.012, dep=0.04):
        add_curved_fascia_panel(mb, x0, x1, y0, y1, -hl, f_bulge, wf, out, dep, True)

    def rpanel(mb, x0, x1, y0, y1, out=0.012, dep=0.04):
        add_curved_fascia_panel(mb, x0, x1, y0, y1, hl, r_bulge, wr_end, out, dep, False)

    if style == "golf":
        # Modern VW Golf Mk8.5 / ID-inspired: razor-slim upper gloss-black strip + continuous bright white LED light bar
        g_y0, g_y1 = nose_y - 0.135, nose_y - 0.042
        fpanel(trim_mb, -wf * 0.52, wf * 0.52, g_y0, g_y1, out=0.011)
        fpanel(drl_mb, -wf * 0.80, wf * 0.80, g_y1 - 0.022, g_y1 - 0.002, out=0.019)
        # Debadged dark-chrome circular centerpiece ring (zero brand emblem)
        cz = -hl + f_bulge - 0.022
        chrome_mb.add_cylinder_z(0.0, 0.5 * (g_y0 + g_y1), cz - 0.008, cz + 0.022, 0.052, 18)
        trim_mb.add_cylinder_z(0.0, 0.5 * (g_y0 + g_y1), cz - 0.012, cz + 0.018, 0.036, 16)

        # Sporty Mk8.5 wide lower honeycomb bumper intake + outer gloss-black C-blade air curtains
        fpanel(trim_mb, -wf * 0.78, wf * 0.78, gy + 0.055, g_y0 - 0.050, out=0.009)
        for sl_y in (gy + 0.095, gy + 0.150, gy + 0.205):
            fpanel(chrome_mb, -wf * 0.64, wf * 0.64, sl_y, sl_y + 0.011, out=0.016)
        for sgn in (-1.0, 1.0):
            ax0, ax1 = min(sgn * wf * 0.72, sgn * wf * 0.88), max(sgn * wf * 0.72, sgn * wf * 0.88)
            fpanel(trim_mb, ax0, ax1, gy + 0.07, g_y0 - 0.02, out=0.015)

        # IQ.LIGHT-style swept matrix LED headlights + integrated outer corner blinkers
        fpanel(hl_l, -wf * 0.84, -wf * 0.46, g_y0 - 0.012, g_y1 + 0.008, out=0.015)
        fpanel(hl_r, wf * 0.46, wf * 0.84, g_y0 - 0.012, g_y1 + 0.008, out=0.015)
        fpanel(bl_fl, -wf * 0.94, -wf * 0.82, g_y0 - 0.008, g_y1 + 0.004, out=0.016)
        fpanel(bl_fr, wf * 0.82, wf * 0.94, g_y0 - 0.008, g_y1 + 0.004, out=0.016)

        # Modern Golf Mk8.5 / ID continuous wrap-around LED tailbar + smoked accent + twin chrome exhausts
        ty0, ty1 = deck_y - 0.185, deck_y - 0.052
        rpanel(trim_mb, -wr_end * 0.86, wr_end * 0.86, ty0 - 0.008, ty1 + 0.008, out=0.011)
        rpanel(tl_l, -wr_end * 0.84, -0.02, ty0 + 0.030, ty0 + 0.072, out=0.017)
        rpanel(tl_r, 0.02, wr_end * 0.84, ty0 + 0.030, ty0 + 0.072, out=0.017)
        rpanel(tl_l, -wr_end * 0.84, -wr_end * 0.36, ty0, ty1, out=0.016)
        rpanel(tl_r, wr_end * 0.36, wr_end * 0.84, ty0, ty1, out=0.016)
        rpanel(bl_rl, -wr_end * 0.94, -wr_end * 0.82, ty0 + 0.01, ty1 - 0.01, out=0.016)
        rpanel(bl_rr, wr_end * 0.82, wr_end * 0.94, ty0 + 0.01, ty1 - 0.01, out=0.016)

        rpanel(trim_mb, -wr_end * 0.80, wr_end * 0.80, gy + 0.05, gy + 0.20, out=0.010)
        rpanel(chrome_mb, -wr_end * 0.66, wr_end * 0.66, gy + 0.175, gy + 0.195, out=0.016)
        for sgn in (-1.0, 1.0):
            ez = hl + r_bulge * (1.0 - 0.56 * 0.56)
            chrome_mb.add_cylinder_z(sgn * wr_end * 0.56, gy + 0.115, ez - 0.05, ez + 0.036, 0.044, 14)
            trim_mb.add_cylinder_z(sgn * wr_end * 0.56, gy + 0.115, ez - 0.03, ez + 0.040, 0.032, 12)

    elif style == "merc_sedan":
        # Modern Mercedes-Benz C/E-Class (W206/W214)-inspired: wide chrome-framed trapezoidal diamond grille
        gy0, gy1 = gy + 0.19, nose_y - 0.038
        fpanel(chrome_mb, -wf * 0.45, wf * 0.45, gy0 - 0.016, gy1 + 0.015, out=0.015)
        fpanel(trim_mb, -wf * 0.41, wf * 0.41, gy0, gy1, out=0.020)
        # Signature single horizontal chrome twin-wing louvre + subtle vertical diamond-pin pattern
        gy_mid = 0.5 * (gy0 + gy1)
        fpanel(chrome_mb, -wf * 0.40, wf * 0.40, gy_mid - 0.016, gy_mid + 0.016, out=0.026, dep=0.012)
        for si in range(-5, 6):
            if abs(si) <= 1:
                continue
            px = si * (wf * 0.070)
            fpanel(chrome_mb, px - 0.008, px + 0.008, gy0 + 0.025, gy_mid - 0.028, out=0.023, dep=0.010)
            fpanel(chrome_mb, px - 0.008, px + 0.008, gy_mid + 0.028, gy1 - 0.025, out=0.023, dep=0.010)
        # Debadged satin-chrome central medallion ring (zero 3-pointed star trademark!)
        cz = -hl + f_bulge - 0.026
        chrome_mb.add_cylinder_z(0.0, gy_mid, cz - 0.008, cz + 0.024, 0.062, 18)
        trim_mb.add_cylinder_z(0.0, gy_mid, cz - 0.012, cz + 0.020, 0.044, 16)

        # AMG-Line sculpted lower front splitter + wide corner air curtains with chrome flics
        fpanel(trim_mb, -wf * 0.46, wf * 0.46, gy + 0.045, gy0 - 0.032, out=0.010)
        fpanel(chrome_mb, -wf * 0.72, wf * 0.72, gy + 0.042, gy + 0.062, out=0.016)
        for sgn in (-1.0, 1.0):
            cx0, cx1 = min(sgn * wf * 0.52, sgn * wf * 0.84), max(sgn * wf * 0.52, sgn * wf * 0.84)
            fpanel(trim_mb, cx0, cx1, gy + 0.065, gy0 + 0.03, out=0.011)
            fpanel(chrome_mb, cx0 + 0.02, cx1 - 0.02, gy + 0.13, gy + 0.15, out=0.018)

        # Swept Mercedes Digital Light LED headlights + crisp angular upper brow DRL
        hly0, hly1 = nose_y - 0.145, nose_y - 0.035
        fpanel(hl_l, -wf * 0.84, -wf * 0.46, hly0, hly1, out=0.015)
        fpanel(hl_r, wf * 0.46, wf * 0.84, hly0, hly1, out=0.015)
        fpanel(drl_mb, -wf * 0.82, -wf * 0.47, hly1 - 0.020, hly1 + 0.006, out=0.021)
        fpanel(drl_mb, wf * 0.47, wf * 0.82, hly1 - 0.020, hly1 + 0.006, out=0.021)
        fpanel(bl_fl, -wf * 0.94, -wf * 0.82, hly0, hly1 - 0.005, out=0.016)
        fpanel(bl_fr, wf * 0.82, wf * 0.94, hly0, hly1 - 0.005, out=0.016)

        # Sleek horizontal two-piece Mercedes C/E-Class wrap-around LED taillights + chrome trunk strip
        ty0, ty1 = deck_y - 0.180, deck_y - 0.048
        rpanel(chrome_mb, -wr_end * 0.78, wr_end * 0.78, ty1 + 0.004, ty1 + 0.022, out=0.016)
        rpanel(trim_mb, -wr_end * 0.42, wr_end * 0.42, ty0 + 0.034, ty1 - 0.026, out=0.012)
        rpanel(tl_l, -wr_end * 0.84, -wr_end * 0.30, ty0, ty1, out=0.016)
        rpanel(tl_r, wr_end * 0.30, wr_end * 0.84, ty0, ty1, out=0.016)
        rpanel(bl_rl, -wr_end * 0.94, -wr_end * 0.82, ty0 + 0.015, ty1 - 0.015, out=0.016)
        rpanel(bl_rr, wr_end * 0.82, wr_end * 0.94, ty0 + 0.015, ty1 - 0.015, out=0.016)

        # Sculpted sport rear diffuser + integrated dual trapezoidal chrome exhaust finishers
        rpanel(trim_mb, -wr_end * 0.82, wr_end * 0.82, gy + 0.045, gy + 0.21, out=0.010)
        for sgn in (-1.0, 1.0):
            ex0, ex1 = min(sgn * wr_end * 0.46, sgn * wr_end * 0.72), max(sgn * wr_end * 0.46, sgn * wr_end * 0.72)
            rpanel(chrome_mb, ex0, ex1, gy + 0.08, gy + 0.175, out=0.020)
            rpanel(trim_mb, ex0 + 0.018, ex1 - 0.018, gy + 0.098, gy + 0.158, out=0.024, dep=0.01)

    else:
        # Modern Mercedes-Benz GLC (X254) / VW Tiguan-inspired luxury crossover: chrome-framed grille + LED strip
        gy0, gy1 = gy + 0.24, nose_y - 0.042
        fpanel(chrome_mb, -wf * 0.48, wf * 0.48, gy0 - 0.018, gy1 + 0.016, out=0.015)
        fpanel(trim_mb, -wf * 0.44, wf * 0.44, gy0, gy1, out=0.020)
        gy_mid = 0.5 * (gy0 + gy1)
        fpanel(chrome_mb, -wf * 0.43, wf * 0.43, gy_mid + 0.016, gy_mid + 0.040, out=0.026, dep=0.012)
        fpanel(chrome_mb, -wf * 0.43, wf * 0.43, gy_mid - 0.040, gy_mid - 0.016, out=0.026, dep=0.012)
        fpanel(drl_mb, -wf * 0.46, wf * 0.46, gy1 + 0.002, gy1 + 0.018, out=0.020)
        # Debadged sculpted round chrome medallion ring at grille center
        cz = -hl + f_bulge - 0.028
        chrome_mb.add_cylinder_z(0.0, gy_mid, cz - 0.008, cz + 0.025, 0.066, 18)
        trim_mb.add_cylinder_z(0.0, gy_mid, cz - 0.012, cz + 0.020, 0.046, 16)

        # Brushed-aluminum front SUV skid-plate underguard & lower air intake
        fpanel(chrome_mb, -wf * 0.54, wf * 0.54, gy + 0.04, gy + 0.14, out=0.014)
        fpanel(trim_mb, -wf * 0.78, wf * 0.78, gy + 0.13, gy0 - 0.032, out=0.009)

        # Swept Digital Light LED headlights with crisp upper eyebrow DRL
        hly0, hly1 = nose_y - 0.165, nose_y - 0.032
        fpanel(hl_l, -wf * 0.84, -wf * 0.48, hly0, hly1, out=0.015)
        fpanel(hl_r, wf * 0.48, wf * 0.84, hly0, hly1, out=0.015)
        fpanel(drl_mb, -wf * 0.82, -wf * 0.48, hly1 - 0.020, hly1 + 0.008, out=0.020)
        fpanel(drl_mb, wf * 0.48, wf * 0.82, hly1 - 0.020, hly1 + 0.008, out=0.020)
        fpanel(bl_fl, -wf * 0.94, -wf * 0.82, hly0 + 0.01, hly1 - 0.015, out=0.016)
        fpanel(bl_fr, wf * 0.82, wf * 0.94, hly0 + 0.01, hly1 - 0.015, out=0.016)

        # Full-width gloss-black & crimson wrap-around GLC / Tiguan LED rear light bar
        ty0, ty1 = deck_y - 0.185, deck_y - 0.052
        rpanel(trim_mb, -wr_end * 0.85, wr_end * 0.85, ty0 - 0.006, ty1 + 0.006, out=0.011)
        rpanel(tl_l, -wr_end * 0.84, -0.02, ty0 + 0.036, ty0 + 0.072, out=0.017)
        rpanel(tl_r, 0.02, wr_end * 0.84, ty0 + 0.036, ty0 + 0.072, out=0.017)
        rpanel(tl_l, -wr_end * 0.84, -wr_end * 0.34, ty0, ty1, out=0.016)
        rpanel(tl_r, wr_end * 0.34, wr_end * 0.84, ty0, ty1, out=0.016)
        rpanel(bl_rl, -wr_end * 0.94, -wr_end * 0.82, ty0 + 0.015, ty1 - 0.015, out=0.016)
        rpanel(bl_rr, wr_end * 0.82, wr_end * 0.94, ty0 + 0.015, ty1 - 0.015, out=0.016)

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
    """Generate a modern aerodynamic Euro-6 German commercial truck (Actros / MAN TGX class, Category C1/C, debadged)."""
    vid = "box_truck_c"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)

    L = 7.60
    W = 2.48
    H = 3.34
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
        {"name": "cab_paint", "pbrMetallicRoughness": {"baseColorFactor": [0.09, 0.24, 0.46, 1.0], "metallicFactor": 0.72, "roughnessFactor": 0.18}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.11, 0.12, 0.15, 1.0], "metallicFactor": 0.18, "roughnessFactor": 0.58}},
        {"name": "tinted_glass", "pbrMetallicRoughness": {"baseColorFactor": [0.11, 0.19, 0.27, 0.52], "metallicFactor": 0.18, "roughnessFactor": 0.06}, "alphaMode": "BLEND"},
        {"name": "tire_rubber", "pbrMetallicRoughness": {"baseColorFactor": [0.09, 0.095, 0.10, 1.0], "metallicFactor": 0.02, "roughnessFactor": 0.88}},
        {"name": "alloy_chrome", "pbrMetallicRoughness": {"baseColorFactor": [0.86, 0.88, 0.92, 1.0], "metallicFactor": 0.92, "roughnessFactor": 0.14}},
        {"name": "headlight_lens", "pbrMetallicRoughness": {"baseColorFactor": [0.96, 0.98, 1.00, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.08}},
        {"name": "taillight_red", "pbrMetallicRoughness": {"baseColorFactor": [0.88, 0.07, 0.07, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.14}},
        {"name": "blinker_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.56, 0.04, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.05, "roughnessFactor": 0.28}},
        {"name": "cargo_white", "pbrMetallicRoughness": {"baseColorFactor": [0.94, 0.96, 0.98, 1.0], "metallicFactor": 0.20, "roughnessFactor": 0.26}},
        {"name": "contour_yellow", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.78, 0.08, 1.0], "metallicFactor": 0.12, "roughnessFactor": 0.22}},
        {"name": "drl_accent", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.99, 1.00, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.06}},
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

    # 1. Heavy steel ladder chassis + cylindrical aluminum fuel tank + AdBlue tank + EU aluminum side underrun bars
    trim_mb.add_box(-0.56, 0.68, -hl + 0.18, 0.56, 0.98, hl - 0.10)
    chrome_mb.add_cylinder_z(0.84, 0.74, -0.96, 0.42, 0.25, segs=18)
    trim_mb.add_box(0.58, 0.50, -0.78, 1.09, 0.98, -0.72)  # fuel tank strap 1
    trim_mb.add_box(0.58, 0.50, 0.18, 1.09, 0.98, 0.24)    # fuel tank strap 2
    trim_mb.add_box(-1.10, 0.56, -0.92, -0.58, 0.96, 0.28) # battery/air-reservoir + AdBlue
    for sgn in (-1.0, 1.0):
        x0 = sgn * (hw - 0.09)
        x1 = sgn * (hw - 0.02)
        chrome_mb.add_box(x0, 0.46, -1.32, x1, 0.57, 1.06)
        chrome_mb.add_box(x0, 0.66, -1.32, x1, 0.77, 1.06)
        trim_mb.add_box(sgn * (hw - 0.12), 0.46, -1.10, sgn * (hw - 0.06), 0.98, -1.04)
        trim_mb.add_box(sgn * (hw - 0.12), 0.46, 0.78, sgn * (hw - 0.06), 0.98, 0.84)
        # Curved rear dual-wheel mudguard arch + rubber mudflaps
        arch_in, arch_out = [], []
        for i in range(11):
            a = math.pi * (i / 10.0)
            lz = wz_rear - math.cos(a) * 0.58
            ly = wr + math.sin(a) * 0.58
            arch_in.append((sgn * (hw - 0.48), ly, lz))
            arch_out.append((sgn * (hw + 0.01), ly, lz))
        trim_mb.add_grid([arch_in, arch_out], flip=(sgn < 0), smooth=True, double_sided=True)
        trim_mb.add_box(sgn * (hw - 0.46), 0.28, wz_rear + 0.56, sgn * hw, 0.86, wz_rear + 0.61)

    # 2. Modern Sculpted Aero Cab-Over Cabin (Actros / MAN TGX inspired, smoothly rounded front corners & raked glass)
    cab_hw = 1.18
    cab_z0, cab_z1 = -hl + 0.04, -1.66
    # Curved multi-station lower cab front mask (smooth aero corners)
    front_rows = []
    for vy, y_v, inset_x, z_off in (
        (0.0, 0.82, 0.02, 0.00),
        (0.35, 1.15, 0.01, -0.025),
        (0.70, 1.48, 0.02, -0.010),
        (1.0, 1.74, 0.04, 0.055),
    ):
        w_cur = cab_hw - inset_x
        row = []
        for sf in (-1.0, -0.82, -0.52, 0.0, 0.52, 0.82, 1.0):
            corner_z = 0.095 * (sf ** 4)
            row.append((sf * w_cur, y_v, cab_z0 + z_off + corner_z))
        front_rows.append(row)
    cab_mb.add_grid(front_rows, flip=True, smooth=True)

    # Lower cab body sides & rear bulkhead + sculpted front wheel arch fenders
    cab_mb.add_beveled_prism(-cab_hw, cab_hw, cab_z0 + 0.08, cab_z1, 0.82, -cab_hw + 0.03, cab_hw - 0.03, cab_z0 + 0.12, cab_z1, 1.74)
    for sgn in (-1.0, 1.0):
        # Sculpted front wheel arch eyebrow + recessed chrome boarding steps
        f_in, f_out = [], []
        for i in range(11):
            a = math.pi * (i / 10.0)
            lz = wz_front - math.cos(a) * 0.56
            ly = wr + math.sin(a) * 0.56
            f_in.append((sgn * (cab_hw - 0.18), ly, lz))
            f_out.append((sgn * (cab_hw + 0.03), ly, lz))
        trim_mb.add_grid([f_in, f_out], flip=(sgn < 0), smooth=True, double_sided=True)
        # Boarding steps tucked neatly behind front bumper
        chrome_mb.add_box(sgn * (cab_hw - 0.08), 0.52, cab_z0 + 0.42, sgn * (cab_hw + 0.01), 0.57, cab_z0 + 0.92)
        chrome_mb.add_box(sgn * (cab_hw - 0.08), 0.74, cab_z0 + 0.42, sgn * (cab_hw + 0.01), 0.79, cab_z0 + 0.92)
        # Sculpted aero corner air-curtain fins on cab corners
        trim_mb.add_box(sgn * (cab_hw - 0.03), 1.04, cab_z0 + 0.02, sgn * (cab_hw + 0.025), 1.66, cab_z0 + 0.16)
        # Side door handle & vertical aero cab-to-box side wind extender
        trim_mb.add_box(sgn * (cab_hw - 0.01), 1.48, cab_z1 + 0.22, sgn * (cab_hw + 0.025), 1.54, cab_z1 + 0.42)
        cab_mb.add_beveled_prism(
            sgn * (cab_hw - 0.06), sgn * (cab_hw + 0.02), cab_z1 - 0.10, cab_z1 + 0.16, 1.10,
            sgn * (cab_hw - 0.04), sgn * (cab_hw + 0.05), cab_z1 - 0.04, cab_z1 + 0.18, 2.74,
        )

    # Slim aerodynamic A-pillars, rear cab wall & crowned cab roof
    cab_mb.add_beveled_prism(-cab_hw + 0.04, -cab_hw + 0.15, cab_z0 + 0.10, cab_z0 + 0.24, 1.72, -cab_hw + 0.10, -cab_hw + 0.20, cab_z0 + 0.26, cab_z0 + 0.38, 2.60)
    cab_mb.add_beveled_prism(cab_hw - 0.15, cab_hw - 0.04, cab_z0 + 0.10, cab_z0 + 0.24, 1.72, cab_hw - 0.20, cab_hw - 0.10, cab_z0 + 0.26, cab_z0 + 0.38, 2.60)
    cab_mb.add_box(-cab_hw + 0.04, 1.72, cab_z1 - 0.22, cab_hw - 0.04, 2.68, cab_z1)
    cab_mb.add_beveled_prism(-cab_hw + 0.04, cab_hw - 0.04, cab_z0 + 0.20, cab_z1, 2.58, -cab_hw + 0.12, cab_hw - 0.12, cab_z0 + 0.34, cab_z1, 2.78)

    # Smoothly curved aerodynamic roof wind spoiler seamlessly flowing up to 3.34 m cargo box!
    fair_grid = []
    for i in range(6):
        t = i / 5.0
        fz = lerp(cab_z0 + 0.48, cab_z1 + 0.08, t)
        fy = lerp(2.74, H - 0.02, math.sin(t * math.pi * 0.5) ** 0.82)
        fw = lerp(cab_hw - 0.14, hw - 0.04, t)
        row = [(sf * fw, fy + 0.03 * (1.0 - sf * sf), fz) for sf in (-1.0, -0.5, 0.0, 0.5, 1.0)]
        fair_grid.append(row)
    cab_mb.add_grid(fair_grid, flip=True, smooth=True)
    cab_mb.add_beveled_prism(-cab_hw + 0.14, cab_hw - 0.14, cab_z0 + 0.58, cab_z1 + 0.04, 2.74, -hw + 0.06, hw - 0.06, cab_z1 - 0.24, cab_z1 + 0.06, H - 0.03)

    # Tinted aero sun visor above curved windshield + 5 roof clearance marker lamps
    trim_mb.add_beveled_prism(-cab_hw + 0.08, cab_hw - 0.08, cab_z0 + 0.06, cab_z0 + 0.26, 2.50, -cab_hw + 0.10, cab_hw - 0.10, cab_z0 + 0.14, cab_z0 + 0.30, 2.64)
    for mx in (-0.90, -0.22, 0.0, 0.22, 0.90):
        drl_mb.add_box(mx - 0.045, 2.63, cab_z0 + 0.07, mx + 0.045, 2.68, cab_z0 + 0.14)

    # Curved panoramic raked cab windshield + side door glazing
    ws_rows = []
    for vi in range(4):
        vt = vi / 3.0
        wy = lerp(1.74, 2.54, vt)
        wz = lerp(cab_z0 + 0.07, cab_z0 + 0.24, vt)
        ww = lerp(cab_hw - 0.12, cab_hw - 0.17, vt)
        ws_rows.append([(sf * ww, wy, wz + 0.065 * (sf * sf)) for sf in (-1.0, -0.5, 0.0, 0.5, 1.0)])
    glass_mb.add_grid(ws_rows, flip=True, smooth=True, double_sided=True)
    for sgn in (-1.0, 1.0):
        gx = sgn * (cab_hw - 0.03)
        glass_mb.add_quad_2sided((gx, 1.74, cab_z1 - 0.22), (gx, 1.74, cab_z0 + 0.24),
                                 (gx, 2.52, cab_z0 + 0.34), (gx, 2.52, cab_z1 - 0.22))

    # Signature Actros / MAN TGX V-tapered multi-slat chrome aero front radiator grille + lower bumper
    trim_mb.add_beveled_prism(-cab_hw - 0.02, cab_hw + 0.02, -hl, cab_z0 + 0.26, 0.42, -cab_hw, cab_hw, -hl - 0.02, cab_z0 + 0.22, 0.86)
    trim_mb.add_beveled_prism(-0.94, 0.94, -hl - 0.015, cab_z0 + 0.08, 0.90, -1.00, 1.00, -hl + 0.01, cab_z0 + 0.10, 1.66)
    for idx_b, gy_bar in enumerate((0.98, 1.14, 1.30, 1.46, 1.60)):
        bw = 0.80 + idx_b * 0.042
        chrome_mb.add_box(-bw, gy_bar, -hl - 0.034, bw, gy_bar + 0.042, cab_z0 + 0.05)
    # Debadged satin-chrome emblem ring bar
    chrome_mb.add_cylinder_z(0.0, 1.54, -hl - 0.042, -hl - 0.01, 0.072, 18)
    trim_mb.add_cylinder_z(0.0, 1.54, -hl - 0.046, -hl - 0.012, 0.050, 16)

    # Modern sleek MirrorCam / aerodynamic commercial mirrors on tubular arms
    for sgn in (-1.0, 1.0):
        trim_mb.add_tube((sgn * (cab_hw - 0.05), 2.48, cab_z0 + 0.28), (sgn * (cab_hw + 0.28), 2.48, cab_z0 + 0.24), 0.022, 0.018, 10)
        trim_mb.add_tube((sgn * (cab_hw - 0.03), 1.82, cab_z0 + 0.28), (sgn * (cab_hw + 0.26), 1.82, cab_z0 + 0.24), 0.020, 0.018, 10)
        cab_mb.add_beveled_prism(
            min(sgn * (cab_hw + 0.22), sgn * (cab_hw + 0.31)), max(sgn * (cab_hw + 0.22), sgn * (cab_hw + 0.31)),
            cab_z0 + 0.20, cab_z0 + 0.36, 1.78,
            min(sgn * (cab_hw + 0.24), sgn * (cab_hw + 0.30)), max(sgn * (cab_hw + 0.24), sgn * (cab_hw + 0.30)),
            cab_z0 + 0.22, cab_z0 + 0.34, 2.48,
        )
        chrome_mb.add_box(sgn * (cab_hw + 0.24), 1.84, cab_z0 + 0.34, sgn * (cab_hw + 0.29), 2.42, cab_z0 + 0.37)

    # 3. Insulated Modern Euro Box Cargo Body (chamfered brushed aluminum corner frame + ECE R104 yellow tape)
    box_z0, box_z1 = -1.54, hl
    box_y0, box_y1 = 1.06, H
    cargo_mb.add_box(-hw, box_y0, box_z0, hw, box_y1, box_z1)
    chrome_mb.add_box(-hw - 0.018, box_y0, box_z0 - 0.018, hw + 0.018, box_y0 + 0.08, box_z1 + 0.018)
    chrome_mb.add_box(-hw - 0.018, box_y1 - 0.07, box_z0 - 0.018, hw + 0.018, box_y1 + 0.018, box_z1 + 0.018)
    for sgn in (-1.0, 1.0):
        # Vertical aluminum corner extrusions & sleek reflective contour stripe
        chrome_mb.add_box(sgn * (hw - 0.02), box_y0, box_z0 - 0.018, sgn * (hw + 0.018), box_y1, box_z0 + 0.06)
        chrome_mb.add_box(sgn * (hw - 0.02), box_y0, box_z1 - 0.06, sgn * (hw + 0.018), box_y1, box_z1 + 0.018)
        x_out = sgn * (hw + 0.012)
        stripe_mb.add_box(min(x_out, sgn * hw), box_y0 + 0.11, box_z0 + 0.10, max(x_out, sgn * hw), box_y0 + 0.18, box_z1 - 0.10)
    stripe_mb.add_box(-hw + 0.08, box_y0 + 0.08, box_z1, hw - 0.08, box_y0 + 0.15, box_z1 + 0.014)
    stripe_mb.add_box(-hw + 0.08, box_y1 - 0.14, box_z1, hw - 0.08, box_y1 - 0.07, box_z1 + 0.014)
    trim_mb.add_box(-0.016, box_y0 + 0.14, box_z1, 0.016, box_y1 - 0.12, box_z1 + 0.018)
    for rx_bar in (-0.34, 0.34):
        chrome_mb.add_cylinder_y(rx_bar, box_z1 + 0.028, box_y0 + 0.22, box_y1 - 0.22, 0.018, segs=10)
    trim_mb.add_box(-hw + 0.04, 0.44, hl - 0.18, hw - 0.04, 0.74, hl + 0.04)

    # 4. Modern C-Shaped LED DRL Headlights, Recessed LED Taillights & Blinkers
    hl_l.add_box(-1.04, 0.56, -hl - 0.028, -0.58, 0.78, cab_z0 + 0.06)
    hl_r.add_box(0.58, 0.56, -hl - 0.028, 1.04, 0.78, cab_z0 + 0.06)
    # C-shaped bright white LED DRL signature around headlamps
    drl_mb.add_box(-1.05, 0.78, -hl - 0.032, -0.56, 0.82, cab_z0 + 0.04)
    drl_mb.add_box(0.56, 0.78, -hl - 0.032, 1.05, 0.82, cab_z0 + 0.04)
    drl_mb.add_box(-1.05, 0.52, -hl - 0.032, -0.56, 0.56, cab_z0 + 0.04)
    drl_mb.add_box(0.56, 0.52, -hl - 0.032, 1.05, 0.56, cab_z0 + 0.04)
    bl_fl.add_box(-1.16, 0.56, -hl - 0.024, -1.04, 0.80, cab_z0 + 0.10)
    bl_fr.add_box(1.04, 0.56, -hl - 0.024, 1.16, 0.80, cab_z0 + 0.10)

    tl_l.add_box(-1.12, 0.48, hl + 0.02, -0.76, 0.68, hl + 0.072)
    tl_r.add_box(0.76, 0.48, hl + 0.02, 1.12, 0.68, hl + 0.072)
    bl_rl.add_box(-1.22, 0.48, hl + 0.02, -1.12, 0.68, hl + 0.072)
    bl_rr.add_box(1.12, 0.48, hl + 0.02, 1.22, 0.68, hl + 0.072)

    # 5. Crisp "maureranton.com" rear Euro bumper plate
    badge_mb = MeshBuilder()
    plate_hw = 0.66
    py0, py1 = 0.44, 0.74
    pz = hl + 0.064
    trim_mb.add_box(-plate_hw - 0.02, py0 - 0.015, hl + 0.02, plate_hw + 0.02, py1 + 0.015, pz - 0.005)
    badge_mb.add_quad(
        (-plate_hw, py0, pz), (plate_hw, py0, pz), (plate_hw, py1, pz), (-plate_hw, py1, pz),
        uv0=(0.0, 1.0), uv1=(1.0, 1.0), uv2=(1.0, 0.0), uv3=(0.0, 0.0),
    )

    # 6. Heavy 10-Lug Commercial Truck Wheels (front singles + dual rear heavy tires)
    wt_fl, wb_fl, wr_fl, wc_fl = build_wheel_meshes(wr, tire_hw, -1.0, "truck")
    wt_fr, wb_fr, wr_fr, wc_fr = build_wheel_meshes(wr, tire_hw, 1.0, "truck")
    wt_rl, wb_rl, wr_rl, wc_rl = build_wheel_meshes(wr, tire_hw * 1.48, -1.0, "truck")
    wt_rr, wb_rr, wr_rr, wc_rr = build_wheel_meshes(wr, tire_hw * 1.48, 1.0, "truck")

    # 7. High-vantage Cab Cockpit Interior + Steering Wheel
    sw_rim, sw_acc = build_steering_wheel()
    cockpit_mb = MeshBuilder()
    screen_mb = MeshBuilder()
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
        "en": "Euro-6 Aero Box Truck (Actros / TGX · 12t C)",
        "de": "Euro-6 Aero Koffer-LKW (Actros / TGX · 12 t C)",
        "ru": "Евро-6 Аэро Фургон (Actros / TGX · 12 т C)",
        "es": "Camión Aero Euro-6 (Actros / TGX · 12 t C)",
        "fr": "Camion Porteur Aéro Euro-6 (Actros / TGX · 12 t C)",
    }
    desc_i18n = {
        "en": "Modern 7.6 m aerodynamic European cab-over truck (C1/C) with C-shaped LED DRLs, aero fairing & 10-lug commercial wheels.",
        "de": "Moderner aerodynamischer 7,6-m-Verteiler-LKW (Klasse C1/C) mit C-LED-Tagfahrlicht, Dachspoiler & 10-Loch-Felgen.",
        "ru": "Современный европейский грузовик 7,6 м (C1/C) с аэродинамической кабиной, C-образной LED-оптикой и обтекателем.",
        "es": "Camión europeo moderno de 7,6 m (Clase C1/C) con cabina aerodinámica, luces LED y deflector de techo.",
        "fr": "Camion porteur européen moderne de 7,6 m (Cat. C1/C) à cabine aérodynamique, feux LED et déflecteur de toit.",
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
            "drag_coeff": 0.56,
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
        "body_rgb": [0.09, 0.24, 0.46],
    }


def generate_suv_trailer(out_root: Path) -> dict:
    """Create Category BE vehicle package (Stuttgart Crossover + Tandem Box Trailer, reuses family_suv/model.glb)."""
    vid = "suv_trailer"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)

    name_i18n = {
        "en": "Stuttgart Crossover + Aero Tandem Trailer (BE)",
        "de": "Stuttgart SUV + Aero-Tandemanhänger (BE)",
        "ru": "Штутгарт Кроссовер + Двухосный прицеп (BE)",
        "es": "SUV Stuttgart + Remolque Tándem (BE)",
        "fr": "SUV Stuttgart + Remorque Tandem (BE)",
    }
    desc_i18n = {
        "en": "Real articulated tow-hitch physics with 4.2 m aero tandem box trailer, mirror visibility & StVO 80 km/h trailer limit.",
        "de": "Realistische Anhänger-Knickphysik mit 4,2 m Aero-Tandemanhänger, Spiegelblick & 80 km/h StVO-Tempolimit.",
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
            "length_m": 4.68,
            "width_m": 1.89,
            "height_m": 1.63,
            "wheelbase_m": 2.88,
            "track_width_m": 1.62,
            "ground_clearance_m": 0.205,
            "mass_kg": 3150,
        },
        "hitch": {"supported": True, "pos": [0.0, 0.39, 2.49]},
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
            "engine_power_kw": 155,
            "max_speed_kmh": 110,
            "max_steer_deg": 35.0,
            "accel_mps2": 3.40,
            "brake_mps2": 7.6,
            "drag_coeff": 0.42,
            "default_transmission": "auto",
            "supports_manual": True,
        },
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {vid}/vehicle.json (reuses family_suv/model.glb + procedural 3D aero tandem trailer)")

    return {
        "id": vid,
        "license_category": "BE",
        "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": "assets/vehicles/family_suv/model.glb",
        "name": name_i18n,
        "description": desc_i18n,
        "power_kw": 155,
        "length_m": 8.9,
        "mass_kg": 3150,
        "body_rgb": [0.62, 0.09, 0.14],
    }


def generate_city_scooter(out_root: Path, plate_png: bytes) -> dict:
    """Generate a modern aerodynamic European electric/urban 45 km/h scooter (Category AM, AGPLv3 debadged)."""
    vid = "city_scooter_am"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)

    L = 1.90
    W = 0.72
    H = 1.14
    wr = 0.255
    tire_hw = 0.056
    wz_front = -0.64
    wz_rear = 0.62

    materials = [
        {"name": "body_paint", "pbrMetallicRoughness": {"baseColorFactor": [0.08, 0.56, 0.80, 1.0], "metallicFactor": 0.72, "roughnessFactor": 0.16}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.11, 0.12, 0.14, 1.0], "metallicFactor": 0.18, "roughnessFactor": 0.56}},
        {"name": "tinted_glass", "pbrMetallicRoughness": {"baseColorFactor": [0.14, 0.22, 0.30, 0.44], "metallicFactor": 0.14, "roughnessFactor": 0.06}, "alphaMode": "BLEND"},
        {"name": "tire_rubber", "pbrMetallicRoughness": {"baseColorFactor": [0.09, 0.095, 0.10, 1.0], "metallicFactor": 0.02, "roughnessFactor": 0.88}},
        {"name": "alloy_chrome", "pbrMetallicRoughness": {"baseColorFactor": [0.87, 0.89, 0.92, 1.0], "metallicFactor": 0.92, "roughnessFactor": 0.14}},
        {"name": "headlight_lens", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.99, 1.00, 1.0], "metallicFactor": 0.08, "roughnessFactor": 0.06}},
        {"name": "taillight_red", "pbrMetallicRoughness": {"baseColorFactor": [0.88, 0.08, 0.08, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.14}},
        {"name": "blinker_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.58, 0.04, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.05, "roughnessFactor": 0.28}},
        {"name": "saddle_leather", "pbrMetallicRoughness": {"baseColorFactor": [0.18, 0.16, 0.15, 1.0], "metallicFactor": 0.04, "roughnessFactor": 0.74}},
        {"name": "drl_accent", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.99, 1.00, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.06}},
    ]

    body_mb = MeshBuilder()
    trim_mb = MeshBuilder()
    chrome_mb = MeshBuilder()
    glass_mb = MeshBuilder()
    saddle_mb = MeshBuilder()
    drl_mb = MeshBuilder()
    hl_l, hl_r = MeshBuilder(), MeshBuilder()
    tl_l, tl_r = MeshBuilder(), MeshBuilder()
    bl_fl, bl_fr = MeshBuilder(), MeshBuilder()
    bl_rl, bl_rr = MeshBuilder(), MeshBuilder()

    # 1. Contoured step-through floorboard + center battery spine
    trim_mb.add_box(-0.21, 0.22, -0.34, 0.21, 0.29, 0.30)
    trim_mb.add_beveled_prism(-0.08, 0.08, -0.34, 0.24, 0.28, -0.06, 0.06, -0.30, 0.22, 0.37)
    body_mb.add_beveled_prism(-0.24, 0.24, -0.36, 0.34, 0.19, -0.22, 0.22, -0.34, 0.32, 0.25)

    # 2. Smoothly sculpted aerodynamic curved front leg-shield apron (multi-station loft!)
    apron_grid = []
    for i in range(6):
        t = i / 5.0
        ay = lerp(0.28, 0.95, t)
        az = lerp(-0.62, -0.46, t) - 0.05 * math.sin(t * math.pi)
        aw = lerp(0.18, 0.24, math.sin(t * math.pi * 0.65))
        row = [(sf * aw, ay, az + 0.065 * (sf * sf)) for sf in (-1.0, -0.6, 0.0, 0.6, 1.0)]
        apron_grid.append(row)
    body_mb.add_grid(apron_grid, flip=True, smooth=True)
    # Inner leg-shield backing
    trim_mb.add_beveled_prism(-0.21, 0.21, -0.48, -0.32, 0.27, -0.19, 0.19, -0.42, -0.28, 0.92)
    # Curved aero front mudguard hugging front wheel
    fend_grid = []
    for i in range(9):
        a = lerp(0.35, 2.35, i / 8.0)
        fy = wr + math.sin(a) * (wr + 0.042)
        fz = wz_front - math.cos(a) * (wr + 0.042)
        row = [(sf * 0.085, fy - 0.015 * (sf * sf), fz) for sf in (-1.0, -0.5, 0.0, 0.5, 1.0)]
        fend_grid.append(row)
    body_mb.add_grid(fend_grid, flip=True, smooth=True, double_sided=True)

    # Cylindrical telescopic front forks
    for sgn in (-1.0, 1.0):
        chrome_mb.add_tube((sgn * 0.075, wr, wz_front), (sgn * 0.075, 0.94, -0.46), 0.022, 0.020, 10)

    # Sleek handlebar fairing, ergonomic grips, tubular mirror stalks & curved flyscreen
    body_mb.add_beveled_prism(-0.17, 0.17, -0.53, -0.33, 0.93, -0.14, 0.14, -0.48, -0.33, 1.04)
    trim_mb.add_tube((-0.34, 0.98, -0.40), (0.34, 0.98, -0.40), 0.024, 0.024, 12)
    for sgn in (-1.0, 1.0):
        chrome_mb.add_tube((sgn * 0.22, 1.01, -0.41), (sgn * 0.28, 1.15, -0.41), 0.008, 0.008, 8)
        trim_mb.add_beveled_prism(min(sgn * 0.22, sgn * 0.34), max(sgn * 0.22, sgn * 0.34), -0.43, -0.39, 1.13,
                                  min(sgn * 0.24, sgn * 0.32), max(sgn * 0.24, sgn * 0.32), -0.42, -0.40, 1.20)
    # Curved tinted mini aero windscreen
    ws_s = []
    for vi in range(4):
        vt = vi / 3.0
        wy = lerp(1.02, 1.25, vt)
        wz = lerp(-0.51, -0.42, vt)
        ww = lerp(0.18, 0.13, vt)
        ws_s.append([(sf * ww, wy, wz + 0.032 * (sf * sf)) for sf in (-1.0, -0.5, 0.0, 0.5, 1.0)])
    glass_mb.add_grid(ws_s, flip=True, smooth=True, double_sided=True)

    # 3. Sculpted Sweeping Rear Side Body Cowls (multi-station loft tapering to modern sharp tail!)
    for sgn in (-1.0, 1.0):
        cowl_g = []
        for i in range(6):
            t = i / 5.0
            cz = lerp(0.12, 0.90, t)
            w_c = lerp(0.21, 0.14, t ** 1.3) + 0.04 * math.sin(t * math.pi)
            y_bot = lerp(0.28, 0.58, t ** 1.2)
            y_top = lerp(0.73, 0.80, t)
            cowl_g.append([
                (sgn * w_c * 0.78, y_bot, cz),
                (sgn * w_c, lerp(y_bot, y_top, 0.48), cz),
                (sgn * w_c * 0.86, y_top, cz),
            ])
        body_mb.add_grid(cowl_g, flip=(sgn < 0), smooth=True)
    # Contoured sculpted two-tier leather seat & brushed aluminum passenger grab rail
    saddle_mb.add_beveled_prism(-0.18, 0.18, 0.06, 0.80, 0.73, -0.15, 0.15, 0.10, 0.76, 0.84)
    saddle_mb.add_beveled_prism(-0.15, 0.15, 0.42, 0.78, 0.82, -0.13, 0.13, 0.46, 0.74, 0.88)
    chrome_mb.add_tube((-0.16, 0.80, 0.76), (0.16, 0.80, 0.88), 0.016, 0.016, 10)
    chrome_mb.add_tube((0.16, 0.80, 0.76), (-0.16, 0.80, 0.88), 0.016, 0.016, 10)
    trim_mb.add_box(-0.13, 0.24, 0.30, 0.13, 0.40, 0.68)  # electric/CVT swingarm housing
    chrome_mb.add_tube((0.15, 0.28, 0.26), (0.16, 0.38, 0.78), 0.036, 0.048, 12)
    trim_mb.add_box(-0.09, 0.38, 0.82, 0.09, 0.60, 0.90)  # rear license fender bracket

    # 4. Modern V-Shaped LED Headlight, DRL Signature & Sleek LED Tailbar
    hl_l.add_box(-0.10, 0.76, -0.60, 0.00, 0.86, -0.52)
    hl_r.add_box(0.00, 0.76, -0.60, 0.10, 0.86, -0.52)
    drl_mb.add_box(-0.16, 0.86, -0.59, 0.16, 0.89, -0.53)
    bl_fl.add_box(-0.22, 0.78, -0.57, -0.14, 0.84, -0.50)
    bl_fr.add_box(0.14, 0.78, -0.57, 0.22, 0.84, -0.50)
    tl_l.add_box(-0.12, 0.67, 0.88, 0.00, 0.75, 0.93)
    tl_r.add_box(0.00, 0.67, 0.88, 0.12, 0.75, 0.93)
    bl_rl.add_box(-0.18, 0.66, 0.86, -0.12, 0.74, 0.91)
    bl_rr.add_box(0.12, 0.66, 0.86, 0.18, 0.74, 0.91)

    # 5. Rear EU plate
    badge_mb = MeshBuilder()
    badge_mb.add_quad((-0.095, 0.44, 0.91), (0.095, 0.44, 0.91), (0.095, 0.54, 0.91), (-0.095, 0.54, 0.91),
                      uv0=(0.0, 1.0), uv1=(1.0, 1.0), uv2=(1.0, 0.0), uv3=(0.0, 0.0))

    # 6. Cast Multi-Spoke Alloy Scooter Wheels
    wt_f, wb_f, wr_f, wc_f = build_wheel_meshes(wr, tire_hw, 1.0, "moto")
    wt_r, wb_r, wr_r, wc_r = build_wheel_meshes(wr, tire_hw * 1.15, 1.0, "moto")

    cockpit_mb = MeshBuilder()
    cockpit_mb.add_box(-0.16, 0.92, -0.46, 0.16, 1.03, -0.34)
    sw_mb = MeshBuilder()
    sw_mb.add_tube((-0.34, 0.0, 0.0), (0.34, 0.0, 0.0), 0.022, 0.022, 10)

    nodes_spec = [
        {"name": "chassis", "primitives": [(body_mb, 0), (trim_mb, 1), (chrome_mb, 4), (saddle_mb, 9), (drl_mb, 10), (glass_mb, 2)]},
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
        "en": "Berlin Aero Urban Scooter (45 km/h · AM)",
        "de": "Berlin Aero Stadtroller (45 km/h · AM)",
        "ru": "Берлин Аэро Городской скутер (45 км/ч · AM)",
        "es": "Scooter Urbano Aero Berlín (45 km/h · AM)",
        "fr": "Scooter Urbain Aéro Berlin (45 km/h · AM)",
    }
    desc_i18n = {
        "en": "Modern streamlined European city moped with V-LED optics, curved aero fairing & Y-spoke alloy wheels (Category AM).",
        "de": "Moderner aerodynamischer Stadtroller mit LED-Lichtsignatur & Y-Speichen-Alufelgen bis 45 km/h (Klasse AM).",
        "ru": "Современный обтекаемый городской скутер с LED-фарой, ветровым щитком и литыми дисками до 45 км/ч (AM).",
        "es": "Ciclomotor urbano moderno aerodinámico con faro LED y llantas de aleación hasta 45 km/h (AM).",
        "fr": "Cyclomoteur urbain moderne aérodynamique à phare LED et jantes alliage limité à 45 km/h (AM).",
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
        "physics": {"engine_power_kw": 3.5, "max_speed_kmh": 45, "max_steer_deg": 40.0, "accel_mps2": 3.2, "brake_mps2": 8.0, "drag_coeff": 0.40, "default_transmission": "auto", "supports_manual": False},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {glb_path.name} ({vid}: {len(glb_bytes) // 1024} KiB) & vehicle.json")
    return {
        "id": vid, "license_category": "AM", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": f"assets/vehicles/{vid}/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 4, "length_m": L, "mass_kg": 108, "body_rgb": [0.08, 0.56, 0.80],
    }


def generate_sport_moto(out_root: Path, plate_png: bytes) -> dict:
    """Generate a modern sculpted German naked sport motorcycle (Categories A1 / A2 / A, AGPLv3 debadged)."""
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
        {"name": "body_paint", "pbrMetallicRoughness": {"baseColorFactor": [0.78, 0.09, 0.12, 1.0], "metallicFactor": 0.74, "roughnessFactor": 0.15}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.11, 0.14, 1.0], "metallicFactor": 0.24, "roughnessFactor": 0.54}},
        {"name": "tinted_glass", "pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.15, 0.22, 0.58], "metallicFactor": 0.16, "roughnessFactor": 0.06}, "alphaMode": "BLEND"},
        {"name": "tire_rubber", "pbrMetallicRoughness": {"baseColorFactor": [0.085, 0.09, 0.095, 1.0], "metallicFactor": 0.02, "roughnessFactor": 0.88}},
        {"name": "alloy_chrome", "pbrMetallicRoughness": {"baseColorFactor": [0.87, 0.89, 0.92, 1.0], "metallicFactor": 0.92, "roughnessFactor": 0.14}},
        {"name": "headlight_lens", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.99, 1.00, 1.0], "metallicFactor": 0.08, "roughnessFactor": 0.06}},
        {"name": "taillight_red", "pbrMetallicRoughness": {"baseColorFactor": [0.88, 0.08, 0.08, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.14}},
        {"name": "blinker_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.58, 0.04, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.05, "roughnessFactor": 0.28}},
        {"name": "gold_fork", "pbrMetallicRoughness": {"baseColorFactor": [0.86, 0.68, 0.22, 1.0], "metallicFactor": 0.88, "roughnessFactor": 0.18}},
        {"name": "drl_accent", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.99, 1.00, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.06}},
    ]

    body_mb = MeshBuilder()
    trim_mb = MeshBuilder()
    chrome_mb = MeshBuilder()
    glass_mb = MeshBuilder()
    gold_mb = MeshBuilder()
    drl_mb = MeshBuilder()
    hl_l, hl_r = MeshBuilder(), MeshBuilder()
    tl_l, tl_r = MeshBuilder(), MeshBuilder()
    bl_fl, bl_fr = MeshBuilder(), MeshBuilder()
    bl_rl, bl_rr = MeshBuilder(), MeshBuilder()

    # 1. Detailed engine block, radiator, tubular trellis frame, mono-shock & aluminum swingarm
    trim_mb.add_box(-0.17, 0.27, -0.26, 0.17, 0.66, 0.24)
    chrome_mb.add_box(-0.19, 0.34, -0.18, 0.19, 0.54, 0.14)  # machined engine covers
    trim_mb.add_box(-0.17, 0.38, -0.45, 0.17, 0.67, -0.35)   # curved radiator core
    # Exposed tubular sport trellis frame + subframe
    for sgn in (-1.0, 1.0):
        chrome_mb.add_tube((sgn * 0.12, 0.82, -0.44), (sgn * 0.16, 0.52, 0.22), 0.018, 0.018, 10)
        chrome_mb.add_tube((sgn * 0.12, 0.72, -0.42), (sgn * 0.16, 0.72, 0.16), 0.016, 0.016, 10)
        chrome_mb.add_tube((sgn * 0.15, 0.56, 0.18), (sgn * 0.10, 0.82, 0.72), 0.015, 0.014, 10)
        # Cast aluminum swingarm
        trim_mb.add_beveled_prism(min(sgn * 0.09, sgn * 0.14), max(sgn * 0.09, sgn * 0.14), 0.20, 0.74, 0.28,
                                  min(sgn * 0.09, sgn * 0.14), max(sgn * 0.09, sgn * 0.14), 0.20, 0.74, 0.38)
    # Brushed titanium swept exhaust header + upswept sport silencer
    chrome_mb.add_tube((0.12, 0.34, -0.30), (0.17, 0.28, 0.22), 0.028, 0.032, 10)
    chrome_mb.add_tube((0.17, 0.30, 0.20), (0.20, 0.52, 0.78), 0.044, 0.058, 14)
    trim_mb.add_tube((0.20, 0.52, 0.76), (0.205, 0.54, 0.83), 0.052, 0.038, 12)

    # 2. Smoothly Lofted Muscular Sculpted Fuel Tank (knee cutouts & central crest!)
    tank_grid = []
    for i in range(7):
        t = i / 6.0
        tz = lerp(-0.42, 0.18, t)
        hw_t = 0.10 + 0.14 * math.sin(t * math.pi) * (1.0 - 0.22 * t)
        y_top = 0.76 + 0.21 * math.sin((t ** 0.75) * math.pi)
        y_bot = lerp(0.62, 0.70, t)
        row = [
            (-hw_t * 0.82, y_bot, tz),
            (-hw_t, lerp(y_bot, y_top, 0.45), tz),
            (-hw_t * 0.62, y_top - 0.015, tz),
            (0.0, y_top + 0.012, tz),
            (hw_t * 0.62, y_top - 0.015, tz),
            (hw_t, lerp(y_bot, y_top, 0.45), tz),
            (hw_t * 0.82, y_bot, tz),
        ]
        tank_grid.append(row)
    body_mb.add_grid(tank_grid, flip=True, smooth=True)
    # Sharp sculpted radiator side aero shrouds
    for sgn in (-1.0, 1.0):
        body_mb.add_beveled_prism(
            min(sgn * 0.14, sgn * 0.25), max(sgn * 0.14, sgn * 0.25), -0.48, -0.14, 0.56,
            min(sgn * 0.12, sgn * 0.20), max(sgn * 0.12, sgn * 0.20), -0.40, -0.12, 0.82,
        )
    # Contoured split rider/pillion sport saddle + sharp upswept tail cowl
    trim_mb.add_beveled_prism(-0.15, 0.15, 0.12, 0.54, 0.72, -0.13, 0.13, 0.14, 0.50, 0.81)
    body_mb.add_beveled_prism(-0.16, 0.16, 0.48, 0.96, 0.78, -0.10, 0.10, 0.54, 1.00, 0.93)
    trim_mb.add_box(-0.07, 0.58, 0.88, 0.07, 0.82, 0.96)

    # 3. True Cylindrical Gold USD Forks, Curved Sport Fender, Angular LED Predator Mask & Wide Bars
    for sgn in (-1.0, 1.0):
        gold_mb.add_tube((sgn * 0.095, wr + 0.24, -0.64), (sgn * 0.095, 0.93, -0.45), 0.028, 0.030, 12)
        chrome_mb.add_tube((sgn * 0.095, wr, wz_front), (sgn * 0.095, wr + 0.26, -0.63), 0.020, 0.022, 12)
    # Curved aero front mudguard hugging front wheel
    mf_grid = []
    for i in range(9):
        a = lerp(0.42, 2.25, i / 8.0)
        fy = wr + math.sin(a) * (wr + 0.036)
        fz = wz_front - math.cos(a) * (wr + 0.036)
        mf_grid.append([(sf * 0.088, fy - 0.018 * (sf * sf), fz) for sf in (-1.0, -0.5, 0.0, 0.5, 1.0)])
    body_mb.add_grid(mf_grid, flip=True, smooth=True, double_sided=True)

    # Aggressive sculpted LED predator headlamp mask + tinted aero flyscreen
    body_mb.add_beveled_prism(-0.15, 0.15, -0.70, -0.44, 0.76, -0.11, 0.11, -0.58, -0.42, 0.98)
    ws_m = []
    for vi in range(4):
        vt = vi / 3.0
        wy = lerp(0.95, 1.14, vt)
        wz = lerp(-0.59, -0.46, vt)
        ww = lerp(0.12, 0.075, vt)
        ws_m.append([(sf * ww, wy, wz + 0.025 * (sf * sf)) for sf in (-1.0, -0.5, 0.0, 0.5, 1.0)])
    glass_mb.add_grid(ws_m, flip=True, smooth=True, double_sided=True)

    trim_mb.add_tube((-0.38, 0.92, -0.44), (0.38, 0.92, -0.44), 0.020, 0.020, 12)
    for sgn in (-1.0, 1.0):
        chrome_mb.add_tube((sgn * 0.26, 0.94, -0.45), (sgn * 0.31, 1.08, -0.45), 0.008, 0.008, 8)
        trim_mb.add_beveled_prism(min(sgn * 0.24, sgn * 0.36), max(sgn * 0.24, sgn * 0.36), -0.47, -0.43, 1.06,
                                  min(sgn * 0.26, sgn * 0.35), max(sgn * 0.26, sgn * 0.35), -0.46, -0.44, 1.12)

    # 4. Twin Angular LED Predator Headlights, DRL Blades & Rear LED Lamp
    hl_l.add_box(-0.11, 0.80, -0.72, -0.012, 0.89, -0.65)
    hl_r.add_box(0.012, 0.80, -0.72, 0.11, 0.89, -0.65)
    drl_mb.add_box(-0.12, 0.89, -0.71, 0.12, 0.92, -0.65)
    bl_fl.add_box(-0.24, 0.82, -0.58, -0.16, 0.86, -0.53)
    bl_fr.add_box(0.16, 0.82, -0.58, 0.24, 0.86, -0.53)
    tl_l.add_box(-0.09, 0.84, 0.95, 0.00, 0.90, 1.01)
    tl_r.add_box(0.00, 0.84, 0.95, 0.09, 0.90, 1.01)
    bl_rl.add_box(-0.18, 0.72, 0.91, -0.10, 0.76, 0.95)
    bl_rr.add_box(0.10, 0.72, 0.91, 0.18, 0.76, 0.95)

    # 5. Rear EU plate
    badge_mb = MeshBuilder()
    badge_mb.add_quad((-0.10, 0.62, 0.97), (0.10, 0.62, 0.97), (0.10, 0.73, 0.97), (-0.10, 0.73, 0.97),
                      uv0=(0.0, 1.0), uv1=(1.0, 1.0), uv2=(1.0, 0.0), uv3=(0.0, 0.0))

    # 6. Symmetrical Y-Spoke Cast Sport Motorcycle Alloy Wheels (dual brake discs!)
    wt_f, wb_f, wr_f, wc_f = build_wheel_meshes(wr, tire_hw, 1.0, "moto")
    wt_r, wb_r, wr_r, wc_r = build_wheel_meshes(wr, tire_hw * 1.40, 1.0, "moto")

    cockpit_mb = MeshBuilder()
    cockpit_mb.add_box(-0.14, 0.88, -0.50, 0.14, 0.98, -0.38)
    sw_mb = MeshBuilder()
    sw_mb.add_tube((-0.38, 0.0, 0.0), (0.38, 0.0, 0.0), 0.020, 0.020, 10)

    nodes_spec = [
        {"name": "chassis", "primitives": [(body_mb, 0), (trim_mb, 1), (chrome_mb, 4), (gold_mb, 9), (drl_mb, 10), (glass_mb, 2)]},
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
        "de": "Bayern Naked-Sport (A1 / A2 / A)",
        "ru": "Бавария Нейкед-Спорт (A1 / A2 / A)",
        "es": "Moto Naked Sport Baviera (A1 / A2 / A)",
        "fr": "Roadster Sport Bavière (A1 / A2 / A)",
    }
    desc_i18n = {
        "en": "Modern German naked sport roadster with sculpted tank, trellis frame, gold USD forks & twin LED DRL optics.",
        "de": "Modernes deutsches Naked-Bike mit geformtem Tank, Gitterrohrrahmen, Gold-USD-Gabel & LED-Optik.",
        "ru": "Современный немецкий дорожный спортбайк с трубчатой рамой, золотой USD-вилкой, LED-оптикой и Y-дисками.",
        "es": "Motocicleta naked alemana moderna con depósito esculpido, chasis tubular, horquilla USD y faro LED.",
        "fr": "Roadster sportif allemand moderne à réservoir sculpté, cadre treillis, fourche USD dorée et phare LED.",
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
        "physics": {"engine_power_kw": 62, "max_speed_kmh": 195, "max_steer_deg": 35.0, "accel_mps2": 6.8, "brake_mps2": 9.8, "drag_coeff": 0.36, "default_transmission": "auto", "supports_manual": True},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {glb_path.name} ({vid}: {len(glb_bytes) // 1024} KiB) & vehicle.json")
    return {
        "id": vid, "license_category": "A", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": f"assets/vehicles/{vid}/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 62, "length_m": L, "mass_kg": 198, "body_rgb": [0.78, 0.09, 0.12],
    }


def generate_box_truck_ce(out_root: Path) -> dict:
    """Create Category C1E/CE vehicle package (reuses box_truck_c/model.glb + heavy 6.2m aero freight trailer)."""
    vid = "box_truck_ce"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)
    name_i18n = {
        "en": "Euro-6 Aero Truck + Freight Trailer (C1E / CE)",
        "de": "Euro-6 Aero LKW + Anhänger (C1E / CE)",
        "ru": "Евро-6 Аэро Фургон + Грузовой прицеп (C1E / CE)",
        "es": "Camión Aero Euro-6 + Remolque Pesado (C1E / CE)",
        "fr": "Camion Aéro Euro-6 + Remorque Lourde (C1E / CE)",
    }
    desc_i18n = {
        "en": "Modern European distribution truck coupled to a 6.2 m aero tandem box trailer (C1E / CE).",
        "de": "Moderner Euro-6-LKW mit aerodynamischem 6,2-m-Tandem-Kofferanhänger (Klasse C1E / CE).",
        "ru": "Современный европейский автопоезд: грузовик 12 т с аэродинамическим прицепом 6,2 м (C1E / CE).",
        "es": "Camión comercial moderno con remolque tándem aerodinámico de 6,2 m (C1E / CE).",
        "fr": "Camion porteur moderne attelé à une remorque tandem aérodynamique de 6,2 m (C1E / CE).",
    }
    vjson = {
        "id": vid, "license_category": "CE", "name": name_i18n, "description": desc_i18n,
        "model": "assets/vehicles/box_truck_c/model.glb", "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {"length_m": 7.6, "width_m": 2.48, "height_m": 3.34, "wheelbase_m": 4.3, "track_width_m": 2.13, "ground_clearance_m": 0.42, "mass_kg": 14800},
        "hitch": {"supported": True, "pos": [0.0, 0.62, 3.94]},
        "trailer": {"enabled": True, "length_m": 6.20, "width_m": 2.48, "height_m": 3.25, "axle_offset_m": 4.65},
        "cameras": {
            "chase": {"offset": [0.0, 4.10, 14.5], "look_at": [0.0, 1.85, 1.2]},
            "hood": {"pos": [0.0, 2.22, -3.55]},
            "cockpit": {"pos": [-0.68, 2.24, -2.85], "fov_deg": 70.0},
        },
        "physics": {"engine_power_kw": 265, "max_speed_kmh": 88, "max_steer_deg": 38.0, "accel_mps2": 2.05, "brake_mps2": 6.2, "drag_coeff": 0.64, "default_transmission": "auto", "supports_manual": True},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {vid}/vehicle.json (reuses box_truck_c/model.glb + 6.2m aero trailer)")
    return {
        "id": vid, "license_category": "CE", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": "assets/vehicles/box_truck_c/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 265, "length_m": 14.2, "mass_kg": 14800, "body_rgb": [0.09, 0.24, 0.46],
    }


def generate_city_bus(out_root: Path, plate_png: bytes) -> dict:
    """Generate a modern 11.4 m German low-floor transit bus (Citaro C2 / Lion's City class, Category D1/D, debadged)."""
    vid = "city_bus_d"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)

    L = 11.40
    W = 2.55
    H = 3.16
    hl = L * 0.5
    hw = W * 0.5
    wr = 0.50
    tire_hw = 0.145
    wz_front = -2.95
    wz_rear = 2.90
    wx_f = hw - tire_hw - 0.04
    wx_r = hw - tire_hw - 0.05

    materials = [
        {"name": "bus_white", "pbrMetallicRoughness": {"baseColorFactor": [0.94, 0.96, 0.98, 1.0], "metallicFactor": 0.36, "roughnessFactor": 0.18}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.12, 0.15, 1.0], "metallicFactor": 0.18, "roughnessFactor": 0.54}},
        {"name": "tinted_glass", "pbrMetallicRoughness": {"baseColorFactor": [0.08, 0.15, 0.23, 0.58], "metallicFactor": 0.20, "roughnessFactor": 0.05}, "alphaMode": "BLEND"},
        {"name": "tire_rubber", "pbrMetallicRoughness": {"baseColorFactor": [0.09, 0.095, 0.10, 1.0], "metallicFactor": 0.02, "roughnessFactor": 0.88}},
        {"name": "alloy_chrome", "pbrMetallicRoughness": {"baseColorFactor": [0.87, 0.89, 0.92, 1.0], "metallicFactor": 0.92, "roughnessFactor": 0.14}},
        {"name": "headlight_lens", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.99, 1.00, 1.0], "metallicFactor": 0.08, "roughnessFactor": 0.06}},
        {"name": "taillight_red", "pbrMetallicRoughness": {"baseColorFactor": [0.88, 0.08, 0.08, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.14}},
        {"name": "blinker_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.58, 0.04, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.05, "roughnessFactor": 0.28}},
        {"name": "livery_blue", "pbrMetallicRoughness": {"baseColorFactor": [0.06, 0.38, 0.76, 1.0], "metallicFactor": 0.58, "roughnessFactor": 0.18}},
        {"name": "led_amber", "pbrMetallicRoughness": {"baseColorFactor": [1.00, 0.74, 0.08, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.16}},
        {"name": "livery_cyan", "pbrMetallicRoughness": {"baseColorFactor": [0.12, 0.68, 0.88, 1.0], "metallicFactor": 0.45, "roughnessFactor": 0.20}},
        {"name": "drl_accent", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.99, 1.00, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.06}},
    ]

    body_mb = MeshBuilder()
    trim_mb = MeshBuilder()
    chrome_mb = MeshBuilder()
    glass_mb = MeshBuilder()
    blue_mb = MeshBuilder()
    amber_mb = MeshBuilder()
    cyan_mb = MeshBuilder()
    drl_mb = MeshBuilder()
    hl_l, hl_r = MeshBuilder(), MeshBuilder()
    tl_l, tl_r = MeshBuilder(), MeshBuilder()
    bl_fl, bl_fr = MeshBuilder(), MeshBuilder()
    bl_rl, bl_rr = MeshBuilder(), MeshBuilder()

    # 1. Sculpted Low-Floor Side Skirts with True Wheel-Arch Cutouts & NVV Blue/Cyan Wave Livery
    trim_mb.add_box(-hw + 0.06, 0.34, -hl + 0.16, hw - 0.06, 0.46, hl - 0.16)
    arch_r = wr + 0.065
    # Generate smooth side skirt panels around front & rear wheel arches
    bus_zs = sorted({
        -hl + 0.14, -hl + 0.30,
        wz_front - arch_r - 0.04, wz_front - arch_r * 0.92, wz_front - arch_r * 0.60, wz_front,
        wz_front + arch_r * 0.60, wz_front + arch_r * 0.92, wz_front + arch_r + 0.04,
        -0.5, 0.5,
        wz_rear - arch_r - 0.04, wz_rear - arch_r * 0.92, wz_rear - arch_r * 0.60, wz_rear,
        wz_rear + arch_r * 0.60, wz_rear + arch_r * 0.92, wz_rear + arch_r + 0.04,
        hl - 0.25, hl - 0.06,
    })
    for sgn in (-1.0, 1.0):
        skirt_g = []
        for z in bus_zs:
            lift = eval_wheel_arch_lift(z, wz_front, wz_rear, wr, 0.38)
            yb = 0.38 + lift
            yt = 1.18
            skirt_g.append([
                (sgn * (hw - 0.03), yb, z),
                (sgn * hw, lerp(yb, yt, 0.45), z),
                (sgn * (hw - 0.01), yt, z),
            ])
        blue_mb.add_grid(skirt_g, flip=(sgn < 0), smooth=True)
        # Cyan dynamic livery stripe above blue skirt
        cyan_mb.add_box(sgn * (hw - 0.025), 1.12, -hl + 0.18, sgn * (hw + 0.010), 1.24, hl - 0.12)
        # Curved wheel-well tubs & crisp dark wheel-arch eyebrows
        for wz in (wz_front, wz_rear):
            w_in, w_out = [], []
            for i in range(13):
                a = math.pi * (i / 12.0)
                lz = wz - math.cos(a) * (arch_r - 0.005)
                ly = wr + math.sin(a) * (arch_r - 0.005)
                w_in.append((sgn * (hw - 0.48), ly, lz))
                w_out.append((sgn * (hw + 0.015), ly, lz))
            trim_mb.add_grid([w_in, w_out], flip=(sgn > 0), smooth=True, double_sided=True)

    # 2. Curved Aerodynamic Citaro C2 / Lion's City Front Nose Mask & Swept Brow
    nose_grid = []
    for y_v, z_off, w_sc in (
        (0.38, 0.03, 0.96),
        (0.68, -0.02, 1.00),
        (1.04, 0.00, 0.99),
        (1.22, 0.05, 0.97),
    ):
        row = [(sf * hw * w_sc, y_v, -hl + z_off + 0.11 * (sf ** 4)) for sf in (-1.0, -0.78, -0.45, 0.0, 0.45, 0.78, 1.0)]
        nose_grid.append(row)
    blue_mb.add_grid(nose_grid, flip=True, smooth=True)
    # Gloss-black central Citaro front smile grille + chrome trim bar
    trim_mb.add_beveled_prism(-0.72, 0.72, -hl - 0.01, -hl + 0.09, 0.56, -0.82, 0.82, -hl + 0.01, -hl + 0.10, 0.98)
    chrome_mb.add_box(-0.74, 0.92, -hl - 0.025, 0.74, 0.96, -hl + 0.04)
    chrome_mb.add_cylinder_z(0.0, 0.82, -hl - 0.034, -hl - 0.004, 0.068, 18)
    trim_mb.add_cylinder_z(0.0, 0.82, -hl - 0.038, -hl - 0.008, 0.048, 16)

    # Curved aerodynamic roof header, crowned roof shell & streamlined hybrid/HVAC roof fairing pod!
    body_mb.add_beveled_prism(-hw, hw, -hl + 0.14, hl - 0.04, 2.52, -hw + 0.10, hw - 0.10, -hl + 0.34, hl - 0.14, 2.94)
    # Streamlined modern aero roof fairing (eCitaro / Lion's City hybrid style)
    pod_grid = []
    for i in range(8):
        t = i / 7.0
        pz = lerp(-3.60, 3.20, t)
        ph = 2.93 + 0.25 * (math.sin(t * math.pi) ** 0.42)
        pw = lerp(0.84, 0.92, math.sin(t * math.pi))
        pod_grid.append([(sf * pw, ph + 0.02 * (1.0 - sf * sf), pz) for sf in (-1.0, -0.5, 0.0, 0.5, 1.0)])
    body_mb.add_grid(pod_grid, flip=True, smooth=True)
    trim_mb.add_box(-0.82, 2.92, -3.10, 0.82, 3.12, 2.75)

    # Dark structural window mullions, double-leaf glazed sliding door frames & rear engine tower
    for pz in (-hl + 0.24, -4.45, -3.35, -1.95, -0.45, 0.75, 1.95, 3.65, hl - 0.28):
        trim_mb.add_box(-hw + 0.01, 1.18, pz - 0.06, -hw + 0.09, 2.55, pz + 0.06)
        trim_mb.add_box(hw - 0.09, 1.18, pz - 0.06, hw - 0.01, 2.55, pz + 0.06)
    # Double-leaf passenger entry door sill frames on right side (+X)
    for dz0, dz1 in ((-4.45, -3.35), (-0.45, 0.75)):
        trim_mb.add_box(hw - 0.03, 0.38, dz0, hw + 0.012, 2.48, dz0 + 0.05)
        trim_mb.add_box(hw - 0.03, 0.38, dz1 - 0.05, hw + 0.012, 2.48, dz1)
        trim_mb.add_box(hw - 0.02, 0.42, 0.5 * (dz0 + dz1) - 0.02, hw + 0.014, 2.46, 0.5 * (dz0 + dz1) + 0.02)
        amber_mb.add_box(hw - 0.01, 1.02, dz0 + 0.08, hw + 0.018, 1.10, dz0 + 0.16)

    # Sculpted rear engine bulkhead with louver grilles & upper glass + glowing amber rear route LED matrix
    body_mb.add_beveled_prism(-hw, hw, hl - 0.36, hl, 1.16, -hw + 0.03, hw - 0.03, hl - 0.32, hl - 0.02, 2.58)
    trim_mb.add_box(-0.96, 1.24, hl - 0.02, 0.96, 1.84, hl + 0.018)
    for ly_v in (1.32, 1.46, 1.60, 1.74):
        chrome_mb.add_box(-0.88, ly_v, hl - 0.005, 0.88, ly_v + 0.03, hl + 0.024)
    # Front & rear dark LED destination matrix bezels + glowing amber LED bars
    trim_mb.add_box(-1.02, 2.46, -hl + 0.04, 1.02, 2.78, -hl + 0.22)
    amber_mb.add_box(-0.88, 2.54, -hl + 0.025, 0.88, 2.70, -hl + 0.06)
    trim_mb.add_box(-0.52, 2.44, hl - 0.06, 0.52, 2.78, hl + 0.01)
    amber_mb.add_box(-0.42, 2.50, hl - 0.01, 0.42, 2.72, hl + 0.024)

    # Extended modern bus "rabbit-ear" aero mirrors on sculpted tubular brackets
    for sgn in (-1.0, 1.0):
        trim_mb.add_tube((sgn * (hw - 0.08), 2.42, -hl + 0.22), (sgn * (hw + 0.18), 2.42, -hl - 0.14), 0.024, 0.020, 10)
        body_mb.add_beveled_prism(
            min(sgn * (hw + 0.12), sgn * (hw + 0.24)), max(sgn * (hw + 0.12), sgn * (hw + 0.24)),
            -hl - 0.22, -hl - 0.08, 1.88,
            min(sgn * (hw + 0.14), sgn * (hw + 0.23)), max(sgn * (hw + 0.14), sgn * (hw + 0.23)),
            -hl - 0.20, -hl - 0.10, 2.44,
        )
        chrome_mb.add_box(sgn * (hw + 0.15), 1.92, -hl - 0.09, sgn * (hw + 0.21), 2.38, -hl - 0.06)

    # 3. Curved Panoramic Wrap-Around Glazing (raked front windshield + continuous dark side glass + rear upper glass)
    ws_b = []
    for vi in range(4):
        vt = vi / 3.0
        wy = lerp(1.18, 2.48, vt)
        wz = lerp(-hl + 0.04, -hl + 0.16, vt)
        ww = lerp(hw - 0.08, hw - 0.11, vt)
        ws_b.append([(sf * ww, wy, wz + 0.095 * (sf ** 4)) for sf in (-1.0, -0.75, -0.35, 0.0, 0.35, 0.75, 1.0)])
    glass_mb.add_grid(ws_b, flip=True, smooth=True, double_sided=True)
    for sgn in (-1.0, 1.0):
        gx = sgn * (hw - 0.015)
        glass_mb.add_quad_2sided((gx, 1.18, hl - 0.30), (gx, 1.18, -hl + 0.22), (gx, 2.54, -hl + 0.26), (gx, 2.54, hl - 0.30))
    glass_mb.add_quad_2sided((hw - 0.16, 1.86, hl - 0.01), (-hw + 0.16, 1.86, hl - 0.01), (-hw + 0.16, 2.46, hl - 0.02), (hw - 0.16, 2.46, hl - 0.02))

    # 4. Modern Angled Citaro LED Headlights, Swept DRLs & Vertical Rear LED Taillight Columns
    hl_l.add_box(-1.14, 0.62, -hl - 0.005, -0.76, 0.80, -hl + 0.08)
    hl_r.add_box(0.76, 0.62, -hl - 0.005, 1.14, 0.80, -hl + 0.08)
    drl_mb.add_box(-1.14, 0.80, -hl - 0.012, -0.74, 0.84, -hl + 0.06)
    drl_mb.add_box(0.74, 0.80, -hl - 0.012, 1.14, 0.84, -hl + 0.06)
    bl_fl.add_box(-1.24, 0.62, -hl + 0.02, -1.14, 0.82, -hl + 0.14)
    bl_fr.add_box(1.14, 0.62, -hl + 0.02, 1.24, 0.82, -hl + 0.14)
    tl_l.add_box(-1.20, 0.68, hl - 0.01, -1.00, 1.48, hl + 0.045)
    tl_r.add_box(1.00, 0.68, hl - 0.01, 1.20, 1.48, hl + 0.045)
    bl_rl.add_box(-1.26, 0.68, hl - 0.01, -1.20, 1.08, hl + 0.045)
    bl_rr.add_box(1.20, 0.68, hl - 0.01, 1.26, 1.08, hl + 0.045)

    # 5. Crisp "maureranton.com" rear EU plate
    badge_mb = MeshBuilder()
    badge_mb.add_quad((-0.62, 0.56, hl + 0.032), (0.62, 0.56, hl + 0.032), (0.62, 0.84, hl + 0.032), (-0.62, 0.84, hl + 0.032),
                      uv0=(0.0, 1.0), uv1=(1.0, 1.0), uv2=(1.0, 0.0), uv3=(0.0, 0.0))

    # 6. Heavy 10-Lug Commercial Bus Wheels
    wt_fl, wb_fl, wr_fl, wc_fl = build_wheel_meshes(wr, tire_hw, -1.0, "truck")
    wt_fr, wb_fr, wr_fr, wc_fr = build_wheel_meshes(wr, tire_hw, 1.0, "truck")
    wt_rl, wb_rl, wr_rl, wc_rl = build_wheel_meshes(wr, tire_hw * 1.45, -1.0, "truck")
    wt_rr, wb_rr, wr_rr, wc_rr = build_wheel_meshes(wr, tire_hw * 1.45, 1.0, "truck")

    sw_rim, sw_acc = build_steering_wheel()
    cockpit_mb = MeshBuilder()
    cockpit_mb.add_box(-hw + 0.14, 1.16, -hl + 0.16, hw - 0.14, 1.46, -hl + 0.76)

    nodes_spec = [
        {"name": "chassis", "primitives": [(body_mb, 0), (trim_mb, 1), (chrome_mb, 4), (blue_mb, 9), (amber_mb, 10), (cyan_mb, 11), (drl_mb, 12), (glass_mb, 2)]},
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
        "en": "Hesse Low-Floor City Bus (Citaro-Class · D1 / D)",
        "de": "Hessen Niederflur-Stadtbus (Citaro-Klasse · D1 / D)",
        "ru": "Гессен Низкопольный автобус (класс Citaro · D1 / D)",
        "es": "Autobús Urbano Piso Bajo (Citaro · D1 / D)",
        "fr": "Bus Urbain Plancher Bas (Citaro · D1 / D)",
    }
    desc_i18n = {
        "en": "Modern 11.4 m German low-floor transit bus with curved panoramic windshield, aero HVAC pod, LED matrices & 10-lug wheels.",
        "de": "Moderner 11,4-m-Niederflur-Linienbus mit gewölbter Panoramascheibe, Aero-Dachaufbau, LED-Anzeige & 10-Loch-Felgen.",
        "ru": "Современный немецкий низкопольный автобус 11,4 м с панорамным остеклением, обтекаемой крышей и LED-табло.",
        "es": "Autobús urbano alemán moderno de 11,4 m con parabrisas panorámico, techo aerodinámico y paneles LED.",
        "fr": "Autobus urbain allemand moderne de 11,4 m à pare-brise panoramique, carénage de toit et girouettes LED.",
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
        "physics": {"engine_power_kw": 220, "max_speed_kmh": 100, "max_steer_deg": 42.0, "accel_mps2": 2.25, "brake_mps2": 6.6, "drag_coeff": 0.54, "default_transmission": "auto", "supports_manual": False},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {glb_path.name} ({vid}: {len(glb_bytes) // 1024} KiB) & vehicle.json")
    return {
        "id": vid, "license_category": "D", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": f"assets/vehicles/{vid}/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 220, "length_m": L, "mass_kg": 12800, "body_rgb": [0.06, 0.38, 0.76],
    }


def generate_city_bus_de(out_root: Path) -> dict:
    """Create Category D1E/DE vehicle package (reuses city_bus_d/model.glb + 3.8m luggage trailer)."""
    vid = "city_bus_de"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)
    name_i18n = {
        "en": "Hesse City Bus + Luggage Trailer (D1E / DE)",
        "de": "Hessen Stadtbus + Gepäckanhänger (D1E / DE)",
        "ru": "Гессен Автобус + Багажный прицеп (D1E / DE)",
        "es": "Autobús Hesse + Remolque (D1E / DE)",
        "fr": "Bus Hesse + Remorque Bagages (D1E / DE)",
    }
    desc_i18n = {
        "en": "Modern 11.4 m city/touring bus coupled with an articulated 3.8 m aero tandem luggage trailer (D1E / DE).",
        "de": "Moderner 11,4-m-Bus mit 3,8-m-Gepäckanhänger (Klasse D1E / DE, StVO-Limit 80 km/h).",
        "ru": "Современный автобус 11,4 м с двухосным багажным прицепом 3,8 м (D1E / DE, лимит 80 км/ч).",
        "es": "Autobús moderno de 11,4 m con remolque de equipaje de 3,8 m (D1E / DE).",
        "fr": "Autobus moderne de 11,4 m attelé à une remorque à bagages de 3,8 m (D1E / DE).",
    }
    vjson = {
        "id": vid, "license_category": "DE", "name": name_i18n, "description": desc_i18n,
        "model": "assets/vehicles/city_bus_d/model.glb", "branding": {"rear_bumper_text": "maureranton.com"},
        "dimensions": {"length_m": 11.4, "width_m": 2.55, "height_m": 3.16, "wheelbase_m": 5.85, "track_width_m": 2.18, "ground_clearance_m": 0.34, "mass_kg": 15200},
        "hitch": {"supported": True, "pos": [0.0, 0.56, 5.84]},
        "trailer": {"enabled": True, "length_m": 3.80, "width_m": 2.15, "height_m": 2.05, "axle_offset_m": 3.05},
        "cameras": {
            "chase": {"offset": [0.0, 4.20, 16.5], "look_at": [0.0, 1.85, 0.6]},
            "hood": {"pos": [0.0, 2.05, -5.50]},
            "cockpit": {"pos": [-0.74, 2.05, -4.80], "fov_deg": 72.0},
        },
        "physics": {"engine_power_kw": 240, "max_speed_kmh": 85, "max_steer_deg": 42.0, "accel_mps2": 2.0, "brake_mps2": 6.2, "drag_coeff": 0.58, "default_transmission": "auto", "supports_manual": False},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {vid}/vehicle.json (reuses city_bus_d/model.glb + 3.8m trailer)")
    return {
        "id": vid, "license_category": "DE", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": "assets/vehicles/city_bus_d/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 240, "length_m": 15.6, "mass_kg": 15200, "body_rgb": [0.06, 0.38, 0.76],
    }


def generate_farm_tractor(out_root: Path, plate_png: bytes) -> dict:
    """Generate a modern German high-tech agricultural tractor (Fendt / Claas class, Category L, debadged)."""
    vid = "farm_tractor_l"
    vdir = out_root / vid
    vdir.mkdir(parents=True, exist_ok=True)

    L = 4.65
    W = 2.44
    H = 3.00
    wr_f = 0.52
    wr_r = 0.80
    tire_hw_f = 0.175
    tire_hw_r = 0.245
    wz_front = -1.48
    wz_rear = 1.30
    wx_f = 0.94
    wx_r = 0.97

    materials = [
        {"name": "tractor_green", "pbrMetallicRoughness": {"baseColorFactor": [0.14, 0.54, 0.16, 1.0], "metallicFactor": 0.56, "roughnessFactor": 0.20}},
        {"name": "dark_trim", "pbrMetallicRoughness": {"baseColorFactor": [0.11, 0.12, 0.14, 1.0], "metallicFactor": 0.26, "roughnessFactor": 0.56}},
        {"name": "tinted_glass", "pbrMetallicRoughness": {"baseColorFactor": [0.12, 0.22, 0.28, 0.46], "metallicFactor": 0.18, "roughnessFactor": 0.06}, "alphaMode": "BLEND"},
        {"name": "tire_rubber", "pbrMetallicRoughness": {"baseColorFactor": [0.09, 0.095, 0.10, 1.0], "metallicFactor": 0.02, "roughnessFactor": 0.90}},
        {"name": "rim_red", "pbrMetallicRoughness": {"baseColorFactor": [0.80, 0.11, 0.09, 1.0], "metallicFactor": 0.44, "roughnessFactor": 0.24}},
        {"name": "headlight_lens", "pbrMetallicRoughness": {"baseColorFactor": [0.97, 0.99, 1.00, 1.0], "metallicFactor": 0.08, "roughnessFactor": 0.06}},
        {"name": "taillight_red", "pbrMetallicRoughness": {"baseColorFactor": [0.88, 0.08, 0.08, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.14}},
        {"name": "blinker_amber", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.58, 0.04, 1.0], "metallicFactor": 0.10, "roughnessFactor": 0.15}},
        {"name": "rear_bumper_brand", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.05, "roughnessFactor": 0.28}},
        {"name": "alloy_chrome", "pbrMetallicRoughness": {"baseColorFactor": [0.84, 0.87, 0.90, 1.0], "metallicFactor": 0.90, "roughnessFactor": 0.16}},
        {"name": "drl_accent", "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.99, 1.00, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.06}},
    ]

    green_mb = MeshBuilder()
    trim_mb = MeshBuilder()
    chrome_mb = MeshBuilder()
    glass_mb = MeshBuilder()
    amber_mb = MeshBuilder()
    drl_mb = MeshBuilder()
    hl_l, hl_r = MeshBuilder(), MeshBuilder()
    tl_l, tl_r = MeshBuilder(), MeshBuilder()
    bl_fl, bl_fr = MeshBuilder(), MeshBuilder()
    bl_rl, bl_rr = MeshBuilder(), MeshBuilder()

    # 1. Cast-iron powertrain chassis, front hydraulic linkage + sculpted cast ballast weight & planetary axles
    trim_mb.add_box(-0.42, 0.62, -2.14, 0.42, 1.12, 1.98)
    # Sculpted modern tapered front counterweight block + hydraulic lower arms
    trim_mb.add_beveled_prism(-0.46, 0.46, -2.38, -2.12, 0.64, -0.38, 0.38, -2.34, -2.12, 1.08)
    for sgn in (-1.0, 1.0):
        trim_mb.add_tube((sgn * 0.32, 0.68, -1.85), (sgn * 0.36, 0.72, -2.26), 0.036, 0.032, 8)
    # Heavy front & rear axle housings
    trim_mb.add_tube((-wx_f, wr_f, wz_front), (wx_f, wr_f, wz_front), 0.095, 0.095, 12)
    trim_mb.add_tube((-wx_r, wr_r, wz_rear), (wx_r, wr_r, wz_rear), 0.13, 0.13, 12)

    # 2. Smoothly Lofted Sloping Modern Fendt / Claas Sculpted Green Engine Hood!
    hood_grid = []
    for i in range(7):
        t = i / 6.0
        hz = lerp(-2.14, -0.02, t)
        hw_b = lerp(0.36, 0.48, t ** 0.75)
        hw_t = lerp(0.28, 0.40, t ** 0.75)
        y_bot = lerp(1.06, 1.16, t)
        y_top = lerp(1.68, 1.94, t ** 0.78)
        hood_grid.append([
            (-hw_b, y_bot, hz),
            (-hw_b * 1.02, lerp(y_bot, y_top, 0.52), hz),
            (-hw_t, y_top - 0.02, hz),
            (0.0, y_top + 0.04, hz),
            (hw_t, y_top - 0.02, hz),
            (hw_b * 1.02, lerp(y_bot, y_top, 0.52), hz),
            (hw_b, y_bot, hz),
        ])
    green_mb.add_grid(hood_grid, flip=True, smooth=True)
    # Aggressive sloped black front nose grille + silver-chrome accent stripe
    trim_mb.add_beveled_prism(-0.36, 0.36, -2.18, -2.06, 1.06, -0.30, 0.30, -2.15, -2.04, 1.66)
    chrome_mb.add_box(-0.33, 1.56, -2.17, 0.33, 1.60, -2.06)
    for sgn in (-1.0, 1.0):
        # Recessed dark side radiator honeycomb intakes + silver pinstripe
        trim_mb.add_box(sgn * 0.42, 1.24, -1.86, sgn * 0.47, 1.64, -0.52)
        chrome_mb.add_box(sgn * 0.43, 1.64, -1.94, sgn * 0.475, 1.68, -0.10)
        # Curved wrap-around rear agricultural fenders hugging the 1.60 m diameter rear tires!
        rf_in, rf_out = [], []
        for i in range(13):
            a = lerp(0.25, 2.75, i / 12.0)
            fz = wz_rear - math.cos(a) * (wr_r + 0.11)
            fy = wr_r + math.sin(a) * (wr_r + 0.11)
            rf_in.append((sgn * 0.68, fy, fz))
            rf_out.append((sgn * 1.24, fy, fz))
        green_mb.add_grid([rf_in, rf_out], flip=(sgn < 0), smooth=True, double_sided=True)
        # Outer black fender flare lip + mudflap
        trim_mb.add_box(sgn * 0.70, 0.94, wz_rear + wr_r + 0.04, sgn * 1.24, 1.38, wz_rear + wr_r + 0.11)
        # Compact curved front wheel mudguards
        ff_in, ff_out = [], []
        for i in range(9):
            a = lerp(0.55, 2.35, i / 8.0)
            fz = wz_front - math.cos(a) * (wr_f + 0.07)
            fy = wr_f + math.sin(a) * (wr_f + 0.07)
            ff_in.append((sgn * (wx_f - 0.19), fy, fz))
            ff_out.append((sgn * (wx_f + 0.19), fy, fz))
        trim_mb.add_grid([ff_in, ff_out], flip=(sgn < 0), smooth=True, double_sided=True)
        # Angled steel boarding steps & fuel tank under left cab
        trim_mb.add_box(sgn * 0.56, 0.56, -0.14, sgn * 0.88, 0.62, 0.30)
        trim_mb.add_box(sgn * 0.56, 0.88, -0.14, sgn * 0.88, 0.94, 0.30)
        trim_mb.add_box(sgn * 0.54, 0.54, -0.16, sgn * 0.58, 1.18, -0.12)

    # Curved vertical matte-black & stainless steel exhaust stack with heat shield on right A-pillar
    trim_mb.add_cylinder_y(0.56, -0.20, 1.10, 2.08, 0.068, 0.062, segs=12)
    chrome_mb.add_cylinder_y(0.56, -0.20, 2.08, 2.74, 0.046, 0.042, segs=12)
    trim_mb.add_tube((0.56, 2.72, -0.20), (0.62, 2.86, -0.18), 0.042, 0.036, 10)

    # 3. Modern Panoramic 6-Pillar Glazed ROPS Cab, Sculpted Overhanging Roof, LED Worklights & Beacon
    trim_mb.add_box(-0.70, 1.14, -0.08, 0.70, 1.66, 1.64)
    # 6 slim cab pillars (front raked A, mid B, rear C)
    for sgn in (-1.0, 1.0):
        trim_mb.add_tube((sgn * 0.68, 1.66, -0.04), (sgn * 0.64, 2.74, 0.08), 0.036, 0.034, 8)
        trim_mb.add_tube((sgn * 0.68, 1.66, 0.80), (sgn * 0.64, 2.74, 0.80), 0.032, 0.032, 8)
        trim_mb.add_tube((sgn * 0.68, 1.66, 1.60), (sgn * 0.64, 2.74, 1.54), 0.036, 0.034, 8)
        # Extendable agricultural side mirrors on tubular arms
        trim_mb.add_tube((sgn * 0.66, 2.38, 0.04), (sgn * 1.14, 2.36, -0.06), 0.015, 0.014, 8)
        trim_mb.add_box(min(sgn * 1.08, sgn * 1.18), 2.12, -0.10, max(sgn * 1.08, sgn * 1.18), 2.48, -0.02)

    # Sculpted overhanging modern green + white Fendt-style roof cap
    green_mb.add_beveled_prism(-0.84, 0.84, -0.22, 1.78, 2.72, -0.74, 0.74, -0.10, 1.68, 2.94)
    chrome_mb.add_beveled_prism(-0.74, 0.74, -0.10, 1.68, 2.92, -0.66, 0.66, -0.02, 1.60, 3.00)
    # 4 Front & 2 Rear LED Roof Worklights + Cylindrical Rotating Amber Roof Beacon (Rundumleuchte)
    for wx_l in (-0.64, -0.44, 0.44, 0.64):
        drl_mb.add_box(wx_l - 0.06, 2.76, -0.23, wx_l + 0.06, 2.84, -0.17)
    for wx_l in (-0.54, 0.54):
        drl_mb.add_box(wx_l - 0.06, 2.76, 1.74, wx_l + 0.06, 2.84, 1.80)
    trim_mb.add_cylinder_y(-0.66, 0.04, 2.94, 3.04, 0.042, 0.038, segs=12)
    amber_mb.add_cylinder_y(-0.66, 0.04, 3.04, 3.22, 0.068, 0.058, segs=14)

    # Curved panoramic raked cab windshield & wrap-around tinted side/rear cab glazing
    ws_t = []
    for vi in range(4):
        vt = vi / 3.0
        wy = lerp(1.66, 2.72, vt)
        wz = lerp(-0.04, 0.08, vt)
        ww = lerp(0.65, 0.61, vt)
        ws_t.append([(sf * ww, wy, wz - 0.038 * (1.0 - sf * sf)) for sf in (-1.0, -0.5, 0.0, 0.5, 1.0)])
    glass_mb.add_grid(ws_t, flip=True, smooth=True, double_sided=True)
    glass_mb.add_quad_2sided((0.64, 1.66, 1.60), (-0.64, 1.66, 1.60), (-0.60, 2.72, 1.54), (0.60, 2.72, 1.54))
    for sgn in (-1.0, 1.0):
        glass_mb.add_quad_2sided((sgn * 0.67, 1.66, 1.58), (sgn * 0.67, 1.66, -0.02), (sgn * 0.63, 2.72, 0.08), (sgn * 0.63, 2.72, 1.52))

    # Rear hydraulic 3-point linkage arms & PTO hitch
    trim_mb.add_box(-0.42, 0.56, 1.92, -0.32, 0.66, 2.34)
    trim_mb.add_box(0.32, 0.56, 1.92, 0.42, 0.66, 2.34)
    chrome_mb.add_tube((0.0, 0.98, 1.90), (0.0, 1.02, 2.28), 0.032, 0.030, 10)

    # 4. Modern Recessed LED Hood Headlights, DRLs & Fender Tail/Blinker Clusters
    hl_l.add_box(-0.33, 1.38, -2.20, -0.12, 1.54, -2.11)
    hl_r.add_box(0.12, 1.38, -2.20, 0.33, 1.54, -2.11)
    drl_mb.add_box(-0.34, 1.54, -2.20, -0.10, 1.58, -2.11)
    drl_mb.add_box(0.10, 1.54, -2.20, 0.34, 1.58, -2.11)
    bl_fl.add_box(-0.88, 1.72, -0.12, -0.74, 1.84, -0.04)
    bl_fr.add_box(0.74, 1.72, -0.12, 0.88, 1.84, -0.04)
    tl_l.add_box(-1.14, 1.46, 2.08, -0.94, 1.62, 2.15)
    tl_r.add_box(0.94, 1.46, 2.08, 1.14, 1.62, 2.15)
    bl_rl.add_box(-1.22, 1.46, 2.08, -1.14, 1.62, 2.15)
    bl_rr.add_box(1.14, 1.46, 2.08, 1.22, 1.62, 2.15)

    # 5. Crisp "maureranton.com" rear EU plate
    badge_mb = MeshBuilder()
    badge_mb.add_quad((-0.36, 2.74, 1.80), (0.36, 2.74, 1.80), (0.36, 2.92, 1.80), (-0.36, 2.92, 1.80),
                      uv0=(0.0, 1.0), uv1=(1.0, 1.0), uv2=(1.0, 0.0), uv3=(0.0, 0.0))

    # 6. Authentic Deep-Lug Chevron Agricultural Tractor Wheels (oversized rear + steerable front, red bolted rims!)
    wt_fl, wb_fl, wr_fl, wc_fl = build_wheel_meshes(wr_f, tire_hw_f, -1.0, "tractor")
    wt_fr, wb_fr, wr_fr, wc_fr = build_wheel_meshes(wr_f, tire_hw_f, 1.0, "tractor")
    wt_rl, wb_rl, wr_rl, wc_rl = build_wheel_meshes(wr_r, tire_hw_r, -1.0, "tractor")
    wt_rr, wb_rr, wr_rr, wc_rr = build_wheel_meshes(wr_r, tire_hw_r, 1.0, "tractor")

    sw_rim, sw_acc = build_steering_wheel()
    cockpit_mb = MeshBuilder()
    cockpit_mb.add_box(-0.58, 1.48, 0.06, 0.58, 1.76, 0.44)

    nodes_spec = [
        {"name": "chassis", "primitives": [(green_mb, 0), (trim_mb, 1), (chrome_mb, 9), (amber_mb, 7), (drl_mb, 10), (glass_mb, 2)]},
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
        "en": "Allgäu High-Tech Tractor (Fendt-Class · 40 km/h · L)",
        "de": "Allgäu Hightech-Traktor (Fendt-Klasse · 40 km/h · L)",
        "ru": "Альгой Современный трактор (класс Fendt · 40 км/ч · L)",
        "es": "Tractor Agrícola Moderno Allgäu (40 km/h · L)",
        "fr": "Tracteur Agricole Moderne Allgäu (40 km/h · L)",
    }
    desc_i18n = {
        "en": "Modern German agricultural tractor with sloped sculpted hood, panoramic cab, roof LED worklights & deep-lug chevron tires (Cat. L).",
        "de": "Moderner deutscher Agrar-Traktor mit Panoramakabine, LED-Arbeitsscheinwerfern & Stollenreifen (Klasse L bis 40 km/h).",
        "ru": "Современный немецкий трактор с панорамной кабиной, LED-фарами на крыше и глубоким протектором шин (категория L до 40 км/ч).",
        "es": "Tractor agrícola alemán moderno con cabina panorámica, focos LED de techo y neumáticos agrícolas (L).",
        "fr": "Tracteur agricole allemand moderne à cabine panoramique, phares de travail LED et pneus à crampons (L).",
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
        "physics": {"engine_power_kw": 118, "max_speed_kmh": 40, "max_steer_deg": 45.0, "accel_mps2": 2.6, "brake_mps2": 6.5, "drag_coeff": 0.74, "default_transmission": "auto", "supports_manual": True},
    }
    (vdir / "vehicle.json").write_text(json.dumps(vjson, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[asset-gen] Generated {glb_path.name} ({vid}: {len(glb_bytes) // 1024} KiB) & vehicle.json")
    return {
        "id": vid, "license_category": "LT", "config": f"assets/vehicles/{vid}/vehicle.json",
        "model": f"assets/vehicles/{vid}/model.glb", "name": name_i18n, "description": desc_i18n,
        "power_kw": 118, "length_m": L, "mass_kg": 6400, "body_rgb": [0.14, 0.54, 0.16],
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

