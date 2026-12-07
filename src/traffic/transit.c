/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Public transit simulation (NVV City Bus & KVG Tram, StVO § 20) */

#include "traffic/transit.h"
#include "map/road_surface.h"
#include "map/traffic_lights.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static uint32_t tr_rand(ds_transit_t *tr) {
    uint32_t x = tr->rng_state ? tr->rng_state : 0x51A7C3E9U;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    tr->rng_state = x;
    return x;
}

static const ds_world_tile_ref_t *find_tile_ref(const ds_world_view_t *world, uint32_t tx, uint32_t ty) {
    if (world == nullptr) return nullptr;
    for (size_t i = 0; i < world->tile_count; ++i) {
        if (world->tiles[i].tile_x == tx && world->tiles[i].tile_y == ty) {
            return &world->tiles[i];
        }
    }
    return nullptr;
}

static bool eval_transit_pose(
    const ds_world_tile_ref_t *tref,
    uint32_t road_idx,
    uint32_t seg_idx,
    float seg_t,
    int8_t dir_sign,
    float lane_offset_scale,
    ds_vec3_t *out_pos,
    float *out_yaw,
    float *out_pitch,
    float *out_seg_len
) {
    const ds_tile_data_t *tile = tref->tile;
    if (tile == nullptr || road_idx >= tile->road_count) return false;
    const ds_dsmt_road_t *r = &tile->roads[road_idx];
    if (r->pt_count < 2U || seg_idx + 1U >= r->pt_count) return false;

    ds_dsmt_pt3_t a = tile->road_pts[r->first_pt + seg_idx];
    ds_dsmt_pt3_t b = tile->road_pts[r->first_pt + seg_idx + 1U];
    float ax = a.x * tref->scale.x + tref->offset.x;
    float az = a.z * tref->scale.z + tref->offset.z;
    float bx = b.x * tref->scale.x + tref->offset.x;
    float bz = b.z * tref->scale.z + tref->offset.z;

    float dx = bx - ax;
    float dz = bz - az;
    float len = hypotf(dx, dz);
    if (len < 0.25f) return false;

    float ux = (dx / len) * (float)dir_sign;
    float uz = (dz / len) * (float)dir_sign;
    float rx = -uz;
    float rz = ux;

    bool oneway = (r->flags & DS_ROAD_FLAG_ONEWAY) != 0U;
    float lane_off = oneway ? 0.0f : ds_clampf(r->width_m * 0.24f, 1.35f, 2.3f) * lane_offset_scale;

    float u = ds_clampf(seg_t, 0.0f, 1.0f);
    float wx = ax + dx * u + rx * lane_off;
    float wz = az + dz * u + rz * lane_off;

    float lx = (wx - tref->offset.x) / tref->scale.x;
    float lz = (wz - tref->offset.z) / tref->scale.z;
    float wy = ds_road_surface_eval(tile, r, a, b, u, lx, lz);

    float u2 = ds_clampf(u + (float)dir_sign * fminf(0.18f, 3.0f / len), 0.0f, 1.0f);
    float wx2 = ax + dx * u2 + rx * lane_off;
    float wz2 = az + dz * u2 + rz * lane_off;
    float wy2 = ds_road_surface_eval(
        tile, r, a, b, u2,
        (wx2 - tref->offset.x) / tref->scale.x,
        (wz2 - tref->offset.z) / tref->scale.z
    );
    float step_d = fabsf(u2 - u) * len;
    float pitch = (step_d > 0.1f) ? atanf(ds_clampf((wy2 - wy) / step_d, -0.25f, 0.25f)) : 0.0f;

    if (out_pos) *out_pos = (ds_vec3_t){wx, wy, wz};
    if (out_yaw) *out_yaw = atan2f(-ux, -uz);
    if (out_pitch) *out_pitch = pitch;
    if (out_seg_len) *out_seg_len = len;
    return true;
}

static bool pick_next_transit_road(
    const ds_world_view_t *world,
    ds_transit_veh_t *v,
    ds_vec3_t end_pt,
    float cur_ux,
    float cur_uz
) {
    float best_score = -1e9f;
    uint32_t b_tx = 0U, b_ty = 0U;
    uint32_t b_ri = 0U, b_si = 0U;
    float b_st = 0.0f;
    int8_t b_dir = 1;
    bool found = false;

    for (size_t ti = 0; ti < world->tile_count; ++ti) {
        const ds_world_tile_ref_t *tref = &world->tiles[ti];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr) continue;

        for (uint32_t ri = 0; ri < tile->road_count; ++ri) {
            if (tref->tile_x == v->tile_x && tref->tile_y == v->tile_y && ri == v->road_idx) continue;
            const ds_dsmt_road_t *r = &tile->roads[ri];
            if (r->pt_count < 2U || r->width_m < 5.5f) continue;
            if (r->road_class > DS_ROAD_TERTIARY) continue;

            ds_dsmt_pt3_t p0 = tile->road_pts[r->first_pt];
            ds_dsmt_pt3_t p1 = tile->road_pts[r->first_pt + r->pt_count - 1U];
            float x0 = p0.x * tref->scale.x + tref->offset.x;
            float z0 = p0.z * tref->scale.z + tref->offset.z;
            float x1 = p1.x * tref->scale.x + tref->offset.x;
            float z1 = p1.z * tref->scale.z + tref->offset.z;

            bool oneway = (r->flags & DS_ROAD_FLAG_ONEWAY) != 0U;
            float d0 = hypotf(x0 - end_pt.x, z0 - end_pt.z);
            float d1 = hypotf(x1 - end_pt.x, z1 - end_pt.z);

            if (d0 < 16.0f) {
                ds_dsmt_pt3_t q = tile->road_pts[r->first_pt + 1U];
                float dx = (q.x * tref->scale.x + tref->offset.x) - x0;
                float dz = (q.z * tref->scale.z + tref->offset.z) - z0;
                float l = hypotf(dx, dz);
                if (l > 0.3f) {
                    float align = (dx / l) * cur_ux + (dz / l) * cur_uz;
                    if (align > -0.35f) {
                        float sc = align * 12.0f - d0 * 0.45f;
                        if (sc > best_score) {
                            best_score = sc;
                            b_tx = tref->tile_x; b_ty = tref->tile_y;
                            b_ri = ri; b_si = 0U; b_st = 0.02f; b_dir = 1;
                            found = true;
                        }
                    }
                }
            }
            if (!oneway && d1 < 16.0f) {
                ds_dsmt_pt3_t q = tile->road_pts[r->first_pt + r->pt_count - 2U];
                float dx = (q.x * tref->scale.x + tref->offset.x) - x1;
                float dz = (q.z * tref->scale.z + tref->offset.z) - z1;
                float l = hypotf(dx, dz);
                if (l > 0.3f) {
                    float align = (dx / l) * cur_ux + (dz / l) * cur_uz;
                    if (align > -0.35f) {
                        float sc = align * 12.0f - d1 * 0.45f;
                        if (sc > best_score) {
                            best_score = sc;
                            b_tx = tref->tile_x; b_ty = tref->tile_y;
                            b_ri = ri; b_si = r->pt_count - 2U; b_st = 0.98f; b_dir = -1;
                            found = true;
                        }
                    }
                }
            }
        }
    }

    if (found) {
        v->tile_x = b_tx;
        v->tile_y = b_ty;
        v->road_idx = b_ri;
        v->seg_idx = b_si;
        v->seg_t = b_st;
        v->dir_sign = b_dir;
    }
    return found;
}

static bool spawn_transit_vehicle(
    ds_transit_t *tr,
    const ds_world_view_t *world,
    const ds_vehicle_state_t *player,
    int slot
) {
    static const char *const BUS_LINES[4] = {"Bus 61", "Bus 51", "Bus 62", "Bus 55"};
    bool make_tram = (slot % 3 == 2); /* 2 trams + 4 NVV city buses across the city */

    for (int attempt = 0; attempt < 28; ++attempt) {
        size_t ti = (size_t)(tr_rand(tr) % (uint32_t)world->tile_count);
        const ds_world_tile_ref_t *tref = &world->tiles[ti];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr || tile->road_count == 0U) continue;

        uint32_t ri = tr_rand(tr) % tile->road_count;
        const ds_dsmt_road_t *r = &tile->roads[ri];
        if (r->pt_count < 2U || r->width_m < 5.8f) continue;
        if (r->road_class > DS_ROAD_TERTIARY) continue;

        uint32_t si = tr_rand(tr) % (r->pt_count - 1U);
        float st = 0.20f + 0.60f * ((float)(tr_rand(tr) & 255U) / 255.0f);
        bool oneway = (r->flags & DS_ROAD_FLAG_ONEWAY) != 0U;
        int8_t dir = (oneway || (tr_rand(tr) & 1U) == 0U) ? 1 : -1;

        ds_vec3_t pos = {};
        float yaw = 0.0f, pitch = 0.0f, seg_len = 0.0f;
        if (!eval_transit_pose(tref, ri, si, st, dir, make_tram ? 0.35f : 1.0f, &pos, &yaw, &pitch, &seg_len)) continue;
        if (seg_len < 12.0f) continue;

        float dp = hypotf(pos.x - player->pos.x, pos.z - player->pos.z);
        if (dp < 36.0f || dp > 280.0f) continue;

        bool crowded = false;
        for (int k = 0; k < DS_MAX_TRANSIT; ++k) {
            if (!tr->vehs[k].active) continue;
            if (hypotf(tr->vehs[k].pos.x - pos.x, tr->vehs[k].pos.z - pos.z) < 42.0f) {
                crowded = true;
                break;
            }
        }
        if (crowded) continue;

        ds_transit_veh_t v = {
            .active = true,
            .kind = make_tram ? DS_TRANSIT_TRAM : DS_TRANSIT_BUS,
            .tile_x = tref->tile_x,
            .tile_y = tref->tile_y,
            .road_idx = ri,
            .seg_idx = si,
            .seg_t = st,
            .dir_sign = dir,
            .pos = pos,
            .yaw_rad = yaw,
            .pitch_rad = pitch,
            .speed_mps = make_tram ? 9.5f : 8.0f,
            .length_m = make_tram ? 15.8f : 11.8f,
            .width_m = make_tram ? 2.45f : 2.55f,
            .dist_since_stop_m = (float)(tr_rand(tr) % 90U),
        };
        if (make_tram) {
            snprintf(v.line_code, sizeof(v.line_code), "Tram 5");
        } else {
            snprintf(v.line_code, sizeof(v.line_code), "%s", BUS_LINES[slot % 4]);
        }
        tr->vehs[slot] = v;
        return true;
    }
    return false;
}

void ds_transit_init(ds_transit_t *tr, uint32_t seed) {
    if (tr == nullptr) return;
    memset(tr, 0, sizeof(*tr));
    tr->rng_state = seed ? seed : 0xB5051F3DU;
}

void ds_transit_clear(ds_transit_t *tr) {
    if (tr == nullptr) return;
    uint32_t rng = tr->rng_state;
    memset(tr, 0, sizeof(*tr));
    tr->rng_state = rng;
}

void ds_transit_step(
    ds_transit_t *tr,
    const ds_world_view_t *world,
    const ds_country_profile_t *country,
    const ds_vehicle_state_t *player,
    bool enabled,
    bool force_headlights,
    double sim_time_s,
    float dt
) {
    if (tr == nullptr) return;
    dt = ds_clampf(dt, 0.0f, 0.05f);
    tr->bus_hazard_pass_violation = false;
    tr->bus_hazard_safe_pass = false;
    tr->player_collided = false;

    if (!enabled) {
        if (tr->active_count > 0U) ds_transit_clear(tr);
        return;
    }
    if (world == nullptr || world->tile_count == 0U || player == nullptr) return;

    tr->blink_clock += dt;
    bool blink_phase = fmodf(tr->blink_clock, 0.76f) < 0.38f;

    /* 1. Maintain active transit vehicles around the player */
    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        ds_transit_veh_t *v = &tr->vehs[i];
        if (!v->active) {
            spawn_transit_vehicle(tr, world, player, i);
            continue;
        }
        float dp = hypotf(v->pos.x - player->pos.x, v->pos.z - player->pos.z);
        if (dp > 340.0f || find_tile_ref(world, v->tile_x, v->tile_y) == nullptr) {
            v->active = false;
            spawn_transit_vehicle(tr, world, player, i);
        }
    }

    /* 2. Step each active bus / tram */
    uint8_t active_n = 0U;
    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        ds_transit_veh_t *v = &tr->vehs[i];
        if (!v->active) continue;
        active_n++;

        const ds_world_tile_ref_t *tref = find_tile_ref(world, v->tile_x, v->tile_y);
        if (tref == nullptr || tref->tile == nullptr) {
            v->active = false;
            continue;
        }

        float fx = -sinf(v->yaw_rad);
        float fz = -cosf(v->yaw_rad);
        float rx = cosf(v->yaw_rad);
        float rz = -sinf(v->yaw_rad);
        float cruise_mps = (v->kind == DS_TRANSIT_TRAM) ? 11.5f : 10.2f;
        float desired = cruise_mps;

        /* Periodic passenger stop (Haltestelle) every ~135 m */
        if (v->at_stop) {
            v->stop_timer_s -= dt;
            desired = 0.0f;
            v->hazard_on = (v->kind == DS_TRANSIT_BUS);
            v->hazard_blink_lit = v->hazard_on && blink_phase;
            if (v->stop_timer_s <= 0.0f) {
                v->at_stop = false;
                v->hazard_on = false;
                v->hazard_blink_lit = false;
                v->dist_since_stop_m = 0.0f;
                v->player_passed_this_stop = false;
            }
        } else {
            v->hazard_on = false;
            v->hazard_blink_lit = false;
            if (v->dist_since_stop_m >= 135.0f && v->speed_mps < 12.5f) {
                v->at_stop = true;
                v->stop_timer_s = 7.5f;
                v->player_passed_this_stop = false;
            }
        }

        /* Yield to red traffic lights */
        if (!v->at_stop) {
            for (uint32_t li = 0; li < tref->tile->tlight_count; ++li) {
                const ds_dsmt_tlight_t *tl = &tref->tile->tlights[li];
                float lx = tl->x * tref->scale.x + tref->offset.x;
                float lz = tl->z * tref->scale.z + tref->offset.z;
                float dx = lx - v->pos.x;
                float dz = lz - v->pos.z;
                float ahead = dx * fx + dz * fz;
                float lat = fabsf(dx * rx + dz * rz);
                if (ahead > 2.5f && ahead < 20.0f && lat < 6.5f) {
                    float nx = sinf(tl->yaw_rad);
                    float nz = -cosf(tl->yaw_rad);
                    if (fx * nx + fz * nz < -0.45f) {
                        ds_signal_aspect_t asp = ds_traffic_light_aspect(country, tl->intersection_id, tl->phase_group, sim_time_s);
                        if (asp != DS_SIGNAL_GREEN) {
                            desired = 0.0f;
                            break;
                        }
                    }
                }
            }
        }

        /* Yield if player is right in front of bus/tram */
        {
            float dx = player->pos.x - v->pos.x;
            float dz = player->pos.z - v->pos.z;
            float ahead = dx * fx + dz * fz;
            float lat = fabsf(dx * rx + dz * rz);
            float front_clear = v->length_m * 0.5f + 4.5f;
            if (ahead > front_clear * 0.6f && ahead < front_clear + 11.0f && lat < 2.8f) {
                desired = fminf(desired, fmaxf(0.0f, player->speed_mps * 0.7f));
                if (ahead < front_clear + 3.5f) desired = 0.0f;
            }
        }

        /* Smooth transit acceleration / braking */
        float dv = desired - v->speed_mps;
        float max_a = (dv >= 0.0f) ? 1.8f : 4.2f;
        v->speed_mps += ds_clampf(dv, -max_a * dt, max_a * dt);
        if (v->speed_mps < 0.02f) v->speed_mps = 0.0f;
        v->brake_lights = (desired < v->speed_mps - 0.5f) || (v->speed_mps < 0.25f);
        v->headlights = force_headlights;

        /* StVO § 20 Abs. 3 & 4: Check player passing a stopped hazard-flashing bus! */
        if (v->at_stop && v->hazard_on && !v->player_passed_this_stop) {
            float dx = player->pos.x - v->pos.x;
            float dz = player->pos.z - v->pos.z;
            float along = dx * fx + dz * fz;
            float lat = fabsf(dx * rx + dz * rz);
            float p_kmh = fabsf(player->speed_mps) * 3.6f;
            if (fabsf(along) <= v->length_m * 0.52f && lat >= 1.8f && lat <= 6.2f && p_kmh > 3.0f) {
                v->player_passed_this_stop = true;
                if (p_kmh > 15.0f) {
                    tr->bus_hazard_pass_violation = true;
                } else {
                    tr->bus_hazard_safe_pass = true;
                }
            }
        }

        /* Advance along road polyline */
        if (v->speed_mps > 0.01f) {
            float seg_len = 1.0f;
            ds_vec3_t cur_p = v->pos;
            eval_transit_pose(tref, v->road_idx, v->seg_idx, v->seg_t, v->dir_sign,
                v->kind == DS_TRANSIT_TRAM ? 0.35f : 1.0f, &cur_p, &v->yaw_rad, &v->pitch_rad, &seg_len);

            float step_m = v->speed_mps * dt;
            v->dist_since_stop_m += step_m;
            v->wheel_roll_rad -= step_m / 0.48f;
            v->seg_t += (float)v->dir_sign * (step_m / fmaxf(seg_len, 0.5f));

            const ds_dsmt_road_t *r = &tref->tile->roads[v->road_idx];
            if (v->dir_sign > 0 && v->seg_t >= 1.0f) {
                if (v->seg_idx + 2U < r->pt_count) {
                    v->seg_idx++;
                    v->seg_t -= 1.0f;
                } else if (!pick_next_transit_road(world, v, cur_p, fx, fz)) {
                    v->active = false;
                    continue;
                }
            } else if (v->dir_sign < 0 && v->seg_t <= 0.0f) {
                if (v->seg_idx > 0U) {
                    v->seg_idx--;
                    v->seg_t += 1.0f;
                } else if (!pick_next_transit_road(world, v, cur_p, fx, fz)) {
                    v->active = false;
                    continue;
                }
            }

            const ds_world_tile_ref_t *ntref = find_tile_ref(world, v->tile_x, v->tile_y);
            if (ntref) {
                eval_transit_pose(ntref, v->road_idx, v->seg_idx, v->seg_t, v->dir_sign,
                    v->kind == DS_TRANSIT_TRAM ? 0.35f : 1.0f, &v->pos, &v->yaw_rad, &v->pitch_rad, nullptr);
            }
        }
    }

    tr->active_count = active_n;
}

bool ds_transit_collide_player(
    ds_transit_t *tr,
    ds_vehicle_state_t *player,
    const ds_vehicle_def_t *player_def
) {
    if (tr == nullptr || player == nullptr) return false;
    float pr = player_def ? (player_def->width_m * 0.48f) : 0.90f;
    bool hit = false;

    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        ds_transit_veh_t *v = &tr->vehs[i];
        if (!v->active) continue;

        float fx = -sinf(v->yaw_rad);
        float fz = -cosf(v->yaw_rad);
        float rx = cosf(v->yaw_rad);
        float rz = -sinf(v->yaw_rad);

        float dx = player->pos.x - v->pos.x;
        float dz = player->pos.z - v->pos.z;
        float along = dx * fx + dz * fz;
        float lat = dx * rx + dz * rz;

        float hl = v->length_m * 0.5f + pr;
        float hw = v->width_m * 0.5f + pr;
        if (fabsf(along) < hl && fabsf(lat) < hw) {
            float pen_l = hl - fabsf(along);
            float pen_w = hw - fabsf(lat);
            if (pen_w < pen_l) {
                float sgn = (lat >= 0.0f) ? 1.0f : -1.0f;
                player->pos.x += rx * sgn * pen_w;
                player->pos.z += rz * sgn * pen_w;
            } else {
                float sgn = (along >= 0.0f) ? 1.0f : -1.0f;
                player->pos.x += fx * sgn * pen_l;
                player->pos.z += fz * sgn * pen_l;
            }
            if (fabsf(player->speed_mps) > 1.5f) {
                player->speed_mps *= 0.25f;
                tr->player_collided = true;
                hit = true;
            }
            v->speed_mps *= 0.25f;
        }
    }
    return hit;
}
