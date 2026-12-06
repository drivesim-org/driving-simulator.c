/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Comfort vehicle dynamics, AT, Tempomat & building collisions */

#include "vehicle/vehicle_physics.h"
#include <math.h>

void ds_vehicle_state_init(ds_vehicle_state_t *st, ds_vec3_t pos, float yaw_rad) {
    if (st == nullptr) return;
    *st = (ds_vehicle_state_t){
        .pos = pos,
        .yaw_rad = yaw_rad,
        .speed_mps = 0.0f,
        .steer_angle_rad = 0.0f,
        .wheel_roll_rad = 0.0f,
        .engine_rpm = 820.0f,
        .gear = DS_GEAR_D,
        .auto_gear_num = 1U,
        .handbrake = false,
        .cruise_active = false,
        .cruise_target_kmh = 50.0f,
    };
    ds_vehicle_lights_init(&st->lights);
}

void ds_vehicle_toggle_handbrake(ds_vehicle_state_t *st) {
    if (st == nullptr) return;
    st->handbrake = !st->handbrake;
    if (st->handbrake) {
        st->cruise_active = false;
    }
}

void ds_vehicle_toggle_cruise(ds_vehicle_state_t *st) {
    if (st == nullptr) return;
    if (st->cruise_active) {
        st->cruise_active = false;
        return;
    }
    if (st->handbrake || st->speed_mps < 2.0f) {
        /* Convenience: if stationary or slow, pre-set 30 km/h Tempomat only once moving forward. */
        if (!st->handbrake && st->speed_mps >= 0.5f) {
            st->cruise_active = true;
            st->cruise_target_kmh = 30.0f;
            st->gear = DS_GEAR_D;
        }
        return;
    }
    float cur_kmh = st->speed_mps * 3.6f;
    /* Snap cleanly to nearest 5 km/h when within 2.5 km/h of 30/50/70, else round to 1 km/h. */
    float target = roundf(cur_kmh);
    if (fabsf(cur_kmh - 30.0f) <= 2.5f) target = 30.0f;
    else if (fabsf(cur_kmh - 50.0f) <= 2.5f) target = 50.0f;
    else if (fabsf(cur_kmh - 70.0f) <= 2.5f) target = 70.0f;
    st->cruise_target_kmh = ds_clampf(target, 20.0f, 130.0f);
    st->cruise_active = true;
    st->gear = DS_GEAR_D;
}

void ds_vehicle_adjust_cruise(ds_vehicle_state_t *st, float delta_kmh) {
    if (st == nullptr) return;
    st->cruise_target_kmh = ds_clampf(st->cruise_target_kmh + delta_kmh, 20.0f, 130.0f);
}

float ds_vehicle_max_steer_at_speed(const ds_vehicle_def_t *def, float abs_speed_mps) {
    float max_low = (def ? def->max_steer_deg : 35.0f) * DS_DEG2RAD_F;
    float kmh = abs_speed_mps * 3.6f;
    /* Speed-sensitive reduction: full 35 deg at parking speeds, smooth 14 deg at 50 km/h, 5.5 deg at 120 km/h. */
    float factor = 1.0f / (1.0f + 0.028f * kmh + 0.00028f * kmh * kmh);
    return max_low * ds_clampf(factor, 0.14f, 1.0f);
}

void ds_vehicle_step(
    ds_vehicle_state_t *st,
    const ds_vehicle_def_t *def,
    const ds_vehicle_input_t *in,
    float dt
) {
    if (st == nullptr || def == nullptr || in == nullptr) return;
    dt = ds_clampf(dt, 0.0f, 0.05f);

    float throttle = ds_clampf(in->throttle, 0.0f, 1.0f);
    float brake = ds_clampf(in->brake, 0.0f, 1.0f);
    float steer_in = ds_clampf(in->steer, -1.0f, 1.0f);

    /* Any manual brake or handbrake cancels Tempomat immediately. */
    if (brake > 0.05f || st->handbrake) {
        st->cruise_active = false;
    }

    float max_speed_mps = def->max_speed_kmh / 3.6f;
    float max_rev_mps = 30.0f / 3.6f;
    float accel = 0.0f;
    bool brake_lamps_on = false;

    if (st->handbrake) {
        brake_lamps_on = (fabsf(st->speed_mps) > 0.1f);
        float stop_decel = def->brake_mps2 * 1.15f;
        if (fabsf(st->speed_mps) <= stop_decel * dt) {
            st->speed_mps = 0.0f;
        } else {
            st->speed_mps -= copysignf(stop_decel * dt, st->speed_mps);
        }
    } else {
        /* Automatic transmission drive/reverse switching at standstill. */
        if (throttle > 0.02f && st->speed_mps >= -0.3f) {
            st->gear = DS_GEAR_D;
        } else if (brake > 0.02f && st->speed_mps <= 0.25f) {
            st->gear = DS_GEAR_R;
        }

        if (st->cruise_active && st->gear == DS_GEAR_D) {
            float target_mps = st->cruise_target_kmh / 3.6f;
            float err = target_mps - st->speed_mps;
            float cruise_th = ds_clampf(err * 0.45f, 0.0f, 0.72f);
            if (cruise_th > throttle) throttle = cruise_th;
            if (err < -0.6f) {
                accel -= ds_clampf((-err - 0.6f) * 0.8f, 0.0f, 2.0f);
            }
        }

        if (st->gear == DS_GEAR_D) {
            if (throttle > 0.0f) {
                float speed_ratio = ds_clampf(st->speed_mps / max_speed_mps, 0.0f, 1.0f);
                float power_curve = 1.0f - 0.65f * speed_ratio * speed_ratio;
                accel += throttle * def->accel_mps2 * power_curve;
            }
            if (brake > 0.0f && st->speed_mps > 0.05f) {
                accel -= brake * def->brake_mps2;
                brake_lamps_on = true;
            }
        } else if (st->gear == DS_GEAR_R) {
            if (brake > 0.0f) {
                /* Hold S/Down to reverse smoothly up to 30 km/h. */
                float rev_ratio = ds_clampf(-st->speed_mps / max_rev_mps, 0.0f, 1.0f);
                accel -= brake * (def->accel_mps2 * 0.65f) * (1.0f - rev_ratio);
            }
            if (throttle > 0.0f && st->speed_mps < -0.05f) {
                accel += throttle * def->brake_mps2;
                brake_lamps_on = true;
            }
        }

        /* Aerodynamic drag + rolling resistance / engine braking. */
        float rolling = 0.45f;
        float aero = 0.0014f * def->drag_coeff * st->speed_mps * fabsf(st->speed_mps);
        if (fabsf(st->speed_mps) > 0.02f) {
            accel -= copysignf(rolling, st->speed_mps) + aero;
        }

        float prev_speed = st->speed_mps;
        st->speed_mps += accel * dt;

        /* Prevent brake/drag from oscillating through zero. */
        if (prev_speed > 0.0f && st->speed_mps < 0.0f && st->gear == DS_GEAR_D) {
            st->speed_mps = 0.0f;
        } else if (prev_speed < 0.0f && st->speed_mps > 0.0f && st->gear == DS_GEAR_R) {
            st->speed_mps = 0.0f;
        }

        st->speed_mps = ds_clampf(st->speed_mps, -max_rev_mps, max_speed_mps);
    }

    /* Speed-sensitive smooth steering & natural self-centering. */
    float abs_v = fabsf(st->speed_mps);
    float max_steer = ds_vehicle_max_steer_at_speed(def, abs_v);
    float target_steer = steer_in * max_steer;
    float steer_rate = (fabsf(steer_in) > 0.01f)
        ? (2.4f / (1.0f + 0.03f * abs_v * 3.6f))
        : (3.2f + 0.08f * abs_v * 3.6f); /* Faster return-to-center at driving speed */

    float diff = target_steer - st->steer_angle_rad;
    float max_step = steer_rate * dt;
    if (fabsf(diff) <= max_step) {
        st->steer_angle_rad = target_steer;
    } else {
        st->steer_angle_rad += copysignf(max_step, diff);
    }
    st->steer_angle_rad = ds_clampf(st->steer_angle_rad, -max_steer, max_steer);

    /* Bicycle kinematics: forward = (-sin(yaw), 0, -cos(yaw)). */
    float wb = def->wheelbase_m > 0.5f ? def->wheelbase_m : 2.65f;
    float yaw_rate = (st->speed_mps / wb) * tanf(st->steer_angle_rad);
    st->yaw_rad = ds_wrap_angle(st->yaw_rad + yaw_rate * dt);

    float fwd_x = -sinf(st->yaw_rad);
    float fwd_z = -cosf(st->yaw_rad);
    st->pos.x += fwd_x * st->speed_mps * dt;
    st->pos.z += fwd_z * st->speed_mps * dt;

    float wheel_r = (def->wheel_count > 0 && def->wheels[0].radius_m > 0.1f) ? def->wheels[0].radius_m : 0.32f;
    st->wheel_roll_rad -= (st->speed_mps * dt) / wheel_r;

    /* Simulated 6-speed automatic gear selection + engine RPM for Web Audio synth. */
    float kmh = abs_v * 3.6f;
    uint8_t g = 1U;
    if (kmh > 110.0f) g = 6U;
    else if (kmh > 82.0f) g = 5U;
    else if (kmh > 58.0f) g = 4U;
    else if (kmh > 36.0f) g = 3U;
    else if (kmh > 18.0f) g = 2U;
    st->auto_gear_num = g;

    static const float GEAR_TOP_KMH[7] = {1.0f, 32.0f, 56.0f, 82.0f, 114.0f, 152.0f, 210.0f};
    float gear_frac = ds_clampf(kmh / GEAR_TOP_KMH[g], 0.0f, 1.0f);
    float target_rpm = 820.0f + gear_frac * 3200.0f + throttle * 750.0f;
    st->engine_rpm = ds_lerpf(st->engine_rpm, ds_clampf(target_rpm, 780.0f, 5600.0f), ds_clampf(dt * 8.0f, 0.0f, 1.0f));

    ds_vehicle_lights_update(&st->lights, dt, st->steer_angle_rad, brake_lamps_on, in->horn);
}

static bool point_in_poly_xz(float px, float pz, const ds_dsmt_pt2_t *pts, uint32_t n, ds_vec3_t off) {
    bool inside = false;
    for (uint32_t i = 0, j = n - 1U; i < n; j = i++) {
        float xi = pts[i].x + off.x;
        float zi = pts[i].z + off.z;
        float xj = pts[j].x + off.x;
        float zj = pts[j].z + off.z;
        bool intersect = ((zi > pz) != (zj > pz)) &&
                         (px < (xj - xi) * (pz - zi) / ((zj - zi) + 1e-9f) + xi);
        if (intersect) inside = !inside;
    }
    return inside;
}

bool ds_vehicle_collide_tile_buildings(
    ds_vehicle_state_t *st,
    const ds_vehicle_def_t *def,
    const ds_tile_data_t *tile,
    ds_vec3_t tile_world_offset
) {
    if (st == nullptr || def == nullptr || tile == nullptr) return false;
    float radius = def->width_m * 0.52f;
    bool hit_any = false;

    for (uint32_t bi = 0; bi < tile->bldg_count; ++bi) {
        const ds_dsmt_bldg_t *b = &tile->bldgs[bi];
        if (b->pt_count < 3U) continue;
        const ds_dsmt_pt2_t *pts = &tile->bldg_pts[b->first_pt];

        /* Quick AABB reject. */
        float min_x = pts[0].x + tile_world_offset.x;
        float max_x = min_x;
        float min_z = pts[0].z + tile_world_offset.z;
        float max_z = min_z;
        for (uint32_t i = 1; i < b->pt_count; ++i) {
            float x = pts[i].x + tile_world_offset.x;
            float z = pts[i].z + tile_world_offset.z;
            if (x < min_x) min_x = x;
            if (x > max_x) max_x = x;
            if (z < min_z) min_z = z;
            if (z > max_z) max_z = z;
        }
        if (st->pos.x < min_x - radius || st->pos.x > max_x + radius ||
            st->pos.z < min_z - radius || st->pos.z > max_z + radius) {
            continue;
        }

        /* Find nearest point on polygon perimeter. */
        float best_d2 = 1e18f;
        float best_cx = st->pos.x;
        float best_cz = st->pos.z;
        for (uint32_t i = 0; i < b->pt_count; ++i) {
            uint32_t j = (i + 1U) % b->pt_count;
            float ax = pts[i].x + tile_world_offset.x;
            float az = pts[i].z + tile_world_offset.z;
            float bx = pts[j].x + tile_world_offset.x;
            float bz = pts[j].z + tile_world_offset.z;
            float dx = bx - ax;
            float dz = bz - az;
            float l2 = dx * dx + dz * dz;
            float t = l2 > 1e-6f ? ds_clampf(((st->pos.x - ax) * dx + (st->pos.z - az) * dz) / l2, 0.0f, 1.0f) : 0.0f;
            float cx = ax + dx * t;
            float cz = az + dz * t;
            float d2 = (st->pos.x - cx) * (st->pos.x - cx) + (st->pos.z - cz) * (st->pos.z - cz);
            if (d2 < best_d2) {
                best_d2 = d2;
                best_cx = cx;
                best_cz = cz;
            }
        }

        bool inside = point_in_poly_xz(st->pos.x, st->pos.z, pts, b->pt_count, tile_world_offset);
        if (inside || best_d2 < radius * radius) {
            float d = sqrtf(best_d2);
            float nx = 0.0f;
            float nz = 1.0f;
            if (d > 1e-4f) {
                nx = (st->pos.x - best_cx) / d;
                nz = (st->pos.z - best_cz) / d;
                if (inside) {
                    nx = -nx;
                    nz = -nz;
                }
            }
            float push = inside ? (d + radius + 0.05f) : (radius - d + 0.02f);
            st->pos.x += nx * push;
            st->pos.z += nz * push;
            /* Damp velocity smoothly on impact and disengage cruise control. */
            st->speed_mps *= 0.25f;
            st->cruise_active = false;
            hit_any = true;
        }
    }
    return hit_any;
}
