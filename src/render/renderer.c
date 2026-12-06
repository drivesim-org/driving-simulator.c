/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Full 3D WebGL2 scene renderer (shadows, instanced trees, mirrors, route ribbon, 3D POIs) */

#include "render/renderer.h"

#ifdef __EMSCRIPTEN__

#include "map/traffic_lights.h"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>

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

/* Add a tapered cylinder / cone frustum centered on Y axis for trunks & evergreen tiers. */
static void pb_add_frustum(
    ds_proto_builder_t *b,
    float y0, float y1,
    float r0, float r1,
    int segs,
    ds_vec4_t col
) {
    uint16_t base = (uint16_t)b->vcount;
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
        pb_push_v(b, (ds_inst_vtx_t){c0 * r0, y0, s0 * r0, n.x, n.y, n.z, col.x, col.y, col.z, col.w});
        pb_push_v(b, (ds_inst_vtx_t){c1 * r0, y0, s1 * r0, n.x, n.y, n.z, col.x, col.y, col.z, col.w});
        pb_push_v(b, (ds_inst_vtx_t){c1 * r1, y1, s1 * r1, n.x, n.y, n.z, col.x, col.y, col.z, col.w});
        pb_push_v(b, (ds_inst_vtx_t){c0 * r1, y1, s0 * r1, n.x, n.y, n.z, col.x, col.y, col.z, col.w});
        pb_push_i(b, k); pb_push_i(b, (uint16_t)(k + 2)); pb_push_i(b, (uint16_t)(k + 1));
        pb_push_i(b, k); pb_push_i(b, (uint16_t)(k + 3)); pb_push_i(b, (uint16_t)(k + 2));
    }
    (void)base;
}

/* Add a faceted organic crown ellipsoid (icosahedron-like 2-band dome) for broadleaf trees & bushes. */
static void pb_add_crown(
    ds_proto_builder_t *b,
    ds_vec3_t c,
    float rx, float ry, float rz,
    int segs,
    ds_vec4_t col
) {
    /* 3 latitude rings + top & bottom poles -> lightweight 32-triangle organic crown */
    const float lat[5] = {-1.0f, -0.45f, 0.15f, 0.68f, 1.0f};
    const float rad[5] = {0.0f, 0.88f, 1.0f, 0.72f, 0.0f};
    for (int r = 0; r < 4; ++r) {
        float y0 = c.y + lat[r] * ry;
        float y1 = c.y + lat[r + 1] * ry;
        float rr0 = rad[r];
        float rr1 = rad[r + 1];
        for (int i = 0; i < segs; ++i) {
            float a0 = (2.0f * DS_PI_F * (float)i) / (float)segs;
            float a1 = (2.0f * DS_PI_F * (float)(i + 1)) / (float)segs;
            ds_vec3_t p00 = {c.x + cosf(a0) * rx * rr0, y0, c.z + sinf(a0) * rz * rr0};
            ds_vec3_t p10 = {c.x + cosf(a1) * rx * rr0, y0, c.z + sinf(a1) * rz * rr0};
            ds_vec3_t p11 = {c.x + cosf(a1) * rx * rr1, y1, c.z + sinf(a1) * rz * rr1};
            ds_vec3_t p01 = {c.x + cosf(a0) * rx * rr1, y1, c.z + sinf(a0) * rz * rr1};

            ds_vec3_t n00 = ds_vec3_norm(ds_vec3_sub(p00, c));
            ds_vec3_t n10 = ds_vec3_norm(ds_vec3_sub(p10, c));
            ds_vec3_t n11 = ds_vec3_norm(ds_vec3_sub(p11, c));
            ds_vec3_t n01 = ds_vec3_norm(ds_vec3_sub(p01, c));

            /* Subtle vertical canopy AO: brighter top leaves, deeper underside */
            float shade0 = 0.80f + 0.24f * (lat[r] * 0.5f + 0.5f);
            float shade1 = 0.80f + 0.24f * (lat[r + 1] * 0.5f + 0.5f);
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
    ds_vec4_t bark = {0.34f, 0.24f, 0.16f, 1.0f};
    ds_vec4_t oak_leaf = {0.22f, 0.48f, 0.19f, 1.0f};
    ds_vec4_t oak_hi = {0.29f, 0.56f, 0.22f, 1.0f};
    ds_vec4_t spruce = {0.14f, 0.34f, 0.17f, 1.0f};
    ds_vec4_t shrub_c = {0.25f, 0.49f, 0.20f, 1.0f};
    ds_vec4_t linden = {0.28f, 0.54f, 0.22f, 1.0f};

    /* 0: Broadleaf European Oak / Beech */
    {
        ds_proto_builder_t b = {};
        pb_add_frustum(&b, 0.0f, 3.2f, 0.24f, 0.14f, 6, bark);
        pb_add_crown(&b, (ds_vec3_t){0.0f, 5.2f, 0.0f}, 2.4f, 2.3f, 2.3f, 7, oak_leaf);
        pb_add_crown(&b, (ds_vec3_t){0.9f, 6.2f, 0.6f}, 1.5f, 1.4f, 1.5f, 6, oak_hi);
        pb_add_crown(&b, (ds_vec3_t){-0.8f, 5.8f, -0.5f}, 1.4f, 1.4f, 1.4f, 6, oak_leaf);
        upload_vegt_proto(&b, &r->vegt_proto[DS_VEGT_BROADLEAF]);
        free(b.v); free(b.idx);
    }
    /* 1: Conifer Spruce / Pine (Hessian hills / Habichtswald) */
    {
        ds_proto_builder_t b = {};
        pb_add_frustum(&b, 0.0f, 2.0f, 0.22f, 0.15f, 6, bark);
        pb_add_frustum(&b, 1.6f, 5.0f, 2.15f, 0.45f, 7, spruce);
        pb_add_frustum(&b, 4.1f, 7.6f, 1.65f, 0.32f, 7, spruce);
        pb_add_frustum(&b, 6.6f, 10.2f, 1.10f, 0.06f, 7, spruce);
        upload_vegt_proto(&b, &r->vegt_proto[DS_VEGT_CONIFER]);
        free(b.v); free(b.idx);
    }
    /* 2: Roadside Hedge / Shrub */
    {
        ds_proto_builder_t b = {};
        pb_add_crown(&b, (ds_vec3_t){0.0f, 0.72f, 0.0f}, 1.15f, 0.85f, 1.10f, 6, shrub_c);
        pb_add_crown(&b, (ds_vec3_t){0.55f, 0.65f, 0.35f}, 0.75f, 0.68f, 0.75f, 6, oak_hi);
        upload_vegt_proto(&b, &r->vegt_proto[DS_VEGT_SHRUB]);
        free(b.v); free(b.idx);
    }
    /* 3: Urban Street Tree (pruned German Allee linden/maple clearing road vehicles) */
    {
        ds_proto_builder_t b = {};
        pb_add_frustum(&b, 0.0f, 3.6f, 0.18f, 0.12f, 6, bark);
        pb_add_crown(&b, (ds_vec3_t){0.0f, 5.4f, 0.0f}, 1.85f, 2.05f, 1.85f, 7, linden);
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

ds_result_t ds_renderer_init(ds_renderer_t *r) {
    if (r == nullptr) return DS_ERR_INVALID_ARG;
    *r = (ds_renderer_t){};
    ds_result_t res = ds_shaders_init(&r->shaders);
    if (res != DS_OK) return res;
    ds_hud_init(&r->hud);
    init_ground_quad_and_poi(r);
    init_vegetation_prototypes(r);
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
    if (tile->poi_count == 0U || filter_mask == 0U) return;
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

static void render_scene_pass(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_sun_state_t *sun,
    const ds_tile_manager_t *tiles,
    const ds_country_profile_t *country,
    const ds_settings_t *settings,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *vdef,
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
    float fog_density = (q == DS_GFX_LOW) ? 0.0028f : ((q == DS_GFX_HIGH) ? 0.00088f : 0.00145f);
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
            if (slot->gpu.terrain.vert_count > 0) {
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
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.terrain.vert_count);
                glDisable(GL_POLYGON_OFFSET_FILL);
            }

            /* 2. PBR-style asphalt roads & elevated bridge decks */
            if (slot->gpu.asphalt.vert_count > 0) {
                glUniform1i(sh->u_asphalt_mode, 1);
                glUniform1i(sh->u_use_tex, 0);
                glUniform1i(sh->u_alpha_cutout, 0);
                glBindVertexArray(slot->gpu.asphalt.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.asphalt.vert_count);
            }

            /* 3. Curbs, sidewalks, bridge parapets/piers, lane arrows, StVO markings, lamps, Leitpfosten, guardrails */
            if (slot->gpu.solid.vert_count > 0) {
                glUniform1i(sh->u_asphalt_mode, 0);
                glUniform1i(sh->u_use_tex, 0);
                glUniform1i(sh->u_alpha_cutout, 0);
                glBindVertexArray(slot->gpu.solid.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.solid.vert_count);
            }

            /* 4. German architectural walls (facade_de.png) */
            if (slot->gpu.bldg_walls.vert_count > 0) {
                glUniform1i(sh->u_asphalt_mode, 0);
                glUniform1i(sh->u_alpha_cutout, 0);
                if (r->facade_tex != 0) {
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, r->facade_tex);
                    glUniform1i(sh->u_use_tex, 1);
                    glUniform1i(sh->u_tex, 0);
                } else {
                    glUniform1i(sh->u_use_tex, 0);
                }
                glBindVertexArray(slot->gpu.bldg_walls.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.bldg_walls.vert_count);
            }

            /* 5. German pitched Satteldach/Walmdach roofs (roof_tiles_de.png) */
            if (slot->gpu.bldg_roofs.vert_count > 0) {
                glUniform1i(sh->u_asphalt_mode, 0);
                glUniform1i(sh->u_alpha_cutout, 0);
                if (r->roof_tex != 0) {
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, r->roof_tex);
                    glUniform1i(sh->u_use_tex, 1);
                    glUniform1i(sh->u_tex, 0);
                } else {
                    glUniform1i(sh->u_use_tex, 0);
                }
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
    }

    /* 9. Active 3D Route Advisor guidance ribbon */
    if (!is_mirror_pass && tiles != nullptr && route != nullptr && route->active) {
        draw_route_ribbon(r, cam, tiles, route);
    }

    /* 10. GPU-instanced opaque vegetation drawn before vehicle glass so foliage shows cleanly through tinted glazing. */
    if (!is_mirror_pass && tiles != nullptr) {
        draw_instanced_vegetation(r, cam, sun, tiles, light_vp, fog_density, shadows_on, vegt_ratio);
    }

    /* 11. Player 3D vehicle (soft contact shadow + opaque metallic PBR + semi-transparent tinted glass). */
    if (!is_mirror_pass && veh != nullptr) {
        glUseProgram(sh->world_prog);
        draw_vehicle(r, cam, veh, vdef, settings, cam_mode);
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
    const ds_route_t *route,
    const ds_driven_trail_t *trail,
    ds_camera_mode_t cam_mode,
    double sim_time_s,
    bool show_hud
) {
    if (r == nullptr || !r->initialized || gl == nullptr || cam == nullptr || sun == nullptr) return;
    r->frame_idx++;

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
            render_scene_pass(r, &mcam_l, sun, tiles, country, settings, veh, vdef, nullptr, &light_vp, cam_mode, sim_time_s, false, true);
        }
        if (do_r) {
            ds_camera_t mcam_r = {};
            ds_camera_build_mirror(&mcam_r, veh, vdef, true, m_aspect, 220.0f);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, r->mirror_tex_r, 0);
            render_scene_pass(r, &mcam_r, sun, tiles, country, settings, veh, vdef, nullptr, &light_vp, cam_mode, sim_time_s, false, true);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    /* Main 3D viewport pass. */
    glViewport(0, 0, gl->width, gl->height);
    render_scene_pass(r, cam, sun, tiles, country, settings, veh, vdef, route, &light_vp, cam_mode, sim_time_s, shadows_on, false);

    /* Composite Virtual Rear-View Mirrors (F2). */
    if (draw_mirrors) {
        draw_virtual_mirrors_overlay(r, gl->width, gl->height);
    }

    /* Live WebGL2 road minimap HUD (hidden in Photo Mode for clean screenshots!). */
    if (show_hud && !cam->photo_mode && tiles != nullptr && veh != nullptr) {
        ds_hud_draw_minimap(&r->hud, &r->shaders, tiles, veh, route, trail, gl->width, gl->height, gl->dpr);
    }
}

void ds_renderer_destroy(ds_renderer_t *r) {
    if (r == nullptr) return;
    ds_glb_destroy(&r->vehicle_model);
    ds_hud_destroy(&r->hud);
    if (r->signs_atlas_tex) glDeleteTextures(1, &r->signs_atlas_tex);
    if (r->facade_tex) glDeleteTextures(1, &r->facade_tex);
    if (r->roof_tex) glDeleteTextures(1, &r->roof_tex);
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
    if (r->contact_vao) glDeleteVertexArrays(1, &r->contact_vao);
    if (r->contact_vbo) glDeleteBuffers(1, &r->contact_vbo);
    for (int k = 0; k < DS_VEGT_KIND_COUNT; ++k) {
        if (r->vegt_proto[k].vao) glDeleteVertexArrays(1, &r->vegt_proto[k].vao);
        if (r->vegt_proto[k].vbo) glDeleteBuffers(1, &r->vegt_proto[k].vbo);
        if (r->vegt_proto[k].ebo) glDeleteBuffers(1, &r->vegt_proto[k].ebo);
    }
    ds_shaders_destroy(&r->shaders);
    *r = (ds_renderer_t){};
}

#endif /* __EMSCRIPTEN__ */
