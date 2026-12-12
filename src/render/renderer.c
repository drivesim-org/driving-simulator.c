/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Full 3D WebGL2 scene renderer (shadows, instanced trees, mirrors, route ribbon, 3D POIs) */

#include "render/renderer.h"

#ifdef __EMSCRIPTEN__

#include "map/traffic_lights.h"
#include "render/city_style.h"
#include "render/led_font.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    float px, py, pz;
    float nx, ny, nz;
    float u, v;
    float r, g, b, a;
} ds_rvtx_t;

typedef struct {
    float px, py, pz;
    float nx, ny, nz;
    float r, g, b, a;
} ds_inst_vtx_t;

typedef struct {
    ds_inst_vtx_t *v;
    uint16_t *idx;
    size_t vcount, vcap;
    size_t icount, icap;
} ds_proto_builder_t;

static void pb_push_v(ds_proto_builder_t *b, ds_inst_vtx_t vtx) {
    if (b->vcount >= b->vcap) {
        size_t nc = b->vcap == 0 ? 128U : b->vcap * 2U;
        ds_inst_vtx_t *nv = realloc(b->v, nc * sizeof(ds_inst_vtx_t));
        if (!nv) return;
        b->v = nv; b->vcap = nc;
    }
    b->v[b->vcount++] = vtx;
}

static void pb_push_i(ds_proto_builder_t *b, uint16_t i) {
    if (b->icount >= b->icap) {
        size_t nc = b->icap == 0 ? 256U : b->icap * 2U;
        uint16_t *ni = realloc(b->idx, nc * sizeof(uint16_t));
        if (!ni) return;
        b->idx = ni; b->icap = nc;
    }
    b->idx[b->icount++] = i;
}

/* Add a tapered cylinder / cone frustum between (cx0,y0,cz0) and (cx1,y1,cz1) for trunks, forked boughs & conifer tiers. */
static void pb_add_frustum_off(
    ds_proto_builder_t *b,
    float cx0, float y0, float cz0,
    float cx1, float y1, float cz1,
    float r0, float r1,
    int segs,
    ds_vec4_t col_bot,
    ds_vec4_t col_top
) {
    float dy = y1 - y0;
    float dr = r0 - r1;
    for (int i = 0; i < segs; ++i) {
        float a0 = (2.0f * DS_PI_F * (float)i) / (float)segs;
        float a1 = (2.0f * DS_PI_F * (float)(i + 1)) / (float)segs;
        float c0 = cosf(a0), s0 = sinf(a0);
        float c1 = cosf(a1), s1 = sinf(a1);
        float cm = cosf(0.5f * (a0 + a1)), sm = sinf(0.5f * (a0 + a1));
        ds_vec3_t n = ds_vec3_norm((ds_vec3_t){cm * dy, dr, sm * dy});

        uint16_t k = (uint16_t)b->vcount;
        pb_push_v(b, (ds_inst_vtx_t){cx0 + c0 * r0, y0, cz0 + s0 * r0, n.x, n.y, n.z, col_bot.x, col_bot.y, col_bot.z, col_bot.w});
        pb_push_v(b, (ds_inst_vtx_t){cx0 + c1 * r0, y0, cz0 + s1 * r0, n.x, n.y, n.z, col_bot.x, col_bot.y, col_bot.z, col_bot.w});
        pb_push_v(b, (ds_inst_vtx_t){cx1 + c1 * r1, y1, cz1 + s1 * r1, n.x, n.y, n.z, col_top.x, col_top.y, col_top.z, col_top.w});
        pb_push_v(b, (ds_inst_vtx_t){cx1 + c0 * r1, y1, cz1 + s0 * r1, n.x, n.y, n.z, col_top.x, col_top.y, col_top.z, col_top.w});
        pb_push_i(b, k); pb_push_i(b, (uint16_t)(k + 2)); pb_push_i(b, (uint16_t)(k + 1));
        pb_push_i(b, k); pb_push_i(b, (uint16_t)(k + 3)); pb_push_i(b, (uint16_t)(k + 2));
    }
}

/* Add a faceted asymmetric organic foliage cluster with radial bumpiness & deep canopy AO. */
static void pb_add_crown(
    ds_proto_builder_t *b,
    ds_vec3_t c,
    float rx, float ry, float rz,
    int segs,
    float phase,
    ds_vec4_t col
) {
    const float lat[5] = {-1.0f, -0.42f, 0.14f, 0.68f, 1.0f};
    const float rad[5] = {0.0f, 0.86f, 1.0f, 0.72f, 0.0f};
    for (int r = 0; r < 4; ++r) {
        float y0 = c.y + lat[r] * ry;
        float y1 = c.y + lat[r + 1] * ry;
        float rr0 = rad[r];
        float rr1 = rad[r + 1];
        for (int i = 0; i < segs; ++i) {
            float a0 = (2.0f * DS_PI_F * (float)i) / (float)segs;
            float a1 = (2.0f * DS_PI_F * (float)(i + 1)) / (float)segs;
            /* Organic angular lobe irregularity so crowns never read as smooth spheres */
            float w0 = 1.0f + 0.12f * sinf(a0 * 3.0f + phase) + 0.07f * cosf(a0 * 5.0f - phase * 1.3f);
            float w1 = 1.0f + 0.12f * sinf(a1 * 3.0f + phase) + 0.07f * cosf(a1 * 5.0f - phase * 1.3f);

            ds_vec3_t p00 = {c.x + cosf(a0) * rx * rr0 * w0, y0, c.z + sinf(a0) * rz * rr0 * w0};
            ds_vec3_t p10 = {c.x + cosf(a1) * rx * rr0 * w1, y0, c.z + sinf(a1) * rz * rr0 * w1};
            ds_vec3_t p11 = {c.x + cosf(a1) * rx * rr1 * w1, y1, c.z + sinf(a1) * rz * rr1 * w1};
            ds_vec3_t p01 = {c.x + cosf(a0) * rx * rr1 * w0, y1, c.z + sinf(a0) * rz * rr1 * w0};

            ds_vec3_t n00 = ds_vec3_norm(ds_vec3_sub(p00, c));
            ds_vec3_t n10 = ds_vec3_norm(ds_vec3_sub(p10, c));
            ds_vec3_t n11 = ds_vec3_norm(ds_vec3_sub(p11, c));
            ds_vec3_t n01 = ds_vec3_norm(ds_vec3_sub(p01, c));

            /* Deep internal canopy AO: rich shaded undersides, sunlit upper crown tips */
            float shade0 = 0.68f + 0.38f * (lat[r] * 0.5f + 0.5f);
            float shade1 = 0.68f + 0.38f * (lat[r + 1] * 0.5f + 0.5f);
            ds_vec4_t c0 = {col.x * shade0, col.y * shade0, col.z * shade0, 1.0f};
            ds_vec4_t c1 = {col.x * shade1, col.y * shade1, col.z * shade1, 1.0f};

            uint16_t k = (uint16_t)b->vcount;
            pb_push_v(b, (ds_inst_vtx_t){p00.x, p00.y, p00.z, n00.x, n00.y, n00.z, c0.x, c0.y, c0.z, 1.0f});
            pb_push_v(b, (ds_inst_vtx_t){p10.x, p10.y, p10.z, n10.x, n10.y, n10.z, c0.x, c0.y, c0.z, 1.0f});
            pb_push_v(b, (ds_inst_vtx_t){p11.x, p11.y, p11.z, n11.x, n11.y, n11.z, c1.x, c1.y, c1.z, 1.0f});
            pb_push_v(b, (ds_inst_vtx_t){p01.x, p01.y, p01.z, n01.x, n01.y, n01.z, c1.x, c1.y, c1.z, 1.0f});
            if (rr0 > 0.01f) {
                pb_push_i(b, k); pb_push_i(b, (uint16_t)(k + 2)); pb_push_i(b, (uint16_t)(k + 1));
            }
            if (rr1 > 0.01f) {
                pb_push_i(b, k); pb_push_i(b, (uint16_t)(k + 3)); pb_push_i(b, (uint16_t)(k + 2));
            }
        }
    }
}

static void upload_vegt_proto(const ds_proto_builder_t *b, ds_vegt_proto_t *out) {
    *out = (ds_vegt_proto_t){};
    glGenVertexArrays(1, &out->vao);
    glGenBuffers(1, &out->vbo);
    glGenBuffers(1, &out->ebo);
    glBindVertexArray(out->vao);

    glBindBuffer(GL_ARRAY_BUFFER, out->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(b->vcount * sizeof(ds_inst_vtx_t)), b->v, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, out->ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(b->icount * sizeof(uint16_t)), b->idx, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_inst_vtx_t), (void *)offsetof(ds_inst_vtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_inst_vtx_t), (void *)offsetof(ds_inst_vtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(ds_inst_vtx_t), (void *)offsetof(ds_inst_vtx_t, r));
    glBindVertexArray(0);
    out->index_count = (GLsizei)b->icount;
}

static void init_vegetation_prototypes(ds_renderer_t *r) {
    ds_vec4_t bark_dark = {0.26f, 0.20f, 0.14f, 1.0f};
    ds_vec4_t bark      = {0.34f, 0.26f, 0.18f, 1.0f};
    ds_vec4_t oak_deep  = {0.18f, 0.38f, 0.16f, 1.0f};
    ds_vec4_t oak_mid   = {0.24f, 0.45f, 0.19f, 1.0f};
    ds_vec4_t oak_sun   = {0.31f, 0.52f, 0.22f, 1.0f};
    ds_vec4_t spruce_lo = {0.13f, 0.28f, 0.15f, 1.0f};
    ds_vec4_t spruce_hi = {0.19f, 0.38f, 0.19f, 1.0f};
    ds_vec4_t shrub_lo  = {0.21f, 0.39f, 0.17f, 1.0f};
    ds_vec4_t shrub_hi  = {0.29f, 0.48f, 0.21f, 1.0f};
    ds_vec4_t linden_lo = {0.21f, 0.41f, 0.18f, 1.0f};
    ds_vec4_t linden_md = {0.27f, 0.49f, 0.21f, 1.0f};
    ds_vec4_t linden_hi = {0.34f, 0.56f, 0.24f, 1.0f};

    /* 0: Hessian Broadleaf Oak / Beech (flared trunk, forked boughs & 6 asymmetric multi-lobe clusters) */
    {
        ds_proto_builder_t b = {};
        pb_add_frustum_off(&b, 0.0f, 0.0f, 0.0f, 0.04f, 1.4f, -0.02f, 0.34f, 0.22f, 6, bark_dark, bark);
        pb_add_frustum_off(&b, 0.04f, 1.4f, -0.02f, -0.05f, 3.6f, 0.06f, 0.22f, 0.13f, 6, bark, bark);
        pb_add_frustum_off(&b, 0.0f, 2.8f, 0.0f, 0.85f, 4.4f, 0.45f, 0.11f, 0.05f, 5, bark, bark_dark);
        pb_add_frustum_off(&b, 0.0f, 2.9f, 0.0f, -0.82f, 4.5f, -0.40f, 0.11f, 0.05f, 5, bark, bark_dark);
        pb_add_crown(&b, (ds_vec3_t){ 0.00f, 5.10f,  0.00f}, 2.15f, 1.95f, 2.05f, 7, 0.4f, oak_deep);
        pb_add_crown(&b, (ds_vec3_t){ 1.25f, 5.40f,  0.65f}, 1.55f, 1.45f, 1.48f, 6, 1.7f, oak_mid);
        pb_add_crown(&b, (ds_vec3_t){-1.18f, 5.20f, -0.58f}, 1.52f, 1.38f, 1.50f, 6, 3.1f, oak_mid);
        pb_add_crown(&b, (ds_vec3_t){-0.45f, 5.55f,  1.15f}, 1.35f, 1.25f, 1.30f, 6, 4.4f, oak_deep);
        pb_add_crown(&b, (ds_vec3_t){ 0.55f, 6.45f, -0.45f}, 1.48f, 1.32f, 1.42f, 6, 2.5f, oak_sun);
        pb_add_crown(&b, (ds_vec3_t){-0.25f, 6.85f,  0.22f}, 1.22f, 1.15f, 1.18f, 6, 5.2f, oak_sun);
        upload_vegt_proto(&b, &r->vegt_proto[DS_VEGT_BROADLEAF]);
        free(b.v); free(b.idx);
    }
    /* 1: Habichtswald Conifer Spruce / Pine (5 slightly offset tiered evergreen whorls) */
    {
        ds_proto_builder_t b = {};
        pb_add_frustum_off(&b, 0.0f, 0.0f, 0.0f, 0.0f, 2.4f, 0.0f, 0.25f, 0.14f, 6, bark_dark, bark);
        pb_add_frustum_off(&b,  0.00f, 1.7f,  0.00f,  0.04f, 4.3f, -0.02f, 2.15f, 0.65f, 7, spruce_lo, spruce_lo);
        pb_add_frustum_off(&b,  0.04f, 3.4f, -0.02f, -0.04f, 6.0f,  0.05f, 1.82f, 0.52f, 7, spruce_lo, spruce_hi);
        pb_add_frustum_off(&b, -0.04f, 5.1f,  0.05f,  0.03f, 7.7f, -0.03f, 1.42f, 0.36f, 7, spruce_lo, spruce_hi);
        pb_add_frustum_off(&b,  0.03f, 6.8f, -0.03f,  0.00f, 9.3f,  0.02f, 1.02f, 0.20f, 7, spruce_hi, spruce_hi);
        pb_add_frustum_off(&b,  0.00f, 8.4f,  0.02f,  0.00f, 10.7f, 0.00f, 0.58f, 0.04f, 6, spruce_hi, spruce_hi);
        upload_vegt_proto(&b, &r->vegt_proto[DS_VEGT_CONIFER]);
        free(b.v); free(b.idx);
    }
    /* 2: Roadside Hedge / Ornamental Shrub (4 irregular overlapping clusters) */
    {
        ds_proto_builder_t b = {};
        pb_add_crown(&b, (ds_vec3_t){ 0.00f, 0.68f,  0.00f}, 1.12f, 0.78f, 1.02f, 6, 0.7f, shrub_lo);
        pb_add_crown(&b, (ds_vec3_t){ 0.64f, 0.62f,  0.34f}, 0.78f, 0.64f, 0.74f, 6, 2.1f, shrub_hi);
        pb_add_crown(&b, (ds_vec3_t){-0.58f, 0.56f, -0.28f}, 0.72f, 0.58f, 0.76f, 6, 3.8f, shrub_lo);
        pb_add_crown(&b, (ds_vec3_t){ 0.12f, 0.96f, -0.18f}, 0.65f, 0.52f, 0.62f, 6, 5.0f, shrub_hi);
        upload_vegt_proto(&b, &r->vegt_proto[DS_VEGT_SHRUB]);
        free(b.v); free(b.idx);
    }
    /* 3: Baunatal Urban Avenue Linden / Maple (tall 3.6m clear trunk + forked boughs + 6-lobe natural crown) */
    {
        ds_proto_builder_t b = {};
        pb_add_frustum_off(&b, 0.0f, 0.0f, 0.0f, 0.02f, 1.5f, 0.01f, 0.24f, 0.16f, 6, bark_dark, bark);
        pb_add_frustum_off(&b, 0.02f, 1.5f, 0.01f, -0.02f, 3.7f, -0.02f, 0.16f, 0.11f, 6, bark, bark);
        pb_add_frustum_off(&b, 0.0f, 3.1f, 0.0f, 0.62f, 4.5f, 0.30f, 0.085f, 0.045f, 5, bark, bark_dark);
        pb_add_frustum_off(&b, 0.0f, 3.2f, 0.0f, -0.55f, 4.6f, -0.35f, 0.085f, 0.045f, 5, bark, bark_dark);
        pb_add_crown(&b, (ds_vec3_t){ 0.00f, 5.25f,  0.00f}, 1.58f, 1.65f, 1.52f, 7, 1.1f, linden_lo);
        pb_add_crown(&b, (ds_vec3_t){ 0.92f, 5.35f,  0.42f}, 1.18f, 1.15f, 1.12f, 6, 2.4f, linden_md);
        pb_add_crown(&b, (ds_vec3_t){-0.88f, 5.45f, -0.45f}, 1.15f, 1.22f, 1.10f, 6, 3.9f, linden_md);
        pb_add_crown(&b, (ds_vec3_t){-0.32f, 5.50f,  0.88f}, 1.05f, 1.08f, 1.04f, 6, 0.3f, linden_lo);
        pb_add_crown(&b, (ds_vec3_t){ 0.42f, 6.40f, -0.32f}, 1.18f, 1.12f, 1.14f, 6, 4.8f, linden_hi);
        pb_add_crown(&b, (ds_vec3_t){-0.18f, 6.75f,  0.18f}, 0.98f, 0.95f, 0.96f, 6, 5.7f, linden_hi);
        upload_vegt_proto(&b, &r->vegt_proto[DS_VEGT_STREET_TREE]);
        free(b.v); free(b.idx);
    }
}

static void init_ground_quad_and_poi(ds_renderer_t *r) {
    /* Distant horizon skirt plane below DEM tiles. */
    const float s = 1400.0f;
    const ds_rvtx_t gverts[6] = {
        {-s, 0.0f,  s, 0, 1, 0, 0, 0, 0.34f, 0.56f, 0.27f, 1.0f},
        { s, 0.0f,  s, 0, 1, 0, 1, 0, 0.34f, 0.56f, 0.27f, 1.0f},
        { s, 0.0f, -s, 0, 1, 0, 1, 1, 0.34f, 0.56f, 0.27f, 1.0f},
        {-s, 0.0f,  s, 0, 1, 0, 0, 0, 0.34f, 0.56f, 0.27f, 1.0f},
        { s, 0.0f, -s, 0, 1, 0, 1, 1, 0.34f, 0.56f, 0.27f, 1.0f},
        {-s, 0.0f, -s, 0, 1, 0, 0, 1, 0.34f, 0.56f, 0.27f, 1.0f},
    };
    glGenVertexArrays(1, &r->ground_vao);
    glGenBuffers(1, &r->ground_vbo);
    glBindVertexArray(r->ground_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->ground_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(gverts), gverts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, r));

    /* Unit quad facing -Z (traffic light lenses). */
    const ds_rvtx_t qverts[6] = {
        { 0.5f, -0.5f, 0.0f, 0, 0, -1, 0, 1, 1, 1, 1, 1},
        {-0.5f, -0.5f, 0.0f, 0, 0, -1, 1, 1, 1, 1, 1, 1},
        {-0.5f,  0.5f, 0.0f, 0, 0, -1, 1, 0, 1, 1, 1, 1},
        { 0.5f, -0.5f, 0.0f, 0, 0, -1, 0, 1, 1, 1, 1, 1},
        {-0.5f,  0.5f, 0.0f, 0, 0, -1, 1, 0, 1, 1, 1, 1},
        { 0.5f,  0.5f, 0.0f, 0, 0, -1, 0, 0, 1, 1, 1, 1},
    };
    glGenVertexArrays(1, &r->quad_vao);
    glGenBuffers(1, &r->quad_vbo);
    glBindVertexArray(r->quad_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->quad_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(qverts), qverts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, r));

    /* Floating 3D POI diamond octahedron beacon (8 triangles = 24 verts). */
    const ds_vec3_t top = {0, 1.25f, 0};
    const ds_vec3_t bot = {0, -1.25f, 0};
    const ds_vec3_t ring[4] = {{0.75f, 0, 0}, {0, 0, 0.75f}, {-0.75f, 0, 0}, {0, 0, -0.75f}};
    ds_rvtx_t pverts[24];
    int vi = 0;
    for (int i = 0; i < 4; ++i) {
        ds_vec3_t a = ring[i], b = ring[(i + 1) % 4];
        ds_vec3_t n_up = ds_vec3_norm(ds_vec3_cross(ds_vec3_sub(b, top), ds_vec3_sub(a, top)));
        pverts[vi++] = (ds_rvtx_t){top.x, top.y, top.z, n_up.x, n_up.y, n_up.z, 0, 0, 1, 1, 1, 1};
        pverts[vi++] = (ds_rvtx_t){b.x, b.y, b.z, n_up.x, n_up.y, n_up.z, 0, 0, 1, 1, 1, 1};
        pverts[vi++] = (ds_rvtx_t){a.x, a.y, a.z, n_up.x, n_up.y, n_up.z, 0, 0, 1, 1, 1, 1};

        ds_vec3_t n_dn = ds_vec3_norm(ds_vec3_cross(ds_vec3_sub(a, bot), ds_vec3_sub(b, bot)));
        pverts[vi++] = (ds_rvtx_t){bot.x, bot.y, bot.z, n_dn.x, n_dn.y, n_dn.z, 0, 0, 0.85f, 0.85f, 0.85f, 1};
        pverts[vi++] = (ds_rvtx_t){a.x, a.y, a.z, n_dn.x, n_dn.y, n_dn.z, 0, 0, 0.85f, 0.85f, 0.85f, 1};
        pverts[vi++] = (ds_rvtx_t){b.x, b.y, b.z, n_dn.x, n_dn.y, n_dn.z, 0, 0, 0.85f, 0.85f, 0.85f, 1};
    }
    glGenVertexArrays(1, &r->poi_vao);
    glGenBuffers(1, &r->poi_vbo);
    glBindVertexArray(r->poi_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->poi_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(pverts), pverts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, r));
    r->poi_vert_count = 24;

    /* Dynamic 3D navigation route ribbon VAO/VBO. */
    glGenVertexArrays(1, &r->route_vao);
    glGenBuffers(1, &r->route_vbo);
    glBindVertexArray(r->route_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->route_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, r));

    /* Unit XZ quad facing +Y for soft ambient-occlusion contact shadow under vehicles. */
    const ds_rvtx_t cverts[6] = {
        {-0.5f, 0.0f,  0.5f, 0, 1, 0, 0, 1, 1, 1, 1, 1},
        { 0.5f, 0.0f,  0.5f, 0, 1, 0, 1, 1, 1, 1, 1, 1},
        { 0.5f, 0.0f, -0.5f, 0, 1, 0, 1, 0, 1, 1, 1, 1},
        {-0.5f, 0.0f,  0.5f, 0, 1, 0, 0, 1, 1, 1, 1, 1},
        { 0.5f, 0.0f, -0.5f, 0, 1, 0, 1, 0, 1, 1, 1, 1},
        {-0.5f, 0.0f, -0.5f, 0, 1, 0, 0, 0, 1, 1, 1, 1},
    };
    glGenVertexArrays(1, &r->contact_vao);
    glGenBuffers(1, &r->contact_vbo);
    glBindVertexArray(r->contact_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->contact_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(cverts), cverts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, r));

    glBindVertexArray(0);
}

static void init_shadow_fbo(ds_renderer_t *r, int size) {
    if (r->shadow_fbo != 0 && r->shadow_size == size) return;
    if (r->shadow_tex != 0) glDeleteTextures(1, &r->shadow_tex);
    if (r->shadow_fbo != 0) glDeleteFramebuffers(1, &r->shadow_fbo);

    r->shadow_size = size;
    glGenTextures(1, &r->shadow_tex);
    glBindTexture(GL_TEXTURE_2D, r->shadow_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, size, size, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenFramebuffers(1, &r->shadow_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, r->shadow_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, r->shadow_tex, 0);
    GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

static void init_mirror_fbos(ds_renderer_t *r) {
    r->mirror_w = 192;
    r->mirror_h = 108;
    GLuint *texs[2] = {&r->mirror_tex_l, &r->mirror_tex_r};
    for (int i = 0; i < 2; ++i) {
        glGenTextures(1, texs[i]);
        glBindTexture(GL_TEXTURE_2D, *texs[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, r->mirror_w, r->mirror_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenRenderbuffers(1, &r->mirror_depth_rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, r->mirror_depth_rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, r->mirror_w, r->mirror_h);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    glGenFramebuffers(1, &r->mirror_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, r->mirror_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, r->mirror_tex_l, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, r->mirror_depth_rbo);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

typedef struct {
    ds_rvtx_t *data;
    size_t count;
    size_t cap;
} ds_rvb_t;

static void rvb_push(ds_rvb_t *b, ds_rvtx_t v) {
    if (b->count >= b->cap) {
        size_t nc = b->cap == 0 ? 128U : b->cap * 2U;
        ds_rvtx_t *nv = realloc(b->data, nc * sizeof(ds_rvtx_t));
        if (!nv) return;
        b->data = nv;
        b->cap = nc;
    }
    b->data[b->count++] = v;
}

static void rvb_quad(ds_rvb_t *b, ds_vec3_t p0, ds_vec3_t p1, ds_vec3_t p2, ds_vec3_t p3, ds_vec4_t col) {
    ds_vec3_t n = ds_vec3_norm(ds_vec3_cross(ds_vec3_sub(p1, p0), ds_vec3_sub(p2, p0)));
    ds_rvtx_t v0 = {p0.x, p0.y, p0.z, n.x, n.y, n.z, 0, 0, col.x, col.y, col.z, col.w};
    ds_rvtx_t v1 = {p1.x, p1.y, p1.z, n.x, n.y, n.z, 1, 0, col.x, col.y, col.z, col.w};
    ds_rvtx_t v2 = {p2.x, p2.y, p2.z, n.x, n.y, n.z, 1, 1, col.x, col.y, col.z, col.w};
    ds_rvtx_t v3 = {p3.x, p3.y, p3.z, n.x, n.y, n.z, 0, 1, col.x, col.y, col.z, col.w};
    rvb_push(b, v0); rvb_push(b, v1); rvb_push(b, v2);
    rvb_push(b, v0); rvb_push(b, v2); rvb_push(b, v3);
}

static void rvb_prism(
    ds_rvb_t *b,
    float x0, float x1, float z0, float z1, float y0,
    float tx0, float tx1, float tz0, float tz1, float y1,
    ds_vec4_t col
) {
    ds_vec3_t b00 = {x0, y0, z0}, b10 = {x1, y0, z0}, b11 = {x1, y0, z1}, b01 = {x0, y0, z1};
    ds_vec3_t t00 = {tx0, y1, tz0}, t10 = {tx1, y1, tz0}, t11 = {tx1, y1, tz1}, t01 = {tx0, y1, tz1};
    rvb_quad(b, t01, t11, t10, t00, col); /* +Y */
    rvb_quad(b, b00, b10, b11, b01, col); /* -Y */
    rvb_quad(b, b10, b00, t00, t10, col); /* -Z front */
    rvb_quad(b, b01, b11, t11, t01, col); /* +Z rear */
    rvb_quad(b, b11, b10, t10, t11, col); /* +X right */
    rvb_quad(b, b00, b01, t01, t00, col); /* -X left */
}

static void rvb_box(ds_rvb_t *b, float x0, float y0, float z0, float x1, float y1, float z1, ds_vec4_t col) {
    rvb_prism(b, x0, x1, z0, z1, y0, x0, x1, z0, z1, y1, col);
}

static void upload_rvb(const ds_rvb_t *b, GLuint *vao, GLuint *vbo, GLsizei *vcount) {
    *vao = 0; *vbo = 0; *vcount = 0;
    if (b->count == 0U) return;
    glGenVertexArrays(1, vao);
    glGenBuffers(1, vbo);
    glBindVertexArray(*vao);
    glBindBuffer(GL_ARRAY_BUFFER, *vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(b->count * sizeof(ds_rvtx_t)), b->data, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, r));
    glBindVertexArray(0);
    *vcount = (GLsizei)b->count;
}

static void init_ai_and_ped_prototypes(ds_renderer_t *r) {
    /* 1. Reusable unit box [-0.5..0.5] for lights, pedestrians & cyclists */
    {
        ds_rvb_t b = {};
        ds_vec4_t w = {1.0f, 1.0f, 1.0f, 1.0f};
        rvb_box(&b, -0.5f, -0.5f, -0.5f, 0.5f, 0.5f, 0.5f, w);
        GLsizei vc = 0;
        upload_rvb(&b, &r->box_vao, &r->box_vbo, &vc);
        free(b.data);
    }

    /* 2. Reusable 16-sided profiled wheel + dark barrel + machined outer lip + 5 distinct 3D alloy spokes (radius = 1.0) */
    {
        ds_rvb_t wb = {};
        const int segs = 16;
        const float hw = 0.34f;
        ds_vec4_t tire = {0.09f, 0.095f, 0.105f, 1.0f};
        ds_vec4_t barrel = {0.14f, 0.15f, 0.18f, 1.0f};
        ds_vec4_t rim = {0.86f, 0.89f, 0.94f, 1.0f};
        for (int i = 0; i < segs; ++i) {
            float a0 = (2.0f * DS_PI_F * (float)i) / (float)segs;
            float a1 = (2.0f * DS_PI_F * (float)(i + 1)) / (float)segs;
            float c0 = cosf(a0), s0 = sinf(a0);
            float c1 = cosf(a1), s1 = sinf(a1);
            /* Rounded tread cylinder */
            rvb_quad(&wb,
                (ds_vec3_t){-hw * 0.88f, c0, s0}, (ds_vec3_t){hw * 0.88f, c0, s0},
                (ds_vec3_t){hw * 0.88f, c1, s1}, (ds_vec3_t){-hw * 0.88f, c1, s1}, tire);
            /* Outer & inner sidewall rings + machined rim lip + recessed dark disc */
            for (int side = -1; side <= 1; side += 2) {
                float sx = (float)side * hw;
                float sh_x = (float)side * (hw * 0.88f);
                float rim_x = (float)side * (hw + 0.015f);
                float bar_x = (float)side * (hw - 0.03f);
                ds_vec3_t t0 = {sh_x, c0, s0}, t1 = {sh_x, c1, s1};
                ds_vec3_t o0 = {sx, c0 * 0.92f, s0 * 0.92f}, o1 = {sx, c1 * 0.92f, s1 * 0.92f};
                ds_vec3_t i0 = {sx, c0 * 0.66f, s0 * 0.66f}, i1 = {sx, c1 * 0.66f, s1 * 0.66f};
                ds_vec3_t r0 = {rim_x, c0 * 0.65f, s0 * 0.65f}, r1 = {rim_x, c1 * 0.65f, s1 * 0.65f};
                ds_vec3_t m0 = {rim_x, c0 * 0.56f, s0 * 0.56f}, m1 = {rim_x, c1 * 0.56f, s1 * 0.56f};
                ds_vec3_t b0 = {bar_x, c0 * 0.57f, s0 * 0.57f}, b1 = {bar_x, c1 * 0.57f, s1 * 0.57f};
                ds_vec3_t h0 = {rim_x, c0 * 0.21f, s0 * 0.21f}, h1 = {rim_x, c1 * 0.21f, s1 * 0.21f};
                ds_vec3_t ctr_b = {bar_x, 0.0f, 0.0f};
                ds_vec3_t ctr_h = {rim_x + (float)side * 0.01f, 0.0f, 0.0f};
                if (side > 0) {
                    rvb_quad(&wb, o0, t0, t1, o1, tire);
                    rvb_quad(&wb, i0, o0, o1, i1, tire);
                    rvb_quad(&wb, m0, r0, r1, m1, rim);
                    rvb_push(&wb, (ds_rvtx_t){ctr_b.x, ctr_b.y, ctr_b.z, 1, 0, 0, 0, 0, barrel.x, barrel.y, barrel.z, 1});
                    rvb_push(&wb, (ds_rvtx_t){b0.x, b0.y, b0.z, 1, 0, 0, 0, 0, barrel.x, barrel.y, barrel.z, 1});
                    rvb_push(&wb, (ds_rvtx_t){b1.x, b1.y, b1.z, 1, 0, 0, 0, 0, barrel.x, barrel.y, barrel.z, 1});
                    rvb_push(&wb, (ds_rvtx_t){ctr_h.x, ctr_h.y, ctr_h.z, 1, 0, 0, 0, 0, rim.x, rim.y, rim.z, 1});
                    rvb_push(&wb, (ds_rvtx_t){h0.x, h0.y, h0.z, 1, 0, 0, 0, 0, rim.x, rim.y, rim.z, 1});
                    rvb_push(&wb, (ds_rvtx_t){h1.x, h1.y, h1.z, 1, 0, 0, 0, 0, rim.x, rim.y, rim.z, 1});
                } else {
                    rvb_quad(&wb, t0, o0, o1, t1, tire);
                    rvb_quad(&wb, o0, i0, i1, o1, tire);
                    rvb_quad(&wb, r0, m0, m1, r1, rim);
                    rvb_push(&wb, (ds_rvtx_t){ctr_b.x, ctr_b.y, ctr_b.z, -1, 0, 0, 0, 0, barrel.x, barrel.y, barrel.z, 1});
                    rvb_push(&wb, (ds_rvtx_t){b1.x, b1.y, b1.z, -1, 0, 0, 0, 0, barrel.x, barrel.y, barrel.z, 1});
                    rvb_push(&wb, (ds_rvtx_t){b0.x, b0.y, b0.z, -1, 0, 0, 0, 0, barrel.x, barrel.y, barrel.z, 1});
                    rvb_push(&wb, (ds_rvtx_t){ctr_h.x, ctr_h.y, ctr_h.z, -1, 0, 0, 0, 0, rim.x, rim.y, rim.z, 1});
                    rvb_push(&wb, (ds_rvtx_t){h1.x, h1.y, h1.z, -1, 0, 0, 0, 0, rim.x, rim.y, rim.z, 1});
                    rvb_push(&wb, (ds_rvtx_t){h0.x, h0.y, h0.z, -1, 0, 0, 0, 0, rim.x, rim.y, rim.z, 1});
                }
            }
        }
        /* 5 distinct bright machined alloy spokes on both sides */
        for (int sp = 0; sp < 5; ++sp) {
            float a = (2.0f * DS_PI_F * (float)sp) / 5.0f;
            float ca = cosf(a), sa = sinf(a);
            float ty = -sa * 0.085f, tz = ca * 0.085f;
            for (int side = -1; side <= 1; side += 2) {
                float sx = (float)side * (hw + 0.012f);
                ds_vec3_t q0 = {sx, ca * 0.18f - ty, sa * 0.18f - tz};
                ds_vec3_t q1 = {sx, ca * 0.18f + ty, sa * 0.18f + tz};
                ds_vec3_t q2 = {sx, ca * 0.59f + ty * 0.72f, sa * 0.59f + tz * 0.72f};
                ds_vec3_t q3 = {sx, ca * 0.59f - ty * 0.72f, sa * 0.59f - tz * 0.72f};
                if (side > 0) rvb_quad(&wb, q0, q1, q2, q3, rim);
                else          rvb_quad(&wb, q1, q0, q3, q2, rim);
            }
        }
        upload_rvb(&wb, &r->ai_wheel_vao, &r->ai_wheel_vbo, &r->ai_wheel_verts);
        free(wb.data);
    }

    /* 3. Four modern sculpted European AI vehicle archetypes (VW Golf, Mercedes C/E, Mercedes GLC, Aero Van) */
    typedef struct {
        float hl, hw, gy, belt, roof;
        float cf, cr, rf, rr;
        float wr, zf, zr;
    } ai_spec_t;

    const ai_spec_t specs[DS_AI_STYLE_COUNT] = {
        /* HATCH (VW Golf Mk8.5)   */ {2.14f, 0.90f, 0.21f, 0.90f, 1.45f, -0.80f, 1.72f, -0.16f, 1.46f, 0.325f, -1.32f, 1.32f},
        /* SEDAN (Mercedes C/E)    */ {2.38f, 0.92f, 0.20f, 0.88f, 1.42f, -0.68f, 1.42f,  0.02f, 0.96f, 0.335f, -1.43f, 1.43f},
        /* SUV   (Mercedes GLC)    */ {2.34f, 0.95f, 0.27f, 1.03f, 1.63f, -0.74f, 1.78f, -0.12f, 1.50f, 0.365f, -1.42f, 1.42f},
        /* VAN   (Aero Sprinter)   */ {2.64f, 0.99f, 0.28f, 1.15f, 2.26f, -1.48f, 2.54f, -0.86f, 2.46f, 0.370f, -1.62f, 1.62f},
    };

    ds_vec4_t w_body = {1.0f, 1.0f, 1.0f, 1.0f};
    ds_vec4_t dark = {0.11f, 0.12f, 0.14f, 1.0f};
    ds_vec4_t chrome = {0.86f, 0.89f, 0.93f, 1.0f};
    ds_vec4_t glass = {0.09f, 0.15f, 0.22f, 0.60f};

    for (int st = 0; st < DS_AI_STYLE_COUNT; ++st) {
        const ai_spec_t *s = &specs[st];
        ds_ai_car_proto_t *p = &r->ai_car_proto[st];
        ds_rvb_t body = {}, trim = {}, chr = {}, gls = {};

        /* 3-tier sculpted aerodynamic lower fuselage -> flared shoulder -> crowned hood/deck */
        float mid_y = s->gy + (s->belt - s->gy) * 0.42f;
        float sh_y  = s->belt - 0.14f;
        rvb_prism(&body,
            -s->hw * 0.92f, s->hw * 0.92f, -s->hl + 0.04f, s->hl - 0.04f, s->gy,
            -s->hw * 1.00f, s->hw * 1.00f, -s->hl, s->hl, mid_y, w_body);
        rvb_prism(&body,
            -s->hw * 1.00f, s->hw * 1.00f, -s->hl, s->hl, mid_y,
            -s->hw * 0.97f, s->hw * 0.97f, -s->hl + 0.09f, s->hl - 0.06f, sh_y, w_body);
        rvb_prism(&body,
            -s->hw * 0.97f, s->hw * 0.97f, -s->hl + 0.09f, s->hl - 0.06f, sh_y,
            -s->hw * 0.89f, s->hw * 0.89f, -s->hl + 0.24f, s->hl - 0.10f, s->belt, w_body);

        if (st == DS_AI_STYLE_VAN) {
            /* Sleek European aero high-roof delivery van body */
            rvb_prism(&body,
                -s->hw * 0.90f, s->hw * 0.90f, s->cf + 0.64f, s->cr, s->belt - 0.02f,
                -s->hw * 0.80f, s->hw * 0.80f, s->rf + 0.54f, s->rr, s->roof, w_body);
            rvb_prism(&body,
                -s->hw * 0.84f, s->hw * 0.84f, s->rf, s->rf + 0.60f, s->roof - 0.11f,
                -s->hw * 0.80f, s->hw * 0.80f, s->rf + 0.04f, s->rf + 0.58f, s->roof, w_body);
            rvb_prism(&gls,
                -s->hw * 0.88f, s->hw * 0.88f, s->cf, s->cf + 0.68f, s->belt,
                -s->hw * 0.79f, s->hw * 0.79f, s->rf, s->rf + 0.56f, s->roof - 0.08f, glass);
        } else {
            /* Crowned metallic roof panel + sporty hatch spoiler / sedan lip + shark-fin antenna */
            rvb_prism(&body,
                -s->hw * 0.73f, s->hw * 0.73f, s->rf, s->rr, s->roof - 0.055f,
                -s->hw * 0.68f, s->hw * 0.68f, s->rf + 0.05f, s->rr - 0.05f, s->roof, w_body);
            rvb_prism(&body,
                -0.025f, 0.025f, s->rr - 0.26f, s->rr - 0.12f, s->roof,
                -0.010f, 0.010f, s->rr - 0.18f, s->rr - 0.13f, s->roof + 0.065f, w_body);
            if (st == DS_AI_STYLE_HATCH || st == DS_AI_STYLE_SUV) {
                rvb_prism(&body,
                    -s->hw * 0.72f, s->hw * 0.72f, s->rr - 0.04f, s->rr + 0.15f, s->roof - 0.055f,
                    -s->hw * 0.68f, s->hw * 0.68f, s->rr - 0.03f, s->rr + 0.13f, s->roof - 0.005f, w_body);
            }
            /* Sculpted greenhouse tinted glazing (raked windshield + sweeping side glass + rear glass) */
            rvb_prism(&gls,
                -s->hw * 0.86f, s->hw * 0.86f, s->cf, s->cr, s->belt - 0.01f,
                -s->hw * 0.71f, s->hw * 0.71f, s->rf, s->rr, s->roof - 0.045f, glass);
        }

        /* Sculpted lower aero splitters, modern front grille, rear diffuser, wheel-well recesses & wing mirrors */
        rvb_box(&trim, -s->hw * 0.88f, s->gy - 0.03f, -s->hl - 0.035f, s->hw * 0.88f, s->gy + 0.20f, -s->hl + 0.08f, dark);
        rvb_box(&trim, -s->hw * 0.88f, s->gy - 0.03f, s->hl - 0.08f, s->hw * 0.88f, s->gy + 0.21f, s->hl + 0.035f, dark);
        rvb_box(&trim, -s->hw * 0.50f, s->belt - 0.34f, -s->hl - 0.03f, s->hw * 0.50f, s->belt - 0.13f, -s->hl + 0.06f, dark);
        /* Sculpted painted/dark wing mirrors */
        rvb_prism(&body,
            -s->hw - 0.14f, -s->hw + 0.01f, s->cf + 0.08f, s->cf + 0.20f, s->belt + 0.03f,
            -s->hw - 0.12f, -s->hw + 0.01f, s->cf + 0.10f, s->cf + 0.19f, s->belt + 0.11f, w_body);
        rvb_prism(&body,
            s->hw - 0.01f, s->hw + 0.14f, s->cf + 0.08f, s->cf + 0.20f, s->belt + 0.03f,
            s->hw - 0.01f, s->hw + 0.12f, s->cf + 0.10f, s->cf + 0.19f, s->belt + 0.11f, w_body);

        /* Metallic chrome grille frame, exhaust finishers, window belt trim & SUV roof rails */
        rvb_box(&chr, -s->hw * 0.52f, s->belt - 0.25f, -s->hl - 0.038f, s->hw * 0.52f, s->belt - 0.21f, -s->hl + 0.03f, chrome);
        rvb_box(&chr, -s->hw * 0.68f, s->gy + 0.05f, s->hl + 0.02f, -s->hw * 0.44f, s->gy + 0.14f, s->hl + 0.055f, chrome);
        rvb_box(&chr,  s->hw * 0.44f, s->gy + 0.05f, s->hl + 0.02f,  s->hw * 0.68f, s->gy + 0.14f, s->hl + 0.055f, chrome);
        if (st == DS_AI_STYLE_SEDAN || st == DS_AI_STYLE_SUV) {
            rvb_box(&chr, -s->hw * 0.88f, s->belt - 0.005f, s->cf + 0.10f, -s->hw * 0.85f, s->belt + 0.022f, s->cr - 0.10f, chrome);
            rvb_box(&chr,  s->hw * 0.85f, s->belt - 0.005f, s->cf + 0.10f,  s->hw * 0.88f, s->belt + 0.022f, s->cr - 0.10f, chrome);
            rvb_box(&chr, -s->hw * 0.72f, s->belt - 0.08f, s->hl + 0.015f, s->hw * 0.72f, s->belt - 0.055f, s->hl + 0.042f, chrome);
        }
        if (st == DS_AI_STYLE_SUV) {
            /* Satin aluminum roof rails & brushed front/rear skid plates */
            rvb_box(&chr, -s->hw * 0.65f, s->roof + 0.01f, s->rf + 0.12f, -s->hw * 0.60f, s->roof + 0.05f, s->rr - 0.08f, chrome);
            rvb_box(&chr,  s->hw * 0.60f, s->roof + 0.01f, s->rf + 0.12f,  s->hw * 0.65f, s->roof + 0.05f, s->rr - 0.08f, chrome);
            rvb_box(&chr, -s->hw * 0.56f, s->gy - 0.02f, -s->hl - 0.04f, s->hw * 0.56f, s->gy + 0.08f, -s->hl + 0.04f, chrome);
            rvb_box(&chr, -s->hw * 0.56f, s->gy - 0.02f,  s->hl - 0.04f, s->hw * 0.56f, s->gy + 0.08f,  s->hl + 0.04f, chrome);
        }

        upload_rvb(&body, &p->body_vao, &p->body_vbo, &p->body_verts);
        upload_rvb(&trim, &p->trim_vao, &p->trim_vbo, &p->trim_verts);
        upload_rvb(&chr,  &p->chrome_vao, &p->chrome_vbo, &p->chrome_verts);
        upload_rvb(&gls,  &p->glass_vao, &p->glass_vbo, &p->glass_verts);
        free(body.data); free(trim.data); free(chr.data); free(gls.data);

        p->wheel_x = s->hw - 0.10f;
        p->wheel_y = s->wr;
        p->wheel_zf = s->zf;
        p->wheel_zr = s->zr;
        p->wheel_r = s->wr;
        p->hl_x = s->hw * 0.68f;
        p->hl_y = s->belt - 0.19f;
        p->hl_z = -s->hl - 0.025f;
        p->tl_x = s->hw * 0.68f;
        p->tl_y = s->belt - 0.15f;
        p->tl_z = s->hl + 0.025f;
        p->drl_half_w = (st == DS_AI_STYLE_HATCH) ? (s->hw * 0.80f) : (s->hw * 0.44f);
        p->has_light_bar = (st == DS_AI_STYLE_HATCH || st == DS_AI_STYLE_SUV);
    }

    /* 4. Sculpted Modern NVV Low-Floor City Bus Prototype (Citaro C2 / MAN Lion's City style; normalized X,Z in [-0.5..0.5], Y in meters) */
    {
        ds_rvb_t paint = {}, trim = {}, gls = {};
        ds_vec4_t bus_white = {0.94f, 0.96f, 0.98f, 1.0f};
        ds_vec4_t nvv_blue  = {0.06f, 0.36f, 0.74f, 1.0f};
        ds_vec4_t nvv_cyan  = {0.14f, 0.68f, 0.90f, 1.0f};
        ds_vec4_t bus_glass = {0.08f, 0.14f, 0.22f, 0.62f};

        /* Sculpted lower skirt with tapered aero front & rear bumpers */
        rvb_prism(&paint,
            -0.485f, 0.485f, -0.495f, 0.495f, 0.34f,
            -0.500f, 0.500f, -0.500f, 0.500f, 1.14f, nvv_blue);
        rvb_box(&paint, -0.504f, 1.13f, -0.492f, 0.504f, 1.25f, 0.492f, nvv_cyan);
        /* Crowned upper body shell & chamfered aero roof edges */
        rvb_prism(&paint,
            -0.496f, 0.496f, -0.488f, 0.494f, 2.48f,
            -0.445f, 0.445f, -0.466f, 0.482f, 2.92f, bus_white);
        /* Rear engine bulkhead tower */
        rvb_prism(&paint,
            -0.498f, 0.498f, 0.465f, 0.500f, 1.22f,
            -0.488f, 0.488f, 0.465f, 0.492f, 2.52f, bus_white);
        /* Streamlined aero dual-tier roof HVAC & hybrid battery fairing pod */
        rvb_prism(&paint,
            -0.36f, 0.36f, -0.34f, 0.28f, 2.90f,
            -0.30f, 0.30f, -0.28f, 0.22f, 3.16f, bus_white);

        /* Dark front smile grille, window pillars, double-door seals, rear louver & rabbit-ear mirrors */
        rvb_box(&trim, -0.32f, 0.54f, -0.505f, 0.32f, 0.96f, -0.485f, dark);
        rvb_box(&trim, -0.40f, 1.28f, 0.490f, 0.40f, 1.84f, 0.504f, dark);
        rvb_box(&trim, -0.32f, 2.92f, -0.26f, 0.32f, 3.10f, 0.20f, dark);
        const float pzs[7] = {-0.475f, -0.32f, -0.15f, 0.02f, 0.18f, 0.34f, 0.46f};
        for (int k = 0; k < 7; ++k) {
            rvb_box(&trim, -0.504f, 1.22f, pzs[k] - 0.008f, -0.470f, 2.52f, pzs[k] + 0.008f, dark);
            rvb_box(&trim,  0.470f, 1.22f, pzs[k] - 0.008f,  0.504f, 2.52f, pzs[k] + 0.008f, dark);
        }
        /* Extended rabbit-ear front transit mirrors */
        rvb_box(&trim, -0.58f, 1.92f, -0.518f, -0.52f, 2.40f, -0.502f, dark);
        rvb_box(&trim,  0.52f, 1.92f, -0.518f,  0.58f, 2.40f, -0.502f, dark);
        rvb_box(&trim, -0.55f, 2.36f, -0.512f, -0.46f, 2.42f, -0.478f, dark);
        rvb_box(&trim,  0.46f, 2.36f, -0.512f,  0.55f, 2.42f, -0.478f, dark);

        /* Wrap-around tinted panoramic glazing (raked windshield + full-length side ribbon + rear upper window) */
        rvb_prism(&gls,
            -0.485f, 0.485f, -0.498f, 0.470f, 1.24f,
            -0.476f, 0.476f, -0.482f, 0.468f, 2.50f, bus_glass);
        rvb_box(&gls, -0.42f, 1.88f, 0.488f, 0.42f, 2.44f, 0.498f, bus_glass);

        upload_rvb(&paint, &r->transit_bus_proto.paint_vao, &r->transit_bus_proto.paint_vbo, &r->transit_bus_proto.paint_verts);
        upload_rvb(&trim,  &r->transit_bus_proto.trim_vao,  &r->transit_bus_proto.trim_vbo,  &r->transit_bus_proto.trim_verts);
        upload_rvb(&gls,   &r->transit_bus_proto.glass_vao, &r->transit_bus_proto.glass_vbo, &r->transit_bus_proto.glass_verts);
        free(paint.data); free(trim.data); free(gls.data);
    }

    /* 5. Sculpted Modern Kassel KVG / RegioTram Articulated Tram Prototype (sloped aero dual-end noses, normalized X,Z in [-0.5..0.5]) */
    {
        ds_rvb_t paint = {}, trim = {}, gls = {};
        ds_vec4_t kvg_yel   = {0.98f, 0.78f, 0.08f, 1.0f};
        ds_vec4_t kvg_slate = {0.16f, 0.19f, 0.24f, 1.0f};
        ds_vec4_t roof_wht  = {0.93f, 0.95f, 0.98f, 1.0f};
        ds_vec4_t tram_gls  = {0.07f, 0.13f, 0.21f, 0.64f};

        /* Lower KVG yellow sculpted skirt with tapered dual-end aerodynamic noses */
        rvb_prism(&paint,
            -0.480f, 0.480f, -0.492f, 0.492f, 0.34f,
            -0.500f, 0.500f, -0.500f, 0.500f, 1.32f, kvg_yel);
        /* Metallic slate upper side framing & smooth sloped dual-end cab brows */
        rvb_prism(&paint,
            -0.496f, 0.496f, -0.496f, 0.496f, 2.50f,
            -0.440f, 0.440f, -0.464f, 0.464f, 2.86f, kvg_slate);
        /* Streamlined white aero roof equipment fairing (KVG Flexity / RegioTram crown) */
        rvb_prism(&paint,
            -0.435f, 0.435f, -0.455f, 0.455f, 2.84f,
            -0.375f, 0.375f, -0.430f, 0.430f, 3.06f, roof_wht);

        /* Ribbed dark articulated center bellows + twin bogie frames + steel roof rail & scissor pantograph */
        rvb_box(&trim, -0.510f, 0.42f, -0.022f, 0.510f, 2.94f, 0.022f, dark);
        rvb_box(&trim, -0.34f, 0.16f, -0.35f, 0.34f, 0.38f, -0.21f, dark);
        rvb_box(&trim, -0.34f, 0.16f,  0.21f, 0.34f, 0.38f,  0.35f, dark);
        rvb_box(&trim, -0.28f, 0.42f, -0.504f, 0.28f, 0.86f, -0.486f, dark);
        rvb_box(&trim, -0.28f, 0.42f,  0.486f, 0.28f, 0.86f,  0.504f, dark);
        /* Window structural mullions along both flanks */
        const float tpz[6] = {-0.43f, -0.28f, -0.14f, 0.14f, 0.28f, 0.43f};
        for (int k = 0; k < 6; ++k) {
            rvb_box(&trim, -0.504f, 1.30f, tpz[k] - 0.006f, -0.468f, 2.52f, tpz[k] + 0.006f, dark);
            rvb_box(&trim,  0.468f, 1.30f, tpz[k] - 0.006f,  0.504f, 2.52f, tpz[k] + 0.006f, dark);
        }

        /* Panoramic sloped dual-end cab windshields + continuous flush tinted side glass */
        rvb_prism(&gls,
            -0.488f, 0.488f, -0.496f, 0.496f, 1.30f,
            -0.468f, 0.468f, -0.474f, 0.474f, 2.52f, tram_gls);

        upload_rvb(&paint, &r->transit_tram_proto.paint_vao, &r->transit_tram_proto.paint_vbo, &r->transit_tram_proto.paint_verts);
        upload_rvb(&trim,  &r->transit_tram_proto.trim_vao,  &r->transit_tram_proto.trim_vbo,  &r->transit_tram_proto.trim_verts);
        upload_rvb(&gls,   &r->transit_tram_proto.glass_vao, &r->transit_tram_proto.glass_vbo, &r->transit_tram_proto.glass_verts);
        free(paint.data); free(trim.data); free(gls.data);
    }

    /* 6. Dynamic 3D weather precipitation VAO/VBO (rain streaks & snow flakes) */
    glGenVertexArrays(1, &r->precip_vao);
    glGenBuffers(1, &r->precip_vbo);
    glBindVertexArray(r->precip_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->precip_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, r));
    glBindVertexArray(0);
}

static void init_led_atlas(ds_renderer_t *r) {
    glGenTextures(1, &r->led_atlas_tex);
    glBindTexture(GL_TEXTURE_2D, r->led_atlas_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    uint8_t *blank = calloc((size_t)DS_LED_ATLAS_W * (size_t)DS_LED_ATLAS_H * 4U, 1U);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, DS_LED_ATLAS_W, DS_LED_ATLAS_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, blank);
    free(blank);

    glGenTextures(1, &r->dfi_atlas_tex);
    glBindTexture(GL_TEXTURE_2D, r->dfi_atlas_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    uint8_t *dfi_blank = calloc((size_t)DS_DFI_SLOT_W * (size_t)DS_DFI_ATLAS_H * 4U, 1U);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, DS_DFI_SLOT_W, DS_DFI_ATLAS_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, dfi_blank);
    free(dfi_blank);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenVertexArrays(1, &r->led_quad_vao);
    glGenBuffers(1, &r->led_quad_vbo);
    glBindVertexArray(r->led_quad_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->led_quad_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, r));
    glBindVertexArray(0);
}

static void update_transit_led_atlas(ds_renderer_t *r, const ds_transit_t *tr) {
    if (r == nullptr || tr == nullptr || r->led_atlas_tex == 0) return;
    static uint8_t front_buf[DS_LED_FRONT_W * DS_LED_SLOT_H * 4];
    static uint8_t rear_buf[DS_LED_REAR_W * DS_LED_SLOT_H * 4];
    bool bound = false;

    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        const ds_transit_veh_t *v = &tr->vehs[i];
        if (!v->active) continue;
        char key[64];
        snprintf(key, sizeof(key), "%u|%s|%s", (unsigned)v->kind, v->line_ref, v->destination);
        if (strcmp(r->led_cache_key[i], key) == 0) continue;

        memcpy(r->led_cache_key[i], key, sizeof(r->led_cache_key[i]));
        bool is_tram = (v->kind == DS_TRANSIT_TRAM);
        ds_led_rasterize_front(v->line_ref, v->destination, is_tram, front_buf, DS_LED_FRONT_W, DS_LED_SLOT_H);
        ds_led_rasterize_rear(v->line_ref, is_tram, rear_buf, DS_LED_REAR_W, DS_LED_SLOT_H);

        if (!bound) {
            glBindTexture(GL_TEXTURE_2D, r->led_atlas_tex);
            bound = true;
        }
        int y_off = i * DS_LED_SLOT_H;
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y_off, DS_LED_FRONT_W, DS_LED_SLOT_H, GL_RGBA, GL_UNSIGNED_BYTE, front_buf);
        glTexSubImage2D(GL_TEXTURE_2D, 0, DS_LED_FRONT_W, y_off, DS_LED_REAR_W, DS_LED_SLOT_H, GL_RGBA, GL_UNSIGNED_BYTE, rear_buf);
    }
    if (bound) {
        glBindTexture(GL_TEXTURE_2D, 0);
    }
}

ds_result_t ds_renderer_init(ds_renderer_t *r) {
    if (r == nullptr) return DS_ERR_INVALID_ARG;
    *r = (ds_renderer_t){};
    ds_result_t res = ds_shaders_init(&r->shaders);
    if (res != DS_OK) return res;
    ds_hud_init(&r->hud);
    init_ground_quad_and_poi(r);
    init_vegetation_prototypes(r);
    init_ai_and_ped_prototypes(r);
    init_led_atlas(r);
    init_shadow_fbo(r, 1024);
    init_mirror_fbos(r);
    r->initialized = true;
    return DS_OK;
}

void ds_renderer_set_signs_atlas(ds_renderer_t *r, const uint8_t *png_bytes, size_t len) {
    if (r == nullptr || png_bytes == nullptr || len == 0) return;
    if (r->signs_atlas_tex != 0) glDeleteTextures(1, &r->signs_atlas_tex);
    r->signs_atlas_tex = ds_gl_texture_from_png(png_bytes, len, false);
}

void ds_renderer_set_facade_tex(ds_renderer_t *r, const uint8_t *png_bytes, size_t len) {
    if (r == nullptr || png_bytes == nullptr || len == 0) return;
    if (r->facade_tex != 0) glDeleteTextures(1, &r->facade_tex);
    r->facade_tex = ds_gl_texture_from_png(png_bytes, len, true);
}

void ds_renderer_set_roof_tex(ds_renderer_t *r, const uint8_t *png_bytes, size_t len) {
    if (r == nullptr || png_bytes == nullptr || len == 0) return;
    if (r->roof_tex != 0) glDeleteTextures(1, &r->roof_tex);
    r->roof_tex = ds_gl_texture_from_png(png_bytes, len, true);
}

ds_result_t ds_renderer_set_vehicle_glb(ds_renderer_t *r, const uint8_t *glb_bytes, size_t len) {
    if (r == nullptr || glb_bytes == nullptr || len == 0) return DS_ERR_INVALID_ARG;
    return ds_glb_load_memory(glb_bytes, len, &r->vehicle_model);
}

static ds_mat4_t vehicle_world_matrix(const ds_vehicle_state_t *veh) {
    ds_mat4_t m = ds_mat4_translate(veh->pos);
    m = ds_mat4_mul(m, ds_mat4_rotate_y(veh->yaw_rad));
    m = ds_mat4_mul(m, ds_mat4_rotate_x(veh->pitch_rad));
    m = ds_mat4_mul(m, ds_mat4_rotate_z(veh->roll_rad));
    return m;
}

static void draw_vehicle(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *vdef,
    const ds_settings_t *settings,
    const ds_weather_state_t *weather,
    ds_camera_mode_t cam_mode
) {
    if (!r->vehicle_model.loaded) return;
    const ds_shaders_t *sh = &r->shaders;

    ds_mat4_t car_world = vehicle_world_matrix(veh);
    bool left_blink = ds_vehicle_lights_left_lit(&veh->lights);
    bool right_blink = ds_vehicle_lights_right_lit(&veh->lights);
    float cockpit_alpha = (settings != nullptr) ? ds_clampf(settings->cockpit_opacity, 0.25f, 1.0f) : 1.0f;

    /* 1. Soft ground contact shadow directly beneath the chassis & 4 tires (exterior cameras). */
    if (cam_mode != DS_CAM_COCKPIT && r->contact_vao != 0) {
        float cw = (vdef != nullptr && vdef->width_m > 0.5f) ? (vdef->width_m * 1.24f) : 2.25f;
        float cl = (vdef != nullptr && vdef->length_m > 1.0f) ? (vdef->length_m * 1.16f) : 5.10f;
        ds_mat4_t cmat = ds_mat4_mul(
            car_world,
            ds_mat4_mul(ds_mat4_translate((ds_vec3_t){0.0f, 0.025f, 0.0f}), ds_mat4_scale((ds_vec3_t){cw, 1.0f, cl}))
        );
        ds_mat4_t cmvp = ds_mat4_mul(cam->vp, cmat);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-2.0f, -2.0f);

        glUniform1i(sh->u_asphalt_mode, 4);
        glUniform1i(sh->u_use_tex, 0);
        glUniform1i(sh->u_alpha_cutout, 0);
        glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
        glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, cmat.m);
        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, cmvp.m);

        glBindVertexArray(r->contact_vao);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glDisable(GL_POLYGON_OFFSET_FILL);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    /* 2. Two-pass automotive metallic clearcoat PBR (pass 0: opaque body/wheels/interior, pass 1: tinted glass). */
    glUniform1i(sh->u_asphalt_mode, 3);
    glUniform1i(sh->u_alpha_cutout, 0);

    for (int pass = 0; pass < 2; ++pass) {
        bool glass_pass = (pass == 1);
        if (glass_pass && cam_mode == DS_CAM_COCKPIT) continue;
        if (glass_pass) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
        }

        for (size_t ni = 0; ni < r->vehicle_model.node_count; ++ni) {
            const ds_glb_node_t *node = &r->vehicle_model.nodes[ni];

            if (cam_mode == DS_CAM_COCKPIT) {
                if (node->role != DS_NODE_STEERING_WHEEL && node->role != DS_NODE_COCKPIT_INTERIOR) continue;
            } else {
                if (node->role == DS_NODE_COCKPIT_INTERIOR) continue;
            }

            bool has_pass_prim = false;
            for (size_t pi = 0; pi < node->prim_count; ++pi) {
                if (node->prims[pi].is_transparent == glass_pass) {
                    has_pass_prim = true;
                    break;
                }
            }
            if (!has_pass_prim) continue;

            ds_mat4_t local = ds_mat4_translate(node->translation);
            if (node->role == DS_NODE_WHEEL_FL || node->role == DS_NODE_WHEEL_FR) {
                local = ds_mat4_mul(local, ds_mat4_rotate_y(veh->steer_angle_rad));
                local = ds_mat4_mul(local, ds_mat4_rotate_x(veh->wheel_roll_rad));
            } else if (node->role == DS_NODE_WHEEL_RL || node->role == DS_NODE_WHEEL_RR) {
                local = ds_mat4_mul(local, ds_mat4_rotate_x(veh->wheel_roll_rad));
            } else if (node->role == DS_NODE_STEERING_WHEEL) {
                local = ds_mat4_mul(local, ds_mat4_rotate_z(veh->steer_angle_rad * 2.8f));
            }

            ds_vec3_t emissive = {0.0f, 0.0f, 0.0f};
            if (node->role == DS_NODE_HEADLIGHT_L || node->role == DS_NODE_HEADLIGHT_R) {
                if (veh->lights.high_beam) emissive = (ds_vec3_t){1.4f, 1.38f, 1.25f};
                else if (veh->lights.low_beam) emissive = (ds_vec3_t){0.9f, 0.88f, 0.78f};
            } else if (node->role == DS_NODE_TAILLIGHT_L || node->role == DS_NODE_TAILLIGHT_R) {
                if (veh->lights.brake_lights) emissive = (ds_vec3_t){1.25f, 0.06f, 0.04f};
                else if (veh->lights.low_beam) emissive = (ds_vec3_t){0.45f, 0.03f, 0.02f};
            } else if (node->role == DS_NODE_BLINKER_FL || node->role == DS_NODE_BLINKER_RL) {
                if (left_blink) emissive = (ds_vec3_t){1.35f, 0.65f, 0.0f};
            } else if (node->role == DS_NODE_BLINKER_FR || node->role == DS_NODE_BLINKER_RR) {
                if (right_blink) emissive = (ds_vec3_t){1.35f, 0.65f, 0.0f};
            }

            bool cockpit_blend = (!glass_pass && cam_mode == DS_CAM_COCKPIT && cockpit_alpha < 0.99f);
            if (cockpit_blend) {
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            }

            ds_mat4_t model = ds_mat4_mul(car_world, local);
            ds_mat4_t mvp = ds_mat4_mul(cam->vp, model);
            glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, model.m);
            glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
            glUniform3f(sh->u_emissive, emissive.x, emissive.y, emissive.z);
            glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, cockpit_blend ? cockpit_alpha : 1.0f);

            for (size_t pi = 0; pi < node->prim_count; ++pi) {
                const ds_glb_prim_t *dp = &node->prims[pi];
                if (dp->is_transparent != glass_pass) continue;
                glUniform2f(sh->u_pbr_params, dp->metallic, dp->roughness);
                if (dp->has_texture && dp->texture != 0) {
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, dp->texture);
                    glUniform1i(sh->u_use_tex, 1);
                    glUniform1i(sh->u_tex, 0);
                } else {
                    glUniform1i(sh->u_use_tex, 0);
                }
                glBindVertexArray(dp->vao);
                glDrawElements(GL_TRIANGLES, dp->index_count, GL_UNSIGNED_INT, nullptr);
            }
            if (cockpit_blend) glDisable(GL_BLEND);
        }

        if (glass_pass) {
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
    }

    /* 3. Animated Cockpit windshield wipers during rain/snow */
    if (cam_mode == DS_CAM_COCKPIT && weather != nullptr && weather->precip_intensity > 0.08f && r->box_vao != 0) {
        glBindVertexArray(r->box_vao);
        glUniform1i(sh->u_asphalt_mode, 0);
        glUniform1i(sh->u_use_tex, 0);
        glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
        glUniform4f(sh->u_tint, 0.08f, 0.09f, 0.11f, 1.0f);
        const float px[2] = {-0.38f, 0.22f};
        for (int w = 0; w < 2; ++w) {
            ds_mat4_t wm = ds_mat4_mul(car_world, ds_mat4_translate((ds_vec3_t){px[w], 0.90f, -0.96f}));
            wm = ds_mat4_mul(wm, ds_mat4_rotate_x(0.46f)); /* Tilt back along windshield rake */
            wm = ds_mat4_mul(wm, ds_mat4_rotate_z(weather->wiper_angle_rad));
            wm = ds_mat4_mul(wm, ds_mat4_translate((ds_vec3_t){0.0f, 0.24f, 0.0f}));
            wm = ds_mat4_mul(wm, ds_mat4_scale((ds_vec3_t){0.022f, 0.48f, 0.018f}));
            ds_mat4_t wmvp = ds_mat4_mul(cam->vp, wm);
            glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, wm.m);
            glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, wmvp.m);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }
    }

    glBindVertexArray(0);
    glUniform1i(sh->u_asphalt_mode, 0);
    glUniform2f(sh->u_pbr_params, 0.0f, 0.55f);
    glUniform1i(sh->u_use_tex, 0);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
}

static void draw_traffic_light_lenses(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_tile_data_t *tile,
    ds_vec3_t tile_off,
    ds_vec3_t tile_scale,
    const ds_country_profile_t *country,
    double sim_time_s
) {
    if (tile->tlight_count == 0) return;
    const ds_shaders_t *sh = &r->shaders;

    glBindVertexArray(r->quad_vao);
    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 0);

    static const float LENS_Y[3] = {3.88f, 3.55f, 3.22f};

    for (uint32_t i = 0; i < tile->tlight_count; ++i) {
        const ds_dsmt_tlight_t *t = &tile->tlights[i];
        float wx = t->x * tile_scale.x + tile_off.x;
        float wz = t->z * tile_scale.z + tile_off.z;
        if (fabsf(wx - cam->eye.x) > 240.0f || fabsf(wz - cam->eye.z) > 240.0f) continue;

        float dem = ds_tile_sample_elev(tile, t->x, t->z, nullptr, nullptr);
        float gy = (t->y > dem + 0.35f) ? t->y : dem;
        ds_signal_aspect_t aspect = ds_traffic_light_aspect(country, t->intersection_id, t->phase_group, sim_time_s);
        bool red_on = (aspect == DS_SIGNAL_RED || aspect == DS_SIGNAL_RED_YELLOW);
        bool yel_on = (aspect == DS_SIGNAL_YELLOW || aspect == DS_SIGNAL_RED_YELLOW);
        bool grn_on = (aspect == DS_SIGNAL_GREEN);

        float nx = sinf(t->yaw_rad);
        float nz = -cosf(t->yaw_rad);
        float lens_yaw = -t->yaw_rad;

        const bool on[3] = {red_on, yel_on, grn_on};
        const ds_vec3_t on_col[3] = {
            {1.15f, 0.12f, 0.08f},
            {1.15f, 0.85f, 0.05f},
            {0.10f, 1.05f, 0.32f},
        };
        const ds_vec3_t off_col[3] = {
            {0.18f, 0.04f, 0.04f},
            {0.18f, 0.14f, 0.03f},
            {0.03f, 0.16f, 0.06f},
        };

        for (int li = 0; li < 3; ++li) {
            ds_vec3_t lpos = {wx + nx * 0.355f, gy + LENS_Y[li], wz + nz * 0.355f};
            ds_mat4_t model = ds_mat4_mul(
                ds_mat4_translate(lpos),
                ds_mat4_mul(ds_mat4_rotate_y(lens_yaw), ds_mat4_scale((ds_vec3_t){0.24f, 0.24f, 1.0f}))
            );
            ds_mat4_t mvp = ds_mat4_mul(cam->vp, model);
            glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, model.m);
            glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
            if (on[li]) {
                glUniform4f(sh->u_tint, 0.1f, 0.1f, 0.1f, 1.0f);
                glUniform3f(sh->u_emissive, on_col[li].x, on_col[li].y, on_col[li].z);
            } else {
                glUniform4f(sh->u_tint, off_col[li].x, off_col[li].y, off_col[li].z, 1.0f);
                glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
            }
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    }
    glBindVertexArray(0);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
}

static void draw_poi_beacons(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_tile_data_t *tile,
    ds_vec3_t tile_off,
    ds_vec3_t tile_scale,
    uint16_t filter_mask,
    double sim_time_s
) {
    bool show_transit_poi = (filter_mask & DS_POI_MASK_TRANSIT) != 0U && tile->pt_stop_count > 0U;
    if ((tile->poi_count == 0U && !show_transit_poi) || filter_mask == 0U) return;
    static const ds_vec3_t POI_COL[DS_POI_CAT_COUNT] = {
        {0.96f, 0.45f, 0.08f}, /* FUEL: orange */
        {0.16f, 0.62f, 0.96f}, /* SHOP: sky blue */
        {0.95f, 0.78f, 0.10f}, /* SCHOOL: amber */
        {0.16f, 0.78f, 0.36f}, /* SPORTS: emerald */
        {0.14f, 0.38f, 0.94f}, /* PARKING: P-blue */
        {0.92f, 0.18f, 0.24f}, /* HEALTH: medical red */
        {0.84f, 0.32f, 0.56f}, /* FOOD: rose */
        {0.46f, 0.52f, 0.64f}, /* GOV: slate */
        {0.64f, 0.34f, 0.92f}, /* LANDMARK: violet */
    };

    const ds_shaders_t *sh = &r->shaders;
    glBindVertexArray(r->poi_vao);
    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 0);

    float spin = (float)fmod(sim_time_s * 1.4, DS_PI * 2.0);
    float bob = sinf((float)sim_time_s * 2.4f) * 0.35f;

    for (uint32_t i = 0; i < tile->poi_count; ++i) {
        const ds_dsmt_poi_t *p = &tile->pois[i];
        uint8_t cat = (uint8_t)p->category;
        if (cat >= DS_POI_CAT_COUNT || (filter_mask & (1U << cat)) == 0U) continue;
        float wx = p->x * tile_scale.x + tile_off.x;
        float wz = p->z * tile_scale.z + tile_off.z;
        float dx = wx - cam->eye.x, dz = wz - cam->eye.z;
        if (dx * dx + dz * dz > 260.0f * 260.0f) continue;

        float gy = ds_tile_sample_elev(tile, p->x, p->z, nullptr, nullptr);
        ds_vec3_t pos = {wx, gy + 14.5f + bob, wz};
        ds_mat4_t model = ds_mat4_mul(ds_mat4_translate(pos), ds_mat4_rotate_y(spin));
        ds_mat4_t mvp = ds_mat4_mul(cam->vp, model);
        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, model.m);
        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
        ds_vec3_t col = POI_COL[cat];
        glUniform4f(sh->u_tint, col.x, col.y, col.z, 1.0f);
        glUniform3f(sh->u_emissive, col.x * 0.45f, col.y * 0.45f, col.z * 0.45f);
        glDrawArrays(GL_TRIANGLES, 0, r->poi_vert_count);
    }

    if (show_transit_poi) {
        ds_vec3_t pt_col = {0.96f, 0.80f, 0.10f}; /* German Haltestelle yellow-gold beacon */
        for (uint32_t i = 0; i < tile->pt_stop_count; ++i) {
            const ds_dsmt_pt_stop_t *st = &tile->pt_stops[i];
            float wx = st->x * tile_scale.x + tile_off.x;
            float wz = st->z * tile_scale.z + tile_off.z;
            float dx = wx - cam->eye.x, dz = wz - cam->eye.z;
            if (dx * dx + dz * dz > 220.0f * 220.0f) continue;

            float gy = ds_tile_sample_elev(tile, st->x, st->z, nullptr, nullptr);
            ds_vec3_t pos = {wx, gy + 9.2f + bob * 0.7f, wz};
            ds_mat4_t model = ds_mat4_mul(ds_mat4_translate(pos), ds_mat4_rotate_y(spin));
            ds_mat4_t mvp = ds_mat4_mul(cam->vp, model);
            glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, model.m);
            glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
            glUniform4f(sh->u_tint, pt_col.x, pt_col.y, pt_col.z, 1.0f);
            glUniform3f(sh->u_emissive, pt_col.x * 0.48f, pt_col.y * 0.48f, pt_col.z * 0.48f);
            glDrawArrays(GL_TRIANGLES, 0, r->poi_vert_count);
        }
    }

    glBindVertexArray(0);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
}

/* Glowing blue 3D Route Advisor guidance ribbon draped smoothly over road & bridge surfaces. */
static void draw_route_ribbon(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_tile_manager_t *tiles,
    const ds_route_t *route
) {
    if (route == nullptr || !route->active || route->pt_count < 2U) return;
    size_t start_i = route->progress_idx > 1U ? route->progress_idx - 1U : 0U;
    size_t end_i = route->progress_idx + 120U;
    if (end_i > route->pt_count) end_i = route->pt_count;
    if (end_i <= start_i + 1U) return;

    size_t segs = end_i - start_i - 1U;
    ds_rvtx_t *verts = malloc(segs * 6U * sizeof(ds_rvtx_t));
    if (verts == nullptr) return;

    size_t vcount = 0;
    const float hw = 0.72f;
    for (size_t i = start_i; i + 1U < end_i; ++i) {
        ds_vec3_t a = ds_geo_to_local(&tiles->world_origin, route->pts[i], 0.0f);
        ds_vec3_t b = ds_geo_to_local(&tiles->world_origin, route->pts[i + 1U], 0.0f);
        float dx = b.x - a.x, dz = b.z - a.z;
        float len = hypotf(dx, dz);
        if (len < 0.2f) continue;
        float rx = (-dz / len) * hw;
        float rz = (dx / len) * hw;
        float ya = ds_tile_mgr_sample_surface(tiles, a, 0.0f, false, nullptr, nullptr) + 0.16f;
        float yb = ds_tile_mgr_sample_surface(tiles, b, 0.0f, false, nullptr, nullptr) + 0.16f;

        ds_rvtx_t p0 = {a.x - rx, ya, a.z - rz, 0, 1, 0, 0, 0, 0.14f, 0.56f, 1.0f, 0.82f};
        ds_rvtx_t p1 = {a.x + rx, ya, a.z + rz, 0, 1, 0, 1, 0, 0.14f, 0.56f, 1.0f, 0.82f};
        ds_rvtx_t p2 = {b.x + rx, yb, b.z + rz, 0, 1, 0, 1, 1, 0.14f, 0.56f, 1.0f, 0.82f};
        ds_rvtx_t p3 = {b.x - rx, yb, b.z - rz, 0, 1, 0, 0, 1, 0.14f, 0.56f, 1.0f, 0.82f};
        verts[vcount++] = p0; verts[vcount++] = p1; verts[vcount++] = p2;
        verts[vcount++] = p0; verts[vcount++] = p2; verts[vcount++] = p3;
    }

    if (vcount > 0) {
        const ds_shaders_t *sh = &r->shaders;
        ds_mat4_t ident = ds_mat4_identity();
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_CULL_FACE);
        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, ident.m);
        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, cam->vp.m);
        glUniform1i(sh->u_use_tex, 0);
        glUniform1i(sh->u_asphalt_mode, 0);
        glUniform3f(sh->u_emissive, 0.15f, 0.45f, 0.95f);
        glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);

        glBindVertexArray(r->route_vao);
        glBindBuffer(GL_ARRAY_BUFFER, r->route_vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vcount * sizeof(ds_rvtx_t)), verts, GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)vcount);
        glBindVertexArray(0);
        glEnable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    }
    free(verts);
}

static bool tile_is_visible(
    const ds_camera_t *cam,
    const ds_tile_slot_t *slot,
    ds_vec3_t off,
    ds_vec3_t sc,
    float max_dist
) {
    float min_x = off.x + slot->data.header.min_x * sc.x;
    float max_x = off.x + slot->data.header.max_x * sc.x;
    float min_z = off.z + slot->data.header.min_z * sc.z;
    float max_z = off.z + slot->data.header.max_z * sc.z;

    float cx = ds_clampf(cam->eye.x, min_x, max_x);
    float cz = ds_clampf(cam->eye.z, min_z, max_z);
    float dx = cam->eye.x - cx;
    float dz = cam->eye.z - cz;
    if (dx * dx + dz * dz > max_dist * max_dist) return false;

    /* Behind-camera half-space cull using tile horizontal bounding sphere. */
    float mid_x = 0.5f * (min_x + max_x);
    float mid_z = 0.5f * (min_z + max_z);
    float rad = hypotf(0.5f * (max_x - min_x), 0.5f * (max_z - min_z)) + 45.0f;
    float fx = cam->target.x - cam->eye.x;
    float fz = cam->target.z - cam->eye.z;
    float fl = hypotf(fx, fz);
    if (fl > 1e-3f) {
        float dot = ((mid_x - cam->eye.x) * fx + (mid_z - cam->eye.z) * fz) / fl;
        if (dot < -rad) return false;
    }
    return true;
}

static void draw_instanced_vegetation(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_sun_state_t *sun,
    const ds_tile_manager_t *tiles,
    const ds_mat4_t *light_vp,
    float fog_density,
    float wetness,
    float snow_cover,
    bool shadows_on,
    float vegt_ratio
) {
    const ds_shaders_t *sh = &r->shaders;
    glUseProgram(sh->inst_prog);
    glUniformMatrix4fv(sh->inst_u_vp, 1, GL_FALSE, cam->vp.m);
    glUniformMatrix4fv(sh->inst_u_light_vp, 1, GL_FALSE, light_vp->m);
    glUniform3f(sh->inst_u_sun_dir, sun->direction.x, sun->direction.y, sun->direction.z);
    glUniform3f(sh->inst_u_sun_color, sun->sun_color.x, sun->sun_color.y, sun->sun_color.z);
    glUniform3f(sh->inst_u_ambient, sun->ambient_color.x, sun->ambient_color.y, sun->ambient_color.z);
    glUniform3f(sh->inst_u_fog_color, sun->sky_horizon_color.x, sun->sky_horizon_color.y, sun->sky_horizon_color.z);
    glUniform1f(sh->inst_u_fog_density, fog_density);
    glUniform3f(sh->inst_u_cam_pos, cam->eye.x, cam->eye.y, cam->eye.z);
    glUniform1i(sh->inst_u_shadows_on, shadows_on ? 1 : 0);
    glUniform2f(sh->inst_u_weather_params, wetness, snow_cover);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, r->shadow_tex);
    glUniform1i(sh->inst_u_shadow_map, 1);

    for (int k = 0; k < DS_VEGT_KIND_COUNT; ++k) {
        const ds_vegt_proto_t *proto = &r->vegt_proto[k];
        if (proto->vao == 0 || proto->index_count == 0) continue;
        glBindVertexArray(proto->vao);

        for (int si = 0; si < DS_TILE_CACHE_SLOTS; ++si) {
            const ds_tile_slot_t *slot = &tiles->slots[si];
            if (slot->state != DS_TILE_READY) continue;
            GLsizei cnt = slot->gpu.vegt_count[k];
            if (cnt <= 0 || slot->gpu.vegt_vbo[k] == 0) continue;

            ds_vec3_t off = ds_tile_mgr_slot_offset(tiles, slot);
            ds_vec3_t sc = ds_tile_mgr_slot_scale(tiles, slot);
            if (!tile_is_visible(cam, slot, off, sc, 460.0f)) continue;

            GLsizei draw_cnt = (GLsizei)((float)cnt * vegt_ratio);
            if (draw_cnt < 1) draw_cnt = 1;
            if (draw_cnt > cnt) draw_cnt = cnt;

            glUniform3f(sh->inst_u_tile_off, off.x, off.y, off.z);

            glBindBuffer(GL_ARRAY_BUFFER, slot->gpu.vegt_vbo[k]);
            glEnableVertexAttribArray(4);
            glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(ds_vegt_inst_t), (void *)offsetof(ds_vegt_inst_t, x));
            glVertexAttribDivisor(4, 1);
            glEnableVertexAttribArray(5);
            glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, sizeof(ds_vegt_inst_t), (void *)offsetof(ds_vegt_inst_t, yaw));
            glVertexAttribDivisor(5, 1);

            glDrawElementsInstanced(GL_TRIANGLES, proto->index_count, GL_UNSIGNED_SHORT, nullptr, draw_cnt);
        }
    }
    glBindVertexArray(0);
}

static ds_mat4_t render_shadow_pass(
    ds_renderer_t *r,
    const ds_sun_state_t *sun,
    const ds_tile_manager_t *tiles,
    const ds_vehicle_state_t *veh,
    ds_vec3_t focus_pos,
    int shadow_size
) {
    init_shadow_fbo(r, shadow_size);

    ds_vec3_t ldir = ds_vec3_norm(sun->direction);
    if (ldir.y < 0.18f) ldir = ds_vec3_norm((ds_vec3_t){ldir.x, 0.18f, ldir.z});
    /* Snap shadow focus to 2m texel grid to avoid shadow swimming. */
    ds_vec3_t center = {floorf(focus_pos.x * 0.5f) * 2.0f, focus_pos.y, floorf(focus_pos.z * 0.5f) * 2.0f};
    ds_vec3_t eye = ds_vec3_add(center, ds_vec3_scale(ldir, 160.0f));
    ds_mat4_t lview = ds_mat4_look_at(eye, center, (ds_vec3_t){0, 1, 0});
    float extent = 105.0f;
    ds_mat4_t lproj = ds_mat4_ortho(-extent, extent, -extent, extent, 10.0f, 340.0f);
    ds_mat4_t light_vp = ds_mat4_mul(lproj, lview);

    glBindFramebuffer(GL_FRAMEBUFFER, r->shadow_fbo);
    glViewport(0, 0, r->shadow_size, r->shadow_size);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT); /* Peter-panning reduction on shadow casters */

    const ds_shaders_t *sh = &r->shaders;
    glUseProgram(sh->shadow_prog);

    if (tiles != nullptr) {
        for (int si = 0; si < DS_TILE_CACHE_SLOTS; ++si) {
            const ds_tile_slot_t *slot = &tiles->slots[si];
            if (slot->state != DS_TILE_READY) continue;
            ds_vec3_t off = ds_tile_mgr_slot_offset(tiles, slot);
            ds_vec3_t sc = ds_tile_mgr_slot_scale(tiles, slot);
            if (off.x + slot->data.header.max_x * sc.x < focus_pos.x - 115.0f ||
                off.x + slot->data.header.min_x * sc.x > focus_pos.x + 115.0f ||
                off.z + slot->data.header.max_z * sc.z < focus_pos.z - 115.0f ||
                off.z + slot->data.header.min_z * sc.z > focus_pos.z + 115.0f) {
                continue;
            }

            ds_mat4_t model = ds_mat4_mul(ds_mat4_translate(off), ds_mat4_scale(sc));
            ds_mat4_t mvp = ds_mat4_mul(light_vp, model);
            glUniformMatrix4fv(sh->shadow_u_mvp, 1, GL_FALSE, mvp.m);

            if (slot->gpu.bldg_walls.vert_count > 0) {
                glBindVertexArray(slot->gpu.bldg_walls.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.bldg_walls.vert_count);
            }
            if (slot->gpu.bldg_roofs.vert_count > 0) {
                glBindVertexArray(slot->gpu.bldg_roofs.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.bldg_roofs.vert_count);
            }
        }
    }

    if (veh != nullptr && r->vehicle_model.loaded) {
        ds_mat4_t car_w = vehicle_world_matrix(veh);
        for (size_t ni = 0; ni < r->vehicle_model.node_count; ++ni) {
            const ds_glb_node_t *node = &r->vehicle_model.nodes[ni];
            if (node->role == DS_NODE_COCKPIT_INTERIOR) continue;
            ds_mat4_t mvp = ds_mat4_mul(light_vp, ds_mat4_mul(car_w, ds_mat4_translate(node->translation)));
            glUniformMatrix4fv(sh->shadow_u_mvp, 1, GL_FALSE, mvp.m);
            for (size_t pi = 0; pi < node->prim_count; ++pi) {
                glBindVertexArray(node->prims[pi].vao);
                glDrawElements(GL_TRIANGLES, node->prims[pi].index_count, GL_UNSIGNED_INT, nullptr);
            }
        }
    }

    /* Instanced trees casting shadows (culled tightly to shadow frustum tiles). */
    if (tiles != nullptr) {
        glUseProgram(sh->inst_shadow_prog);
        glUniformMatrix4fv(sh->inst_shadow_u_vp, 1, GL_FALSE, light_vp.m);
        for (int k = 0; k < DS_VEGT_KIND_COUNT; ++k) {
            const ds_vegt_proto_t *proto = &r->vegt_proto[k];
            if (proto->vao == 0 || proto->index_count == 0) continue;
            glBindVertexArray(proto->vao);
            for (int si = 0; si < DS_TILE_CACHE_SLOTS; ++si) {
                const ds_tile_slot_t *slot = &tiles->slots[si];
                if (slot->state != DS_TILE_READY || slot->gpu.vegt_count[k] <= 0) continue;
                ds_vec3_t off = ds_tile_mgr_slot_offset(tiles, slot);
                if (off.x + slot->data.header.max_x < focus_pos.x - 115.0f ||
                    off.x + slot->data.header.min_x > focus_pos.x + 115.0f ||
                    off.z + slot->data.header.max_z < focus_pos.z - 115.0f ||
                    off.z + slot->data.header.min_z > focus_pos.z + 115.0f) {
                    continue;
                }
                glUniform3f(sh->inst_shadow_u_tile_off, off.x, off.y, off.z);
                glBindBuffer(GL_ARRAY_BUFFER, slot->gpu.vegt_vbo[k]);
                glEnableVertexAttribArray(4);
                glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(ds_vegt_inst_t), (void *)offsetof(ds_vegt_inst_t, x));
                glVertexAttribDivisor(4, 1);
                glEnableVertexAttribArray(5);
                glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, sizeof(ds_vegt_inst_t), (void *)offsetof(ds_vegt_inst_t, yaw));
                glVertexAttribDivisor(5, 1);
                glDrawElementsInstanced(GL_TRIANGLES, proto->index_count, GL_UNSIGNED_SHORT, nullptr, slot->gpu.vegt_count[k]);
            }
        }
    }

    glCullFace(GL_BACK);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return light_vp;
}

static void draw_box_part(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    ds_mat4_t parent,
    ds_vec3_t offset,
    float rot_x,
    ds_vec3_t scale,
    ds_vec4_t tint,
    ds_vec3_t emissive
) {
    const ds_shaders_t *sh = &r->shaders;
    ds_mat4_t m = ds_mat4_mul(parent, ds_mat4_translate(offset));
    if (fabsf(rot_x) > 1e-4f) m = ds_mat4_mul(m, ds_mat4_rotate_x(rot_x));
    m = ds_mat4_mul(m, ds_mat4_scale(scale));
    ds_mat4_t mvp = ds_mat4_mul(cam->vp, m);
    glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, m.m);
    glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
    glUniform4f(sh->u_tint, tint.x, tint.y, tint.z, tint.w);
    glUniform3f(sh->u_emissive, emissive.x, emissive.y, emissive.z);
    glDrawArrays(GL_TRIANGLES, 0, 36);
}

static void draw_ai_traffic(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_ai_traffic_t *traffic,
    double sim_time_s,
    bool is_mirror_pass
) {
    if (traffic == nullptr || traffic->active_count == 0U) return;
    const ds_shaders_t *sh = &r->shaders;
    float max_d2 = is_mirror_pass ? (160.0f * 160.0f) : (235.0f * 235.0f);
    bool blink_phase = fmod(sim_time_s, 0.72) < 0.36;

    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);

    for (int i = 0; i < DS_AI_MAX_VEHICLES; ++i) {
        const ds_ai_vehicle_t *c = &traffic->cars[i];
        if (!c->active) continue;
        float dx = c->pos.x - cam->eye.x;
        float dz = c->pos.z - cam->eye.z;
        float d2 = dx * dx + dz * dz;
        if (d2 > max_d2) continue;

        const ds_ai_car_proto_t *p = &r->ai_car_proto[c->style % DS_AI_STYLE_COUNT];
        ds_mat4_t car_w = ds_mat4_translate(c->pos);
        car_w = ds_mat4_mul(car_w, ds_mat4_rotate_y(c->yaw_rad));
        car_w = ds_mat4_mul(car_w, ds_mat4_rotate_x(c->pitch_rad));
        car_w = ds_mat4_mul(car_w, ds_mat4_rotate_z(c->roll_rad));

        /* 1. Soft AO ground contact shadow beneath AI vehicle */
        if (!is_mirror_pass && r->contact_vao != 0 && d2 < 140.0f * 140.0f) {
            ds_mat4_t cm = ds_mat4_mul(
                car_w,
                ds_mat4_mul(
                    ds_mat4_translate((ds_vec3_t){0.0f, 0.024f, 0.0f}),
                    ds_mat4_scale((ds_vec3_t){c->width_m * 1.20f, 1.0f, c->length_m * 1.14f})
                )
            );
            ds_mat4_t cmvp = ds_mat4_mul(cam->vp, cm);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(-2.0f, -2.0f);
            glUniform1i(sh->u_asphalt_mode, 4);
            glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
            glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
            glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, cm.m);
            glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, cmvp.m);
            glBindVertexArray(r->contact_vao);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glDisable(GL_POLYGON_OFFSET_FILL);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }

        /* 2. Glossy metallic clearcoat body + satin chrome trim + dark aerodynamic trim */
        ds_vec3_t paint = ds_ai_palette_color(c->color_idx);
        ds_mat4_t mvp = ds_mat4_mul(cam->vp, car_w);
        glUniform1i(sh->u_asphalt_mode, 3);
        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, car_w.m);
        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
        glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);

        glUniform2f(sh->u_pbr_params, 0.76f, 0.16f);
        glUniform4f(sh->u_tint, paint.x, paint.y, paint.z, 1.0f);
        glBindVertexArray(p->body_vao);
        glDrawArrays(GL_TRIANGLES, 0, p->body_verts);

        glUniform2f(sh->u_pbr_params, 0.14f, 0.56f);
        glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
        glBindVertexArray(p->trim_vao);
        glDrawArrays(GL_TRIANGLES, 0, p->trim_verts);

        if (p->chrome_vao != 0 && p->chrome_verts > 0) {
            glUniform2f(sh->u_pbr_params, 0.92f, 0.14f);
            glBindVertexArray(p->chrome_vao);
            glDrawArrays(GL_TRIANGLES, 0, p->chrome_verts);
        }

        /* 3. Spinning 5-spoke alloy wheels + steering front wheels */
        if (r->ai_wheel_vao != 0 && d2 < 165.0f * 165.0f) {
            glBindVertexArray(r->ai_wheel_vao);
            glUniform2f(sh->u_pbr_params, 0.52f, 0.36f);
            const float wx[4] = {-p->wheel_x, p->wheel_x, -p->wheel_x, p->wheel_x};
            const float wz[4] = {p->wheel_zf, p->wheel_zf, p->wheel_zr, p->wheel_zr};
            for (int w = 0; w < 4; ++w) {
                ds_mat4_t wm = ds_mat4_mul(car_w, ds_mat4_translate((ds_vec3_t){wx[w], p->wheel_y, wz[w]}));
                if (w < 2 && fabsf(c->steer_rad) > 0.01f) wm = ds_mat4_mul(wm, ds_mat4_rotate_y(c->steer_rad));
                wm = ds_mat4_mul(wm, ds_mat4_rotate_x(c->wheel_roll_rad));
                wm = ds_mat4_mul(wm, ds_mat4_scale((ds_vec3_t){p->wheel_r, p->wheel_r, p->wheel_r}));
                ds_mat4_t wmvp = ds_mat4_mul(cam->vp, wm);
                glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, wm.m);
                glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, wmvp.m);
                glDrawArrays(GL_TRIANGLES, 0, r->ai_wheel_verts);
            }
        }

        /* 4. Dynamic modern LED headlights, bright DRL light bar, wrap-around LED tailbar & amber turn blinkers */
        if (r->box_vao != 0 && d2 < 185.0f * 185.0f) {
            glBindVertexArray(r->box_vao);
            glUniform1i(sh->u_asphalt_mode, 0);
            ds_vec3_t hl_em = c->headlights_on ? (ds_vec3_t){1.35f, 1.32f, 1.15f} : (ds_vec3_t){0.42f, 0.44f, 0.50f};
            ds_vec4_t hl_col = {0.96f, 0.98f, 1.0f, 1.0f};
            draw_box_part(r, cam, car_w, (ds_vec3_t){-p->hl_x, p->hl_y, p->hl_z}, 0.0f, (ds_vec3_t){0.36f, 0.11f, 0.06f}, hl_col, hl_em);
            draw_box_part(r, cam, car_w, (ds_vec3_t){ p->hl_x, p->hl_y, p->hl_z}, 0.0f, (ds_vec3_t){0.36f, 0.11f, 0.06f}, hl_col, hl_em);
            /* Always-on modern German daytime running LED strip (VW full-width light bar / Mercedes brow) */
            ds_vec3_t drl_em = {0.95f, 0.98f, 1.05f};
            if (p->drl_half_w > 0.55f) {
                draw_box_part(r, cam, car_w, (ds_vec3_t){0.0f, p->hl_y + 0.048f, p->hl_z - 0.012f}, 0.0f, (ds_vec3_t){p->drl_half_w * 2.0f, 0.028f, 0.04f}, hl_col, drl_em);
            } else {
                draw_box_part(r, cam, car_w, (ds_vec3_t){-p->hl_x, p->hl_y + 0.052f, p->hl_z - 0.012f}, 0.0f, (ds_vec3_t){0.34f, 0.026f, 0.04f}, hl_col, drl_em);
                draw_box_part(r, cam, car_w, (ds_vec3_t){ p->hl_x, p->hl_y + 0.052f, p->hl_z - 0.012f}, 0.0f, (ds_vec3_t){0.34f, 0.026f, 0.04f}, hl_col, drl_em);
            }

            ds_vec3_t tl_em = c->braking ? (ds_vec3_t){1.45f, 0.08f, 0.05f}
                                         : (c->headlights_on ? (ds_vec3_t){0.55f, 0.03f, 0.02f} : (ds_vec3_t){0.18f, 0.015f, 0.015f});
            ds_vec4_t tl_col = {0.86f, 0.07f, 0.07f, 1.0f};
            draw_box_part(r, cam, car_w, (ds_vec3_t){-p->tl_x, p->tl_y, p->tl_z}, 0.0f, (ds_vec3_t){0.38f, 0.11f, 0.06f}, tl_col, tl_em);
            draw_box_part(r, cam, car_w, (ds_vec3_t){ p->tl_x, p->tl_y, p->tl_z}, 0.0f, (ds_vec3_t){0.38f, 0.11f, 0.06f}, tl_col, tl_em);
            if (p->has_light_bar) {
                /* Continuous modern horizontal red LED tailbar linking left & right clusters */
                draw_box_part(r, cam, car_w, (ds_vec3_t){0.0f, p->tl_y, p->tl_z + 0.008f}, 0.0f, (ds_vec3_t){p->tl_x * 2.0f, 0.042f, 0.04f}, tl_col, tl_em);
            }

            if (blink_phase && (c->blinker_left || c->blinker_right)) {
                float sx = c->blinker_left ? -1.0f : 1.0f;
                ds_vec4_t amb = {0.98f, 0.62f, 0.04f, 1.0f};
                ds_vec3_t amb_em = {1.35f, 0.68f, 0.0f};
                draw_box_part(r, cam, car_w, (ds_vec3_t){sx * (p->hl_x + 0.18f), p->hl_y, p->hl_z}, 0.0f, (ds_vec3_t){0.13f, 0.10f, 0.07f}, amb, amb_em);
                draw_box_part(r, cam, car_w, (ds_vec3_t){sx * (p->tl_x + 0.18f), p->tl_y, p->tl_z}, 0.0f, (ds_vec3_t){0.13f, 0.10f, 0.07f}, amb, amb_em);
            }
        }

        /* 5. Semi-transparent tinted greenhouse glass */
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glUniform1i(sh->u_asphalt_mode, 3);
        glUniform2f(sh->u_pbr_params, 0.22f, 0.06f);
        glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
        glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, car_w.m);
        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
        glBindVertexArray(p->glass_vao);
        glDrawArrays(GL_TRIANGLES, 0, p->glass_verts);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    glBindVertexArray(0);
    glUniform1i(sh->u_asphalt_mode, 0);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
}

static void draw_pedestrians(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_pedestrians_t *peds
) {
    if (peds == nullptr || peds->active_count == 0U || r->box_vao == 0) return;
    const ds_shaders_t *sh = &r->shaders;

    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 0);

    ds_vec4_t skin = {0.90f, 0.74f, 0.62f, 1.0f};
    ds_vec4_t hair = {0.18f, 0.14f, 0.11f, 1.0f};
    ds_vec4_t pants = {0.16f, 0.20f, 0.28f, 1.0f};
    ds_vec4_t bike_frame = {0.22f, 0.26f, 0.32f, 1.0f};
    ds_vec4_t helmet = {0.94f, 0.96f, 0.98f, 1.0f};
    ds_vec3_t zero_em = {0.0f, 0.0f, 0.0f};

    for (int i = 0; i < DS_PED_MAX_AGENTS; ++i) {
        const ds_ped_agent_t *a = &peds->agents[i];
        if (!a->active) continue;
        float dx = a->pos.x - cam->eye.x;
        float dz = a->pos.z - cam->eye.z;
        if (dx * dx + dz * dz > 125.0f * 125.0f) continue;

        ds_mat4_t base = ds_mat4_mul(ds_mat4_translate(a->pos), ds_mat4_rotate_y(a->yaw_rad));
        ds_vec3_t jc = ds_ped_jacket_color(a->jacket_idx);
        ds_vec4_t jacket = {jc.x, jc.y, jc.z, 1.0f};

        if (a->role == DS_PED_CYCLIST) {
            /* Two spinning slim bicycle wheels */
            if (r->ai_wheel_vao != 0) {
                glBindVertexArray(r->ai_wheel_vao);
                glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
                glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
                const float wzs[2] = {-0.54f, 0.54f};
                for (int w = 0; w < 2; ++w) {
                    ds_mat4_t wm = ds_mat4_mul(base, ds_mat4_translate((ds_vec3_t){0.0f, 0.34f, wzs[w]}));
                    wm = ds_mat4_mul(wm, ds_mat4_rotate_x(-a->phase_rad));
                    wm = ds_mat4_mul(wm, ds_mat4_scale((ds_vec3_t){0.14f, 0.34f, 0.34f}));
                    ds_mat4_t wmvp = ds_mat4_mul(cam->vp, wm);
                    glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, wm.m);
                    glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, wmvp.m);
                    glDrawArrays(GL_TRIANGLES, 0, r->ai_wheel_verts);
                }
            }
            glBindVertexArray(r->box_vao);
            /* Bicycle frame, fork, handlebar & seated helmeted cyclist */
            draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 0.64f, 0.0f}, 0.0f, (ds_vec3_t){0.06f, 0.06f, 1.02f}, bike_frame, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 0.96f, -0.44f}, 0.0f, (ds_vec3_t){0.56f, 0.05f, 0.05f}, bike_frame, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 0.72f, -0.46f}, 0.22f, (ds_vec3_t){0.05f, 0.56f, 0.05f}, bike_frame, zero_em);
            /* Rider legs, leaning hi-vis jacket, arms & white helmet */
            float ped_s = sinf(a->phase_rad) * 0.14f;
            draw_box_part(r, cam, base, (ds_vec3_t){-0.12f, 0.66f + ped_s, 0.05f}, 0.35f, (ds_vec3_t){0.13f, 0.58f, 0.13f}, pants, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){ 0.12f, 0.66f - ped_s, 0.05f}, 0.35f, (ds_vec3_t){0.13f, 0.58f, 0.13f}, pants, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 1.18f, 0.02f}, -0.32f, (ds_vec3_t){0.36f, 0.52f, 0.22f}, jacket, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 1.54f, -0.10f}, 0.0f, (ds_vec3_t){0.21f, 0.21f, 0.21f}, skin, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 1.64f, -0.10f}, 0.0f, (ds_vec3_t){0.24f, 0.11f, 0.26f}, helmet, zero_em);
            /* Rear red bike reflector / tail LED */
            draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 0.66f, 0.62f}, 0.0f, (ds_vec3_t){0.06f, 0.08f, 0.05f}, (ds_vec4_t){0.95f, 0.10f, 0.08f, 1.0f}, (ds_vec3_t){0.9f, 0.05f, 0.04f});
        } else {
            glBindVertexArray(r->box_vao);
            float swing = (a->wait_timer > 0.0f) ? 0.0f : (sinf(a->phase_rad) * 0.44f);
            float bob = (a->wait_timer > 0.0f) ? 0.0f : (fabsf(sinf(a->phase_rad)) * 0.03f);
            /* Swinging legs */
            draw_box_part(r, cam, base, (ds_vec3_t){-0.11f, 0.42f,  sinf(swing) * 0.14f},  swing, (ds_vec3_t){0.14f, 0.78f, 0.15f}, pants, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){ 0.11f, 0.42f, -sinf(swing) * 0.14f}, -swing, (ds_vec3_t){0.14f, 0.78f, 0.15f}, pants, zero_em);
            /* Torso jacket */
            draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 1.12f + bob, 0.0f}, 0.0f, (ds_vec3_t){0.38f, 0.60f, 0.22f}, jacket, zero_em);
            /* Swinging arms */
            draw_box_part(r, cam, base, (ds_vec3_t){-0.25f, 1.08f + bob, -sinf(swing) * 0.10f}, -swing * 0.75f, (ds_vec3_t){0.11f, 0.52f, 0.11f}, jacket, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){ 0.25f, 1.08f + bob,  sinf(swing) * 0.10f},  swing * 0.75f, (ds_vec3_t){0.11f, 0.52f, 0.11f}, jacket, zero_em);
            /* Head & hair */
            draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 1.56f + bob, 0.0f}, 0.0f, (ds_vec3_t){0.22f, 0.23f, 0.22f}, skin, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 1.66f + bob, 0.02f}, 0.0f, (ds_vec3_t){0.23f, 0.09f, 0.24f}, hair, zero_em);
        }
    }

    glBindVertexArray(0);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
}

static void draw_roadworks(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_roadworks_t *rw,
    bool is_mirror_pass
) {
    if (rw == nullptr || rw->active_count == 0U || r->box_vao == 0) return;
    const ds_shaders_t *sh = &r->shaders;
    float max_d2 = is_mirror_pass ? (150.0f * 150.0f) : (230.0f * 230.0f);
    bool beacon_on = fmodf(rw->beacon_clock, 0.90f) < 0.45f;

    glBindVertexArray(r->box_vao);
    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 0);

    ds_vec4_t yellow_mark = {0.96f, 0.78f, 0.10f, 1.0f};
    ds_vec4_t red_col = {0.88f, 0.14f, 0.10f, 1.0f};
    ds_vec4_t white_col = {0.95f, 0.96f, 0.98f, 1.0f};
    ds_vec4_t dark_base = {0.14f, 0.16f, 0.19f, 1.0f};
    ds_vec4_t cone_col = {0.96f, 0.36f, 0.06f, 1.0f};
    ds_vec4_t exc_yel = {0.95f, 0.68f, 0.06f, 1.0f};
    ds_vec4_t glass = {0.18f, 0.25f, 0.34f, 1.0f};
    ds_vec4_t amber = {1.0f, 0.68f, 0.04f, 1.0f};
    ds_vec3_t amber_em = beacon_on ? (ds_vec3_t){1.45f, 0.78f, 0.04f} : (ds_vec3_t){0.18f, 0.08f, 0.0f};
    ds_vec3_t zero_em = {0.0f, 0.0f, 0.0f};

    for (int i = 0; i < DS_MAX_ROADWORKS; ++i) {
        const ds_roadwork_t *z = &rw->zones[i];
        if (!z->active) continue;
        float dx = z->center_pos.x - cam->eye.x;
        float dz = z->center_pos.z - cam->eye.z;
        if (dx * dx + dz * dz > max_d2) continue;

        /* Align local frame: -Z along z->dir, +X along z->right */
        float yaw = atan2f(-z->dir_x, -z->dir_z);
        ds_mat4_t base = ds_mat4_mul(ds_mat4_translate(z->center_pos), ds_mat4_rotate_y(yaw));
        float half_l = z->length_m * 0.5f;
        float bar_x = 0.28f;
        float curb_x = fmaxf(1.8f, z->road_half_w - 0.25f);

        /* 1. Yellow RSA 21 temporary bypass lane markings (Gelbmarkierung) */
        draw_box_part(r, cam, base, (ds_vec3_t){-0.08f, 0.055f, 0.0f}, 0.0f, (ds_vec3_t){0.18f, 0.02f, z->length_m + 14.0f}, yellow_mark, zero_em);
        draw_box_part(r, cam, base, (ds_vec3_t){-z->road_half_w + 0.35f, 0.055f, 0.0f}, 0.0f, (ds_vec3_t){0.16f, 0.02f, z->length_m + 14.0f}, yellow_mark, zero_em);

        /* 2. Red/white striped Leitbaken (Zeichen 605) with flashing amber Warnleuchten */
        int n_posts = (int)(z->length_m / 4.8f);
        if (n_posts < 4) n_posts = 4;
        if (n_posts > 8) n_posts = 8;
        for (int p = 0; p <= n_posts; ++p) {
            float t = (float)p / (float)n_posts;
            float zp = half_l - t * z->length_m;
            /* Diagonal RSA 21 entry taper on the first 2 posts */
            float xp = bar_x;
            if (p == 0) xp = curb_x * 0.85f;
            else if (p == 1) xp = bar_x + (curb_x - bar_x) * 0.42f;
            /* Weighted black base + alternating red/white beacon panel + top amber lamp */
            draw_box_part(r, cam, base, (ds_vec3_t){xp, 0.08f, zp}, 0.0f, (ds_vec3_t){0.46f, 0.16f, 0.34f}, dark_base, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){xp, 0.34f, zp}, 0.0f, (ds_vec3_t){0.26f, 0.26f, 0.08f}, red_col, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){xp, 0.60f, zp}, 0.0f, (ds_vec3_t){0.26f, 0.26f, 0.08f}, white_col, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){xp, 0.86f, zp}, 0.0f, (ds_vec3_t){0.26f, 0.26f, 0.08f}, red_col, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){xp, 1.09f, zp}, 0.0f, (ds_vec3_t){0.18f, 0.18f, 0.14f}, amber, amber_em);
        }

        /* 3. Entry & exit red/white Absperrschranken (horizontal barrier boards) + cones */
        float bar_cx = 0.5f * (bar_x + curb_x);
        float bar_w = fmaxf(1.2f, curb_x - bar_x);
        const float zends[2] = {half_l - 1.0f, -half_l + 1.0f};
        for (int e = 0; e < 2; ++e) {
            draw_box_part(r, cam, base, (ds_vec3_t){bar_cx, 0.86f, zends[e]}, 0.0f, (ds_vec3_t){bar_w, 0.26f, 0.09f}, red_col, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){bar_cx, 0.86f, zends[e] - 0.01f}, 0.0f, (ds_vec3_t){bar_w * 0.45f, 0.24f, 0.10f}, white_col, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){bar_x + 0.12f, 0.48f, zends[e]}, 0.0f, (ds_vec3_t){0.08f, 0.96f, 0.08f}, dark_base, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){curb_x - 0.12f, 0.48f, zends[e]}, 0.0f, (ds_vec3_t){0.08f, 0.96f, 0.08f}, dark_base, zero_em);
            /* Traffic cone next to barrier */
            draw_box_part(r, cam, base, (ds_vec3_t){bar_x - 0.12f, 0.26f, zends[e] + (e == 0 ? 1.4f : -1.4f)}, 0.0f, (ds_vec3_t){0.26f, 0.52f, 0.26f}, cone_col, zero_em);
        }

        /* 4. German Baustelle entrance warning mast (Zeichen 123 / 30 km/h board) */
        draw_box_part(r, cam, base, (ds_vec3_t){curb_x + 0.15f, 1.15f, half_l + 4.5f}, 0.0f, (ds_vec3_t){0.08f, 2.30f, 0.08f}, dark_base, zero_em);
        draw_box_part(r, cam, base, (ds_vec3_t){curb_x + 0.15f, 2.08f, half_l + 4.46f}, 0.0f, (ds_vec3_t){0.74f, 0.74f, 0.06f}, red_col, zero_em);
        draw_box_part(r, cam, base, (ds_vec3_t){curb_x + 0.15f, 2.08f, half_l + 4.43f}, 0.0f, (ds_vec3_t){0.56f, 0.56f, 0.07f}, white_col, zero_em);

        /* 5. Compact yellow mini-excavator (Bagger) parked inside closed work lane */
        if (!is_mirror_pass) {
            float ex = bar_cx;
            draw_box_part(r, cam, base, (ds_vec3_t){ex - 0.52f, 0.26f, 0.0f}, 0.0f, (ds_vec3_t){0.34f, 0.52f, 2.25f}, dark_base, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){ex + 0.52f, 0.26f, 0.0f}, 0.0f, (ds_vec3_t){0.34f, 0.52f, 2.25f}, dark_base, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){ex, 0.86f, 0.22f}, 0.0f, (ds_vec3_t){1.42f, 0.72f, 2.05f}, exc_yel, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){ex - 0.16f, 1.66f, 0.18f}, 0.0f, (ds_vec3_t){1.02f, 0.92f, 1.24f}, exc_yel, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){ex - 0.16f, 1.72f, 0.18f}, 0.0f, (ds_vec3_t){1.05f, 0.56f, 0.94f}, glass, zero_em);
            /* Excavator boom arm & digging bucket */
            draw_box_part(r, cam, base, (ds_vec3_t){ex + 0.25f, 1.62f, -1.35f}, -0.45f, (ds_vec3_t){0.24f, 0.26f, 2.10f}, exc_yel, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){ex + 0.25f, 1.05f, -2.42f}, 0.68f, (ds_vec3_t){0.22f, 0.24f, 1.35f}, exc_yel, zero_em);
            draw_box_part(r, cam, base, (ds_vec3_t){ex + 0.25f, 0.36f, -2.85f}, 0.0f, (ds_vec3_t){0.62f, 0.42f, 0.56f}, dark_base, zero_em);
            /* Flashing amber beacon on excavator roof */
            draw_box_part(r, cam, base, (ds_vec3_t){ex - 0.16f, 2.22f, 0.18f}, 0.0f, (ds_vec3_t){0.18f, 0.18f, 0.18f}, amber, amber_em);
        }
    }

    glBindVertexArray(0);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
}

static void draw_transit_led_board(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    ds_mat4_t vm,
    int slot,
    bool is_rear,
    float cy,
    float cz,
    float w,
    float h
) {
    if (r->led_atlas_tex == 0 || r->led_quad_vao == 0 || slot < 0 || slot >= DS_MAX_TRANSIT) return;
    const ds_shaders_t *sh = &r->shaders;

    float hw = w * 0.5f;
    float hh = h * 0.5f;
    float yb = cy - hh;
    float yt = cy + hh;

    float u0 = is_rear ? ((float)DS_LED_FRONT_W / (float)DS_LED_ATLAS_W) : 0.0f;
    float u1 = is_rear ? 1.0f : ((float)DS_LED_FRONT_W / (float)DS_LED_ATLAS_W);
    float v0 = ((float)(slot * DS_LED_SLOT_H) + 0.5f) / (float)DS_LED_ATLAS_H;
    float v1 = ((float)((slot + 1) * DS_LED_SLOT_H) - 0.5f) / (float)DS_LED_ATLAS_H;

    ds_rvtx_t q[6];
    if (!is_rear) {
        /* Front board at -Z: viewer looks along +Z so viewer's left is +X and right is -X; CCW normal = (0,0,-1) */
        q[0] = (ds_rvtx_t){ hw, yb, cz, 0, 0, -1, u0, v1, 1, 1, 1, 1};
        q[1] = (ds_rvtx_t){-hw, yb, cz, 0, 0, -1, u1, v1, 1, 1, 1, 1};
        q[2] = (ds_rvtx_t){-hw, yt, cz, 0, 0, -1, u1, v0, 1, 1, 1, 1};
        q[3] = (ds_rvtx_t){ hw, yb, cz, 0, 0, -1, u0, v1, 1, 1, 1, 1};
        q[4] = (ds_rvtx_t){-hw, yt, cz, 0, 0, -1, u1, v0, 1, 1, 1, 1};
        q[5] = (ds_rvtx_t){ hw, yt, cz, 0, 0, -1, u0, v0, 1, 1, 1, 1};
    } else {
        /* Rear board at +Z: viewer looks along -Z so viewer's left is -X and right is +X; CCW normal = (0,0,+1) */
        q[0] = (ds_rvtx_t){-hw, yb, cz, 0, 0, 1, u0, v1, 1, 1, 1, 1};
        q[1] = (ds_rvtx_t){ hw, yb, cz, 0, 0, 1, u1, v1, 1, 1, 1, 1};
        q[2] = (ds_rvtx_t){ hw, yt, cz, 0, 0, 1, u1, v0, 1, 1, 1, 1};
        q[3] = (ds_rvtx_t){-hw, yb, cz, 0, 0, 1, u0, v1, 1, 1, 1, 1};
        q[4] = (ds_rvtx_t){ hw, yt, cz, 0, 0, 1, u1, v0, 1, 1, 1, 1};
        q[5] = (ds_rvtx_t){-hw, yt, cz, 0, 0, 1, u0, v0, 1, 1, 1, 1};
    }

    ds_mat4_t mvp = ds_mat4_mul(cam->vp, vm);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->led_atlas_tex);
    glUniform1i(sh->u_use_tex, 1);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 5);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
    glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, vm.m);
    glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);

    glBindVertexArray(r->led_quad_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->led_quad_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_asphalt_mode, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindVertexArray(r->box_vao);
}

static void draw_transit(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_transit_t *tr,
    bool is_mirror_pass
) {
    if (tr == nullptr || tr->active_count == 0U || r->box_vao == 0) return;
    const ds_shaders_t *sh = &r->shaders;
    float max_d2 = is_mirror_pass ? (180.0f * 180.0f) : (320.0f * 320.0f);

    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);

    ds_vec3_t zero_em = {0.0f, 0.0f, 0.0f};
    ds_vec4_t dark = {0.12f, 0.14f, 0.18f, 1.0f};
    ds_vec4_t white = {0.95f, 0.97f, 1.00f, 1.0f};
    ds_vec4_t kvg_yel = {0.98f, 0.78f, 0.08f, 1.0f};
    ds_vec4_t led_amb = {1.0f, 0.72f, 0.12f, 1.0f};
    ds_vec4_t h_green = {0.08f, 0.56f, 0.24f, 1.0f};

    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        const ds_transit_veh_t *v = &tr->vehs[i];
        if (!v->active) continue;
        float dx = v->pos.x - cam->eye.x;
        float dz = v->pos.z - cam->eye.z;
        float d2 = dx * dx + dz * dz;
        if (d2 > max_d2) continue;

        ds_mat4_t vm = ds_mat4_translate(v->pos);
        vm = ds_mat4_mul(vm, ds_mat4_rotate_y(v->yaw_rad));
        vm = ds_mat4_mul(vm, ds_mat4_rotate_x(v->pitch_rad));
        vm = ds_mat4_mul(vm, ds_mat4_rotate_z(v->roll_rad));

        /* 1. Ground contact shadow */
        if (!is_mirror_pass && r->contact_vao != 0 && d2 < 160.0f * 160.0f) {
            ds_mat4_t cm = ds_mat4_mul(
                vm,
                ds_mat4_mul(
                    ds_mat4_translate((ds_vec3_t){0.0f, 0.025f, 0.0f}),
                    ds_mat4_scale((ds_vec3_t){v->width_m * 1.18f, 1.0f, v->length_m * 1.06f})
                )
            );
            ds_mat4_t cmvp = ds_mat4_mul(cam->vp, cm);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(-2.0f, -2.0f);
            glUniform1i(sh->u_asphalt_mode, 4);
            glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
            glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
            glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, cm.m);
            glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, cmvp.m);
            glBindVertexArray(r->contact_vao);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glDisable(GL_POLYGON_OFFSET_FILL);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }

        float hl = v->length_m * 0.5f;
        float hw = v->width_m * 0.5f;

        /* 2. Sculpted Modern Transit Prototype (Metallic Paint + Dark Trim) */
        const ds_transit_proto_t *proto = (v->kind == DS_TRANSIT_TRAM) ? &r->transit_tram_proto : &r->transit_bus_proto;
        ds_mat4_t sm = ds_mat4_mul(vm, ds_mat4_scale((ds_vec3_t){v->width_m, 1.0f, v->length_m}));
        ds_mat4_t smvp = ds_mat4_mul(cam->vp, sm);

        glUniform1i(sh->u_asphalt_mode, 3);
        glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
        glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, sm.m);
        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, smvp.m);

        if (proto->paint_vao != 0) {
            glUniform2f(sh->u_pbr_params, 0.56f, 0.18f);
            glBindVertexArray(proto->paint_vao);
            glDrawArrays(GL_TRIANGLES, 0, proto->paint_verts);
        }
        if (proto->trim_vao != 0) {
            glUniform2f(sh->u_pbr_params, 0.18f, 0.54f);
            glBindVertexArray(proto->trim_vao);
            glDrawArrays(GL_TRIANGLES, 0, proto->trim_verts);
        }

        if (v->kind == DS_TRANSIT_TRAM) {
            /* Spinning 1.435 m steel rail wheelsets resting cleanly on tram tracks */
            if (r->ai_wheel_vao != 0 && d2 < 170.0f * 170.0f) {
                glBindVertexArray(r->ai_wheel_vao);
                glUniform1i(sh->u_asphalt_mode, 3);
                glUniform2f(sh->u_pbr_params, 0.65f, 0.30f);
                glUniform4f(sh->u_tint, 0.60f, 0.64f, 0.70f, 1.0f);
                glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
                const float twz[4] = {-hl * 0.66f, -hl * 0.46f, hl * 0.46f, hl * 0.66f};
                for (int a = 0; a < 4; ++a) {
                    for (int s = -1; s <= 1; s += 2) {
                        ds_mat4_t wm = ds_mat4_mul(vm, ds_mat4_translate((ds_vec3_t){(float)s * 0.72f, 0.28f, twz[a]}));
                        wm = ds_mat4_mul(wm, ds_mat4_rotate_x(v->wheel_roll_rad * 1.7f));
                        wm = ds_mat4_mul(wm, ds_mat4_scale((ds_vec3_t){0.28f, 0.28f, 0.28f}));
                        ds_mat4_t wmvp = ds_mat4_mul(cam->vp, wm);
                        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, wm.m);
                        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, wmvp.m);
                        glDrawArrays(GL_TRIANGLES, 0, r->ai_wheel_verts);
                    }
                }
            }
            /* Rooftop scissor pantograph diamond arm */
            glBindVertexArray(r->box_vao);
            glUniform1i(sh->u_asphalt_mode, 3);
            glUniform2f(sh->u_pbr_params, 0.75f, 0.24f);
            draw_box_part(r, cam, vm, (ds_vec3_t){0.0f, 3.44f, -2.2f}, 0.45f, (ds_vec3_t){0.07f, 0.92f, 0.07f}, dark, zero_em);
            draw_box_part(r, cam, vm, (ds_vec3_t){0.0f, 3.44f, -1.6f}, -0.45f, (ds_vec3_t){0.07f, 0.92f, 0.07f}, dark, zero_em);
            draw_box_part(r, cam, vm, (ds_vec3_t){0.0f, 3.86f, -1.9f}, 0.0f, (ds_vec3_t){1.45f, 0.06f, 0.14f}, dark, zero_em);

            /* Matte dark LED housings + Glowing Front Destination & Rear Route-Number LED Matrix Displays! */
            glUniform1i(sh->u_asphalt_mode, 0);
            draw_box_part(r, cam, vm, (ds_vec3_t){0.0f, 2.58f, -hl + 0.04f}, 0.0f, (ds_vec3_t){1.96f, 0.34f, 0.10f}, dark, zero_em);
            draw_box_part(r, cam, vm, (ds_vec3_t){0.0f, 2.56f,  hl - 0.04f}, 0.0f, (ds_vec3_t){0.98f, 0.38f, 0.10f}, dark, zero_em);
            draw_transit_led_board(r, cam, vm, i, false, 2.58f, -hl - 0.015f, 1.86f, 0.28f);
            draw_transit_led_board(r, cam, vm, i, true,  2.56f,  hl + 0.015f, 0.88f, 0.32f);
        } else {
            /* Spinning heavy 5-spoke commercial bus wheels */
            if (r->ai_wheel_vao != 0 && d2 < 170.0f * 170.0f) {
                glBindVertexArray(r->ai_wheel_vao);
                glUniform1i(sh->u_asphalt_mode, 3);
                glUniform2f(sh->u_pbr_params, 0.55f, 0.34f);
                glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
                glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
                const float wx[4] = {-hw + 0.14f, hw - 0.14f, -hw + 0.14f, hw - 0.14f};
                const float wz[4] = {-hl + 2.3f, -hl + 2.3f, hl - 2.6f, hl - 2.6f};
                for (int w = 0; w < 4; ++w) {
                    ds_mat4_t wm = ds_mat4_mul(vm, ds_mat4_translate((ds_vec3_t){wx[w], 0.48f, wz[w]}));
                    wm = ds_mat4_mul(wm, ds_mat4_rotate_x(v->wheel_roll_rad));
                    wm = ds_mat4_mul(wm, ds_mat4_scale((ds_vec3_t){0.48f, 0.48f, 0.48f}));
                    ds_mat4_t wmvp = ds_mat4_mul(cam->vp, wm);
                    glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, wm.m);
                    glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, wmvp.m);
                    glDrawArrays(GL_TRIANGLES, 0, r->ai_wheel_verts);
                }
            }

            /* Matte dark LED housings + Glowing Front Destination & Rear Route-Number LED Matrix Displays! */
            glBindVertexArray(r->box_vao);
            glUniform1i(sh->u_asphalt_mode, 0);
            draw_box_part(r, cam, vm, (ds_vec3_t){0.0f, 2.64f, -hl + 0.06f}, 0.0f, (ds_vec3_t){2.04f, 0.34f, 0.10f}, dark, zero_em);
            draw_box_part(r, cam, vm, (ds_vec3_t){0.0f, 2.58f,  hl - 0.02f}, 0.0f, (ds_vec3_t){0.98f, 0.38f, 0.10f}, dark, zero_em);
            draw_transit_led_board(r, cam, vm, i, false, 2.64f, -hl + 0.005f, 1.94f, 0.28f);
            draw_transit_led_board(r, cam, vm, i, true,  2.58f,  hl + 0.035f, 0.88f, 0.32f);

            /* Fallback German "H" sign next to stopped bus only if running on legacy tiles without PTST stops */
            if (v->at_stop && !v->using_pt_route && !is_mirror_pass) {
                glBindVertexArray(r->box_vao);
                glUniform1i(sh->u_asphalt_mode, 0);
                draw_box_part(r, cam, vm, (ds_vec3_t){hw + 1.05f, 1.35f, -hl + 1.2f}, 0.0f, (ds_vec3_t){0.08f, 2.70f, 0.08f}, dark, zero_em);
                draw_box_part(r, cam, vm, (ds_vec3_t){hw + 1.05f, 2.48f, -hl + 1.2f}, 0.0f, (ds_vec3_t){0.54f, 0.54f, 0.08f}, h_green, zero_em);
                draw_box_part(r, cam, vm, (ds_vec3_t){hw + 1.05f, 2.48f, -hl + 1.2f}, 0.0f, (ds_vec3_t){0.42f, 0.42f, 0.10f}, kvg_yel, zero_em);
            }
        }

        /* 3. Modern LED DRL headlights, vertical rear LED brake clusters & StVO § 20 flashing Warnblinker */
        glBindVertexArray(r->box_vao);
        glUniform1i(sh->u_asphalt_mode, 0);
        ds_vec3_t hl_em = v->headlights ? (ds_vec3_t){1.38f, 1.34f, 1.15f} : (ds_vec3_t){0.45f, 0.48f, 0.54f};
        ds_vec3_t drl_em = {0.95f, 0.98f, 1.06f};
        draw_box_part(r, cam, vm, (ds_vec3_t){-hw + 0.36f, 0.72f, -hl - 0.015f}, 0.0f, (ds_vec3_t){0.38f, 0.16f, 0.06f}, white, hl_em);
        draw_box_part(r, cam, vm, (ds_vec3_t){ hw - 0.36f, 0.72f, -hl - 0.015f}, 0.0f, (ds_vec3_t){0.38f, 0.16f, 0.06f}, white, hl_em);
        draw_box_part(r, cam, vm, (ds_vec3_t){-hw + 0.36f, 0.83f, -hl - 0.022f}, 0.0f, (ds_vec3_t){0.40f, 0.036f, 0.05f}, white, drl_em);
        draw_box_part(r, cam, vm, (ds_vec3_t){ hw - 0.36f, 0.83f, -hl - 0.022f}, 0.0f, (ds_vec3_t){0.40f, 0.036f, 0.05f}, white, drl_em);

        ds_vec3_t tl_em = v->brake_lights ? (ds_vec3_t){1.48f, 0.08f, 0.05f} : (ds_vec3_t){0.36f, 0.02f, 0.02f};
        ds_vec4_t red_lamp = {0.88f, 0.07f, 0.07f, 1.0f};
        /* Sleek vertical Citaro / RegioTram LED rear light columns */
        draw_box_part(r, cam, vm, (ds_vec3_t){-hw + 0.22f, 1.05f, hl + 0.02f}, 0.0f, (ds_vec3_t){0.18f, 0.68f, 0.06f}, red_lamp, tl_em);
        draw_box_part(r, cam, vm, (ds_vec3_t){ hw - 0.22f, 1.05f, hl + 0.02f}, 0.0f, (ds_vec3_t){0.18f, 0.68f, 0.06f}, red_lamp, tl_em);

        if (v->hazard_blink_lit) {
            ds_vec3_t hz_em = {1.65f, 0.85f, 0.02f};
            /* Front, rear & upper-rear warning blinkers so player clearly sees StVO § 20 Warnblinker! */
            draw_box_part(r, cam, vm, (ds_vec3_t){-hw + 0.20f, 0.92f, -hl - 0.03f}, 0.0f, (ds_vec3_t){0.22f, 0.16f, 0.08f}, led_amb, hz_em);
            draw_box_part(r, cam, vm, (ds_vec3_t){ hw - 0.20f, 0.92f, -hl - 0.03f}, 0.0f, (ds_vec3_t){0.22f, 0.16f, 0.08f}, led_amb, hz_em);
            draw_box_part(r, cam, vm, (ds_vec3_t){-hw + 0.18f, 1.48f,  hl + 0.03f}, 0.0f, (ds_vec3_t){0.22f, 0.18f, 0.08f}, led_amb, hz_em);
            draw_box_part(r, cam, vm, (ds_vec3_t){ hw - 0.18f, 1.48f,  hl + 0.03f}, 0.0f, (ds_vec3_t){0.22f, 0.18f, 0.08f}, led_amb, hz_em);
            draw_box_part(r, cam, vm, (ds_vec3_t){-hw + 0.22f, 2.72f,  hl + 0.03f}, 0.0f, (ds_vec3_t){0.26f, 0.16f, 0.08f}, led_amb, hz_em);
            draw_box_part(r, cam, vm, (ds_vec3_t){ hw - 0.22f, 2.72f,  hl + 0.03f}, 0.0f, (ds_vec3_t){0.26f, 0.16f, 0.08f}, led_amb, hz_em);
        }

        /* 4. Semi-transparent tinted panoramic wrap-around transit glazing with sky reflections */
        if (proto->glass_vao != 0) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            glUniform1i(sh->u_asphalt_mode, 3);
            glUniform2f(sh->u_pbr_params, 0.22f, 0.05f);
            glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
            glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
            glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, sm.m);
            glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, smvp.m);
            glBindVertexArray(proto->glass_vao);
            glDrawArrays(GL_TRIANGLES, 0, proto->glass_verts);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
    }

    glBindVertexArray(0);
    glUniform1i(sh->u_asphalt_mode, 0);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
}

/* Renders self-illuminating NVV/KVG electronic departure displays (DFI) on both faces of
 * the nearest 12 visible Haltestelle DFI pillars within 135m, dynamically synced to timetables
 * and approaching buses/trams.
 */
static void draw_stop_dfi_displays(
    ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_tile_manager_t *tiles,
    const ds_transit_t *transit
) {
    if (r == nullptr || tiles == nullptr || transit == nullptr ||
        r->dfi_atlas_tex == 0 || r->led_quad_vao == 0) {
        return;
    }

    /* Build world view over ready tiles for live vehicle-to-stop synchronization */
    ds_world_tile_ref_t wrefs[DS_TILE_CACHE_SLOTS];
    size_t wcnt = 0U;
    for (int si = 0; si < DS_TILE_CACHE_SLOTS; ++si) {
        const ds_tile_slot_t *slot = &tiles->slots[si];
        if (slot->state != DS_TILE_READY) continue;
        wrefs[wcnt++] = (ds_world_tile_ref_t){
            .tile = &slot->data,
            .offset = ds_tile_mgr_slot_offset(tiles, slot),
            .scale = ds_tile_mgr_slot_scale(tiles, slot),
            .tile_x = slot->data.header.tile_x,
            .tile_y = slot->data.header.tile_y,
        };
    }
    if (wcnt == 0U) return;
    ds_world_view_t world = {.tiles = wrefs, .tile_count = wcnt};

    typedef struct {
        const ds_world_tile_ref_t *tref;
        uint32_t stop_idx;
        float dist_sq;
        ds_vec3_t world_pos;
        float yaw;
    } dfi_vis_t;

    dfi_vis_t vis[DS_DFI_MAX_SLOTS];
    int vis_n = 0;
    const float max_d2 = 135.0f * 135.0f;

    for (size_t wi = 0; wi < wcnt; ++wi) {
        const ds_world_tile_ref_t *tref = &wrefs[wi];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr || tile->pt_stop_count == 0U) continue;
        bool conformed = (tile->header.flags & (DSMT_FLAG_CONFORMED_DEM | DSMT_FLAG_HVBG_TERRAIN)) != 0U;

        for (uint32_t si = 0; si < tile->pt_stop_count; ++si) {
            const ds_dsmt_pt_stop_t *st = &tile->pt_stops[si];
            float fx = sinf(st->yaw_rad);
            float fz = -cosf(st->yaw_rad);
            float rx = cosf(st->yaw_rad);
            float rz = sinf(st->yaw_rad);

            float lx = st->x - fx * 1.15f + rx * 0.85f;
            float lz = st->z - fz * 1.15f + rz * 0.85f;
            float wx = lx * tref->scale.x + tref->offset.x;
            float wz = lz * tref->scale.z + tref->offset.z;
            float dx = wx - cam->eye.x;
            float dz = wz - cam->eye.z;
            float d2 = dx * dx + dz * dz;
            if (d2 > max_d2) continue;

            float gy = conformed ? st->y : ds_tile_sample_elev(tile, st->x, st->z, nullptr, nullptr);
            if (!conformed && st->y > gy + 0.35f) gy = st->y;
            float wy = gy + 2.66f + tref->offset.y;

            /* Maintain top DS_DFI_MAX_SLOTS nearest Haltestellen */
            int insert_at = vis_n;
            if (vis_n == DS_DFI_MAX_SLOTS) {
                int worst = 0;
                for (int k = 1; k < DS_DFI_MAX_SLOTS; ++k) {
                    if (vis[k].dist_sq > vis[worst].dist_sq) worst = k;
                }
                if (d2 >= vis[worst].dist_sq) continue;
                insert_at = worst;
            } else {
                vis_n++;
            }
            vis[insert_at] = (dfi_vis_t){
                .tref = tref,
                .stop_idx = si,
                .dist_sq = d2,
                .world_pos = {wx, wy, wz},
                .yaw = -st->yaw_rad,
            };
        }
    }
    if (vis_n == 0) return;

    /* 1. Lazily rasterize & upload changed DFI stop departure boards into atlas */
    static uint8_t dfi_buf[DS_DFI_SLOT_W * DS_DFI_SLOT_H * 4];
    bool tex_bound = false;

    for (int k = 0; k < vis_n; ++k) {
        ds_dfi_board_t board = {};
        ds_transit_query_stop_dfi(transit, &world, vis[k].tref->tile, vis[k].stop_idx, &board);

        char key[160];
        int pos = snprintf(
            key, sizeof(key), "%s|%02u:%02u|%u",
            board.stop_name, (unsigned)board.clock_hour, (unsigned)board.clock_min, (unsigned)board.row_count
        );
        for (uint8_t ri = 0; ri < board.row_count && pos > 0 && (size_t)pos + 4U < sizeof(key); ++ri) {
            pos += snprintf(
                key + pos, sizeof(key) - (size_t)pos, "|%s:%s:%u:%u",
                board.rows[ri].line_ref, board.rows[ri].destination,
                (unsigned)board.rows[ri].eta_min, (unsigned)board.rows[ri].kind
            );
        }

        if (strcmp(r->dfi_cache_key[k], key) != 0) {
            memcpy(r->dfi_cache_key[k], key, sizeof(r->dfi_cache_key[k]));
            ds_led_dfi_row_t lrows[DS_DFI_MAX_ROWS];
            for (uint8_t ri = 0; ri < board.row_count; ++ri) {
                lrows[ri] = (ds_led_dfi_row_t){
                    .line_ref = board.rows[ri].line_ref,
                    .destination = board.rows[ri].destination,
                    .eta_min = board.rows[ri].eta_min,
                    .is_tram = (board.rows[ri].kind == DS_PT_TRAM),
                    .live_tracked = board.rows[ri].live_tracked,
                };
            }
            ds_led_rasterize_dfi(
                board.stop_name, board.clock_hour, board.clock_min,
                lrows, (int)board.row_count,
                dfi_buf, DS_DFI_SLOT_W, DS_DFI_SLOT_H
            );
            if (!tex_bound) {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, r->dfi_atlas_tex);
                tex_bound = true;
            }
            glTexSubImage2D(
                GL_TEXTURE_2D, 0, 0, k * DS_DFI_SLOT_H,
                DS_DFI_SLOT_W, DS_DFI_SLOT_H, GL_RGBA, GL_UNSIGNED_BYTE, dfi_buf
            );
        }
    }

    /* 2. Draw double-sided emissive DFI LED quads on each visible cabinet */
    const ds_shaders_t *sh = &r->shaders;
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->dfi_atlas_tex);
    glUniform1i(sh->u_tex, 0);
    glUniform1i(sh->u_use_tex, 1);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 5);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
    glBindVertexArray(r->led_quad_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->led_quad_vbo);

    const float hw = 0.77f;
    const float hh = 0.23f;
    const float z_off = 0.088f;

    for (int k = 0; k < vis_n; ++k) {
        float v0 = ((float)(k * DS_DFI_SLOT_H) + 0.5f) / (float)DS_DFI_ATLAS_H;
        float v1 = ((float)((k + 1) * DS_DFI_SLOT_H) - 0.5f) / (float)DS_DFI_ATLAS_H;

        ds_rvtx_t q[12] = {
            /* Front face (-Z) */
            { hw, -hh, -z_off, 0, 0, -1, 0.0f, v1, 1, 1, 1, 1},
            {-hw, -hh, -z_off, 0, 0, -1, 1.0f, v1, 1, 1, 1, 1},
            {-hw,  hh, -z_off, 0, 0, -1, 1.0f, v0, 1, 1, 1, 1},
            { hw, -hh, -z_off, 0, 0, -1, 0.0f, v1, 1, 1, 1, 1},
            {-hw,  hh, -z_off, 0, 0, -1, 1.0f, v0, 1, 1, 1, 1},
            { hw,  hh, -z_off, 0, 0, -1, 0.0f, v0, 1, 1, 1, 1},
            /* Back face (+Z) */
            {-hw, -hh,  z_off, 0, 0,  1, 0.0f, v1, 1, 1, 1, 1},
            { hw, -hh,  z_off, 0, 0,  1, 1.0f, v1, 1, 1, 1, 1},
            { hw,  hh,  z_off, 0, 0,  1, 1.0f, v0, 1, 1, 1, 1},
            {-hw, -hh,  z_off, 0, 0,  1, 0.0f, v1, 1, 1, 1, 1},
            { hw,  hh,  z_off, 0, 0,  1, 1.0f, v0, 1, 1, 1, 1},
            {-hw,  hh,  z_off, 0, 0,  1, 0.0f, v0, 1, 1, 1, 1},
        };

        ds_mat4_t dm = ds_mat4_mul(ds_mat4_translate(vis[k].world_pos), ds_mat4_rotate_y(vis[k].yaw));
        ds_mat4_t mvp = ds_mat4_mul(cam->vp, dm);
        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, dm.m);
        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
        glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_DYNAMIC_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, 12);
    }

    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_asphalt_mode, 0);
}

static void draw_precipitation(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_weather_state_t *weather
) {
    if (weather == nullptr || weather->precip_intensity < 0.04f || r->precip_vao == 0) return;

    enum { DS_MAX_DROPS = 320 };
    static ds_rvtx_t verts[DS_MAX_DROPS * 6];

    int count = (int)(weather->precip_intensity * (float)DS_MAX_DROPS);
    if (count < 16) count = 16;
    if (count > DS_MAX_DROPS) count = DS_MAX_DROPS;

    bool snow = weather->precip_is_snow;
    float t = weather->precip_clock;
    float fall_spd = snow ? 2.6f : 19.5f;
    float box_xz = snow ? 26.0f : 24.0f;
    float box_y = 14.0f;

    /* Center precipitation volume slightly ahead of camera eye */
    ds_vec3_t fwd = ds_vec3_norm(ds_vec3_sub(cam->target, cam->eye));
    ds_vec3_t right = ds_vec3_norm(ds_vec3_cross(fwd, (ds_vec3_t){0, 1, 0}));
    ds_vec3_t center = {
        cam->eye.x + fwd.x * 8.0f,
        cam->eye.y + 2.5f,
        cam->eye.z + fwd.z * 8.0f,
    };

    float hw = snow ? 0.055f : 0.015f;
    float hh = snow ? 0.055f : 0.34f;
    float cr = snow ? 0.96f : 0.78f;
    float cg = snow ? 0.98f : 0.85f;
    float cb = snow ? 1.00f : 0.94f;
    float ca = (snow ? 0.82f : 0.44f) * weather->precip_intensity;

    int v = 0;
    for (int i = 0; i < count; ++i) {
        /* Deterministic golden-ratio spatial hash per particle */
        float h1 = fmodf((float)(i + 1) * 0.6180339f, 1.0f);
        float h2 = fmodf((float)(i + 1) * 0.3247179f, 1.0f);
        float h3 = fmodf((float)(i + 1) * 0.2207440f, 1.0f);

        float wx = h1 * box_xz;
        float wz = h2 * box_xz;
        if (snow) {
            wx += sinf(t * 1.4f + h3 * 12.0f) * 0.85f;
            wz += cosf(t * 1.1f + h1 * 12.0f) * 0.85f;
        }
        /* Wrap world-anchored particle smoothly into camera-centered cube */
        float rx = fmodf(wx - center.x + box_xz * 1000.5f, box_xz) - box_xz * 0.5f;
        float rz = fmodf(wz - center.z + box_xz * 1000.5f, box_xz) - box_xz * 0.5f;
        float y_off = fmodf(h3 * box_y - t * fall_spd + box_y * 1000.0f, box_y) - box_y * 0.42f;
        float px = center.x + rx;
        float py = center.y + y_off;
        float pz = center.z + rz;

        /* Skip drops immediately touching camera lens */
        float cdx = px - cam->eye.x, cdz = pz - cam->eye.z;
        if (cdx * cdx + cdz * cdz < 1.2f) continue;

        float lean = snow ? 0.0f : 0.06f;
        ds_vec3_t rvec = ds_vec3_scale(right, hw);
        ds_rvtx_t p0 = {px - rvec.x, py - hh, pz - rvec.z, 0, 1, 0, 0, 0, cr, cg, cb, ca};
        ds_rvtx_t p1 = {px + rvec.x, py - hh, pz + rvec.z, 0, 1, 0, 1, 0, cr, cg, cb, ca};
        ds_rvtx_t p2 = {px + rvec.x + lean, py + hh, pz + rvec.z, 0, 1, 0, 1, 1, cr, cg, cb, ca * 0.55f};
        ds_rvtx_t p3 = {px - rvec.x + lean, py + hh, pz - rvec.z, 0, 1, 0, 0, 1, cr, cg, cb, ca * 0.55f};
        verts[v++] = p0; verts[v++] = p1; verts[v++] = p2;
        verts[v++] = p0; verts[v++] = p2; verts[v++] = p3;
    }

    if (v <= 0) return;

    const ds_shaders_t *sh = &r->shaders;
    ds_mat4_t id = ds_mat4_identity();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 0);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
    glUniform3f(sh->u_emissive, snow ? 0.55f : 0.35f, snow ? 0.58f : 0.40f, snow ? 0.62f : 0.48f);
    glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, id.m);
    glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, cam->vp.m);

    glBindVertexArray(r->precip_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->precip_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)v * sizeof(ds_rvtx_t)), verts, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, v);
    glBindVertexArray(0);

    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

static void draw_trailer(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *vdef,
    bool is_mirror_pass
) {
    if (veh == nullptr || vdef == nullptr || !veh->trailer_active || r->box_vao == 0) return;
    const ds_shaders_t *sh = &r->shaders;

    float lt = vdef->trailer_axle_offset_m > 1.0f ? vdef->trailer_axle_offset_m : 3.35f;
    float tlen = vdef->trailer_length_m > 2.0f ? vdef->trailer_length_m : 4.20f;
    float tw = vdef->trailer_width_m > 1.2f ? vdef->trailer_width_m : 2.02f;
    float th = vdef->trailer_height_m > 1.2f ? vdef->trailer_height_m : 2.15f;
    float hw = tw * 0.5f;
    float hitch_y = (vdef->hitch_pos.y > 0.2f && vdef->hitch_pos.y < 1.2f) ? vdef->hitch_pos.y : 0.41f;
    float box_len = fmaxf(2.4f, tlen - 0.50f);
    float box_z0 = -box_len * 0.54f;
    float box_z1 = box_len * 0.46f;
    float box_zc = 0.5f * (box_z0 + box_z1);
    float tr_wr = (vdef->license_category == DS_LIC_CE || vdef->license_category == DS_LIC_LT) ? 0.44f : 0.31f;
    float box_y0 = fmaxf(0.50f, tr_wr * 1.95f);

    ds_mat4_t tm = ds_mat4_translate(veh->trailer_pos);
    tm = ds_mat4_mul(tm, ds_mat4_rotate_y(veh->trailer_yaw_rad));
    tm = ds_mat4_mul(tm, ds_mat4_rotate_x(veh->trailer_pitch_rad));
    tm = ds_mat4_mul(tm, ds_mat4_rotate_z(veh->trailer_roll_rad));

    /* 1. Soft ground contact shadow beneath tandem trailer */
    if (!is_mirror_pass && r->contact_vao != 0) {
        ds_mat4_t cm = ds_mat4_mul(
            tm,
            ds_mat4_mul(
                ds_mat4_translate((ds_vec3_t){0.0f, 0.025f, box_zc}),
                ds_mat4_scale((ds_vec3_t){tw * 1.18f, 1.0f, box_len * 1.10f})
            )
        );
        ds_mat4_t cmvp = ds_mat4_mul(cam->vp, cm);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-2.0f, -2.0f);
        glUniform1i(sh->u_use_tex, 0);
        glUniform1i(sh->u_alpha_cutout, 0);
        glUniform1i(sh->u_asphalt_mode, 4);
        glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
        glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, cm.m);
        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, cmvp.m);
        glBindVertexArray(r->contact_vao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    glBindVertexArray(r->box_vao);
    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 3);
    glUniform2f(sh->u_pbr_params, 0.35f, 0.28f);

    ds_vec3_t zero_em = {0.0f, 0.0f, 0.0f};
    bool is_agro = (vdef->license_category == DS_LIC_LT);
    ds_vec4_t box_body = is_agro ? (ds_vec4_t){0.14f, 0.48f, 0.18f, 1.0f} : (ds_vec4_t){0.92f, 0.94f, 0.97f, 1.0f};
    ds_vec4_t trim_dark = {0.14f, 0.16f, 0.20f, 1.0f};
    ds_vec4_t steel = {0.62f, 0.66f, 0.72f, 1.0f};
    ds_vec4_t accent_col = is_agro
        ? (ds_vec4_t){0.86f, 0.68f, 0.10f, 1.0f}
        : ((vdef->license_category == DS_LIC_CE) ? (ds_vec4_t){0.95f, 0.76f, 0.08f, 1.0f} : (ds_vec4_t){0.08f, 0.38f, 0.78f, 1.0f});
    ds_vec4_t red_col = {0.86f, 0.08f, 0.08f, 1.0f};
    ds_vec4_t amb_col = {0.98f, 0.58f, 0.04f, 1.0f};
    ds_vec4_t white_col = {0.96f, 0.98f, 1.00f, 1.0f};

    /* 2. Galvanized steel chassis frame & V-drawbar reaching forward to tow hitch */
    float box_h = fmaxf(0.95f, th - box_y0);
    float box_yc = box_y0 + box_h * 0.5f;

    draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, box_y0 - 0.06f, box_zc}, 0.0f, (ds_vec3_t){tw - 0.14f, 0.12f, box_len}, steel, zero_em);
    /* Steel V-drawbar + hitch coupler head + jockey wheel */
    float tongue_len = fmaxf(0.85f, lt + box_z0);
    float tongue_zc = box_z0 - tongue_len * 0.5f;
    draw_box_part(r, cam, tm, (ds_vec3_t){-0.28f, hitch_y, tongue_zc}, 0.0f, (ds_vec3_t){0.08f, 0.09f, tongue_len + 0.12f}, steel, zero_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){ 0.28f, hitch_y, tongue_zc}, 0.0f, (ds_vec3_t){0.08f, 0.09f, tongue_len + 0.12f}, steel, zero_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, hitch_y, -lt + 0.08f}, 0.0f, (ds_vec3_t){0.22f, 0.12f, 0.28f}, trim_dark, zero_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){0.14f, hitch_y + 0.06f, -lt + 0.58f}, 0.0f, (ds_vec3_t){0.06f, 0.36f, 0.06f}, steel, zero_em);

    /* 3. Modern aerodynamic trailer body + chamfered front fairing + brushed aluminum rails + EU underrun bars */
    glUniform2f(sh->u_pbr_params, 0.30f, 0.22f);
    draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, box_yc, box_zc}, 0.0f, (ds_vec3_t){tw, box_h, box_len}, box_body, zero_em);

    /* Chamfered aerodynamic front wind deflector & sculpted front nose fairing (non-agro enclosed trailers) */
    if (!is_agro) {
        draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, box_yc - 0.14f, box_z0 - 0.12f}, 0.0f, (ds_vec3_t){tw - 0.14f, box_h - 0.30f, 0.24f}, box_body, zero_em);
        draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, th - 0.16f, box_z0 - 0.08f}, 0.0f, (ds_vec3_t){tw - 0.26f, 0.22f, 0.22f}, box_body, zero_em);
        draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, th + 0.04f, box_z0 + 0.36f}, 0.0f, (ds_vec3_t){tw - 0.18f, 0.09f, 0.78f}, box_body, zero_em);
    }

    /* Brushed aluminum roof rail, lower rub rail & 4 vertical corner extrusions */
    glUniform2f(sh->u_pbr_params, 0.78f, 0.20f);
    draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, th + 0.01f, box_zc}, 0.0f, (ds_vec3_t){tw + 0.04f, 0.055f, box_len + 0.04f}, steel, zero_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, box_y0 + 0.03f, box_zc}, 0.0f, (ds_vec3_t){tw + 0.04f, 0.06f, box_len + 0.04f}, steel, zero_em);
    for (int cx = -1; cx <= 1; cx += 2) {
        for (int cz = 0; cz < 2; ++cz) {
            float px = (float)cx * (hw + 0.005f);
            float pz = (cz == 0) ? (box_z0 + 0.02f) : (box_z1 - 0.02f);
            draw_box_part(r, cam, tm, (ds_vec3_t){px, box_yc, pz}, 0.0f, (ds_vec3_t){0.055f, box_h + 0.02f, 0.06f}, steel, zero_em);
        }
    }

    /* Modern dual-stripe livery accent */
    glUniform2f(sh->u_pbr_params, 0.42f, 0.20f);
    draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, box_y0 + 0.34f, box_zc}, 0.0f, (ds_vec3_t){tw + 0.025f, 0.16f, box_len - 0.12f}, accent_col, zero_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, box_y0 + 0.49f, box_zc}, 0.0f, (ds_vec3_t){tw + 0.022f, 0.045f, box_len - 0.22f}, trim_dark, zero_em);

    /* Rear twin doors vertical seam & stainless vertical cam-lock rods + hinges */
    draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, box_yc, box_z1 + 0.01f}, 0.0f, (ds_vec3_t){0.025f, box_h - 0.08f, 0.02f}, trim_dark, zero_em);
    glUniform2f(sh->u_pbr_params, 0.84f, 0.18f);
    draw_box_part(r, cam, tm, (ds_vec3_t){-0.24f, box_yc, box_z1 + 0.028f}, 0.0f, (ds_vec3_t){0.032f, box_h - 0.24f, 0.028f}, steel, zero_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){ 0.24f, box_yc, box_z1 + 0.028f}, 0.0f, (ds_vec3_t){0.032f, box_h - 0.24f, 0.028f}, steel, zero_em);

    /* EU lateral underrun protection bars (Seitenanfahrschutz) ahead of tandem axles */
    float axle_half = tr_wr * 1.45f;
    float guard_z0 = box_z0 + 0.22f;
    float guard_z1 = -axle_half - tr_wr - 0.16f;
    if (guard_z1 - guard_z0 > 0.45f) {
        float gz = 0.5f * (guard_z0 + guard_z1);
        float gl = guard_z1 - guard_z0;
        for (int sx = -1; sx <= 1; sx += 2) {
            draw_box_part(r, cam, tm, (ds_vec3_t){(float)sx * (hw - 0.03f), box_y0 - 0.16f, gz}, 0.0f, (ds_vec3_t){0.045f, 0.075f, gl}, steel, zero_em);
            draw_box_part(r, cam, tm, (ds_vec3_t){(float)sx * (hw - 0.03f), box_y0 - 0.29f, gz}, 0.0f, (ds_vec3_t){0.045f, 0.075f, gl}, steel, zero_em);
        }
    }

    /* Sculpted tandem wheel fenders with angled end skirts & rear anti-spray mudflaps */
    glUniform2f(sh->u_pbr_params, 0.18f, 0.65f);
    float fend_len = axle_half * 3.55f;
    for (int sx = -1; sx <= 1; sx += 2) {
        float fx = (float)sx * (hw + 0.045f);
        draw_box_part(r, cam, tm, (ds_vec3_t){fx, tr_wr * 2.02f, 0.0f}, 0.0f, (ds_vec3_t){0.13f, 0.065f, fend_len}, trim_dark, zero_em);
        draw_box_part(r, cam, tm, (ds_vec3_t){fx, tr_wr * 1.72f, -fend_len * 0.5f}, 0.0f, (ds_vec3_t){0.12f, 0.34f, 0.06f}, trim_dark, zero_em);
        draw_box_part(r, cam, tm, (ds_vec3_t){fx, tr_wr * 1.48f,  fend_len * 0.5f}, 0.0f, (ds_vec3_t){0.13f, 0.62f, 0.045f}, trim_dark, zero_em);
    }

    /* 4. Recessed modern European LED rear light bar, synchronized brake/tail/blinker lamps & StVZO side/contour markers */
    glUniform1i(sh->u_asphalt_mode, 0);
    float light_y = fmaxf(0.42f, box_y0 - 0.09f);
    /* Aluminum rear underrun bumper bar + dark recessed LED lamp housing */
    draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, light_y - 0.08f, box_z1 + 0.02f}, 0.0f, (ds_vec3_t){tw - 0.06f, 0.085f, 0.07f}, steel, zero_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, light_y + 0.02f, box_z1 + 0.03f}, 0.0f, (ds_vec3_t){tw - 0.02f, 0.16f, 0.06f}, trim_dark, zero_em);
    /* Crisp EU rear license plate */
    draw_box_part(r, cam, tm, (ds_vec3_t){0.0f, light_y + 0.02f, box_z1 + 0.065f}, 0.0f, (ds_vec3_t){0.54f, 0.12f, 0.02f}, white_col, zero_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){-0.23f, light_y + 0.02f, box_z1 + 0.068f}, 0.0f, (ds_vec3_t){0.07f, 0.12f, 0.02f}, (ds_vec4_t){0.06f, 0.24f, 0.72f, 1.0f}, zero_em);

    bool brake_on = veh->lights.brake_lights;
    bool tail_on = veh->lights.low_beam || veh->lights.high_beam;
    bool bl_l = ds_vehicle_lights_left_lit(&veh->lights);
    bool bl_r = ds_vehicle_lights_right_lit(&veh->lights);
    ds_vec3_t tl_em = brake_on ? (ds_vec3_t){1.80f, 0.10f, 0.06f} : (tail_on ? (ds_vec3_t){0.78f, 0.05f, 0.04f} : (ds_vec3_t){0.22f, 0.02f, 0.02f});
    ds_vec3_t bl_l_em = bl_l ? (ds_vec3_t){1.75f, 0.90f, 0.05f} : zero_em;
    ds_vec3_t bl_r_em = bl_r ? (ds_vec3_t){1.75f, 0.90f, 0.05f} : zero_em;

    /* Modern slim dual-strip LED tail/brake clusters */
    draw_box_part(r, cam, tm, (ds_vec3_t){-hw + 0.30f, light_y + 0.045f, box_z1 + 0.068f}, 0.0f, (ds_vec3_t){0.30f, 0.042f, 0.03f}, red_col, tl_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){-hw + 0.30f, light_y - 0.015f, box_z1 + 0.068f}, 0.0f, (ds_vec3_t){0.24f, 0.036f, 0.03f}, red_col, tl_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){ hw - 0.30f, light_y + 0.045f, box_z1 + 0.068f}, 0.0f, (ds_vec3_t){0.30f, 0.042f, 0.03f}, red_col, tl_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){ hw - 0.30f, light_y - 0.015f, box_z1 + 0.068f}, 0.0f, (ds_vec3_t){0.24f, 0.036f, 0.03f}, red_col, tl_em);
    /* Outer amber dynamic LED turn indicators */
    draw_box_part(r, cam, tm, (ds_vec3_t){-hw + 0.10f, light_y + 0.02f, box_z1 + 0.068f}, 0.0f, (ds_vec3_t){0.11f, 0.10f, 0.03f}, amb_col, bl_l_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){ hw - 0.10f, light_y + 0.02f, box_z1 + 0.068f}, 0.0f, (ds_vec3_t){0.11f, 0.10f, 0.03f}, amb_col, bl_r_em);
    /* StVZO amber side marker LEDs along both flanks */
    ds_vec3_t side_em = tail_on ? (ds_vec3_t){0.95f, 0.50f, 0.04f} : (ds_vec3_t){0.22f, 0.12f, 0.02f};
    for (int sx = -1; sx <= 1; sx += 2) {
        draw_box_part(r, cam, tm, (ds_vec3_t){(float)sx * (hw + 0.02f), box_y0 + 0.03f, box_z0 + 0.55f}, 0.0f, (ds_vec3_t){0.025f, 0.045f, 0.11f}, amb_col, side_em);
        draw_box_part(r, cam, tm, (ds_vec3_t){(float)sx * (hw + 0.02f), box_y0 + 0.03f, box_z1 - 0.55f}, 0.0f, (ds_vec3_t){0.025f, 0.045f, 0.11f}, amb_col, side_em);
    }
    /* Upper rear marker lamps (StVZO Umrissleuchten) */
    ds_vec3_t mrk_em = tail_on ? (ds_vec3_t){0.95f, 0.08f, 0.06f} : (ds_vec3_t){0.18f, 0.02f, 0.02f};
    draw_box_part(r, cam, tm, (ds_vec3_t){-hw + 0.10f, th - 0.07f, box_z1 + 0.03f}, 0.0f, (ds_vec3_t){0.12f, 0.065f, 0.05f}, red_col, mrk_em);
    draw_box_part(r, cam, tm, (ds_vec3_t){ hw - 0.10f, th - 0.07f, box_z1 + 0.03f}, 0.0f, (ds_vec3_t){0.12f, 0.065f, 0.05f}, red_col, mrk_em);

    /* 5. Four spinning tandem wheels */
    if (r->ai_wheel_vao != 0) {
        glBindVertexArray(r->ai_wheel_vao);
        glUniform1i(sh->u_asphalt_mode, 3);
        glUniform2f(sh->u_pbr_params, 0.30f, 0.55f);
        glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
        glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
        const float wx[4] = {-hw + 0.02f, hw - 0.02f, -hw + 0.02f, hw - 0.02f};
        const float wz[4] = {-axle_half, -axle_half, axle_half, axle_half};
        for (int w = 0; w < 4; ++w) {
            ds_mat4_t wm = ds_mat4_mul(tm, ds_mat4_translate((ds_vec3_t){wx[w], tr_wr, wz[w]}));
            wm = ds_mat4_mul(wm, ds_mat4_rotate_x(veh->trailer_wheel_roll_rad));
            wm = ds_mat4_mul(wm, ds_mat4_scale((ds_vec3_t){tr_wr, tr_wr, tr_wr}));
            ds_mat4_t wmvp = ds_mat4_mul(cam->vp, wm);
            glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, wm.m);
            glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, wmvp.m);
            glDrawArrays(GL_TRIANGLES, 0, r->ai_wheel_verts);
        }
    }

    glBindVertexArray(0);
    glUniform1i(sh->u_asphalt_mode, 0);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
}

static void draw_maneuver_bay(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_maneuvers_t *m
) {
    if (m == nullptr || m->state == DS_MAN_STATE_IDLE || r->box_vao == 0) return;
    const ds_shaders_t *sh = &r->shaders;

    glBindVertexArray(r->box_vao);
    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 0);

    ds_vec3_t zero_em = {0.0f, 0.0f, 0.0f};

    /* 1. Glowing ground perimeter rectangle for Parallel Parking, Reverse Bay & U-Turn */
    if (m->has_bay) {
        ds_mat4_t base = ds_mat4_mul(ds_mat4_translate(m->bay_center), ds_mat4_rotate_y(m->bay_yaw_rad));
        bool green = m->aligned_in_bay || m->state == DS_MAN_STATE_PASSED;
        bool failed = m->state == DS_MAN_STATE_FAILED;
        ds_vec4_t line_col = failed
            ? (ds_vec4_t){0.92f, 0.18f, 0.14f, 1.0f}
            : (green ? (ds_vec4_t){0.10f, 0.86f, 0.36f, 1.0f} : (ds_vec4_t){0.08f, 0.72f, 0.88f, 1.0f});
        ds_vec3_t line_em = failed
            ? (ds_vec3_t){0.65f, 0.08f, 0.06f}
            : (green ? (ds_vec3_t){0.10f, 0.78f, 0.28f} : (ds_vec3_t){0.06f, 0.56f, 0.78f});

        float hw = m->bay_width_m * 0.5f;
        float hl = m->bay_length_m * 0.5f;
        draw_box_part(r, cam, base, (ds_vec3_t){-hw, 0.065f, 0.0f}, 0.0f, (ds_vec3_t){0.18f, 0.03f, m->bay_length_m}, line_col, line_em);
        draw_box_part(r, cam, base, (ds_vec3_t){ hw, 0.065f, 0.0f}, 0.0f, (ds_vec3_t){0.18f, 0.03f, m->bay_length_m}, line_col, line_em);
        draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 0.065f, -hl}, 0.0f, (ds_vec3_t){m->bay_width_m, 0.03f, 0.18f}, line_col, line_em);
        draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 0.065f,  hl}, 0.0f, (ds_vec3_t){m->bay_width_m, 0.03f, 0.18f}, line_col, line_em);
        /* Target front-end chevron marker at -hl + 0.55 */
        draw_box_part(r, cam, base, (ds_vec3_t){0.0f, 0.07f, -hl + 0.55f}, 0.0f, (ds_vec3_t){0.75f, 0.03f, 0.22f}, line_col, line_em);
    }

    /* 2. Crisp 3D orange-and-white German driving-school pylons (knocked flat on impact!) */
    ds_vec4_t base_col = {0.14f, 0.15f, 0.18f, 1.0f};
    ds_vec4_t org_col = {0.98f, 0.34f, 0.05f, 1.0f};
    ds_vec4_t wht_col = {0.96f, 0.97f, 0.99f, 1.0f};
    ds_vec3_t org_em = {0.22f, 0.07f, 0.01f};

    for (uint8_t i = 0; i < m->cone_count; ++i) {
        const ds_maneuver_cone_t *cn = &m->cones[i];
        if (!cn->active) continue;
        ds_mat4_t cm = ds_mat4_translate(cn->pos);
        if (cn->knocked) {
            cm = ds_mat4_mul(cm, ds_mat4_rotate_y(cn->knock_yaw_rad));
            cm = ds_mat4_mul(cm, ds_mat4_translate((ds_vec3_t){0.0f, 0.14f, 0.0f}));
            cm = ds_mat4_mul(cm, ds_mat4_rotate_x(-1.42f));
        }
        draw_box_part(r, cam, cm, (ds_vec3_t){0.0f, 0.04f, 0.0f}, 0.0f, (ds_vec3_t){0.40f, 0.08f, 0.40f}, base_col, zero_em);
        draw_box_part(r, cam, cm, (ds_vec3_t){0.0f, 0.22f, 0.0f}, 0.0f, (ds_vec3_t){0.28f, 0.28f, 0.28f}, org_col, org_em);
        draw_box_part(r, cam, cm, (ds_vec3_t){0.0f, 0.45f, 0.0f}, 0.0f, (ds_vec3_t){0.21f, 0.18f, 0.21f}, wht_col, zero_em);
        draw_box_part(r, cam, cm, (ds_vec3_t){0.0f, 0.65f, 0.0f}, 0.0f, (ds_vec3_t){0.14f, 0.22f, 0.14f}, org_col, org_em);
    }

    glBindVertexArray(0);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
}

static void render_scene_pass(
    ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_sun_state_t *sun,
    const ds_tile_manager_t *tiles,
    const ds_country_profile_t *country,
    const ds_settings_t *settings,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *vdef,
    const ds_ai_traffic_t *traffic,
    const ds_pedestrians_t *peds,
    const ds_weather_state_t *weather,
    const ds_roadworks_t *roadworks,
    const ds_transit_t *transit,
    const ds_maneuvers_t *maneuvers,
    const ds_route_t *route,
    const ds_mat4_t *light_vp,
    ds_camera_mode_t cam_mode,
    double sim_time_s,
    bool shadows_on,
    bool is_mirror_pass
) {
    glClearColor(sun->sky_horizon_color.x, sun->sky_horizon_color.y, sun->sky_horizon_color.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const ds_shaders_t *sh = &r->shaders;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glUseProgram(sh->sky_prog);
    glUniformMatrix4fv(sh->sky_u_inv_vp, 1, GL_FALSE, cam->inv_vp.m);
    glUniform3f(sh->sky_u_zenith, sun->sky_zenith_color.x, sun->sky_zenith_color.y, sun->sky_zenith_color.z);
    glUniform3f(sh->sky_u_horizon, sun->sky_horizon_color.x, sun->sky_horizon_color.y, sun->sky_horizon_color.z);
    glUniform3f(sh->sky_u_sun_dir, sun->direction.x, sun->direction.y, sun->direction.z);
    glUniform3f(sh->sky_u_sun_color, sun->sun_color.x, sun->sun_color.y, sun->sun_color.z);
    glBindVertexArray(sh->sky_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    ds_gfx_quality_t q = settings ? settings->gfx_quality : DS_GFX_MEDIUM;
    const ds_city_style_t *cstyle = ds_city_style_active();
    float base_fog = (q == DS_GFX_LOW)
        ? cstyle->fog_density_low
        : ((q == DS_GFX_HIGH) ? cstyle->fog_density_high : cstyle->fog_density_med);
    float fog_density = (weather != nullptr && weather->fog_density > base_fog) ? weather->fog_density : base_fog;
    float wetness = weather ? weather->wetness : 0.0f;
    float snow_cover = weather ? weather->snow_cover : 0.0f;
    float vegt_ratio = is_mirror_pass ? 0.45f : ((q == DS_GFX_LOW) ? 0.50f : ((q == DS_GFX_HIGH) ? 1.0f : 0.85f));
    bool sat_on = settings && settings->satellite_layer;

    glUseProgram(sh->world_prog);
    glUniformMatrix4fv(sh->u_light_vp, 1, GL_FALSE, light_vp->m);
    glUniform3f(sh->u_sun_dir, sun->direction.x, sun->direction.y, sun->direction.z);
    glUniform3f(sh->u_sun_color, sun->sun_color.x, sun->sun_color.y, sun->sun_color.z);
    glUniform3f(sh->u_ambient, sun->ambient_color.x, sun->ambient_color.y, sun->ambient_color.z);
    glUniform3f(sh->u_fog_color, sun->sky_horizon_color.x, sun->sky_horizon_color.y, sun->sky_horizon_color.z);
    glUniform3f(sh->u_sky_zenith, sun->sky_zenith_color.x, sun->sky_zenith_color.y, sun->sky_zenith_color.z);
    glUniform2f(sh->u_pbr_params, 0.0f, 0.55f);
    glUniform2f(sh->u_weather_params, wetness, snow_cover);
    glUniform1f(sh->u_fog_density, fog_density);
    glUniform3f(sh->u_cam_pos, cam->eye.x, cam->eye.y, cam->eye.z);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 0);
    glUniform1i(sh->u_shadows_on, shadows_on ? 1 : 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, r->shadow_tex);
    glUniform1i(sh->u_shadow_map, 1);

    float hl_strength = 0.0f;
    ds_vec3_t hl_pos = {0, 0, 0};
    ds_vec3_t hl_dir = {0, 0, -1};
    if (veh != nullptr) {
        float fx = -sinf(veh->yaw_rad);
        float fz = -cosf(veh->yaw_rad);
        hl_pos = (ds_vec3_t){veh->pos.x + fx * 1.8f, veh->pos.y + 0.72f, veh->pos.z + fz * 1.8f};
        hl_dir = ds_vec3_norm((ds_vec3_t){fx, veh->lights.high_beam ? -0.04f : -0.10f, fz});
        if (veh->lights.high_beam) hl_strength = 2.0f;
        else if (veh->lights.low_beam) hl_strength = 1.0f;
    }
    glUniform3f(sh->u_headlight_pos, hl_pos.x, hl_pos.y, hl_pos.z);
    glUniform3f(sh->u_headlight_dir, hl_dir.x, hl_dir.y, hl_dir.z);
    glUniform1f(sh->u_headlight_strength, hl_strength);

    /* Distant horizon skirt safely below DEM valleys. */
    {
        float gy = veh ? (veh->pos.y - 45.0f) : -45.0f;
        ds_vec3_t gpos = veh ? (ds_vec3_t){veh->pos.x, gy, veh->pos.z} : (ds_vec3_t){0, gy, 0};
        ds_mat4_t model = ds_mat4_translate(gpos);
        ds_mat4_t mvp = ds_mat4_mul(cam->vp, model);
        glUniform1i(sh->u_asphalt_mode, 2);
        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, model.m);
        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
        glBindVertexArray(r->ground_vao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
    }

    if (tiles != nullptr) {
        float max_tile_dist = is_mirror_pass ? 220.0f : ((q == DS_GFX_LOW) ? 480.0f : 680.0f);
        for (int si = 0; si < DS_TILE_CACHE_SLOTS; ++si) {
            const ds_tile_slot_t *slot = &tiles->slots[si];
            if (slot->state != DS_TILE_READY) continue;

            ds_vec3_t off = ds_tile_mgr_slot_offset(tiles, slot);
            ds_vec3_t sc = ds_tile_mgr_slot_scale(tiles, slot);
            if (!tile_is_visible(cam, slot, off, sc, max_tile_dist)) continue;
            ds_mat4_t model = ds_mat4_mul(ds_mat4_translate(off), ds_mat4_scale(sc));
            ds_mat4_t mvp = ds_mat4_mul(cam->vp, model);
            glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, model.m);
            glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);

            /* 1. DEM Terrain mesh with polygon depth offset so grass NEVER Z-fights or pokes through asphalt. */
            if (slot->gpu.terrain.idx_count > 0 || slot->gpu.terrain.vert_count > 0) {
                glEnable(GL_POLYGON_OFFSET_FILL);
                glPolygonOffset(3.0f, 6.0f);
                glUniform1i(sh->u_asphalt_mode, 2);
                glUniform1i(sh->u_alpha_cutout, 0);
                if (sat_on && slot->sat_tex != 0) {
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, slot->sat_tex);
                    glUniform1i(sh->u_use_tex, 1);
                    glUniform1i(sh->u_tex, 0);
                } else {
                    glUniform1i(sh->u_use_tex, 0);
                }
                glBindVertexArray(slot->gpu.terrain.vao);
                if (slot->gpu.terrain.idx_count > 0) {
                    glDrawElements(GL_TRIANGLES, slot->gpu.terrain.idx_count, GL_UNSIGNED_INT, nullptr);
                } else {
                    glDrawArrays(GL_TRIANGLES, 0, slot->gpu.terrain.vert_count);
                }
                glDisable(GL_POLYGON_OFFSET_FILL);
            }

            /* 2. PBR-style asphalt & interlocking paving roads + elevated bridge decks */
            if (slot->gpu.asphalt.vert_count > 0) {
                glUniform1i(sh->u_asphalt_mode, 1);
                glUniform1i(sh->u_use_tex, 0);
                glUniform1i(sh->u_alpha_cutout, 0);
                glBindVertexArray(slot->gpu.asphalt.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.asphalt.vert_count);
            }

            /* 2b. Procedural German concrete paver sidewalks (Gehwegplatten) & granite kerbstones */
            if (slot->gpu.sidewalks.vert_count > 0) {
                glUniform1i(sh->u_asphalt_mode, 8);
                glUniform1i(sh->u_use_tex, 0);
                glUniform1i(sh->u_alpha_cutout, 0);
                glBindVertexArray(slot->gpu.sidewalks.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.sidewalks.vert_count);
            }

            /* 3. Bridge parapets/piers, lane arrows, StVO markings, lamps, Leitpfosten, guardrails, DFI pillars */
            if (slot->gpu.solid.vert_count > 0) {
                glUniform1i(sh->u_asphalt_mode, 0);
                glUniform1i(sh->u_use_tex, 0);
                glUniform1i(sh->u_alpha_cutout, 0);
                glBindVertexArray(slot->gpu.solid.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.solid.vert_count);
            }

            /* 4. German architectural walls (Kellersockel plinth, shopfronts, Kippfenster & dusk glow) */
            if (slot->gpu.bldg_walls.vert_count > 0) {
                glUniform1i(sh->u_asphalt_mode, 6);
                glUniform1i(sh->u_alpha_cutout, 0);
                glUniform1i(sh->u_use_tex, 0);
                glBindVertexArray(slot->gpu.bldg_walls.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.bldg_walls.vert_count);
            }

            /* 5. German pitched Satteldach/Walmdach/Pultdach roofs (procedural terracotta/slate Ziegel courses) */
            if (slot->gpu.bldg_roofs.vert_count > 0) {
                glUniform1i(sh->u_asphalt_mode, 7);
                glUniform1i(sh->u_alpha_cutout, 0);
                glUniform1i(sh->u_use_tex, 0);
                glBindVertexArray(slot->gpu.bldg_roofs.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.bldg_roofs.vert_count);
            }

            /* 6. Textured German StVO traffic signs */
            if (slot->gpu.signs.vert_count > 0 && r->signs_atlas_tex != 0) {
                glUniform1i(sh->u_asphalt_mode, 0);
                glUniform1i(sh->u_use_tex, 1);
                glUniform1i(sh->u_alpha_cutout, 1);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, r->signs_atlas_tex);
                glUniform1i(sh->u_tex, 0);
                glBindVertexArray(slot->gpu.signs.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.signs.vert_count);
            }

            /* 7. Synchronized live StVO traffic light lenses */
            draw_traffic_light_lenses(r, cam, &slot->data, off, sc, country, sim_time_s);

            /* 8. Optional 3D POI beacons */
            if (!is_mirror_pass && settings != nullptr && settings->poi_3d_markers) {
                draw_poi_beacons(r, cam, &slot->data, off, sc, settings->poi_filter_mask, sim_time_s);
            }
        }
        glBindVertexArray(0);

        /* 8b. Live synchronized NVV/KVG Haltestelle electronic departure displays (DFI) */
        if (!is_mirror_pass && transit != nullptr) {
            draw_stop_dfi_displays(r, cam, tiles, transit);
        }
    }

    /* 9. Active 3D Route Advisor guidance ribbon */
    if (!is_mirror_pass && tiles != nullptr && route != nullptr && route->active) {
        draw_route_ribbon(r, cam, tiles, route);
    }

    /* 9b. German RSA 21 roadworks (Baustellen) & Driving School Maneuver Bays (Grundfahraufgaben) */
    if (roadworks != nullptr) {
        glUseProgram(sh->world_prog);
        draw_roadworks(r, cam, roadworks, is_mirror_pass);
    }
    if (maneuvers != nullptr && maneuvers->state != DS_MAN_STATE_IDLE) {
        glUseProgram(sh->world_prog);
        draw_maneuver_bay(r, cam, maneuvers);
    }

    /* 10. GPU-instanced opaque vegetation drawn before vehicle glass so foliage shows cleanly through tinted glazing. */
    if (!is_mirror_pass && tiles != nullptr) {
        draw_instanced_vegetation(r, cam, sun, tiles, light_vp, fog_density, wetness, snow_cover, shadows_on, vegt_ratio);
    }

    /* 11. Animated pedestrians, zebra crossers & urban cyclists */
    if (!is_mirror_pass && peds != nullptr) {
        glUseProgram(sh->world_prog);
        draw_pedestrians(r, cam, peds);
    }

    /* 12. Living AI road traffic & Public Transit (NVV Bus / KVG Tram, visible in mirrors too!) */
    if (traffic != nullptr) {
        glUseProgram(sh->world_prog);
        draw_ai_traffic(r, cam, traffic, sim_time_s, is_mirror_pass);
    }
    if (transit != nullptr) {
        glUseProgram(sh->world_prog);
        draw_transit(r, cam, transit, is_mirror_pass);
    }

    /* 13. Player 3D vehicle + Articulated Category BE Trailer (trailer visible in F2 mirrors too!) */
    if (veh != nullptr && veh->trailer_active) {
        glUseProgram(sh->world_prog);
        draw_trailer(r, cam, veh, vdef, is_mirror_pass);
    }
    if (!is_mirror_pass && veh != nullptr) {
        glUseProgram(sh->world_prog);
        draw_vehicle(r, cam, veh, vdef, settings, weather, cam_mode);
    }

    /* 14. 3D falling rain streaks / snow flakes (camera-wrapped transparent pass). */
    if (!is_mirror_pass && weather != nullptr && weather->precip_intensity > 0.04f) {
        glUseProgram(sh->world_prog);
        draw_precipitation(r, cam, weather);
    }
}

static void draw_virtual_mirrors_overlay(const ds_renderer_t *r, int fb_w, int fb_h) {
    const ds_shaders_t *sh = &r->shaders;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glUseProgram(sh->mirror_prog);
    glBindVertexArray(sh->sky_vao); /* Attributeless vertex shader using gl_VertexID */

    float aspect = (fb_h > 0) ? ((float)fb_w / (float)fb_h) : 1.77f;
    float w_ndc = (aspect < 1.0f) ? 0.52f : 0.34f;
    float h_ndc = w_ndc * (9.0f / 16.0f) * aspect;
    if (h_ndc > 0.30f) {
        h_ndc = 0.30f;
        w_ndc = h_ndc * (16.0f / 9.0f) / aspect;
    }
    float y0 = 0.80f - h_ndc;

    /* Left virtual mirror (top-left below HUD bar) */
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->mirror_tex_l);
    glUniform1i(sh->mirror_u_tex, 0);
    glUniform4f(sh->mirror_u_rect, -0.97f, y0, w_ndc, h_ndc);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    /* Right virtual mirror (top-right, offset left of minimap when desktop) */
    float rx0 = 0.97f - w_ndc - (aspect > 1.2f ? 0.28f : 0.0f);
    glBindTexture(GL_TEXTURE_2D, r->mirror_tex_r);
    glUniform4f(sh->mirror_u_rect, rx0, y0, w_ndc, h_ndc);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void ds_renderer_draw_frame(
    ds_renderer_t *r,
    const ds_gl_ctx_t *gl,
    const ds_camera_t *cam,
    const ds_sun_state_t *sun,
    const ds_tile_manager_t *tiles,
    const ds_country_profile_t *country,
    const ds_settings_t *settings,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *vdef,
    const ds_ai_traffic_t *traffic,
    const ds_pedestrians_t *peds,
    const ds_weather_state_t *weather,
    const ds_roadworks_t *roadworks,
    const ds_transit_t *transit,
    const ds_maneuvers_t *maneuvers,
    const ds_route_t *route,
    const ds_driven_trail_t *trail,
    ds_camera_mode_t cam_mode,
    double sim_time_s,
    bool show_hud
) {
    if (r == nullptr || !r->initialized || gl == nullptr || cam == nullptr || sun == nullptr) return;
    r->frame_idx++;

    /* Update procedural C23 emissive LED destination matrix atlas for active buses & trams. */
    update_transit_led_atlas(r, transit);

    /* Keep start/vehicle menus crisp and lightweight; render full directional sun shadows while driving. */
    bool shadows_on = show_hud && (settings == nullptr || settings->shadows_enabled) && sun->direction.y > 0.05f;
    ds_mat4_t light_vp = ds_mat4_identity();
    if (shadows_on) {
        int sh_res = (settings && settings->gfx_quality == DS_GFX_HIGH) ? 2048 : 1024;
        ds_vec3_t focus = (cam->photo_mode || veh == nullptr) ? cam->eye : veh->pos;
        light_vp = render_shadow_pass(r, sun, tiles, veh, focus, sh_res);
    }

    /* Render Virtual Rear-View Mirrors (F2) alternating L/R per frame for smooth mobile & software WebGL2 FPS. */
    bool draw_mirrors = show_hud && settings != nullptr && settings->virtual_mirrors &&
                        veh != nullptr && vdef != nullptr && !cam->photo_mode;
    if (draw_mirrors) {
        float m_aspect = (float)r->mirror_w / (float)r->mirror_h;
        glBindFramebuffer(GL_FRAMEBUFFER, r->mirror_fbo);
        glViewport(0, 0, r->mirror_w, r->mirror_h);

        bool do_l = (r->frame_idx % 2U) == 0U || r->frame_idx <= 2U;
        bool do_r = (r->frame_idx % 2U) == 1U || r->frame_idx <= 2U;
        if (do_l) {
            ds_camera_t mcam_l = {};
            ds_camera_build_mirror(&mcam_l, veh, vdef, false, m_aspect, 220.0f);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, r->mirror_tex_l, 0);
            render_scene_pass(r, &mcam_l, sun, tiles, country, settings, veh, vdef, traffic, nullptr, weather, roadworks, transit, maneuvers, nullptr, &light_vp, cam_mode, sim_time_s, false, true);
        }
        if (do_r) {
            ds_camera_t mcam_r = {};
            ds_camera_build_mirror(&mcam_r, veh, vdef, true, m_aspect, 220.0f);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, r->mirror_tex_r, 0);
            render_scene_pass(r, &mcam_r, sun, tiles, country, settings, veh, vdef, traffic, nullptr, weather, roadworks, transit, maneuvers, nullptr, &light_vp, cam_mode, sim_time_s, false, true);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    /* Main 3D viewport pass. */
    glViewport(0, 0, gl->width, gl->height);
    render_scene_pass(r, cam, sun, tiles, country, settings, veh, vdef, traffic, peds, weather, roadworks, transit, maneuvers, route, &light_vp, cam_mode, sim_time_s, shadows_on, false);

    /* Composite Virtual Rear-View Mirrors (F2). */
    if (draw_mirrors) {
        draw_virtual_mirrors_overlay(r, gl->width, gl->height);
    }

    /* Live WebGL2 circular road minimap HUD (hidden in Photo Mode for clean screenshots!). */
    if (show_hud && !cam->photo_mode && tiles != nullptr && veh != nullptr) {
        uint16_t poi_mask = settings != nullptr ? settings->poi_filter_mask : DS_POI_MASK_TRANSIT;
        ds_hud_draw_minimap(&r->hud, &r->shaders, tiles, veh, traffic, roadworks, transit, maneuvers, route, trail, poi_mask, gl->width, gl->height, gl->dpr);
    }
}

void ds_renderer_destroy(ds_renderer_t *r) {
    if (r == nullptr) return;
    ds_glb_destroy(&r->vehicle_model);
    ds_hud_destroy(&r->hud);
    if (r->signs_atlas_tex) glDeleteTextures(1, &r->signs_atlas_tex);
    if (r->facade_tex) glDeleteTextures(1, &r->facade_tex);
    if (r->roof_tex) glDeleteTextures(1, &r->roof_tex);
    if (r->led_atlas_tex) glDeleteTextures(1, &r->led_atlas_tex);
    if (r->dfi_atlas_tex) glDeleteTextures(1, &r->dfi_atlas_tex);
    if (r->led_quad_vao) glDeleteVertexArrays(1, &r->led_quad_vao);
    if (r->led_quad_vbo) glDeleteBuffers(1, &r->led_quad_vbo);
    if (r->shadow_tex) glDeleteTextures(1, &r->shadow_tex);
    if (r->shadow_fbo) glDeleteFramebuffers(1, &r->shadow_fbo);
    if (r->mirror_tex_l) glDeleteTextures(1, &r->mirror_tex_l);
    if (r->mirror_tex_r) glDeleteTextures(1, &r->mirror_tex_r);
    if (r->mirror_depth_rbo) glDeleteRenderbuffers(1, &r->mirror_depth_rbo);
    if (r->mirror_fbo) glDeleteFramebuffers(1, &r->mirror_fbo);
    if (r->ground_vao) glDeleteVertexArrays(1, &r->ground_vao);
    if (r->ground_vbo) glDeleteBuffers(1, &r->ground_vbo);
    if (r->quad_vao) glDeleteVertexArrays(1, &r->quad_vao);
    if (r->quad_vbo) glDeleteBuffers(1, &r->quad_vbo);
    if (r->poi_vao) glDeleteVertexArrays(1, &r->poi_vao);
    if (r->poi_vbo) glDeleteBuffers(1, &r->poi_vbo);
    if (r->route_vao) glDeleteVertexArrays(1, &r->route_vao);
    if (r->route_vbo) glDeleteBuffers(1, &r->route_vbo);
    if (r->precip_vao) glDeleteVertexArrays(1, &r->precip_vao);
    if (r->precip_vbo) glDeleteBuffers(1, &r->precip_vbo);
    if (r->contact_vao) glDeleteVertexArrays(1, &r->contact_vao);
    if (r->contact_vbo) glDeleteBuffers(1, &r->contact_vbo);
    if (r->box_vao) glDeleteVertexArrays(1, &r->box_vao);
    if (r->box_vbo) glDeleteBuffers(1, &r->box_vbo);
    if (r->ai_wheel_vao) glDeleteVertexArrays(1, &r->ai_wheel_vao);
    if (r->ai_wheel_vbo) glDeleteBuffers(1, &r->ai_wheel_vbo);
    for (int st = 0; st < DS_AI_STYLE_COUNT; ++st) {
        if (r->ai_car_proto[st].body_vao) glDeleteVertexArrays(1, &r->ai_car_proto[st].body_vao);
        if (r->ai_car_proto[st].body_vbo) glDeleteBuffers(1, &r->ai_car_proto[st].body_vbo);
        if (r->ai_car_proto[st].trim_vao) glDeleteVertexArrays(1, &r->ai_car_proto[st].trim_vao);
        if (r->ai_car_proto[st].trim_vbo) glDeleteBuffers(1, &r->ai_car_proto[st].trim_vbo);
        if (r->ai_car_proto[st].chrome_vao) glDeleteVertexArrays(1, &r->ai_car_proto[st].chrome_vao);
        if (r->ai_car_proto[st].chrome_vbo) glDeleteBuffers(1, &r->ai_car_proto[st].chrome_vbo);
        if (r->ai_car_proto[st].glass_vao) glDeleteVertexArrays(1, &r->ai_car_proto[st].glass_vao);
        if (r->ai_car_proto[st].glass_vbo) glDeleteBuffers(1, &r->ai_car_proto[st].glass_vbo);
    }
    ds_transit_proto_t *tprotos[2] = { &r->transit_bus_proto, &r->transit_tram_proto };
    for (int tp = 0; tp < 2; ++tp) {
        if (tprotos[tp]->paint_vao) glDeleteVertexArrays(1, &tprotos[tp]->paint_vao);
        if (tprotos[tp]->paint_vbo) glDeleteBuffers(1, &tprotos[tp]->paint_vbo);
        if (tprotos[tp]->trim_vao) glDeleteVertexArrays(1, &tprotos[tp]->trim_vao);
        if (tprotos[tp]->trim_vbo) glDeleteBuffers(1, &tprotos[tp]->trim_vbo);
        if (tprotos[tp]->glass_vao) glDeleteVertexArrays(1, &tprotos[tp]->glass_vao);
        if (tprotos[tp]->glass_vbo) glDeleteBuffers(1, &tprotos[tp]->glass_vbo);
    }
    for (int k = 0; k < DS_VEGT_KIND_COUNT; ++k) {
        if (r->vegt_proto[k].vao) glDeleteVertexArrays(1, &r->vegt_proto[k].vao);
        if (r->vegt_proto[k].vbo) glDeleteBuffers(1, &r->vegt_proto[k].vbo);
        if (r->vegt_proto[k].ebo) glDeleteBuffers(1, &r->vegt_proto[k].ebo);
    }
    ds_shaders_destroy(&r->shaders);
    *r = (ds_renderer_t){};
}

#endif /* __EMSCRIPTEN__ */
