/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Pure C23 AI Road Traffic Engine implementation */

#include "traffic/ai_traffic.h"

#include "map/road_surface.h"
#include "map/traffic_lights.h"

#include <math.h>
#include <string.h>

static uint32_t rng_next(uint32_t *state) {
    uint32_t x = *state;
    if (x == 0U) x = 0xA341316CU;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static float rng_f01(uint32_t *state) {
    return (float)(rng_next(state) & 0xFFFFU) / 65535.0f;
}

static bool road_is_ai_drivable(const ds_dsmt_road_t *r) {
    if (r == nullptr || r->pt_count < 2U) return false;
    return r->road_class >= DS_ROAD_MOTORWAY && r->road_class <= DS_ROAD_UNCLASSIFIED;
}

ds_vec3_t ds_ai_palette_color(uint8_t color_idx) {
    static const ds_vec3_t PALETTE[10] = {
        {0.88f, 0.90f, 0.92f}, /* Alpine White */
        {0.68f, 0.72f, 0.77f}, /* Mineral Silver */
        {0.14f, 0.16f, 0.20f}, /* Deep Obsidian Black */
        {0.10f, 0.28f, 0.58f}, /* Atlantic Blue */
        {0.62f, 0.12f, 0.16f}, /* Hyacinth Red */
        {0.34f, 0.38f, 0.43f}, /* Graphite Metallic */
        {0.11f, 0.36f, 0.24f}, /* Forest Green */
        {0.92f, 0.74f, 0.10f}, /* German Parcel Yellow */
        {0.24f, 0.48f, 0.66f}, /* Glacier Blue */
        {0.44f, 0.16f, 0.24f}, /* Burgundy Metallic */
    };
    return PALETTE[color_idx % 10U];
}

static float angle_diff(float a, float b) {
    float d = fmodf(a - b + DS_PI_F, 2.0f * DS_PI_F);
    if (d < 0.0f) d += 2.0f * DS_PI_F;
    return d - DS_PI_F;
}

static const ds_world_tile_ref_t *find_tile_ref(
    const ds_world_view_t *world,
    uint32_t tile_x,
    uint32_t tile_y
) {
    if (world == nullptr) return nullptr;
    for (size_t i = 0; i < world->tile_count; ++i) {
        const ds_world_tile_ref_t *t = &world->tiles[i];
        if (t->tile != nullptr && t->tile_x == tile_x && t->tile_y == tile_y) {
            return t;
        }
    }
    return nullptr;
}

/* Walks along a road polyline by signed distance delta_m (across adjacent segments!)
 * and evaluates road surface elevation at the shifted axle position so pitch never spikes
 * at short curve vertices.
 */
static float sample_road_axle_y(
    const ds_world_tile_ref_t *tref,
    const ds_dsmt_road_t *r,
    uint32_t seg_idx,
    float seg_t,
    int8_t dir,
    float delta_m,
    float lane_off,
    float *out_travel_m
) {
    float sx = tref->scale.x > 0.01f ? tref->scale.x : 1.0f;
    float sz = tref->scale.z > 0.01f ? tref->scale.z : 1.0f;

    uint32_t cur_seg = seg_idx;
    float cur_t = ds_clampf(seg_t, 0.0f, 1.0f);
    float rem = fabsf(delta_m);
    int8_t walk_dir = (delta_m >= 0.0f) ? dir : (int8_t)(-dir);
    float walked = 0.0f;

    for (int iter = 0; iter < 6 && rem > 1e-3f; ++iter) {
        ds_dsmt_pt3_t p0 = tref->tile->road_pts[r->first_pt + cur_seg];
        ds_dsmt_pt3_t p1 = tref->tile->road_pts[r->first_pt + cur_seg + 1U];
        float len = hypotf((p1.x - p0.x) * sx, (p1.z - p0.z) * sz);
        if (len < 0.05f) break;

        /* Convert cur_t (in travel dir) into raw polyline parameter u in [0, 1] */
        float u = (dir > 0) ? cur_t : (1.0f - cur_t);
        float avail = (walk_dir > 0) ? ((1.0f - u) * len) : (u * len);
        if (rem <= avail || avail < 1e-3f) {
            float step = fminf(rem, avail);
            float du = step / len;
            u = ds_clampf(u + (walk_dir > 0 ? du : -du), 0.0f, 1.0f);
            cur_t = (dir > 0) ? u : (1.0f - u);
            walked += step;
            rem -= step;
            break;
        }
        walked += avail;
        rem -= avail;
        if (walk_dir > 0) {
            if (cur_seg + 2U < r->pt_count) {
                cur_seg++;
                cur_t = (dir > 0) ? 0.0f : 1.0f;
            } else {
                cur_t = (dir > 0) ? 1.0f : 0.0f;
                break;
            }
        } else {
            if (cur_seg > 0U) {
                cur_seg--;
                cur_t = (dir > 0) ? 1.0f : 0.0f;
            } else {
                cur_t = (dir > 0) ? 0.0f : 1.0f;
                break;
            }
        }
    }

    ds_dsmt_pt3_t p0 = tref->tile->road_pts[r->first_pt + cur_seg];
    ds_dsmt_pt3_t p1 = tref->tile->road_pts[r->first_pt + cur_seg + 1U];
    float dx = (dir > 0) ? ((p1.x - p0.x) * sx) : ((p0.x - p1.x) * sx);
    float dz = (dir > 0) ? ((p1.z - p0.z) * sz) : ((p0.z - p1.z) * sz);
    float len = hypotf(dx, dz);
    float rx = (len > 0.05f) ? (-dz / len) : 1.0f;
    float rz = (len > 0.05f) ? (dx / len) : 0.0f;
    float u = (dir > 0) ? ds_clampf(cur_t, 0.0f, 1.0f) : (1.0f - ds_clampf(cur_t, 0.0f, 1.0f));
    float lx = p0.x + (p1.x - p0.x) * u + (rx * lane_off) / sx;
    float lz = p0.z + (p1.z - p0.z) * u + (rz * lane_off) / sz;
    if (out_travel_m) *out_travel_m = walked;
    return ds_road_surface_eval(tref->tile, r, p0, p1, u, lx, lz) + tref->offset.y;
}

/* Evaluates world position, heading, smooth multi-segment wheelbase pitch, and lateral cross-slope roll. */
static bool eval_ai_pose(
    const ds_world_tile_ref_t *tref,
    uint32_t road_idx,
    uint32_t seg_idx,
    float seg_t,
    int8_t dir,
    float drive_sign,
    ds_vec3_t *out_pos,
    float *out_yaw,
    float *out_pitch,
    float *out_roll,
    float *out_seg_len
) {
    if (tref == nullptr || tref->tile == nullptr || road_idx >= tref->tile->road_count) return false;
    const ds_dsmt_road_t *r = &tref->tile->roads[road_idx];
    if (r->pt_count < 2U || seg_idx + 1U >= r->pt_count) return false;

    float sx = tref->scale.x > 0.01f ? tref->scale.x : 1.0f;
    float sz = tref->scale.z > 0.01f ? tref->scale.z : 1.0f;

    ds_dsmt_pt3_t p0 = tref->tile->road_pts[r->first_pt + seg_idx];
    ds_dsmt_pt3_t p1 = tref->tile->road_pts[r->first_pt + seg_idx + 1U];

    float ax = p0.x * sx + tref->offset.x;
    float az = p0.z * sz + tref->offset.z;
    float bx = p1.x * sx + tref->offset.x;
    float bz = p1.z * sz + tref->offset.z;

    float dx = (dir > 0) ? (bx - ax) : (ax - bx);
    float dz = (dir > 0) ? (bz - az) : (az - bz);
    float len = hypotf(dx, dz);
    if (len < 0.05f) return false;

    float ux = dx / len;
    float uz = dz / len;
    float rx = -uz;
    float rz = ux;

    float u = (dir > 0) ? ds_clampf(seg_t, 0.0f, 1.0f) : (1.0f - ds_clampf(seg_t, 0.0f, 1.0f));
    float cx = ax + (bx - ax) * u;
    float cz = az + (bz - az) * u;

    float lane_off = 0.0f;
    if ((r->flags & DS_ROAD_FLAG_ONEWAY) == 0U && r->width_m >= 4.2f) {
        float total_lanes = (float)(r->lanes_fwd + r->lanes_bwd);
        float lw = (total_lanes > 0.0f) ? (r->width_m / total_lanes) : (r->width_m * 0.5f);
        lane_off = drive_sign * ds_clampf(lw * 0.5f, 1.25f, 1.85f);
    }

    float wx = cx + rx * lane_off;
    float wz = cz + rz * lane_off;

    float lx = (wx - tref->offset.x) / sx;
    float lz = (wz - tref->offset.z) / sz;
    float wy_c = ds_road_surface_eval(tref->tile, r, p0, p1, u, lx, lz) + tref->offset.y;

    /* Multi-segment front/rear axle sampling across ~2.8 m wheelbase eliminates vertex pitch jitter. */
    float dist_f = 0.0f;
    float dist_r = 0.0f;
    float wy_f = sample_road_axle_y(tref, r, seg_idx, seg_t, dir, 1.40f, lane_off, &dist_f);
    float wy_r = sample_road_axle_y(tref, r, seg_idx, seg_t, dir, -1.40f, lane_off, &dist_r);
    float span = dist_f + dist_r;
    float pitch = (span > 0.40f) ? atanf(ds_clampf((wy_f - wy_r) / span, -0.22f, 0.22f)) : 0.0f;

    /* Subtle cross-slope roll across 1.6 m track width */
    float wy_l = ds_road_surface_eval(tref->tile, r, p0, p1, u, lx - (rx * 0.80f) / sx, lz - (rz * 0.80f) / sz) + tref->offset.y;
    float wy_rt = ds_road_surface_eval(tref->tile, r, p0, p1, u, lx + (rx * 0.80f) / sx, lz + (rz * 0.80f) / sz) + tref->offset.y;
    float roll = atanf(ds_clampf((wy_rt - wy_l) / 1.60f, -0.14f, 0.14f));

    /* Smooth wheel-averaged chassis contact height (never bounces on sharp crests) */
    float wy = 0.5f * (wy_c + 0.5f * (wy_f + wy_r)) + DS_TIRE_SURFACE_BIAS_M;
    if (wy < wy_c + DS_TIRE_SURFACE_BIAS_M - 0.025f) wy = wy_c + DS_TIRE_SURFACE_BIAS_M - 0.025f;

    if (out_pos) *out_pos = (ds_vec3_t){wx, wy, wz};
    if (out_yaw) *out_yaw = atan2f(-ux, -uz);
    if (out_pitch) *out_pitch = pitch;
    if (out_roll) *out_roll = roll;
    if (out_seg_len) *out_seg_len = len;
    return true;
}

static float road_target_speed_mps(const ds_dsmt_road_t *r, const ds_country_profile_t *country) {
    uint16_t lim = r->speed_limit_kmh;
    if (lim == 0U) {
        if (r->road_class == DS_ROAD_LIVING_STREET) lim = country ? country->limit_living_street_kmh : 7U;
        else if (r->road_class == DS_ROAD_RESIDENTIAL) lim = 30U;
        else if (r->road_class == DS_ROAD_MOTORWAY) lim = 110U;
        else if (r->road_class <= DS_ROAD_SECONDARY) lim = country ? country->limit_urban_kmh : 50U;
        else lim = 40U;
    }
    if (lim > 115U) lim = 115U;
    if (lim < 10U) lim = 10U;
    return ((float)lim / 3.6f) * 0.92f;
}

static bool pick_next_road(
    ds_ai_traffic_t *tr,
    const ds_world_view_t *world,
    ds_ai_vehicle_t *car,
    ds_vec3_t end_pt,
    float cur_ux,
    float cur_uz
) {
    typedef struct {
        uint32_t tile_x;
        uint32_t tile_y;
        uint32_t road_idx;
        uint32_t seg_idx;
        int8_t dir;
        float dot;
        float cross;
        float score;
    } cand_t;

    cand_t cands[16];
    size_t count = 0;

    for (size_t ti = 0; ti < world->tile_count; ++ti) {
        const ds_world_tile_ref_t *tref = &world->tiles[ti];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr) continue;

        /* Coarse tile bounds check */
        float min_x = tref->offset.x + tile->header.min_x * tref->scale.x - 10.0f;
        float max_x = tref->offset.x + tile->header.max_x * tref->scale.x + 10.0f;
        float min_z = tref->offset.z + tile->header.min_z * tref->scale.z - 10.0f;
        float max_z = tref->offset.z + tile->header.max_z * tref->scale.z + 10.0f;
        if (end_pt.x < min_x || end_pt.x > max_x || end_pt.z < min_z || end_pt.z > max_z) continue;

        for (uint32_t ri = 0; ri < tile->road_count; ++ri) {
            const ds_dsmt_road_t *r = &tile->roads[ri];
            if (!road_is_ai_drivable(r)) continue;
            if (tref->tile_x == car->tile_x && tref->tile_y == car->tile_y && ri == car->road_idx) continue;

            float cls_bonus = (r->road_class <= DS_ROAD_SECONDARY) ? 0.65f
                            : (r->road_class == DS_ROAD_TERTIARY ? 0.35f : 0.0f);

            ds_dsmt_pt3_t p_first = tile->road_pts[r->first_pt];
            ds_dsmt_pt3_t p_second = tile->road_pts[r->first_pt + 1U];
            float fx0 = p_first.x * tref->scale.x + tref->offset.x;
            float fz0 = p_first.z * tref->scale.z + tref->offset.z;
            float fy0 = p_first.y + tref->offset.y;
            float d0 = hypotf(fx0 - end_pt.x, fz0 - end_pt.z);
            if (d0 < 3.6f && fabsf(fy0 - end_pt.y) < 1.25f) {
                float dx = (p_second.x * tref->scale.x + tref->offset.x) - fx0;
                float dz = (p_second.z * tref->scale.z + tref->offset.z) - fz0;
                float l = hypotf(dx, dz);
                if (l > 0.2f) {
                    float ux = dx / l, uz = dz / l;
                    float dot = cur_ux * ux + cur_uz * uz;
                    float cross = cur_ux * uz - cur_uz * ux;
                    if (dot > -0.55f && count < DS_ARRAY_LEN(cands)) {
                        float sc = dot * 2.0f + cls_bonus - d0 * 0.45f;
                        cands[count++] = (cand_t){tref->tile_x, tref->tile_y, ri, 0U, 1, dot, cross, sc};
                    }
                }
            }

            if ((r->flags & DS_ROAD_FLAG_ONEWAY) == 0U) {
                ds_dsmt_pt3_t p_last = tile->road_pts[r->first_pt + r->pt_count - 1U];
                ds_dsmt_pt3_t p_prev = tile->road_pts[r->first_pt + r->pt_count - 2U];
                float lx0 = p_last.x * tref->scale.x + tref->offset.x;
                float lz0 = p_last.z * tref->scale.z + tref->offset.z;
                float ly0 = p_last.y + tref->offset.y;
                float d1 = hypotf(lx0 - end_pt.x, lz0 - end_pt.z);
                if (d1 < 3.6f && fabsf(ly0 - end_pt.y) < 1.25f) {
                    float dx = (p_prev.x * tref->scale.x + tref->offset.x) - lx0;
                    float dz = (p_prev.z * tref->scale.z + tref->offset.z) - lz0;
                    float l = hypotf(dx, dz);
                    if (l > 0.2f) {
                        float ux = dx / l, uz = dz / l;
                        float dot = cur_ux * ux + cur_uz * uz;
                        float cross = cur_ux * uz - cur_uz * ux;
                        if (dot > -0.55f && count < DS_ARRAY_LEN(cands)) {
                            float sc = dot * 2.0f + cls_bonus - d1 * 0.45f;
                            cands[count++] = (cand_t){tref->tile_x, tref->tile_y, ri, r->pt_count - 2U, -1, dot, cross, sc};
                        }
                    }
                }
            }
        }
    }

    if (count == 0U) return false;

    /* Strongly prefer continuing straight along arterials (75%), otherwise natural turn. */
    size_t best = 0U;
    if (rng_f01(&tr->rng_state) < 0.75f) {
        for (size_t i = 1; i < count; ++i) {
            if (cands[i].score > cands[best].score) best = i;
        }
    } else {
        best = rng_next(&tr->rng_state) % count;
    }

    car->tile_x = cands[best].tile_x;
    car->tile_y = cands[best].tile_y;
    car->road_idx = cands[best].road_idx;
    car->seg_idx = cands[best].seg_idx;
    car->seg_t = 0.0f;
    car->dir = cands[best].dir;
    car->blinker_left = (cands[best].cross < -0.35f);
    car->blinker_right = (cands[best].cross > 0.35f);
    car->turn_timer = (car->blinker_left || car->blinker_right) ? 2.6f : 0.0f;
    return true;
}

static uint32_t count_active_residential_cars(const ds_ai_traffic_t *tr, const ds_world_view_t *world) {
    uint32_t n = 0U;
    for (int i = 0; i < DS_AI_MAX_VEHICLES; ++i) {
        if (!tr->cars[i].active) continue;
        const ds_world_tile_ref_t *tref = find_tile_ref(world, tr->cars[i].tile_x, tr->cars[i].tile_y);
        if (tref == nullptr || tref->tile == nullptr || tr->cars[i].road_idx >= tref->tile->road_count) continue;
        ds_road_class_t rc = tref->tile->roads[tr->cars[i].road_idx].road_class;
        if (rc >= DS_ROAD_RESIDENTIAL) n++;
    }
    return n;
}

static bool try_spawn_ai_car(
    ds_ai_traffic_t *tr,
    const ds_world_view_t *world,
    const ds_country_profile_t *country,
    const ds_vehicle_state_t *player,
    uint8_t density,
    int slot_idx
) {
    if (world == nullptr || world->tile_count == 0U || player == nullptr) return false;
    float drive_sign = (country && country->drive_side == DS_DRIVE_LEFT) ? -1.0f : 1.0f;
    float min_spacing = (density >= 3U) ? 26.0f : 38.0f;
    uint32_t res_cap = (density >= 3U) ? 2U : 1U;
    uint32_t cur_res = count_active_residential_cars(tr, world);

    for (int attempt = 0; attempt < 36; ++attempt) {
        const ds_world_tile_ref_t *tref = &world->tiles[rng_next(&tr->rng_state) % world->tile_count];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr || tile->road_count == 0U) continue;

        uint32_t ri = rng_next(&tr->rng_state) % tile->road_count;
        const ds_dsmt_road_t *r = &tile->roads[ri];
        if (!road_is_ai_drivable(r)) continue;

        /* Realistic calm German town road-class distribution:
         * main arterials (motorway/trunk/primary/secondary) carry most traffic;
         * residential side streets stay quiet (max 1 car on Normal/Low).
         */
        if (r->road_class >= DS_ROAD_RESIDENTIAL) {
            if (cur_res >= res_cap) continue;
            if (rng_f01(&tr->rng_state) > 0.14f) continue;
        } else if (r->road_class == DS_ROAD_TERTIARY) {
            if (rng_f01(&tr->rng_state) > 0.65f) continue;
        }

        uint32_t seg = rng_next(&tr->rng_state) % (r->pt_count - 1U);
        int8_t dir = ((r->flags & DS_ROAD_FLAG_ONEWAY) == 0U && (rng_next(&tr->rng_state) & 1U)) ? -1 : 1;
        float t = 0.15f + rng_f01(&tr->rng_state) * 0.70f;

        ds_vec3_t pos = {};
        float yaw = 0.0f, pitch = 0.0f, roll = 0.0f, slen = 0.0f;
        if (!eval_ai_pose(tref, ri, seg, t, dir, drive_sign, &pos, &yaw, &pitch, &roll, &slen)) continue;
        if (slen < 4.0f) continue;

        float dist_p = hypotf(pos.x - player->pos.x, pos.z - player->pos.z);
        float min_dp = (attempt < 20) ? 38.0f : 28.0f;
        if (dist_p < min_dp || dist_p > 235.0f) continue;

        /* Maintain calm realistic spacing between vehicles */
        bool overlap = false;
        for (int j = 0; j < DS_AI_MAX_VEHICLES; ++j) {
            if (!tr->cars[j].active) continue;
            if (hypotf(pos.x - tr->cars[j].pos.x, pos.z - tr->cars[j].pos.z) < min_spacing) {
                overlap = true;
                break;
            }
        }
        if (overlap) continue;

        ds_ai_vehicle_t *c = &tr->cars[slot_idx];
        *c = (ds_ai_vehicle_t){};
        c->active = true;
        uint32_t rv = rng_next(&tr->rng_state);
        if ((rv % 10U) == 0U) c->style = DS_AI_STYLE_VAN;
        else if ((rv % 3U) == 0U) c->style = DS_AI_STYLE_SUV;
        else if ((rv % 3U) == 1U) c->style = DS_AI_STYLE_SEDAN;
        else c->style = DS_AI_STYLE_HATCH;

        c->color_idx = (c->style == DS_AI_STYLE_VAN)
            ? ((rv & 1U) ? 0U : 7U) /* White Sprinter or DHL-style yellow van */
            : (uint8_t)(rv % 10U);
        c->tile_x = tref->tile_x;
        c->tile_y = tref->tile_y;
        c->road_idx = ri;
        c->seg_idx = seg;
        c->seg_t = t;
        c->dir = dir;
        c->pos = pos;
        c->yaw_rad = yaw;
        c->pitch_rad = pitch;
        c->roll_rad = roll;
        c->target_speed_mps = road_target_speed_mps(r, country);
        c->speed_mps = c->target_speed_mps * 0.65f;
        switch (c->style) {
            case DS_AI_STYLE_HATCH: c->length_m = 4.25f; c->width_m = 1.78f; break;
            case DS_AI_STYLE_SEDAN: c->length_m = 4.68f; c->width_m = 1.82f; break;
            case DS_AI_STYLE_SUV:   c->length_m = 4.62f; c->width_m = 1.88f; break;
            case DS_AI_STYLE_VAN:   c->length_m = 5.25f; c->width_m = 1.98f; break;
            default:                c->length_m = 4.40f; c->width_m = 1.80f; break;
        }
        return true;
    }
    return false;
}

void ds_ai_traffic_init(ds_ai_traffic_t *tr, uint32_t seed) {
    if (tr == nullptr) return;
    *tr = (ds_ai_traffic_t){};
    tr->rng_state = seed != 0U ? seed : 0x20260300U;
    tr->nearest_ahead_gap_m = 999.0f;
}

void ds_ai_traffic_clear(ds_ai_traffic_t *tr) {
    if (tr == nullptr) return;
    uint32_t seed = tr->rng_state;
    *tr = (ds_ai_traffic_t){};
    tr->rng_state = seed != 0U ? seed : 0x20260300U;
    tr->nearest_ahead_gap_m = 999.0f;
}

void ds_ai_traffic_step(
    ds_ai_traffic_t *tr,
    const ds_world_view_t *world,
    const ds_country_profile_t *country,
    const ds_vehicle_state_t *player,
    const ds_ai_ped_hint_t *ped_hints,
    size_t ped_hint_count,
    uint8_t density,
    bool night_headlights,
    double sim_time_s,
    float dt
) {
    if (tr == nullptr || world == nullptr || player == nullptr) return;
    dt = ds_clampf(dt, 0.0f, 0.05f);

    /* Calm German mid-size town traffic density (v0.6.3: ~3.5x lighter than arcade crowds). */
    uint32_t max_cars = 0U;
    if (density == 1U) max_cars = 3U;
    else if (density == 2U) max_cars = 5U;
    else if (density >= 3U) max_cars = 9U;

    if (max_cars == 0U || world->tile_count == 0U) {
        for (int i = 0; i < DS_AI_MAX_VEHICLES; ++i) tr->cars[i].active = false;
        tr->active_count = 0U;
        tr->nearest_ahead_gap_m = 999.0f;
        tr->priority_conflict_detected = false;
        return;
    }

    float drive_sign = (country && country->drive_side == DS_DRIVE_LEFT) ? -1.0f : 1.0f;

    /* Count active cars and enforce density cap */
    uint32_t active = 0U;
    for (int i = 0; i < DS_AI_MAX_VEHICLES; ++i) {
        if (tr->cars[i].active) {
            if (active >= max_cars) tr->cars[i].active = false;
            else active++;
        }
    }

    /* Spawn new AI cars calmly around player */
    tr->spawn_accum += dt;
    if (active < max_cars && tr->spawn_accum >= 0.28f) {
        tr->spawn_accum = 0.0f;
        int batch = (active == 0U) ? 2 : 1;
        for (int i = 0; i < DS_AI_MAX_VEHICLES && batch > 0 && active < max_cars; ++i) {
            if (!tr->cars[i].active) {
                if (try_spawn_ai_car(tr, world, country, player, density, i)) {
                    active++;
                }
                batch--;
            }
        }
    }

    float p_fx = -sinf(player->yaw_rad);
    float p_fz = -cosf(player->yaw_rad);
    float p_rx = cosf(player->yaw_rad);
    float p_rz = -sinf(player->yaw_rad);

    tr->nearest_ahead_gap_m = 999.0f;
    tr->nearest_ahead_speed_mps = 0.0f;
    tr->priority_conflict_detected = false;
    active = 0U;

    for (int i = 0; i < DS_AI_MAX_VEHICLES; ++i) {
        ds_ai_vehicle_t *car = &tr->cars[i];
        if (!car->active) continue;

        const ds_world_tile_ref_t *tref = find_tile_ref(world, car->tile_x, car->tile_y);
        if (tref == nullptr || tref->tile == nullptr || car->road_idx >= tref->tile->road_count) {
            car->active = false;
            continue;
        }
        const ds_dsmt_road_t *road = &tref->tile->roads[car->road_idx];
        if (!road_is_ai_drivable(road) || car->seg_idx + 1U >= road->pt_count) {
            car->active = false;
            continue;
        }

        float dist_to_player = hypotf(car->pos.x - player->pos.x, car->pos.z - player->pos.z);
        if (dist_to_player > 265.0f) {
            car->active = false;
            continue;
        }

        float fx = -sinf(car->yaw_rad);
        float fz = -cosf(car->yaw_rad);
        float rx = cosf(car->yaw_rad);
        float rz = -sinf(car->yaw_rad);

        float desired_v = road_target_speed_mps(road, country);
        bool must_stop = false;

        /* 1. Red / yellow traffic light check ahead */
        for (size_t ti = 0; ti < world->tile_count && !must_stop; ++ti) {
            const ds_world_tile_ref_t *lt = &world->tiles[ti];
            if (lt->tile == nullptr) continue;
            for (uint32_t li = 0; li < lt->tile->tlight_count; ++li) {
                const ds_dsmt_tlight_t *tl = &lt->tile->tlights[li];
                float lx = tl->x * lt->scale.x + lt->offset.x;
                float lz = tl->z * lt->scale.z + lt->offset.z;
                float dx = lx - car->pos.x;
                float dz = lz - car->pos.z;
                if (fabsf(dx) > 30.0f || fabsf(dz) > 30.0f) continue;

                float nx = sinf(tl->yaw_rad);
                float nz = -cosf(tl->yaw_rad);
                if (fx * nx + fz * nz > -0.45f) continue; /* Not facing our approach */

                float ahead = dx * fx + dz * fz;
                float lat = fabsf(dx * rx + dz * rz);
                if (ahead > 2.2f && ahead < 26.0f && lat < 8.0f) {
                    ds_signal_aspect_t asp = ds_traffic_light_aspect(country, tl->intersection_id, tl->phase_group, sim_time_s);
                    if (asp != DS_SIGNAL_GREEN) {
                        if (ahead < 8.5f) {
                            desired_v = 0.0f;
                            must_stop = true;
                        } else {
                            float cap = (ahead - 5.5f) * 0.55f;
                            if (cap < desired_v) desired_v = fmaxf(0.0f, cap);
                        }
                    }
                }
            }
        }

        /* 2. Pedestrian crossing yield */
        if (ped_hints != nullptr && ped_hint_count > 0U && !must_stop) {
            for (size_t pi = 0; pi < ped_hint_count; ++pi) {
                if (!ped_hints[pi].crossing_active) continue;
                float dx = ped_hints[pi].pos.x - car->pos.x;
                float dz = ped_hints[pi].pos.z - car->pos.z;
                float ahead = dx * fx + dz * fz;
                float lat = fabsf(dx * rx + dz * rz);
                if (ahead > 1.5f && ahead < 18.0f && lat < 4.5f) {
                    if (ahead < 7.5f) {
                        desired_v = 0.0f;
                        must_stop = true;
                        break;
                    }
                    float cap = (ahead - 5.0f) * 0.55f;
                    if (cap < desired_v) desired_v = fmaxf(0.0f, cap);
                }
            }
        }

        /* 3. IDM following behind player car */
        if (!must_stop) {
            float dx = player->pos.x - car->pos.x;
            float dz = player->pos.z - car->pos.z;
            float ahead = dx * fx + dz * fz;
            float lat = fabsf(dx * rx + dz * rz);
            float same_dir = fx * p_fx + fz * p_fz;
            if (ahead > 0.5f && ahead < 24.0f && lat < 2.6f && same_dir > 0.2f) {
                float gap = ahead - 5.8f;
                if (gap <= 1.2f) {
                    desired_v = 0.0f;
                    must_stop = true;
                } else {
                    float follow_v = fmaxf(0.0f, player->speed_mps) + (gap - 3.5f) * 0.55f;
                    if (follow_v < desired_v) desired_v = fmaxf(0.0f, follow_v);
                }
            } else if (ahead > 1.0f && ahead < 11.0f && lat < 3.2f && same_dir <= 0.2f) {
                /* Player crossing in front of AI car -> emergency yield + flag potential right-of-way conflict */
                desired_v = 0.0f;
                must_stop = true;
                /* Check if AI car was approaching from player's RIGHT (Rechts vor Links!) */
                float p_to_ai_x = car->pos.x - player->pos.x;
                float p_to_ai_z = car->pos.z - player->pos.z;
                float p_lat = p_to_ai_x * p_rx + p_to_ai_z * p_rz;
                if (p_lat > 1.5f && fabsf(player->speed_mps) > 2.2f && car->speed_mps > 1.8f) {
                    tr->priority_conflict_detected = true;
                }
            }
        }

        /* 4. IDM following behind other AI vehicles + right-of-way courtesy */
        for (int j = 0; j < DS_AI_MAX_VEHICLES && !must_stop; ++j) {
            if (j == i || !tr->cars[j].active) continue;
            const ds_ai_vehicle_t *other = &tr->cars[j];
            float dx = other->pos.x - car->pos.x;
            float dz = other->pos.z - car->pos.z;
            float ahead = dx * fx + dz * fz;
            float lat = fabsf(dx * rx + dz * rz);
            if (ahead > 0.5f && ahead < 22.0f && lat < 2.5f) {
                float gap = ahead - (0.5f * (car->length_m + other->length_m) + 1.4f);
                if (gap <= 1.2f) {
                    desired_v = 0.0f;
                    must_stop = true;
                } else {
                    float follow_v = other->speed_mps + (gap - 3.0f) * 0.55f;
                    if (follow_v < desired_v) desired_v = fmaxf(0.0f, follow_v);
                }
            } else if (ahead > 1.5f && ahead < 13.0f && (dx * rx + dz * rz) > 2.0f && (dx * rx + dz * rz) < 9.5f) {
                /* Yield to vehicle approaching from right (Rechts vor Links) */
                float ofx = -sinf(other->yaw_rad);
                float ofz = -cosf(other->yaw_rad);
                if (fx * ofx + fz * ofz < 0.25f && other->speed_mps > 1.0f) {
                    desired_v = fminf(desired_v, 1.5f);
                }
            }
        }

        /* 5. Smooth longitudinal acceleration / braking */
        float dv = desired_v - car->speed_mps;
        float accel = (dv >= 0.0f) ? fminf(dv * 1.4f, 2.6f) : fmaxf(dv * 3.8f, -7.2f);
        car->speed_mps = ds_clampf(car->speed_mps + accel * dt, 0.0f, 34.0f);
        car->braking = (accel < -0.6f) || (car->speed_mps < 0.4f && must_stop);
        car->headlights_on = night_headlights;

        if (car->turn_timer > 0.0f) {
            car->turn_timer -= dt;
            if (car->turn_timer <= 0.0f) {
                car->blinker_left = false;
                car->blinker_right = false;
            }
        }

        if (car->speed_mps < 0.15f) {
            car->stuck_timer += dt;
            if (car->stuck_timer > 22.0f && dist_to_player > 60.0f) {
                car->active = false;
                continue;
            }
        } else {
            car->stuck_timer = 0.0f;
        }

        /* 6. Advance along road polyline */
        ds_vec3_t target_pos = car->pos;
        float target_yaw = car->yaw_rad;
        float target_pitch = car->pitch_rad;
        float target_roll = car->roll_rad;
        float seg_len = 1.0f;
        if (!eval_ai_pose(tref, car->road_idx, car->seg_idx, car->seg_t, car->dir, drive_sign, &target_pos, &target_yaw, &target_pitch, &target_roll, &seg_len)) {
            car->active = false;
            continue;
        }

        float step_dist = car->speed_mps * dt;
        car->wheel_roll_rad -= step_dist / 0.33f;
        car->seg_t += step_dist / fmaxf(seg_len, 0.5f);

        while (car->seg_t >= 1.0f) {
            car->seg_t -= 1.0f;
            if (car->dir > 0) {
                if (car->seg_idx + 2U < road->pt_count) {
                    car->seg_idx++;
                } else {
                    ds_dsmt_pt3_t ep = tref->tile->road_pts[road->first_pt + road->pt_count - 1U];
                    ds_vec3_t end_w = {
                        ep.x * tref->scale.x + tref->offset.x,
                        ep.y + tref->offset.y,
                        ep.z * tref->scale.z + tref->offset.z,
                    };
                    if (!pick_next_road(tr, world, car, end_w, fx, fz)) {
                        car->active = false;
                        break;
                    }
                    tref = find_tile_ref(world, car->tile_x, car->tile_y);
                    if (tref == nullptr || tref->tile == nullptr || car->road_idx >= tref->tile->road_count) {
                        car->active = false;
                        break;
                    }
                    road = &tref->tile->roads[car->road_idx];
                }
            } else {
                if (car->seg_idx > 0U) {
                    car->seg_idx--;
                } else {
                    ds_dsmt_pt3_t ep = tref->tile->road_pts[road->first_pt];
                    ds_vec3_t end_w = {
                        ep.x * tref->scale.x + tref->offset.x,
                        ep.y + tref->offset.y,
                        ep.z * tref->scale.z + tref->offset.z,
                    };
                    if (!pick_next_road(tr, world, car, end_w, fx, fz)) {
                        car->active = false;
                        break;
                    }
                    tref = find_tile_ref(world, car->tile_x, car->tile_y);
                    if (tref == nullptr || tref->tile == nullptr || car->road_idx >= tref->tile->road_count) {
                        car->active = false;
                        break;
                    }
                    road = &tref->tile->roads[car->road_idx];
                }
            }
        }
        if (!car->active) continue;

        if (!eval_ai_pose(tref, car->road_idx, car->seg_idx, car->seg_t, car->dir, drive_sign, &target_pos, &target_yaw, &target_pitch, &target_roll, &seg_len)) {
            car->active = false;
            continue;
        }

        /* Critically damped exponential pose transition eliminates vertical hopping and corner snapping. */
        float xz_alpha = 1.0f - expf(-dt * 10.5f);
        float y_alpha = 1.0f - expf(-dt * 9.0f);
        float yaw_alpha = 1.0f - expf(-dt * 7.5f);
        float pitch_alpha = 1.0f - expf(-dt * 6.0f);
        float roll_alpha = 1.0f - expf(-dt * 5.5f);

        if (hypotf(target_pos.x - car->pos.x, target_pos.z - car->pos.z) > 10.0f) {
            car->pos = target_pos;
            car->yaw_rad = target_yaw;
            car->pitch_rad = target_pitch;
            car->roll_rad = target_roll;
        } else {
            car->pos.x += (target_pos.x - car->pos.x) * xz_alpha;
            car->pos.z += (target_pos.z - car->pos.z) * xz_alpha;
            float dy = target_pos.y - car->pos.y;
            if (fabsf(dy) > 2.5f) {
                car->pos.y = target_pos.y;
            } else {
                float step_y = dy * y_alpha;
                step_y = ds_clampf(step_y, -0.075f, 0.075f);
                car->pos.y += step_y;
            }
            float yd = angle_diff(target_yaw, car->yaw_rad);
            car->yaw_rad += yd * yaw_alpha;
            car->steer_rad = ds_clampf(yd * 1.4f, -0.45f, 0.45f);
            car->pitch_rad += (target_pitch - car->pitch_rad) * pitch_alpha;
            car->roll_rad += (target_roll - car->roll_rad) * roll_alpha;
        }

        /* Record nearest AI vehicle directly ahead of the player (for StVO § 4 Abstand check) */
        float pdx = car->pos.x - player->pos.x;
        float pdz = car->pos.z - player->pos.z;
        float pahead = pdx * p_fx + pdz * p_fz;
        float plat = fabsf(pdx * p_rx + pdz * p_rz);
        float align = p_fx * fx + p_fz * fz;
        if (pahead > 2.0f && pahead < 45.0f && plat < 2.2f && align > 0.55f) {
            float gap = pahead - (car->length_m * 0.5f + 2.2f);
            if (gap < tr->nearest_ahead_gap_m) {
                tr->nearest_ahead_gap_m = fmaxf(0.0f, gap);
                tr->nearest_ahead_speed_mps = car->speed_mps;
            }
        }

        active++;
    }
    tr->active_count = active;
}

bool ds_ai_traffic_collide_player(
    ds_ai_traffic_t *tr,
    ds_vehicle_state_t *player,
    const ds_vehicle_def_t *pdef
) {
    if (tr == nullptr || player == nullptr || pdef == nullptr) return false;
    tr->player_collided_this_step = false;

    float pr = fmaxf(pdef->width_m * 0.52f, 0.92f);
    float p_off = pdef->length_m * 0.28f;
    float pfx = -sinf(player->yaw_rad);
    float pfz = -cosf(player->yaw_rad);
    ds_vec2_t p_pts[2] = {
        {player->pos.x + pfx * p_off, player->pos.z + pfz * p_off},
        {player->pos.x - pfx * p_off, player->pos.z - pfz * p_off},
    };

    bool any_hit = false;
    for (int i = 0; i < DS_AI_MAX_VEHICLES; ++i) {
        ds_ai_vehicle_t *c = &tr->cars[i];
        if (!c->active) continue;
        if (fabsf(c->pos.y - player->pos.y) > 2.0f) continue;

        float dx0 = player->pos.x - c->pos.x;
        float dz0 = player->pos.z - c->pos.z;
        if (dx0 * dx0 + dz0 * dz0 > 36.0f) continue;

        float cr = fmaxf(c->width_m * 0.52f, 0.92f);
        float c_off = c->length_m * 0.28f;
        float cfx = -sinf(c->yaw_rad);
        float cfz = -cosf(c->yaw_rad);
        ds_vec2_t c_pts[2] = {
            {c->pos.x + cfx * c_off, c->pos.z + cfz * c_off},
            {c->pos.x - cfx * c_off, c->pos.z - cfz * c_off},
        };

        float min_d = pr + cr;
        for (int a = 0; a < 2; ++a) {
            for (int b = 0; b < 2; ++b) {
                float dx = p_pts[a].x - c_pts[b].x;
                float dz = p_pts[a].y - c_pts[b].y;
                float d = hypotf(dx, dz);
                if (d < min_d && d > 1e-4f) {
                    float push = (min_d - d) + 0.04f;
                    player->pos.x += (dx / d) * push;
                    player->pos.z += (dz / d) * push;
                    player->speed_mps *= 0.25f;
                    c->speed_mps = 0.0f;
                    c->braking = true;
                    any_hit = true;
                }
            }
        }
    }

    tr->player_collided_this_step = any_hit;
    return any_hit;
}
