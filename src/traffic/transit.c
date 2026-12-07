/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Timetable-Driven OSM/GTFS Public Transit (NVV Bus & KVG Tram, DFI, StVO § 20) */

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

static float wrap_angle_diff(float target, float current) {
    float d = fmodf(target - current + DS_PI_F, 2.0f * DS_PI_F);
    if (d < 0.0f) d += 2.0f * DS_PI_F;
    return d - DS_PI_F;
}

static double wrap_day_s(double tod_s) {
    double m = fmod(tod_s, 86400.0);
    if (m < 0.0) m += 86400.0;
    return m;
}

static uint32_t fnv1a_route_uid(ds_pt_kind_t kind, const char *ref, const char *dest, int8_t dir) {
    uint32_t h = 2166136261U;
    h = (h ^ (uint32_t)kind) * 16777619U;
    if (ref != nullptr) {
        for (const unsigned char *p = (const unsigned char *)ref; *p != 0U; ++p) {
            h = (h ^ (uint32_t)(*p)) * 16777619U;
        }
    }
    h = (h ^ (uint32_t)'|') * 16777619U;
    if (dest != nullptr) {
        for (const unsigned char *p = (const unsigned char *)dest; *p != 0U; ++p) {
            h = (h ^ (uint32_t)(*p)) * 16777619U;
        }
    }
    h = (h ^ (uint32_t)(dir >= 0 ? 1U : 2U)) * 16777619U;
    return h ? h : 1U;
}

static uint16_t effective_headway_s(uint16_t day_hw, uint16_t night_hw, double tod_s) {
    double t = wrap_day_s(tod_s);
    bool is_night = (t < 6.0 * 3600.0 || t >= 20.0 * 3600.0);
    uint16_t hw = day_hw ? day_hw : 900U;
    if (is_night) {
        hw = night_hw ? night_hw : (uint16_t)(hw <= 1800U ? hw * 2U : 3600U);
    }
    if (hw < 180U) hw = 180U;
    return hw;
}

static double active_tod_s(const ds_transit_t *tr, double sim_time_s) {
    if (tr != nullptr && tr->has_day_time) {
        return wrap_day_s(tr->day_time_s);
    }
    return wrap_day_s(9.0 * 3600.0 + (sim_time_s > 0.0 ? sim_time_s : 0.0));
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
    float road_layer = ds_road_layer_y_tile(ref_tile, DS_ROAD_SECONDARY);
    float solved_y = base_y + road_layer + DS_TIRE_SURFACE_BIAS_M;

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
        ds_surface_query_tile_local(ref_tile, lx, lz, base_y + road_layer, true, &hit);
    }
    if (hit.found) {
        float qy = hit.y + DS_TIRE_SURFACE_BIAS_M;
        /* Clamp minor driveway/shoulder surface query offsets strictly within ±30mm of solved
         * polyline elevation so buses never hop vertically across side-street junctions.
         */
        float lo = fmaxf(base_y + road_layer, solved_y - 0.030f);
        float hi = solved_y + 0.030f;
        return ds_clampf(qy, lo, hi);
    }
    return solved_y;
}

/* Walks along a PTST route polyline by signed distance delta_m (spanning adjacent segments!)
 * so bus (6.4m) and tram (10.4m) wheelbases sample true smooth grade without vertex spikes.
 */
static float sample_pt_axle_y(
    const ds_world_view_t *world,
    const ds_world_tile_ref_t *tref,
    const ds_dsmt_pt_route_t *rt,
    uint32_t seg_idx,
    float seg_t,
    int8_t dir_sign,
    float delta_m,
    float lane_off,
    float *out_travel_m
) {
    const ds_tile_data_t *tile = tref->tile;
    float sx = tref->scale.x > 0.01f ? tref->scale.x : 1.0f;
    float sz = tref->scale.z > 0.01f ? tref->scale.z : 1.0f;

    uint32_t cur_seg = seg_idx;
    float u = ds_clampf(seg_t, 0.0f, 1.0f);
    float rem = fabsf(delta_m);
    int8_t walk_dir = (delta_m >= 0.0f) ? dir_sign : (int8_t)(-dir_sign);
    float walked = 0.0f;

    for (int iter = 0; iter < 8 && rem > 1e-3f; ++iter) {
        ds_dsmt_pt3_t a = tile->pt_pts[rt->first_pt + cur_seg];
        ds_dsmt_pt3_t b = tile->pt_pts[rt->first_pt + cur_seg + 1U];
        float len = hypotf((b.x - a.x) * sx, (b.z - a.z) * sz);
        if (len < 0.05f) break;

        float avail = (walk_dir > 0) ? ((1.0f - u) * len) : (u * len);
        if (rem <= avail || avail < 1e-3f) {
            float step = fminf(rem, avail);
            float du = step / len;
            u = ds_clampf(u + (walk_dir > 0 ? du : -du), 0.0f, 1.0f);
            walked += step;
            rem -= step;
            break;
        }
        walked += avail;
        rem -= avail;
        if (walk_dir > 0) {
            if (cur_seg + 2U < rt->pt_count) {
                cur_seg++;
                u = 0.0f;
            } else {
                u = 1.0f;
                break;
            }
        } else {
            if (cur_seg > 0U) {
                cur_seg--;
                u = 1.0f;
            } else {
                u = 0.0f;
                break;
            }
        }
    }

    ds_dsmt_pt3_t a = tile->pt_pts[rt->first_pt + cur_seg];
    ds_dsmt_pt3_t b = tile->pt_pts[rt->first_pt + cur_seg + 1U];
    float dx = (b.x - a.x) * sx;
    float dz = (b.z - a.z) * sz;
    float len = hypotf(dx, dz);
    float ux = (len > 0.05f) ? ((dx / len) * (float)dir_sign) : 0.0f;
    float uz = (len > 0.05f) ? ((dz / len) * (float)dir_sign) : -1.0f;
    float rx = -uz;
    float rz = ux;

    float wx = (a.x + (b.x - a.x) * u) * sx + tref->offset.x + rx * lane_off;
    float wz = (a.z + (b.z - a.z) * u) * sz + tref->offset.z + rz * lane_off;
    float base_y = a.y + (b.y - a.y) * u + tref->offset.y;

    if (out_travel_m) *out_travel_m = walked;
    if (rt->kind == DS_PT_BUS) {
        return query_bus_surface_world(world, tref, wx, wz, base_y);
    }
    return base_y + ds_tram_rail_offset_y(tile);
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
    float *out_roll,
    float *out_seg_len
) {
    const ds_tile_data_t *tile = tref->tile;
    if (tile == nullptr || pt_route_idx >= tile->pt_route_count) return false;
    const ds_dsmt_pt_route_t *rt = &tile->pt_routes[pt_route_idx];
    if (rt->pt_count < 2U || seg_idx + 1U >= rt->pt_count) return false;

    float sx = tref->scale.x > 0.01f ? tref->scale.x : 1.0f;
    float sz = tref->scale.z > 0.01f ? tref->scale.z : 1.0f;

    ds_dsmt_pt3_t a = tile->pt_pts[rt->first_pt + seg_idx];
    ds_dsmt_pt3_t b = tile->pt_pts[rt->first_pt + seg_idx + 1U];
    float ax = a.x * sx + tref->offset.x;
    float az = a.z * sz + tref->offset.z;
    float bx = b.x * sx + tref->offset.x;
    float bz = b.z * sz + tref->offset.z;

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

    float wy_c = (rt->kind == DS_PT_BUS)
        ? query_bus_surface_world(world, tref, wx, wz, base_y)
        : (base_y + rail_head_y);

    /* Multi-segment bogie/axle sampling across true wheelbase (10.4m tram / 6.4m bus) */
    float half_wb = (rt->kind == DS_PT_TRAM) ? 5.2f : 3.2f;
    float df = 0.0f, dr = 0.0f;
    float wy_f = sample_pt_axle_y(world, tref, rt, seg_idx, seg_t, dir_sign, half_wb, lane_off, &df);
    float wy_r = sample_pt_axle_y(world, tref, rt, seg_idx, seg_t, dir_sign, -half_wb, lane_off, &dr);
    float span = df + dr;
    float pitch = (span > 0.6f) ? atanf(ds_clampf((wy_f - wy_r) / span, -0.18f, 0.18f)) : 0.0f;

    float roll = 0.0f;
    if (rt->kind == DS_PT_BUS) {
        float wy_l = query_bus_surface_world(world, tref, wx - rx * 1.05f, wz - rz * 1.05f, base_y);
        float wy_rt = query_bus_surface_world(world, tref, wx + rx * 1.05f, wz + rz * 1.05f, base_y);
        roll = atanf(ds_clampf((wy_rt - wy_l) / 2.10f, -0.10f, 0.10f));
    }

    float wy = 0.5f * (wy_c + 0.5f * (wy_f + wy_r));
    if (rt->kind == DS_PT_TRAM && fabsf(wy - wy_c) < 0.025f) {
        wy = wy_c;
    }

    if (out_pos) *out_pos = (ds_vec3_t){wx, wy, wz};
    if (out_yaw) *out_yaw = atan2f(-ux, -uz);
    if (out_pitch) *out_pitch = pitch;
    if (out_roll) *out_roll = roll;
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
    float *out_roll,
    float *out_seg_len
) {
    const ds_tile_data_t *tile = tref->tile;
    if (tile == nullptr || road_idx >= tile->road_count) return false;
    const ds_dsmt_road_t *r = &tile->roads[road_idx];
    if (r->pt_count < 2U || seg_idx + 1U >= r->pt_count) return false;

    float sx = tref->scale.x > 0.01f ? tref->scale.x : 1.0f;
    float sz = tref->scale.z > 0.01f ? tref->scale.z : 1.0f;

    ds_dsmt_pt3_t a = tile->road_pts[r->first_pt + seg_idx];
    ds_dsmt_pt3_t b = tile->road_pts[r->first_pt + seg_idx + 1U];
    float ax = a.x * sx + tref->offset.x;
    float az = a.z * sz + tref->offset.z;
    float bx = b.x * sx + tref->offset.x;
    float bz = b.z * sz + tref->offset.z;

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

    float lx = (wx - tref->offset.x) / sx;
    float lz = (wz - tref->offset.z) / sz;
    float wy = ds_road_surface_eval(tile, r, a, b, u, lx, lz) + tref->offset.y + DS_TIRE_SURFACE_BIAS_M;

    float du = fminf(0.35f, 3.0f / fmaxf(len, 0.5f));
    float uf = ds_clampf(u + (float)dir_sign * du, 0.0f, 1.0f);
    float ur = ds_clampf(u - (float)dir_sign * du, 0.0f, 1.0f);
    float wy_f = ds_road_surface_eval(
        tile, r, a, b, uf,
        (ax + dx * uf + rx * lane_off - tref->offset.x) / sx,
        (az + dz * uf + rz * lane_off - tref->offset.z) / sz
    ) + tref->offset.y + DS_TIRE_SURFACE_BIAS_M;
    float wy_r = ds_road_surface_eval(
        tile, r, a, b, ur,
        (ax + dx * ur + rx * lane_off - tref->offset.x) / sx,
        (az + dz * ur + rz * lane_off - tref->offset.z) / sz
    ) + tref->offset.y + DS_TIRE_SURFACE_BIAS_M;
    float step_d = fabsf(uf - ur) * len;
    float pitch = (step_d > 0.4f) ? atanf(ds_clampf((wy_f - wy_r) / step_d, -0.18f, 0.18f)) : 0.0f;

    if (out_pos) *out_pos = (ds_vec3_t){wx, wy, wz};
    if (out_yaw) *out_yaw = atan2f(-ux, -uz);
    if (out_pitch) *out_pitch = pitch;
    if (out_roll) *out_roll = 0.0f;
    if (out_seg_len) *out_seg_len = len;
    return true;
}

/* Maps a fractional progress [0..1] along a PTST polyline by arc length to (seg_idx, seg_t). */
static bool locate_pt_route_fraction(
    const ds_world_tile_ref_t *tref,
    const ds_dsmt_pt_route_t *rt,
    float frac,
    uint32_t *out_seg,
    float *out_t
) {
    if (tref == nullptr || tref->tile == nullptr || rt == nullptr || rt->pt_count < 2U) return false;
    float sx = tref->scale.x > 0.01f ? tref->scale.x : 1.0f;
    float sz = tref->scale.z > 0.01f ? tref->scale.z : 1.0f;
    float total_len = 0.0f;
    for (uint32_t si = 0; si + 1U < rt->pt_count; ++si) {
        ds_dsmt_pt3_t a = tref->tile->pt_pts[rt->first_pt + si];
        ds_dsmt_pt3_t b = tref->tile->pt_pts[rt->first_pt + si + 1U];
        total_len += hypotf((b.x - a.x) * sx, (b.z - a.z) * sz);
    }
    if (total_len < 1.0f) return false;

    float target_d = ds_clampf(frac, 0.02f, 0.98f) * total_len;
    float acc = 0.0f;
    for (uint32_t si = 0; si + 1U < rt->pt_count; ++si) {
        ds_dsmt_pt3_t a = tref->tile->pt_pts[rt->first_pt + si];
        ds_dsmt_pt3_t b = tref->tile->pt_pts[rt->first_pt + si + 1U];
        float l = hypotf((b.x - a.x) * sx, (b.z - a.z) * sz);
        if (acc + l >= target_d && l > 0.1f) {
            *out_seg = si;
            *out_t = ds_clampf((target_d - acc) / l, 0.0f, 1.0f);
            return true;
        }
        acc += l;
    }
    *out_seg = rt->pt_count - 2U;
    *out_t = 0.95f;
    return true;
}

/* Computes fractional arc-length progress [0..1] along the current PTST tile slice. */
static float compute_pt_route_fraction(
    const ds_world_tile_ref_t *tref,
    const ds_dsmt_pt_route_t *rt,
    uint32_t seg_idx,
    float seg_t
) {
    if (tref == nullptr || tref->tile == nullptr || rt == nullptr || rt->pt_count < 2U) return 0.5f;
    float sx = tref->scale.x > 0.01f ? tref->scale.x : 1.0f;
    float sz = tref->scale.z > 0.01f ? tref->scale.z : 1.0f;
    float total_len = 0.0f;
    float passed = 0.0f;
    for (uint32_t si = 0; si + 1U < rt->pt_count; ++si) {
        ds_dsmt_pt3_t a = tref->tile->pt_pts[rt->first_pt + si];
        ds_dsmt_pt3_t b = tref->tile->pt_pts[rt->first_pt + si + 1U];
        float l = hypotf((b.x - a.x) * sx, (b.z - a.z) * sz);
        if (si < seg_idx) passed += l;
        else if (si == seg_idx) passed += l * ds_clampf(seg_t, 0.0f, 1.0f);
        total_len += l;
    }
    return (total_len > 0.5f) ? ds_clampf(passed / total_len, 0.0f, 1.0f) : 0.5f;
}

static uint32_t route_uid_for_tile_route(const ds_tile_data_t *tile, uint32_t ri, int8_t dir) {
    if (tile == nullptr || ri >= tile->pt_route_count) return 1U;
    if (tile->pt_sched_count == tile->pt_route_count && tile->pt_scheds != nullptr &&
        tile->pt_scheds[ri].route_uid != 0U) {
        return tile->pt_scheds[ri].route_uid;
    }
    const ds_dsmt_pt_route_t *rt = &tile->pt_routes[ri];
    return fnv1a_route_uid(rt->kind, ds_tile_str(tile, rt->ref_off), ds_tile_str(tile, rt->dest_off), dir);
}

static bool route_uid_is_active(const ds_transit_t *tr, uint32_t route_uid) {
    if (route_uid == 0U) return false;
    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        if (tr->vehs[i].active && tr->vehs[i].route_uid == route_uid) return true;
    }
    return false;
}

static uint32_t count_active_by_line_ref(const ds_transit_t *tr, ds_transit_kind_t kind, const char *line_ref) {
    uint32_t n = 0U;
    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        if (!tr->vehs[i].active) continue;
        if (tr->vehs[i].kind == kind && strcmp(tr->vehs[i].line_ref, line_ref) == 0) {
            n++;
        }
    }
    return n;
}

static bool transit_too_crowded(const ds_transit_t *tr, ds_vec3_t pos, float min_dist) {
    float min_sq = min_dist * min_dist;
    for (int k = 0; k < DS_MAX_TRANSIT; ++k) {
        if (!tr->vehs[k].active) continue;
        float dx = tr->vehs[k].pos.x - pos.x;
        float dz = tr->vehs[k].pos.z - pos.z;
        if (dx * dx + dz * dz < min_sq) return true;
    }
    return false;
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

            uint32_t cand_uid = route_uid_for_tile_route(tile, ri, 1);
            const char *r_ref = ds_tile_str(tile, rt->ref_off);
            bool same_uid = (v->route_uid != 0U && cand_uid == v->route_uid);
            bool same_ref = (r_ref[0] != '\0' && strcmp(r_ref, v->line_ref) == 0);
            float ref_bonus = same_uid ? 48.0f : (same_ref ? 24.0f : 0.0f);
            bool oneway = (rt->flags & DS_PT_FLAG_ONEWAY) != 0U;

            for (uint32_t si = 0; si + 1U < rt->pt_count; ++si) {
                ds_dsmt_pt3_t p0 = tile->pt_pts[rt->first_pt + si];
                ds_dsmt_pt3_t p1 = tile->pt_pts[rt->first_pt + si + 1U];
                float x0 = p0.x * tref->scale.x + tref->offset.x;
                float z0 = p0.z * tref->scale.z + tref->offset.z;
                float d0 = hypotf(x0 - end_pt.x, z0 - end_pt.z);

                /* Tightened 14m radius prevents jumping sideways onto parallel roads */
                if (d0 < 14.0f && fabsf((p0.y + tref->offset.y) - end_pt.y) < 2.2f) {
                    float dx = (p1.x * tref->scale.x + tref->offset.x) - x0;
                    float dz = (p1.z * tref->scale.z + tref->offset.z) - z0;
                    float l = hypotf(dx, dz);
                    if (l > 0.3f) {
                        float align = (dx / l) * cur_ux + (dz / l) * cur_uz;
                        if (align > 0.35f) {
                            float rem_pts = (float)(rt->pt_count - 1U - si);
                            float sc = ref_bonus + align * 14.0f - d0 * 1.1f + fminf(rem_pts, 8.0f) * 0.4f;
                            if (sc > best_score) {
                                best_score = sc;
                                b_tx = tref->tile_x; b_ty = tref->tile_y;
                                b_ri = ri; b_si = si; b_st = 0.02f; b_dir = 1;
                                found = true;
                            }
                        }
                        if (!oneway && !same_uid && -align > 0.35f && si > 0U) {
                            float sc = ref_bonus + (-align) * 14.0f - d0 * 1.1f + fminf((float)si, 8.0f) * 0.4f;
                            if (sc > best_score) {
                                best_score = sc;
                                b_tx = tref->tile_x; b_ty = tref->tile_y;
                                b_ri = ri; b_si = si - 1U; b_st = 0.98f; b_dir = -1;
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
            if (ntref->tile->pt_sched_count == ntref->tile->pt_route_count && ntref->tile->pt_scheds != nullptr) {
                const ds_dsmt_pt_sched_t *sc = &ntref->tile->pt_scheds[b_ri];
                v->start_time_s = sc->start_time_s;
                v->end_time_s = sc->end_time_s;
                v->night_headway_s = sc->night_headway_s;
                v->first_dep_s = sc->first_dep_s;
                if (sc->route_uid != 0U) v->route_uid = sc->route_uid;
            }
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

            if (d0 < 8.0f && fabsf((p0.y + tref->offset.y) - end_pt.y) < 1.8f) {
                ds_dsmt_pt3_t q = tile->road_pts[r->first_pt + 1U];
                float dx = (q.x * tref->scale.x + tref->offset.x) - x0;
                float dz = (q.z * tref->scale.z + tref->offset.z) - z0;
                float l = hypotf(dx, dz);
                if (l > 0.3f) {
                    float align = (dx / l) * cur_ux + (dz / l) * cur_uz;
                    if (align > -0.25f) {
                        float sc = align * 12.0f - d0 * 0.85f;
                        if (sc > best_score) {
                            best_score = sc;
                            b_tx = tref->tile_x; b_ty = tref->tile_y;
                            b_ri = ri; b_si = 0U; b_st = 0.02f; b_dir = 1;
                            found = true;
                        }
                    }
                }
            }
            if (!oneway && d1 < 8.0f && fabsf((p1.y + tref->offset.y) - end_pt.y) < 1.8f) {
                ds_dsmt_pt3_t q = tile->road_pts[r->first_pt + r->pt_count - 2U];
                float dx = (q.x * tref->scale.x + tref->offset.x) - x1;
                float dz = (q.z * tref->scale.z + tref->offset.z) - z1;
                float l = hypotf(dx, dz);
                if (l > 0.3f) {
                    float align = (dx / l) * cur_ux + (dz / l) * cur_uz;
                    if (align > -0.25f) {
                        float sc = align * 12.0f - d1 * 0.85f;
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

/* Strictly timetable-driven spawning for tiles that carry baked PTSH NVV/KVG schedules.
 * Only spawns a bus or tram when a scheduled trip is currently traversing this tile's route slice
 * according to live/in-game time of day, enforcing <= 1 vehicle per route_uid and <= 2 per line.
 */
static void spawn_scheduled_pt_vehicles(
    ds_transit_t *tr,
    const ds_world_view_t *world,
    const ds_vehicle_state_t *player,
    double tod_s
) {
    uint8_t active_n = 0U;
    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        if (tr->vehs[i].active) active_n++;
    }
    if (active_n >= DS_TRANSIT_ACTIVE_CAP) return;

    for (size_t ti = 0; ti < world->tile_count && active_n < DS_TRANSIT_ACTIVE_CAP; ++ti) {
        const ds_world_tile_ref_t *tref = &world->tiles[ti];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr || tile->pt_route_count == 0U ||
            tile->pt_sched_count != tile->pt_route_count || tile->pt_scheds == nullptr) {
            continue;
        }

        for (uint32_t ri = 0; ri < tile->pt_route_count && active_n < DS_TRANSIT_ACTIVE_CAP; ++ri) {
            const ds_dsmt_pt_route_t *rt = &tile->pt_routes[ri];
            const ds_dsmt_pt_sched_t *sc = &tile->pt_scheds[ri];
            if (rt->pt_count < 2U) continue;

            uint32_t uid = sc->route_uid ? sc->route_uid : route_uid_for_tile_route(tile, ri, 1);
            if (route_uid_is_active(tr, uid)) continue;

            bool is_tram = (rt->kind == DS_PT_TRAM);
            const char *ref_s = ds_tile_str(tile, rt->ref_off);
            const char *dst_s = ds_tile_str(tile, rt->dest_off);
            if (ref_s[0] == '\0') ref_s = is_tram ? "5" : "51";
            if (dst_s[0] == '\0') dst_s = is_tram ? "Baunatal" : "Großenritte";

            /* Strictly 1-2 vehicles per line number across both directions (no bus parades!) */
            if (count_active_by_line_ref(tr, is_tram ? DS_TRANSIT_TRAM : DS_TRANSIT_BUS, ref_s) >= 2U) {
                continue;
            }

            uint16_t hw = effective_headway_s(rt->headway_s, sc->night_headway_s, tod_s);
            double first_dep = (double)(sc->first_dep_s % hw);
            double phase = fmod(tod_s - first_dep, (double)hw);
            if (phase < 0.0) phase += (double)hw;

            float t_start = (float)sc->start_time_s;
            float t_end = (float)sc->end_time_s;
            if (t_end <= t_start + 1.0f) t_end = t_start + 20.0f;
            float total_t = fmaxf((float)sc->total_time_s, t_end);

            /* Check if any scheduled trip k is currently within [start_time_s, end_time_s] */
            bool trip_match = false;
            float matched_t = 0.0f;
            double matched_dep_tod = 0.0;
            for (int k = 0; k < 6; ++k) {
                double t_trip = phase + (double)k * (double)hw;
                if (t_trip > (double)total_t + 10.0) break;
                if (t_trip >= (double)t_start && t_trip <= (double)t_end) {
                    trip_match = true;
                    matched_t = (float)t_trip;
                    matched_dep_tod = wrap_day_s(tod_s - t_trip);
                    break;
                }
            }
            if (!trip_match) continue;

            float frac = ds_clampf((matched_t - t_start) / fmaxf(1.0f, t_end - t_start), 0.02f, 0.96f);
            uint32_t si = 0U;
            float st = 0.0f;
            if (!locate_pt_route_fraction(tref, rt, frac, &si, &st)) continue;

            ds_vec3_t pos = {};
            float yaw = 0.0f, pitch = 0.0f, roll = 0.0f, seg_len = 0.0f;
            if (!eval_pt_route_pose(world, tref, ri, si, st, 1, &pos, &yaw, &pitch, &roll, &seg_len)) continue;

            float dp = hypotf(pos.x - player->pos.x, pos.z - player->pos.z);
            if (dp < 16.0f || dp > 380.0f) continue;
            if (transit_too_crowded(tr, pos, 68.0f)) continue;

            int free_slot = -1;
            for (int s = 0; s < DS_MAX_TRANSIT; ++s) {
                if (!tr->vehs[s].active) {
                    free_slot = s;
                    break;
                }
            }
            if (free_slot < 0) break;

            ds_transit_veh_t v = {
                .active = true,
                .kind = is_tram ? DS_TRANSIT_TRAM : DS_TRANSIT_BUS,
                .line_color_rgb = rt->color_rgb ? rt->color_rgb : (is_tram ? 0xF2BA16U : 0x0A5699U),
                .using_pt_route = true,
                .tile_x = tref->tile_x,
                .tile_y = tref->tile_y,
                .pt_route_idx = ri,
                .route_uid = uid,
                .seg_idx = si,
                .seg_t = st,
                .dir_sign = 1,
                .headway_s = rt->headway_s ? rt->headway_s : (is_tram ? 600U : 900U),
                .night_headway_s = sc->night_headway_s,
                .first_dep_s = sc->first_dep_s,
                .start_time_s = sc->start_time_s,
                .end_time_s = sc->end_time_s,
                .trip_dep_tod_s = matched_dep_tod,
                .pos = pos,
                .yaw_rad = yaw,
                .pitch_rad = pitch,
                .roll_rad = roll,
                .speed_mps = is_tram ? 9.6f : 8.2f,
                .length_m = is_tram ? 16.2f : 11.8f,
                .width_m = is_tram ? 2.45f : 2.55f,
                .dist_since_stop_m = 65.0f,
            };
            copy_str_trunc(v.line_ref, sizeof(v.line_ref), ref_s);
            copy_str_trunc(v.destination, sizeof(v.destination), dst_s);
            snprintf(v.line_code, sizeof(v.line_code), "%s %s", is_tram ? "Tram" : "Bus", v.line_ref);
            tr->vehs[free_slot] = v;
            active_n++;
        }
    }
}

/* Fallback real-PTST spawning for v0.6.0-v0.6.2 tiles without PTSH chunk (still enforces <= 1 per route). */
static bool spawn_on_unscheduled_pt_route(
    ds_transit_t *tr,
    const ds_world_view_t *world,
    const ds_vehicle_state_t *player,
    int slot,
    ds_pt_kind_t target_kind,
    double tod_s
) {
    for (int attempt = 0; attempt < 36; ++attempt) {
        size_t ti = (size_t)(tr_rand(tr) % (uint32_t)world->tile_count);
        const ds_world_tile_ref_t *tref = &world->tiles[ti];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr || tile->pt_route_count == 0U) continue;

        uint32_t ri = tr_rand(tr) % tile->pt_route_count;
        const ds_dsmt_pt_route_t *rt = &tile->pt_routes[ri];
        if (rt->kind != target_kind || rt->pt_count < 2U) continue;

        bool is_tram = (target_kind == DS_PT_TRAM);
        const char *ref_s = ds_tile_str(tile, rt->ref_off);
        const char *dst_s = ds_tile_str(tile, rt->dest_off);
        if (ref_s[0] == '\0') ref_s = is_tram ? "5" : "51";
        if (dst_s[0] == '\0') dst_s = is_tram ? "Baunatal" : "Großenritte";

        bool oneway = (rt->flags & DS_PT_FLAG_ONEWAY) != 0U;
        int8_t dir = (oneway || (tr_rand(tr) & 1U) == 0U) ? 1 : -1;
        uint32_t uid = route_uid_for_tile_route(tile, ri, dir);
        if (route_uid_is_active(tr, uid)) continue;
        if (count_active_by_line_ref(tr, is_tram ? DS_TRANSIT_TRAM : DS_TRANSIT_BUS, ref_s) >= 2U) continue;

        /* Deterministic headway-seeded progress along route */
        uint16_t hw = rt->headway_s ? rt->headway_s : (is_tram ? 600U : 900U);
        float frac = (float)fmod(tod_s + (double)(uid % hw), (double)hw) / (float)hw;
        frac = 0.12f + 0.76f * frac;
        uint32_t si = 0U;
        float st = 0.0f;
        if (!locate_pt_route_fraction(tref, rt, frac, &si, &st)) continue;

        ds_vec3_t pos = {};
        float yaw = 0.0f, pitch = 0.0f, roll = 0.0f, seg_len = 0.0f;
        if (!eval_pt_route_pose(world, tref, ri, si, st, dir, &pos, &yaw, &pitch, &roll, &seg_len)) continue;
        if (seg_len < 3.0f) continue;

        float dp = hypotf(pos.x - player->pos.x, pos.z - player->pos.z);
        float min_dp = (attempt < 20) ? 28.0f : 16.0f;
        if (dp < min_dp || dp > 340.0f) continue;
        if (transit_too_crowded(tr, pos, 55.0f)) continue;

        ds_transit_veh_t v = {
            .active = true,
            .kind = is_tram ? DS_TRANSIT_TRAM : DS_TRANSIT_BUS,
            .line_color_rgb = rt->color_rgb ? rt->color_rgb : (is_tram ? 0xF2BA16U : 0x0A5699U),
            .using_pt_route = true,
            .tile_x = tref->tile_x,
            .tile_y = tref->tile_y,
            .pt_route_idx = ri,
            .route_uid = uid,
            .seg_idx = si,
            .seg_t = st,
            .dir_sign = dir,
            .headway_s = hw,
            .pos = pos,
            .yaw_rad = yaw,
            .pitch_rad = pitch,
            .roll_rad = roll,
            .speed_mps = is_tram ? 9.8f : 8.2f,
            .length_m = is_tram ? 16.2f : 11.8f,
            .width_m = is_tram ? 2.45f : 2.55f,
            .dist_since_stop_m = 60.0f,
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
        float yaw = 0.0f, pitch = 0.0f, roll = 0.0f, seg_len = 0.0f;
        if (!eval_fallback_road_pose(tref, ri, si, st, dir, &pos, &yaw, &pitch, &roll, &seg_len)) continue;
        if (seg_len < 12.0f) continue;

        float dp = hypotf(pos.x - player->pos.x, pos.z - player->pos.z);
        if (dp < 36.0f || dp > 280.0f) continue;
        if (transit_too_crowded(tr, pos, 75.0f)) continue;

        int bi = slot % 4;
        ds_transit_veh_t v = {
            .active = true,
            .kind = DS_TRANSIT_BUS,
            .line_color_rgb = 0x0A5699U,
            .using_pt_route = false,
            .tile_x = tref->tile_x,
            .tile_y = tref->tile_y,
            .road_idx = ri,
            .route_uid = fnv1a_route_uid(DS_PT_BUS, BUS_REFS[bi], BUS_DESTS[bi], dir),
            .seg_idx = si,
            .seg_t = st,
            .dir_sign = dir,
            .headway_s = 900U,
            .pos = pos,
            .yaw_rad = yaw,
            .pitch_rad = pitch,
            .roll_rad = roll,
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
    tr->day_time_s = 9.0 * 3600.0;
    tr->last_day_time_s = tr->day_time_s;
}

void ds_transit_clear(ds_transit_t *tr) {
    if (tr == nullptr) return;
    uint32_t rng = tr->rng_state;
    double tod = tr->day_time_s;
    bool has_tod = tr->has_day_time;
    memset(tr, 0, sizeof(*tr));
    tr->rng_state = rng;
    tr->day_time_s = tod;
    tr->last_day_time_s = tod;
    tr->has_day_time = has_tod;
}

void ds_transit_set_time_of_day(ds_transit_t *tr, double tod_s) {
    if (tr == nullptr) return;
    double w = wrap_day_s(tod_s);
    if (!tr->has_day_time) {
        tr->last_day_time_s = w;
        tr->has_day_time = true;
    }
    tr->day_time_s = w;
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

    double tod_s = active_tod_s(tr, sim_time_s);

    /* Re-sync scheduled vehicles immediately when the user jumps the time-of-day slider! */
    if (tr->has_day_time) {
        double dtod = fabs(tod_s - tr->last_day_time_s);
        if (dtod > 43200.0) dtod = 86400.0 - dtod;
        if (dtod > 45.0) {
            for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
                if (tr->vehs[i].using_pt_route) tr->vehs[i].active = false;
            }
        }
        tr->last_day_time_s = tod_s;
    }

    /* Scan loaded tiles for real OSM/GTFS PTST routes and PTSH timetables */
    bool has_real_tram = false;
    bool has_real_bus = false;
    bool has_real_stops = false;
    bool has_ptsh_sched = false;
    for (size_t ti = 0; ti < world->tile_count; ++ti) {
        const ds_tile_data_t *tile = world->tiles[ti].tile;
        if (tile == nullptr) continue;
        if (tile->pt_stop_count > 0U) has_real_stops = true;
        if (tile->pt_sched_count > 0U && tile->pt_sched_count == tile->pt_route_count) {
            has_ptsh_sched = true;
        }
        for (uint32_t ri = 0; ri < tile->pt_route_count; ++ri) {
            if (tile->pt_routes[ri].kind == DS_PT_TRAM) has_real_tram = true;
            else has_real_bus = true;
        }
    }
    tr->real_routes_loaded = has_real_tram || has_real_bus;
    tr->schedule_loaded = has_ptsh_sched;

    tr->blink_clock += dt;
    bool blink_phase = fmodf(tr->blink_clock, 0.76f) < 0.38f;

    /* 1. Despawn out-of-range or stale transit vehicles */
    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        ds_transit_veh_t *v = &tr->vehs[i];
        if (!v->active) continue;
        float dp = hypotf(v->pos.x - player->pos.x, v->pos.z - player->pos.z);
        bool stale_fallback = (!v->using_pt_route && tr->real_routes_loaded);
        if (dp > 400.0f || find_tile_ref(world, v->tile_x, v->tile_y) == nullptr || stale_fallback) {
            v->active = false;
        }
    }

    /* 2. Spawn strictly according to timetable (PTSH) or calm per-route fallback */
    if (has_ptsh_sched) {
        spawn_scheduled_pt_vehicles(tr, world, player, tod_s);
    } else if (tr->real_routes_loaded) {
        for (int i = 0; i < DS_TRANSIT_ACTIVE_CAP; ++i) {
            if (tr->vehs[i].active) continue;
            bool want_tram = (i == 0 || i == 3);
            if (want_tram && has_real_tram) {
                if (!spawn_on_unscheduled_pt_route(tr, world, player, i, DS_PT_TRAM, tod_s) && has_real_bus) {
                    spawn_on_unscheduled_pt_route(tr, world, player, i, DS_PT_BUS, tod_s);
                }
            } else if (has_real_bus) {
                spawn_on_unscheduled_pt_route(tr, world, player, i, DS_PT_BUS, tod_s);
            } else if (has_real_tram) {
                spawn_on_unscheduled_pt_route(tr, world, player, i, DS_PT_TRAM, tod_s);
            }
        }
    } else {
        /* Graceful offline fallback only for tiles without any PTST chunk (max 3 calm buses) */
        for (int i = 0; i < 3; ++i) {
            if (!tr->vehs[i].active) {
                spawn_fallback_bus(tr, world, player, i);
            }
        }
    }

    /* 3. Step each active bus / tram with smooth zero-bounce suspension */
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
        float cruise_mps = (v->kind == DS_TRANSIT_TRAM) ? 11.4f : 9.8f;

        /* Gentle timetable pacing (±12%) when running on baked PTSH schedules */
        if (v->using_pt_route && v->end_time_s > v->start_time_s + 5U &&
            v->pt_route_idx < tref->tile->pt_route_count) {
            float frac = compute_pt_route_fraction(tref, &tref->tile->pt_routes[v->pt_route_idx], v->seg_idx, v->seg_t);
            double actual_route_t = (double)v->start_time_s + (double)frac * (double)(v->end_time_s - v->start_time_s);
            double expected_route_t = tod_s - v->trip_dep_tod_s;
            if (expected_route_t < -43200.0) expected_route_t += 86400.0;
            if (expected_route_t > 43200.0) expected_route_t -= 86400.0;
            double delay_s = expected_route_t - actual_route_t;
            float pace = ds_clampf(1.0f + (float)delay_s * 0.008f, 0.88f, 1.12f);
            cruise_mps *= pace;
        }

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
        float max_a = (dv >= 0.0f) ? 1.80f : 4.0f;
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

        /* Advance along real PTST route or fallback road with critically damped pose tracking */
        if (v->speed_mps > 0.01f) {
            float seg_len = 1.0f;
            ds_vec3_t cur_p = v->pos;
            float cur_yaw = v->yaw_rad;
            float cur_pitch = v->pitch_rad;
            float cur_roll = v->roll_rad;
            bool ok = v->using_pt_route
                ? eval_pt_route_pose(world, tref, v->pt_route_idx, v->seg_idx, v->seg_t, v->dir_sign, &cur_p, &cur_yaw, &cur_pitch, &cur_roll, &seg_len)
                : eval_fallback_road_pose(tref, v->road_idx, v->seg_idx, v->seg_t, v->dir_sign, &cur_p, &cur_yaw, &cur_pitch, &cur_roll, &seg_len);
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
                ds_vec3_t target_p = v->pos;
                float target_yaw = v->yaw_rad;
                float target_pitch = v->pitch_rad;
                float target_roll = v->roll_rad;
                bool eval_ok = v->using_pt_route
                    ? eval_pt_route_pose(world, ntref, v->pt_route_idx, v->seg_idx, v->seg_t, v->dir_sign, &target_p, &target_yaw, &target_pitch, &target_roll, nullptr)
                    : eval_fallback_road_pose(ntref, v->road_idx, v->seg_idx, v->seg_t, v->dir_sign, &target_p, &target_yaw, &target_pitch, &target_roll, nullptr);
                if (eval_ok) {
                    float h_dist = hypotf(target_p.x - v->pos.x, target_p.z - v->pos.z);
                    if (h_dist > 12.0f) {
                        /* Teleport/test reposition snap */
                        v->pos = target_p;
                        v->yaw_rad = target_yaw;
                        v->pitch_rad = target_pitch;
                        v->roll_rad = target_roll;
                    } else {
                        float xz_a = 1.0f - expf(-dt * 11.5f);
                        float y_a = 1.0f - expf(-dt * 8.0f);
                        float yaw_a = 1.0f - expf(-dt * 6.5f);
                        float att_a = 1.0f - expf(-dt * 4.5f);

                        v->pos.x += (target_p.x - v->pos.x) * xz_a;
                        v->pos.z += (target_p.z - v->pos.z) * xz_a;
                        float dy = target_p.y - v->pos.y;
                        if (fabsf(dy) > 2.2f) {
                            v->pos.y = target_p.y;
                        } else {
                            v->pos.y += ds_clampf(dy * y_a, -0.055f, 0.055f);
                        }
                        v->yaw_rad += wrap_angle_diff(target_yaw, v->yaw_rad) * yaw_a;
                        v->pitch_rad += (target_pitch - v->pitch_rad) * att_a;
                        v->roll_rad += (target_roll - v->roll_rad) * att_a;
                    }
                }
            }
        }
    }

    tr->active_count = active_n;
}

typedef struct {
    char line_ref[12];
    char destination[40];
    ds_pt_kind_t kind;
    uint16_t eta_min;
    bool live_tracked;
} dfi_cand_t;

static void insert_dfi_cand(dfi_cand_t *arr, size_t *count, size_t cap, const dfi_cand_t *c) {
    /* Deduplicate same (line_ref, destination, eta_min) */
    for (size_t i = 0; i < *count; ++i) {
        if (arr[i].kind == c->kind && arr[i].eta_min == c->eta_min &&
            strcmp(arr[i].line_ref, c->line_ref) == 0 &&
            strcmp(arr[i].destination, c->destination) == 0) {
            if (c->live_tracked) arr[i].live_tracked = true;
            return;
        }
    }
    if (*count < cap) {
        arr[(*count)++] = *c;
    }
}

void ds_transit_query_stop_dfi(
    const ds_transit_t *tr,
    const ds_world_view_t *world,
    const ds_tile_data_t *tile,
    uint32_t stop_idx,
    ds_dfi_board_t *out
) {
    if (out == nullptr) return;
    memset(out, 0, sizeof(*out));
    if (tile == nullptr || stop_idx >= tile->pt_stop_count) return;

    const ds_dsmt_pt_stop_t *stop = &tile->pt_stops[stop_idx];
    const char *sname = ds_tile_str(tile, stop->name_off);
    copy_str_trunc(out->stop_name, sizeof(out->stop_name), (sname && sname[0] != '\0') ? sname : "Haltestelle");

    double tod_s = active_tod_s(tr, 0.0);
    uint32_t tod_i = (uint32_t)tod_s % 86400U;
    out->clock_hour = (uint8_t)(tod_i / 3600U);
    out->clock_min = (uint8_t)((tod_i % 3600U) / 60U);

    /* Resolve stop world position for live approaching-vehicle synchronization */
    const ds_world_tile_ref_t *st_tref = find_tile_ref(world, tile->header.tile_x, tile->header.tile_y);
    float stop_wx = st_tref ? (stop->x * st_tref->scale.x + st_tref->offset.x) : stop->x;
    float stop_wz = st_tref ? (stop->z * st_tref->scale.z + st_tref->offset.z) : stop->z;

    dfi_cand_t cands[24];
    size_t cand_count = 0U;

    /* 1. Primary source: baked PTSH per-stop departure schedules */
    uint32_t matched_deps = 0U;
    if (tile->pt_stop_deps != nullptr && tile->pt_stop_dep_count > 0U) {
        for (uint32_t di = 0; di < tile->pt_stop_dep_count; ++di) {
            const ds_dsmt_pt_stop_dep_t *dep = &tile->pt_stop_deps[di];
            if (dep->stop_idx != stop_idx) continue;
            matched_deps++;

            const char *ref_s = ds_tile_str(tile, dep->ref_off);
            const char *dst_s = ds_tile_str(tile, dep->dest_off);
            if (ref_s[0] == '\0') ref_s = (dep->kind == DS_PT_TRAM) ? "5" : "51";
            if (dst_s[0] == '\0') dst_s = (dep->kind == DS_PT_TRAM) ? "Baunatal" : "Großenritte";

            uint16_t hw = effective_headway_s(dep->headway_s, dep->night_headway_s, tod_s);
            double mod_tod = fmod(tod_s, (double)hw);
            double arr_mod = fmod((double)dep->arrival_phase_s, (double)hw);
            double rem_s = arr_mod - mod_tod;
            if (rem_s < -25.0) rem_s += (double)hw;
            if (rem_s < 0.0) rem_s = 0.0;

            uint16_t eta_min = (rem_s < 35.0) ? 0U : (uint16_t)((rem_s + 29.0) / 60.0);
            bool live = false;

            /* Live sync: if an actual bus/tram serving this route is approaching this stop, show exact live ETA! */
            if (tr != nullptr) {
                for (int vi = 0; vi < DS_MAX_TRANSIT; ++vi) {
                    const ds_transit_veh_t *v = &tr->vehs[vi];
                    if (!v->active) continue;
                    ds_pt_kind_t vk = (v->kind == DS_TRANSIT_TRAM) ? DS_PT_TRAM : DS_PT_BUS;
                    if (vk != dep->kind) continue;
                    bool same_line = (dep->route_uid != 0U && v->route_uid == dep->route_uid) ||
                                     (strcmp(v->line_ref, ref_s) == 0 && strcmp(v->destination, dst_s) == 0);
                    if (!same_line) continue;

                    float fx = -sinf(v->yaw_rad);
                    float fz = -cosf(v->yaw_rad);
                    float dx = stop_wx - v->pos.x;
                    float dz = stop_wz - v->pos.z;
                    float dist = hypotf(dx, dz);
                    float along = dx * fx + dz * fz;
                    if (v->at_stop && dist < 14.0f) {
                        eta_min = 0U;
                        live = true;
                        break;
                    }
                    if (along > -4.0f && dist < 440.0f) {
                        float avg_v = (v->kind == DS_TRANSIT_TRAM) ? 9.5f : 8.0f;
                        float live_s = (dist / avg_v) + (v->at_stop ? v->stop_timer_s : 0.0f);
                        uint16_t live_min = (live_s < 35.0f) ? 0U : (uint16_t)((live_s + 29.0f) / 60.0f);
                        if (!live || live_min < eta_min) {
                            eta_min = live_min;
                            live = true;
                        }
                    }
                }
            }

            dfi_cand_t c = {.kind = dep->kind, .eta_min = eta_min, .live_tracked = live};
            copy_str_trunc(c.line_ref, sizeof(c.line_ref), ref_s);
            copy_str_trunc(c.destination, sizeof(c.destination), dst_s);
            insert_dfi_cand(cands, &cand_count, DS_ARRAY_LEN(cands), &c);

            /* Also add the following scheduled trip so single-line stops display 2-3 consecutive departures */
            double next_s = rem_s + (double)hw;
            if (next_s < 3540.0) {
                dfi_cand_t c2 = {
                    .kind = dep->kind,
                    .eta_min = (uint16_t)((next_s + 29.0) / 60.0),
                    .live_tracked = false,
                };
                copy_str_trunc(c2.line_ref, sizeof(c2.line_ref), ref_s);
                copy_str_trunc(c2.destination, sizeof(c2.destination), dst_s);
                insert_dfi_cand(cands, &cand_count, DS_ARRAY_LEN(cands), &c2);
            }
        }
    }

    /* 2. Graceful fallback for legacy PTST-only tiles without PTSH chunk */
    if (matched_deps == 0U && tile->pt_routes != nullptr && tile->pt_route_count > 0U) {
        for (uint32_t ri = 0; ri < tile->pt_route_count; ++ri) {
            const ds_dsmt_pt_route_t *rt = &tile->pt_routes[ri];
            if (rt->kind != stop->kind || rt->pt_count < 2U) continue;
            float best_d = 1e9f;
            for (uint32_t pi = 0; pi < rt->pt_count; ++pi) {
                ds_dsmt_pt3_t pt = tile->pt_pts[rt->first_pt + pi];
                float d = hypotf(pt.x - stop->x, pt.z - stop->z);
                if (d < best_d) best_d = d;
            }
            if (best_d > 42.0f) continue;

            const char *ref_s = ds_tile_str(tile, rt->ref_off);
            const char *dst_s = ds_tile_str(tile, rt->dest_off);
            if (ref_s[0] == '\0') ref_s = (rt->kind == DS_PT_TRAM) ? "5" : "61";
            if (dst_s[0] == '\0') dst_s = (rt->kind == DS_PT_TRAM) ? "Baunatal" : "Großenritte";

            uint16_t hw = effective_headway_s(rt->headway_s, 0U, tod_s);
            uint32_t uid = route_uid_for_tile_route(tile, ri, 1);
            double phase = (double)(uid % hw);
            double rem_s = fmod(phase - fmod(tod_s, (double)hw) + (double)hw, (double)hw);
            uint16_t eta_min = (rem_s < 35.0) ? 0U : (uint16_t)((rem_s + 29.0) / 60.0);
            bool live = false;

            if (tr != nullptr) {
                for (int vi = 0; vi < DS_MAX_TRANSIT; ++vi) {
                    const ds_transit_veh_t *v = &tr->vehs[vi];
                    if (!v->active) continue;
                    if (strcmp(v->line_ref, ref_s) != 0) continue;
                    float dist = hypotf(stop_wx - v->pos.x, stop_wz - v->pos.z);
                    if (v->at_stop && dist < 14.0f) {
                        eta_min = 0U;
                        live = true;
                        break;
                    }
                    float fx = -sinf(v->yaw_rad), fz = -cosf(v->yaw_rad);
                    float along = (stop_wx - v->pos.x) * fx + (stop_wz - v->pos.z) * fz;
                    if (along > -4.0f && dist < 440.0f) {
                        float avg_v = (v->kind == DS_TRANSIT_TRAM) ? 9.5f : 8.0f;
                        float live_s = dist / avg_v;
                        eta_min = (live_s < 35.0f) ? 0U : (uint16_t)((live_s + 29.0f) / 60.0f);
                        live = true;
                    }
                }
            }

            dfi_cand_t c = {.kind = rt->kind, .eta_min = eta_min, .live_tracked = live};
            copy_str_trunc(c.line_ref, sizeof(c.line_ref), ref_s);
            copy_str_trunc(c.destination, sizeof(c.destination), dst_s);
            insert_dfi_cand(cands, &cand_count, DS_ARRAY_LEN(cands), &c);
        }
    }

    /* Sort ascending by eta_min (tie-break: live tracked first, then line_ref) */
    for (size_t i = 0; i < cand_count; ++i) {
        for (size_t j = i + 1U; j < cand_count; ++j) {
            bool swap = false;
            if (cands[j].eta_min < cands[i].eta_min) swap = true;
            else if (cands[j].eta_min == cands[i].eta_min) {
                if (cands[j].live_tracked && !cands[i].live_tracked) swap = true;
                else if (cands[j].live_tracked == cands[i].live_tracked &&
                         strcmp(cands[j].line_ref, cands[i].line_ref) < 0) swap = true;
            }
            if (swap) {
                dfi_cand_t tmp = cands[i];
                cands[i] = cands[j];
                cands[j] = tmp;
            }
        }
    }

    uint8_t n = (uint8_t)(cand_count > DS_DFI_MAX_ROWS ? DS_DFI_MAX_ROWS : cand_count);
    out->row_count = n;
    for (uint8_t i = 0; i < n; ++i) {
        copy_str_trunc(out->rows[i].line_ref, sizeof(out->rows[i].line_ref), cands[i].line_ref);
        copy_str_trunc(out->rows[i].destination, sizeof(out->rows[i].destination), cands[i].destination);
        out->rows[i].kind = cands[i].kind;
        out->rows[i].eta_min = cands[i].eta_min;
        out->rows[i].live_tracked = cands[i].live_tracked;
    }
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
