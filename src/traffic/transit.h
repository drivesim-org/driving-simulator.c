/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Real OSM/GTFS Public Transit Simulation (NVV Bus & KVG Tram, StVO § 20) */

#ifndef DRIVESIM_TRAFFIC_TRANSIT_H
#define DRIVESIM_TRAFFIC_TRANSIT_H

#include "core/math3d.h"
#include "core/types.h"
#include "rules/country_profile.h"
#include "traffic/ai_traffic.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_physics.h"

#define DS_MAX_TRANSIT 10

typedef enum : uint8_t {
    DS_TRANSIT_BUS = 0,  /* NVV Stadtbus (blue/white, 12 m, real bus routes & StVO § 20 Warnblinker) */
    DS_TRANSIT_TRAM = 1, /* KVG Kassel Tram (yellow/slate, 16 m, strictly on railway=tram tracks) */
} ds_transit_kind_t;

typedef struct {
    bool active;
    ds_transit_kind_t kind;
    char line_ref[12];      /* Raw route number for LED boards: "5", "51", "61", "62" */
    char destination[40];   /* Real OSM/GTFS headsign for front LED: "Baunatal", "Großenritte" */
    char line_code[16];     /* Human-readable map badge: "Tram 5", "Bus 61" */
    char stop_name[40];     /* Current/last real Haltestelle name */
    uint32_t line_color_rgb;

    bool using_pt_route;    /* True when following a real .dsmt PTST route polyline */
    uint32_t tile_x;
    uint32_t tile_y;
    uint32_t road_idx;      /* Fallback ROAD index when !using_pt_route */
    uint32_t pt_route_idx;  /* Real PTST route index when using_pt_route */
    uint32_t seg_idx;
    float seg_t;
    int8_t dir_sign;
    uint16_t headway_s;

    ds_vec3_t pos;
    float yaw_rad;
    float pitch_rad;
    float speed_mps;
    float length_m;
    float width_m;
    float wheel_roll_rad;

    bool at_stop;           /* Stopped at real Haltestelle with passengers boarding */
    float stop_timer_s;     /* Remaining dwell seconds */
    float dist_since_stop_m;
    bool hazard_on;         /* Flashing Warnblinker at stop (triggers StVO § 20 walking speed!) */
    bool hazard_blink_lit;
    bool brake_lights;
    bool headlights;
    bool player_passed_this_stop; /* Prevents duplicate StVO § 20 alerts per stop */
} ds_transit_veh_t;

typedef struct {
    ds_transit_veh_t vehs[DS_MAX_TRANSIT];
    uint8_t active_count;
    bool real_routes_loaded; /* True when loaded .dsmt tiles supply PTST routes */
    uint32_t rng_state;
    float blink_clock;

    /* Per-step StVO § 20 & collision feedback */
    bool bus_hazard_pass_violation;
    bool bus_hazard_safe_pass;
    bool player_collided;
} ds_transit_t;

void ds_transit_init(ds_transit_t *tr, uint32_t seed);
void ds_transit_clear(ds_transit_t *tr);

void ds_transit_step(
    ds_transit_t *tr,
    const ds_world_view_t *world,
    const ds_country_profile_t *country,
    const ds_vehicle_state_t *player,
    bool enabled,
    bool force_headlights,
    double sim_time_s,
    float dt
);

bool ds_transit_collide_player(
    ds_transit_t *tr,
    ds_vehicle_state_t *player,
    const ds_vehicle_def_t *player_def
);

#endif /* DRIVESIM_TRAFFIC_TRANSIT_H */
