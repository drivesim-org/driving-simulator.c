/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Real OSM/GTFS Public Transit Simulation (NVV Bus & KVG Tram, StVO § 20) */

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

static void copy_str_trunc(char *dst, size_t cap, const char *src) {
    if (dst == nullptr || cap == 0U) return;
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1U;
    memcpy(dst, src, n);
    dst[n] = '\0';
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

static float query_bus_surface_world(
    const ds_world_view_t *world,
    const ds_world_tile_ref_t *fallback_tref,
    float wx,
    float wz,
    float base_y
) {
    ds_surface_hit_t hit = {};
    const ds_tile_data_t *ref_tile = (fallback_tref != nullptr) ? fallback_tref->tile : nullptr;
    if (world != nullptr && world->tile_count > 0U) {
        for (size_t i = 0; i < world->tile_count; ++i) {
            const ds_world_tile_ref_t *tr = &world->tiles[i];
            if (tr->tile == nullptr) continue;
            float sx = tr->scale.x > 0.1f ? tr->scale.x : 1.0f;
            float sz = tr->scale.z > 0.1f ? tr->scale.z : 1.0f;
            float lx = (wx - tr->offset.x) / sx;
            float lz = (wz - tr->offset.z) / sz;
            if (lx < tr->tile->header.min_x - 24.0f || lx > tr->tile->header.max_x + 24.0f ||
                lz < tr->tile->header.min_z - 24.0f || lz > tr->tile->header.max_z + 24.0f) {
                continue;
            }
            float ref_y = base_y + ds_road_layer_y_tile(tr->tile, DS_ROAD_SECONDARY);
            ds_surface_query_tile_local(tr->tile, lx, lz, ref_y, true, &hit);
        }
    } else if (ref_tile != nullptr) {
        float sx = fallback_tref->scale.x > 0.1f ? fallback_tref->scale.x : 1.0f;
        float sz = fallback_tref->scale.z > 0.1f ? fallback_tref->scale.z : 1.0f;
        float lx = (wx - fallback_tref->offset.x) / sx;
        float lz = (wz - fallback_tref->offset.z) / sz;
        ds_surface_query_tile_local(
            ref_tile, lx, lz, base_y + ds_road_layer_y_tile(ref_tile, DS_ROAD_SECONDARY), true, &hit
        );
    }
    if (hit.found) {
        return hit.y + DS_TIRE_SURFACE_BIAS_M;
    }
    /* Safe fallback matching rendered secondary asphalt layer + tire clearance (never sink into road!). */
    return base_y + ds_road_layer_y_tile(ref_tile, DS_ROAD_SECONDARY) + DS_TIRE_SURFACE_BIAS_M;
}

static bool eval_pt_route_pose(
    const ds_world_view_t *world,
    const ds_world_tile_ref_t *tref,
    uint32_t pt_route_idx,
    uint32_t seg_idx,
    float seg_t,
    int8_t dir_sign,
    ds_vec3_t *out_pos,
    float *out_yaw,
    float *out_pitch,
    float *out_seg_len
) {
    const ds_tile_data_t *tile = tref->tile;
    if (tile == nullptr || pt_route_idx >= tile->pt_route_count) return false;
    const ds_dsmt_pt_route_t *rt = &tile->pt_routes[pt_route_idx];
    if (rt->pt_count < 2U || seg_idx + 1U >= rt->pt_count) return false;

    ds_dsmt_pt3_t a = tile->pt_pts[rt->first_pt + seg_idx];
    ds_dsmt_pt3_t b = tile->pt_pts[rt->first_pt + seg_idx + 1U];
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

    /* Trams run strictly on the centerline of real railway=tram rails (lane_off = 0);
     * buses offset gently to the right driving lane on roadways. */
    float lane_off = (rt->kind == DS_PT_TRAM) ? 0.0f : 1.55f;
    float rail_head_y = ds_tram_rail_offset_y(tile);

    float u = ds_clampf(seg_t, 0.0f, 1.0f);
    float wx = ax + dx * u + rx * lane_off;
    float wz = az + dz * u + rz * lane_off;
    float base_y = a.y + (b.y - a.y) * u + tref->offset.y;

    float wy = (rt->kind == DS_PT_BUS)
        ? query_bus_surface_world(world, tref, wx, wz, base_y)
        : (base_y + rail_head_y);

    float u2 = ds_clampf(u + (float)dir_sign * fminf(0.25f, 3.0f / len), 0.0f, 1.0f);
    float wx2 = ax + dx * u2 + rx * lane_off;
    float wz2 = az + dz * u2 + rz * lane_off;
    float base_y2 = a.y + (b.y - a.y) * u2 + tref->offset.y;
    float wy2 = (rt->kind == DS_PT_BUS)
        ? query_bus_surface_world(world, tref, wx2, wz2, base_y2)
        : (base_y2 + rail_head_y);

    float step_d = fabsf(u2 - u) * len;
    float pitch = (step_d > 0.1f) ? atanf(ds_clampf((wy2 - wy) / step_d, -0.22f, 0.22f)) : 0.0f;

    if (out_pos) *out_pos = (ds_vec3_t){wx, wy, wz};
    if (out_yaw) *out_yaw = atan2f(-ux, -uz);
    if (out_pitch) *out_pitch = pitch;
    if (out_seg_len) *out_seg_len = len;
    return true;
}

static bool eval_fallback_road_pose(
    const ds_world_tile_ref_t *tref,
    uint32_t road_idx,
    uint32_t seg_idx,
    float seg_t,
    int8_t dir_sign,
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
    float lane_off = oneway ? 0.0f : ds_clampf(r->width_m * 0.24f, 1.35f, 2.2f);

    float u = ds_clampf(seg_t, 0.0f, 1.0f);
    float wx = ax + dx * u + rx * lane_off;
    float wz = az + dz * u + rz * lane_off;

    float lx = (wx - tref->offset.x) / tref->scale.x;
    float lz = (wz - tref->offset.z) / tref->scale.z;
    float wy = ds_road_surface_eval(tile, r, a, b, u, lx, lz) + tref->offset.y + DS_TIRE_SURFACE_BIAS_M;

    float u2 = ds_clampf(u + (float)dir_sign * fminf(0.18f, 3.0f / len), 0.0f, 1.0f);
    float wx2 = ax + dx * u2 + rx * lane_off;
    float wz2 = az + dz * u2 + rz * lane_off;
    float wy2 = ds_road_surface_eval(
        tile, r, a, b, u2,
        (wx2 - tref->offset.x) / tref->scale.x,
        (wz2 - tref->offset.z) / tref->scale.z
    ) + tref->offset.y + DS_TIRE_SURFACE_BIAS_M;
    float step_d = fabsf(u2 - u) * len;
    float pitch = (step_d > 0.1f) ? atanf(ds_clampf((wy2 - wy) / step_d, -0.25f, 0.25f)) : 0.0f;

    if (out_pos) *out_pos = (ds_vec3_t){wx, wy, wz};
    if (out_yaw) *out_yaw = atan2f(-ux, -uz);
    if (out_pitch) *out_pitch = pitch;
    if (out_seg_len) *out_seg_len = len;
    return true;
}

static bool pick_next_pt_route(
    const ds_world_view_t *world,
    ds_transit_veh_t *v,
    ds_vec3_t end_pt,
    float cur_ux,
    float cur_uz
) {
    float best_score = -1e9f;
    uint32_t b_tx = 0U, b_ty = 0U, b_ri = 0U, b_si = 0U;
    float b_st = 0.0f;
    int8_t b_dir = 1;
    bool found = false;

    ds_pt_kind_t want_kind = (v->kind == DS_TRANSIT_TRAM) ? DS_PT_TRAM : DS_PT_BUS;

    for (size_t ti = 0; ti < world->tile_count; ++ti) {
        const ds_world_tile_ref_t *tref = &world->tiles[ti];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr || tile->pt_route_count == 0U) continue;

        for (uint32_t ri = 0; ri < tile->pt_route_count; ++ri) {
            if (tref->tile_x == v->tile_x && tref->tile_y == v->tile_y && ri == v->pt_route_idx) continue;
            const ds_dsmt_pt_route_t *rt = &tile->pt_routes[ri];
            if (rt->kind != want_kind || rt->pt_count < 2U) continue;

            const char *r_ref = ds_tile_str(tile, rt->ref_off);
            bool same_ref = (r_ref[0] != '\0' && strcmp(r_ref, v->line_ref) == 0);
            float ref_bonus = same_ref ? 24.0f : 0.0f;
            bool oneway = (rt->flags & DS_PT_FLAG_ONEWAY) != 0U;

            /* Search for nearest vertex along the candidate route (supports overlapping tile margins!) */
            for (uint32_t si = 0; si + 1U < rt->pt_count; ++si) {
                ds_dsmt_pt3_t p0 = tile->pt_pts[rt->first_pt + si];
                ds_dsmt_pt3_t p1 = tile->pt_pts[rt->first_pt + si + 1U];
                float x0 = p0.x * tref->scale.x + tref->offset.x;
                float z0 = p0.z * tref->scale.z + tref->offset.z;
                float d0 = hypotf(x0 - end_pt.x, z0 - end_pt.z);

                if (d0 < 24.0f) {
                    float dx = (p1.x * tref->scale.x + tref->offset.x) - x0;
                    float dz = (p1.z * tref->scale.z + tref->offset.z) - z0;
                    float l = hypotf(dx, dz);
                    if (l > 0.3f) {
                        float align = (dx / l) * cur_ux + (dz / l) * cur_uz;
                        if (align > 0.20f) {
                            /* Prefer picking near the start of the next tile's route */
                            float rem_pts = (float)(rt->pt_count - 1U - si);
                            float sc = ref_bonus + align * 14.0f - d0 * 0.65f + fminf(rem_pts, 8.0f) * 0.4f;
                            if (sc > best_score) {
                                best_score = sc;
                                b_tx = tref->tile_x; b_ty = tref->tile_y;
                                b_ri = ri; b_si = si; b_st = 0.05f; b_dir = 1;
                                found = true;
                            }
                        }
                        if (!oneway && -align > 0.20f && si > 0U) {
                            float sc = ref_bonus + (-align) * 14.0f - d0 * 0.65f + fminf((float)si, 8.0f) * 0.4f;
                            if (sc > best_score) {
                                best_score = sc;
                                b_tx = tref->tile_x; b_ty = tref->tile_y;
                                b_ri = ri; b_si = si - 1U; b_st = 0.95f; b_dir = -1;
                                found = true;
                            }
                        }
                    }
                }
            }
        }
    }

    if (found) {
        v->tile_x = b_tx;
        v->tile_y = b_ty;
        v->pt_route_idx = b_ri;
        v->seg_idx = b_si;
        v->seg_t = b_st;
        v->dir_sign = b_dir;
        const ds_world_tile_ref_t *ntref = find_tile_ref(world, b_tx, b_ty);
        if (ntref && ntref->tile && b_ri < ntref->tile->pt_route_count) {
            const ds_dsmt_pt_route_t *rt = &ntref->tile->pt_routes[b_ri];
            const char *ref_s = ds_tile_str(ntref->tile, rt->ref_off);
            const char *dst_s = ds_tile_str(ntref->tile, rt->dest_off);
            if (ref_s[0] != '\0') copy_str_trunc(v->line_ref, sizeof(v->line_ref), ref_s);
            if (dst_s[0] != '\0') copy_str_trunc(v->destination, sizeof(v->destination), dst_s);
            snprintf(v->line_code, sizeof(v->line_code), "%s %s",
                v->kind == DS_TRANSIT_TRAM ? "Tram" : "Bus", v->line_ref);
        }
    }
    return found;
}

static bool pick_next_fallback_road(
    const ds_world_view_t *world,
    ds_transit_veh_t *v,
    ds_vec3_t end_pt,
    float cur_ux,
    float cur_uz
) {
    float best_score = -1e9f;
    uint32_t b_tx = 0U, b_ty = 0U, b_ri = 0U, b_si = 0U;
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
            if (r->pt_count < 2U || r->width_m < 5.5f || r->road_class > DS_ROAD_TERTIARY) continue;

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

static bool spawn_on_real_pt_route(
    ds_transit_t *tr,
    const ds_world_view_t *world,
    const ds_vehicle_state_t *player,
    int slot,
    ds_pt_kind_t target_kind,
    double sim_time_s
) {
    /* Gather eligible real PTST routes of target_kind across loaded tiles */
    for (int attempt = 0; attempt < 42; ++attempt) {
        size_t ti = (size_t)(tr_rand(tr) % (uint32_t)world->tile_count);
        const ds_world_tile_ref_t *tref = &world->tiles[ti];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr || tile->pt_route_count == 0U) continue;

        uint32_t ri = tr_rand(tr) % tile->pt_route_count;
        const ds_dsmt_pt_route_t *rt = &tile->pt_routes[ri];
        if (rt->kind != target_kind || rt->pt_count < 2U) continue;

        /* Deterministic schedule-seeded position offset along the route polyline */
        uint32_t seg_cnt = rt->pt_count - 1U;
        uint32_t phase_mix = (uint32_t)((sim_time_s > 0.0 ? sim_time_s : 0.0) * 0.1) + (uint32_t)slot * 7U + tr_rand(tr);
        uint32_t si = phase_mix % seg_cnt;
        float st = 0.15f + 0.70f * ((float)(tr_rand(tr) & 255U) / 255.0f);
        bool oneway = (rt->flags & DS_PT_FLAG_ONEWAY) != 0U;
        int8_t dir = (oneway || (tr_rand(tr) & 1U) == 0U) ? 1 : -1;

        ds_vec3_t pos = {};
        float yaw = 0.0f, pitch = 0.0f, seg_len = 0.0f;
        if (!eval_pt_route_pose(world, tref, ri, si, st, dir, &pos, &yaw, &pitch, &seg_len)) continue;
        if (seg_len < 3.0f) continue;

        float dp = hypotf(pos.x - player->pos.x, pos.z - player->pos.z);
        float min_dp = (attempt < 24) ? 28.0f : 16.0f;
        if (dp < min_dp || dp > 340.0f) continue;

        bool crowded = false;
        for (int k = 0; k < DS_MAX_TRANSIT; ++k) {
            if (!tr->vehs[k].active) continue;
            if (hypotf(tr->vehs[k].pos.x - pos.x, tr->vehs[k].pos.z - pos.z) < 34.0f) {
                crowded = true;
                break;
            }
        }
        if (crowded) continue;

        bool is_tram = (target_kind == DS_PT_TRAM);
        const char *ref_s = ds_tile_str(tile, rt->ref_off);
        const char *dst_s = ds_tile_str(tile, rt->dest_off);
        if (ref_s[0] == '\0') ref_s = is_tram ? "5" : "51";
        if (dst_s[0] == '\0') dst_s = is_tram ? "Baunatal" : "Großenritte";

        ds_transit_veh_t v = {
            .active = true,
            .kind = is_tram ? DS_TRANSIT_TRAM : DS_TRANSIT_BUS,
            .line_color_rgb = rt->color_rgb ? rt->color_rgb : (is_tram ? 0xF2BA16U : 0x0A5699U),
            .using_pt_route = true,
            .tile_x = tref->tile_x,
            .tile_y = tref->tile_y,
            .pt_route_idx = ri,
            .seg_idx = si,
            .seg_t = st,
            .dir_sign = dir,
            .headway_s = rt->headway_s ? rt->headway_s : (is_tram ? 600U : 900U),
            .pos = pos,
            .yaw_rad = yaw,
            .pitch_rad = pitch,
            .speed_mps = is_tram ? 9.8f : 8.2f,
            .length_m = is_tram ? 16.2f : 11.8f,
            .width_m = is_tram ? 2.45f : 2.55f,
            .dist_since_stop_m = 45.0f + (float)(tr_rand(tr) % 60U),
        };
        copy_str_trunc(v.line_ref, sizeof(v.line_ref), ref_s);
        copy_str_trunc(v.destination, sizeof(v.destination), dst_s);
        snprintf(v.line_code, sizeof(v.line_code), "%s %s", is_tram ? "Tram" : "Bus", v.line_ref);
        tr->vehs[slot] = v;
        return true;
    }
    return false;
}

static bool spawn_fallback_bus(
    ds_transit_t *tr,
    const ds_world_view_t *world,
    const ds_vehicle_state_t *player,
    int slot
) {
    static const char *const BUS_REFS[4] = {"61", "51", "62", "55"};
    static const char *const BUS_DESTS[4] = {"Großenritte", "Baunatal", "Altenbauna", "Kassel"};

    for (int attempt = 0; attempt < 24; ++attempt) {
        size_t ti = (size_t)(tr_rand(tr) % (uint32_t)world->tile_count);
        const ds_world_tile_ref_t *tref = &world->tiles[ti];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr || tile->road_count == 0U) continue;

        uint32_t ri = tr_rand(tr) % tile->road_count;
        const ds_dsmt_road_t *r = &tile->roads[ri];
        if (r->pt_count < 2U || r->width_m < 5.8f || r->road_class > DS_ROAD_TERTIARY) continue;

        uint32_t si = tr_rand(tr) % (r->pt_count - 1U);
        float st = 0.20f + 0.60f * ((float)(tr_rand(tr) & 255U) / 255.0f);
        bool oneway = (r->flags & DS_ROAD_FLAG_ONEWAY) != 0U;
        int8_t dir = (oneway || (tr_rand(tr) & 1U) == 0U) ? 1 : -1;

        ds_vec3_t pos = {};
        float yaw = 0.0f, pitch = 0.0f, seg_len = 0.0f;
        if (!eval_fallback_road_pose(tref, ri, si, st, dir, &pos, &yaw, &pitch, &seg_len)) continue;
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

        int bi = slot % 4;
        ds_transit_veh_t v = {
            .active = true,
            .kind = DS_TRANSIT_BUS,
            .line_color_rgb = 0x0A5699U,
            .using_pt_route = false,
            .tile_x = tref->tile_x,
            .tile_y = tref->tile_y,
            .road_idx = ri,
            .seg_idx = si,
            .seg_t = st,
            .dir_sign = dir,
            .headway_s = 900U,
            .pos = pos,
            .yaw_rad = yaw,
            .pitch_rad = pitch,
            .speed_mps = 8.0f,
            .length_m = 11.8f,
            .width_m = 2.55f,
            .dist_since_stop_m = (float)(tr_rand(tr) % 90U),
        };
        copy_str_trunc(v.line_ref, sizeof(v.line_ref), BUS_REFS[bi]);
        copy_str_trunc(v.destination, sizeof(v.destination), BUS_DESTS[bi]);
        snprintf(v.line_code, sizeof(v.line_code), "Bus %s", BUS_REFS[bi]);
        tr->vehs[slot] = v;
        return true;
    }
    return false;
}

static bool find_nearby_real_stop(
    const ds_world_view_t *world,
    const ds_transit_veh_t *v,
    float fx,
    float fz,
    float rx,
    float rz,
    char *out_name,
    size_t out_cap
) {
    ds_pt_kind_t want = (v->kind == DS_TRANSIT_TRAM) ? DS_PT_TRAM : DS_PT_BUS;
    for (size_t ti = 0; ti < world->tile_count; ++ti) {
        const ds_world_tile_ref_t *tref = &world->tiles[ti];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr || tile->pt_stop_count == 0U) continue;
        for (uint32_t si = 0; si < tile->pt_stop_count; ++si) {
            const ds_dsmt_pt_stop_t *st = &tile->pt_stops[si];
            if (st->kind != want) continue;
            float sx = st->x * tref->scale.x + tref->offset.x;
            float sz = st->z * tref->scale.z + tref->offset.z;
            float dx = sx - v->pos.x;
            float dz = sz - v->pos.z;
            float along = dx * fx + dz * fz;
            float lat = fabsf(dx * rx + dz * rz);
            if (fabsf(along) <= 5.5f && lat <= 8.5f) {
                copy_str_trunc(out_name, out_cap, ds_tile_str(tile, st->name_off));
                return true;
            }
        }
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

    /* Scan loaded tiles for real OSM/GTFS PTST transit routes */
    bool has_real_tram = false;
    bool has_real_bus = false;
    bool has_real_stops = false;
    for (size_t ti = 0; ti < world->tile_count; ++ti) {
        const ds_tile_data_t *tile = world->tiles[ti].tile;
        if (tile == nullptr) continue;
        if (tile->pt_stop_count > 0U) has_real_stops = true;
        for (uint32_t ri = 0; ri < tile->pt_route_count; ++ri) {
            if (tile->pt_routes[ri].kind == DS_PT_TRAM) has_real_tram = true;
            else has_real_bus = true;
        }
    }
    tr->real_routes_loaded = has_real_tram || has_real_bus;

    tr->blink_clock += dt;
    bool blink_phase = fmodf(tr->blink_clock, 0.76f) < 0.38f;

    /* 1. Maintain active transit vehicles around the player (strictly on real PTST routes when present!) */
    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        ds_transit_veh_t *v = &tr->vehs[i];
        bool want_tram = (i == 0 || i == 3 || i == 6 || i == 9);

        if (v->active) {
            float dp = hypotf(v->pos.x - player->pos.x, v->pos.z - player->pos.z);
            bool stale_fallback = (!v->using_pt_route && tr->real_routes_loaded);
            if (dp > 360.0f || find_tile_ref(world, v->tile_x, v->tile_y) == nullptr || stale_fallback) {
                v->active = false;
            }
        }
        if (!v->active) {
            if (want_tram && has_real_tram) {
                if (!spawn_on_real_pt_route(tr, world, player, i, DS_PT_TRAM, sim_time_s) && has_real_bus) {
                    spawn_on_real_pt_route(tr, world, player, i, DS_PT_BUS, sim_time_s);
                }
            } else if (has_real_bus) {
                spawn_on_real_pt_route(tr, world, player, i, DS_PT_BUS, sim_time_s);
            } else if (has_real_tram) {
                spawn_on_real_pt_route(tr, world, player, i, DS_PT_TRAM, sim_time_s);
            } else if (i < 6) {
                /* Graceful offline fallback only for tiles without any PTST chunk */
                spawn_fallback_bus(tr, world, player, i);
            }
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
        float cruise_mps = (v->kind == DS_TRANSIT_TRAM) ? 11.8f : 10.2f;
        float desired = cruise_mps;

        /* Passenger stop (Haltestelle): strictly trigger at real OSM PTST stops when present! */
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
            char sname[40] = {};
            bool hit_real_stop = (v->dist_since_stop_m >= 55.0f) &&
                find_nearby_real_stop(world, v, fx, fz, rx, rz, sname, sizeof(sname));
            bool fallback_stop = (!has_real_stops && v->dist_since_stop_m >= 150.0f);
            if ((hit_real_stop || fallback_stop) && v->speed_mps < 13.0f) {
                v->at_stop = true;
                v->stop_timer_s = 7.2f;
                v->player_passed_this_stop = false;
                if (sname[0] != '\0') {
                    copy_str_trunc(v->stop_name, sizeof(v->stop_name), sname);
                }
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

        /* Yield if player is directly in front of bus/tram */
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
        float max_a = (dv >= 0.0f) ? 1.85f : 4.2f;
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

        /* Advance along real PTST route or fallback road */
        if (v->speed_mps > 0.01f) {
            float seg_len = 1.0f;
            ds_vec3_t cur_p = v->pos;
            bool ok = v->using_pt_route
                ? eval_pt_route_pose(world, tref, v->pt_route_idx, v->seg_idx, v->seg_t, v->dir_sign, &cur_p, &v->yaw_rad, &v->pitch_rad, &seg_len)
                : eval_fallback_road_pose(tref, v->road_idx, v->seg_idx, v->seg_t, v->dir_sign, &cur_p, &v->yaw_rad, &v->pitch_rad, &seg_len);
            if (!ok) {
                v->active = false;
                continue;
            }

            float step_m = v->speed_mps * dt;
            v->dist_since_stop_m += step_m;
            v->wheel_roll_rad -= step_m / 0.48f;
            v->seg_t += (float)v->dir_sign * (step_m / fmaxf(seg_len, 0.5f));

            uint32_t pt_count = v->using_pt_route
                ? tref->tile->pt_routes[v->pt_route_idx].pt_count
                : tref->tile->roads[v->road_idx].pt_count;

            if (v->dir_sign > 0 && v->seg_t >= 1.0f) {
                if (v->seg_idx + 2U < pt_count) {
                    v->seg_idx++;
                    v->seg_t -= 1.0f;
                } else {
                    bool cont = v->using_pt_route
                        ? pick_next_pt_route(world, v, cur_p, fx, fz)
                        : pick_next_fallback_road(world, v, cur_p, fx, fz);
                    if (!cont) {
                        v->active = false;
                        continue;
                    }
                }
            } else if (v->dir_sign < 0 && v->seg_t <= 0.0f) {
                if (v->seg_idx > 0U) {
                    v->seg_idx--;
                    v->seg_t += 1.0f;
                } else {
                    bool cont = v->using_pt_route
                        ? pick_next_pt_route(world, v, cur_p, fx, fz)
                        : pick_next_fallback_road(world, v, cur_p, fx, fz);
                    if (!cont) {
                        v->active = false;
                        continue;
                    }
                }
            }

            const ds_world_tile_ref_t *ntref = find_tile_ref(world, v->tile_x, v->tile_y);
            if (ntref) {
                if (v->using_pt_route) {
                    eval_pt_route_pose(world, ntref, v->pt_route_idx, v->seg_idx, v->seg_t, v->dir_sign, &v->pos, &v->yaw_rad, &v->pitch_rad, nullptr);
                } else {
                    eval_fallback_road_pose(ntref, v->road_idx, v->seg_idx, v->seg_t, v->dir_sign, &v->pos, &v->yaw_rad, &v->pitch_rad, nullptr);
                }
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
