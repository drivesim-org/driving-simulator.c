/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Comfort AT & Realistic MT (clutch, stall, hill rollback) dynamics */

#ifndef DRIVESIM_VEHICLE_PHYSICS_H
#define DRIVESIM_VEHICLE_PHYSICS_H

#include "core/math3d.h"
#include "core/settings.h"
#include "core/types.h"
#include "map/dsmt_format.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_lights.h"

typedef enum : uint8_t {
    DS_GEAR_N = 0,
    DS_GEAR_D = 1,
    DS_GEAR_R = 2,
} ds_auto_gear_t;

typedef struct {
    float throttle; /* 0..1 */
    float brake; /* 0..1 */
    float clutch; /* 0 (engaged) .. 1 (fully depressed) for MT */
    float steer; /* -1 (right) .. +1 (left) */
    bool horn;
} ds_vehicle_input_t;

typedef struct {
    ds_vec3_t pos; /* World ENU meters relative to floating origin */
    float yaw_rad; /* 0 = North (-Z), +pi/2 = West (-X) */
    float pitch_rad; /* Terrain uphill/downhill pitch (>0 nose up) */
    float roll_rad; /* Terrain lateral roll */
    float slope_grade; /* Instantaneous road longitudinal grade (e.g. +0.08 = 8% uphill) */

    float speed_mps; /* Signed longitudinal velocity (>0 forward, <0 reverse) */
    float steer_angle_rad; /* Front wheel angle (>0 left, <0 right) */
    float wheel_roll_rad; /* Integrated wheel spin angle */
    float engine_rpm; /* 0 (stalled) or 780..6200 RPM */

    ds_transmission_t transmission;
    float power_scale; /* 0.5 .. 2.0 (default 1.0) */
    float engine_power_ps; /* 0 = vehicle default PS, or explicit horsepower in PS */
    bool truck_loaded; /* Category C/CE cargo load: false=empty, true=loaded */
    ds_bus_type_t bus_type; /* Category D/DE variant: city vs intercity coach */
    float assist_shift_timer; /* Brief auto-clutch modulation timer for manual-assist shifts */
    float surface_grip; /* 0.40 .. 1.00 (1.0 dry, 0.72 rain, 0.46 snow/ice) */
    ds_auto_gear_t gear;
    uint8_t auto_gear_num; /* 1..6 simulated AT gear */
    int8_t manual_gear; /* -1 (R), 0 (N), 1..6 for MT / MT-Assist */
    bool stalled; /* True when engine stalled (Abwuergen) in MT */
    float stall_timer; /* Accumulates lugging time before stalling */

    bool handbrake; /* Latched parking brake */
    bool cruise_active; /* Tempomat */
    float cruise_target_kmh;

    /* Articulated trailer state (Category BE / CE / DE) */
    bool trailer_active;
    ds_vec3_t trailer_pos;          /* World ENU position of trailer axle center */
    float trailer_yaw_rad;          /* Trailer world heading */
    float trailer_pitch_rad;        /* Trailer slope pitch between hitch ball and axle */
    float trailer_roll_rad;         /* Trailer lateral roll */
    float trailer_wheel_roll_rad;   /* Tandem wheel spin */
    float trailer_hitch_angle_deg;  /* Signed car_yaw - trailer_yaw in degrees */
    bool trailer_jackknife_warn;    /* True when |hitch_angle| > 58 deg */

    ds_vehicle_lights_t lights;
} ds_vehicle_state_t;

void ds_vehicle_state_init(ds_vehicle_state_t *st, ds_vec3_t pos, float yaw_rad);
void ds_vehicle_reset_trailer(ds_vehicle_state_t *st, const ds_vehicle_def_t *def);
void ds_vehicle_update_trailer_ground(ds_vehicle_state_t *st, const ds_vehicle_def_t *def, float trailer_ground_y);
void ds_vehicle_toggle_handbrake(ds_vehicle_state_t *st);
void ds_vehicle_toggle_cruise(ds_vehicle_state_t *st);
void ds_vehicle_adjust_cruise(ds_vehicle_state_t *st, float delta_kmh);

/* Transmission & vehicle tuning controls. */
void ds_vehicle_set_transmission(ds_vehicle_state_t *st, ds_transmission_t mode);
void ds_vehicle_set_tuning(ds_vehicle_state_t *st, float engine_ps, bool truck_loaded, ds_bus_type_t bus_type);
void ds_vehicle_shift_up(ds_vehicle_state_t *st);
void ds_vehicle_shift_down(ds_vehicle_state_t *st);
void ds_vehicle_set_manual_gear(ds_vehicle_state_t *st, int8_t gear);
void ds_vehicle_restart_engine(ds_vehicle_state_t *st);

float ds_vehicle_max_steer_at_speed(const ds_vehicle_def_t *def, float abs_speed_mps);

/* Flat-ground convenience wrapper (calls ds_vehicle_step_terrain with flat y=0). */
void ds_vehicle_step(
    ds_vehicle_state_t *st,
    const ds_vehicle_def_t *def,
    const ds_vehicle_input_t *in,
    float dt
);

/* Full 3D terrain-aware step with real elevation and uphill/downhill slope gravity. */
void ds_vehicle_step_terrain(
    ds_vehicle_state_t *st,
    const ds_vehicle_def_t *def,
    const ds_vehicle_input_t *in,
    float ground_y,
    float slope_fwd, /* dh / d(forward) : >0 uphill */
    float slope_right, /* dh / d(right) */
    float dt
);

bool ds_vehicle_collide_tile_buildings(
    ds_vehicle_state_t *st,
    const ds_vehicle_def_t *def,
    const ds_tile_data_t *tile,
    ds_vec3_t tile_world_offset
);

#endif /* DRIVESIM_VEHICLE_PHYSICS_H */
