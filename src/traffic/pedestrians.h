/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Pure C23 Pedestrians, Zebra Crossers & Urban Cyclists */

#ifndef DRIVESIM_TRAFFIC_PEDESTRIANS_H
#define DRIVESIM_TRAFFIC_PEDESTRIANS_H

#include "core/math3d.h"
#include "core/types.h"
#include "rules/country_profile.h"
#include "traffic/ai_traffic.h"
#include "vehicle/vehicle_physics.h"

#define DS_PED_MAX_AGENTS 28

typedef enum : uint8_t {
    DS_PED_SIDEWALK = 0,  /* Walking along urban sidewalk */
    DS_PED_CROSSWALK = 1, /* Crossing road on zebra crossing (StVO § 26) */
    DS_PED_CYCLIST = 2,   /* Riding bicycle along right road edge (StVO § 5 Abs. 4 1.5m clearance) */
} ds_ped_role_t;

typedef struct {
    bool active;
    ds_ped_role_t role;
    uint8_t jacket_idx;

    /* Anchored road or crossing */
    uint32_t tile_x;
    uint32_t tile_y;
    uint32_t road_idx;
    uint32_t seg_idx;
    float seg_t;
    int8_t dir;
    int8_t side_sign; /* -1 left sidewalk, +1 right sidewalk */

    /* Crosswalk endpoints in world coordinates */
    ds_vec3_t cross_a;
    ds_vec3_t cross_b;
    float cross_t;
    float wait_timer;
    bool crossing_active;

    /* Live world state */
    ds_vec3_t pos;
    float yaw_rad;
    float speed_mps;
    float phase_rad; /* Leg/arm walking swing or bicycle wheel rotation */
} ds_ped_agent_t;

typedef struct {
    ds_ped_agent_t agents[DS_PED_MAX_AGENTS];
    uint32_t active_count;
    uint32_t rng_state;
    float spawn_accum;

    /* StVO interaction flags computed each step for the Rules Engine */
    bool zebra_yield_violation;
    bool cyclist_too_close_violation;
    bool ped_collision_violation;
} ds_pedestrians_t;

void ds_pedestrians_init(ds_pedestrians_t *p, uint32_t seed);
void ds_pedestrians_clear(ds_pedestrians_t *p);

void ds_pedestrians_step(
    ds_pedestrians_t *p,
    const ds_world_view_t *world,
    const ds_country_profile_t *country,
    const ds_vehicle_state_t *player,
    uint8_t density,
    double sim_time_s,
    float dt
);

/* Extracts active crosswalk hints so AI cars yield smoothly to crossing pedestrians. */
size_t ds_pedestrians_collect_ai_hints(
    const ds_pedestrians_t *p,
    ds_ai_ped_hint_t *out_hints,
    size_t max_hints
);

/* Returns realistic European clothing RGB for jacket palette index 0..7. */
ds_vec3_t ds_ped_jacket_color(uint8_t idx);

#endif /* DRIVESIM_TRAFFIC_PEDESTRIANS_H */
