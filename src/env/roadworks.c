/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — German RSA 21 roadworks (Baustellen) engine */

#include "env/roadworks.h"
#include "map/road_surface.h"

#include <math.h>
#include <string.h>

void ds_roadworks_init(ds_roadworks_t *rw) {
    if (rw == nullptr) return;
    memset(rw, 0, sizeof(*rw));
}

void ds_roadworks_clear(ds_roadworks_t *rw) {
    if (rw == nullptr) return;
    memset(rw, 0, sizeof(*rw));
}

static bool has_nearby_zone(const ds_roadworks_t *rw, float x, float z, float min_dist) {
    float md2 = min_dist * min_dist;
    for (int i = 0; i < DS_MAX_ROADWORKS; ++i) {
        if (!rw->zones[i].active) continue;
        float dx = rw->zones[i].center_pos.x - x;
        float dz = rw->zones[i].center_pos.z - z;
        if (dx * dx + dz * dz < md2) return true;
    }
    return false;
}

static uint32_t road_hash(uint32_t tx, uint32_t ty, uint32_t ri) {
    uint32_t h = tx * 374761393U ^ ty * 668265263U ^ (ri * 2246822519U);
    h ^= h >> 13;
    h *= 1274126177U;
    return h ^ (h >> 16);
}

void ds_roadworks_step(
    ds_roadworks_t *rw,
    const ds_world_view_t *world,
    ds_vehicle_state_t *player,
    const ds_vehicle_def_t *player_def,
    bool enabled,
    float dt
) {
    if (rw == nullptr) return;
    dt = ds_clampf(dt, 0.0f, 0.1f);
    rw->beacon_clock += dt;
    if (rw->beacon_clock > 10000.0f) rw->beacon_clock -= 10000.0f;

    rw->player_in_workzone = false;
    rw->player_hit_barrier = false;
    rw->active_workzone_limit_kmh = 0U;

    if (!enabled) {
        if (rw->active_count > 0U) ds_roadworks_clear(rw);
        return;
    }
    if (world == nullptr || world->tile_count == 0U || player == nullptr) return;

    /* 1. Despawn zones far from player or whose tile unloaded */
    for (int i = 0; i < DS_MAX_ROADWORKS; ++i) {
        ds_roadwork_t *z = &rw->zones[i];
        if (!z->active) continue;
        float d = hypotf(z->center_pos.x - player->pos.x, z->center_pos.z - player->pos.z);
        bool tile_found = false;
        for (size_t ti = 0; ti < world->tile_count; ++ti) {
            if (world->tiles[ti].tile_x == z->tile_x && world->tiles[ti].tile_y == z->tile_y) {
                tile_found = true;
                break;
            }
        }
        if (!tile_found || d > 420.0f) {
            z->active = false;
        }
    }

    /* 2. Spawn deterministic RSA 21 roadworks along wide non-bridge urban segments */
    uint8_t count = 0U;
    for (int i = 0; i < DS_MAX_ROADWORKS; ++i) {
        if (rw->zones[i].active) count++;
    }

    if (count < DS_MAX_ROADWORKS) {
        for (int pass = 0; pass < 2 && count < DS_MAX_ROADWORKS; ++pass) {
            if (pass == 1 && count > 0U) break;
            for (size_t ti = 0; ti < world->tile_count && count < DS_MAX_ROADWORKS; ++ti) {
                const ds_world_tile_ref_t *tref = &world->tiles[ti];
                const ds_tile_data_t *tile = tref->tile;
                if (tile == nullptr || tile->road_count == 0U) continue;

                for (uint32_t ri = 0; ri < tile->road_count && count < DS_MAX_ROADWORKS; ++ri) {
                    if (pass == 1 && count > 0U) break;
                    const ds_dsmt_road_t *r = &tile->roads[ri];
                    if (r->pt_count < 2U) continue;
                    if (r->road_class == DS_ROAD_SERVICE || r->road_class == DS_ROAD_LIVING_STREET) continue;
                    if ((r->flags & (DS_ROAD_FLAG_BRIDGE | DS_ROAD_FLAG_TUNNEL | DS_ROAD_FLAG_ROUNDABOUT)) != 0U) continue;
                    if (r->width_m < 5.6f) continue;

                    /* Deterministic selection (~27% of qualifying roads on pass 0; fallback pass 1 guarantees 1 nearby) */
                    if (pass == 0 && (road_hash(tref->tile_x, tref->tile_y, ri) % 11U) > 2U) continue;

                for (uint32_t si = 0; si + 1U < r->pt_count; ++si) {
                    ds_dsmt_pt3_t p0 = tile->road_pts[r->first_pt + si];
                    ds_dsmt_pt3_t p1 = tile->road_pts[r->first_pt + si + 1U];
                    float x0 = p0.x * tref->scale.x + tref->offset.x;
                    float z0 = p0.z * tref->scale.z + tref->offset.z;
                    float x1 = p1.x * tref->scale.x + tref->offset.x;
                    float z1 = p1.z * tref->scale.z + tref->offset.z;
                    float dx = x1 - x0;
                    float dz = z1 - z0;
                    float seg_len = hypotf(dx, dz);
                    if (seg_len < 16.0f) continue;

                    float cx = 0.5f * (x0 + x1);
                    float cz = 0.5f * (z0 + z1);
                    float dp = hypotf(cx - player->pos.x, cz - player->pos.z);
                    /* Keep initial spawn clear (>= 34 m) and within visible driving range (<= 290 m) */
                    if (dp < 34.0f || dp > 290.0f) continue;
                    if (has_nearby_zone(rw, cx, cz, 125.0f)) continue;

                    int slot = -1;
                    for (int k = 0; k < DS_MAX_ROADWORKS; ++k) {
                        if (!rw->zones[k].active) { slot = k; break; }
                    }
                    if (slot < 0) break;

                    float ux = dx / seg_len;
                    float uz = dz / seg_len;
                    float wz_len = ds_clampf(seg_len - 4.0f, 12.0f, 34.0f);
                    float half_l = wz_len * 0.5f;

                    float sx = cx - ux * half_l;
                    float sz = cz - uz * half_l;
                    float ex = cx + ux * half_l;
                    float ez = cz + uz * half_l;

                    float t_s = ds_clampf(0.5f - half_l / seg_len, 0.0f, 1.0f);
                    float t_e = ds_clampf(0.5f + half_l / seg_len, 0.0f, 1.0f);
                    float sy = ds_road_surface_eval(tile, r, p0, p1, t_s, (sx - tref->offset.x) / tref->scale.x, (sz - tref->offset.z) / tref->scale.z);
                    float ey = ds_road_surface_eval(tile, r, p0, p1, t_e, (ex - tref->offset.x) / tref->scale.x, (ez - tref->offset.z) / tref->scale.z);
                    float cy = ds_road_surface_eval(tile, r, p0, p1, 0.5f, (cx - tref->offset.x) / tref->scale.x, (cz - tref->offset.z) / tref->scale.z);

                    rw->zones[slot] = (ds_roadwork_t){
                        .active = true,
                        .tile_x = tref->tile_x,
                        .tile_y = tref->tile_y,
                        .road_idx = ri,
                        .start_pos = {sx, sy, sz},
                        .end_pos = {ex, ey, ez},
                        .center_pos = {cx, cy, cz},
                        .dir_x = ux,
                        .dir_z = uz,
                        .right_x = -uz,
                        .right_z = ux,
                        .length_m = wz_len,
                        .road_half_w = r->width_m * 0.5f,
                        .speed_limit_kmh = 30U,
                    };
                    count++;
                    break;
                }
                }
            }
        }
    }

    rw->active_count = count;

    /* 3. Evaluate player presence inside workzone corridor + barrier collision */
    float p_rad = (player_def ? player_def->width_m * 0.45f : 0.85f);
    for (int i = 0; i < DS_MAX_ROADWORKS; ++i) {
        const ds_roadwork_t *z = &rw->zones[i];
        if (!z->active) continue;

        float rx = player->pos.x - z->center_pos.x;
        float rz = player->pos.z - z->center_pos.z;
        float along = rx * z->dir_x + rz * z->dir_z;
        float lat = rx * z->right_x + rz * z->right_z;

        /* Workzone speed-limit zone extends 12m ahead/behind barriers */
        if (fabsf(along) <= z->length_m * 0.5f + 12.0f && fabsf(lat) <= z->road_half_w + 2.5f) {
            rw->player_in_workzone = true;
            rw->active_workzone_limit_kmh = z->speed_limit_kmh;
        }

        /* Physical closed-right-lane barrier box (+lat side of road) */
        float bar_half_l = z->length_m * 0.42f;
        float bar_lat_min = 0.25f;
        float bar_lat_max = z->road_half_w + 0.35f;
        if (fabsf(along) < bar_half_l + p_rad && lat > bar_lat_min - p_rad && lat < bar_lat_max + p_rad) {
            /* Push player gently out onto the open left/bypass lane */
            float push = (bar_lat_min - p_rad) - lat;
            if (lat > (bar_lat_min + bar_lat_max) * 0.5f) {
                push = (bar_lat_max + p_rad) - lat;
            }
            player->pos.x += z->right_x * push * 0.85f;
            player->pos.z += z->right_z * push * 0.85f;
            if (fabsf(player->speed_mps) > 2.0f) {
                player->speed_mps *= 0.45f;
                rw->player_hit_barrier = true;
            }
        }
    }
}

uint16_t ds_roadworks_query_limit(const ds_roadworks_t *rw, ds_vec3_t pos) {
    if (rw == nullptr || rw->active_count == 0U) return 0U;
    for (int i = 0; i < DS_MAX_ROADWORKS; ++i) {
        const ds_roadwork_t *z = &rw->zones[i];
        if (!z->active) continue;
        float rx = pos.x - z->center_pos.x;
        float rz = pos.z - z->center_pos.z;
        float along = rx * z->dir_x + rz * z->dir_z;
        float lat = rx * z->right_x + rz * z->right_z;
        if (fabsf(along) <= z->length_m * 0.5f + 18.0f && fabsf(lat) <= z->road_half_w + 3.0f) {
            return z->speed_limit_kmh;
        }
    }
    return 0U;
}
