/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Live WebGL2 road minimap HUD renderer */

#include "render/hud_render.h"

#ifdef __EMSCRIPTEN__

#include "core/math3d.h"
#include <math.h>
#include <stdlib.h>

typedef struct {
    float x, y;
    float r, g, b, a;
} ds_hud_vtx_t;

typedef struct {
    ds_hud_vtx_t *data;
    size_t count;
    size_t cap;
} ds_hud_buf_t;

static void hb_push(ds_hud_buf_t *b, float x, float y, ds_vec4_t c) {
    if (b->count >= b->cap) {
        size_t nc = b->cap == 0 ? 2048U : b->cap * 2U;
        ds_hud_vtx_t *nx = realloc(b->data, nc * sizeof(ds_hud_vtx_t));
        if (nx == nullptr) return;
        b->data = nx;
        b->cap = nc;
    }
    b->data[b->count++] = (ds_hud_vtx_t){x, y, c.x, c.y, c.z, c.w};
}

static void hb_rect(ds_hud_buf_t *b, float x0, float y0, float x1, float y1, ds_vec4_t c) {
    hb_push(b, x0, y0, c);
    hb_push(b, x1, y0, c);
    hb_push(b, x1, y1, c);
    hb_push(b, x0, y0, c);
    hb_push(b, x1, y1, c);
    hb_push(b, x0, y1, c);
}

static void hb_line_thick(ds_hud_buf_t *b, float x0, float y0, float x1, float y1, float half_w, ds_vec4_t c) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = hypotf(dx, dy);
    if (len < 0.25f) return;
    float nx = (-dy / len) * half_w;
    float ny = (dx / len) * half_w;
    hb_push(b, x0 - nx, y0 - ny, c);
    hb_push(b, x0 + nx, y0 + ny, c);
    hb_push(b, x1 + nx, y1 + ny, c);
    hb_push(b, x0 - nx, y0 - ny, c);
    hb_push(b, x1 + nx, y1 + ny, c);
    hb_push(b, x1 - nx, y1 - ny, c);
}

void ds_hud_init(ds_hud_renderer_t *hud) {
    if (hud == nullptr) return;
    *hud = (ds_hud_renderer_t){};
    glGenVertexArrays(1, &hud->vao);
    glGenBuffers(1, &hud->vbo);
    glBindVertexArray(hud->vao);
    glBindBuffer(GL_ARRAY_BUFFER, hud->vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(ds_hud_vtx_t), (void *)offsetof(ds_hud_vtx_t, x));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(ds_hud_vtx_t), (void *)offsetof(ds_hud_vtx_t, r));
    glBindVertexArray(0);
}

void ds_hud_draw_minimap(
    ds_hud_renderer_t *hud,
    const ds_shaders_t *sh,
    const ds_tile_manager_t *tiles,
    const ds_vehicle_state_t *veh,
    int fb_w,
    int fb_h,
    float dpr,
    bool expanded
) {
    if (hud == nullptr || sh == nullptr || tiles == nullptr || veh == nullptr || fb_w < 100 || fb_h < 100) return;

    float size, x0, x1, y0, y1, world_radius_m;
    if (expanded) {
        size = fminf((float)fb_w, (float)fb_h) * 0.78f;
        x0 = 0.5f * ((float)fb_w - size);
        y0 = 0.5f * ((float)fb_h - size);
        x1 = x0 + size;
        y1 = y0 + size;
        world_radius_m = 460.0f;
    } else {
        size = (fb_w / dpr < 640.0f) ? (122.0f * dpr) : (164.0f * dpr);
        float margin = 14.0f * dpr;
        x1 = (float)fb_w - margin;
        x0 = x1 - size;
        y0 = 64.0f * dpr; /* Below top HUD bar */
        y1 = y0 + size;
        world_radius_m = 165.0f;
    }
    float cx = 0.5f * (x0 + x1);
    float cy = 0.5f * (y0 + y1);

    /* Heading-up rotation: player forward always points UP on the minimap. */
    float px_per_m = (size * 0.5f) / world_radius_m;
    float c_rot = cosf(-veh->yaw_rad);
    float s_rot = sinf(-veh->yaw_rad);

    ds_hud_buf_t buf = {};

    /* Crisp white-theme card border + clean light map backdrop (single atomic VBO batch). */
    float bw = (expanded ? 3.0f : 2.0f) * dpr;
    hb_rect(&buf, x0, y0, x1, y1, (ds_vec4_t){0.74f, 0.80f, 0.88f, 1.0f});
    hb_rect(&buf, x0 + bw, y0 + bw, x1 - bw, y1 - bw, (ds_vec4_t){0.96f, 0.98f, 0.96f, 0.97f});

    /* Draw roads and traffic signal dots from loaded .dsmt tiles. */
    for (int si = 0; si < DS_TILE_CACHE_SLOTS; ++si) {
        const ds_tile_slot_t *slot = &tiles->slots[si];
        if (slot->state != DS_TILE_READY) continue;
        ds_vec3_t toff = ds_tile_mgr_slot_offset(tiles, slot);

        for (uint32_t ri = 0; ri < slot->data.road_count; ++ri) {
            const ds_dsmt_road_t *r = &slot->data.roads[ri];
            if (r->pt_count < 2U) continue;
            bool major = r->road_class <= DS_ROAD_TERTIARY;
            ds_vec4_t col = major
                ? (ds_vec4_t){0.27f, 0.33f, 0.42f, 0.96f}
                : (ds_vec4_t){0.64f, 0.69f, 0.76f, 0.92f};
            float half_w = fmaxf((expanded ? 1.5f : 1.2f) * dpr, r->width_m * 0.48f * px_per_m);

            for (uint32_t pi = 0; pi + 1U < r->pt_count; ++pi) {
                ds_dsmt_pt3_t a = slot->data.road_pts[r->first_pt + pi];
                ds_dsmt_pt3_t b = slot->data.road_pts[r->first_pt + pi + 1U];
                float ax = (a.x + toff.x) - veh->pos.x;
                float az = (a.z + toff.z) - veh->pos.z;
                float bx = (b.x + toff.x) - veh->pos.x;
                float bz = (b.z + toff.z) - veh->pos.z;

                if (fminf(fabsf(ax), fabsf(bx)) > world_radius_m * 1.6f &&
                    fminf(fabsf(az), fabsf(bz)) > world_radius_m * 1.6f) {
                    continue;
                }

                /* Rotate by -veh->yaw_rad so vehicle forward (-Z) maps to minimap UP (-Y screen). */
                float rax = c_rot * ax + s_rot * az;
                float raz = -s_rot * ax + c_rot * az;
                float rbx = c_rot * bx + s_rot * bz;
                float rbz = -s_rot * bx + c_rot * bz;

                hb_line_thick(
                    &buf,
                    cx + rax * px_per_m, cy + raz * px_per_m,
                    cx + rbx * px_per_m, cy + rbz * px_per_m,
                    half_w, col
                );
            }
        }

        /* Subtle red/orange signal dots on minimap. */
        for (uint32_t ti = 0; ti < slot->data.tlight_count; ++ti) {
            const ds_dsmt_tlight_t *tl = &slot->data.tlights[ti];
            float ax = (tl->x + toff.x) - veh->pos.x;
            float az = (tl->z + toff.z) - veh->pos.z;
            if (fabsf(ax) > world_radius_m * 1.4f || fabsf(az) > world_radius_m * 1.4f) continue;
            float rax = c_rot * ax + s_rot * az;
            float raz = -s_rot * ax + c_rot * az;
            float sx = cx + rax * px_per_m;
            float sy = cy + raz * px_per_m;
            float rdot = (expanded ? 3.2f : 2.4f) * dpr;
            hb_rect(&buf, sx - rdot, sy - rdot, sx + rdot, sy + rdot, (ds_vec4_t){0.92f, 0.30f, 0.22f, 0.92f});
        }
    }

    /* Bright blue player directional chevron at minimap center. */
    float ar = (expanded ? 11.0f : 7.5f) * dpr;
    ds_vec4_t blue = {0.08f, 0.39f, 1.0f, 1.0f};
    hb_push(&buf, cx, cy - ar * 1.25f, blue);
    hb_push(&buf, cx - ar * 0.85f, cy + ar * 0.85f, blue);
    hb_push(&buf, cx + ar * 0.85f, cy + ar * 0.85f, blue);

    /* Re-draw outer frame on top of clipped roads so borders stay razor-sharp. */
    ds_vec4_t border_col = expanded
        ? (ds_vec4_t){0.08f, 0.39f, 1.0f, 1.0f}
        : (ds_vec4_t){0.72f, 0.78f, 0.86f, 1.0f};
    hb_rect(&buf, x0, y0, x1, y0 + bw, border_col);
    hb_rect(&buf, x0, y1 - bw, x1, y1, border_col);
    hb_rect(&buf, x0, y0, x0 + bw, y1, border_col);
    hb_rect(&buf, x1 - bw, y0, x1, y1, border_col);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    ds_mat4_t proj = ds_mat4_ortho(0.0f, (float)fb_w, (float)fb_h, 0.0f, -1.0f, 1.0f);
    glUseProgram(sh->hud_prog);
    glUniformMatrix4fv(sh->hud_u_proj, 1, GL_FALSE, proj.m);
    glBindVertexArray(hud->vao);
    glBindBuffer(GL_ARRAY_BUFFER, hud->vbo);

    if (expanded) {
        /* Dim full viewport behind the enlarged overview map card. */
        ds_hud_buf_t dim = {};
        hb_rect(&dim, 0.0f, 0.0f, (float)fb_w, (float)fb_h, (ds_vec4_t){0.06f, 0.09f, 0.16f, 0.56f});
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(dim.count * sizeof(ds_hud_vtx_t)), dim.data, GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)dim.count);
        free(dim.data);
    }

    glEnable(GL_SCISSOR_TEST);
    glScissor((GLint)x0, (GLint)(fb_h - (int)y1), (GLsizei)size, (GLsizei)size);
    if (buf.count > 0) {
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(buf.count * sizeof(ds_hud_vtx_t)), buf.data, GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)buf.count);
    }
    glDisable(GL_SCISSOR_TEST);
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    free(buf.data);
}

void ds_hud_destroy(ds_hud_renderer_t *hud) {
    if (hud == nullptr) return;
    if (hud->vao) glDeleteVertexArrays(1, &hud->vao);
    if (hud->vbo) glDeleteBuffers(1, &hud->vbo);
    *hud = (ds_hud_renderer_t){};
}

#endif /* __EMSCRIPTEN__ */
