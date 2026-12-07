/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — German Driving School Maneuvers (Grundfahraufgaben) Engine */

#ifndef DRIVESIM_EXAM_MANEUVERS_H
#define DRIVESIM_EXAM_MANEUVERS_H

#include "core/math3d.h"
#include "core/types.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_physics.h"

#define DS_MANEUVER_MAX_CONES 8

typedef enum : uint8_t {
    DS_MAN_NONE = 0,
    DS_MAN_PARALLEL_PARK = 1,   /* Längseinparken rückwärts */
    DS_MAN_BAY_PARK = 2,        /* Quereinparken rückwärts (90°) */
    DS_MAN_EMERGENCY_BRAKE = 3, /* Gefahrenbremsung aus 40 km/h */
    DS_MAN_UTURN = 4,           /* Umkehren in 3 Zügen */
    DS_MAN_COUNT = 5,
} ds_maneuver_kind_t;

typedef enum : uint8_t {
    DS_MAN_STATE_IDLE = 0,
    DS_MAN_STATE_ACTIVE = 1,
    DS_MAN_STATE_BRAKE_CUE = 2, /* Emergency Brake: red STOP! cue active */
    DS_MAN_STATE_PASSED = 3,    /* Grundfahraufgabe bestanden! */
    DS_MAN_STATE_FAILED = 4,    /* Cone hit or braking overshoot */
} ds_maneuver_state_t;

typedef struct {
    bool active;
    bool knocked;
    ds_vec3_t pos;
    float knock_yaw_rad;
} ds_maneuver_cone_t;

typedef struct {
    ds_maneuver_kind_t kind;
    ds_maneuver_state_t state;

    /* Oriented 3D target bay / corridor geometry */
    bool has_bay;
    ds_vec3_t bay_center;
    float bay_yaw_rad; /* Target aligned heading inside bay */
    float bay_length_m;
    float bay_width_m;

    /* Physical driving-school pylons */
    ds_maneuver_cone_t cones[DS_MANEUVER_MAX_CONES];
    uint8_t cone_count;
    uint8_t cone_hits;

    /* Live telemetry & coaching state */
    float start_yaw_rad;
    ds_vec3_t start_pos;
    bool used_reverse;
    bool aligned_in_bay;
    float hold_stop_s;
    float elapsed_s;
    uint8_t progress_pct; /* 0..100 */

    /* Emergency Braking (Gefahrenbremsung) measurements */
    float target_speed_kmh;
    ds_vec3_t brake_cue_pos;
    float brake_cue_time_s;
    bool brake_applied;
    float measured_react_s;
    float measured_brake_dist_m;
    float target_brake_dist_m;

    /* Session completion bitmask: bit (kind) set when passed */
    uint8_t completed_mask;
} ds_maneuvers_t;

void ds_maneuvers_init(ds_maneuvers_t *m);
void ds_maneuvers_stop(ds_maneuvers_t *m);

void ds_maneuvers_start(
    ds_maneuvers_t *m,
    ds_maneuver_kind_t kind,
    const ds_vehicle_state_t *player,
    const ds_vehicle_def_t *vdef,
    float surface_grip
);

void ds_maneuvers_step(
    ds_maneuvers_t *m,
    const ds_vehicle_state_t *player,
    const ds_vehicle_def_t *vdef,
    const ds_vehicle_input_t *input,
    float dt
);

#endif /* DRIVESIM_EXAM_MANEUVERS_H */
