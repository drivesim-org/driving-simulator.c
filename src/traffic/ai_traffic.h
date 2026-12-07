/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Pure C23 AI Road Traffic Engine (IDM, StVO lights, priority & bridges) */

#ifndef DRIVESIM_TRAFFIC_AI_TRAFFIC_H
#define DRIVESIM_TRAFFIC_AI_TRAFFIC_H

#include "core/math3d.h"
#include "core/types.h"
#include "map/dsmt_format.h"
#include "rules/country_profile.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_physics.h"

#define DS_AI_MAX_VEHICLES 24

/* Portable view over currently loaded .dsmt tiles (shared by AI traffic, pedestrians & StVO engine). */
typedef struct {
    const ds_tile_data_t *tile;
    ds_vec3_t offset;
    ds_vec3_t scale;
    uint32_t tile_x;
    uint32_t tile_y;
} ds_world_tile_ref_t;

typedef struct {
    const ds_world_tile_ref_t *tiles;
    size_t tile_count;
} ds_world_view_t;

typedef enum : uint8_t {
    DS_AI_STYLE_HATCH = 0, /* Compact 5-door European hatchback */
    DS_AI_STYLE_SEDAN = 1, /* Sleek 3-box German sport sedan */
    DS_AI_STYLE_SUV = 2,   /* Elevated European crossover SUV */
    DS_AI_STYLE_VAN = 3,   /* High-roof delivery van / Transporter */
    DS_AI_STYLE_COUNT = 4,
} ds_ai_style_t;

typedef struct {
    bool active;
    ds_ai_style_t style;
    uint8_t color_idx;

    /* Current road polyline anchor (validated against tile_x/tile_y each frame) */
    uint32_t tile_x;
    uint32_t tile_y;
    uint32_t road_idx;
    uint32_t seg_idx;
    float seg_t; /* 0..1 along segment in travel direction */
    int8_t dir;  /* +1 along road_pts, -1 reverse (two-way roads only) */

    /* World ENU state */
    ds_vec3_t pos;
    float yaw_rad;
    float pitch_rad;
    float roll_rad;
    float speed_mps;
    float target_speed_mps;
    float wheel_roll_rad;
    float steer_rad;
    float length_m;
    float width_m;

    /* Dynamic lighting & turn intent */
    bool braking;
    bool blinker_left;
    bool blinker_right;
    bool headlights_on;
    float stuck_timer;
    float turn_timer;
} ds_ai_vehicle_t;

/* Lightweight pedestrian position hint so AI cars yield at zebra crossings. */
typedef struct {
    ds_vec3_t pos;
    bool crossing_active;
} ds_ai_ped_hint_t;

typedef struct {
    ds_ai_vehicle_t cars[DS_AI_MAX_VEHICLES];
    uint32_t active_count;
    uint32_t rng_state;
    float spawn_accum;
    bool player_collided_this_step;
    float nearest_ahead_gap_m;
    float nearest_ahead_speed_mps;
    bool priority_conflict_detected;
} ds_ai_traffic_t;

void ds_ai_traffic_init(ds_ai_traffic_t *tr, uint32_t seed);
void ds_ai_traffic_clear(ds_ai_traffic_t *tr);

/* Steps all AI vehicles along loaded .dsmt road/bridge networks with IDM spacing,
 * synchronized StVO traffic light stopping, zebra crossing yield, and smooth despawn/respawn.
 * density: 0 = Off, 1 = Low (3), 2 = Normal (5), 3 = Heavy (9).
 */
void ds_ai_traffic_step(
    ds_ai_traffic_t *tr,
    const ds_world_view_t *world,
    const ds_country_profile_t *country,
    const ds_vehicle_state_t *player,
    const ds_ai_ped_hint_t *ped_hints,
    size_t ped_hint_count,
    uint8_t density,
    bool night_headlights,
    double sim_time_s,
    float dt
);

/* Resolves physical contact between player vehicle and AI traffic cars so vehicles never ghost.
 * Returns true if a collision occurred this frame.
 */
bool ds_ai_traffic_collide_player(
    ds_ai_traffic_t *tr,
    ds_vehicle_state_t *player,
    const ds_vehicle_def_t *pdef
);

/* Returns RGB metallic paint color for palette index 0..9. */
ds_vec3_t ds_ai_palette_color(uint8_t color_idx);

#endif /* DRIVESIM_TRAFFIC_AI_TRAFFIC_H */
