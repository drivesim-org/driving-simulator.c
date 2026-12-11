/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Pure C23 Autonomous StVO Driver (Demo Drive & Auto-Tour, v0.8.0) */

#include "drive/autopilot.h"

#include "core/math3d.h"
#include "map/dsmt_format.h"
#include "map/traffic_lights.h"

#include <math.h>
#include <stddef.h>

typedef struct {
    double lat;
    double lon;
    const char *label;
} ds_demo_waypoint_t;

/* Real verified road destinations across Baunatal & Kassel for endless Demo Drive showcase. */
static const ds_demo_waypoint_t DS_DEMO_LOOP[] = {
    { 51.258751, 9.406349, "AquaPark Baunatal" },
    { 51.260815, 9.399217, "Großenritte · Wilhelmshöher Str." },
    { 51.258021, 9.391986, "Zone 30 · Kieler Straße" },
    { 51.259390, 9.411746, "Am Goldacker (Baunatal)" },
    { 51.255815, 9.413452, "Marktplatz · Friedrich-Ebert-Allee" },
    { 51.244234, 9.439164, "Volkswagen Werk Baunatal" },
    { 51.279208, 9.405293, "A49 · Baunatal Nord" },
};

void ds_autopilot_init(ds_autopilot_t *ap) {
    if (ap == nullptr) return;
    *ap = (ds_autopilot_t){};
}

void ds_autopilot_start(ds_autopilot_t *ap, bool continuous_demo) {
    if (ap == nullptr) return;
    ap->active = true;
    ap->continuous_demo = continuous_demo;
    ap->reason = DS_AP_CRUISING;
    ap->target_speed_kmh = 0.0f;
    ap->smoothed_steer = 0.0f;
    ap->stuck_timer = 0.0f;
    ap->manual_override_grace_s = 0.65f; /* Ignore residual keypress during first 0.65s */
    ap->auto_blinker_left = false;
    ap->auto_blinker_right = false;
    ap->request_next_demo_leg = false;
}

void ds_autopilot_stop(ds_autopilot_t *ap) {
    if (ap == nullptr) return;
    ap->active = false;
    ap->continuous_demo = false;
    ap->reason = DS_AP_OFF;
    ap->target_speed_kmh = 0.0f;
    ap->smoothed_steer = 0.0f;
    ap->auto_blinker_left = false;
    ap->auto_blinker_right = false;
    ap->request_next_demo_leg = false;
}

bool ds_autopilot_detect_takeover(const ds_autopilot_t *ap, const ds_vehicle_input_t *manual_in) {
    if (ap == nullptr || manual_in == nullptr || !ap->active) return false;
    if (ap->manual_override_grace_s > 0.0f) return false;
    if (manual_in->throttle > 0.25f) return true;
    if (manual_in->brake > 0.25f) return true;
    if (fabsf(manual_in->steer) > 0.30f) return true;
    return false;
}

ds_latlon_t ds_autopilot_next_demo_target(ds_autopilot_t *ap, const char **out_label) {
    size_t count = DS_ARRAY_LEN(DS_DEMO_LOOP);
    size_t idx = (ap != nullptr) ? ((size_t)ap->demo_waypoint_idx % count) : 0U;
    if (ap != nullptr) {
        ap->demo_waypoint_idx = (uint8_t)((idx + 1U) % count);
        ap->request_next_demo_leg = false;
    }
    if (out_label != nullptr) *out_label = DS_DEMO_LOOP[idx].label;
    return (ds_latlon_t){ DS_DEMO_LOOP[idx].lat, DS_DEMO_LOOP[idx].lon };
}

const char *ds_autopilot_reason_code(ds_autopilot_reason_t r) {
    switch (r) {
        case DS_AP_OFF:           return "off";
        case DS_AP_CRUISING:      return "cruising";
        case DS_AP_CURVE_SLOW:    return "curve";
        case DS_AP_RED_LIGHT:     return "red_light";
        case DS_AP_TRAFFIC_AHEAD: return "traffic";
        case DS_AP_PEDESTRIAN:    return "pedestrian";
        case DS_AP_TRANSIT_YIELD: return "transit";
        case DS_AP_TURNING_LEFT:  return "turn_left";
        case DS_AP_TURNING_RIGHT: return "turn_right";
        case DS_AP_ARRIVED:       return "arrived";
    }
    return "off";
}

/* Project route point i into vehicle world ENU and apply German Rechtsfahrgebot right-lane offset. */
static ds_vec3_t route_lane_point(
    const ds_route_t *route,
    const ds_geo_origin_t *origin,
    size_t idx,
    float right_offset_m
) {
    ds_vec3_t p = ds_geo_to_local(origin, route->pts[idx], 0.0f);
    if (route->pt_count < 2U) return p;

    size_t i0 = (idx + 1U < route->pt_count) ? idx : (idx - 1U);
    size_t i1 = i0 + 1U;
    ds_vec3_t a = ds_geo_to_local(origin, route->pts[i0], 0.0f);
    ds_vec3_t b = ds_geo_to_local(origin, route->pts[i1], 0.0f);
    float dx = b.x - a.x;
    float dz = b.z - a.z;
    float len = sqrtf(dx * dx + dz * dz);
    if (len > 0.1f) {
        /* Forward = (dx, dz)/len; Right in OpenGL ENU (+X East, -Z North) is (-tz, tx). */
        float rx = -dz / len;
        float rz = dx / len;
        p.x += rx * right_offset_m;
        p.z += rz * right_offset_m;
    }
    return p;
}

void ds_autopilot_compute(
    ds_autopilot_t *ap,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *vdef,
    const ds_route_t *route,
    const ds_geo_origin_t *world_origin,
    const ds_world_view_t *world,
    const ds_country_profile_t *country,
    const ds_ai_traffic_t *traffic,
    const ds_pedestrians_t *peds,
    const ds_transit_t *transit,
    uint16_t speed_limit_kmh,
    double sim_time_s,
    float dt,
    ds_vehicle_input_t *out_in
) {
    if (out_in == nullptr) return;
    *out_in = (ds_vehicle_input_t){};
    if (ap == nullptr || veh == nullptr || vdef == nullptr || !ap->active) return;

    if (ap->manual_override_grace_s > 0.0f) {
        ap->manual_override_grace_s = fmaxf(0.0f, ap->manual_override_grace_s - dt);
    }

    ap->auto_blinker_left = false;
    ap->auto_blinker_right = false;

    if (route == nullptr || !route->active || route->pt_count < 2U || world_origin == nullptr) {
        ap->reason = DS_AP_ARRIVED;
        ap->target_speed_kmh = 0.0f;
        out_in->brake = (fabsf(veh->speed_mps) > 0.2f) ? 0.55f : 0.25f;
        if (ap->continuous_demo) ap->request_next_demo_leg = true;
        return;
    }

    float abs_v = fabsf(veh->speed_mps);
    float fwd_x = -sinf(veh->yaw_rad);
    float fwd_z = -cosf(veh->yaw_rad);
    float left_x = -cosf(veh->yaw_rad);
    float left_z = sinf(veh->yaw_rad);

    /* Right-hand lane offset scaled gently for larger trucks/buses */
    float lane_offset_m = (vdef->width_m > 2.2f) ? 1.35f : 1.55f;

    /* 1. Find closest point near route->progress_idx and advance along polyline to lookahead distance. */
    size_t base_i = route->progress_idx;
    if (base_i >= route->pt_count) base_i = route->pt_count - 1U;
    size_t search_lo = (base_i > 6U) ? (base_i - 6U) : 0U;
    size_t search_hi = (base_i + 18U < route->pt_count) ? (base_i + 18U) : (route->pt_count - 1U);
    float best_d2 = 1e18f;
    size_t nearest_i = base_i;
    for (size_t i = search_lo; i <= search_hi; ++i) {
        ds_vec3_t rp = route_lane_point(route, world_origin, i, lane_offset_m);
        float dx = rp.x - veh->pos.x;
        float dz = rp.z - veh->pos.z;
        float d2 = dx * dx + dz * dz;
        if (d2 < best_d2) {
            best_d2 = d2;
            nearest_i = i;
        }
    }

    /* Arrival check */
    ds_vec3_t final_pt = route_lane_point(route, world_origin, route->pt_count - 1U, lane_offset_m);
    float dist_to_end = hypotf(final_pt.x - veh->pos.x, final_pt.z - veh->pos.z);
    if (dist_to_end < 16.0f && nearest_i + 2U >= route->pt_count) {
        ap->reason = DS_AP_ARRIVED;
        ap->target_speed_kmh = 0.0f;
        out_in->brake = (abs_v > 0.25f) ? 0.65f : 0.30f;
        if (ap->continuous_demo) ap->request_next_demo_leg = true;
        return;
    }

    float lookahead_m = ds_clampf(6.5f + abs_v * 0.60f, 6.5f, 22.0f);
    ds_vec3_t target = final_pt;
    float accum_m = 0.0f;
    ds_vec3_t prev_p = route_lane_point(route, world_origin, nearest_i, lane_offset_m);
    for (size_t i = nearest_i + 1U; i < route->pt_count; ++i) {
        ds_vec3_t cur_p = route_lane_point(route, world_origin, i, lane_offset_m);
        float seg_len = hypotf(cur_p.x - prev_p.x, cur_p.z - prev_p.z);
        if (accum_m + seg_len >= lookahead_m && seg_len > 0.05f) {
            float t = (lookahead_m - accum_m) / seg_len;
            target.x = ds_lerpf(prev_p.x, cur_p.x, t);
            target.z = ds_lerpf(prev_p.z, cur_p.z, t);
            break;
        }
        accum_m += seg_len;
        prev_p = cur_p;
        target = cur_p;
    }

    /* 2. Pure-pursuit lateral steering controller */
    float dx_t = target.x - veh->pos.x;
    float dz_t = target.z - veh->pos.z;
    float local_fwd = dx_t * fwd_x + dz_t * fwd_z;
    float local_left = dx_t * left_x + dz_t * left_z;
    float dist2 = local_fwd * local_fwd + local_left * local_left;

    float raw_steer = 0.0f;
    if (local_fwd < 0.5f && dist2 > 2.0f) {
        /* Target lies behind/beside vehicle -> smoothly turn toward it */
        raw_steer = (local_left >= 0.0f) ? 0.95f : -0.95f;
    } else if (dist2 > 0.25f) {
        float wb = vdef->wheelbase_m > 0.6f ? vdef->wheelbase_m : 2.65f;
        float max_steer = ds_vehicle_max_steer_at_speed(vdef, abs_v);
        if (max_steer < 0.08f) max_steer = 0.08f;
        float kappa = (2.0f * local_left) / fmaxf(dist2, 6.0f);
        float desired_rad = atanf(kappa * wb * 1.15f);
        raw_steer = ds_clampf(desired_rad / max_steer, -1.0f, 1.0f);
    }

    float steer_alpha = 1.0f - expf(-dt * 9.5f);
    ap->smoothed_steer = ds_lerpf(ap->smoothed_steer, raw_steer, steer_alpha);
    out_in->steer = ds_clampf(ap->smoothed_steer, -1.0f, 1.0f);

    /* 3. Compute safe target speed from road speed limit + upcoming corner curvature */
    float base_lim_kmh = (speed_limit_kmh > 0U) ? (float)speed_limit_kmh : 50.0f;
    if (route->current_limit_kmh > 0U && (float)route->current_limit_kmh < base_lim_kmh) {
        base_lim_kmh = (float)route->current_limit_kmh;
    }
    /* Drive safely ~6% below posted limit so we never trigger StVO speeding violations */
    float target_kmh = fminf(base_lim_kmh * 0.94f, vdef->max_speed_kmh * 0.85f);
    target_kmh = ds_clampf(target_kmh, 15.0f, 110.0f);
    ds_autopilot_reason_t reason = DS_AP_CRUISING;

    /* Curve anticipation: inspect route direction change over next 40 meters */
    float max_bend_rad = 0.0f;
    if (nearest_i + 2U < route->pt_count) {
        ds_vec3_t p0 = route_lane_point(route, world_origin, nearest_i, lane_offset_m);
        ds_vec3_t p1 = route_lane_point(route, world_origin, nearest_i + 1U, lane_offset_m);
        float prev_dx = p1.x - p0.x;
        float prev_dz = p1.z - p0.z;
        float prev_len = hypotf(prev_dx, prev_dz);
        float scan_m = prev_len;
        for (size_t i = nearest_i + 2U; i < route->pt_count && scan_m < 42.0f; ++i) {
            ds_vec3_t pa = route_lane_point(route, world_origin, i - 1U, lane_offset_m);
            ds_vec3_t pb = route_lane_point(route, world_origin, i, lane_offset_m);
            float ndx = pb.x - pa.x;
            float ndz = pb.z - pa.z;
            float nlen = hypotf(ndx, ndz);
            if (prev_len > 0.5f && nlen > 0.5f) {
                float dot = ds_clampf((prev_dx * ndx + prev_dz * ndz) / (prev_len * nlen), -1.0f, 1.0f);
                float ang = acosf(dot);
                if (ang > max_bend_rad) max_bend_rad = ang;
            }
            if (nlen > 0.5f) {
                prev_dx = ndx;
                prev_dz = ndz;
                prev_len = nlen;
            }
            scan_m += nlen;
        }
    }
    if (max_bend_rad > 0.28f) {
        float curve_kmh = (max_bend_rad > 0.78f) ? 17.0f : ((max_bend_rad > 0.48f) ? 24.0f : 34.0f);
        if (curve_kmh < target_kmh) {
            target_kmh = curve_kmh;
            reason = DS_AP_CURVE_SLOW;
        }
    }

    /* Gentle approach to destination */
    if (dist_to_end < 45.0f) {
        float appr_kmh = ds_clampf(dist_to_end * 0.70f, 10.0f, target_kmh);
        if (appr_kmh < target_kmh) target_kmh = appr_kmh;
    }

    /* Automatic StVO turn signals ahead of Route Advisor turns */
    if (route->dist_to_maneuver_m > 2.0f && route->dist_to_maneuver_m < 50.0f) {
        if (route->next_maneuver == DS_MANEUVER_LEFT ||
            route->next_maneuver == DS_MANEUVER_SLIGHT_LEFT ||
            route->next_maneuver == DS_MANEUVER_UTURN) {
            ap->auto_blinker_left = true;
            if (reason == DS_AP_CRUISING) reason = DS_AP_TURNING_LEFT;
        } else if (route->next_maneuver == DS_MANEUVER_RIGHT ||
                   route->next_maneuver == DS_MANEUVER_SLIGHT_RIGHT ||
                   route->next_maneuver == DS_MANEUVER_ROUNDABOUT) {
            ap->auto_blinker_right = true;
            if (reason == DS_AP_CRUISING) reason = DS_AP_TURNING_RIGHT;
        }
    }

    /* 4. StVO Traffic Lights (Red / Yellow stop before stop line) */
    if (world != nullptr && country != nullptr) {
        for (size_t ti = 0U; ti < world->tile_count; ++ti) {
            const ds_world_tile_ref_t *tr = &world->tiles[ti];
            if (tr->tile == nullptr || tr->tile->tlights == nullptr) continue;
            for (uint32_t li = 0U; li < tr->tile->tlight_count; ++li) {
                const ds_dsmt_tlight_t *tl = &tr->tile->tlights[li];
                float lx = tr->offset.x + tl->x * tr->scale.x;
                float lz = tr->offset.z + tl->z * tr->scale.z;
                float ddx = lx - veh->pos.x;
                float ddz = lz - veh->pos.z;
                float lf = ddx * fwd_x + ddz * fwd_z;
                float ll = fabsf(ddx * left_x + ddz * left_z);
                if (lf < 2.5f || lf > 28.0f || ll > 6.5f) continue;

                ds_signal_aspect_t asp = ds_traffic_light_aspect(
                    country, tl->intersection_id, tl->phase_group, sim_time_s
                );
                if (asp == DS_SIGNAL_RED || asp == DS_SIGNAL_RED_YELLOW ||
                    (asp == DS_SIGNAL_YELLOW && lf > 9.0f)) {
                    float stop_gap = lf - 6.5f;
                    float light_kmh = (stop_gap <= 1.0f) ? 0.0f : ds_clampf(stop_gap * 1.8f, 0.0f, 30.0f);
                    if (light_kmh < target_kmh) {
                        target_kmh = light_kmh;
                        reason = DS_AP_RED_LIGHT;
                    }
                }
            }
        }
    }

    /* 5. AI Road Traffic adaptive following (IDM-style safe gap) */
    if (traffic != nullptr) {
        for (size_t i = 0U; i < DS_AI_MAX_VEHICLES; ++i) {
            const ds_ai_vehicle_t *c = &traffic->cars[i];
            if (!c->active) continue;
            float ddx = c->pos.x - veh->pos.x;
            float ddz = c->pos.z - veh->pos.z;
            float lf = ddx * fwd_x + ddz * fwd_z;
            float ll = fabsf(ddx * left_x + ddz * left_z);
            if (lf < 1.5f || lf > 34.0f || ll > 2.6f) continue;

            /* Only follow same-direction vehicles (ignore oncoming in adjacent lane) */
            float cfwd_x = -sinf(c->yaw_rad);
            float cfwd_z = -cosf(c->yaw_rad);
            if ((cfwd_x * fwd_x + cfwd_z * fwd_z) < 0.35f) continue;

            float safe_gap = lf - (vdef->length_m * 0.5f + c->length_m * 0.5f + 5.5f);
            float follow_kmh = (safe_gap <= 0.5f)
                ? 0.0f
                : fminf(c->speed_mps * 3.6f + safe_gap * 1.4f, safe_gap * 2.2f);
            if (follow_kmh < target_kmh) {
                target_kmh = follow_kmh;
                reason = DS_AP_TRAFFIC_AHEAD;
            }
        }
    }

    /* 6. Public Transit (NVV Bus & KVG Tram — StVO § 20 hazard-light bus passing <= 10 km/h) */
    if (transit != nullptr) {
        for (size_t i = 0U; i < DS_MAX_TRANSIT; ++i) {
            const ds_transit_veh_t *tv = &transit->vehs[i];
            if (!tv->active) continue;
            float ddx = tv->pos.x - veh->pos.x;
            float ddz = tv->pos.z - veh->pos.z;
            float lf = ddx * fwd_x + ddz * fwd_z;
            float ll = fabsf(ddx * left_x + ddz * left_z);
            if (tv->hazard_on && lf > -4.0f && lf < 26.0f && ll < 7.0f) {
                /* StVO § 20: walking speed (Schrittgeschwindigkeit) near flashing bus at stop */
                if (9.0f < target_kmh) {
                    target_kmh = 9.0f;
                    reason = DS_AP_TRANSIT_YIELD;
                }
            }
            if (lf > 2.0f && lf < 36.0f && ll < 3.0f) {
                float safe_gap = lf - (vdef->length_m * 0.5f + tv->length_m * 0.5f + 6.5f);
                float follow_kmh = (safe_gap <= 0.5f) ? 0.0f : ds_clampf(safe_gap * 1.9f, 0.0f, tv->speed_mps * 3.6f + 4.0f);
                if (follow_kmh < target_kmh) {
                    target_kmh = follow_kmh;
                    reason = DS_AP_TRANSIT_YIELD;
                }
            }
        }
    }

    /* 7. Pedestrians & Zebra Crossings (StVO § 26) */
    if (peds != nullptr) {
        for (size_t i = 0U; i < DS_PED_MAX_AGENTS; ++i) {
            const ds_ped_agent_t *pa = &peds->agents[i];
            if (!pa->active) continue;
            if (pa->role != DS_PED_CROSSWALK && !pa->crossing_active) continue;
            float ddx = pa->pos.x - veh->pos.x;
            float ddz = pa->pos.z - veh->pos.z;
            float lf = ddx * fwd_x + ddz * fwd_z;
            float ll = fabsf(ddx * left_x + ddz * left_z);
            if (lf > 1.5f && lf < 22.0f && ll < 5.5f) {
                float ped_gap = lf - 6.0f;
                float ped_kmh = (ped_gap <= 0.5f) ? 0.0f : ds_clampf(ped_gap * 1.5f, 0.0f, 18.0f);
                if (ped_kmh < target_kmh) {
                    target_kmh = ped_kmh;
                    reason = DS_AP_PEDESTRIAN;
                }
            }
        }
    }

    /* 8. Longitudinal PI throttle / brake controller */
    ap->reason = reason;
    ap->target_speed_kmh = target_kmh;
    float target_mps = target_kmh / 3.6f;
    float err_mps = target_mps - veh->speed_mps;

    if (target_mps < 0.25f && abs_v < 1.2f) {
        out_in->throttle = 0.0f;
        out_in->brake = 0.45f;
    } else if (err_mps > 0.35f) {
        out_in->throttle = ds_clampf(err_mps * 0.28f + 0.12f, 0.0f, 0.72f);
        out_in->brake = 0.0f;
    } else if (err_mps < -0.60f) {
        out_in->throttle = 0.0f;
        out_in->brake = ds_clampf((-err_mps - 0.35f) * 0.24f, 0.08f, 0.90f);
    } else {
        /* Gentle maintenance throttle for steady cruising */
        out_in->throttle = (target_mps > 1.0f) ? 0.10f : 0.0f;
        out_in->brake = 0.0f;
    }

    /* Track stall/stuck recovery (e.g., if physics collided with curb/edge) */
    if (target_mps > 2.5f && abs_v < 0.35f) {
        ap->stuck_timer += dt;
        if (ap->stuck_timer > 4.0f && ap->continuous_demo) {
            ap->stuck_timer = 0.0f;
            ap->request_next_demo_leg = true;
        }
    } else {
        ap->stuck_timer = 0.0f;
    }
}
