/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — ETS2-level 3D terrain, road/bridge, German architecture, furniture & GPU-instanced vegetation mesh builder */

#include "map/road_mesh.h"

#ifdef __EMSCRIPTEN__

#include "core/math3d.h"
#include "map/road_surface.h"
#include "render/city_style.h"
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

typedef struct {
    float min_x, max_x, min_z, max_z;
    float half_w;
    bool is_bridge;
} ds_road_aabb_t;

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

static void vb_quad_vcol(
    ds_vbuf_t *vb,
    ds_vec3_t p0, ds_vec3_t p1, ds_vec3_t p2, ds_vec3_t p3,
    ds_vec2_t uv0, ds_vec2_t uv1, ds_vec2_t uv2, ds_vec2_t uv3,
    ds_vec4_t c0, ds_vec4_t c1, ds_vec4_t c2, ds_vec4_t c3
) {
    ds_vec3_t e1 = ds_vec3_sub(p1, p0);
    ds_vec3_t e2 = ds_vec3_sub(p2, p0);
    ds_vec3_t n = ds_vec3_norm(ds_vec3_cross(e1, e2));
    ds_vtx_t v0 = {p0.x, p0.y, p0.z, n.x, n.y, n.z, uv0.x, uv0.y, c0.x, c0.y, c0.z, c0.w};
    ds_vtx_t v1 = {p1.x, p1.y, p1.z, n.x, n.y, n.z, uv1.x, uv1.y, c1.x, c1.y, c1.z, c1.w};
    ds_vtx_t v2 = {p2.x, p2.y, p2.z, n.x, n.y, n.z, uv2.x, uv2.y, c2.x, c2.y, c2.z, c2.w};
    ds_vtx_t v3 = {p3.x, p3.y, p3.z, n.x, n.y, n.z, uv3.x, uv3.y, c3.x, c3.y, c3.z, c3.w};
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

/* Emit a solid rectangular beam along segment (a -> b) centered at cross-section offset `lat_off`,
 * spanning vertical band `[y_bot_off .. y_top_off]` relative to `a.y` / `b.y`, with half-width `hw_beam`.
 */
static void vb_beam_span(
    ds_vbuf_t *vb,
    ds_vec3_t a, ds_vec3_t b,
    float rx, float rz,
    float lat_off,
    float hw_beam,
    float y_bot_off,
    float y_top_off,
    ds_vec4_t col
) {
    float ol = lat_off - hw_beam;
    float or_ = lat_off + hw_beam;
    ds_vec3_t a_tl = {a.x + rx * ol, a.y + y_top_off, a.z + rz * ol};
    ds_vec3_t a_tr = {a.x + rx * or_, a.y + y_top_off, a.z + rz * or_};
    ds_vec3_t b_tr = {b.x + rx * or_, b.y + y_top_off, b.z + rz * or_};
    ds_vec3_t b_tl = {b.x + rx * ol, b.y + y_top_off, b.z + rz * ol};

    ds_vec3_t a_bl = {a.x + rx * ol, a.y + y_bot_off, a.z + rz * ol};
    ds_vec3_t a_br = {a.x + rx * or_, a.y + y_bot_off, a.z + rz * or_};
    ds_vec3_t b_br = {b.x + rx * or_, b.y + y_bot_off, b.z + rz * or_};
    ds_vec3_t b_bl = {b.x + rx * ol, b.y + y_bot_off, b.z + rz * ol};

    ds_vec2_t z = {0.0f, 0.0f};
    /* Top (+Y) */
    vb_quad(vb, a_tl, a_tr, b_tr, b_tl, z, z, z, z, col);
    /* Bottom (-Y) */
    vb_quad(vb, a_bl, b_bl, b_br, a_br, z, z, z, z, col);
    /* Right outer (+R) */
    vb_quad(vb, a_tr, a_br, b_br, b_tr, z, z, z, z, col);
    /* Left outer (-R) */
    vb_quad(vb, b_tl, b_bl, a_bl, a_tl, z, z, z, z, col);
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

static inline float elev_or_dem(const ds_tile_data_t *tile, float x, float stored_y, float z) {
    if ((tile->header.flags & (DSMT_FLAG_CONFORMED_DEM | DSMT_FLAG_HVBG_TERRAIN)) != 0U) {
        return stored_y;
    }
    float d = dem_y(tile, x, z);
    return (stored_y > d + 0.35f) ? stored_y : d;
}

/* Build seamless indexed DEM terrain mesh directly into GPU VAO/VBO/EBO with smooth normals
 * and 0..1 DOP20 orthophoto UVs.
 * - Uses indexed uint32_t triangles matching the exact (i00-i01-i11 / i00-i11-i10) quad split
 *   used by ds_tile_sample_elev(), fetch_osm.py, and validate_tiles.py -> 0.000mm height error,
 *   4x lower VRAM than unindexed triangles (2.6 MB for 193x193 4m DGM1), and fast vertex cache!
 */
static void emit_terrain_gpu(
    const ds_tile_data_t *tile,
    const ds_road_aabb_t *road_aabbs,
    ds_gpu_mesh_t *out
) {
    *out = (ds_gpu_mesh_t){};
    float min_x = tile->header.min_x;
    float max_x = tile->header.max_x;
    float min_z = tile->header.min_z;
    float max_z = tile->header.max_z;
    if (max_x - min_x < 10.0f || max_z - min_z < 10.0f) {
        min_x = -390.0f; max_x = 390.0f;
        min_z = -390.0f; max_z = 390.0f;
    }

    bool has_dem = (tile->dem_w >= 2U && tile->dem_h >= 2U && tile->dem_heights != nullptr);
    bool native_grid = has_dem && ((tile->header.flags & (DSMT_FLAG_CONFORMED_DEM | DSMT_FLAG_HVBG_TERRAIN)) != 0U);
    const uint32_t gw = native_grid ? (uint32_t)tile->dem_w : (has_dem ? 25U : 9U);
    const uint32_t gh = native_grid ? (uint32_t)tile->dem_h : (has_dem ? 25U : 9U);
    float span_x = max_x - min_x;
    float span_z = max_z - min_z;
    float dx = span_x / (float)(gw - 1U);
    float dz = span_z / (float)(gh - 1U);
    float inv_dx = 1.0f / dx;
    float inv_dz = 1.0f / dz;

    size_t vcnt = (size_t)gw * (size_t)gh;
    size_t icnt = (size_t)(gw - 1U) * (size_t)(gh - 1U) * 6U;
    float *ys = malloc(vcnt * sizeof(float));
    float *deps = calloc(vcnt, sizeof(float));
    ds_vec3_t *ns = malloc(vcnt * sizeof(ds_vec3_t));
    ds_vtx_t *verts = malloc(vcnt * sizeof(ds_vtx_t));
    uint32_t *indices = malloc(icnt * sizeof(uint32_t));
    if (ys == nullptr || deps == nullptr || ns == nullptr || verts == nullptr || indices == nullptr) {
        free(ys); free(deps); free(ns); free(verts); free(indices);
        return;
    }

    if (native_grid) {
        /* Exact 1:1 native DEMH vertices -> matches Map Builder validator & tile borders bit-for-bit. */
        for (size_t i = 0; i < vcnt; ++i) {
            ys[i] = tile->dem_heights[i];
        }
        for (uint32_t iz = 0; iz < gh; ++iz) {
            uint32_t iz0 = (iz > 0U) ? (iz - 1U) : 0U;
            uint32_t iz1 = (iz + 1U < gh) ? (iz + 1U) : (gh - 1U);
            float span_nz = (float)(iz1 - iz0) * dz;
            for (uint32_t ix = 0; ix < gw; ++ix) {
                uint32_t ix0 = (ix > 0U) ? (ix - 1U) : 0U;
                uint32_t ix1 = (ix + 1U < gw) ? (ix + 1U) : (gw - 1U);
                float span_nx = (float)(ix1 - ix0) * dx;
                float hx = (ys[(size_t)iz * gw + ix1] - ys[(size_t)iz * gw + ix0]) / fmaxf(span_nx, 1e-3f);
                float hz = (ys[(size_t)iz1 * gw + ix] - ys[(size_t)iz0 * gw + ix]) / fmaxf(span_nz, 1e-3f);
                ns[(size_t)iz * gw + ix] = ds_vec3_norm((ds_vec3_t){-hx, 1.0f, -hz});
            }
        }
    } else {
        for (uint32_t iz = 0; iz < gh; ++iz) {
            float z = min_z + (float)iz * dz;
            for (uint32_t ix = 0; ix < gw; ++ix) {
                float x = min_x + (float)ix * dx;
                float hx = 0.0f, hz = 0.0f;
                size_t idx = (size_t)iz * gw + ix;
                ys[idx] = ds_tile_sample_elev(tile, x, z, &hx, &hz);
                ns[idx] = ds_vec3_norm((ds_vec3_t){-hx, 1.0f, -hz});
            }
        }

        /* Legacy fallback: rasterize ground road corridors directly into deps[] in O(road segments). */
        const float max_dep = 0.34f;
        if (road_aabbs != nullptr) {
            for (uint32_t ri = 0; ri < tile->road_count; ++ri) {
                if (road_aabbs[ri].is_bridge) continue;
                const ds_dsmt_road_t *r = &tile->roads[ri];
                if (r->pt_count < 2U) continue;
                float hw = road_aabbs[ri].half_w;
                float inner = hw + 3.0f;
                float outer = hw + 11.5f;
                float outer_sq = outer * outer;
                bool is_ramp = (r->flags & DS_ROAD_FLAG_RAMP) != 0U;

                for (uint32_t k = 0; k + 1U < r->pt_count; ++k) {
                    ds_dsmt_pt3_t pa = tile->road_pts[r->first_pt + k];
                    ds_dsmt_pt3_t pb = tile->road_pts[r->first_pt + k + 1U];
                    if (is_ramp) {
                        float mx = 0.5f * (pa.x + pb.x);
                        float mz = 0.5f * (pa.z + pb.z);
                        if (0.5f * (pa.y + pb.y) > dem_y(tile, mx, mz) + 0.65f) continue;
                    }
                    float sdx = pb.x - pa.x;
                    float sdz = pb.z - pa.z;
                    float l2 = sdx * sdx + sdz * sdz;
                    if (l2 < 1e-4f) continue;

                    float s_min_x = fminf(pa.x, pb.x) - outer;
                    float s_max_x = fmaxf(pa.x, pb.x) + outer;
                    float s_min_z = fminf(pa.z, pb.z) - outer;
                    float s_max_z = fmaxf(pa.z, pb.z) + outer;
                    if (s_max_x < min_x || s_min_x > max_x || s_max_z < min_z || s_min_z > max_z) continue;

                    int ix0 = (int)floorf((s_min_x - min_x) * inv_dx);
                    int ix1 = (int)ceilf((s_max_x - min_x) * inv_dx);
                    int iz0 = (int)floorf((s_min_z - min_z) * inv_dz);
                    int iz1 = (int)ceilf((s_max_z - min_z) * inv_dz);
                    if (ix0 < 0) ix0 = 0;
                    if (ix1 >= (int)gw) ix1 = (int)gw - 1;
                    if (iz0 < 0) iz0 = 0;
                    if (iz1 >= (int)gh) iz1 = (int)gh - 1;

                    for (int iz = iz0; iz <= iz1; ++iz) {
                        float vz = min_z + (float)iz * dz;
                        bool bz = (iz == 0 || iz == (int)gh - 1);
                        for (int ix = ix0; ix <= ix1; ++ix) {
                            float vx = min_x + (float)ix * dx;
                            float t = ds_clampf(((vx - pa.x) * sdx + (vz - pa.z) * sdz) / l2, 0.0f, 1.0f);
                            float cx = pa.x + sdx * t;
                            float cz = pa.z + sdz * t;
                            float d2 = (vx - cx) * (vx - cx) + (vz - cz) * (vz - cz);
                            if (d2 >= outer_sq) continue;

                            bool is_border = bz || (ix == 0 || ix == (int)gw - 1);
                            float d = sqrtf(d2);
                            float eff_inner = is_border ? (hw + 1.0f) : inner;
                            float eff_outer = is_border ? (hw + 2.4f) : outer;
                            if (d >= eff_outer) continue;

                            float dep = max_dep;
                            if (d > eff_inner) {
                                float frac = (d - eff_inner) / fmaxf(eff_outer - eff_inner, 0.1f);
                                dep = max_dep * 0.5f * (1.0f + cosf(frac * DS_PI_F));
                            }
                            size_t idx = (size_t)iz * gw + (size_t)ix;
                            if (dep > deps[idx]) deps[idx] = dep;
                        }
                    }
                }
            }
        }

        for (size_t i = 0; i < vcnt; ++i) {
            ys[i] -= deps[i];
        }
    }

    for (uint32_t iz = 0; iz < gh; ++iz) {
        float v = (float)iz / (float)(gh - 1U);
        float z = min_z + (float)iz * dz;
        for (uint32_t ix = 0; ix < gw; ++ix) {
            float u = (float)ix / (float)(gw - 1U);
            float x = min_x + (float)ix * dx;
            size_t i = (size_t)iz * gw + ix;
            verts[i] = (ds_vtx_t){
                x, ys[i], z,
                ns[i].x, ns[i].y, ns[i].z,
                u, v,
                1.0f, 1.0f, 1.0f, 1.0f,
            };
        }
    }

    size_t wpos = 0;
    for (uint32_t iz = 0; iz + 1U < gh; ++iz) {
        for (uint32_t ix = 0; ix + 1U < gw; ++ix) {
            uint32_t i00 = iz * gw + ix;
            uint32_t i10 = i00 + 1U;
            uint32_t i01 = i00 + gw;
            uint32_t i11 = i01 + 1U;
            /* Exact same quad split as ds_tile_sample_elev() and validate_tiles.py */
            indices[wpos++] = i00;
            indices[wpos++] = i01;
            indices[wpos++] = i11;
            indices[wpos++] = i00;
            indices[wpos++] = i11;
            indices[wpos++] = i10;
        }
    }

    glGenVertexArrays(1, &out->vao);
    glGenBuffers(1, &out->vbo);
    glGenBuffers(1, &out->ebo);
    glBindVertexArray(out->vao);
    glBindBuffer(GL_ARRAY_BUFFER, out->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vcnt * sizeof(ds_vtx_t)), verts, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, out->ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(icnt * sizeof(uint32_t)), indices, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_vtx_t), (void *)offsetof(ds_vtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_vtx_t), (void *)offsetof(ds_vtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_vtx_t), (void *)offsetof(ds_vtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_vtx_t), (void *)offsetof(ds_vtx_t, r));
    glBindVertexArray(0);
    out->vert_count = (GLsizei)vcnt;
    out->idx_count = (GLsizei)icnt;

    free(ys);
    free(deps);
    free(ns);
    free(verts);
    free(indices);
}

static ds_vec4_t road_surface_color(ds_road_class_t rc, ds_surface_t surf) {
    const ds_city_style_t *st = ds_city_style_active();
    /* Encode paving/cobblestone via subtle alpha tag (0.95 -> procedural Pflastersteine in shaders.c) */
    if (surf == DS_SURF_COBBLESTONE || surf == DS_SURF_PAVING ||
        rc == DS_ROAD_LIVING_STREET || rc == DS_ROAD_PEDESTRIAN) {
        return (ds_vec4_t){st->paving_stones.x, st->paving_stones.y, st->paving_stones.z, 0.95f};
    }
    if (surf == DS_SURF_GRAVEL) {
        return (ds_vec4_t){st->gravel.x, st->gravel.y, st->gravel.z, 1.0f};
    }
    if (rc <= DS_ROAD_SECONDARY) {
        return (ds_vec4_t){st->arterial_asphalt.x, st->arterial_asphalt.y, st->arterial_asphalt.z, 1.0f};
    }
    if (rc == DS_ROAD_SERVICE) {
        return (ds_vec4_t){st->service_asphalt.x, st->service_asphalt.y, st->service_asphalt.z, 1.0f};
    }
    return (ds_vec4_t){st->residential_asphalt.x, st->residential_asphalt.y, st->residential_asphalt.z, 1.0f};
}

/* Smooth circular asphalt bend/intersection disc eliminating angular miter notches on curved roads. */
static void emit_road_bend_cap(
    ds_vbuf_t *vb,
    const ds_tile_data_t *tile,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pt,
    float radius,
    ds_vec4_t col
) {
    if (radius < 0.8f) return;
    float cy = ds_road_surface_eval(tile, road, pt, pt, 0.0f, pt.x, pt.z) - 0.0015f;
    ds_vec3_t ctr = {pt.x, cy, pt.z};
    ds_vec2_t uvc = {0.5f, 0.5f};
    const int segs = 10;
    for (int i = 0; i < segs; ++i) {
        float a0 = (2.0f * DS_PI_F * (float)i) / (float)segs;
        float a1 = (2.0f * DS_PI_F * (float)(i + 1)) / (float)segs;
        float x0 = pt.x + cosf(a0) * radius;
        float z0 = pt.z + sinf(a0) * radius;
        float x1 = pt.x + cosf(a1) * radius;
        float z1 = pt.z + sinf(a1) * radius;
        ds_vec3_t p0 = {x0, cy, z0};
        ds_vec3_t p1 = {x1, cy, z1};
        ds_vec2_t uv0 = {0.5f + 0.5f * cosf(a0), 0.5f + 0.5f * sinf(a0)};
        ds_vec2_t uv1 = {0.5f + 0.5f * cosf(a1), 0.5f + 0.5f * sinf(a1)};
        vb_tri(vb, ctr, p1, p0, uvc, uv1, uv0, col);
    }
}

/* Unified road/bridge ribbon emitter using the EXACT same ds_road_surface_eval() formula as physics. */
static void emit_road_ribbon(
    ds_vbuf_t *vb,
    const ds_tile_data_t *tile,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pa,
    ds_dsmt_pt3_t pb,
    float t0, float t1,
    ds_vec3_t a, ds_vec3_t b,
    float rx, float rz,
    float off_l, float off_r,
    float extra_y,
    float v0, float v1,
    ds_vec4_t col
) {
    float x0 = a.x + rx * off_l, z0 = a.z + rz * off_l;
    float x1 = a.x + rx * off_r, z1 = a.z + rz * off_r;
    float x2 = b.x + rx * off_r, z2 = b.z + rz * off_r;
    float x3 = b.x + rx * off_l, z3 = b.z + rz * off_l;

    ds_vec3_t p0 = {x0, ds_road_surface_eval(tile, road, pa, pb, t0, x0, z0) + extra_y, z0};
    ds_vec3_t p1 = {x1, ds_road_surface_eval(tile, road, pa, pb, t0, x1, z1) + extra_y, z1};
    ds_vec3_t p2 = {x2, ds_road_surface_eval(tile, road, pa, pb, t1, x2, z2) + extra_y, z2};
    ds_vec3_t p3 = {x3, ds_road_surface_eval(tile, road, pa, pb, t1, x3, z3) + extra_y, z3};
    vb_quad(vb, p0, p1, p2, p3, (ds_vec2_t){0.0f, v0}, (ds_vec2_t){1.0f, v0}, (ds_vec2_t){1.0f, v1}, (ds_vec2_t){0.0f, v1}, col);
}

/* Sloped verge apron along rural/non-curbed ground road edges so depressed terrain never shows a gap. */
static void emit_road_verge_skirt(
    ds_vbuf_t *vb,
    const ds_tile_data_t *tile,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pa, ds_dsmt_pt3_t pb,
    float t0, float t1,
    ds_vec3_t a, ds_vec3_t b,
    float rx, float rz,
    float hw,
    float side_sign,
    float extra_out,
    ds_vec4_t col
) {
    float e_in = side_sign * hw;
    float e_out = side_sign * (hw + extra_out);

    float ax_i = a.x + rx * e_in, az_i = a.z + rz * e_in;
    float bx_i = b.x + rx * e_in, bz_i = b.z + rz * e_in;
    float ax_o = a.x + rx * e_out, az_o = a.z + rz * e_out;
    float bx_o = b.x + rx * e_out, bz_o = b.z + rz * e_out;

    float ya_i = ds_road_surface_eval(tile, road, pa, pb, t0, ax_i, az_i) - 0.005f;
    float yb_i = ds_road_surface_eval(tile, road, pa, pb, t1, bx_i, bz_i) - 0.005f;
    float ya_o = dem_y(tile, ax_o, az_o) - 0.36f;
    float yb_o = dem_y(tile, bx_o, bz_o) - 0.36f;
    if (ya_o > ya_i - 0.08f) ya_o = ya_i - 0.08f;
    if (yb_o > yb_i - 0.08f) yb_o = yb_i - 0.08f;

    ds_vec3_t p_ai = {ax_i, ya_i, az_i};
    ds_vec3_t p_bi = {bx_i, yb_i, bz_i};
    ds_vec3_t p_bo = {bx_o, yb_o, bz_o};
    ds_vec3_t p_ao = {ax_o, ya_o, az_o};
    ds_vec2_t z = {0.0f, 0.0f};
    if (side_sign > 0.0f) {
        vb_quad(vb, p_ai, p_ao, p_bo, p_bi, z, z, z, z, col);
    } else {
        vb_quad(vb, p_ao, p_ai, p_bi, p_bo, z, z, z, z, col);
    }
}

static bool point_hits_other_road(
    const ds_tile_data_t *tile,
    const ds_road_aabb_t *aabbs,
    uint32_t self_ri,
    float px,
    float pz,
    float ref_y,
    bool same_level_only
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
            if (d2 < thresh_sq) {
                float oy = ds_road_surface_eval(tile, o, qa, qb, t, px, pz);
                if (same_level_only) {
                    if (fabsf(oy - ref_y) < 1.85f) return true;
                } else {
                    /* Used for bridge pier clearance: avoid lower roads passing beneath the deck. */
                    if (oy < ref_y - 1.20f) return true;
                }
            }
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
    float hw,
    float ref_y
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
            if (point_hits_other_road(tile, aabbs, self_ri, sx, sz, ref_y, true)) return false;
        }
    }
    return true;
}

static void emit_curb_and_sidewalk(
    ds_vbuf_t *vb,
    ds_vbuf_t *asphalt_vb,
    const ds_tile_data_t *tile,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pa, ds_dsmt_pt3_t pb,
    float t0, float t1,
    ds_vec3_t a, ds_vec3_t b,
    float rx, float rz,
    float edge_off,
    float side_sign,
    bool has_curb,
    bool has_sidewalk,
    bool has_cycleway,
    float dist_v0,
    float dist_v1
) {
    const ds_city_style_t *st = ds_city_style_active();
    float gutter_w = st->gutter_width_m;
    float curb_extra = st->kerb_height_m;
    float curb_w = st->kerb_width_m;
    float cycle_w = has_cycleway ? st->cycleway_width_m : 0.0f;
    float walk_w = st->sidewalk_width_m;

    /* Alpha encodes material tag for u_asphalt_mode == 8:
     * 0.86 = cobbled Bordrinne gutter, 0.96 = granite kerb, 1.00 = concrete Gehwegplatten
     */
    ds_vec4_t gutter_col = {st->gutter_cobble.x, st->gutter_cobble.y, st->gutter_cobble.z, 0.86f};
    ds_vec4_t curb_col = {st->kerb_granite_top.x, st->kerb_granite_top.y, st->kerb_granite_top.z, 0.96f};
    ds_vec4_t curb_face = {st->kerb_granite_face.x, st->kerb_granite_face.y, st->kerb_granite_face.z, 0.96f};
    ds_vec4_t walk_col = {st->sidewalk_slab.x, st->sidewalk_slab.y, st->sidewalk_slab.z, 1.00f};
    /* Alpha 0.84 in u_asphalt_mode == 1 -> muted terracotta-red German Radweg cycleway */
    ds_vec4_t cycle_col = {st->cycleway_red.x, st->cycleway_red.y, st->cycleway_red.z, 0.84f};

    if (has_curb) {
        /* 1. Flush cobbled granite drainage gutter (Bordrinne) tucked right inside the kerb */
        float g_in = edge_off - side_sign * gutter_w;
        float g_out = edge_off;
        if (side_sign > 0.0f) {
            emit_road_ribbon(vb, tile, road, pa, pb, t0, t1, a, b, rx, rz, g_in, g_out, 0.008f, dist_v0, dist_v1, gutter_col);
        } else {
            emit_road_ribbon(vb, tile, road, pa, pb, t0, t1, a, b, rx, rz, g_out, g_in, 0.008f, dist_v0, dist_v1, gutter_col);
        }

        /* 2. Raised crystalline granite kerbstone (Bordstein) */
        float c0 = edge_off;
        float c1 = edge_off + side_sign * curb_w;
        float ax = a.x + rx * c0, az = a.z + rz * c0;
        float bx = b.x + rx * c0, bz = b.z + rz * c0;
        float ya = ds_road_surface_eval(tile, road, pa, pb, t0, ax, az);
        float yb = ds_road_surface_eval(tile, road, pa, pb, t1, bx, bz);
        ds_vec3_t f0 = {ax, ya, az};
        ds_vec3_t f1 = {bx, yb, bz};
        ds_vec3_t f2 = {bx, yb + curb_extra, bz};
        ds_vec3_t f3 = {ax, ya + curb_extra, az};
        ds_vec2_t k0 = {0.0f, dist_v0}, k1 = {0.0f, dist_v1}, k2 = {1.0f, dist_v1}, k3 = {1.0f, dist_v0};
        if (side_sign > 0.0f) {
            vb_quad(vb, f1, f0, f3, f2, k1, k0, k3, k2, curb_face);
            emit_road_ribbon(vb, tile, road, pa, pb, t0, t1, a, b, rx, rz, c0, c1, curb_extra, dist_v0, dist_v1, curb_col);
        } else {
            vb_quad(vb, f0, f1, f2, f3, k0, k1, k2, k3, curb_face);
            emit_road_ribbon(vb, tile, road, pa, pb, t0, t1, a, b, rx, rz, c1, c0, curb_extra, dist_v0, dist_v1, curb_col);
        }
    }

    float cur_off = edge_off + side_sign * (has_curb ? curb_w : 0.0f);
    float sy = has_curb ? (curb_extra - 0.004f) : 0.02f;

    /* 3. Optional dedicated German red side-space cycleway (Radweg) with narrow granite divider */
    if (has_cycleway && asphalt_vb != nullptr) {
        float cy0 = cur_off;
        float cy1 = cur_off + side_sign * cycle_w;
        if (side_sign > 0.0f) {
            emit_road_ribbon(asphalt_vb, tile, road, pa, pb, t0, t1, a, b, rx, rz, cy0, cy1, sy + 0.002f, dist_v0, dist_v1, cycle_col);
        } else {
            emit_road_ribbon(asphalt_vb, tile, road, pa, pb, t0, t1, a, b, rx, rz, cy1, cy0, sy + 0.002f, dist_v0, dist_v1, cycle_col);
        }
        /* Narrow 0.12m light-granite safety divider strip between Radweg and Gehweg */
        float d0 = cy1;
        float d1 = cy1 + side_sign * 0.12f;
        if (side_sign > 0.0f) {
            emit_road_ribbon(vb, tile, road, pa, pb, t0, t1, a, b, rx, rz, d0, d1, sy + 0.004f, dist_v0, dist_v1, curb_col);
        } else {
            emit_road_ribbon(vb, tile, road, pa, pb, t0, t1, a, b, rx, rz, d1, d0, sy + 0.004f, dist_v0, dist_v1, curb_col);
        }
        cur_off = d1;
    }

    if (has_sidewalk) {
        float s0 = cur_off;
        float s1 = s0 + side_sign * walk_w;
        if (side_sign > 0.0f) {
            emit_road_ribbon(vb, tile, road, pa, pb, t0, t1, a, b, rx, rz, s0, s1, sy, dist_v0, dist_v1, walk_col);
        } else {
            emit_road_ribbon(vb, tile, road, pa, pb, t0, t1, a, b, rx, rz, s1, s0, sy, dist_v0, dist_v1, walk_col);
        }
        /* Subtle outer sidewalk skirt down into terrain so depressed roadbeds never show a crack. */
        float ax_o = a.x + rx * s1, az_o = a.z + rz * s1;
        float bx_o = b.x + rx * s1, bz_o = b.z + rz * s1;
        float ya_top = ds_road_surface_eval(tile, road, pa, pb, t0, ax_o, az_o) + sy;
        float yb_top = ds_road_surface_eval(tile, road, pa, pb, t1, bx_o, bz_o) + sy;
        float ya_bot = dem_y(tile, ax_o, az_o) - 0.35f;
        float yb_bot = dem_y(tile, bx_o, bz_o) - 0.35f;
        ds_vec3_t t_a = {ax_o, ya_top, az_o};
        ds_vec3_t t_b = {bx_o, yb_top, bz_o};
        ds_vec3_t b_a = {ax_o, ya_bot, az_o};
        ds_vec3_t b_b = {bx_o, yb_bot, bz_o};
        ds_vec2_t z = {0.0f, dist_v0};
        if (side_sign > 0.0f) vb_quad(vb, t_a, b_a, b_b, t_b, z, z, z, z, curb_face);
        else vb_quad(vb, t_b, b_b, b_a, t_a, z, z, z, z, curb_face);
    }
}

/* Smooth rounded granite curb quarter-cap at junction corners (r = 0.65m, 6 segments). */
static void emit_curb_round_cap(
    ds_vbuf_t *vb,
    const ds_tile_data_t *tile,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pa, ds_dsmt_pt3_t pb,
    float t,
    ds_vec3_t edge_pt,
    float ux, float uz,
    float rx, float rz,
    float side_sign
) {
    const ds_city_style_t *st = ds_city_style_active();
    float r_out = 0.65f;
    float base_y = ds_road_surface_eval(tile, road, pa, pb, t, edge_pt.x, edge_pt.z) + st->kerb_height_m;
    ds_vec4_t curb_col = {st->kerb_granite_top.x, st->kerb_granite_top.y, st->kerb_granite_top.z, 0.96f};
    ds_vec2_t z = {0.5f, 0.5f};

    float ox = rx * side_sign;
    float oz = rz * side_sign;
    ds_vec3_t center = {edge_pt.x + ox * r_out, base_y, edge_pt.z + oz * r_out};

    const int segs = 6;
    for (int i = 0; i < segs; ++i) {
        float a0 = (float)i / (float)segs * (DS_PI_F * 0.5f);
        float a1 = (float)(i + 1) / (float)segs * (DS_PI_F * 0.5f);
        float dx0 = -ox * cosf(a0) + ux * sinf(a0);
        float dz0 = -oz * cosf(a0) + uz * sinf(a0);
        float dx1 = -ox * cosf(a1) + ux * sinf(a1);
        float dz1 = -oz * cosf(a1) + uz * sinf(a1);
        ds_vec3_t p0 = {center.x + dx0 * r_out, center.y, center.z + dz0 * r_out};
        ds_vec3_t p1 = {center.x + dx1 * r_out, center.y, center.z + dz1 * r_out};
        if (side_sign > 0.0f) vb_tri(vb, center, p1, p0, z, z, z, curb_col);
        else vb_tri(vb, center, p0, p1, z, z, z, curb_col);
    }
}

/* 3D Concrete Bridge Structure: thick structural slab, soffit underside, coping ledges,
 * concrete parapets, dual steel railings with posts, and smart underpass-aware piers.
 */
static void emit_bridge_structure(
    ds_vbuf_t *solid,
    const ds_tile_data_t *tile,
    const ds_road_aabb_t *aabbs,
    uint32_t self_ri,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pa, ds_dsmt_pt3_t pb,
    float t0, float t1,
    ds_vec3_t sa, ds_vec3_t sb,
    float rx, float rz,
    float hw,
    float dist_a, float dist_b
) {
    float ya = ds_road_surface_eval(tile, road, pa, pb, t0, sa.x, sa.z);
    float yb = ds_road_surface_eval(tile, road, pa, pb, t1, sb.x, sb.z);
    ds_vec3_t a3 = {sa.x, ya, sa.z};
    ds_vec3_t b3 = {sb.x, yb, sb.z};

    const float slab_h = 0.72f;
    const float coping_w = 0.52f;
    const float bw = hw + coping_w;
    const float coping_h = 0.14f;

    ds_vec4_t concrete = {0.73f, 0.74f, 0.73f, 1.0f};
    ds_vec4_t fascia = {0.62f, 0.63f, 0.62f, 1.0f};
    ds_vec4_t soffit = {0.48f, 0.50f, 0.52f, 1.0f};
    ds_vec4_t parapet = {0.79f, 0.80f, 0.78f, 1.0f};
    ds_vec4_t steel = {0.52f, 0.56f, 0.61f, 1.0f};
    ds_vec2_t z = {0.0f, 0.0f};

    /* 1. Left & right raised concrete coping curbs along the bridge deck. */
    vb_beam_span(solid, a3, b3, rx, rz, -(hw + coping_w * 0.5f), coping_w * 0.5f, -0.02f, coping_h, concrete);
    vb_beam_span(solid, a3, b3, rx, rz, +(hw + coping_w * 0.5f), coping_w * 0.5f, -0.02f, coping_h, concrete);

    /* 2. Concrete side fascia girders & bottom soffit underside (visible from underpasses!). */
    ds_vec3_t a_tl = {sa.x - rx * bw, ya + coping_h, sa.z - rz * bw};
    ds_vec3_t a_tr = {sa.x + rx * bw, ya + coping_h, sa.z + rz * bw};
    ds_vec3_t b_tr = {sb.x + rx * bw, yb + coping_h, sb.z + rz * bw};
    ds_vec3_t b_tl = {sb.x - rx * bw, yb + coping_h, sb.z - rz * bw};

    ds_vec3_t a_bl = {sa.x - rx * bw, ya - slab_h, sa.z - rz * bw};
    ds_vec3_t a_br = {sa.x + rx * bw, ya - slab_h, sa.z + rz * bw};
    ds_vec3_t b_br = {sb.x + rx * bw, yb - slab_h, sb.z + rz * bw};
    ds_vec3_t b_bl = {sb.x - rx * bw, yb - slab_h, sb.z - rz * bw};

    /* Right & left fascia walls + bottom soffit */
    vb_quad(solid, a_tr, a_br, b_br, b_tr, z, z, z, z, fascia);
    vb_quad(solid, b_tl, b_bl, a_bl, a_tl, z, z, z, z, fascia);
    vb_quad(solid, a_bl, b_bl, b_br, a_br, z, z, z, z, soffit);

    /* 3. Bridge safety parapets & dual galvanized steel railings on both sides. */
    for (int side = -1; side <= 1; side += 2) {
        float sgn = (float)side;
        float rail_off = sgn * (bw - 0.12f);
        /* Low concrete Jersey/curb parapet wall */
        vb_beam_span(solid, a3, b3, rx, rz, rail_off, 0.09f, coping_h, coping_h + 0.34f, parapet);
        /* Lower & upper galvanized steel guard rails */
        vb_beam_span(solid, a3, b3, rx, rz, rail_off, 0.045f, coping_h + 0.64f, coping_h + 0.72f, steel);
        vb_beam_span(solid, a3, b3, rx, rz, rail_off, 0.055f, coping_h + 0.96f, coping_h + 1.05f, steel);

        /* Vertical steel stanchion posts every ~6.0m along the bridge railing. */
        float seg_l = hypotf(sb.x - sa.x, sb.z - sa.z);
        int posts = (int)floorf(dist_b / 6.0f) - (int)floorf(dist_a / 6.0f);
        if (posts > 0 && seg_l > 0.2f) {
            float first_d = ceilf(dist_a / 6.0f) * 6.0f;
            for (float pd = first_d; pd < dist_b; pd += 6.0f) {
                float u = ds_clampf((pd - dist_a) / fmaxf(dist_b - dist_a, 0.01f), 0.0f, 1.0f);
                float px = ds_lerpf(sa.x, sb.x, u) + rx * rail_off;
                float pz = ds_lerpf(sa.z, sb.z, u) + rz * rail_off;
                float py = ds_lerpf(ya, yb, u) + coping_h;
                vb_box(solid, (ds_vec3_t){px, py + 0.52f, pz}, 0.0f, 0.055f, 0.52f, 0.055f, steel);
            }
        }
    }

    /* 4. Concrete bridge piers & cross-head cap beam every ~22m (automatically avoiding underpass roads!). */
    const float pier_step = 22.0f;
    if (floorf(dist_b / pier_step) > floorf(dist_a / pier_step)) {
        float pd = ceilf(dist_a / pier_step) * pier_step;
        float u = ds_clampf((pd - dist_a) / fmaxf(dist_b - dist_a, 0.01f), 0.0f, 1.0f);
        float cx = ds_lerpf(sa.x, sb.x, u);
        float cz = ds_lerpf(sa.z, sb.z, u);
        float cy = ds_lerpf(ya, yb, u);
        float dem_c = dem_y(tile, cx, cz);
        float clear = cy - dem_c;
        if (clear >= 2.2f) {
            float cap_top = cy - slab_h;
            float cap_bot = cap_top - 0.65f;
            float col_off = fmaxf(hw * 0.62f, 1.4f);

            float lx = cx - rx * col_off, lz = cz - rz * col_off;
            float rx_p = cx + rx * col_off, rz_p = cz + rz * col_off;
            bool hit_l = point_hits_other_road(tile, aabbs, self_ri, lx, lz, cy, false);
            bool hit_r = point_hits_other_road(tile, aabbs, self_ri, rx_p, rz_p, cy, false);

            /* If interior column hits a lower underpass road, widen pier outside carriageway or skip. */
            if (hit_l || hit_r) {
                col_off = hw + 2.2f;
                lx = cx - rx * col_off; lz = cz - rz * col_off;
                rx_p = cx + rx * col_off; rz_p = cz + rz * col_off;
                hit_l = point_hits_other_road(tile, aabbs, self_ri, lx, lz, cy, false);
                hit_r = point_hits_other_road(tile, aabbs, self_ri, rx_p, rz_p, cy, false);
            }

            if (!hit_l && !hit_r) {
                float dem_l = dem_y(tile, lx, lz) - 2.0f;
                float dem_r = dem_y(tile, rx_p, rz_p) - 2.0f;
                float hl = fmaxf(0.5f, (cap_top - dem_l) * 0.5f);
                float hr = fmaxf(0.5f, (cap_top - dem_r) * 0.5f);
                vb_box(solid, (ds_vec3_t){lx, dem_l + hl, lz}, 0.0f, 0.52f, hl, 0.52f, fascia);
                vb_box(solid, (ds_vec3_t){rx_p, dem_r + hr, rz_p}, 0.0f, 0.52f, hr, 0.52f, fascia);

                /* Concrete pier cross-head cap beam tying both columns directly beneath the soffit. */
                float ux_s = sb.x - sa.x, uz_s = sb.z - sa.z;
                float sl = hypotf(ux_s, uz_s);
                if (sl > 0.05f) {
                    float yaw_beam = -atan2f(ux_s, -uz_s);
                    vb_box(
                        solid,
                        (ds_vec3_t){cx, 0.5f * (cap_top + cap_bot), cz},
                        yaw_beam,
                        col_off + 0.55f,
                        0.34f,
                        0.55f,
                        concrete
                    );
                }
            }
        }
    }
}

/* Solid sloped embankment / abutment wing walls supporting bridge approach ramps. */
static void emit_ramp_embankment(
    ds_vbuf_t *solid,
    const ds_tile_data_t *tile,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pa, ds_dsmt_pt3_t pb,
    float t0, float t1,
    ds_vec3_t sa, ds_vec3_t sb,
    float rx, float rz,
    float hw
) {
    ds_vec4_t wall_col = {0.60f, 0.61f, 0.58f, 1.0f};
    ds_vec4_t rail_col = {0.56f, 0.59f, 0.63f, 1.0f};
    ds_vec2_t z = {0.0f, 0.0f};

    float ya = ds_road_surface_eval(tile, road, pa, pb, t0, sa.x, sa.z);
    float yb = ds_road_surface_eval(tile, road, pa, pb, t1, sb.x, sb.z);
    float ca = fmaxf(0.0f, ya - dem_y(tile, sa.x, sa.z));
    float cb = fmaxf(0.0f, yb - dem_y(tile, sb.x, sb.z));
    ds_vec3_t a3 = {sa.x, ya, sa.z};
    ds_vec3_t b3 = {sb.x, yb, sb.z};

    for (int side = -1; side <= 1; side += 2) {
        float sgn = (float)side;
        float top_off = sgn * (hw + 0.25f);
        float foot_a = sgn * (hw + 0.35f + ca * 0.95f);
        float foot_b = sgn * (hw + 0.35f + cb * 0.95f);

        float ax_t = sa.x + rx * top_off, az_t = sa.z + rz * top_off;
        float bx_t = sb.x + rx * top_off, bz_t = sb.z + rz * top_off;
        float ax_f = sa.x + rx * foot_a, az_f = sa.z + rz * foot_a;
        float bx_f = sb.x + rx * foot_b, bz_f = sb.z + rz * foot_b;

        float ya_f = dem_y(tile, ax_f, az_f) - 0.55f;
        float yb_f = dem_y(tile, bx_f, bz_f) - 0.55f;

        ds_vec3_t pt_a = {ax_t, ya, az_t};
        ds_vec3_t pt_b = {bx_t, yb, bz_t};
        ds_vec3_t pf_a = {ax_f, ya_f, az_f};
        ds_vec3_t pf_b = {bx_f, yb_f, bz_f};

        if (sgn > 0.0f) vb_quad(solid, pt_a, pf_a, pf_b, pt_b, z, z, z, z, wall_col);
        else vb_quad(solid, pt_b, pf_b, pf_a, pt_a, z, z, z, z, wall_col);

        /* Approach guardrail once ramp rises above 0.6m. */
        if (0.5f * (ca + cb) > 0.60f) {
            vb_beam_span(solid, a3, b3, rx, rz, sgn * (hw + 0.16f), 0.05f, 0.52f, 0.72f, rail_col);
        }
    }
}

/* Crisp painted German StVO lane direction arrow (Zeichen 297):
 * kind 0 = straight, 1 = straight + right turn, 2 = straight + left turn.
 */
static void emit_lane_arrow(
    ds_vbuf_t *vb,
    const ds_tile_data_t *tile,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pa, ds_dsmt_pt3_t pb,
    float t,
    float cx, float cz,
    float ux, float uz,
    float extra_y,
    int arrow_kind,
    ds_vec4_t col
) {
    float rx = -uz;
    float rz = ux;
    float y = ds_road_surface_eval(tile, road, pa, pb, t, cx, cz) + extra_y;
    ds_vec2_t z = {0, 0};
    /* Main shaft */
    ds_vec3_t s0 = {cx - ux * 1.60f - rx * 0.11f, y, cz - uz * 1.60f - rz * 0.11f};
    ds_vec3_t s1 = {cx - ux * 1.60f + rx * 0.11f, y, cz - uz * 1.60f + rz * 0.11f};
    ds_vec3_t s2 = {cx + ux * 0.65f + rx * 0.11f, y, cz + uz * 0.65f + rz * 0.11f};
    ds_vec3_t s3 = {cx + ux * 0.65f - rx * 0.11f, y, cz + uz * 0.65f - rz * 0.11f};
    vb_quad(vb, s0, s1, s2, s3, z, z, z, z, col);

    /* Forward arrowhead */
    ds_vec3_t h0 = {cx + ux * 0.50f - rx * 0.42f, y, cz + uz * 0.50f - rz * 0.42f};
    ds_vec3_t h1 = {cx + ux * 0.50f + rx * 0.42f, y, cz + uz * 0.50f + rz * 0.42f};
    ds_vec3_t h2 = {cx + ux * 1.78f, y, cz + uz * 1.78f};
    vb_tri(vb, h0, h1, h2, z, z, z, col);

    /* Optional turn branch (+1 right, -1 left) for approach lanes */
    if (arrow_kind == 1 || arrow_kind == 2) {
        float sgn = (arrow_kind == 1) ? 1.0f : -1.0f;
        float bx0 = cx - ux * 0.20f, bz0 = cz - uz * 0.20f;
        float bx1 = bx0 + rx * (sgn * 0.52f) + ux * 0.22f;
        float bz1 = bz0 + rz * (sgn * 0.52f) + uz * 0.22f;
        ds_vec3_t b0 = {bx0 - ux * 0.09f, y, bz0 - uz * 0.09f};
        ds_vec3_t b1 = {bx0 + ux * 0.09f, y, bz0 + uz * 0.09f};
        ds_vec3_t b2 = {bx1 + ux * 0.09f, y, bz1 + uz * 0.09f};
        ds_vec3_t b3 = {bx1 - ux * 0.09f, y, bz1 - uz * 0.09f};
        if (sgn > 0.0f) vb_quad(vb, b0, b3, b2, b1, z, z, z, z, col);
        else vb_quad(vb, b0, b1, b2, b3, z, z, z, z, col);

        ds_vec3_t th0 = {bx1 - ux * 0.28f, y, bz1 - uz * 0.28f};
        ds_vec3_t th1 = {bx1 + ux * 0.28f, y, bz1 + uz * 0.28f};
        ds_vec3_t th2 = {bx1 + rx * (sgn * 0.46f) + ux * 0.06f, y, bz1 + rz * (sgn * 0.46f) + uz * 0.06f};
        if (sgn > 0.0f) vb_tri(vb, th0, th2, th1, z, z, z, col);
        else vb_tri(vb, th0, th1, th2, z, z, z, col);
    }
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

/* Expand a 4-vertex roof corner outward from centroid (cx, cz) by overhang_m for realistic eaves. */
static ds_vec3_t roof_eave_pt(ds_dsmt_pt2_t p, float cx, float cz, float eave_y, float overhang_m) {
    float dx = p.x - cx;
    float dz = p.z - cz;
    float l = hypotf(dx, dz);
    if (l < 0.1f) return (ds_vec3_t){p.x, eave_y, p.z};
    float s = overhang_m / l;
    return (ds_vec3_t){p.x + dx * s, eave_y - 0.08f, p.z + dz * s};
}

/* Emit German City Style architecture: ground-aligned facade walls (Hessian Putz, NF Klinker brick,
 * ground-floor commercial Schaufenster, civic pilasters, industrial cladding), baked under-eave AO,
 * 0.30m roof eaves overhangs, oriented HVBG LoD2 pitched roofs & flat-roof architectural parapet rims.
 */
static void emit_building(
    ds_vbuf_t *walls,
    ds_vbuf_t *roofs,
    const ds_tile_data_t *tile,
    const ds_dsmt_bldg_t *b,
    const ds_dsmt_pt2_t *pts
) {
    if (b->pt_count < 3U || b->pt_count > 128U) return;
    const ds_city_style_t *st = ds_city_style_active();

    float cr = (float)((b->color_rgb >> 16) & 0xFFU) / 255.0f;
    float cg = (float)((b->color_rgb >> 8) & 0xFFU) / 255.0f;
    float cb = (float)(b->color_rgb & 0xFFU) / 255.0f;

    /* Encode exact German City Style architectural category in alpha (u_asphalt_mode == 6):
     * 1.00 = residential plaster, 0.94 = residential Klinker brick,
     * 0.88 = commercial mixed-use (ground Schaufenster + upper floors),
     * 0.82 = civic/Rathaus/school, 0.76 = industrial/warehouse.
     */
    float cat_tag = 1.00f;
    float min_c = 0.52f;
    switch (b->bldg_type) {
        case DS_BLDG_RESIDENTIAL_KLINKER:
            cat_tag = 0.94f;
            min_c = 0.22f; /* Preserve rich North Hessian red-brown/terracotta Klinker brick saturation */
            break;
        case DS_BLDG_COMMERCIAL:
            cat_tag = 0.88f;
            min_c = 0.48f;
            break;
        case DS_BLDG_CIVIC:
            cat_tag = 0.82f;
            min_c = 0.48f;
            break;
        case DS_BLDG_INDUSTRIAL:
            cat_tag = 0.76f;
            min_c = 0.45f;
            break;
        case DS_BLDG_RESIDENTIAL_PLASTER:
        default:
            cat_tag = 1.00f;
            min_c = 0.52f;
            break;
    }

    ds_vec4_t wall_col = {
        ds_clampf(cr, min_c, 0.96f),
        ds_clampf(cg, min_c, 0.96f),
        ds_clampf(cb, min_c, 0.96f),
        cat_tag,
    };
    float eave_ao = (b->roof_shape == DS_ROOF_FLAT) ? 0.93f : 0.78f;
    ds_vec4_t wall_eave_col = {
        wall_col.x * eave_ao,
        wall_col.y * eave_ao,
        wall_col.z * eave_ao,
        cat_tag,
    };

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

    float y0 = min_ground - 2.0f;
    float base_ground = 0.5f * (min_ground + max_ground);
    float bldg_h = fmaxf(b->height_m, 2.8f);
    float eave_y = base_ground + bldg_h;
    float lod2_ridge = (b->flags > 0U) ? ((float)b->flags * 0.1f) : 0.0f;

    /* Map v = 0.0 at base_ground upward to v = +levels at eave_y, and v < 0 below base_ground ->
     * guarantees solid stone Kellersockel plinth on sloped hills with ZERO half-buried windows!
     */
    float levels = (b->levels > 0U)
        ? (float)b->levels
        : ds_clampf(roundf(bldg_h / 3.05f), 1.0f, 14.0f);
    float floor_h = fmaxf(2.4f, bldg_h / levels);
    float v_bot = -(base_ground - y0) / floor_h;
    float ao_band_h = fminf(0.60f, bldg_h * 0.18f);
    float y_ao = eave_y - ao_band_h;
    float v_ao = (y_ao - base_ground) / floor_h;

    for (uint32_t i = 0; i < b->pt_count; ++i) {
        uint32_t j = (i + 1U) % b->pt_count;
        float elen = hypotf(pts[j].x - pts[i].x, pts[j].z - pts[i].z);
        float bay_w = (b->bldg_type == DS_BLDG_COMMERCIAL) ? 3.6f
            : ((b->bldg_type == DS_BLDG_INDUSTRIAL) ? 4.4f
            : ((b->bldg_type == DS_BLDG_CIVIC) ? 3.5f : 3.1f));
        float u_rep = fmaxf(0.5f, roundf(elen / bay_w));

        ds_vec3_t a0 = {pts[i].x, y0, pts[i].z};
        ds_vec3_t b0 = {pts[j].x, y0, pts[j].z};
        ds_vec3_t a_mid = {pts[i].x, y_ao, pts[i].z};
        ds_vec3_t b_mid = {pts[j].x, y_ao, pts[j].z};
        ds_vec3_t b1 = {pts[j].x, eave_y, pts[j].z};
        ds_vec3_t a1 = {pts[i].x, eave_y, pts[i].z};

        /* Main sunlit facade up to under-eave AO start */
        vb_quad(
            walls, b0, a0, a_mid, b_mid,
            (ds_vec2_t){0.0f, v_bot},
            (ds_vec2_t){u_rep, v_bot},
            (ds_vec2_t){u_rep, v_ao},
            (ds_vec2_t){0.0f, v_ao},
            wall_col
        );
        /* Soft under-eave contact shadow band right below overhanging roof line */
        vb_quad_vcol(
            walls, b_mid, a_mid, a1, b1,
            (ds_vec2_t){0.0f, v_ao},
            (ds_vec2_t){u_rep, v_ao},
            (ds_vec2_t){u_rep, levels},
            (ds_vec2_t){0.0f, levels},
            wall_col, wall_col, wall_eave_col, wall_eave_col
        );
    }

    uint32_t h_hash = (uint32_t)(fabsf(cx * 31.7f + cz * 17.3f));
    ds_vec3_t rc3 = ds_city_style_roof_color(st, (uint8_t)b->roof_shape, b->bldg_type, h_hash);
    ds_vec4_t roof_col = {rc3.x, rc3.y, rc3.z, 1.0f};
    const float overhang_m = st->eave_overhang_m;

    if ((b->roof_shape == DS_ROOF_GABLED || b->roof_shape == DS_ROOF_HIPPED || b->roof_shape == DS_ROOF_SHED) &&
        b->pt_count == 4U) {
        float l0 = hypotf(pts[1].x - pts[0].x, pts[1].z - pts[0].z);
        float l1 = hypotf(pts[2].x - pts[1].x, pts[2].z - pts[1].z);
        int k0 = (l0 >= l1) ? 0 : 1;
        ds_dsmt_pt2_t p0 = pts[(k0 + 0) % 4];
        ds_dsmt_pt2_t p1 = pts[(k0 + 1) % 4];
        ds_dsmt_pt2_t p2 = pts[(k0 + 2) % 4];
        ds_dsmt_pt2_t p3 = pts[(k0 + 3) % 4];

        float short_span = (l0 >= l1) ? l1 : l0;
        float long_span = (l0 >= l1) ? l0 : l1;
        float ridge_h = (lod2_ridge > 0.3f)
            ? ds_clampf(lod2_ridge, 0.8f, 12.0f)
            : ds_clampf(short_span * 0.34f, 1.6f, 4.6f);
        float ry = eave_y + ridge_h;

        ds_vec3_t r_a = {0.5f * (p3.x + p0.x), ry, 0.5f * (p3.z + p0.z)};
        ds_vec3_t r_b = {0.5f * (p1.x + p2.x), ry, 0.5f * (p1.z + p2.z)};

        ds_vec3_t w0 = {p0.x, eave_y, p0.z};
        ds_vec3_t w1 = {p1.x, eave_y, p1.z};
        ds_vec3_t w2 = {p2.x, eave_y, p2.z};
        ds_vec3_t w3 = {p3.x, eave_y, p3.z};

        ds_vec3_t v0 = roof_eave_pt(p0, cx, cz, eave_y, overhang_m);
        ds_vec3_t v1 = roof_eave_pt(p1, cx, cz, eave_y, overhang_m);
        ds_vec3_t v2 = roof_eave_pt(p2, cx, cz, eave_y, overhang_m);
        ds_vec3_t v3 = roof_eave_pt(p3, cx, cz, eave_y, overhang_m);

        float u_tile = fmaxf(1.0f, long_span / 3.0f);
        float v_tile = fmaxf(1.0f, hypotf(short_span * 0.5f + overhang_m, ridge_h) / 2.6f);

        if (b->roof_shape == DS_ROOF_SHED) {
            ds_vec3_t t2 = {p2.x, ry, p2.z};
            ds_vec3_t t3 = {p3.x, ry, p3.z};
            ds_vec3_t e2 = roof_eave_pt(p2, cx, cz, ry + 0.08f, overhang_m);
            ds_vec3_t e3 = roof_eave_pt(p3, cx, cz, ry + 0.08f, overhang_m);
            float vs = fmaxf(1.0f, hypotf(short_span + overhang_m, ridge_h) / 2.6f);
            vb_quad(roofs, v1, v0, e3, e2,
                (ds_vec2_t){0, vs}, (ds_vec2_t){u_tile, vs}, (ds_vec2_t){u_tile, 0}, (ds_vec2_t){0, 0}, roof_col);
            vb_quad(walls, w3, w2, t2, t3, (ds_vec2_t){0, -10.0f}, (ds_vec2_t){u_tile, -10.0f}, (ds_vec2_t){u_tile, -10.0f}, (ds_vec2_t){0, -10.0f}, wall_col);
            vb_tri(walls, w2, w1, t2, (ds_vec2_t){0, -10.0f}, (ds_vec2_t){1, -10.0f}, (ds_vec2_t){0, -10.0f}, wall_col);
            vb_tri(walls, w0, w3, t3, (ds_vec2_t){0, -10.0f}, (ds_vec2_t){1, -10.0f}, (ds_vec2_t){1, -10.0f}, wall_col);
        } else if (b->roof_shape == DS_ROOF_GABLED) {
            ds_vec3_t rdir = ds_vec3_norm(ds_vec3_sub(r_b, r_a));
            ds_vec3_t ra_ov = ds_vec3_sub(r_a, ds_vec3_scale(rdir, overhang_m * 0.75f));
            ds_vec3_t rb_ov = ds_vec3_add(r_b, ds_vec3_scale(rdir, overhang_m * 0.75f));
            vb_quad(roofs, v1, v0, ra_ov, rb_ov,
                (ds_vec2_t){0, v_tile}, (ds_vec2_t){u_tile, v_tile}, (ds_vec2_t){u_tile, 0}, (ds_vec2_t){0, 0}, roof_col);
            vb_quad(roofs, v3, v2, rb_ov, ra_ov,
                (ds_vec2_t){0, v_tile}, (ds_vec2_t){u_tile, v_tile}, (ds_vec2_t){u_tile, 0}, (ds_vec2_t){0, 0}, roof_col);
            vb_tri(walls, w2, w1, r_b, (ds_vec2_t){0, -10.0f}, (ds_vec2_t){1, -10.0f}, (ds_vec2_t){0.5f, -10.0f}, wall_col);
            vb_tri(walls, w0, w3, r_a, (ds_vec2_t){0, -10.0f}, (ds_vec2_t){1, -10.0f}, (ds_vec2_t){0.5f, -10.0f}, wall_col);
        } else {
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

    if ((b->roof_shape == DS_ROOF_GABLED || b->roof_shape == DS_ROOF_HIPPED ||
         b->roof_shape == DS_ROOF_PYRAMIDAL || b->roof_shape == DS_ROOF_SHED) &&
        b->pt_count <= 12U) {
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
            float ax = 1.0f, az = 0.0f, max_el = 0.0f;
            float avg_r = 0.0f;
            for (uint32_t i = 0; i < b->pt_count; ++i) {
                uint32_t j = (i + 1U) % b->pt_count;
                float ex = pts[j].x - pts[i].x, ez = pts[j].z - pts[i].z;
                float el = hypotf(ex, ez);
                if (el > max_el) {
                    max_el = el;
                    ax = ex / el;
                    az = ez / el;
                }
                avg_r += hypotf(pts[i].x - cx, pts[i].z - cz);
            }
            avg_r /= (float)b->pt_count;
            float min_u = 1e9f, max_u = -1e9f, min_v = 1e9f, max_v = -1e9f;
            for (uint32_t i = 0; i < b->pt_count; ++i) {
                float dx = pts[i].x - cx, dz = pts[i].z - cz;
                float pu = dx * ax + dz * az;
                float pv = -dx * az + dz * ax;
                if (pu < min_u) min_u = pu;
                if (pu > max_u) max_u = pu;
                if (pv < min_v) min_v = pv;
                if (pv > max_v) max_v = pv;
            }
            float span_u = max_u - min_u;
            float span_v = max_v - min_v;
            float apex_h = (lod2_ridge > 0.3f)
                ? ds_clampf(lod2_ridge, 0.8f, 12.0f)
                : ds_clampf(fminf(span_v, avg_r) * 0.38f, 1.5f, 4.4f);

            float ridge_half = fmaxf(0.0f, (span_u - span_v) * 0.32f);
            if (b->roof_shape == DS_ROOF_PYRAMIDAL || span_u < span_v * 1.25f) ridge_half = 0.0f;

            ds_vec3_t r_neg = {cx - ax * ridge_half, eave_y + apex_h, cz - az * ridge_half};
            ds_vec3_t r_pos = {cx + ax * ridge_half, eave_y + apex_h, cz + az * ridge_half};

            for (uint32_t i = 0; i < b->pt_count; ++i) {
                uint32_t j = (i + 1U) % b->pt_count;
                float elen = hypotf(pts[j].x - pts[i].x, pts[j].z - pts[i].z);
                float ut = fmaxf(1.0f, elen / 3.0f);
                float vt = fmaxf(1.0f, avg_r / 2.6f);
                ds_vec3_t va = roof_eave_pt(pts[i], cx, cz, eave_y, overhang_m * 0.75f);
                ds_vec3_t vb_pt = roof_eave_pt(pts[j], cx, cz, eave_y, overhang_m * 0.75f);
                if (ridge_half < 0.25f) {
                    ds_vec3_t apex = {cx, eave_y + apex_h, cz};
                    vb_tri(roofs, vb_pt, va, apex, (ds_vec2_t){0, vt}, (ds_vec2_t){ut, vt}, (ds_vec2_t){ut * 0.5f, 0}, roof_col);
                } else {
                    float ui = (pts[i].x - cx) * ax + (pts[i].z - cz) * az;
                    float uj = (pts[j].x - cx) * ax + (pts[j].z - cz) * az;
                    ds_vec3_t ri_pt = (ui >= 0.0f) ? r_pos : r_neg;
                    ds_vec3_t rj_pt = (uj >= 0.0f) ? r_pos : r_neg;
                    if ((ui >= 0.0f) == (uj >= 0.0f)) {
                        vb_tri(roofs, vb_pt, va, ri_pt, (ds_vec2_t){0, vt}, (ds_vec2_t){ut, vt}, (ds_vec2_t){ut * 0.5f, 0}, roof_col);
                    } else {
                        vb_quad(roofs, vb_pt, va, ri_pt, rj_pt,
                            (ds_vec2_t){0, vt}, (ds_vec2_t){ut, vt}, (ds_vec2_t){ut * 0.8f, 0}, (ds_vec2_t){ut * 0.2f, 0}, roof_col);
                    }
                }
            }
            return;
        }
    }

    /* Flat roof: architectural raised concrete/metal parapet coping rim (Attika) + recessed gravel deck */
    float para_h = st->flat_parapet_height_m;
    float deck_y = eave_y;
    float para_top = eave_y + para_h;
    ds_vec4_t para_col = {st->roof_flat_parapet.x, st->roof_flat_parapet.y, st->roof_flat_parapet.z, 1.0f};
    ds_vec4_t para_in = {st->roof_flat_parapet.x * 0.82f, st->roof_flat_parapet.y * 0.82f, st->roof_flat_parapet.z * 0.82f, 1.0f};
    for (uint32_t i = 0; i < b->pt_count; ++i) {
        uint32_t j = (i + 1U) % b->pt_count;
        float ex = pts[j].x - pts[i].x;
        float ez = pts[j].z - pts[i].z;
        float el = hypotf(ex, ez);
        if (el < 0.25f) continue;
        /* Outward & inward thin coping strip along roof perimeter (CCW polygon -> inward normal (-ez/el, ex/el)) */
        float in_x = -ez / el * 0.22f;
        float in_z =  ex / el * 0.22f;
        ds_vec3_t oa0 = {pts[i].x, deck_y, pts[i].z};
        ds_vec3_t ob0 = {pts[j].x, deck_y, pts[j].z};
        ds_vec3_t oa1 = {pts[i].x, para_top, pts[i].z};
        ds_vec3_t ob1 = {pts[j].x, para_top, pts[j].z};
        ds_vec3_t ia1 = {pts[i].x + in_x, para_top, pts[i].z + in_z};
        ds_vec3_t ib1 = {pts[j].x + in_x, para_top, pts[j].z + in_z};
        ds_vec3_t ia0 = {pts[i].x + in_x, deck_y, pts[i].z + in_z};
        ds_vec3_t ib0 = {pts[j].x + in_x, deck_y, pts[j].z + in_z};
        ds_vec2_t z0 = {0, 0};
        /* Outer parapet face (matches wall top silhouette cleanly with crisp Attika coping) */
        vb_quad(roofs, ob0, oa0, oa1, ob1, z0, z0, z0, z0, para_col);
        /* Top metal coping cap */
        vb_quad(roofs, ob1, oa1, ia1, ib1, z0, z0, z0, z0, para_col);
        /* Inner vertical parapet face down to recessed gravel roof deck */
        vb_quad(roofs, ia0, ib0, ib1, ia1, z0, z0, z0, z0, para_in);
    }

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

            ds_vtx_t va = {a.x, deck_y, a.z, 0.0f, 1.0f, 0.0f, a.x * 0.25f, a.z * 0.25f, roof_col.x, roof_col.y, roof_col.z, 1.0f};
            ds_vtx_t vd = {d.x, deck_y, d.z, 0.0f, 1.0f, 0.0f, d.x * 0.25f, d.z * 0.25f, roof_col.x, roof_col.y, roof_col.z, 1.0f};
            ds_vtx_t vc = {c.x, deck_y, c.z, 0.0f, 1.0f, 0.0f, c.x * 0.25f, c.z * 0.25f, roof_col.x, roof_col.y, roof_col.z, 1.0f};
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
    float gy = elev_or_dem(tile, s->x, s->y, s->z);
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
    float gy = elev_or_dem(tile, t->x, t->y, t->z);
    ds_vec4_t pole_col = {0.26f, 0.28f, 0.30f, 1.0f};
    ds_vec4_t housing_col = {0.11f, 0.12f, 0.14f, 1.0f};

    vb_box(solid, (ds_vec3_t){t->x, gy + 2.3f, t->z}, 0.0f, 0.075f, 2.3f, 0.075f, pole_col);

    float nx = sinf(t->yaw_rad);
    float nz = -cosf(t->yaw_rad);
    float box_yaw = -t->yaw_rad;
    ds_vec3_t hc = {t->x + nx * 0.18f, gy + 3.55f, t->z + nz * 0.18f};
    vb_box(solid, hc, box_yaw, 0.22f, 0.56f, 0.16f, housing_col);
}

/* Procedural German street furniture: modern Laternen, Leitpfosten (Z.620), Leitplanken,
 * urban white/red safety railings (Absperrgeländer) & plaza bollards (Poller).
 */
static void emit_prop(ds_vbuf_t *solid, const ds_tile_data_t *tile, const ds_dsmt_prop_t *pr) {
    float gy = elev_or_dem(tile, pr->x, pr->y, pr->z);
    float box_yaw = -pr->yaw_rad;
    float fx = sinf(pr->yaw_rad);
    float fz = -cosf(pr->yaw_rad);

    if (pr->kind == DS_PROP_STREET_LAMP) {
        /* Modern Baunatal slender galvanized steel streetlamp (6.5m) with curved outreach arm & flat LED head */
        ds_vec4_t base_col = {0.26f, 0.28f, 0.31f, 1.0f};
        ds_vec4_t steel    = {0.56f, 0.59f, 0.63f, 1.0f};
        ds_vec4_t head_col = {0.36f, 0.39f, 0.43f, 1.0f};
        ds_vec4_t bulb_col = {0.98f, 0.94f, 0.80f, 1.0f};
        /* Base sleeve collar + lower & upper tapered tubular mast */
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.55f, pr->z}, 0.0f, 0.085f, 0.55f, 0.085f, base_col);
        vb_box(solid, (ds_vec3_t){pr->x, gy + 2.50f, pr->z}, 0.0f, 0.062f, 1.65f, 0.062f, steel);
        vb_box(solid, (ds_vec3_t){pr->x, gy + 5.15f, pr->z}, 0.0f, 0.048f, 1.25f, 0.048f, steel);
        /* Stepped curved outreach arm extending over road edge */
        vb_box(solid, (ds_vec3_t){pr->x + fx * 0.42f, gy + 6.32f, pr->z + fz * 0.42f}, box_yaw, 0.040f, 0.042f, 0.46f, steel);
        vb_box(solid, (ds_vec3_t){pr->x + fx * 1.02f, gy + 6.46f, pr->z + fz * 1.02f}, box_yaw, 0.036f, 0.036f, 0.44f, steel);
        /* Sleek modern German flat LED luminaire housing & diffuser */
        vb_box(solid, (ds_vec3_t){pr->x + fx * 1.48f, gy + 6.46f, pr->z + fz * 1.48f}, box_yaw, 0.14f, 0.042f, 0.28f, head_col);
        vb_box(solid, (ds_vec3_t){pr->x + fx * 1.48f, gy + 6.40f, pr->z + fz * 1.48f}, box_yaw, 0.11f, 0.016f, 0.22f, bulb_col);
    } else if (pr->kind == DS_PROP_LEITPFOSTEN) {
        ds_vec4_t white = {0.93f, 0.94f, 0.95f, 1.0f};
        ds_vec4_t black = {0.10f, 0.11f, 0.12f, 1.0f};
        ds_vec4_t refl = {0.98f, 0.56f, 0.06f, 1.0f};
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.52f, pr->z}, box_yaw, 0.055f, 0.52f, 0.032f, white);
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.86f, pr->z}, box_yaw, 0.060f, 0.11f, 0.036f, black);
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.86f, pr->z}, box_yaw, 0.024f, 0.065f, 0.042f, refl);
    } else if (pr->kind == DS_PROP_LEITPLANKE) {
        ds_vec4_t galv = {0.68f, 0.71f, 0.75f, 1.0f};
        ds_vec4_t post = {0.48f, 0.51f, 0.55f, 1.0f};
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.62f, pr->z}, box_yaw, 0.06f, 0.14f, 2.05f, galv);
        vb_box(solid, (ds_vec3_t){pr->x + fx * 1.4f, gy + 0.35f, pr->z + fz * 1.4f}, box_yaw, 0.04f, 0.35f, 0.04f, post);
        vb_box(solid, (ds_vec3_t){pr->x - fx * 1.4f, gy + 0.35f, pr->z - fz * 1.4f}, box_yaw, 0.04f, 0.35f, 0.04f, post);
    } else if (pr->kind == DS_PROP_RAILING) {
        /* Authentic German white-and-red urban pedestrian barrier (Absperrgeländer, seen at Baunatal Stadtmitte) */
        ds_vec4_t wht = {0.90f, 0.91f, 0.92f, 1.0f};
        ds_vec4_t red = {0.78f, 0.16f, 0.14f, 1.0f};
        ds_vec4_t post = {0.60f, 0.63f, 0.66f, 1.0f};
        /* Top handrail + mid-rail (alternating white & red safety segments) */
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.96f, pr->z}, box_yaw, 0.032f, 0.032f, 1.25f, wht);
        vb_box(solid, (ds_vec3_t){pr->x - fx * 0.62f, gy + 0.96f, pr->z - fz * 0.62f}, box_yaw, 0.036f, 0.036f, 0.28f, red);
        vb_box(solid, (ds_vec3_t){pr->x + fx * 0.62f, gy + 0.96f, pr->z + fz * 0.62f}, box_yaw, 0.036f, 0.036f, 0.28f, red);
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.50f, pr->z}, box_yaw, 0.026f, 0.026f, 1.22f, wht);
        /* 3 galvanized vertical stanchion posts */
        vb_box(solid, (ds_vec3_t){pr->x - fx * 1.15f, gy + 0.49f, pr->z - fz * 1.15f}, box_yaw, 0.032f, 0.49f, 0.032f, post);
        vb_box(solid, (ds_vec3_t){pr->x,              gy + 0.49f, pr->z},              box_yaw, 0.030f, 0.49f, 0.030f, post);
        vb_box(solid, (ds_vec3_t){pr->x + fx * 1.15f, gy + 0.49f, pr->z + fz * 1.15f}, box_yaw, 0.032f, 0.49f, 0.032f, post);
    } else if (pr->kind == DS_PROP_BOLLARD) {
        /* Sleek German anthracite urban bollard (Poller) with white/red reflective bands */
        ds_vec4_t anth = {0.22f, 0.24f, 0.27f, 1.0f};
        ds_vec4_t wht  = {0.92f, 0.93f, 0.94f, 1.0f};
        ds_vec4_t red  = {0.82f, 0.16f, 0.14f, 1.0f};
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.46f, pr->z}, box_yaw, 0.062f, 0.46f, 0.062f, anth);
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.76f, pr->z}, box_yaw, 0.066f, 0.050f, 0.066f, wht);
        vb_box(solid, (ds_vec3_t){pr->x, gy + 0.65f, pr->z}, box_yaw, 0.066f, 0.045f, 0.066f, red);
    }
}

static void emit_crossing(ds_vbuf_t *solid, const ds_tile_data_t *tile, const ds_dsmt_xing_t *x, const ds_country_profile_t *prof) {
    const ds_city_style_t *st = ds_city_style_active();
    ds_vec4_t white = prof
        ? (ds_vec4_t){
            ds_lerpf(prof->crossing_color.x, st->marking_white.x, 0.5f),
            ds_lerpf(prof->crossing_color.y, st->marking_white.y, 0.5f),
            ds_lerpf(prof->crossing_color.z, st->marking_white.z, 0.5f),
            1.0f
          }
        : (ds_vec4_t){st->marking_white.x, st->marking_white.y, st->marking_white.z, 1.0f};
    float fx = sinf(x->yaw_rad);
    float fz = -cosf(x->yaw_rad);
    float rx = cosf(x->yaw_rad);
    float rz = sinf(x->yaw_rad);

    float dem_c = dem_y(tile, x->x, x->z);
    bool is_hvbg = (tile->header.flags & DSMT_FLAG_HVBG_TERRAIN) != 0U;
    bool use_stored = ((tile->header.flags & (DSMT_FLAG_CONFORMED_DEM | DSMT_FLAG_HVBG_TERRAIN)) != 0U) || (x->y > dem_c + 0.35f);
    float y_off = is_hvbg ? 0.036f : 0.232f; /* Safely above highest arterial asphalt layer */
    ds_vec2_t z = {0, 0};

    if (x->kind == DS_XING_STOP_LINE) {
        float hw = x->width_m * 0.46f;
        float hl = 0.25f;
        float x0 = x->x - rx * hw - fx * hl, z0 = x->z - rz * hw - fz * hl;
        float x1 = x->x + rx * hw - fx * hl, z1 = x->z + rz * hw - fz * hl;
        float x2 = x->x + rx * hw + fx * hl, z2 = x->z + rz * hw + fz * hl;
        float x3 = x->x - rx * hw + fx * hl, z3 = x->z - rz * hw + fz * hl;
        vb_quad(solid,
            (ds_vec3_t){x0, (use_stored ? x->y : dem_y(tile, x0, z0)) + y_off, z0},
            (ds_vec3_t){x1, (use_stored ? x->y : dem_y(tile, x1, z1)) + y_off, z1},
            (ds_vec3_t){x2, (use_stored ? x->y : dem_y(tile, x2, z2)) + y_off, z2},
            (ds_vec3_t){x3, (use_stored ? x->y : dem_y(tile, x3, z3)) + y_off, z3},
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
                (ds_vec3_t){x0, (use_stored ? x->y : dem_y(tile, x0, z0)) + y_off, z0},
                (ds_vec3_t){x1, (use_stored ? x->y : dem_y(tile, x1, z1)) + y_off, z1},
                (ds_vec3_t){x2, (use_stored ? x->y : dem_y(tile, x2, z2)) + y_off, z2},
                (ds_vec3_t){x3, (use_stored ? x->y : dem_y(tile, x3, z3)) + y_off, z3},
                z, z, z, z, white);
        }
    }
}

/* Twin 1.435 m standard-gauge KVG steel tram rails, sleepers, basalt ballast & overhead catenary masts. */
static void emit_tram_track(ds_vbuf_t *solid, const ds_tile_data_t *tile, const ds_dsmt_pt_route_t *rt) {
    if (rt->pt_count < 2U) return;
    bool conformed = (tile->header.flags & (DSMT_FLAG_CONFORMED_DEM | DSMT_FLAG_HVBG_TERRAIN)) != 0U;
    bool is_hvbg = (tile->header.flags & DSMT_FLAG_HVBG_TERRAIN) != 0U;
    float ballast_off = is_hvbg ? 0.025f : 0.145f;
    float sleeper_off = is_hvbg ? 0.055f : 0.175f;
    float rail_off = ds_tram_rail_offset_y(tile);
    ds_vec4_t rail_steel = {0.66f, 0.69f, 0.74f, 1.0f};
    ds_vec4_t ballast_col = {0.36f, 0.35f, 0.34f, 1.0f};
    ds_vec4_t sleeper_col = {0.28f, 0.25f, 0.22f, 1.0f};
    ds_vec4_t mast_col = {0.58f, 0.61f, 0.64f, 1.0f};
    ds_vec4_t wire_col = {0.22f, 0.24f, 0.27f, 1.0f};
    ds_vec2_t z = {0.0f, 0.0f};
    const float half_gauge = 0.7175f; /* 1435 mm standard gauge */
    const float rail_hw = 0.048f;

    float dist_acc = 0.0f;
    float next_mast = 14.0f;
    for (uint32_t pi = 0; pi + 1U < rt->pt_count; ++pi) {
        ds_dsmt_pt3_t a = tile->pt_pts[rt->first_pt + pi];
        ds_dsmt_pt3_t b = tile->pt_pts[rt->first_pt + pi + 1U];
        float dx = b.x - a.x;
        float dz = b.z - a.z;
        float len = hypotf(dx, dz);
        if (len < 0.2f) continue;

        float ux = dx / len;
        float uz = dz / len;
        float rx = -uz;
        float rz = ux;
        float yaw = -atan2f(ux, -uz);

        int steps = conformed ? 1 : (int)ceilf(len / 8.0f);
        if (steps < 1) steps = 1;
        if (steps > 32) steps = 32;

        for (int si = 0; si < steps; ++si) {
            float t0 = (float)si / (float)steps;
            float t1 = (float)(si + 1) / (float)steps;
            float ax = a.x + dx * t0, az = a.z + dz * t0;
            float bx = a.x + dx * t1, bz = a.z + dz * t1;
            float ya = elev_or_dem(tile, ax, a.y + (b.y - a.y) * t0, az);
            float yb = elev_or_dem(tile, bx, a.y + (b.y - a.y) * t1, bz);

            float yba = ya + ballast_off;
            float ybb = yb + ballast_off;
            ds_vec3_t ba0 = {ax - rx * 1.12f, yba, az - rz * 1.12f};
            ds_vec3_t ba1 = {ax + rx * 1.12f, yba, az + rz * 1.12f};
            ds_vec3_t bb1 = {bx + rx * 1.12f, ybb, bz + rz * 1.12f};
            ds_vec3_t bb0 = {bx - rx * 1.12f, ybb, bz - rz * 1.12f};
            vb_quad(solid, ba0, ba1, bb1, bb0, z, z, z, z, ballast_col);

            float yra = ya + rail_off;
            float yrb = yb + rail_off;
            for (int side = -1; side <= 1; side += 2) {
                float off = (float)side * half_gauge;
                ds_vec3_t r0 = {ax + rx * (off - rail_hw), yra, az + rz * (off - rail_hw)};
                ds_vec3_t r1 = {ax + rx * (off + rail_hw), yra, az + rz * (off + rail_hw)};
                ds_vec3_t r2 = {bx + rx * (off + rail_hw), yrb, bz + rz * (off + rail_hw)};
                ds_vec3_t r3 = {bx + rx * (off - rail_hw), yrb, bz + rz * (off - rail_hw)};
                vb_quad(solid, r0, r1, r2, r3, z, z, z, z, rail_steel);
            }

            /* Overhead contact wire at 5.45m above track */
            ds_vec3_t w0 = {ax - rx * 0.018f, ya + 5.45f, az - rz * 0.018f};
            ds_vec3_t w1 = {ax + rx * 0.018f, ya + 5.45f, az + rz * 0.018f};
            ds_vec3_t w2 = {bx + rx * 0.018f, yb + 5.45f, bz + rz * 0.018f};
            ds_vec3_t w3 = {bx - rx * 0.018f, yb + 5.45f, bz - rz * 0.018f};
            vb_quad(solid, w0, w1, w2, w3, z, z, z, z, wire_col);
        }

        float pos = fmodf(dist_acc, 1.4f);
        if (pos > 0.01f) pos = 1.4f - pos;
        while (pos < len) {
            float t = pos / len;
            float sx = a.x + dx * t;
            float sz = a.z + dz * t;
            float sy = elev_or_dem(tile, sx, a.y + (b.y - a.y) * t, sz) + sleeper_off;
            vb_box(solid, (ds_vec3_t){sx, sy, sz}, yaw, 0.96f, 0.025f, 0.11f, sleeper_col);
            pos += 1.4f;
        }

        /* Galvanized KVG overhead catenary tubular mast & cantilever bracket every ~32 m */
        while (next_mast < dist_acc + len) {
            float t = (next_mast - dist_acc) / len;
            float mx = a.x + dx * t + rx * 2.15f;
            float mz = a.z + dz * t + rz * 2.15f;
            float my = elev_or_dem(tile, mx, a.y + (b.y - a.y) * t, mz);
            vb_box(solid, (ds_vec3_t){mx, my + 3.25f, mz}, yaw, 0.085f, 3.25f, 0.085f, mast_col);
            vb_box(solid, (ds_vec3_t){mx - rx * 1.15f, my + 5.75f, mz - rz * 1.15f}, yaw, 1.25f, 0.042f, 0.042f, mast_col);
            vb_box(solid, (ds_vec3_t){mx - rx * 1.15f, my + 5.48f, mz - rz * 1.15f}, yaw, 1.20f, 0.025f, 0.025f, mast_col);
            next_mast += 32.0f;
        }
        dist_acc += len;
    }
}

/* Authentic Baunatal NVV/KVG Haltestelle (raised Kassel boarding curb, tactile strip, green/yellow "H" mast,
 * cantilevered glazed aluminum passenger shelter with safety glass bands, bench, timetable vitrine & DFI pillar).
 */
static void emit_pt_stop(ds_vbuf_t *solid, const ds_tile_data_t *tile, const ds_dsmt_pt_stop_t *st) {
    float gy = elev_or_dem(tile, st->x, st->y, st->z);
    float box_yaw = -st->yaw_rad;
    float fx = sinf(st->yaw_rad);
    float fz = -cosf(st->yaw_rad);
    float rx = cosf(st->yaw_rad);
    float rz = sinf(st->yaw_rad);

    ds_vec4_t silver_col  = {0.72f, 0.75f, 0.78f, 1.0f};
    ds_vec4_t h_green     = {0.06f, 0.54f, 0.24f, 1.0f};
    ds_vec4_t h_yel       = {0.96f, 0.80f, 0.12f, 1.0f};
    ds_vec4_t roof_alu    = {0.70f, 0.73f, 0.76f, 1.0f};
    ds_vec4_t roof_trim   = {0.32f, 0.36f, 0.41f, 1.0f};
    ds_vec4_t dfi_case    = {0.12f, 0.14f, 0.18f, 1.0f};
    ds_vec4_t dfi_accent  = (st->kind == DS_PT_TRAM)
        ? (ds_vec4_t){0.92f, 0.74f, 0.10f, 1.0f}   /* KVG tram yellow cap */
        : (ds_vec4_t){0.12f, 0.36f, 0.68f, 1.0f};  /* NVV bus blue cap */
    ds_vec4_t glass_col   = {0.64f, 0.76f, 0.83f, 1.0f};
    ds_vec4_t stripe_wht  = {0.92f, 0.93f, 0.94f, 1.0f};
    ds_vec4_t kassel_curb = {0.84f, 0.83f, 0.80f, 1.0f};
    ds_vec4_t conc_base   = {0.66f, 0.65f, 0.62f, 1.0f};
    ds_vec4_t bench_wood  = {0.52f, 0.35f, 0.21f, 1.0f};

    /* 0. Raised bright-white German Kassel/Kapbordstein boarding edge + tactile guidance strip */
    float px_c = st->x + fx * 1.45f - rx * 0.18f;
    float pz_c = st->z + fz * 1.45f - rz * 0.18f;
    vb_box(solid, (ds_vec3_t){px_c, gy + 0.08f, pz_c}, box_yaw, 0.24f, 0.08f, 3.85f, kassel_curb);
    vb_box(solid, (ds_vec3_t){px_c + rx * 0.36f, gy + 0.155f, pz_c + rz * 0.36f}, box_yaw, 0.14f, 0.015f, 3.65f, stripe_wht);

    /* 1. Classic German green/yellow "H" stop mast & timetable frame */
    vb_box(solid, (ds_vec3_t){st->x, gy + 1.48f, st->z}, 0.0f, 0.042f, 1.48f, 0.042f, silver_col);
    vb_box(solid, (ds_vec3_t){st->x, gy + 2.70f, st->z}, box_yaw, 0.27f, 0.27f, 0.04f, h_green);
    vb_box(solid, (ds_vec3_t){st->x, gy + 2.70f, st->z}, box_yaw, 0.21f, 0.21f, 0.05f, h_yel);
    vb_box(solid, (ds_vec3_t){st->x - rx * 0.07f, gy + 2.70f, st->z - rz * 0.07f}, box_yaw, 0.025f, 0.13f, 0.058f, h_green);
    vb_box(solid, (ds_vec3_t){st->x + rx * 0.07f, gy + 2.70f, st->z + rz * 0.07f}, box_yaw, 0.025f, 0.13f, 0.058f, h_green);
    vb_box(solid, (ds_vec3_t){st->x, gy + 2.70f, st->z}, box_yaw, 0.08f, 0.025f, 0.058f, h_green);
    vb_box(solid, (ds_vec3_t){st->x, gy + 1.48f, st->z}, box_yaw, 0.18f, 0.28f, 0.06f, stripe_wht);

    /* 2. Authentic NVV/KVG Electronic DFI Departure Pillar & Cabinet (emissive LED panels overlaid by renderer.c) */
    float dx = st->x - fx * 1.15f + rx * 0.85f;
    float dz = st->z - fz * 1.15f + rz * 0.85f;
    vb_box(solid, (ds_vec3_t){dx - rx * 0.54f, gy + 1.18f, dz - rz * 0.54f}, box_yaw, 0.055f, 1.18f, 0.055f, silver_col);
    vb_box(solid, (ds_vec3_t){dx + rx * 0.54f, gy + 1.18f, dz + rz * 0.54f}, box_yaw, 0.055f, 1.18f, 0.055f, silver_col);
    vb_box(solid, (ds_vec3_t){dx, gy + 2.66f, dz}, box_yaw, 0.82f, 0.28f, 0.08f, dfi_case);
    vb_box(solid, (ds_vec3_t){dx, gy + 2.97f, dz}, box_yaw, 0.84f, 0.04f, 0.09f, dfi_accent);
    vb_box(solid, (ds_vec3_t){dx, gy + 2.35f, dz}, box_yaw, 0.84f, 0.03f, 0.085f, silver_col);

    /* 3. Authentic Baunatal cantilevered glazed aluminum passenger shelter (Wartehäuschen) */
    if ((st->flags & 1U) != 0U || st->kind == DS_PT_TRAM) {
        float sx = st->x + fx * 2.35f + rx * 0.95f;
        float sz = st->z + fz * 2.35f + rz * 0.95f;
        /* Cantilevered aluminum roof deck + front fascia trim + structural cross-ribs */
        vb_box(solid, (ds_vec3_t){sx, gy + 2.46f, sz}, box_yaw, 0.82f, 0.055f, 2.05f, roof_alu);
        vb_box(solid, (ds_vec3_t){sx - rx * 0.80f, gy + 2.44f, sz - rz * 0.80f}, box_yaw, 0.04f, 0.07f, 2.07f, roof_trim);
        /* 4 rear galvanized support columns */
        for (int ci = -1; ci <= 2; ++ci) {
            float off_f = ((float)ci - 0.5f) * 1.24f;
            vb_box(solid, (ds_vec3_t){sx + rx * 0.64f + fx * off_f, gy + 1.24f, sz + rz * 0.64f + fz * off_f},
                   box_yaw, 0.048f, 1.24f, 0.048f, silver_col);
        }
        /* Rear glazed tempered glass wall + horizontal white safety stripe + mid aluminum transom */
        vb_box(solid, (ds_vec3_t){sx + rx * 0.64f, gy + 1.28f, sz + rz * 0.64f}, box_yaw, 0.025f, 1.06f, 1.88f, glass_col);
        vb_box(solid, (ds_vec3_t){sx + rx * 0.61f, gy + 1.15f, sz + rz * 0.61f}, box_yaw, 0.035f, 0.042f, 1.90f, stripe_wht);
        /* Wind-break glazed side wall + blue-framed NVV timetable vitrine */
        vb_box(solid, (ds_vec3_t){sx + fx * 1.88f, gy + 1.28f, sz + fz * 1.88f}, box_yaw, 0.64f, 1.06f, 0.028f, glass_col);
        vb_box(solid, (ds_vec3_t){sx + fx * 1.84f, gy + 1.38f, sz + fz * 1.84f}, box_yaw, 0.44f, 0.56f, 0.055f, dfi_accent);
        vb_box(solid, (ds_vec3_t){sx + fx * 1.81f, gy + 1.38f, sz + fz * 1.81f}, box_yaw, 0.37f, 0.48f, 0.062f, stripe_wht);
        /* Concrete/timber slat bench pedestals (as photographed at Baunatal Rathaus) */
        for (int bi = -1; bi <= 1; ++bi) {
            float bf = (float)bi * 0.85f;
            vb_box(solid, (ds_vec3_t){sx + rx * 0.28f + fx * bf, gy + 0.24f, sz + rz * 0.28f + fz * bf},
                   box_yaw, 0.22f, 0.24f, 0.24f, conc_base);
        }
        vb_box(solid, (ds_vec3_t){sx + rx * 0.28f, gy + 0.50f, sz + rz * 0.28f}, box_yaw, 0.24f, 0.045f, 1.55f, bench_wood);
    }
}

void ds_tile_gpu_build(
    const ds_tile_data_t *tile,
    const ds_country_profile_t *profile,
    ds_tile_gpu_t *out
) {
    if (tile == nullptr || out == nullptr) return;
    ds_tile_gpu_destroy(out);
    const ds_city_style_t *cstyle = ds_city_style_active();

    ds_vbuf_t asphalt = {};
    ds_vbuf_t sidewalks = {};
    ds_vbuf_t solid = {};
    ds_vbuf_t bldg_walls = {};
    ds_vbuf_t bldg_roofs = {};
    ds_vbuf_t signs = {};

    /* Precompute road AABBs first so terrain mesh conforms cleanly below ground road corridors. */
    ds_road_aabb_t *road_aabbs = nullptr;
    if (tile->road_count > 0U) {
        road_aabbs = calloc(tile->road_count, sizeof(ds_road_aabb_t));
        for (uint32_t ri = 0; ri < tile->road_count && road_aabbs != nullptr; ++ri) {
            const ds_dsmt_road_t *r = &tile->roads[ri];
            if (r->pt_count == 0U) continue;
            ds_dsmt_pt3_t p0 = tile->road_pts[r->first_pt];
            ds_road_aabb_t ab = {
                p0.x, p0.x, p0.z, p0.z,
                r->width_m * 0.5f,
                (r->flags & DS_ROAD_FLAG_BRIDGE) != 0U,
            };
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

    /* 0. Indexed native-resolution HVBG DGM1 terrain mesh (exact 1:1 DEMH vertices, 4x less VRAM). */
    emit_terrain_gpu(tile, road_aabbs, &out->terrain);

    ds_vec4_t mark_col = profile
        ? (ds_vec4_t){
            ds_lerpf(profile->center_line_color.x, cstyle->marking_white.x, 0.5f),
            ds_lerpf(profile->center_line_color.y, cstyle->marking_white.y, 0.5f),
            ds_lerpf(profile->center_line_color.z, cstyle->marking_white.z, 0.5f),
            1.0f
          }
        : (ds_vec4_t){cstyle->marking_white.x, cstyle->marking_white.y, cstyle->marking_white.z, 1.0f};
    ds_vec4_t verge_col = {0.36f, 0.37f, 0.35f, 1.0f};
    ds_vec4_t median_cobble = {cstyle->median_cobble.x, cstyle->median_cobble.y, cstyle->median_cobble.z, 0.95f};
    ds_vec4_t median_border = {cstyle->median_border.x, cstyle->median_border.y, cstyle->median_border.z, 0.96f};

    /* 1. Roads, bridges, paved Mittelstreifen medians, Radwege, curbs/gutters, sidewalks & StVO markings. */
    for (uint32_t ri = 0; ri < tile->road_count; ++ri) {
        const ds_dsmt_road_t *r = &tile->roads[ri];
        if (r->pt_count < 2U) continue;

        float hw = r->width_m * 0.5f;
        ds_vec4_t surf_col = road_surface_color(r->road_class, r->surface);
        bool is_bridge_road = (r->flags & DS_ROAD_FLAG_BRIDGE) != 0U;
        bool has_curb = !is_bridge_road && (r->flags & DS_ROAD_FLAG_CURBS) != 0U;
        bool sw_l = !is_bridge_road && (r->flags & DS_ROAD_FLAG_SIDEWALK_L) != 0U;
        bool sw_r = !is_bridge_road && (r->flags & DS_ROAD_FLAG_SIDEWALK_R) != 0U;
        bool cy_l = !is_bridge_road && (r->flags & DS_ROAD_FLAG_CYCLEWAY_L) != 0U;
        bool cy_r = !is_bridge_road && (r->flags & DS_ROAD_FLAG_CYCLEWAY_R) != 0U;
        bool oneway = (r->flags & DS_ROAD_FLAG_ONEWAY) != 0U;
        bool has_median = !is_bridge_road && !oneway &&
            ((r->flags & DS_ROAD_FLAG_MEDIAN) != 0U) && (r->width_m >= cstyle->median_min_road_width_m);
        bool draw_center = (r->road_class <= DS_ROAD_TERTIARY) && !oneway && !has_median && (r->width_m >= 5.2f);
        bool double_center = draw_center && (r->lanes_fwd >= 2U && r->lanes_bwd >= 2U);
        bool draw_edges = (r->road_class <= DS_ROAD_SECONDARY);

        float dist_acc = 0.0f;
        float prev_ux = 0.0f, prev_uz = 0.0f;
        bool has_prev_dir = false;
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

            float seg_clear = 0.0f;
            bool seg_elev = ds_road_seg_is_elevated(tile, r, pa, pb, &seg_clear);
            bool emit_bridge = is_bridge_road || (seg_elev && seg_clear > 1.85f);
            bool emit_ramp = !emit_bridge && seg_elev && seg_clear > 0.22f;
            bool conformed_tile = (tile->header.flags & (DSMT_FLAG_CONFORMED_DEM | DSMT_FLAG_HVBG_TERRAIN)) != 0U;

            int road_steps = 1;
            if (emit_bridge || emit_ramp || !conformed_tile) {
                float step_m = (emit_bridge || emit_ramp) ? 8.0f : 10.0f;
                road_steps = (int)ceilf(seg_len / step_m);
                if (road_steps < 1) road_steps = 1;
                if (road_steps > 48) road_steps = 48;
            }
            float cap_std = emit_bridge ? fminf(hw * 0.12f, 0.35f) : fminf(hw * 0.22f, 0.75f);
            bool pa_on_border = (pi == 0U) && (
                fabsf(pa.x - tile->header.min_x) < 0.20f || fabsf(pa.x - tile->header.max_x) < 0.20f ||
                fabsf(pa.z - tile->header.min_z) < 0.20f || fabsf(pa.z - tile->header.max_z) < 0.20f
            );
            bool pb_on_border = (pi + 2U == r->pt_count) && (
                fabsf(pb.x - tile->header.min_x) < 0.20f || fabsf(pb.x - tile->header.max_x) < 0.20f ||
                fabsf(pb.z - tile->header.min_z) < 0.20f || fabsf(pb.z - tile->header.max_z) < 0.20f
            );
            float cap_a = pa_on_border ? 0.05f : cap_std;
            float cap_b = pb_on_border ? 0.05f : cap_std;

            /* Smooth rounded asphalt bend disc at curve bends (>10 deg) and interior T-junction endpoints */
            if (!emit_bridge && !pa_on_border) {
                if (pi == 0U || (has_prev_dir && (prev_ux * ux + prev_uz * uz) < 0.985f)) {
                    emit_road_bend_cap(&asphalt, tile, r, pa, hw, surf_col);
                }
            }
            if (!emit_bridge && !pb_on_border && pi + 2U == r->pt_count) {
                emit_road_bend_cap(&asphalt, tile, r, pb, hw, surf_col);
            }
            prev_ux = ux;
            prev_uz = uz;
            has_prev_dir = true;

            for (int si = 0; si < road_steps; ++si) {
                float t0 = (float)si / (float)road_steps;
                float t1 = (float)(si + 1) / (float)road_steps;
                ds_vec3_t sa = {pa.x + dx * t0, 0.0f, pa.z + dz * t0};
                ds_vec3_t sb = {pa.x + dx * t1, 0.0f, pa.z + dz * t1};
                ds_vec3_t sa_asph = sa;
                ds_vec3_t sb_asph = sb;
                if (si == 0) { sa_asph.x -= ux * cap_a; sa_asph.z -= uz * cap_a; }
                if (si + 1 == road_steps) { sb_asph.x += ux * cap_b; sb_asph.z += uz * cap_b; }

                emit_road_ribbon(
                    &asphalt, tile, r, pa, pb, t0, t1, sa_asph, sb_asph, rx, rz, -hw, hw, 0.0f,
                    (dist_acc + seg_len * t0) * 0.1f, (dist_acc + seg_len * t1) * 0.1f, surf_col
                );

                /* Baunatal-style flush warm cobblestone central median (Mittelstreifen) + twin concrete edging rows */
                if (has_median && !emit_bridge && !emit_ramp) {
                    float m_hw = fminf(0.95f, hw * 0.22f);
                    float m_in = m_hw - 0.16f;
                    emit_road_ribbon(
                        &asphalt, tile, r, pa, pb, t0, t1, sa, sb, rx, rz, -m_in, m_in, 0.015f,
                        (dist_acc + seg_len * t0), (dist_acc + seg_len * t1), median_cobble
                    );
                    emit_road_ribbon(
                        &sidewalks, tile, r, pa, pb, t0, t1, sa, sb, rx, rz, -m_hw, -m_in, 0.016f,
                        (dist_acc + seg_len * t0), (dist_acc + seg_len * t1), median_border
                    );
                    emit_road_ribbon(
                        &sidewalks, tile, r, pa, pb, t0, t1, sa, sb, rx, rz, m_in, m_hw, 0.016f,
                        (dist_acc + seg_len * t0), (dist_acc + seg_len * t1), median_border
                    );
                }

                if (emit_bridge) {
                    emit_bridge_structure(
                        &solid, tile, road_aabbs, ri, r, pa, pb, t0, t1, sa, sb, rx, rz, hw,
                        dist_acc + seg_len * t0, dist_acc + seg_len * t1
                    );
                } else if (emit_ramp) {
                    emit_ramp_embankment(&solid, tile, r, pa, pb, t0, t1, sa, sb, rx, rz, hw);
                } else if (!has_curb && !sw_l && !sw_r && r->road_class <= DS_ROAD_UNCLASSIFIED) {
                    /* Rural/highway ground road without curbs: emit sloped verge aprons into terrain. */
                    emit_road_verge_skirt(&solid, tile, r, pa, pb, t0, t1, sa, sb, rx, rz, hw, 1.0f, 0.70f, verge_col);
                    emit_road_verge_skirt(&solid, tile, r, pa, pb, t0, t1, sa, sb, rx, rz, hw, -1.0f, 0.70f, verge_col);
                }
            }

            /* Cobbled Bordrinne gutter, granite curbs, optional red Radwege & concrete Gehwegplatten sidewalks */
            if (!emit_bridge && !emit_ramp && (has_curb || sw_r || sw_l)) {
                int chunks = (int)ceilf(seg_len / 2.8f);
                if (chunks < 1) chunks = 1;
                if (chunks > 64) chunks = 64;
                for (int side = 0; side < 2; ++side) {
                    float sgn = (side == 0) ? 1.0f : -1.0f;
                    bool has_sw = (side == 0) ? sw_r : sw_l;
                    bool has_cy = (side == 0) ? cy_r : cy_l;
                    if (!has_curb && !has_sw) continue;
                    float edge_off = sgn * hw;

                    int run_start = -1;
                    bool prev_ok = false;
                    for (int ci = 0; ci <= chunks; ++ci) {
                        bool ok = false;
                        float t0 = 0.0f;
                        ds_vec3_t ca = {};
                        if (ci < chunks) {
                            t0 = (float)ci / (float)chunks;
                            float t1 = (float)(ci + 1) / (float)chunks;
                            float tm = 0.5f * (t0 + t1);
                            ca = (ds_vec3_t){pa.x + dx * t0, 0.0f, pa.z + dz * t0};
                            ds_vec3_t cb = {pa.x + dx * t1, 0.0f, pa.z + dz * t1};
                            float ref_y = ds_road_surface_eval(tile, r, pa, pb, tm, 0.5f * (ca.x + cb.x), 0.5f * (ca.z + cb.z));
                            ok = sidewalk_span_clear(tile, road_aabbs, ri, ca, cb, rx, rz, sgn, hw, ref_y);
                        }

                        if (ok) {
                            if (run_start < 0) {
                                run_start = ci;
                                if (!prev_ok && ci > 0 && has_curb) {
                                    emit_curb_round_cap(
                                        &sidewalks, tile, r, pa, pb, t0,
                                        (ds_vec3_t){ca.x + rx * edge_off, 0, ca.z + rz * edge_off},
                                        -ux, -uz, rx, rz, sgn
                                    );
                                }
                            }
                            if ((ci - run_start + 1) >= 4) {
                                float rt0 = (float)run_start / (float)chunks;
                                float rt1 = (float)(ci + 1) / (float)chunks;
                                ds_vec3_t ra = {pa.x + dx * rt0, 0.0f, pa.z + dz * rt0};
                                ds_vec3_t rb = {pa.x + dx * rt1, 0.0f, pa.z + dz * rt1};
                                emit_curb_and_sidewalk(
                                    &sidewalks, &asphalt, tile, r, pa, pb, rt0, rt1, ra, rb, rx, rz,
                                    edge_off, sgn, has_curb, has_sw, has_cy,
                                    dist_acc + seg_len * rt0, dist_acc + seg_len * rt1
                                );
                                run_start = -1;
                            }
                        } else {
                            if (run_start >= 0) {
                                float rt0 = (float)run_start / (float)chunks;
                                float rt1 = (float)ci / (float)chunks;
                                ds_vec3_t ra = {pa.x + dx * rt0, 0.0f, pa.z + dz * rt0};
                                ds_vec3_t rb = {pa.x + dx * rt1, 0.0f, pa.z + dz * rt1};
                                emit_curb_and_sidewalk(
                                    &sidewalks, &asphalt, tile, r, pa, pb, rt0, rt1, ra, rb, rx, rz,
                                    edge_off, sgn, has_curb, has_sw, has_cy,
                                    dist_acc + seg_len * rt0, dist_acc + seg_len * rt1
                                );
                                run_start = -1;
                            }
                            if (prev_ok && ci < chunks && has_curb) {
                                emit_curb_round_cap(
                                    &sidewalks, tile, r, pa, pb, t0,
                                    (ds_vec3_t){ca.x + rx * edge_off, 0, ca.z + rz * edge_off},
                                    ux, uz, rx, rz, sgn
                                );
                            }
                        }
                        prev_ok = ok;
                    }
                }
            }

            /* Crisp German StVO edge lines (Zeichen 295) & single/double centerlines (Zeichen 340/295). */
            const float mark_extra = 0.022f;
            if (draw_edges) {
                float edge_inset = has_curb ? (cstyle->gutter_width_m + 0.06f) : 0.12f;
                for (int si = 0; si < road_steps; ++si) {
                    float t0 = (float)si / (float)road_steps;
                    float t1 = (float)(si + 1) / (float)road_steps;
                    ds_vec3_t sa = {pa.x + dx * t0, 0, pa.z + dz * t0};
                    ds_vec3_t sb = {pa.x + dx * t1, 0, pa.z + dz * t1};
                    emit_road_ribbon(&solid, tile, r, pa, pb, t0, t1, sa, sb, rx, rz, hw - edge_inset - 0.12f, hw - edge_inset, mark_extra, 0, 1, mark_col);
                    emit_road_ribbon(&solid, tile, r, pa, pb, t0, t1, sa, sb, rx, rz, -hw + edge_inset, -hw + edge_inset + 0.12f, mark_extra, 0, 1, mark_col);
                }
            }

            if (double_center) {
                /* Solid double centerline separating opposing 4-lane arterial carriageways (StVO Z. 295) */
                for (int si = 0; si < road_steps; ++si) {
                    float t0 = (float)si / (float)road_steps;
                    float t1 = (float)(si + 1) / (float)road_steps;
                    ds_vec3_t sa = {pa.x + dx * t0, 0, pa.z + dz * t0};
                    ds_vec3_t sb = {pa.x + dx * t1, 0, pa.z + dz * t1};
                    emit_road_ribbon(&solid, tile, r, pa, pb, t0, t1, sa, sb, rx, rz, -0.17f, -0.05f, mark_extra, 0, 1, mark_col);
                    emit_road_ribbon(&solid, tile, r, pa, pb, t0, t1, sa, sb, rx, rz,  0.05f,  0.17f, mark_extra, 0, 1, mark_col);
                }
            } else if (draw_center) {
                float pos = 0.0f;
                while (pos < seg_len) {
                    float phase = fmodf(dist_acc + pos, 6.0f);
                    if (phase < 3.0f) {
                        float d0 = pos;
                        float d1 = fminf(seg_len, pos + (3.0f - phase));
                        if (d1 - d0 > 0.25f) {
                            float t0 = d0 / seg_len;
                            float t1 = d1 / seg_len;
                            ds_vec3_t da = {pa.x + ux * d0, 0, pa.z + uz * d0};
                            ds_vec3_t db = {pa.x + ux * d1, 0, pa.z + uz * d1};
                            emit_road_ribbon(&solid, tile, r, pa, pb, t0, t1, da, db, rx, rz, -0.065f, 0.065f, mark_extra, 0, 1, mark_col);
                        }
                        pos = d1 + 3.0f;
                    } else {
                        pos += (6.0f - phase);
                    }
                }
            }

            /* Crisp German StVO lane direction arrows (Z. 297) every ~46m on tessellated urban arterials! */
            if (r->road_class <= DS_ROAD_TERTIARY && seg_len >= 3.2f && !pa_on_border && !pb_on_border) {
                const float arrow_step = 46.0f;
                int b0 = (int)floorf((dist_acc + 10.0f) / arrow_step);
                int b1 = (int)floorf((dist_acc + seg_len + 10.0f) / arrow_step);
                if (b1 > b0) {
                    float mid = seg_len * 0.5f;
                    float lane_off = oneway ? 0.0f : (has_median ? (hw * 0.56f) : (hw * 0.48f));
                    int akind = (r->road_class <= DS_ROAD_SECONDARY && (b1 % 3 == 0)) ? 1 : 0;
                    float ax = pa.x + ux * mid + rx * lane_off;
                    float az = pa.z + uz * mid + rz * lane_off;
                    emit_lane_arrow(&solid, tile, r, pa, pb, 0.5f, ax, az, ux, uz, mark_extra, akind, mark_col);
                    if (!oneway) {
                        float bx = pa.x + ux * mid - rx * lane_off;
                        float bz = pa.z + uz * mid - rz * lane_off;
                        emit_lane_arrow(&solid, tile, r, pa, pb, 0.5f, bx, bz, -ux, -uz, mark_extra, akind, mark_col);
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

    /* 3. German HVBG LoD2 / OSM buildings & pitched Satteldach/Walmdach/Pultdach roofs. */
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

    /* 6. German street furniture (Laternen, Leitpfosten, Leitplanken, Absperrgeländer, Poller). */
    for (uint32_t i = 0; i < tile->prop_count; ++i) {
        emit_prop(&solid, tile, &tile->props[i]);
    }

    /* 6b. Real OSM/GTFS Public Transit steel tram tracks + catenary masts & German Haltestellen + DFI pillars. */
    for (uint32_t i = 0; i < tile->pt_route_count; ++i) {
        const ds_dsmt_pt_route_t *rt = &tile->pt_routes[i];
        if (rt->kind == DS_PT_TRAM || (rt->flags & DS_PT_FLAG_DEDICATED_TRACK) != 0U) {
            emit_tram_track(&solid, tile, rt);
        }
    }
    for (uint32_t i = 0; i < tile->pt_stop_count; ++i) {
        emit_pt_stop(&solid, tile, &tile->pt_stops[i]);
    }

    /* 7. GPU-instanced vegetation per-species buffers (exclude any tree overlapping roads or bridges). */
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

            bool on_road = false;
            if (road_aabbs != nullptr) {
                for (uint32_t ri = 0; ri < tile->road_count && !on_road; ++ri) {
                    const ds_road_aabb_t *ab = &road_aabbs[ri];
                    float pad = ab->half_w + 2.2f;
                    if (v->x < ab->min_x - pad || v->x > ab->max_x + pad ||
                        v->z < ab->min_z - pad || v->z > ab->max_z + pad) {
                        continue;
                    }
                    const ds_dsmt_road_t *r = &tile->roads[ri];
                    if (r->pt_count < 2U) continue;
                    float pad2 = pad * pad;
                    for (uint32_t pi = 0; pi + 1U < r->pt_count; ++pi) {
                        ds_dsmt_pt3_t a = tile->road_pts[r->first_pt + pi];
                        ds_dsmt_pt3_t b = tile->road_pts[r->first_pt + pi + 1U];
                        float dx = b.x - a.x, dz = b.z - a.z;
                        float l2 = dx * dx + dz * dz;
                        float t = (l2 > 1e-4f) ? ds_clampf(((v->x - a.x) * dx + (v->z - a.z) * dz) / l2, 0.0f, 1.0f) : 0.0f;
                        float px = a.x + dx * t - v->x;
                        float pz = a.z + dz * t - v->z;
                        if (px * px + pz * pz < pad2) {
                            on_road = true;
                            break;
                        }
                    }
                }
            }
            if (on_road) continue;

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

    upload_mesh(&asphalt, &out->asphalt);
    upload_mesh(&sidewalks, &out->sidewalks);
    upload_mesh(&solid, &out->solid);
    upload_mesh(&bldg_walls, &out->bldg_walls);
    upload_mesh(&bldg_roofs, &out->bldg_roofs);
    upload_mesh(&signs, &out->signs);

    free(road_aabbs);
    free(asphalt.data);
    free(sidewalks.data);
    free(solid.data);
    free(bldg_walls.data);
    free(bldg_roofs.data);
    free(signs.data);
}

void ds_tile_gpu_destroy(ds_tile_gpu_t *gpu) {
    if (gpu == nullptr) return;
    ds_gpu_mesh_t *meshes[7] = {
        &gpu->terrain, &gpu->asphalt, &gpu->sidewalks, &gpu->solid,
        &gpu->bldg_walls, &gpu->bldg_roofs, &gpu->signs,
    };
    for (int i = 0; i < 7; ++i) {
        if (meshes[i]->vao) glDeleteVertexArrays(1, &meshes[i]->vao);
        if (meshes[i]->vbo) glDeleteBuffers(1, &meshes[i]->vbo);
        if (meshes[i]->ebo) glDeleteBuffers(1, &meshes[i]->ebo);
        *meshes[i] = (ds_gpu_mesh_t){};
    }
    for (int k = 0; k < DS_VEGT_KIND_COUNT; ++k) {
        if (gpu->vegt_vbo[k]) glDeleteBuffers(1, &gpu->vegt_vbo[k]);
        gpu->vegt_vbo[k] = 0;
        gpu->vegt_count[k] = 0;
    }
}

#endif /* __EMSCRIPTEN__ */
