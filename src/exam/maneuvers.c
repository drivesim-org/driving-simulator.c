/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — German Driving School Maneuvers (Grundfahraufgaben) Engine */

#include "exam/maneuvers.h"

#include <math.h>
#include <string.h>

void ds_maneuvers_init(ds_maneuvers_t *m) {
    if (m == nullptr) return;
    memset(m, 0, sizeof(*m));
}

void ds_maneuvers_stop(ds_maneuvers_t *m) {
    if (m == nullptr) return;
    uint8_t done = m->completed_mask;
    memset(m, 0, sizeof(*m));
    m->completed_mask = done;
}

static void add_bay_cone(ds_maneuvers_t *m, ds_vec3_t center, float yaw, float lx, float lz) {
    if (m->cone_count >= DS_MANEUVER_MAX_CONES) return;
    /* Local frame matching vehicle: -Z forward (-sin yaw, -cos yaw), +X right (+cos yaw, -sin yaw) */
    float s = sinf(yaw);
    float c = cosf(yaw);
    float wx = center.x + c * lx + s * lz;
    float wz = center.z - s * lx + c * lz;
    m->cones[m->cone_count++] = (ds_maneuver_cone_t){
        .active = true,
        .knocked = false,
        .pos = {wx, center.y, wz},
        .knock_yaw_rad = 0.0f,
    };
}

void ds_maneuvers_start(
    ds_maneuvers_t *m,
    ds_maneuver_kind_t kind,
    const ds_vehicle_state_t *player,
    const ds_vehicle_def_t *vdef,
    float surface_grip
) {
    if (m == nullptr || player == nullptr || vdef == nullptr) return;
    uint8_t done = m->completed_mask;
    memset(m, 0, sizeof(*m));
    m->completed_mask = done;

    if (kind == DS_MAN_NONE || kind >= DS_MAN_COUNT) return;

    m->kind = kind;
    m->state = DS_MAN_STATE_ACTIVE;
    m->start_pos = player->pos;
    m->start_yaw_rad = player->yaw_rad;

    float s = sinf(player->yaw_rad);
    float c = cosf(player->yaw_rad);
    /* Forward = (-s, -c), Right = (c, -s) */
    float fx = -s, fz = -c;
    float rx = c, rz = -s;

    if (kind == DS_MAN_PARALLEL_PARK) {
        /* Place visible curb-side parallel bay slightly ahead and to the right of the vehicle */
        float ahead_m = vdef->length_m * 0.95f + 2.8f;
        float right_m = vdef->width_m + 1.35f;
        m->has_bay = true;
        m->bay_center = (ds_vec3_t){
            player->pos.x + fx * ahead_m + rx * right_m,
            player->pos.y,
            player->pos.z + fz * ahead_m + rz * right_m,
        };
        m->bay_yaw_rad = player->yaw_rad;
        m->bay_length_m = vdef->length_m * 1.48f;
        m->bay_width_m = vdef->width_m + 0.96f;

        float hl = m->bay_length_m * 0.5f;
        float hw = m->bay_width_m * 0.5f;
        /* Front, rear, and outer curb cones (street side left open for entry) */
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad, -hw, -hl);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad,  hw, -hl);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad,  hw,  0.0f);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad, -hw,  hl);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad,  hw,  hl);
    } else if (kind == DS_MAN_BAY_PARK) {
        /* Perpendicular 90° bay ahead on the right, open toward street (vehicle reverses in!) */
        float ahead_m = vdef->length_m * 1.25f + 4.5f;
        float right_m = vdef->length_m * 0.5f + 2.4f;
        m->has_bay = true;
        m->bay_center = (ds_vec3_t){
            player->pos.x + fx * ahead_m + rx * right_m,
            player->pos.y,
            player->pos.z + fz * ahead_m + rz * right_m,
        };
        /* Aligned outward heading points Left toward street (+90° from road heading) */
        m->bay_yaw_rad = ds_wrap_angle(player->yaw_rad + DS_PI_F * 0.5f);
        m->bay_length_m = vdef->length_m + 1.55f;
        m->bay_width_m = vdef->width_m + 1.20f;

        float hl = m->bay_length_m * 0.5f;
        float hw = m->bay_width_m * 0.5f;
        /* Open entrance at -hl (facing street); left, right, and rear walls lined with pylons */
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad, -hw, -hl);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad,  hw, -hl);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad, -hw,  0.0f);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad,  hw,  0.0f);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad, -hw,  hl);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad,  hw,  hl);
    } else if (kind == DS_MAN_EMERGENCY_BRAKE) {
        /* Gefahrenbremsung (German TÜV standard): reach 40 km/h (34 km/h on snow/ice), then STOP! */
        float grip = ds_clampf(surface_grip > 0.1f ? surface_grip : 1.0f, 0.40f, 1.0f);
        m->has_bay = false;
        m->target_speed_kmh = (grip < 0.58f) ? 34.0f : 40.0f;
        float v_mps = m->target_speed_kmh / 3.6f;
        float eff_decel = fmaxf(2.2f, vdef->brake_mps2 * grip);
        /* Reaction allowance (0.85s) + realistic braking distance + 28% coaching margin */
        float ideal_d = v_mps * 0.85f + (v_mps * v_mps) / (2.0f * eff_decel);
        m->target_brake_dist_m = fmaxf(14.0f, ideal_d * 1.28f);
    } else if (kind == DS_MAN_UTURN) {
        /* 3-Point U-Turn corridor centered 8m ahead along the street */
        m->has_bay = true;
        m->bay_center = (ds_vec3_t){
            player->pos.x + fx * 8.0f,
            player->pos.y,
            player->pos.z + fz * 8.0f,
        };
        m->bay_yaw_rad = ds_wrap_angle(player->yaw_rad + DS_PI_F);
        m->bay_length_m = fmaxf(18.0f, vdef->length_m * 2.4f);
        m->bay_width_m = fmaxf(13.5f, vdef->length_m * 2.1f);

        float hl = m->bay_length_m * 0.5f;
        float hw = m->bay_width_m * 0.5f;
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad, -hw, -hl);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad,  hw, -hl);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad, -hw,  hl);
        add_bay_cone(m, m->bay_center, m->bay_yaw_rad,  hw,  hl);
    }
}

static bool check_cone_hits(
    ds_maneuvers_t *m,
    const ds_vehicle_state_t *player,
    const ds_vehicle_def_t *vdef
) {
    float s = sinf(player->yaw_rad);
    float c = cosf(player->yaw_rad);
    float half_w = vdef->width_m * 0.5f + 0.14f;
    float half_l = vdef->length_m * 0.5f + 0.14f;
    bool hit = false;

    for (uint8_t i = 0; i < m->cone_count; ++i) {
        ds_maneuver_cone_t *cn = &m->cones[i];
        if (!cn->active || cn->knocked) continue;
        float dx = cn->pos.x - player->pos.x;
        float dz = cn->pos.z - player->pos.z;
        /* Transform cone into vehicle local coords: +X right = (c, -s), +Z rear = (s, c) */
        float lx = dx * c - dz * s;
        float lz = dx * s + dz * c;
        if (fabsf(lx) < half_w && fabsf(lz) < half_l) {
            cn->knocked = true;
            cn->knock_yaw_rad = player->yaw_rad;
            m->cone_hits++;
            hit = true;
        }
    }
    return hit;
}

void ds_maneuvers_step(
    ds_maneuvers_t *m,
    const ds_vehicle_state_t *player,
    const ds_vehicle_def_t *vdef,
    const ds_vehicle_input_t *input,
    float dt
) {
    if (m == nullptr || player == nullptr || vdef == nullptr) return;
    if (m->state != DS_MAN_STATE_ACTIVE && m->state != DS_MAN_STATE_BRAKE_CUE) return;

    dt = ds_clampf(dt, 0.0f, 0.05f);
    m->elapsed_s += dt;
    if (player->speed_mps < -0.20f) {
        m->used_reverse = true;
    }

    if (m->cone_count > 0U && check_cone_hits(m, player, vdef)) {
        m->state = DS_MAN_STATE_FAILED;
        return;
    }

    float abs_v = fabsf(player->speed_mps);
    float kmh = abs_v * 3.6f;

    if (m->kind == DS_MAN_PARALLEL_PARK || m->kind == DS_MAN_BAY_PARK) {
        float dx = player->pos.x - m->bay_center.x;
        float dz = player->pos.z - m->bay_center.z;
        float s = sinf(m->bay_yaw_rad);
        float c = cosf(m->bay_yaw_rad);
        /* Local bay coords: +X right = (c, -s), +Z rear = (s, c) */
        float lx = dx * c - dz * s;
        float lz = dx * s + dz * c;

        float yaw_err_deg = fabsf(ds_wrap_angle(player->yaw_rad - m->bay_yaw_rad)) * DS_RAD2DEG_F;
        float max_lat = fmaxf(0.45f, (m->bay_width_m - vdef->width_m) * 0.55f);
        float max_lon = fmaxf(0.65f, (m->bay_length_m - vdef->length_m) * 0.58f);
        float max_ang = (m->kind == DS_MAN_PARALLEL_PARK) ? 14.5f : 16.5f;

        bool in_box = (fabsf(lx) <= max_lat && fabsf(lz) <= max_lon);
        m->aligned_in_bay = in_box && (yaw_err_deg <= max_ang);

        float dist = hypotf(lx, lz);
        float prox = ds_clampf(1.0f - dist / 14.0f, 0.0f, 1.0f);
        float ang_ok = ds_clampf(1.0f - yaw_err_deg / 90.0f, 0.0f, 1.0f);
        uint8_t pct = (uint8_t)(prox * 60.0f + ang_ok * 25.0f + (m->used_reverse ? 15.0f : 0.0f));
        if (m->aligned_in_bay && m->used_reverse) pct = 95U;
        m->progress_pct = pct > 100U ? 100U : pct;

        if (m->aligned_in_bay && m->used_reverse && abs_v < 0.25f) {
            m->hold_stop_s += dt;
            if (m->hold_stop_s >= 0.55f) {
                m->state = DS_MAN_STATE_PASSED;
                m->progress_pct = 100U;
                m->completed_mask |= (uint8_t)(1U << m->kind);
            }
        } else {
            m->hold_stop_s = 0.0f;
        }
    } else if (m->kind == DS_MAN_EMERGENCY_BRAKE) {
        if (m->state == DS_MAN_STATE_ACTIVE) {
            float frac = ds_clampf(kmh / fmaxf(10.0f, m->target_speed_kmh), 0.0f, 1.0f);
            m->progress_pct = (uint8_t)(frac * 50.0f);
            if (player->speed_mps > 0.0f && kmh >= m->target_speed_kmh - 1.5f) {
                m->state = DS_MAN_STATE_BRAKE_CUE;
                m->brake_cue_pos = player->pos;
                m->brake_cue_time_s = m->elapsed_s;
                m->brake_applied = false;
                m->measured_react_s = 0.0f;
                m->measured_brake_dist_m = 0.0f;
                m->progress_pct = 55U;
            }
        } else if (m->state == DS_MAN_STATE_BRAKE_CUE) {
            float d = hypotf(player->pos.x - m->brake_cue_pos.x, player->pos.z - m->brake_cue_pos.z);
            m->measured_brake_dist_m = d;
            if (!m->brake_applied && ((input != nullptr && input->brake > 0.35f) || player->handbrake)) {
                m->brake_applied = true;
                m->measured_react_s = m->elapsed_s - m->brake_cue_time_s;
            }
            float slow_frac = ds_clampf(1.0f - kmh / fmaxf(10.0f, m->target_speed_kmh), 0.0f, 1.0f);
            m->progress_pct = (uint8_t)(55.0f + slow_frac * 45.0f);

            if (abs_v <= 0.25f) {
                if (d <= m->target_brake_dist_m) {
                    m->state = DS_MAN_STATE_PASSED;
                    m->progress_pct = 100U;
                    m->completed_mask |= (uint8_t)(1U << m->kind);
                } else {
                    m->state = DS_MAN_STATE_FAILED;
                }
            } else if (d > m->target_brake_dist_m + 4.5f) {
                m->state = DS_MAN_STATE_FAILED;
            }
        }
    } else if (m->kind == DS_MAN_UTURN) {
        float turned_deg = fabsf(ds_wrap_angle(player->yaw_rad - m->start_yaw_rad)) * DS_RAD2DEG_F;
        float dx = player->pos.x - m->bay_center.x;
        float dz = player->pos.z - m->bay_center.z;
        bool in_zone = (hypotf(dx, dz) <= m->bay_length_m * 0.72f);
        m->aligned_in_bay = in_zone && (turned_deg >= 158.0f);
        m->progress_pct = (uint8_t)ds_clampf((turned_deg / 180.0f) * 95.0f, 0.0f, 98.0f);

        if (m->aligned_in_bay && abs_v < 0.35f) {
            m->hold_stop_s += dt;
            if (m->hold_stop_s >= 0.50f) {
                m->state = DS_MAN_STATE_PASSED;
                m->progress_pct = 100U;
                m->completed_mask |= (uint8_t)(1U << m->kind);
            }
        } else {
            m->hold_stop_s = 0.0f;
        }
    }
}
