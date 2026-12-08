/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Live WebGL2 road minimap HUD renderer (with Route Advisor & trail) */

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

void ds_hud_set_minimap_rect(ds_hud_renderer_t *hud, float css_x, float css_y, float css_size) {
    if (hud == nullptr) return;
    hud->minimap_css_x = css_x;
    hud->minimap_css_y = css_y;
    hud->minimap_css_size = css_size;
}

void ds_hud_draw_minimap(
    ds_hud_renderer_t *hud,
    const ds_shaders_t *sh,
    const ds_tile_manager_t *tiles,
    const ds_vehicle_state_t *veh,
    const ds_ai_traffic_t *traffic,
    const ds_roadworks_t *roadworks,
    const ds_transit_t *transit,
    const ds_maneuvers_t *maneuvers,
    const ds_route_t *route,
    const ds_driven_trail_t *trail,
    uint16_t poi_filter_mask,
    int fb_w,
    int fb_h,
    float dpr
) {
    if (hud == nullptr || sh == nullptr || tiles == nullptr || veh == nullptr || fb_w < 100 || fb_h < 100) return;

    float css_w = (float)fb_w / fmaxf(dpr, 0.5f);
    float css_h = (float)fb_h / fmaxf(dpr, 0.5f);
    float size_css = (hud->minimap_css_size >= 64.0f)
        ? hud->minimap_css_size
        : ((css_w < 640.0f || css_h < 500.0f) ? 108.0f : 148.0f);
    float x0_css = (hud->minimap_css_size >= 64.0f)
        ? hud->minimap_css_x
        : (css_w - size_css - 12.0f);
    float y0_css = (hud->minimap_css_size >= 64.0f)
        ? hud->minimap_css_y
        : 56.0f;

    float size = size_css * dpr;
    float x0 = ds_clampf(x0_css * dpr, 0.0f, fmaxf(0.0f, (float)fb_w - size));
    float y0 = ds_clampf(y0_css * dpr, 0.0f, fmaxf(0.0f, (float)fb_h - size));
    float x1 = x0 + size;
    float y1 = y0 + size;
    float cx = 0.5f * (x0 + x1);
    float cy = 0.5f * (y0 + y1);

    float world_radius_m = 170.0f;
    float px_per_m = (size * 0.5f) / world_radius_m;
    float c_rot = cosf(-veh->yaw_rad);
    float s_rot = sinf(-veh->yaw_rad);

    ds_hud_buf_t buf = {};

    /* Clean light circular map backdrop (anti-aliased circular clipping applied in DS_HUD_FS). */
    hb_rect(&buf, x0, y0, x1, y1, (ds_vec4_t){0.96f, 0.98f, 0.96f, 0.94f});

    /* 1. Streets & signals from loaded .dsmt tiles. */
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
            float half_w = fmaxf(1.2f * dpr, r->width_m * 0.46f * px_per_m);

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

                float rax = c_rot * ax + s_rot * az;
                float raz = -s_rot * ax + c_rot * az;
                float rbx = c_rot * bx + s_rot * bz;
                float rbz = -s_rot * bx + c_rot * bz;

                hb_line_thick(&buf, cx + rax * px_per_m, cy + raz * px_per_m, cx + rbx * px_per_m, cy + rbz * px_per_m, half_w, col);
            }
        }

        /* Real OSM/GTFS tram tracks (golden rail corridor). */
        for (uint32_t pi_r = 0; pi_r < slot->data.pt_route_count; ++pi_r) {
            const ds_dsmt_pt_route_t *pr = &slot->data.pt_routes[pi_r];
            if (pr->kind != DS_PT_TRAM || pr->pt_count < 2U) continue;
            if (pr->first_pt + pr->pt_count > slot->data.pt_pt_count) continue;
            ds_vec4_t tram_col = {0.82f, 0.58f, 0.08f, 0.94f};
            for (uint32_t pi = 0; pi + 1U < pr->pt_count; ++pi) {
                ds_dsmt_pt3_t a = slot->data.pt_pts[pr->first_pt + pi];
                ds_dsmt_pt3_t b = slot->data.pt_pts[pr->first_pt + pi + 1U];
                float ax = (a.x + toff.x) - veh->pos.x;
                float az = (a.z + toff.z) - veh->pos.z;
                float bx = (b.x + toff.x) - veh->pos.x;
                float bz = (b.z + toff.z) - veh->pos.z;
                if (fminf(fabsf(ax), fabsf(bx)) > world_radius_m * 1.6f &&
                    fminf(fabsf(az), fabsf(bz)) > world_radius_m * 1.6f) {
                    continue;
                }
                float rax = c_rot * ax + s_rot * az;
                float raz = -s_rot * ax + c_rot * az;
                float rbx = c_rot * bx + s_rot * bz;
                float rbz = -s_rot * bx + c_rot * bz;
                hb_line_thick(&buf, cx + rax * px_per_m, cy + raz * px_per_m, cx + rbx * px_per_m, cy + rbz * px_per_m, 1.5f * dpr, tram_col);
            }
        }

        /* Real OSM Haltestellen (German green-yellow H markers, controlled by Public Transit Stops POI). */
        if ((poi_filter_mask & DS_POI_MASK_TRANSIT) != 0U) {
            for (uint32_t si_p = 0; si_p < slot->data.pt_stop_count; ++si_p) {
                const ds_dsmt_pt_stop_t *st = &slot->data.pt_stops[si_p];
                float ax = (st->x + toff.x) - veh->pos.x;
                float az = (st->z + toff.z) - veh->pos.z;
                if (fabsf(ax) > world_radius_m * 1.3f || fabsf(az) > world_radius_m * 1.3f) continue;
                float rax = c_rot * ax + s_rot * az;
                float raz = -s_rot * ax + c_rot * az;
                float sx = cx + rax * px_per_m;
                float sy = cy + raz * px_per_m;
                float rdot = 2.4f * dpr;
                hb_rect(&buf, sx - rdot - 0.7f * dpr, sy - rdot - 0.7f * dpr, sx + rdot + 0.7f * dpr, sy + rdot + 0.7f * dpr, (ds_vec4_t){0.08f, 0.45f, 0.22f, 0.96f});
                hb_rect(&buf, sx - rdot, sy - rdot, sx + rdot, sy + rdot, (ds_vec4_t){0.98f, 0.84f, 0.14f, 0.98f});
            }
        }

        for (uint32_t ti = 0; ti < slot->data.tlight_count; ++ti) {
            const ds_dsmt_tlight_t *tl = &slot->data.tlights[ti];
            float ax = (tl->x + toff.x) - veh->pos.x;
            float az = (tl->z + toff.z) - veh->pos.z;
            if (fabsf(ax) > world_radius_m * 1.4f || fabsf(az) > world_radius_m * 1.4f) continue;
            float rax = c_rot * ax + s_rot * az;
            float raz = -s_rot * ax + c_rot * az;
            float sx = cx + rax * px_per_m;
            float sy = cy + raz * px_per_m;
            float rdot = 2.3f * dpr;
            hb_rect(&buf, sx - rdot, sy - rdot, sx + rdot, sy + rdot, (ds_vec4_t){0.92f, 0.30f, 0.22f, 0.92f});
        }
    }

    /* 2. Driven route trail (emerald green line). */
    if (trail != nullptr && trail->count >= 2U) {
        size_t start_i = (trail->count == DS_TRAIL_MAX_PTS) ? trail->head : 0U;
        ds_vec4_t trail_col = {0.09f, 0.66f, 0.42f, 0.85f};
        for (size_t k = 0; k + 1U < trail->count; ++k) {
            ds_latlon_t la = trail->pts[(start_i + k) % DS_TRAIL_MAX_PTS];
            ds_latlon_t lb = trail->pts[(start_i + k + 1U) % DS_TRAIL_MAX_PTS];
            ds_vec3_t pa = ds_geo_to_local(&tiles->world_origin, la, 0.0f);
            ds_vec3_t pb = ds_geo_to_local(&tiles->world_origin, lb, 0.0f);
            float ax = pa.x - veh->pos.x, az = pa.z - veh->pos.z;
            float bx = pb.x - veh->pos.x, bz = pb.z - veh->pos.z;
            if (fminf(fabsf(ax), fabsf(bx)) > world_radius_m * 1.6f &&
                fminf(fabsf(az), fabsf(bz)) > world_radius_m * 1.6f) {
                continue;
            }
            float rax = c_rot * ax + s_rot * az, raz = -s_rot * ax + c_rot * az;
            float rbx = c_rot * bx + s_rot * bz, rbz = -s_rot * bx + c_rot * bz;
            hb_line_thick(&buf, cx + rax * px_per_m, cy + raz * px_per_m, cx + rbx * px_per_m, cy + rbz * px_per_m, 1.8f * dpr, trail_col);
        }
    }

    /* 3. Active A->B Route Advisor navigation ribbon (bright blue line). */
    if (route != nullptr && route->active && route->pt_count >= 2U) {
        ds_vec4_t nav_col = {0.10f, 0.45f, 1.0f, 0.96f};
        size_t start_i = route->progress_idx > 1U ? route->progress_idx - 1U : 0U;
        for (size_t i = start_i; i + 1U < route->pt_count; ++i) {
            ds_vec3_t pa = ds_geo_to_local(&tiles->world_origin, route->pts[i], 0.0f);
            ds_vec3_t pb = ds_geo_to_local(&tiles->world_origin, route->pts[i + 1U], 0.0f);
            float ax = pa.x - veh->pos.x, az = pa.z - veh->pos.z;
            float bx = pb.x - veh->pos.x, bz = pb.z - veh->pos.z;
            if (fminf(fabsf(ax), fabsf(bx)) > world_radius_m * 1.7f &&
                fminf(fabsf(az), fabsf(bz)) > world_radius_m * 1.7f) {
                continue;
            }
            float rax = c_rot * ax + s_rot * az, raz = -s_rot * ax + c_rot * az;
            float rbx = c_rot * bx + s_rot * bz, rbz = -s_rot * bx + c_rot * bz;
            hb_line_thick(&buf, cx + rax * px_per_m, cy + raz * px_per_m, cx + rbx * px_per_m, cy + rbz * px_per_m, 2.8f * dpr, nav_col);
        }
    }

    /* 3a. Active RSA 21 roadworks (yellow/red hazard bars). */
    if (roadworks != nullptr) {
        ds_vec4_t wz_rim = {0.82f, 0.16f, 0.10f, 0.98f};
        ds_vec4_t wz_col = {0.99f, 0.80f, 0.12f, 0.98f};
        for (int i = 0; i < DS_MAX_ROADWORKS; ++i) {
            const ds_roadwork_t *z = &roadworks->zones[i];
            if (!z->active) continue;
            float ax = z->start_pos.x - veh->pos.x, az = z->start_pos.z - veh->pos.z;
            float bx = z->end_pos.x - veh->pos.x, bz = z->end_pos.z - veh->pos.z;
            if (fminf(fabsf(ax), fabsf(bx)) > world_radius_m * 1.2f &&
                fminf(fabsf(az), fabsf(bz)) > world_radius_m * 1.2f) continue;
            float rax = c_rot * ax + s_rot * az, raz = -s_rot * ax + c_rot * az;
            float rbx = c_rot * bx + s_rot * bz, rbz = -s_rot * bx + c_rot * bz;
            hb_line_thick(&buf, cx + rax * px_per_m, cy + raz * px_per_m, cx + rbx * px_per_m, cy + rbz * px_per_m, 4.8f * dpr, wz_rim);
            hb_line_thick(&buf, cx + rax * px_per_m, cy + raz * px_per_m, cx + rbx * px_per_m, cy + rbz * px_per_m, 3.0f * dpr, wz_col);
        }
    }

    /* 3b. Live nearby AI traffic vehicles (amber directional dots). */
    if (traffic != nullptr) {
        ds_vec4_t ai_col = {0.96f, 0.56f, 0.08f, 0.98f};
        ds_vec4_t ai_rim = {0.20f, 0.24f, 0.30f, 0.95f};
        float rdot = 2.7f * dpr;
        for (int i = 0; i < DS_AI_MAX_VEHICLES; ++i) {
            const ds_ai_vehicle_t *c = &traffic->cars[i];
            if (!c->active) continue;
            float ax = c->pos.x - veh->pos.x;
            float az = c->pos.z - veh->pos.z;
            if (fabsf(ax) > world_radius_m * 1.1f || fabsf(az) > world_radius_m * 1.1f) continue;
            float rax = c_rot * ax + s_rot * az;
            float raz = -s_rot * ax + c_rot * az;
            float sx = cx + rax * px_per_m;
            float sy = cy + raz * px_per_m;
            hb_rect(&buf, sx - rdot - 0.8f * dpr, sy - rdot - 0.8f * dpr, sx + rdot + 0.8f * dpr, sy + rdot + 0.8f * dpr, ai_rim);
            hb_rect(&buf, sx - rdot, sy - rdot, sx + rdot, sy + rdot, ai_col);
        }
    }

    /* 3c. Public Transit (NVV Bus in teal, KVG Tram in bright gold). */
    if (transit != nullptr) {
        ds_vec4_t rim = {0.10f, 0.14f, 0.22f, 0.98f};
        float rtr = 4.0f * dpr;
        for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
            const ds_transit_veh_t *tv = &transit->vehs[i];
            if (!tv->active) continue;
            float ax = tv->pos.x - veh->pos.x;
            float az = tv->pos.z - veh->pos.z;
            if (fabsf(ax) > world_radius_m * 1.15f || fabsf(az) > world_radius_m * 1.15f) continue;
            float rax = c_rot * ax + s_rot * az;
            float raz = -s_rot * ax + c_rot * az;
            float sx = cx + rax * px_per_m;
            float sy = cy + raz * px_per_m;
            ds_vec4_t col = (tv->kind == DS_TRANSIT_TRAM)
                ? (ds_vec4_t){0.98f, 0.78f, 0.08f, 1.0f}
                : (ds_vec4_t){0.04f, 0.66f, 0.78f, 1.0f};
            hb_rect(&buf, sx - rtr - 1.0f * dpr, sy - rtr - 1.0f * dpr, sx + rtr + 1.0f * dpr, sy + rtr + 1.0f * dpr, rim);
            hb_rect(&buf, sx - rtr, sy - rtr, sx + rtr, sy + rtr, col);
        }
    }

    /* 3d. Active Driving School Maneuver target bay (bright emerald outline). */
    if (maneuvers != nullptr && maneuvers->state != DS_MAN_STATE_IDLE && maneuvers->has_bay) {
        ds_vec4_t bay_col = maneuvers->aligned_in_bay
            ? (ds_vec4_t){0.08f, 0.82f, 0.36f, 1.0f}
            : (ds_vec4_t){0.06f, 0.72f, 0.62f, 0.96f};
        float bs = sinf(maneuvers->bay_yaw_rad);
        float bc = cosf(maneuvers->bay_yaw_rad);
        float hw = maneuvers->bay_width_m * 0.5f;
        float hl = maneuvers->bay_length_m * 0.5f;
        const float cx_l[4] = {-hw, hw, hw, -hw};
        const float cz_l[4] = {-hl, -hl, hl, hl};
        float sx_p[4], sy_p[4];
        for (int k = 0; k < 4; ++k) {
            float wx = maneuvers->bay_center.x + bc * cx_l[k] + bs * cz_l[k] - veh->pos.x;
            float wz = maneuvers->bay_center.z - bs * cx_l[k] + bc * cz_l[k] - veh->pos.z;
            float rx = c_rot * wx + s_rot * wz;
            float rz = -s_rot * wx + c_rot * wz;
            sx_p[k] = cx + rx * px_per_m;
            sy_p[k] = cy + rz * px_per_m;
        }
        for (int k = 0; k < 4; ++k) {
            int n = (k + 1) % 4;
            hb_line_thick(&buf, sx_p[k], sy_p[k], sx_p[n], sy_p[n], 2.4f * dpr, bay_col);
        }
    }

    /* 4. Bright blue player directional chevron at minimap center. */
    float ar = 7.5f * dpr;
    ds_vec4_t blue = {0.08f, 0.39f, 1.0f, 1.0f};
    hb_push(&buf, cx, cy - ar * 1.25f, blue);
    hb_push(&buf, cx - ar * 0.85f, cy + ar * 0.85f, blue);
    hb_push(&buf, cx + ar * 0.85f, cy + ar * 0.85f, blue);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_SCISSOR_TEST);
    glScissor((GLint)floorf(x0), (GLint)(fb_h - (int)ceilf(y1)), (GLsizei)ceilf(size) + 2, (GLsizei)ceilf(size) + 2);

    ds_mat4_t proj = ds_mat4_ortho(0.0f, (float)fb_w, (float)fb_h, 0.0f, -1.0f, 1.0f);
    glUseProgram(sh->hud_prog);
    glUniformMatrix4fv(sh->hud_u_proj, 1, GL_FALSE, proj.m);
    glUniform4f(sh->hud_u_clip_circle, cx, cy, fmaxf(4.0f, size * 0.5f - 1.5f * dpr), 0.0f);
    glBindVertexArray(hud->vao);
    glBindBuffer(GL_ARRAY_BUFFER, hud->vbo);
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
