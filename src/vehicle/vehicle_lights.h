/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Vehicle lighting, auto-cancel blinkers, and horn */

#ifndef DRIVESIM_VEHICLE_LIGHTS_H
#define DRIVESIM_VEHICLE_LIGHTS_H

#include "core/types.h"

typedef enum : uint8_t {
    DS_BLINK_OFF = 0,
    DS_BLINK_LEFT = 1,
    DS_BLINK_RIGHT = 2,
} ds_blinker_mode_t;

typedef struct {
    ds_blinker_mode_t blinker;
    bool blinker_armed_cancel; /* True once driver turned >= threshold into blink direction */
    bool hazard; /* Warnblinker */
    bool low_beam;
    bool high_beam;
    bool brake_lights;
    bool horn_active;

    float blink_timer;
    bool blink_phase_on;
    bool click_pulse; /* One-frame edge pulse when relay toggles (for Web Audio click) */
} ds_vehicle_lights_t;

void ds_vehicle_lights_init(ds_vehicle_lights_t *l);
void ds_vehicle_lights_toggle_left(ds_vehicle_lights_t *l);
void ds_vehicle_lights_toggle_right(ds_vehicle_lights_t *l);
void ds_vehicle_lights_toggle_hazard(ds_vehicle_lights_t *l);
void ds_vehicle_lights_toggle_low_beam(ds_vehicle_lights_t *l);
void ds_vehicle_lights_toggle_high_beam(ds_vehicle_lights_t *l);

void ds_vehicle_lights_update(
    ds_vehicle_lights_t *l,
    float dt,
    float steer_angle_rad,
    bool braking,
    bool horn_pressed
);

bool ds_vehicle_lights_left_lit(const ds_vehicle_lights_t *l);
bool ds_vehicle_lights_right_lit(const ds_vehicle_lights_t *l);

#endif /* DRIVESIM_VEHICLE_LIGHTS_H */
