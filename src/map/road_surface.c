/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Unified road/bridge surface elevation & 4-wheel contact query (pure C23) */

#include "map/road_surface.h"

#include <math.h>

float ds_road_layer_y(ds_road_class_t rc) {
    switch (rc) {
        case DS_ROAD_MOTORWAY: return 0.220f;
        case DS_ROAD_TRUNK: return 0.210f;
        case DS_ROAD_PRIMARY: return 0.200f;
        case DS_ROAD_SECONDARY: return 0.190f;
        case DS_ROAD_TERTIARY: return 0.180f;
        case DS_ROAD_RESIDENTIAL: return 0.170f;
        case DS_ROAD_UNCLASSIFIED: return 0.165f;
        case DS_ROAD_LIVING_STREET: return 0.160f;
        case DS_ROAD_SERVICE: return 0.150f;
        default: return 0.140f;
    }
}

float ds_road_layer_y_tile(const ds_tile_data_t *tile, ds_road_class_t rc) {
    if (tile != nullptr && (tile->header.flags & DSMT_FLAG_HVBG_TERRAIN) != 0U) {
        /* Stored road vertex Y is already strictly DEMH_tri + 0.080m; add only tiny class
         * priority separation (0.000..0.025m) so intersections never Z-fight and asphalt
         * stays tightly inside [+0.080m .. +0.105m] above bare-earth DGM1 terrain.
         */
        switch (rc) {
            case DS_ROAD_MOTORWAY: return 0.025f;
            case DS_ROAD_TRUNK: return 0.022f;
            case DS_ROAD_PRIMARY: return 0.020f;
            case DS_ROAD_SECONDARY: return 0.017f;
            case DS_ROAD_TERTIARY: return 0.014f;
            case DS_ROAD_RESIDENTIAL: return 0.011f;
            case DS_ROAD_UNCLASSIFIED: return 0.009f;
            case DS_ROAD_LIVING_STREET: return 0.007f;
            case DS_ROAD_SERVICE: return 0.004f;
            default: return 0.000f;
        }
    }
    return ds_road_layer_y(rc);
}

float ds_tram_rail_offset_y(const ds_tile_data_t *tile) {
    if (tile != nullptr && (tile->header.flags & DSMT_FLAG_HVBG_TERRAIN) != 0U) {
        return 0.095f;
    }
    return 0.238f;
}

float ds_road_surface_eval(
    const ds_tile_data_t *tile,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pa,
    ds_dsmt_pt3_t pb,
    float t,
    float lx,
    float lz
) {
    if (tile == nullptr || road == nullptr) return 0.0f;
    t = ds_clampf(t, 0.0f, 1.0f);
    float layer = ds_road_layer_y_tile(tile, road->road_class);
    float pt_y = ds_lerpf(pa.y, pb.y, t);

    /* Conformed v0.6.1+ and HVBG v0.6.2+ tiles have globally consistent road heights
     * matching DEMH: return exact planar segment elevation + tile layer so WebGL2 road
     * triangles and 4-wheel tire physics agree to 0.000mm everywhere!
     */
    if ((tile->header.flags & (DSMT_FLAG_CONFORMED_DEM | DSMT_FLAG_HVBG_TERRAIN)) != 0U) {
        return pt_y + layer;
    }

    float dem_pt = ds_tile_sample_elev(tile, lx, lz, nullptr, nullptr);

    float cx = pa.x + (pb.x - pa.x) * t;
    float cz = pa.z + (pb.z - pa.z) * t;
    float dem_c = ds_tile_sample_elev(tile, cx, cz, nullptr, nullptr);

    bool is_bridge = (road->flags & DS_ROAD_FLAG_BRIDGE) != 0U;
    bool is_ramp = (road->flags & DS_ROAD_FLAG_RAMP) != 0U;

    if (is_bridge) {
        /* Bridges are structurally level across their lateral cross-section and stay strictly above DEM. */
        float deck_y = fmaxf(pt_y, dem_c + 0.35f);
        return deck_y + layer;
    }

    if (is_ramp || pt_y > dem_c + 1.25f) {
        /* Bridge approach ramps smoothly level out from natural DEM cross-slope to horizontal bridge deck. */
        float clear = fmaxf(0.0f, pt_y - dem_c);
        float level_blend = ds_clampf(clear / 1.40f, 0.0f, 1.0f);
        float base_y = ds_lerpf(dem_pt, dem_c, level_blend) + clear;
        if (base_y < dem_pt) base_y = dem_pt;
        return base_y + layer;
    }

    return dem_pt + layer;
}

bool ds_road_seg_is_elevated(
    const ds_tile_data_t *tile,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pa,
    ds_dsmt_pt3_t pb,
    float *out_mid_clearance
) {
    if (out_mid_clearance) *out_mid_clearance = 0.0f;
    if (tile == nullptr || road == nullptr) return false;

    float mx = 0.5f * (pa.x + pb.x);
    float mz = 0.5f * (pa.z + pb.z);
    float my = 0.5f * (pa.y + pb.y);
    float dem_m = ds_tile_sample_elev(tile, mx, mz, nullptr, nullptr);
    float clear = my - dem_m;
    if (clear < 0.0f) clear = 0.0f;

    bool is_bridge = (road->flags & DS_ROAD_FLAG_BRIDGE) != 0U;
    if (is_bridge && clear < 0.35f) clear = 0.35f;
    if (out_mid_clearance) *out_mid_clearance = clear;

    return is_bridge || ((road->flags & DS_ROAD_FLAG_RAMP) != 0U && clear > 0.22f) || clear > 1.25f;
}

static bool is_better_surface(
    const ds_surface_hit_t *cand,
    const ds_surface_hit_t *cur,
    bool has_ref_y
) {
    if (!cur->found) return true;

    /* Strictly prefer being inside a carriageway over being only on an off-edge shoulder margin,
     * unless the shoulder belongs to a completely different vertical level much closer to ref_y.
     */
    if (has_ref_y) {
        float y_diff = fabsf(cand->y - cur->y);
        if (y_diff >= 0.85f) {
            /* Distinct multi-level surfaces (e.g. overpass vs underpass): pick closest to vehicle elevation. */
            if (cand->vert_err + 0.15f < cur->vert_err) return true;
            if (cur->vert_err + 0.15f < cand->vert_err) return false;
        }
        if (cand->on_road && !cur->on_road) return true;
        if (!cand->on_road && cur->on_road) return false;
        /* Same-level intersection (arterial crossing side street): match rendered top layer. */
        if (y_diff < 0.40f) {
            if (cand->y > cur->y + 0.002f) return true;
            if (cur->y > cand->y + 0.002f) return false;
            return cand->road_edge_dist < cur->road_edge_dist;
        }
        return cand->vert_err < cur->vert_err;
    }

    /* Without ref_y (spawn / teleport): prefer carriageway over shoulder, then higher surface (top of bridge). */
    if (cand->on_road && !cur->on_road) return true;
    if (!cand->on_road && cur->on_road) return false;
    if (cand->y > cur->y + 0.002f) return true;
    if (cur->y > cand->y + 0.002f) return false;
    return cand->road_edge_dist < cur->road_edge_dist;
}

void ds_surface_query_tile_local(
    const ds_tile_data_t *tile,
    float lx,
    float lz,
    float ref_y,
    bool has_ref_y,
    ds_surface_hit_t *best
) {
    if (tile == nullptr || best == nullptr || tile->roads == nullptr || tile->road_pts == nullptr) return;

    const float shoulder_w = 1.25f;
    float dem_pt = ds_tile_sample_elev(tile, lx, lz, nullptr, nullptr);

    for (uint32_t ri = 0; ri < tile->road_count; ++ri) {
        const ds_dsmt_road_t *r = &tile->roads[ri];
        if (r->pt_count < 2U) continue;
        float hw = fmaxf(r->width_m * 0.5f, 1.5f);
        float max_reach = hw + shoulder_w;
        float max_reach_sq = max_reach * max_reach;

        for (uint32_t pi = 0; pi + 1U < r->pt_count; ++pi) {
            ds_dsmt_pt3_t pa = tile->road_pts[r->first_pt + pi];
            ds_dsmt_pt3_t pb = tile->road_pts[r->first_pt + pi + 1U];

            /* Fast per-segment AABB reject. */
            float min_x = fminf(pa.x, pb.x) - max_reach;
            float max_x = fmaxf(pa.x, pb.x) + max_reach;
            if (lx < min_x || lx > max_x) continue;
            float min_z = fminf(pa.z, pb.z) - max_reach;
            float max_z = fmaxf(pa.z, pb.z) + max_reach;
            if (lz < min_z || lz > max_z) continue;

            float dx = pb.x - pa.x;
            float dz = pb.z - pa.z;
            float len_sq = dx * dx + dz * dz;
            if (len_sq < 1e-4f) continue;

            float t = ds_clampf(((lx - pa.x) * dx + (lz - pa.z) * dz) / len_sq, 0.0f, 1.0f);
            float cx = pa.x + dx * t;
            float cz = pa.z + dz * t;
            float ox = lx - cx;
            float oz = lz - cz;
            float d_sq = ox * ox + oz * oz;
            if (d_sq > max_reach_sq) continue;

            float d = sqrtf(d_sq);
            float road_y = ds_road_surface_eval(tile, r, pa, pb, t, lx, lz);
            float hvbg_base = ((tile->header.flags & DSMT_FLAG_HVBG_TERRAIN) != 0U) ? 0.08f : 0.0f;
            float clear = road_y - (dem_pt + hvbg_base + ds_road_layer_y_tile(tile, r->road_class));
            bool is_bridge_seg = (r->flags & DS_ROAD_FLAG_BRIDGE) != 0U || clear > 0.55f;

            /* Elevated bridges have railings at their edge: never pull ground vehicles onto a bridge from outside. */
            if (is_bridge_seg && d > hw + 0.35f) continue;

            float surf_y = road_y;
            bool on_road = (d <= hw + 0.30f);
            if (!is_bridge_seg && d > hw) {
                float s = ds_clampf((d - hw) / shoulder_w, 0.0f, 1.0f);
                float smooth = s * s * (3.0f - 2.0f * s);
                surf_y = ds_lerpf(road_y, dem_pt, smooth);
            }

            /* Multi-level headroom check: driving under an overpass ignores decks more than 2.2m above the car. */
            if (has_ref_y && (surf_y - ref_y) > 2.20f) continue;

            ds_surface_hit_t cand = {
                .found = true,
                .on_road = on_road,
                .on_bridge = is_bridge_seg && on_road,
                .y = surf_y,
                .road_edge_dist = d - hw,
                .vert_err = has_ref_y ? fabsf(surf_y - ref_y) : 0.0f,
                .flags = r->flags,
                .road_class = r->road_class,
            };
            if (is_better_surface(&cand, best, has_ref_y)) {
                *best = cand;
            }
        }
    }
}

ds_chassis_sample_t ds_chassis_from_wheels(
    float y_fl,
    float y_fr,
    float y_rl,
    float y_rr,
    float y_center,
    float wheelbase_m,
    float track_m,
    bool center_on_road,
    bool center_on_bridge
) {
    /* Guard against a single wheel stepping off an elevated bridge deck onto canyon/underpass terrain below. */
    float max_dev = center_on_bridge ? 0.90f : 1.35f;
    if (fabsf(y_fl - y_center) > max_dev) y_fl = y_center;
    if (fabsf(y_fr - y_center) > max_dev) y_fr = y_center;
    if (fabsf(y_rl - y_center) > max_dev) y_rl = y_center;
    if (fabsf(y_rr - y_center) > max_dev) y_rr = y_center;

    float y_front = 0.5f * (y_fl + y_fr);
    float y_rear = 0.5f * (y_rl + y_rr);
    float y_left = 0.5f * (y_fl + y_rl);
    float y_right = 0.5f * (y_fr + y_rr);
    float y_avg = 0.25f * (y_fl + y_fr + y_rl + y_rr);

    float wb = fmaxf(wheelbase_m, 1.0f);
    float tr = fmaxf(track_m, 0.8f);
    float slope_fwd = ds_clampf((y_front - y_rear) / wb, -0.32f, 0.32f);
    float slope_right = ds_clampf((y_right - y_left) / tr, -0.25f, 0.25f);

    /* Ensure the tilted chassis plane (ground_y, slope_fwd, slope_right) keeps ALL 4 wheel
     * contact bottoms >= their sampled road surface heights across hill crests & concave dips.
     */
    float half_wb = 0.5f * wb;
    float half_tr = 0.5f * tr;
    float req_fl = y_fl - (slope_fwd * half_wb - slope_right * half_tr);
    float req_fr = y_fr - (slope_fwd * half_wb + slope_right * half_tr);
    float req_rl = y_rl - (-slope_fwd * half_wb - slope_right * half_tr);
    float req_rr = y_rr - (-slope_fwd * half_wb + slope_right * half_tr);
    float req_max = fmaxf(fmaxf(req_fl, req_fr), fmaxf(req_rl, req_rr));

    float base_y = fmaxf(y_avg, y_center);
    if (req_max > base_y) {
        base_y = fminf(req_max, base_y + 0.08f);
    }

    return (ds_chassis_sample_t){
        .ground_y = base_y,
        .slope_fwd = slope_fwd,
        .slope_right = slope_right,
        .on_road = center_on_road,
        .on_bridge = center_on_bridge,
    };
}
