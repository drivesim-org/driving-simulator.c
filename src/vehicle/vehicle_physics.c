/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Comfort AT & Realistic MT (clutch, stall, hill rollback) dynamics */

#include "vehicle/vehicle_physics.h"
#include <math.h>
#include <stdlib.h>

void ds_vehicle_state_init(ds_vehicle_state_t *st, ds_vec3_t pos, float yaw_rad) {
    if (st == nullptr) return;
    ds_transmission_t prev_tr = st->transmission;
    float prev_pwr = st->power_scale > 0.1f ? st->power_scale : 1.0f;
    float prev_ps = st->engine_power_ps;
    bool prev_loaded = st->truck_loaded;
    ds_bus_type_t prev_bus = st->bus_type;
    *st = (ds_vehicle_state_t){
        .pos = pos,
        .yaw_rad = yaw_rad,
        .pitch_rad = 0.0f,
        .roll_rad = 0.0f,
        .slope_grade = 0.0f,
        .speed_mps = 0.0f,
        .steer_angle_rad = 0.0f,
        .wheel_roll_rad = 0.0f,
        .engine_rpm = 820.0f,
        .transmission = prev_tr,
        .power_scale = prev_pwr,
        .engine_power_ps = prev_ps,
        .truck_loaded = prev_loaded,
        .bus_type = prev_bus,
        .assist_shift_timer = 0.0f,
        .surface_grip = 1.0f,
        .gear = DS_GEAR_D,
        .auto_gear_num = 1U,
        .manual_gear = 1,
        .stalled = false,
        .stall_timer = 0.0f,
        .handbrake = false,
        .cruise_active = false,
        .cruise_target_kmh = 50.0f,
    };
    ds_vehicle_lights_init(&st->lights);
}

void ds_vehicle_reset_trailer(ds_vehicle_state_t *st, const ds_vehicle_def_t *def) {
    if (st == nullptr || def == nullptr) return;
    if (!def->has_trailer) {
        st->trailer_active = false;
        st->trailer_hitch_angle_deg = 0.0f;
        st->trailer_jackknife_warn = false;
        return;
    }
    float d_h = def->hitch_pos.z > 0.5f ? def->hitch_pos.z : (def->length_m * 0.5f + 0.15f);
    float lt = def->trailer_axle_offset_m > 1.0f ? def->trailer_axle_offset_m : 3.35f;
    float s = sinf(st->yaw_rad);
    float c = cosf(st->yaw_rad);
    st->trailer_active = true;
    st->trailer_yaw_rad = st->yaw_rad;
    st->trailer_pitch_rad = st->pitch_rad;
    st->trailer_roll_rad = st->roll_rad;
    st->trailer_pos = (ds_vec3_t){
        st->pos.x + (d_h + lt) * s,
        st->pos.y,
        st->pos.z + (d_h + lt) * c,
    };
    st->trailer_hitch_angle_deg = 0.0f;
    st->trailer_jackknife_warn = false;
}

void ds_vehicle_update_trailer_ground(ds_vehicle_state_t *st, const ds_vehicle_def_t *def, float trailer_ground_y) {
    if (st == nullptr || def == nullptr || !st->trailer_active) return;
    float d_h = def->hitch_pos.z > 0.5f ? def->hitch_pos.z : (def->length_m * 0.5f + 0.15f);
    float lt = def->trailer_axle_offset_m > 1.0f ? def->trailer_axle_offset_m : 3.35f;
    float hitch_y = st->pos.y - d_h * sinf(st->pitch_rad);
    st->trailer_pos.y = trailer_ground_y;
    st->trailer_pitch_rad = ds_clampf(atan2f(hitch_y - trailer_ground_y, lt), -0.32f, 0.32f);
    st->trailer_roll_rad = st->roll_rad * 0.75f;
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
    if (st->handbrake || st->stalled || st->speed_mps < 2.0f) {
        if (!st->handbrake && !st->stalled && st->speed_mps >= 0.5f) {
            st->cruise_active = true;
            st->cruise_target_kmh = 30.0f;
            if (st->transmission == DS_TRANS_AUTO || st->transmission == DS_TRANS_CVT) st->gear = DS_GEAR_D;
        }
        return;
    }
    float cur_kmh = st->speed_mps * 3.6f;
    float target = roundf(cur_kmh);
    if (fabsf(cur_kmh - 30.0f) <= 2.5f) target = 30.0f;
    else if (fabsf(cur_kmh - 50.0f) <= 2.5f) target = 50.0f;
    else if (fabsf(cur_kmh - 70.0f) <= 2.5f) target = 70.0f;
    st->cruise_target_kmh = ds_clampf(target, 20.0f, 130.0f);
    st->cruise_active = true;
    if (st->transmission == DS_TRANS_AUTO || st->transmission == DS_TRANS_CVT) st->gear = DS_GEAR_D;
}

void ds_vehicle_adjust_cruise(ds_vehicle_state_t *st, float delta_kmh) {
    if (st == nullptr) return;
    st->cruise_target_kmh = ds_clampf(st->cruise_target_kmh + delta_kmh, 20.0f, 130.0f);
}

void ds_vehicle_set_transmission(ds_vehicle_state_t *st, ds_transmission_t mode) {
    if (st == nullptr || mode >= DS_TRANS_COUNT) return;
    st->transmission = mode;
    st->assist_shift_timer = 0.0f;
    if (mode == DS_TRANS_AUTO || mode == DS_TRANS_CVT) {
        st->stalled = false;
        st->stall_timer = 0.0f;
        if (st->engine_rpm < 780.0f) st->engine_rpm = 820.0f;
    } else if (mode == DS_TRANS_MANUAL_ASSIST) {
        st->stalled = false;
        st->stall_timer = 0.0f;
        if (st->engine_rpm < 780.0f) st->engine_rpm = 820.0f;
        st->manual_gear = (fabsf(st->speed_mps) < 0.5f) ? 1 : (int8_t)st->auto_gear_num;
    } else {
        st->manual_gear = (fabsf(st->speed_mps) < 0.5f) ? 0 : (int8_t)st->auto_gear_num;
    }
}

void ds_vehicle_set_tuning(ds_vehicle_state_t *st, float engine_ps, bool truck_loaded, ds_bus_type_t bus_type) {
    if (st == nullptr) return;
    st->engine_power_ps = (engine_ps > 0.5f) ? ds_clampf(engine_ps, 2.0f, 1200.0f) : 0.0f;
    st->truck_loaded = truck_loaded;
    st->bus_type = bus_type;
}

void ds_vehicle_shift_up(ds_vehicle_state_t *st) {
    if (st == nullptr) return;
    if (st->transmission != DS_TRANS_MANUAL && st->transmission != DS_TRANS_MANUAL_ASSIST) return;
    if (st->manual_gear < 6) {
        st->manual_gear++;
        if (st->transmission == DS_TRANS_MANUAL_ASSIST) st->assist_shift_timer = 0.18f;
    }
}

void ds_vehicle_shift_down(ds_vehicle_state_t *st) {
    if (st == nullptr) return;
    if (st->transmission != DS_TRANS_MANUAL && st->transmission != DS_TRANS_MANUAL_ASSIST) return;
    if (st->manual_gear > -1) {
        /* Prevent shifting straight into Reverse while moving forward quickly. */
        if (st->manual_gear == 0 && st->speed_mps > 1.5f) return;
        st->manual_gear--;
        if (st->transmission == DS_TRANS_MANUAL_ASSIST) st->assist_shift_timer = 0.18f;
    }
}

void ds_vehicle_set_manual_gear(ds_vehicle_state_t *st, int8_t gear) {
    if (st == nullptr) return;
    if (gear < -1) gear = -1;
    if (gear > 6) gear = 6;
    if (gear == -1 && st->speed_mps > 1.5f) return;
    if (st->transmission == DS_TRANS_MANUAL_ASSIST && st->manual_gear != gear) {
        st->assist_shift_timer = 0.18f;
    }
    st->manual_gear = gear;
}

void ds_vehicle_restart_engine(ds_vehicle_state_t *st) {
    if (st == nullptr) return;
    st->stalled = false;
    st->stall_timer = 0.0f;
    st->engine_rpm = 860.0f;
    if (st->transmission == DS_TRANS_MANUAL && fabsf(st->speed_mps) < 1.2f) {
        st->manual_gear = 0;
        st->gear = DS_GEAR_N;
    }
}

float ds_vehicle_max_steer_at_speed(const ds_vehicle_def_t *def, float abs_speed_mps) {
    float max_low = (def ? def->max_steer_deg : 35.0f) * DS_DEG2RAD_F;
    float kmh = abs_speed_mps * 3.6f;
    float factor = 1.0f / (1.0f + 0.028f * kmh + 0.00028f * kmh * kmh);
    return max_low * ds_clampf(factor, 0.14f, 1.0f);
}

void ds_vehicle_step(
    ds_vehicle_state_t *st,
    const ds_vehicle_def_t *def,
    const ds_vehicle_input_t *in,
    float dt
) {
    ds_vehicle_step_terrain(st, def, in, st ? st->pos.y : 0.0f, 0.0f, 0.0f, dt);
}

static float manual_gear_ratio(int8_t g) {
    switch (g) {
        case -1: return -3.45f;
        case 1: return 3.60f;
        case 2: return 2.15f;
        case 3: return 1.45f;
        case 4: return 1.06f;
        case 5: return 0.84f;
        case 6: return 0.69f;
        default: return 0.0f;
    }
}

void ds_vehicle_step_terrain(
    ds_vehicle_state_t *st,
    const ds_vehicle_def_t *def,
    const ds_vehicle_input_t *in,
    float ground_y,
    float slope_fwd,
    float slope_right,
    float dt
) {
    if (st == nullptr || def == nullptr || in == nullptr) return;
    dt = ds_clampf(dt, 0.0f, 0.05f);

    float throttle = ds_clampf(in->throttle, 0.0f, 1.0f);
    float brake = ds_clampf(in->brake, 0.0f, 1.0f);
    float clutch = ds_clampf(in->clutch, 0.0f, 1.0f);
    float steer_in = ds_clampf(in->steer, -1.0f, 1.0f);
    float pwr = ds_clampf(st->power_scale > 0.1f ? st->power_scale : 1.0f, 0.5f, 2.0f);
    float grip = ds_clampf(st->surface_grip > 0.1f ? st->surface_grip : 1.0f, 0.38f, 1.0f);
    float drive_grip = 0.45f + 0.55f * grip;

    /* v0.6.6 Vehicle tuning: explicit engine power (PS), Category C load & Category D bus type. */
    float base_ps = fmaxf(def->power_kw * 1.35962f, 2.0f);
    float ps_ratio = (st->engine_power_ps > 0.5f) ? (st->engine_power_ps / base_ps) : 1.0f;
    float ps_accel_scale = ds_clampf(powf(ps_ratio, 0.72f), 0.28f, 3.40f);
    float ps_vmax_scale = ds_clampf(powf(ps_ratio, 0.333f), 0.38f, 1.65f);

    float tuning_accel = ps_accel_scale;
    float tuning_vmax = ps_vmax_scale;
    float tuning_brake = 1.0f;
    float tuning_drag = 1.0f;
    float tuning_grav = 1.0f;

    if ((def->license_category == DS_LIC_C || def->license_category == DS_LIC_CE) && st->truck_loaded) {
        float mass_scale = def->has_trailer ? 2.10f : 1.85f;
        tuning_accel /= powf(mass_scale, 0.78f);
        tuning_brake /= powf(mass_scale, 0.32f);
        tuning_vmax /= powf(mass_scale, 0.10f);
        tuning_grav = 1.0f + 0.35f * (mass_scale - 1.0f);
    } else if (def->license_category == DS_LIC_D || def->license_category == DS_LIC_DE) {
        if (st->bus_type == DS_BUS_INTERCITY) {
            tuning_accel *= 0.94f;
            tuning_vmax *= 1.12f;
            tuning_drag *= 0.82f;
        } else {
            tuning_accel *= 1.10f;
            tuning_vmax *= 0.78f;
            tuning_drag *= 1.08f;
        }
    }

    float eff_accel_mps2 = def->accel_mps2 * tuning_accel;
    float eff_brake = def->brake_mps2 * grip * tuning_brake;
    float eff_drag = def->drag_coeff * tuning_drag;

    slope_fwd = ds_clampf(slope_fwd, -0.32f, 0.32f);
    slope_right = ds_clampf(slope_right, -0.25f, 0.25f);
    st->slope_grade = slope_fwd;

    /* Smooth critically-damped 4-wheel suspension alignment (eliminates road-segment pitch/bounce jitter).
     * In right-handed ENU coords (+X right, +Y up, -Z forward) with M = T * Ry(yaw) * Rx(pitch) * Rz(roll):
     *   Rx(+pitch) lifts nose (-Z) up  -> target_pitch = +atanf(slope_fwd)
     *   Rz(+roll)  lifts right (+X) up -> target_roll  = +atanf(slope_right)
     */
    float target_pitch = atanf(slope_fwd);
    float target_roll = atanf(slope_right);
    float align_t = 1.0f - expf(-dt * 8.5f);
    float dp = (target_pitch - st->pitch_rad) * align_t;
    float dr = (target_roll - st->roll_rad) * align_t;
    float max_ang_step = 0.55f * dt;
    if (dt > 0.0f) {
        dp = ds_clampf(dp, -max_ang_step, max_ang_step);
        dr = ds_clampf(dr, -max_ang_step, max_ang_step);
    }
    st->pitch_rad += dp;
    st->roll_rad += dr;

    /* Anti-sink smooth vertical tracking: tires never penetrate below asphalt while downward
     * transitions settle smoothly without bouncing.
     */
    if (ground_y >= st->pos.y) {
        st->pos.y = ground_y;
    } else {
        float drop_t = 1.0f - expf(-dt * 14.0f);
        float next_y = ds_lerpf(st->pos.y, ground_y, drop_t);
        if (next_y > ground_y + 0.06f) next_y = ground_y + 0.06f;
        st->pos.y = next_y;
    }

    if (brake > 0.05f || st->handbrake || st->stalled || (st->transmission == DS_TRANS_MANUAL && clutch > 0.3f)) {
        st->cruise_active = false;
    }

    float max_speed_mps = (def->max_speed_kmh / 3.6f) * (0.82f + 0.18f * pwr) * tuning_vmax;
    float max_rev_mps = 30.0f / 3.6f;
    float grav_accel = -9.81f * sinf(target_pitch) * tuning_grav; /* Uphill (+pitch) pulls car backward! */
    bool brake_lamps_on = false;

    if (st->transmission == DS_TRANS_MANUAL) {
        /* Realistic Manual Transmission: clutch bite, gear ratios, Abwuergen stall & hill rollback. */
        float engagement = ds_clampf(1.0f - clutch, 0.0f, 1.0f);
        float ratio = manual_gear_ratio(st->manual_gear);
        float accel = grav_accel;

        /* Cruise control in forward gear when clutch engaged. */
        if (st->cruise_active && st->manual_gear >= 1 && engagement > 0.85f && !st->stalled) {
            float err = (st->cruise_target_kmh / 3.6f) - st->speed_mps;
            float cth = ds_clampf(err * 0.45f, 0.0f, 0.72f);
            if (cth > throttle) throttle = cth;
        }

        if (st->stalled) {
            st->engine_rpm = ds_lerpf(st->engine_rpm, 0.0f, ds_clampf(dt * 12.0f, 0.0f, 1.0f));
            /* In gear with clutch released, stalled engine creates strong compression drag. */
            if (st->manual_gear != 0 && engagement > 0.35f && fabsf(st->speed_mps) > 0.05f) {
                accel -= copysignf(3.2f * engagement, st->speed_mps);
            }
        } else {
            /* Free engine target RPM vs wheel-coupled RPM. */
            float free_rpm = 820.0f + throttle * 4900.0f;
            float wheel_rpm = fabsf(st->speed_mps) * fabsf(ratio) * 95.0f;

            if (st->manual_gear == 0 || engagement < 0.08f) {
                /* Neutral or clutch pressed: engine revs freely, gravity rolls car on hills! */
                st->engine_rpm = ds_lerpf(st->engine_rpm, free_rpm, ds_clampf(dt * 7.5f, 0.0f, 1.0f));
                st->stall_timer = 0.0f;
            } else {
                /* Coupled through clutch bite zone. */
                float torque_dir = (ratio > 0.0f) ? 1.0f : -1.0f;
                /* Engine RPM smoothly blends toward wheel_rpm proportional to clutch lockup. */
                float coupled_rpm = wheel_rpm + (1.0f - engagement * 0.78f) * (free_rpm - wheel_rpm);
                /* Under throttle slip in 1st/R during hill start, keep RPM above idle while slipping. */
                if (fabsf(st->speed_mps) < 2.5f && throttle > 0.15f && engagement < 0.85f) {
                    coupled_rpm = fmaxf(coupled_rpm, 950.0f + throttle * 1600.0f);
                }
                st->engine_rpm = ds_lerpf(st->engine_rpm, ds_clampf(coupled_rpm, 250.0f, 6200.0f), ds_clampf(dt * 10.0f, 0.0f, 1.0f));

                /* Torque curve peaks around 2200..4400 RPM, weak below 900 RPM. */
                float rpm_norm = ds_clampf((st->engine_rpm - 600.0f) / 3800.0f, 0.0f, 1.0f);
                float torque_factor = 0.45f + 0.75f * sinf(rpm_norm * DS_PI_F * 0.85f);
                float ratio_scale = fabsf(ratio) / 2.2f;
                float drive_accel = torque_dir * throttle * eff_accel_mps2 * pwr * drive_grip * torque_factor * ratio_scale * engagement;
                /* Slight creep torque when releasing clutch gently in 1st/R on flat ground. */
                if (throttle < 0.05f && abs(st->manual_gear) == 1 && st->engine_rpm > 680.0f) {
                    drive_accel += torque_dir * 0.85f * engagement * pwr * drive_grip;
                }
                /* Prevent over-revving above gear redline (~6000 RPM). */
                if (wheel_rpm > 5900.0f && (st->speed_mps * torque_dir) > 0.0f) {
                    drive_accel = -1.5f * torque_dir;
                }
                accel += drive_accel;

                /* Stall detection (Abwuergen):
                 * Dropping clutch in gear at very low speed without enough throttle or in too high a gear!
                 */
                float load_factor = (abs(st->manual_gear) >= 2) ? 1.45f : 1.0f;
                float min_rpm_needed = (abs(st->manual_gear) >= 2) ? 900.0f : 660.0f;
                bool wrong_dir = (st->manual_gear > 0 && st->speed_mps < -0.5f) || (st->manual_gear < 0 && st->speed_mps > 0.5f);
                bool lugging = engagement > 0.55f && (
                    wrong_dir ||
                    (wheel_rpm < min_rpm_needed && throttle < (0.18f * load_factor)) ||
                    (st->handbrake && engagement > 0.75f && wheel_rpm < 300.0f)
                );
                if (lugging) {
                    st->stall_timer += dt * engagement * load_factor;
                    st->engine_rpm = ds_lerpf(st->engine_rpm, 320.0f, ds_clampf(dt * 8.0f, 0.0f, 1.0f));
                    if (st->stall_timer >= 0.42f) {
                        st->stalled = true;
                        st->engine_rpm = 0.0f;
                        st->cruise_active = false;
                    }
                } else {
                    st->stall_timer = fmaxf(0.0f, st->stall_timer - dt * 2.0f);
                }
            }
        }

        /* Service brake & handbrake holding power (scaled by wet/snow surface grip!). */
        if (brake > 0.02f) brake_lamps_on = true;
        float total_brake = brake * eff_brake + (st->handbrake ? eff_brake * 1.25f : 0.0f);
        float rolling = 0.35f;
        float aero = 0.0014f * eff_drag * st->speed_mps * fabsf(st->speed_mps);
        if (fabsf(st->speed_mps) > 0.02f) {
            accel -= copysignf(rolling, st->speed_mps) + aero;
        }

        if (total_brake > 0.05f) {
            /* Brake resists both motion and static hill gravity cleanly. */
            if (fabsf(st->speed_mps) < 0.08f && fabsf(accel) <= total_brake) {
                st->speed_mps = 0.0f;
            } else {
                float decel = total_brake * dt;
                float next_v = st->speed_mps + accel * dt;
                if (fabsf(next_v) <= decel) st->speed_mps = 0.0f;
                else st->speed_mps = next_v - copysignf(decel, next_v);
            }
        } else {
            st->speed_mps += accel * dt;
        }
        st->speed_mps = ds_clampf(st->speed_mps, -max_rev_mps, max_speed_mps);
        st->gear = (st->manual_gear < 0) ? DS_GEAR_R : ((st->manual_gear == 0) ? DS_GEAR_N : DS_GEAR_D);
        st->auto_gear_num = (st->manual_gear > 0) ? (uint8_t)st->manual_gear : 1U;
    } else if (st->transmission == DS_TRANS_MANUAL_ASSIST) {
        /* Manual Transmission with Auto-Clutch Assist: manual gear shifting, automatic clutch bite, never stalls! */
        st->stalled = false;
        st->stall_timer = 0.0f;
        if (st->assist_shift_timer > 0.0f) {
            st->assist_shift_timer = fmaxf(0.0f, st->assist_shift_timer - dt);
        }

        float ratio = manual_gear_ratio(st->manual_gear);
        float wheel_rpm = fabsf(st->speed_mps) * fabsf(ratio) * 95.0f;
        float accel = grav_accel * 0.65f;

        if (st->cruise_active && st->manual_gear >= 1) {
            float err = (st->cruise_target_kmh / 3.6f) - st->speed_mps;
            float cth = ds_clampf(err * 0.48f, 0.0f, 0.75f);
            if (cth > throttle) throttle = cth;
        }

        float auto_eng = 0.0f;
        if (st->manual_gear != 0 && !st->handbrake) {
            if (brake > 0.10f && fabsf(st->speed_mps) < 4.5f) {
                auto_eng = 0.0f;
            } else if (throttle > 0.02f || st->cruise_active) {
                auto_eng = ds_clampf(0.45f + 0.55f * (wheel_rpm / 1100.0f), 0.45f, 1.0f);
            } else if (fabsf(st->speed_mps) > 2.0f) {
                auto_eng = 0.92f;
            }
        }
        if (st->assist_shift_timer > 0.0f) {
            auto_eng *= 0.28f;
        }

        float free_rpm = 820.0f + throttle * 4600.0f;
        if (st->manual_gear == 0 || auto_eng < 0.08f) {
            st->engine_rpm = ds_lerpf(st->engine_rpm, free_rpm, ds_clampf(dt * 8.0f, 0.0f, 1.0f));
        } else {
            float torque_dir = (ratio > 0.0f) ? 1.0f : -1.0f;
            float coupled_rpm = wheel_rpm + (1.0f - auto_eng * 0.76f) * (free_rpm - wheel_rpm);
            coupled_rpm = fmaxf(coupled_rpm, 820.0f + throttle * 1100.0f);
            st->engine_rpm = ds_lerpf(st->engine_rpm, ds_clampf(coupled_rpm, 780.0f, 6200.0f), ds_clampf(dt * 10.0f, 0.0f, 1.0f));

            float rpm_norm = ds_clampf((st->engine_rpm - 600.0f) / 3800.0f, 0.0f, 1.0f);
            float torque_factor = 0.50f + 0.72f * sinf(rpm_norm * DS_PI_F * 0.85f);
            float ratio_scale = fabsf(ratio) / 2.2f;
            float drive_accel = torque_dir * throttle * eff_accel_mps2 * pwr * drive_grip * torque_factor * ratio_scale * auto_eng;
            if (wheel_rpm > 5900.0f && (st->speed_mps * torque_dir) > 0.0f) {
                drive_accel = -1.5f * torque_dir;
            }
            accel += drive_accel;
        }

        if (brake > 0.02f) brake_lamps_on = true;
        float total_brake = brake * eff_brake + (st->handbrake ? eff_brake * 1.25f : 0.0f);
        float rolling = 0.35f;
        float aero = 0.0014f * eff_drag * st->speed_mps * fabsf(st->speed_mps);
        if (fabsf(st->speed_mps) > 0.02f) {
            accel -= copysignf(rolling, st->speed_mps) + aero;
        } else if (throttle < 0.02f && brake < 0.02f) {
            /* Gentle hill-hold assist at standstill so auto-clutch never rolls unexpectedly. */
            accel = 0.0f;
        }

        if (total_brake > 0.05f) {
            if (fabsf(st->speed_mps) < 0.08f && fabsf(accel) <= total_brake) {
                st->speed_mps = 0.0f;
            } else {
                float decel = total_brake * dt;
                float next_v = st->speed_mps + accel * dt;
                if (fabsf(next_v) <= decel) st->speed_mps = 0.0f;
                else st->speed_mps = next_v - copysignf(decel, next_v);
            }
        } else {
            st->speed_mps += accel * dt;
        }
        st->speed_mps = ds_clampf(st->speed_mps, -max_rev_mps, max_speed_mps);
        st->gear = (st->manual_gear < 0) ? DS_GEAR_R : ((st->manual_gear == 0) ? DS_GEAR_N : DS_GEAR_D);
        st->auto_gear_num = (st->manual_gear > 0) ? (uint8_t)st->manual_gear : 1U;
    } else {
        /* Comfort Automatic (AT) or Stepless Variator (CVT) with smooth hill-hold & gravity assist. */
        bool is_cvt = (st->transmission == DS_TRANS_CVT);
        st->stalled = false;
        st->stall_timer = 0.0f;
        float accel = grav_accel * 0.45f; /* Mild realistic slope load with auto hill-hold at stop */
        if (st->handbrake) {
            brake_lamps_on = (fabsf(st->speed_mps) > 0.1f);
            float stop_decel = eff_brake * 1.25f;
            if (fabsf(st->speed_mps) <= stop_decel * dt) st->speed_mps = 0.0f;
            else st->speed_mps -= copysignf(stop_decel * dt, st->speed_mps);
        } else {
            if (throttle > 0.02f && st->speed_mps >= -0.3f) st->gear = DS_GEAR_D;
            else if (brake > 0.02f && st->speed_mps <= 0.25f) st->gear = DS_GEAR_R;

            if (st->cruise_active && st->gear == DS_GEAR_D) {
                float target_mps = st->cruise_target_kmh / 3.6f;
                float err = target_mps - st->speed_mps;
                float cruise_th = ds_clampf(err * 0.50f, 0.0f, 0.78f);
                if (cruise_th > throttle) throttle = cruise_th;
                if (err < -0.5f) accel -= ds_clampf((-err - 0.5f) * 0.9f, 0.0f, 2.4f);
            }

            if (st->gear == DS_GEAR_D) {
                if (throttle > 0.0f) {
                    float speed_ratio = ds_clampf(st->speed_mps / max_speed_mps, 0.0f, 1.0f);
                    float power_curve = is_cvt
                        ? (1.08f - 0.62f * speed_ratio * speed_ratio)
                        : (1.0f - 0.65f * speed_ratio * speed_ratio);
                    accel += throttle * eff_accel_mps2 * pwr * drive_grip * power_curve;
                }
                if (brake > 0.0f && st->speed_mps > 0.05f) {
                    accel -= brake * eff_brake;
                    brake_lamps_on = true;
                }
            } else if (st->gear == DS_GEAR_R) {
                if (brake > 0.0f) {
                    float rev_ratio = ds_clampf(-st->speed_mps / max_rev_mps, 0.0f, 1.0f);
                    accel -= brake * (eff_accel_mps2 * pwr * drive_grip * 0.65f) * (1.0f - rev_ratio);
                }
                if (throttle > 0.0f && st->speed_mps < -0.05f) {
                    accel += throttle * eff_brake;
                    brake_lamps_on = true;
                }
            }

            float rolling = 0.45f;
            float aero = 0.0014f * eff_drag * st->speed_mps * fabsf(st->speed_mps);
            if (fabsf(st->speed_mps) > 0.02f) {
                accel -= copysignf(rolling, st->speed_mps) + aero;
            } else if (throttle < 0.02f && brake < 0.02f) {
                /* Automatic hill-hold at standstill in AT / CVT mode. */
                accel = 0.0f;
            }

            float prev_speed = st->speed_mps;
            st->speed_mps += accel * dt;
            if (prev_speed > 0.0f && st->speed_mps < 0.0f && st->gear == DS_GEAR_D) st->speed_mps = 0.0f;
            else if (prev_speed < 0.0f && st->speed_mps > 0.0f && st->gear == DS_GEAR_R) st->speed_mps = 0.0f;
            st->speed_mps = ds_clampf(st->speed_mps, -max_rev_mps, max_speed_mps);
        }

        float abs_v = fabsf(st->speed_mps);
        float kmh = abs_v * 3.6f;
        if (is_cvt) {
            /* Stepless variator holds optimal continuous RPM band without shift drops. */
            st->auto_gear_num = 1U;
            float spd_frac = ds_clampf(abs_v / fmaxf(max_speed_mps, 1.0f), 0.0f, 1.0f);
            float target_rpm = 850.0f + throttle * 2750.0f + spd_frac * 1650.0f;
            st->engine_rpm = ds_lerpf(st->engine_rpm, ds_clampf(target_rpm, 820.0f, 5400.0f), ds_clampf(dt * 6.5f, 0.0f, 1.0f));
        } else {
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
        }
    }

    /* Speed-sensitive smooth steering & self-centering (softens slightly on wet/snowy surfaces). */
    float abs_v = fabsf(st->speed_mps);
    float max_steer = ds_vehicle_max_steer_at_speed(def, abs_v);
    float target_steer = steer_in * max_steer;
    float steer_rate = (fabsf(steer_in) > 0.01f)
        ? (2.4f / (1.0f + 0.03f * abs_v * 3.6f))
        : (3.2f + 0.08f * abs_v * 3.6f);

    float diff = target_steer - st->steer_angle_rad;
    float max_step = steer_rate * dt;
    if (fabsf(diff) <= max_step) st->steer_angle_rad = target_steer;
    else st->steer_angle_rad += copysignf(max_step, diff);
    st->steer_angle_rad = ds_clampf(st->steer_angle_rad, -max_steer, max_steer);

    float wb = def->wheelbase_m > 0.5f ? def->wheelbase_m : 2.65f;
    float corner_grip = (abs_v > 6.0f) ? (0.62f + 0.38f * grip) : 1.0f;
    float yaw_rate = (st->speed_mps / wb) * tanf(st->steer_angle_rad) * corner_grip;
    st->yaw_rad = ds_wrap_angle(st->yaw_rad + yaw_rate * dt);

    float fwd_x = -sinf(st->yaw_rad);
    float fwd_z = -cosf(st->yaw_rad);
    st->pos.x += fwd_x * st->speed_mps * dt;
    st->pos.z += fwd_z * st->speed_mps * dt;

    float wheel_r = (def->wheel_count > 0 && def->wheels[0].radius_m > 0.1f) ? def->wheels[0].radius_m : 0.32f;
    st->wheel_roll_rad -= (st->speed_mps * dt) / wheel_r;

    if (def->has_trailer) {
        if (!st->trailer_active) {
            ds_vehicle_reset_trailer(st, def);
        }
        float d_h = def->hitch_pos.z > 0.5f ? def->hitch_pos.z : (def->length_m * 0.5f + 0.15f);
        float lt = def->trailer_axle_offset_m > 1.0f ? def->trailer_axle_offset_m : 3.35f;
        float diff = ds_wrap_angle(st->yaw_rad - st->trailer_yaw_rad);
        /* Non-holonomic articulated hitch kinematics:
         * forward motion straightens trailer behind tow car; reverse amplifies articulation! */
        float omega_t = (st->speed_mps * sinf(diff) - d_h * yaw_rate * cosf(diff)) / lt;
        st->trailer_yaw_rad = ds_wrap_angle(st->trailer_yaw_rad + omega_t * dt);

        /* Mechanical drawbar articulation stop (+/-78 deg) preventing bumper clip */
        float new_diff = ds_wrap_angle(st->yaw_rad - st->trailer_yaw_rad);
        const float max_hitch_rad = 78.0f * DS_DEG2RAD_F;
        if (fabsf(new_diff) > max_hitch_rad) {
            new_diff = copysignf(max_hitch_rad, new_diff);
            st->trailer_yaw_rad = ds_wrap_angle(st->yaw_rad - new_diff);
            if (st->speed_mps < -0.25f) {
                st->speed_mps *= 0.65f; /* Hitch stop feedback when jackknifing in reverse */
            }
        }
        st->trailer_hitch_angle_deg = new_diff * DS_RAD2DEG_F;
        st->trailer_jackknife_warn = fabsf(st->trailer_hitch_angle_deg) > 58.0f;

        float hx = st->pos.x + d_h * sinf(st->yaw_rad);
        float hz = st->pos.z + d_h * cosf(st->yaw_rad);
        st->trailer_pos.x = hx + lt * sinf(st->trailer_yaw_rad);
        st->trailer_pos.z = hz + lt * cosf(st->trailer_yaw_rad);
        st->trailer_pos.y = st->pos.y;
        st->trailer_pitch_rad = st->pitch_rad;
        st->trailer_roll_rad = st->roll_rad * 0.75f;

        float trailer_v = st->speed_mps * cosf(new_diff) + d_h * yaw_rate * sinf(new_diff);
        st->trailer_wheel_roll_rad -= (trailer_v * dt) / 0.31f;
    } else {
        st->trailer_active = false;
        st->trailer_hitch_angle_deg = 0.0f;
        st->trailer_jackknife_warn = false;
    }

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

        float min_x = pts[0].x + tile_world_offset.x, max_x = min_x;
        float min_z = pts[0].z + tile_world_offset.z, max_z = min_z;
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
            float nx = 0.0f, nz = 1.0f;
            if (d > 1e-4f) {
                nx = (st->pos.x - best_cx) / d;
                nz = (st->pos.z - best_cz) / d;
                if (inside) { nx = -nx; nz = -nz; }
            }
            float push = inside ? (d + radius + 0.05f) : (radius - d + 0.02f);
            st->pos.x += nx * push;
            st->pos.z += nz * push;
            st->speed_mps *= 0.25f;
            st->cruise_active = false;
            hit_any = true;
        }
    }
    return hit_any;
}
