/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — German RSA 21 roadworks (Baustellen) engine */

#ifndef DRIVESIM_ENV_ROADWORKS_H
#define DRIVESIM_ENV_ROADWORKS_H

#include "core/math3d.h"
#include "core/types.h"
#include "traffic/ai_traffic.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_physics.h"

#define DS_MAX_ROADWORKS 6

typedef struct {
    bool active;
    uint32_t tile_x;
    uint32_t tile_y;
    uint32_t road_idx;
    ds_vec3_t start_pos; /* Entry of RSA 21 workzone */
    ds_vec3_t end_pos; /* Exit of RSA 21 workzone */
    ds_vec3_t center_pos;
    float dir_x;
    float dir_z;
    float right_x;
    float right_z;
    float length_m;
    float road_half_w;
    uint16_t speed_limit_kmh; /* 30 km/h standard urban Baustelle limit */
} ds_roadwork_t;

typedef struct {
    ds_roadwork_t zones[DS_MAX_ROADWORKS];
    uint8_t active_count;
    float beacon_clock;
    bool player_in_workzone;
    bool player_hit_barrier;
    uint16_t active_workzone_limit_kmh;
} ds_roadworks_t;

void ds_roadworks_init(ds_roadworks_t *rw);
void ds_roadworks_clear(ds_roadworks_t *rw);

void ds_roadworks_step(
    ds_roadworks_t *rw,
    const ds_world_view_t *world,
    ds_vehicle_state_t *player,
    const ds_vehicle_def_t *player_def,
    bool enabled,
    float dt
);

/* Returns 30 if pos is near/inside an active roadwork corridor, otherwise 0. */
uint16_t ds_roadworks_query_limit(const ds_roadworks_t *rw, ds_vec3_t pos);

#endif /* DRIVESIM_ENV_ROADWORKS_H */
