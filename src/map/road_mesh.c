/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — ETS2-level 3D terrain, street, German architecture, furniture & GPU-instanced vegetation mesh builder */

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

static void vb_tri(
    ds_vbuf_t *vb,
    ds_vec3_t p0, ds_vec3_t p1, ds_vec3_t p2,
    ds_vec2_t uv0, ds_vec2_t uv1, ds_vec2_t uv2,
    ds_vec4_t col
) {
    ds_vec3_t e1 = ds_vec3_sub(p1, p0);
    ds_vec3_t e2 = ds_vec3_sub(p2, p0);
    ds_vec3_t n = ds_vec3_norm(ds_vec3_cross(e1, e2));
    vb_push(vb, (ds_vtx_t){p0.x, p0.y, p0.z, n.x, n.y, n.z, uv0.x, uv0.y, col.x, col.y, col.z, col.w});
    vb_push(vb, (ds_vtx_t){p1.x, p1.y, p1.z, n.x, n.y, n.z, uv1.x, uv1.y, col.x, col.y, col.z, col.w});
    vb_push(vb, (ds_vtx_t){p2.x, p2.y, p2.z, n.x, n.y, n.z, uv2.x, uv2.y, col.x, col.y, col.z, col.w});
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
    vb_quad(vb, corners[0], corners[1], corners[5], corners[4], z0, z1, z2, z3, col);
    vb_quad(vb, corners[2], corners[3], corners[7], corners[6], z0, z1, z2, z3, col);
    vb_quad(vb, corners[1], corners[2], corners[6], corners[5], z0, z1, z2, z3, col);
    vb_quad(vb, corners[3], corners[0], corners[4], corners[7], z0, z1, z2, z3, col);
    vb_quad(vb, corners[4], corners[5], corners[6], corners[7], z0, z1, z2, z3, col);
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

static inline float dem_y(const ds_tile_data_t *tile, float x, float z) {
    return ds_tile_sample_elev(tile, x, z, nullptr, nullptr);
}

/* Build DEM 17x17 terrain heightmap mesh with smooth normals & 0..1 satellite orthophoto UVs. */
static void emit_terrain(ds_vbuf_t *vb, const ds_tile_data_t *tile) {
    float min_x = tile->header.min_x;
    float max_x = tile->header.max_x;
    float min_z = tile->header.min_z;
    float max_z = tile->header.max_z;
    if (max_x - min_x < 10.0f || max_z - min_z < 10.0f) {
        min_x = -390.0f; max_x = 390.0f;
        min_z = -390.0f; max_z = 390.0f;
    }

    uint32_t gw = (tile->dem_w >= 2U && tile->dem_heights != nullptr) ? tile->dem_w : 9U;
    uint32_t gh = (tile->dem_h >= 2U && tile->dem_heights != nullptr) ? tile->dem_h : 9U;
    float dx = (max_x - min_x) / (float)(gw - 1U);
    float dz = (max_z - min_z) / (float)(gh - 1U);
    ds_vec4_t white = {1.0f, 1.0f, 1.0f, 1.0f};

    for (uint32_t iz = 0; iz + 1U < gh; ++iz) {
        float v0 = (float)iz / (float)(gh - 1U);
        float v1 = (float)(iz + 1U) / (float)(gh - 1U);
        float z0 = min_z + (float)iz * dz;
        float z1 = min_z + (float)(iz + 1U) * dz;

        for (uint32_t ix = 0; ix + 1U < gw; ++ix) {
            float u0 = (float)ix / (float)(gw - 1U);
            float u1 = (float)(ix + 1U) / (float)(gw - 1U);
            float x0 = min_x + (float)ix * dx;
            float x1 = min_x + (float)(ix + 1U) * dx;

            float hx0, hz0, hx1, hz1, hx2, hz2, hx3, hz3;
            float y00 = ds_tile_sample_elev(tile, x0, z0, &hx0, &hz0);
            float y10 = ds_tile_sample_elev(tile, x1, z0, &hx1, &hz1);
            float y11 = ds_tile_sample_elev(tile, x1, z1, &hx2, &hz2);
            float y01 = ds_tile_sample_elev(tile, x0, z1, &hx3, &hz3);

            ds_vec3_t n00 = ds_vec3_norm((ds_vec3_t){-hx0, 1.0f, -hz0});
            ds_vec3_t n10 = ds_vec3_norm((ds_vec3_t){-hx1, 1.0f, -hz1});
            ds_vec3_t n11 = ds_vec3_norm((ds_vec3_t){-hx2, 1.0f, -hz2});
            ds_vec3_t n01 = ds_vec3_norm((ds_vec3_t){-hx3, 1.0f, -hz3});

            /* Counter-clockwise upward-facing (+Y) quads in X/Z (+Z South): (00, 01, 11) and (00, 11, 10). */
            ds_vtx_t a = {x0, y00, z0, n00.x, n00.y, n00.z, u0, v0, white.x, white.y, white.z, 1.0f};
            ds_vtx_t b = {x0, y01, z1, n01.x, n01.y, n01.z, u0, v1, white.x, white.y, white.z, 1.0f};
            ds_vtx_t c = {x1, y11, z1, n11.x, n11.y, n11.z, u1, v1, white.x, white.y, white.z, 1.0f};
            ds_vtx_t d = {x1, y10, z0, n10.x, n10.y, n10.z, u1, v0, white.x, white.y, white.z, 1.0f};
            vb_push(vb, a); vb_push(vb, b); vb_push(vb, c);
            vb_push(vb, a); vb_push(vb, c); vb_push(vb, d);
        }
    }
}

/* Layer road elevation subtly above DEM by road importance so intersections & hills never Z-fight. */
static float road_layer_y(ds_road_class_t rc) {
    switch (rc) {
        case DS_ROAD_MOTORWAY: return 0.165f;
        case DS_ROAD_TRUNK: return 0.155f;
        case DS_ROAD_PRIMARY: return 0.145f;
        case DS_ROAD_SECONDARY: return 0.135f;
        case DS_ROAD_TERTIARY: return 0.125f;
        case DS_ROAD_RESIDENTIAL: return 0.115f;
        case DS_ROAD_UNCLASSIFIED: return 0.110f;
        case DS_ROAD_LIVING_STREET: return 0.105f;
        case DS_ROAD_SERVICE: return 0.095f;
        default: return 0.085f;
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
        return (ds_vec4_t){0.21f, 0.22f, 0.24f, 1.0f};
    }
    return (ds_vec4_t){0.26f, 0.27f, 0.29f, 1.0f};
}

static void emit_ribbon_draped(
    ds_vbuf_t *vb,
    const ds_tile_data_t *tile,
    ds_vec3_t a, ds_vec3_t b,
    float rx, float rz,
    float off_l, float off_r,
    float y_off,
    float v0, float v1,
    ds_vec4_t col
) {
    float x0 = a.x + rx * off_l, z0 = a.z + rz * off_l;
    float x1 = a.x + rx * off_r, z1 = a.z + rz * off_r;
    float x2 = b.x + rx * off_r, z2 = b.z + rz * off_r;
    float x3 = b.x + rx * off_l, z3 = b.z + rz * off_l;
    ds_vec3_t p0 = {x0, dem_y(tile, x0, z0) + y_off, z0};
    ds_vec3_t p1 = {x1, dem_y(tile, x1, z1) + y_off, z1};
    ds_vec3_t p2 = {x2, dem_y(tile, x2, z2) + y_off, z2};
    ds_vec3_t p3 = {x3, dem_y(tile, x3, z3) + y_off, z3};
    vb_quad(vb, p0, p1, p2, p3, (ds_vec2_t){0.0f, v0}, (ds_vec2_t){1.0f, v0}, (ds_vec2_t){1.0f, v1}, (ds_vec2_t){0.0f, v1}, col);
}

static void emit_curb_and_sidewalk(
    ds_vbuf_t *vb,
    const ds_tile_data_t *tile,
    ds_vec3_t a, ds_vec3_t b,
    float rx, float rz,
    float edge_off,
    float side_sign,
    float road_y,
    bool has_curb,
    bool has_sidewalk
) {
    float curb_h = road_y + 0.13f;
    float curb_w = 0.18f;
    float walk_w = 1.50f;
    ds_vec4_t curb_col = {0.68f, 0.68f, 0.66f, 1.0f};
    ds_vec4_t curb_face = {0.53f, 0.53f, 0.51f, 1.0f};
    ds_vec4_t walk_col = {0.77f, 0.76f, 0.73f, 1.0f};
    ds_vec2_t z = {0.0f, 0.0f};

    if (has_curb) {
        float c0 = edge_off;
        float c1 = edge_off + side_sign * curb_w;
        float ax = a.x + rx * c0, az = a.z + rz * c0;
        float bx = b.x + rx * c0, bz = b.z + rz * c0;
        float ya = dem_y(tile, ax, az);
        float yb = dem_y(tile, bx, bz);
        ds_vec3_t f0 = {ax, ya + road_y, az};
        ds_vec3_t f1 = {bx, yb + road_y, bz};
        ds_vec3_t f2 = {bx, yb + curb_h, bz};
        ds_vec3_t f3 = {ax, ya + curb_h, az};
        if (side_sign > 0.0f) {
            vb_quad(vb, f1, f0, f3, f2, z, z, z, z, curb_face);
            emit_ribbon_draped(vb, tile, a, b, rx, rz, c0, c1, curb_h, 0, 1, curb_col);
        } else {
            vb_quad(vb, f0, f1, f2, f3, z, z, z, z, curb_face);
            emit_ribbon_draped(vb, tile, a, b, rx, rz, c1, c0, curb_h, 0, 1, curb_col);
        }
    }

    if (has_sidewalk) {
        float s0 = edge_off + side_sign * (has_curb ? curb_w : 0.0f);
        float s1 = s0 + side_sign * walk_w;
        float sy = has_curb ? curb_h - 0.005f : road_y + 0.02f;
        if (side_sign > 0.0f) {
            emit_ribbon_draped(vb, tile, a, b, rx, rz, s0, s1, sy, 0, 1, walk_col);
        } else {
            emit_ribbon_draped(vb, tile, a, b, rx, rz, s1, s0, sy, 0, 1, walk_col);
        }
    }
}

/* Rounded curb quarter-cap at curb interruption corners (junctions) for ETS2 smoothness. */
static void emit_curb_round_cap(
    ds_vbuf_t *vb,
    const ds_tile_data_t *tile,
    ds_vec3_t edge_pt,
    float ux, float uz, /* outward tangent along road into junction */
    float rx, float rz,
    float side_sign,
    float road_y
) {
    float r_in = 0.0f;
    float r_out = 0.42f;
    float curb_h = road_y + 0.13f;
    float base_y = dem_y(tile, edge_pt.x, edge_pt.z);
    ds_vec4_t curb_col = {0.68f, 0.68f, 0.66f, 1.0f};
    ds_vec2_t z = {0, 0};

    float ox = rx * side_sign;
    float oz = rz * side_sign;
    ds_vec3_t center = {edge_pt.x + ox * r_out, base_y + curb_h, edge_pt.z + oz * r_out};

    const int segs = 4;
    for (int i = 0; i < segs; ++i) {
        float a0 = (float)i / (float)segs * (DS_PI_F * 0.5f);
        float a1 = (float)(i + 1) / (float)segs * (DS_PI_F * 0.5f);
        float dx0 = -ox * cosf(a0) + ux * sinf(a0);
        float dz0 = -oz * cosf(a0) + uz * sinf(a0);
        float dx1 = -ox * cosf(a1) + ux * sinf(a1);
        float dz1 = -oz * cosf(a1) + uz * sinf(a1);
        ds_vec3_t p0 = {center.x + dx0 * r_out, center.y, center.z + dz0 * r_out};
        ds_vec3_t p1 = {center.x + dx1 * r_out, center.y, center.z + dz1 * r_out};
        (void)r_in;
        if (side_sign > 0.0f) vb_tri(vb, center, p1, p0, z, z, z, curb_col);
        else vb_tri(vb, center, p0, p1, z, z, z, curb_col);
    }
}

/* Crisp painted white German StVO lane direction arrow (Zeichen 297). */
static void emit_lane_arrow(
    ds_vbuf_t *vb,
    const ds_tile_data_t *tile,
    float cx, float cz,
    float ux, float uz, /* direction of arrow travel */
    float y_off,
    ds_vec4_t col
) {
    float rx = -uz;
    float rz = ux;
    float y = dem_y(tile, cx, cz) + y_off;
    ds_vec2_t z = {0, 0};
    /* Shaft: 2.2m long, 0.24m wide */
    ds_vec3_t s0 = {cx - ux * 1.4f - rx * 0.12f, y, cz - uz * 1.4f - rz * 0.12f};
    ds_vec3_t s1 = {cx - ux * 1.4f + rx * 0.12f, y, cz - uz * 1.4f + rz * 0.12f};
    ds_vec3_t s2 = {cx + ux * 0.6f + rx * 0.12f, y, cz + uz * 0.6f + rz * 0.12f};
    ds_vec3_t s3 = {cx + ux * 0.6f - rx * 0.12f, y, cz + uz * 0.6f - rz * 0.12f};
    vb_quad(vb, s0, s1, s2, s3, z, z, z, z, col);
    /* Pointed arrowhead triangle */
    ds_vec3_t h0 = {cx + ux * 0.45f - rx * 0.44f, y, cz + uz * 0.45f - rz * 0.44f};
    ds_vec3_t h1 = {cx + ux * 0.45f + rx * 0.44f, y, cz + uz * 0.45f + rz * 0.44f};
    ds_vec3_t h2 = {cx + ux * 1.65f, y, cz + uz * 1.65f};
    vb_tri(vb, h0, h1, h2, z, z, z, col);
}

static float cross2(ds_dsmt_pt2_t a, ds_dsmt_pt2_t b, ds_dsmt_pt2_t c) {
    return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
}

static bool pt_in_tri(ds_dsmt_pt2_t p, ds_dsmt_pt2_t a, ds_dsmt_pt2_t b, ds_dsmt_pt2_t c) {
    float c1 = cross2(a, b, p);
    float c2 = cross2(b, c, p);
    float c3 = cross2(c, a, p);
    return (c1 >= 0.0f && c2 >= 0.0f && c3 >= 0.0f);
}

/* Emit German architecture: textured facade walls with foundation skirts + Satteldach / Walmdach pitched tiled roofs. */
static void emit_building(
    ds_vbuf_t *walls,
    ds_vbuf_t *roofs,
    const ds_tile_data_t *tile,
    const ds_dsmt_bldg_t *b,
    const ds_dsmt_pt2_t *pts
) {
    if (b->pt_count < 3U || b->pt_count > 128U) return;

    float cr = (float)((b->color_rgb >> 16) & 0xFFU) / 255.0f;
    float cg = (float)((b->color_rgb >> 8) & 0xFFU) / 255.0f;
    float cb = (float)(b->color_rgb & 0xFFU) / 255.0f;
    /* Warm bright German plaster tint so facade_de.png windows pop crisply */
    ds_vec4_t wall_col = {
        ds_clampf(cr * 1.06f, 0.55f, 1.0f),
        ds_clampf(cg * 1.06f, 0.55f, 1.0f),
        ds_clampf(cb * 1.06f, 0.55f, 1.0f),
        1.0f,
    };

    /* Compute footprint centroid and terrain elevation range so houses sit solidly into slopes! */
    float cx = 0.0f, cz = 0.0f;
    float min_ground = 1e9f, max_ground = -1e9f;
    for (uint32_t i = 0; i < b->pt_count; ++i) {
        cx += pts[i].x;
        cz += pts[i].z;
        float gy = dem_y(tile, pts[i].x, pts[i].z);
        if (gy < min_ground) min_ground = gy;
        if (gy > max_ground) max_ground = gy;
    }
    cx /= (float)b->pt_count;
    cz /= (float)b->pt_count;

    float y0 = min_ground - 2.0f; /* Foundation skirt prevents floating on steep Kassel hills */
    float eave_y = max_ground + b->height_m;
    float wall_h = eave_y - y0;

    /* 1. Textured exterior walls (facade_de.png repeats every 4.2m horizontally & 3.1m vertically). */
    for (uint32_t i = 0; i < b->pt_count; ++i) {
        uint32_t j = (i + 1U) % b->pt_count;
        float elen = hypotf(pts[j].x - pts[i].x, pts[j].z - pts[i].z);
        float u_rep = fmaxf(0.5f, roundf(elen / 4.2f));
        float v_rep = fmaxf(1.0f, roundf(wall_h / 3.1f));
        ds_vec3_t a0 = {pts[i].x, y0, pts[i].z};
        ds_vec3_t b0 = {pts[j].x, y0, pts[j].z};
        ds_vec3_t b1 = {pts[j].x, eave_y, pts[j].z};
        ds_vec3_t a1 = {pts[i].x, eave_y, pts[i].z};
        vb_quad(
            walls, b0, a0, a1, b1,
            (ds_vec2_t){0.0f, v_rep},
            (ds_vec2_t){u_rep, v_rep},
            (ds_vec2_t){u_rep, 0.0f},
            (ds_vec2_t){0.0f, 0.0f},
            wall_col
        );
    }

    /* Authentic German terracotta clay vs dark anthracite slate roof palette. */
    uint32_t h_hash = (uint32_t)(fabsf(cx * 31.7f + cz * 17.3f));
    ds_vec4_t roof_col;
    if (b->roof_shape == DS_ROOF_FLAT) {
        roof_col = (ds_vec4_t){0.46f, 0.48f, 0.51f, 1.0f};
    } else if ((h_hash % 5U) == 0U) {
        roof_col = (ds_vec4_t){0.26f, 0.28f, 0.32f, 1.0f}; /* Anthracite slate tiles */
    } else if ((h_hash % 3U) == 0U) {
        roof_col = (ds_vec4_t){0.58f, 0.30f, 0.22f, 1.0f}; /* Deep clay brick red */
    } else {
        roof_col = (ds_vec4_t){0.69f, 0.36f, 0.24f, 1.0f}; /* Classic Hessian terracotta */
    }

    /* 2. Pitched German Satteldach (gabled) for 4-corner residential buildings! */
    if ((b->roof_shape == DS_ROOF_GABLED || (b->roof_shape == DS_ROOF_HIPPED && b->pt_count == 4U && b->height_m <= 12.0f)) &&
        b->pt_count == 4U) {
        float l0 = hypotf(pts[1].x - pts[0].x, pts[1].z - pts[0].z);
        float l1 = hypotf(pts[2].x - pts[1].x, pts[2].z - pts[1].z);
        /* Choose ridge along the longer axis of the 4-corner house. */
        int k0 = (l0 >= l1) ? 0 : 1;
        ds_dsmt_pt2_t p0 = pts[(k0 + 0) % 4];
        ds_dsmt_pt2_t p1 = pts[(k0 + 1) % 4];
        ds_dsmt_pt2_t p2 = pts[(k0 + 2) % 4];
        ds_dsmt_pt2_t p3 = pts[(k0 + 3) % 4];

        float short_span = (l0 >= l1) ? l1 : l0;
        float long_span = (l0 >= l1) ? l0 : l1;
        float ridge_h = ds_clampf(short_span * 0.34f, 1.6f, 4.6f);
        float ry = eave_y + ridge_h;

        /* Midpoints of the two short gable ends: (p1..p2) and (p3..p0). */
        ds_vec3_t r_a = {0.5f * (p3.x + p0.x), ry, 0.5f * (p3.z + p0.z)};
        ds_vec3_t r_b = {0.5f * (p1.x + p2.x), ry, 0.5f * (p1.z + p2.z)};

        ds_vec3_t v0 = {p0.x, eave_y, p0.z};
        ds_vec3_t v1 = {p1.x, eave_y, p1.z};
        ds_vec3_t v2 = {p2.x, eave_y, p2.z};
        ds_vec3_t v3 = {p3.x, eave_y, p3.z};

        float u_tile = fmaxf(1.0f, long_span / 3.0f);
        float v_tile = fmaxf(1.0f, hypotf(short_span * 0.5f, ridge_h) / 2.6f);

        if (b->roof_shape == DS_ROOF_GABLED) {
            /* Two pitched tiled slopes (CCW looking from above/outside) */
            vb_quad(roofs, v1, v0, r_a, r_b,
                (ds_vec2_t){0, v_tile}, (ds_vec2_t){u_tile, v_tile}, (ds_vec2_t){u_tile, 0}, (ds_vec2_t){0, 0}, roof_col);
            vb_quad(roofs, v3, v2, r_b, r_a,
                (ds_vec2_t){0, v_tile}, (ds_vec2_t){u_tile, v_tile}, (ds_vec2_t){u_tile, 0}, (ds_vec2_t){0, 0}, roof_col);
            /* Two plastered gable end triangles */
            vb_tri(walls, v2, v1, r_b, (ds_vec2_t){0, 1}, (ds_vec2_t){1, 1}, (ds_vec2_t){0.5f, 0}, wall_col);
            vb_tri(walls, v0, v3, r_a, (ds_vec2_t){0, 1}, (ds_vec2_t){1, 1}, (ds_vec2_t){0.5f, 0}, wall_col);
        } else {
            /* Hipped Walmdach: inset ridge endpoints 22% inward from gable ends */
            ds_vec3_t h_a = ds_vec3_lerp(r_a, r_b, 0.22f);
            ds_vec3_t h_b = ds_vec3_lerp(r_b, r_a, 0.22f);
            vb_quad(roofs, v1, v0, h_a, h_b,
                (ds_vec2_t){0, v_tile}, (ds_vec2_t){u_tile, v_tile}, (ds_vec2_t){u_tile * 0.8f, 0}, (ds_vec2_t){u_tile * 0.2f, 0}, roof_col);
            vb_quad(roofs, v3, v2, h_b, h_a,
                (ds_vec2_t){0, v_tile}, (ds_vec2_t){u_tile, v_tile}, (ds_vec2_t){u_tile * 0.8f, 0}, (ds_vec2_t){u_tile * 0.2f, 0}, roof_col);
            vb_tri(roofs, v2, v1, h_b, (ds_vec2_t){0, v_tile}, (ds_vec2_t){v_tile, v_tile}, (ds_vec2_t){v_tile * 0.5f, 0}, roof_col);
            vb_tri(roofs, v0, v3, h_a, (ds_vec2_t){0, v_tile}, (ds_vec2_t){v_tile, v_tile}, (ds_vec2_t){v_tile * 0.5f, 0}, roof_col);
        }
        return;
    }

    /* 3. Pitched pyramidal/hipped roof for convex small multi-corner polygons (5..8 corners). */
    if ((b->roof_shape == DS_ROOF_GABLED || b->roof_shape == DS_ROOF_HIPPED || b->roof_shape == DS_ROOF_PYRAMIDAL) &&
        b->pt_count <= 8U) {
        bool convex = true;
        for (uint32_t i = 0; i < b->pt_count; ++i) {
            uint32_t ip = (i + b->pt_count - 1U) % b->pt_count;
            uint32_t in = (i + 1U) % b->pt_count;
            if (cross2(pts[ip], pts[i], pts[in]) < 0.0f) {
                convex = false;
                break;
            }
        }
        if (convex) {
            float avg_r = 0.0f;
            for (uint32_t i = 0; i < b->pt_count; ++i) avg_r += hypotf(pts[i].x - cx, pts[i].z - cz);
            avg_r /= (float)b->pt_count;
            float apex_h = ds_clampf(avg_r * 0.35f, 1.5f, 4.2f);
            ds_vec3_t apex = {cx, eave_y + apex_h, cz};
            for (uint32_t i = 0; i < b->pt_count; ++i) {
                uint32_t j = (i + 1U) % b->pt_count;
                float elen = hypotf(pts[j].x - pts[i].x, pts[j].z - pts[i].z);
                float ut = fmaxf(1.0f, elen / 3.0f);
                float vt = fmaxf(1.0f, avg_r / 2.6f);
                ds_vec3_t va = {pts[i].x, eave_y, pts[i].z};
                ds_vec3_t vb_pt = {pts[j].x, eave_y, pts[j].z};
                vb_tri(roofs, vb_pt, va, apex, (ds_vec2_t){0, vt}, (ds_vec2_t){ut, vt}, (ds_vec2_t){ut * 0.5f, 0}, roof_col);
            }
            return;
        }
    }

    /* 4. Ear-clipping flat roof cap for commercial / complex concave footprints. */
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

            ds_vtx_t va = {a.x, eave_y, a.z, 0.0f, 1.0f, 0.0f, a.x * 0.25f, a.z * 0.25f, roof_col.x, roof_col.y, roof_col.z, 1.0f};
            ds_vtx_t vd = {d.x, eave_y, d.z, 0.0f, 1.0f, 0.0f, d.x * 0.25f, d.z * 0.25f, roof_col.x, roof_col.y, roof_col.z, 1.0f};
            ds_vtx_t vc = {c.x, eave_y, c.z, 0.0f, 1.0f, 0.0f, c.x * 0.25f, c.z * 0.25f, roof_col.x, roof_col.y, roof_col.z, 1.0f};
            vb_push(roofs, va);
            vb_push(roofs, vd);
            vb_push(roofs, vc);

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

static void emit_sign(ds_vbuf_t *solid, ds_vbuf_t *signs, const ds_tile_data_t *tile, const ds_dsmt_sign_t *s) {
    float gy = dem_y(tile, s->x, s->z);
    ds_vec4_t pole_col = {0.66f, 0.68f, 0.71f, 1.0f};
    ds_vec4_t back_col = {0.48f, 0.50f, 0.53f, 1.0f};
    vb_box(solid, (ds_vec3_t){s->x, gy + 1.25f, s->z}, 0.0f, 0.038f, 1.25f, 0.038f, pole_col);

    float nx = sinf(s->yaw_rad);
    float nz = -cosf(s->yaw_rad);
    float rx = -cosf(s->yaw_rad);
    float rz = -sinf(s->yaw_rad);

    float half_w = 0.36f;
    float half_h = 0.36f;
    float cy = gy + 2.35f;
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
    vb_quad(signs, p0, p1, p2, p3, (ds_vec2_t){u0, v1}, (ds_vec2_t){u1, v1}, (ds_vec2_t){u1, v0}, (ds_vec2_t){u0, v0}, white);

    float off_b = 0.042f;
    ds_vec3_t b0 = {s->x + nx * off_b - rx * 0.24f, cy - 0.24f, s->z + nz * off_b - rz * 0.24f};
    ds_vec3_t b1 = {s->x + nx * off_b + rx * 0.24f, cy - 0.24f, s->z + nz * off_b + rz * 0.24f};
    ds_vec3_t b2 = {s->x + nx * off_b + rx * 0.24f, cy + 0.24f, s->z + nz * off_b + rz * 0.24f};
    ds_vec3_t b3 = {s->x + nx * off_b - rx * 0.24f, cy + 0.24f, s->z + nz * off_b - rz * 0.24f};
    ds_vec2_t z = {0, 0};
    vb_quad(solid, b1, b0, b3, b2, z, z, z, z, back_col);
}

static void emit_tlight_pole(ds_vbuf_t *solid, const ds_tile_data_t *tile, const ds_dsmt_tlight_t *t) {
    float gy = dem_y(tile, t->x, t->z);
    ds_vec4_t pole_col = {0.26f, 0.28f, 0.30f, 1.0f};
    ds_vec4_t housing_col = {0.11f, 0.12f, 0.14f, 1.0f};

    vb_box(solid, (ds_vec3_t){t->x, gy + 2.3f, t->z}, 0.0f, 0.075f, 2.3f, 0.075f, pole_col);

    float nx = sinf(t->yaw_rad);
    float nz = -cosf(t->yaw_rad);
    float box_yaw = -t->yaw_rad;
    ds_vec3_t hc = {t->x + nx * 0.18f, gy + 3.55f, t->z + nz * 0.18f};
    vb_box(solid, hc, box_yaw, 0.22f, 0.56f, 0.16f, housing_col);
}

/* Procedural German street furniture: Laternen, Leitpfosten (Z.620), and Leitplanken. */
static void emit_prop(ds_vbuf_t *solid, const ds_tile_data_t *tile, const ds_dsmt_prop_t *pr) {
    float gy = dem_y(tile, pr->x, pr->z);
    float box_yaw = -pr->yaw_rad;
    float fx = sinf(pr->yaw_rad);
    float fz = -cosf(pr->yaw_rad);

    if (pr->kind == DS_PROP_STREET_LAMP) {
        ds_vec4_t steel = {0.42f, 0.45f, 0.49f, 1.0f};
        ds_vec4_t head_col = {0.28f, 0.30f, 0.34f, 1.0f};
        ds_vec4_t bulb_col = {0.98f, 0.94f, 0.78f, 1.0f};
        /* Tapered vertical steel mast (6.0m tall) */
        vb_box(solid, (ds_vec3_t){pr->x, gy + 3.0f, pr->z}, 0.0f, 0.065f, 3.0f, 0.065f, steel);
        /* Outreach arm pointing over roadway along (fx, fz) */
        vb_box(solid, (ds_vec3_t){pr->x + fx * 0.75f, gy + 5.95f, pr->z + fz * 0.75f}, box_yaw, 0.05f, 0.05f, 0.78f, steel);
        /* Luminaire housing + warm glass diffuser */
        vb_box(solid, (ds_vec3_t){pr->x + fx * 1.42f, gy + 5.92f, pr->z + fz * 1.42f}, box_yaw, 0.16f, 0.065f, 0.28f, head_col);
        vb_box(solid, (ds_vec3_t){pr->x + fx * 1.42f, gy + 5.84f, pr->z + fz * 1.42f}, box_yaw, 0.13f, 0.02f, 0.23f, bulb_col);
    } else if (pr->kind == DS_PROP_LEITPFOSTEN) {
        /* Authentic German StVO Zeichen 620 delineator post (white body, black band, orange/white reflector). */
        ds_vec4_t white = {0.94f, 0.95f, 0.96f, 1.0f};
        ds_vec4_t black = {0.10f, 0.11f, 0.12f, 1.0f};
        ds_vec4_t refl = {0.98f, 0.56f, 0.06f, 1.0f};
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.52f, pr->z}, box_yaw, 0.055f, 0.52f, 0.032f, white);
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.86f, pr->z}, box_yaw, 0.060f, 0.11f, 0.036f, black);
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.86f, pr->z}, box_yaw, 0.024f, 0.065f, 0.042f, refl);
    } else if (pr->kind == DS_PROP_LEITPLANKE) {
        /* Galvanized highway W-beam guardrail section (4m span) + two vertical steel posts. */
        ds_vec4_t galv = {0.68f, 0.71f, 0.75f, 1.0f};
        ds_vec4_t post = {0.48f, 0.51f, 0.55f, 1.0f};
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.62f, pr->z}, box_yaw, 0.06f, 0.14f, 2.05f, galv);
        vb_box(solid, (ds_vec3_t){pr->x + fx * 1.4f, gy + 0.35f, pr->z + fz * 1.4f}, box_yaw, 0.04f, 0.35f, 0.04f, post);
        vb_box(solid, (ds_vec3_t){pr->x - fx * 1.4f, gy + 0.35f, pr->z - fz * 1.4f}, box_yaw, 0.04f, 0.35f, 0.04f, post);
    }
}

static void emit_crossing(ds_vbuf_t *solid, const ds_tile_data_t *tile, const ds_dsmt_xing_t *x, const ds_country_profile_t *prof) {
    ds_vec4_t white = prof
        ? (ds_vec4_t){prof->crossing_color.x, prof->crossing_color.y, prof->crossing_color.z, 1.0f}
        : (ds_vec4_t){0.95f, 0.95f, 0.95f, 1.0f};
    float fx = sinf(x->yaw_rad);
    float fz = -cosf(x->yaw_rad);
    float rx = cosf(x->yaw_rad);
    float rz = sinf(x->yaw_rad);
    float y_off = 0.175f;
    ds_vec2_t z = {0, 0};

    if (x->kind == DS_XING_STOP_LINE) {
        float hw = x->width_m * 0.46f;
        float hl = 0.24f;
        float x0 = x->x - rx * hw - fx * hl, z0 = x->z - rz * hw - fz * hl;
        float x1 = x->x + rx * hw - fx * hl, z1 = x->z + rz * hw - fz * hl;
        float x2 = x->x + rx * hw + fx * hl, z2 = x->z + rz * hw + fz * hl;
        float x3 = x->x - rx * hw + fx * hl, z3 = x->z - rz * hw + fz * hl;
        vb_quad(solid,
            (ds_vec3_t){x0, dem_y(tile, x0, z0) + y_off, z0},
            (ds_vec3_t){x1, dem_y(tile, x1, z1) + y_off, z1},
            (ds_vec3_t){x2, dem_y(tile, x2, z2) + y_off, z2},
            (ds_vec3_t){x3, dem_y(tile, x3, z3) + y_off, z3},
            z, z, z, z, white);
    } else {
        float hw = x->width_m * 0.45f;
        float hl = 1.60f;
        for (float u = -hw + 0.35f; u <= hw - 0.35f; u += 1.0f) {
            float x0 = x->x + rx * (u - 0.24f) - fx * hl, z0 = x->z + rz * (u - 0.24f) - fz * hl;
            float x1 = x->x + rx * (u + 0.24f) - fx * hl, z1 = x->z + rz * (u + 0.24f) - fz * hl;
            float x2 = x->x + rx * (u + 0.24f) + fx * hl, z2 = x->z + rz * (u + 0.24f) + fz * hl;
            float x3 = x->x + rx * (u - 0.24f) + fx * hl, z3 = x->z + rz * (u - 0.24f) + fz * hl;
            vb_quad(solid,
                (ds_vec3_t){x0, dem_y(tile, x0, z0) + y_off, z0},
                (ds_vec3_t){x1, dem_y(tile, x1, z1) + y_off, z1},
                (ds_vec3_t){x2, dem_y(tile, x2, z2) + y_off, z2},
                (ds_vec3_t){x3, dem_y(tile, x3, z3) + y_off, z3},
                z, z, z, z, white);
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

    ds_vbuf_t terrain = {};
    ds_vbuf_t asphalt = {};
    ds_vbuf_t solid = {};
    ds_vbuf_t bldg_walls = {};
    ds_vbuf_t bldg_roofs = {};
    ds_vbuf_t signs = {};

    /* 0. Terrain elevation mesh (17x17 DEM heightmap). */
    emit_terrain(&terrain, tile);

    ds_vec4_t mark_col = profile
        ? (ds_vec4_t){profile->center_line_color.x, profile->center_line_color.y, profile->center_line_color.z, 1.0f}
        : (ds_vec4_t){0.95f, 0.95f, 0.95f, 1.0f};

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

    /* 1. Roads: DEM-draped PBR asphalt + rounded curbs + sidewalks + lane arrows + StVO markings. */
    for (uint32_t ri = 0; ri < tile->road_count; ++ri) {
        const ds_dsmt_road_t *r = &tile->roads[ri];
        if (r->pt_count < 2U) continue;

        float ry = road_layer_y(r->road_class);
        float hw = r->width_m * 0.5f;
        ds_vec4_t surf_col = road_surface_color(r->road_class, r->surface);
        bool has_curb = (r->flags & DS_ROAD_FLAG_CURBS) != 0U;
        bool sw_l = (r->flags & DS_ROAD_FLAG_SIDEWALK_L) != 0U;
        bool sw_r = (r->flags & DS_ROAD_FLAG_SIDEWALK_R) != 0U;
        bool oneway = (r->flags & DS_ROAD_FLAG_ONEWAY) != 0U;
        bool draw_center = (r->road_class <= DS_ROAD_TERTIARY) && !oneway && (r->width_m >= 5.2f);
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

            /* Subdivide long segments (~14m steps) so asphalt drapes smoothly over curved hills! */
            int road_steps = (int)ceilf(seg_len / 14.0f);
            if (road_steps < 1) road_steps = 1;
            if (road_steps > 32) road_steps = 32;
            float cap = fminf(hw * 0.35f, 1.4f);

            for (int si = 0; si < road_steps; ++si) {
                float t0 = (float)si / (float)road_steps;
                float t1 = (float)(si + 1) / (float)road_steps;
                ds_vec3_t sa = {pa.x + dx * t0, 0.0f, pa.z + dz * t0};
                ds_vec3_t sb = {pa.x + dx * t1, 0.0f, pa.z + dz * t1};
                if (si == 0) { sa.x -= ux * cap; sa.z -= uz * cap; }
                if (si + 1 == road_steps) { sb.x += ux * cap; sb.z += uz * cap; }
                emit_ribbon_draped(
                    &asphalt, tile, sa, sb, rx, rz, -hw, hw, ry,
                    (dist_acc + seg_len * t0) * 0.1f, (dist_acc + seg_len * t1) * 0.1f, surf_col
                );
            }

            /* Curbs & sidewalks clipped against intersecting roads, with rounded corner caps at junctions. */
            if (has_curb || sw_r || sw_l) {
                int chunks = (int)ceilf(seg_len / 2.8f);
                if (chunks < 1) chunks = 1;
                if (chunks > 64) chunks = 64;
                bool prev_r = false, prev_l = false;
                for (int ci = 0; ci < chunks; ++ci) {
                    float t0 = (float)ci / (float)chunks;
                    float t1 = (float)(ci + 1) / (float)chunks;
                    ds_vec3_t ca = {pa.x + dx * t0, 0.0f, pa.z + dz * t0};
                    ds_vec3_t cb = {pa.x + dx * t1, 0.0f, pa.z + dz * t1};

                    bool ok_r = (has_curb || sw_r) && sidewalk_span_clear(tile, road_aabbs, ri, ca, cb, rx, rz, 1.0f, hw);
                    if (ok_r) {
                        emit_curb_and_sidewalk(&solid, tile, ca, cb, rx, rz, hw, 1.0f, ry, has_curb, sw_r);
                        if (!prev_r && ci > 0 && has_curb) {
                            emit_curb_round_cap(&solid, tile, (ds_vec3_t){ca.x + rx * hw, 0, ca.z + rz * hw}, -ux, -uz, rx, rz, 1.0f, ry);
                        }
                    } else if (prev_r && has_curb) {
                        emit_curb_round_cap(&solid, tile, (ds_vec3_t){ca.x + rx * hw, 0, ca.z + rz * hw}, ux, uz, rx, rz, 1.0f, ry);
                    }
                    prev_r = ok_r;

                    bool ok_l = (has_curb || sw_l) && sidewalk_span_clear(tile, road_aabbs, ri, ca, cb, rx, rz, -1.0f, hw);
                    if (ok_l) {
                        emit_curb_and_sidewalk(&solid, tile, ca, cb, rx, rz, -hw, -1.0f, ry, has_curb, sw_l);
                        if (!prev_l && ci > 0 && has_curb) {
                            emit_curb_round_cap(&solid, tile, (ds_vec3_t){ca.x - rx * hw, 0, ca.z - rz * hw}, -ux, -uz, rx, rz, -1.0f, ry);
                        }
                    } else if (prev_l && has_curb) {
                        emit_curb_round_cap(&solid, tile, (ds_vec3_t){ca.x - rx * hw, 0, ca.z - rz * hw}, ux, uz, rx, rz, -1.0f, ry);
                    }
                    prev_l = ok_l;
                }
            }

            /* Crisp German StVO edge lines (Zeichen 295) & dashed center line (Zeichen 340). */
            float my = ry + 0.020f;
            if (draw_edges) {
                for (int si = 0; si < road_steps; ++si) {
                    float t0 = (float)si / (float)road_steps;
                    float t1 = (float)(si + 1) / (float)road_steps;
                    ds_vec3_t sa = {pa.x + dx * t0, 0, pa.z + dz * t0};
                    ds_vec3_t sb = {pa.x + dx * t1, 0, pa.z + dz * t1};
                    emit_ribbon_draped(&solid, tile, sa, sb, rx, rz, hw - 0.22f, hw - 0.10f, my, 0, 1, mark_col);
                    emit_ribbon_draped(&solid, tile, sa, sb, rx, rz, -hw + 0.10f, -hw + 0.22f, my, 0, 1, mark_col);
                }
            }

            if (draw_center) {
                float pos = 0.0f;
                while (pos < seg_len) {
                    float phase = fmodf(dist_acc + pos, 6.0f);
                    if (phase < 3.0f) {
                        float d0 = pos;
                        float d1 = fminf(seg_len, pos + (3.0f - phase));
                        if (d1 - d0 > 0.25f) {
                            ds_vec3_t da = {pa.x + ux * d0, 0, pa.z + uz * d0};
                            ds_vec3_t db = {pa.x + ux * d1, 0, pa.z + uz * d1};
                            emit_ribbon_draped(&solid, tile, da, db, rx, rz, -0.065f, 0.065f, my, 0, 1, mark_col);
                        }
                        pos = d1 + 3.0f;
                    } else {
                        pos += (6.0f - phase);
                    }
                }
            }

            /* Painted lane direction arrows on arterials & multi-lane/one-way roads every ~55m. */
            if (r->road_class <= DS_ROAD_TERTIARY && seg_len >= 14.0f) {
                float mid = seg_len * 0.5f;
                if (fmodf(dist_acc + mid, 55.0f) < seg_len) {
                    float lane_off = oneway ? 0.0f : (hw * 0.5f);
                    float ax = pa.x + ux * mid + rx * lane_off;
                    float az = pa.z + uz * mid + rz * lane_off;
                    emit_lane_arrow(&solid, tile, ax, az, ux, uz, my, mark_col);
                    if (!oneway) {
                        float bx = pa.x + ux * mid - rx * lane_off;
                        float bz = pa.z + uz * mid - rz * lane_off;
                        emit_lane_arrow(&solid, tile, bx, bz, -ux, -uz, my, mark_col);
                    }
                }
            }

            dist_acc += seg_len;
        }
    }

    /* 2. Crossings & stop lines. */
    for (uint32_t i = 0; i < tile->xing_count; ++i) {
        emit_crossing(&solid, tile, &tile->xings[i], profile);
    }

    /* 3. Textured German buildings & pitched Satteldach/Walmdach roofs. */
    for (uint32_t i = 0; i < tile->bldg_count; ++i) {
        const ds_dsmt_bldg_t *b = &tile->bldgs[i];
        emit_building(&bldg_walls, &bldg_roofs, tile, b, &tile->bldg_pts[b->first_pt]);
    }

    /* 4. German traffic signs (3D poles + textured StVO faces). */
    for (uint32_t i = 0; i < tile->sign_count; ++i) {
        emit_sign(&solid, &signs, tile, &tile->signs[i]);
    }

    /* 5. Traffic light poles & housings. */
    for (uint32_t i = 0; i < tile->tlight_count; ++i) {
        emit_tlight_pole(&solid, tile, &tile->tlights[i]);
    }

    /* 6. German street furniture (Laternen, Leitpfosten, Leitplanken). */
    for (uint32_t i = 0; i < tile->prop_count; ++i) {
        emit_prop(&solid, tile, &tile->props[i]);
    }

    /* 7. GPU-instanced vegetation per-species buffers. */
    if (tile->vegt_count > 0U && tile->vegts != nullptr) {
        uint32_t counts[DS_VEGT_KIND_COUNT] = {};
        for (uint32_t i = 0; i < tile->vegt_count; ++i) {
            uint8_t k = (uint8_t)tile->vegts[i].kind;
            if (k < DS_VEGT_KIND_COUNT) counts[k]++;
        }
        ds_vegt_inst_t *lists[DS_VEGT_KIND_COUNT] = {};
        uint32_t curs[DS_VEGT_KIND_COUNT] = {};
        for (int k = 0; k < DS_VEGT_KIND_COUNT; ++k) {
            if (counts[k] > 0U) lists[k] = malloc(counts[k] * sizeof(ds_vegt_inst_t));
        }
        for (uint32_t i = 0; i < tile->vegt_count; ++i) {
            const ds_dsmt_vegt_t *v = &tile->vegts[i];
            uint8_t k = (uint8_t)v->kind;
            if (k >= DS_VEGT_KIND_COUNT || lists[k] == nullptr) continue;
            float gy = dem_y(tile, v->x, v->z) - 0.12f;
            lists[k][curs[k]++] = (ds_vegt_inst_t){
                .x = v->x, .y = gy, .z = v->z,
                .scale = v->scale > 0.2f ? v->scale : 1.0f,
                .yaw = v->yaw_rad,
            };
        }
        for (int k = 0; k < DS_VEGT_KIND_COUNT; ++k) {
            if (curs[k] > 0U && lists[k] != nullptr) {
                glGenBuffers(1, &out->vegt_vbo[k]);
                glBindBuffer(GL_ARRAY_BUFFER, out->vegt_vbo[k]);
                glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(curs[k] * sizeof(ds_vegt_inst_t)), lists[k], GL_STATIC_DRAW);
                out->vegt_count[k] = (GLsizei)curs[k];
            }
            free(lists[k]);
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    upload_mesh(&terrain, &out->terrain);
    upload_mesh(&asphalt, &out->asphalt);
    upload_mesh(&solid, &out->solid);
    upload_mesh(&bldg_walls, &out->bldg_walls);
    upload_mesh(&bldg_roofs, &out->bldg_roofs);
    upload_mesh(&signs, &out->signs);

    free(road_aabbs);
    free(terrain.data);
    free(asphalt.data);
    free(solid.data);
    free(bldg_walls.data);
    free(bldg_roofs.data);
    free(signs.data);
}

void ds_tile_gpu_destroy(ds_tile_gpu_t *gpu) {
    if (gpu == nullptr) return;
    ds_gpu_mesh_t *meshes[6] = {
        &gpu->terrain, &gpu->asphalt, &gpu->solid,
        &gpu->bldg_walls, &gpu->bldg_roofs, &gpu->signs,
    };
    for (int i = 0; i < 6; ++i) {
        if (meshes[i]->vao) glDeleteVertexArrays(1, &meshes[i]->vao);
        if (meshes[i]->vbo) glDeleteBuffers(1, &meshes[i]->vbo);
        *meshes[i] = (ds_gpu_mesh_t){};
    }
    for (int k = 0; k < DS_VEGT_KIND_COUNT; ++k) {
        if (gpu->vegt_vbo[k]) glDeleteBuffers(1, &gpu->vegt_vbo[k]);
        gpu->vegt_vbo[k] = 0;
        gpu->vegt_count[k] = 0;
    }
}

#endif /* __EMSCRIPTEN__ */
