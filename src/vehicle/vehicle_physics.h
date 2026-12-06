/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Comfort vehicle dynamics, AT, Tempomat & building collisions */

#ifndef DRIVESIM_VEHICLE_PHYSICS_H
#define DRIVESIM_VEHICLE_PHYSICS_H

#include "core/math3d.h"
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
    float steer; /* -1 (right) .. +1 (left) */
    bool horn;
} ds_vehicle_input_t;

typedef struct {
    ds_vec3_t pos; /* World ENU meters relative to floating origin */
    float yaw_rad; /* 0 = North (-Z), +pi/2 = West (-X) */
    float speed_mps; /* Signed longitudinal velocity (>0 forward, <0 reverse) */
    float steer_angle_rad; /* Front wheel angle (>0 left, <0 right) */
    float wheel_roll_rad; /* Integrated wheel spin angle */
    float engine_rpm; /* 800..5600 RPM for Web Audio synthesis */

    ds_auto_gear_t gear;
    uint8_t auto_gear_num; /* 1..6 simulated automatic ratio */
    bool handbrake; /* Latched parking brake */

    bool cruise_active; /* Tempomat */
    float cruise_target_kmh;

    ds_vehicle_lights_t lights;
} ds_vehicle_state_t;

void ds_vehicle_state_init(ds_vehicle_state_t *st, ds_vec3_t pos, float yaw_rad);
void ds_vehicle_toggle_handbrake(ds_vehicle_state_t *st);
void ds_vehicle_toggle_cruise(ds_vehicle_state_t *st);
void ds_vehicle_adjust_cruise(ds_vehicle_state_t *st, float delta_kmh);

/* Computes effective max front wheel steering angle at a given speed (speed-sensitive steering). */
float ds_vehicle_max_steer_at_speed(const ds_vehicle_def_t *def, float abs_speed_mps);

void ds_vehicle_step(
    ds_vehicle_state_t *st,
    const ds_vehicle_def_t *def,
    const ds_vehicle_input_t *in,
    float dt
);

/* Resolves collisions between the vehicle bounding circle and all OSM buildings in a tile. */
bool ds_vehicle_collide_tile_buildings(
    ds_vehicle_state_t *st,
    const ds_vehicle_def_t *def,
    const ds_tile_data_t *tile,
    ds_vec3_t tile_world_offset
);

#endif /* DRIVESIM_VEHICLE_PHYSICS_H */
