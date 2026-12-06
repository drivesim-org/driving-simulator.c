/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Vehicle lighting, auto-cancel blinkers, and horn */

#include "vehicle/vehicle_lights.h"
#include <math.h>

static const float DS_BLINK_HALF_PERIOD_S = 0.38f;
static const float DS_CANCEL_ARM_RAD = 0.20f; /* ~11.5 deg into turn */
static const float DS_CANCEL_RELEASE_RAD = 0.06f; /* ~3.4 deg returning to center */

void ds_vehicle_lights_init(ds_vehicle_lights_t *l) {
    if (l == nullptr) return;
    *l = (ds_vehicle_lights_t){};
}

void ds_vehicle_lights_toggle_left(ds_vehicle_lights_t *l) {
    if (l == nullptr) return;
    l->blinker = (l->blinker == DS_BLINK_LEFT) ? DS_BLINK_OFF : DS_BLINK_LEFT;
    l->blinker_armed_cancel = false;
    if (l->blinker != DS_BLINK_OFF) {
        l->blink_timer = 0.0f;
        l->blink_phase_on = true;
        l->click_pulse = true;
    }
}

void ds_vehicle_lights_toggle_right(ds_vehicle_lights_t *l) {
    if (l == nullptr) return;
    l->blinker = (l->blinker == DS_BLINK_RIGHT) ? DS_BLINK_OFF : DS_BLINK_RIGHT;
    l->blinker_armed_cancel = false;
    if (l->blinker != DS_BLINK_OFF) {
        l->blink_timer = 0.0f;
        l->blink_phase_on = true;
        l->click_pulse = true;
    }
}

void ds_vehicle_lights_toggle_hazard(ds_vehicle_lights_t *l) {
    if (l == nullptr) return;
    l->hazard = !l->hazard;
    if (l->hazard) {
        l->blink_timer = 0.0f;
        l->blink_phase_on = true;
        l->click_pulse = true;
    }
}

void ds_vehicle_lights_toggle_low_beam(ds_vehicle_lights_t *l) {
    if (l == nullptr) return;
    l->low_beam = !l->low_beam;
    if (!l->low_beam) l->high_beam = false;
}

void ds_vehicle_lights_toggle_high_beam(ds_vehicle_lights_t *l) {
    if (l == nullptr) return;
    l->high_beam = !l->high_beam;
    if (l->high_beam) l->low_beam = true;
}

void ds_vehicle_lights_update(
    ds_vehicle_lights_t *l,
    float dt,
    float steer_angle_rad,
    bool braking,
    bool horn_pressed
) {
    if (l == nullptr) return;
    l->click_pulse = false;
    l->brake_lights = braking;
    l->horn_active = horn_pressed;

    /* Steering-wheel auto-cancel: steer_angle_rad > 0 is LEFT, < 0 is RIGHT. */
    if (l->blinker == DS_BLINK_LEFT) {
        if (steer_angle_rad >= DS_CANCEL_ARM_RAD) {
            l->blinker_armed_cancel = true;
        } else if (l->blinker_armed_cancel && steer_angle_rad <= DS_CANCEL_RELEASE_RAD) {
            l->blinker = DS_BLINK_OFF;
            l->blinker_armed_cancel = false;
        }
    } else if (l->blinker == DS_BLINK_RIGHT) {
        if (steer_angle_rad <= -DS_CANCEL_ARM_RAD) {
            l->blinker_armed_cancel = true;
        } else if (l->blinker_armed_cancel && steer_angle_rad >= -DS_CANCEL_RELEASE_RAD) {
            l->blinker = DS_BLINK_OFF;
            l->blinker_armed_cancel = false;
        }
    }

    bool any_blink = l->hazard || (l->blinker != DS_BLINK_OFF);
    if (any_blink) {
        l->blink_timer += dt;
        if (l->blink_timer >= DS_BLINK_HALF_PERIOD_S) {
            l->blink_timer -= DS_BLINK_HALF_PERIOD_S;
            l->blink_phase_on = !l->blink_phase_on;
            l->click_pulse = true;
        }
    } else {
        l->blink_timer = 0.0f;
        l->blink_phase_on = false;
    }
}

bool ds_vehicle_lights_left_lit(const ds_vehicle_lights_t *l) {
    if (l == nullptr || !l->blink_phase_on) return false;
    return l->hazard || (l->blinker == DS_BLINK_LEFT);
}

bool ds_vehicle_lights_right_lit(const ds_vehicle_lights_t *l) {
    if (l == nullptr || !l->blink_phase_on) return false;
    return l->hazard || (l->blinker == DS_BLINK_RIGHT);
}
