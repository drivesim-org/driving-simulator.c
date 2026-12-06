/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Procedural 3D street, curb, marking, building & sign mesh builder */

#include "map/road_mesh.h"

#ifdef __EMSCRIPTEN__

#include "core/math3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    float px, py, pz;
    float nx, ny, nz;
    float u, v;
    float r, g, b, a;
} ds_vtx_t;

typedef struct {
    ds_vtx_t *data;
    size_t count;
    size_t cap;
} ds_vbuf_t;

static void vb_push(ds_vbuf_t *vb, ds_vtx_t v) {
    if (vb->count >= vb->cap) {
        size_t ncap = vb->cap == 0 ? 4096U : vb->cap * 2U;
        ds_vtx_t *next = realloc(vb->data, ncap * sizeof(ds_vtx_t));
        if (next == nullptr) return;
        vb->data = next;
        vb->cap = ncap;
    }
    vb->data[vb->count++] = v;
}

static void vb_quad(
    ds_vbuf_t *vb,
    ds_vec3_t p0, ds_vec3_t p1, ds_vec3_t p2, ds_vec3_t p3,
    ds_vec2_t uv0, ds_vec2_t uv1, ds_vec2_t uv2, ds_vec2_t uv3,
    ds_vec4_t col
) {
    ds_vec3_t e1 = ds_vec3_sub(p1, p0);
    ds_vec3_t e2 = ds_vec3_sub(p2, p0);
    ds_vec3_t n = ds_vec3_norm(ds_vec3_cross(e1, e2));
    ds_vtx_t v0 = {p0.x, p0.y, p0.z, n.x, n.y, n.z, uv0.x, uv0.y, col.x, col.y, col.z, col.w};
    ds_vtx_t v1 = {p1.x, p1.y, p1.z, n.x, n.y, n.z, uv1.x, uv1.y, col.x, col.y, col.z, col.w};
    ds_vtx_t v2 = {p2.x, p2.y, p2.z, n.x, n.y, n.z, uv2.x, uv2.y, col.x, col.y, col.z, col.w};
    ds_vtx_t v3 = {p3.x, p3.y, p3.z, n.x, n.y, n.z, uv3.x, uv3.y, col.x, col.y, col.z, col.w};
    vb_push(vb, v0);
    vb_push(vb, v1);
    vb_push(vb, v2);
    vb_push(vb, v0);
    vb_push(vb, v2);
    vb_push(vb, v3);
}

static void vb_box(ds_vbuf_t *vb, ds_vec3_t c, float yaw, float hx, float hy, float hz, ds_vec4_t col) {
    float co = cosf(yaw);
    float si = sinf(yaw);
    ds_vec3_t corners[8];
    const float sx[8] = {-1, 1, 1, -1, -1, 1, 1, -1};
    const float sy[8] = {-1, -1, -1, -1, 1, 1, 1, 1};
    const float sz[8] = {1, 1, -1, -1, 1, 1, -1, -1};
    for (int i = 0; i < 8; ++i) {
        float lx = sx[i] * hx;
        float ly = sy[i] * hy;
        float lz = sz[i] * hz;
        corners[i] = (ds_vec3_t){
            c.x + co * lx + si * lz,
            c.y + ly,
            c.z - si * lx + co * lz,
        };
    }
    ds_vec2_t z0 = {0, 0}, z1 = {1, 0}, z2 = {1, 1}, z3 = {0, 1};
    vb_quad(vb, corners[0], corners[1], corners[5], corners[4], z0, z1, z2, z3, col); /* +Z */
    vb_quad(vb, corners[2], corners[3], corners[7], corners[6], z0, z1, z2, z3, col); /* -Z */
    vb_quad(vb, corners[1], corners[2], corners[6], corners[5], z0, z1, z2, z3, col); /* +X */
    vb_quad(vb, corners[3], corners[0], corners[4], corners[7], z0, z1, z2, z3, col); /* -X */
    vb_quad(vb, corners[4], corners[5], corners[6], corners[7], z0, z1, z2, z3, col); /* +Y */
}

static void upload_mesh(const ds_vbuf_t *vb, ds_gpu_mesh_t *out) {
    *out = (ds_gpu_mesh_t){};
    if (vb->count == 0) return;

    glGenVertexArrays(1, &out->vao);
    glGenBuffers(1, &out->vbo);
    glBindVertexArray(out->vao);
    glBindBuffer(GL_ARRAY_BUFFER, out->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vb->count * sizeof(ds_vtx_t)), vb->data, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_vtx_t), (void *)offsetof(ds_vtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_vtx_t), (void *)offsetof(ds_vtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_vtx_t), (void *)offsetof(ds_vtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_vtx_t), (void *)offsetof(ds_vtx_t, r));
    glBindVertexArray(0);
    out->vert_count = (GLsizei)vb->count;
}

/* Layer road elevation subtly by importance so intersections never Z-fight. */
static float road_layer_y(ds_road_class_t rc) {
    switch (rc) {
        case DS_ROAD_MOTORWAY: return 0.055f;
        case DS_ROAD_TRUNK: return 0.050f;
        case DS_ROAD_PRIMARY: return 0.045f;
        case DS_ROAD_SECONDARY: return 0.040f;
        case DS_ROAD_TERTIARY: return 0.035f;
        case DS_ROAD_RESIDENTIAL: return 0.030f;
        case DS_ROAD_UNCLASSIFIED: return 0.028f;
        case DS_ROAD_LIVING_STREET: return 0.025f;
        case DS_ROAD_SERVICE: return 0.020f;
        default: return 0.015f;
    }
}

static ds_vec4_t road_surface_color(ds_road_class_t rc, ds_surface_t surf) {
    if (surf == DS_SURF_COBBLESTONE || surf == DS_SURF_PAVING || rc == DS_ROAD_LIVING_STREET) {
        return (ds_vec4_t){0.46f, 0.45f, 0.43f, 1.0f};
    }
    if (surf == DS_SURF_GRAVEL) {
        return (ds_vec4_t){0.55f, 0.52f, 0.46f, 1.0f};
    }
    if (rc <= DS_ROAD_SECONDARY) {
        return (ds_vec4_t){0.22f, 0.23f, 0.25f, 1.0f};
    }
    return (ds_vec4_t){0.26f, 0.27f, 0.29f, 1.0f};
}

static void emit_ribbon_strip(
    ds_vbuf_t *vb,
    ds_vec3_t a, ds_vec3_t b,
    float rx, float rz,
    float off_l, float off_r,
    float y,
    float v0, float v1,
    ds_vec4_t col
) {
    ds_vec3_t p0 = {a.x + rx * off_l, y, a.z + rz * off_l};
    ds_vec3_t p1 = {a.x + rx * off_r, y, a.z + rz * off_r};
    ds_vec3_t p2 = {b.x + rx * off_r, y, b.z + rz * off_r};
    ds_vec3_t p3 = {b.x + rx * off_l, y, b.z + rz * off_l};
    vb_quad(vb, p0, p1, p2, p3, (ds_vec2_t){0.0f, v0}, (ds_vec2_t){1.0f, v0}, (ds_vec2_t){1.0f, v1}, (ds_vec2_t){0.0f, v1}, col);
}

static void emit_curb_and_sidewalk(
    ds_vbuf_t *vb,
    ds_vec3_t a, ds_vec3_t b,
    float rx, float rz,
    float edge_off, /* +half_w for right, -half_w for left */
    float side_sign, /* +1 right, -1 left */
    float road_y,
    bool has_curb,
    bool has_sidewalk
) {
    float curb_h = road_y + 0.13f;
    float curb_w = 0.18f;
    float walk_w = 1.50f;
    ds_vec4_t curb_col = {0.67f, 0.67f, 0.65f, 1.0f};
    ds_vec4_t curb_face = {0.54f, 0.54f, 0.52f, 1.0f};
    ds_vec4_t walk_col = {0.76f, 0.75f, 0.72f, 1.0f};
    ds_vec2_t z = {0.0f, 0.0f};

    if (has_curb) {
        float c0 = edge_off;
        float c1 = edge_off + side_sign * curb_w;
        /* Raised vertical Bordstein face facing the carriageway. */
        ds_vec3_t f0 = {a.x + rx * c0, road_y, a.z + rz * c0};
        ds_vec3_t f1 = {b.x + rx * c0, road_y, b.z + rz * c0};
        ds_vec3_t f2 = {b.x + rx * c0, curb_h, b.z + rz * c0};
        ds_vec3_t f3 = {a.x + rx * c0, curb_h, a.z + rz * c0};
        if (side_sign > 0.0f) {
            vb_quad(vb, f1, f0, f3, f2, z, z, z, z, curb_face);
            emit_ribbon_strip(vb, a, b, rx, rz, c0, c1, curb_h, 0, 1, curb_col);
        } else {
            vb_quad(vb, f0, f1, f2, f3, z, z, z, z, curb_face);
            emit_ribbon_strip(vb, a, b, rx, rz, c1, c0, curb_h, 0, 1, curb_col);
        }
    }

    if (has_sidewalk) {
        float s0 = edge_off + side_sign * (has_curb ? curb_w : 0.0f);
        float s1 = s0 + side_sign * walk_w;
        float sy = has_curb ? curb_h - 0.005f : road_y + 0.02f;
        if (side_sign > 0.0f) {
            emit_ribbon_strip(vb, a, b, rx, rz, s0, s1, sy, 0, 1, walk_col);
        } else {
            emit_ribbon_strip(vb, a, b, rx, rz, s1, s0, sy, 0, 1, walk_col);
        }
    }
}

/* Simple 2D cross product for ear-clipping roof triangulation. */
static float cross2(ds_dsmt_pt2_t a, ds_dsmt_pt2_t b, ds_dsmt_pt2_t c) {
    return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
}

static bool pt_in_tri(ds_dsmt_pt2_t p, ds_dsmt_pt2_t a, ds_dsmt_pt2_t b, ds_dsmt_pt2_t c) {
    float c1 = cross2(a, b, p);
    float c2 = cross2(b, c, p);
    float c3 = cross2(c, a, p);
    return (c1 >= 0.0f && c2 >= 0.0f && c3 >= 0.0f);
}

static void emit_building(ds_vbuf_t *vb, const ds_dsmt_bldg_t *b, const ds_dsmt_pt2_t *pts) {
    if (b->pt_count < 3U || b->pt_count > 128U) return;

    float cr = (float)((b->color_rgb >> 16) & 0xFFU) / 255.0f;
    float cg = (float)((b->color_rgb >> 8) & 0xFFU) / 255.0f;
    float cb = (float)(b->color_rgb & 0xFFU) / 255.0f;
    ds_vec4_t wall_col = {cr, cg, cb, 1.0f};
    /* Subtle terracotta/slate German roof tone. */
    ds_vec4_t roof_col = (b->roof_shape == DS_ROOF_GABLED || b->roof_shape == DS_ROOF_HIPPED)
        ? (ds_vec4_t){0.54f, 0.30f, 0.24f, 1.0f}
        : (ds_vec4_t){0.42f, 0.44f, 0.47f, 1.0f};

    /* v0.1.0 renders roads on flat ground y=0; clamp tile DEM elevations so buildings sit flush on ground. */
    float y0 = 0.0f;
    float y1 = b->height_m;
    ds_vec2_t z = {0.0f, 0.0f};

    /* Extruded exterior walls. Note: pts are CCW in (x, z), where +Z points South ->
     * walking i -> j puts interior on left (positive area in x,z), so outward wall normal
     * uses (j, i) order so cross(e1, e2) points outward!
     */
    for (uint32_t i = 0; i < b->pt_count; ++i) {
        uint32_t j = (i + 1U) % b->pt_count;
        ds_vec3_t a0 = {pts[i].x, y0, pts[i].z};
        ds_vec3_t b0 = {pts[j].x, y0, pts[j].z};
        ds_vec3_t b1 = {pts[j].x, y1, pts[j].z};
        ds_vec3_t a1 = {pts[i].x, y1, pts[i].z};
        vb_quad(vb, b0, a0, a1, b1, z, z, z, z, wall_col);
    }

    /* Ear-clipping roof cap (handles concave L-shaped and courtyard German buildings cleanly). */
    uint32_t idx[128];
    uint32_t rem = b->pt_count;
    for (uint32_t i = 0; i < rem; ++i) idx[i] = i;

    uint32_t guard = 0;
    while (rem >= 3U && guard < 512U) {
        guard++;
        bool clipped = false;
        for (uint32_t i = 0; i < rem; ++i) {
            uint32_t ip = (i + rem - 1U) % rem;
            uint32_t in = (i + 1U) % rem;
            ds_dsmt_pt2_t a = pts[idx[ip]];
            ds_dsmt_pt2_t c = pts[idx[i]];
            ds_dsmt_pt2_t d = pts[idx[in]];
            if (cross2(a, c, d) <= 1e-5f) continue;

            bool contains_other = false;
            for (uint32_t k = 0; k < rem; ++k) {
                if (k == ip || k == i || k == in) continue;
                if (pt_in_tri(pts[idx[k]], a, c, d)) {
                    contains_other = true;
                    break;
                }
            }
            if (contains_other) continue;

            /* Upward-facing (+Y) triangle: (a, d, c) in (x, z) gives normal +Y. */
            ds_vtx_t va = {a.x, y1, a.z, 0.0f, 1.0f, 0.0f, 0, 0, roof_col.x, roof_col.y, roof_col.z, 1.0f};
            ds_vtx_t vd = {d.x, y1, d.z, 0.0f, 1.0f, 0.0f, 0, 0, roof_col.x, roof_col.y, roof_col.z, 1.0f};
            ds_vtx_t vc = {c.x, y1, c.z, 0.0f, 1.0f, 0.0f, 0, 0, roof_col.x, roof_col.y, roof_col.z, 1.0f};
            vb_push(vb, va);
            vb_push(vb, vd);
            vb_push(vb, vc);

            for (uint32_t m = i; m + 1U < rem; ++m) idx[m] = idx[m + 1U];
            rem--;
            clipped = true;
            break;
        }
        if (!clipped) break;
    }
}

static int sign_atlas_slot(const ds_dsmt_sign_t *s) {
    switch (s->kind) {
        case DS_SIGN_STOP: return 0;
        case DS_SIGN_GIVE_WAY: return 1;
        case DS_SIGN_PRIORITY: return 2;
        case DS_SIGN_SPEED_LIMIT:
            if (s->param <= 35) return 3;
            if (s->param <= 55) return 4;
            return 5;
        case DS_SIGN_ZONE_30: return 6;
        case DS_SIGN_LIVING_STREET: return 7;
        case DS_SIGN_ZEBRA: return 8;
        case DS_SIGN_ROUNDABOUT: return 9;
        case DS_SIGN_ONEWAY: return 10;
        case DS_SIGN_NO_ENTRY: return 11;
        default: return 4;
    }
}

static void emit_sign(ds_vbuf_t *solid, ds_vbuf_t *signs, const ds_dsmt_sign_t *s) {
    /* Galvanized steel post (height 2.55m), clamped to flat ground y=0 in v0.1.0. */
    ds_vec4_t pole_col = {0.66f, 0.68f, 0.71f, 1.0f};
    ds_vec4_t back_col = {0.48f, 0.50f, 0.53f, 1.0f};
    vb_box(solid, (ds_vec3_t){s->x, 1.25f, s->z}, 0.0f, 0.038f, 1.25f, 0.038f, pole_col);

    /* Sign face points in direction (sin(yaw), 0, -cos(yaw)) — matching fetch_osm.py heading_yaw_from_vec(dx, dz)=atan2(dx, -dz)!
     * Wait: verify fetch_osm.py: heading_yaw_from_vec(dx, dz) = atan2(dx, -dz).
     * So direction vector is (sin(yaw), 0, -cos(yaw)).
     * Right vector when facing along that normal (i.e. looking AT the sign face) is (-cos(yaw), 0, -sin(yaw)).
     */
    float nx = sinf(s->yaw_rad);
    float nz = -cosf(s->yaw_rad);
    float rx = -cosf(s->yaw_rad);
    float rz = -sinf(s->yaw_rad);

    float half_w = 0.36f;
    float half_h = 0.36f;
    float cy = 2.35f;
    float off_f = 0.055f;

    ds_vec3_t p0 = {s->x + nx * off_f - rx * half_w, cy - half_h, s->z + nz * off_f - rz * half_w};
    ds_vec3_t p1 = {s->x + nx * off_f + rx * half_w, cy - half_h, s->z + nz * off_f + rz * half_w};
    ds_vec3_t p2 = {s->x + nx * off_f + rx * half_w, cy + half_h, s->z + nz * off_f + rz * half_w};
    ds_vec3_t p3 = {s->x + nx * off_f - rx * half_w, cy + half_h, s->z + nz * off_f - rz * half_w};

    int slot = sign_atlas_slot(s);
    int col = slot % 4;
    int row = slot / 4;
    float u0 = (float)col * 0.25f;
    float u1 = u0 + 0.25f;
    float v0 = (float)row / 3.0f;
    float v1 = v0 + (1.0f / 3.0f);

    ds_vec4_t white = {1.0f, 1.0f, 1.0f, 1.0f};
    /* Front textured face (v1 at bottom, v0 at top for top-down PNG). */
    vb_quad(signs, p0, p1, p2, p3, (ds_vec2_t){u0, v1}, (ds_vec2_t){u1, v1}, (ds_vec2_t){u1, v0}, (ds_vec2_t){u0, v0}, white);

    /* Subtle dark grey metallic rear backing plate slightly behind the face. */
    float off_b = 0.042f;
    ds_vec3_t b0 = {s->x + nx * off_b - rx * 0.24f, cy - 0.24f, s->z + nz * off_b - rz * 0.24f};
    ds_vec3_t b1 = {s->x + nx * off_b + rx * 0.24f, cy - 0.24f, s->z + nz * off_b + rz * 0.24f};
    ds_vec3_t b2 = {s->x + nx * off_b + rx * 0.24f, cy + 0.24f, s->z + nz * off_b + rz * 0.24f};
    ds_vec3_t b3 = {s->x + nx * off_b - rx * 0.24f, cy + 0.24f, s->z + nz * off_b - rz * 0.24f};
    ds_vec2_t z = {0, 0};
    vb_quad(solid, b1, b0, b3, b2, z, z, z, z, back_col);
}

static void emit_tlight_pole(ds_vbuf_t *solid, const ds_dsmt_tlight_t *t) {
    ds_vec4_t pole_col = {0.26f, 0.28f, 0.30f, 1.0f};
    ds_vec4_t housing_col = {0.11f, 0.12f, 0.14f, 1.0f};

    /* Main vertical dark-steel mast (4.6 m tall), clamped to flat ground y=0 in v0.1.0. */
    vb_box(solid, (ds_vec3_t){t->x, 2.3f, t->z}, 0.0f, 0.075f, 2.3f, 0.075f, pole_col);

    /* Signal housing box at y = 3.5m facing oncoming traffic (sin(yaw), 0, -cos(yaw)). */
    float nx = sinf(t->yaw_rad);
    float nz = -cosf(t->yaw_rad);
    float box_yaw = -t->yaw_rad;
    ds_vec3_t hc = {t->x + nx * 0.18f, 3.55f, t->z + nz * 0.18f};
    vb_box(solid, hc, box_yaw, 0.22f, 0.56f, 0.16f, housing_col);
}

static void emit_crossing(ds_vbuf_t *solid, const ds_dsmt_xing_t *x, const ds_country_profile_t *prof) {
    ds_vec4_t white = prof
        ? (ds_vec4_t){prof->crossing_color.x, prof->crossing_color.y, prof->crossing_color.z, 1.0f}
        : (ds_vec4_t){0.95f, 0.95f, 0.95f, 1.0f};
    /* Road forward axis is (sin(yaw), 0, -cos(yaw)); across-road right axis is (cos(yaw), 0, sin(yaw)). */
    float fx = sinf(x->yaw_rad);
    float fz = -cosf(x->yaw_rad);
    float rx = cosf(x->yaw_rad);
    float rz = sinf(x->yaw_rad);
    float y = 0.068f;
    ds_vec2_t z = {0, 0};

    if (x->kind == DS_XING_STOP_LINE) {
        /* Bold 0.48m German Haltlinie (Zeichen 294) across right half/full road. */
        float hw = x->width_m * 0.46f;
        float hl = 0.24f;
        ds_vec3_t p0 = {x->x - rx * hw - fx * hl, y, x->z - rz * hw - fz * hl};
        ds_vec3_t p1 = {x->x + rx * hw - fx * hl, y, x->z + rz * hw - fz * hl};
        ds_vec3_t p2 = {x->x + rx * hw + fx * hl, y, x->z + rz * hw + fz * hl};
        ds_vec3_t p3 = {x->x - rx * hw + fx * hl, y, x->z - rz * hw + fz * hl};
        vb_quad(solid, p0, p1, p2, p3, z, z, z, z, white);
    } else {
        /* Zebra pedestrian crossing stripes (0.50m wide bars, 3.2m long along street). */
        float hw = x->width_m * 0.45f;
        float hl = 1.60f;
        for (float u = -hw + 0.35f; u <= hw - 0.35f; u += 1.0f) {
            ds_vec3_t p0 = {x->x + rx * (u - 0.24f) - fx * hl, y, x->z + rz * (u - 0.24f) - fz * hl};
            ds_vec3_t p1 = {x->x + rx * (u + 0.24f) - fx * hl, y, x->z + rz * (u + 0.24f) - fz * hl};
            ds_vec3_t p2 = {x->x + rx * (u + 0.24f) + fx * hl, y, x->z + rz * (u + 0.24f) + fz * hl};
            ds_vec3_t p3 = {x->x + rx * (u - 0.24f) + fx * hl, y, x->z + rz * (u - 0.24f) + fz * hl};
            vb_quad(solid, p0, p1, p2, p3, z, z, z, z, white);
        }
    }
}

typedef struct {
    float min_x, max_x, min_z, max_z;
    float half_w;
} ds_road_aabb_t;

static bool point_hits_other_road(
    const ds_tile_data_t *tile,
    const ds_road_aabb_t *aabbs,
    uint32_t self_ri,
    float px,
    float pz
) {
    for (uint32_t rj = 0; rj < tile->road_count; ++rj) {
        if (rj == self_ri) continue;
        const ds_dsmt_road_t *o = &tile->roads[rj];
        if (o->pt_count < 2U || o->road_class == DS_ROAD_PEDESTRIAN) continue;
        const ds_road_aabb_t *ab = &aabbs[rj];
        float pad = ab->half_w + 1.15f;
        if (px < ab->min_x - pad || px > ab->max_x + pad || pz < ab->min_z - pad || pz > ab->max_z + pad) {
            continue;
        }
        float thresh_sq = pad * pad;
        for (uint32_t k = 0; k + 1U < o->pt_count; ++k) {
            ds_dsmt_pt3_t qa = tile->road_pts[o->first_pt + k];
            ds_dsmt_pt3_t qb = tile->road_pts[o->first_pt + k + 1U];
            float dx = qb.x - qa.x;
            float dz = qb.z - qa.z;
            float l2 = dx * dx + dz * dz;
            float t = l2 > 1e-4f ? ds_clampf(((px - qa.x) * dx + (pz - qa.z) * dz) / l2, 0.0f, 1.0f) : 0.0f;
            float cx = qa.x + dx * t;
            float cz = qa.z + dz * t;
            float d2 = (px - cx) * (px - cx) + (pz - cz) * (pz - cz);
            if (d2 < thresh_sq) return true;
        }
    }
    return false;
}

static bool sidewalk_span_clear(
    const ds_tile_data_t *tile,
    const ds_road_aabb_t *aabbs,
    uint32_t self_ri,
    ds_vec3_t ca,
    ds_vec3_t cb,
    float rx,
    float rz,
    float side_sign,
    float hw
) {
    if (aabbs == nullptr) return true;
    const float ts[3] = {0.0f, 0.5f, 1.0f};
    const float offs[2] = {hw + 0.15f, hw + 1.45f};
    for (int i = 0; i < 3; ++i) {
        float px = ca.x + (cb.x - ca.x) * ts[i];
        float pz = ca.z + (cb.z - ca.z) * ts[i];
        for (int j = 0; j < 2; ++j) {
            float sx = px + rx * (side_sign * offs[j]);
            float sz = pz + rz * (side_sign * offs[j]);
            if (point_hits_other_road(tile, aabbs, self_ri, sx, sz)) return false;
        }
    }
    return true;
}

void ds_tile_gpu_build(
    const ds_tile_data_t *tile,
    const ds_country_profile_t *profile,
    ds_tile_gpu_t *out
) {
    if (tile == nullptr || out == nullptr) return;
    ds_tile_gpu_destroy(out);

    ds_vbuf_t asphalt = {};
    ds_vbuf_t solid = {};
    ds_vbuf_t signs = {};

    ds_vec4_t mark_col = profile
        ? (ds_vec4_t){profile->center_line_color.x, profile->center_line_color.y, profile->center_line_color.z, 1.0f}
        : (ds_vec4_t){0.95f, 0.95f, 0.95f, 1.0f};

    /* Precompute per-road AABBs for fast sidewalk/curb clipping at intersections. */
    ds_road_aabb_t *road_aabbs = nullptr;
    if (tile->road_count > 0U) {
        road_aabbs = calloc(tile->road_count, sizeof(ds_road_aabb_t));
        for (uint32_t ri = 0; ri < tile->road_count && road_aabbs != nullptr; ++ri) {
            const ds_dsmt_road_t *r = &tile->roads[ri];
            if (r->pt_count == 0U) continue;
            ds_dsmt_pt3_t p0 = tile->road_pts[r->first_pt];
            ds_road_aabb_t ab = {p0.x, p0.x, p0.z, p0.z, r->width_m * 0.5f};
            for (uint32_t pi = 1; pi < r->pt_count; ++pi) {
                ds_dsmt_pt3_t pt = tile->road_pts[r->first_pt + pi];
                if (pt.x < ab.min_x) ab.min_x = pt.x;
                if (pt.x > ab.max_x) ab.max_x = pt.x;
                if (pt.z < ab.min_z) ab.min_z = pt.z;
                if (pt.z > ab.max_z) ab.max_z = pt.z;
            }
            road_aabbs[ri] = ab;
        }
    }

    /* 1. Roads: textured asphalt ribbons + raised Bordsteine + sidewalks + German StVO markings. */
    for (uint32_t ri = 0; ri < tile->road_count; ++ri) {
        const ds_dsmt_road_t *r = &tile->roads[ri];
        if (r->pt_count < 2U) continue;

        float ry = road_layer_y(r->road_class);
        float hw = r->width_m * 0.5f;
        ds_vec4_t surf_col = road_surface_color(r->road_class, r->surface);
        bool has_curb = (r->flags & DS_ROAD_FLAG_CURBS) != 0U;
        bool sw_l = (r->flags & DS_ROAD_FLAG_SIDEWALK_L) != 0U;
        bool sw_r = (r->flags & DS_ROAD_FLAG_SIDEWALK_R) != 0U;
        bool draw_center = (r->road_class <= DS_ROAD_TERTIARY) && ((r->flags & DS_ROAD_FLAG_ONEWAY) == 0U) && (r->width_m >= 5.2f);
        bool draw_edges = (r->road_class <= DS_ROAD_SECONDARY);

        float dist_acc = 0.0f;
        for (uint32_t pi = 0; pi + 1U < r->pt_count; ++pi) {
            ds_dsmt_pt3_t pa = tile->road_pts[r->first_pt + pi];
            ds_dsmt_pt3_t pb = tile->road_pts[r->first_pt + pi + 1U];
            float dx = pb.x - pa.x;
            float dz = pb.z - pa.z;
            float seg_len = hypotf(dx, dz);
            if (seg_len < 0.05f) continue;

            float ux = dx / seg_len;
            float uz = dz / seg_len;
            float rx = -uz;
            float rz = ux;

            ds_vec3_t a = {pa.x, ry, pa.z};
            ds_vec3_t b = {pb.x, ry, pb.z};
            /* Extend ends slightly by 0.25*hw to seal sharp polyline corner gaps smoothly. */
            float cap = fminf(hw * 0.35f, 1.4f);
            ds_vec3_t a_ext = {pa.x - ux * cap, ry, pa.z - uz * cap};
            ds_vec3_t b_ext = {pb.x + ux * cap, ry, pb.z + uz * cap};

            emit_ribbon_strip(&asphalt, a_ext, b_ext, rx, rz, -hw, hw, ry, dist_acc * 0.1f, (dist_acc + seg_len) * 0.1f, surf_col);

            /* Subdivide curbs & sidewalks into ~2.5m spans and clip strictly against all intersecting streets. */
            if (has_curb || sw_r || sw_l) {
                int chunks = (int)ceilf(seg_len / 2.5f);
                if (chunks < 1) chunks = 1;
                if (chunks > 80) chunks = 80;
                for (int ci = 0; ci < chunks; ++ci) {
                    float t0 = (float)ci / (float)chunks;
                    float t1 = (float)(ci + 1) / (float)chunks;
                    ds_vec3_t ca = {pa.x + dx * t0, ry, pa.z + dz * t0};
                    ds_vec3_t cb = {pa.x + dx * t1, ry, pa.z + dz * t1};

                    if ((has_curb || sw_r) && sidewalk_span_clear(tile, road_aabbs, ri, ca, cb, rx, rz, 1.0f, hw)) {
                        emit_curb_and_sidewalk(&solid, ca, cb, rx, rz, hw, 1.0f, ry, has_curb, sw_r);
                    }
                    if ((has_curb || sw_l) && sidewalk_span_clear(tile, road_aabbs, ri, ca, cb, rx, rz, -1.0f, hw)) {
                        emit_curb_and_sidewalk(&solid, ca, cb, rx, rz, -hw, -1.0f, ry, has_curb, sw_l);
                    }
                }
            }

            /* Crisp German StVO edge lines (Zeichen 295). */
            float my = ry + 0.018f;
            if (draw_edges) {
                emit_ribbon_strip(&solid, a, b, rx, rz, hw - 0.22f, hw - 0.10f, my, 0, 1, mark_col);
                emit_ribbon_strip(&solid, a, b, rx, rz, -hw + 0.10f, -hw + 0.22f, my, 0, 1, mark_col);
            }

            /* Dashed white StVO center line (Leitlinie Zeichen 340: 3m dash / 3m gap). */
            if (draw_center) {
                float pos = 0.0f;
                while (pos < seg_len) {
                    float phase = fmodf(dist_acc + pos, 6.0f);
                    if (phase < 3.0f) {
                        float d0 = pos;
                        float d1 = fminf(seg_len, pos + (3.0f - phase));
                        if (d1 - d0 > 0.25f) {
                            ds_vec3_t da = {pa.x + ux * d0, my, pa.z + uz * d0};
                            ds_vec3_t db = {pa.x + ux * d1, my, pa.z + uz * d1};
                            emit_ribbon_strip(&solid, da, db, rx, rz, -0.065f, 0.065f, my, 0, 1, mark_col);
                        }
                        pos = d1 + 3.0f;
                    } else {
                        pos += (6.0f - phase);
                    }
                }
            }
            dist_acc += seg_len;
        }
    }

    /* 2. Crossings & stop lines. */
    for (uint32_t i = 0; i < tile->xing_count; ++i) {
        emit_crossing(&solid, &tile->xings[i], profile);
    }

    /* 3. Buildings. */
    for (uint32_t i = 0; i < tile->bldg_count; ++i) {
        const ds_dsmt_bldg_t *b = &tile->bldgs[i];
        emit_building(&solid, b, &tile->bldg_pts[b->first_pt]);
    }

    /* 4. German traffic signs (3D poles + textured StVO faces). */
    for (uint32_t i = 0; i < tile->sign_count; ++i) {
        emit_sign(&solid, &signs, &tile->signs[i]);
    }

    /* 5. Traffic light poles & housings (dynamic lenses rendered live per frame). */
    for (uint32_t i = 0; i < tile->tlight_count; ++i) {
        emit_tlight_pole(&solid, &tile->tlights[i]);
    }

    upload_mesh(&asphalt, &out->asphalt);
    upload_mesh(&solid, &out->solid);
    upload_mesh(&signs, &out->signs);

    free(road_aabbs);
    free(asphalt.data);
    free(solid.data);
    free(signs.data);
}

void ds_tile_gpu_destroy(ds_tile_gpu_t *gpu) {
    if (gpu == nullptr) return;
    ds_gpu_mesh_t *meshes[3] = {&gpu->asphalt, &gpu->solid, &gpu->signs};
    for (int i = 0; i < 3; ++i) {
        if (meshes[i]->vao) glDeleteVertexArrays(1, &meshes[i]->vao);
        if (meshes[i]->vbo) glDeleteBuffers(1, &meshes[i]->vbo);
        *meshes[i] = (ds_gpu_mesh_t){};
    }
}

#endif /* __EMSCRIPTEN__ */
