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
#define DS_TRANSIT_ACTIVE_CAP 6
#define DS_DFI_MAX_ROWS 3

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
    uint32_t route_uid;     /* Stable route-direction ID from PTSH (or hash fallback) */
    uint32_t seg_idx;
    float seg_t;
    int8_t dir_sign;
    uint16_t headway_s;
    uint16_t night_headway_s;
    uint16_t first_dep_s;
    uint16_t start_time_s;  /* Scheduled travel time (s) at start of current tile route */
    uint16_t end_time_s;    /* Scheduled travel time (s) at end of current tile route */
    double trip_dep_tod_s;  /* Scheduled origin departure time-of-day (s) for timetable pacing */

    ds_vec3_t pos;
    float yaw_rad;
    float pitch_rad;
    float roll_rad;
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
    char line_ref[12];
    char destination[40];
    ds_pt_kind_t kind;
    uint16_t eta_min;       /* 0 => "SOFORT", 1..59 => "<N> MIN" */
    bool live_tracked;      /* True when synced to an approaching physical bus/tram */
} ds_dfi_row_t;

typedef struct {
    char stop_name[40];
    uint8_t clock_hour;
    uint8_t clock_min;
    uint8_t row_count;
    ds_dfi_row_t rows[DS_DFI_MAX_ROWS];
} ds_dfi_board_t;

typedef struct {
    ds_transit_veh_t vehs[DS_MAX_TRANSIT];
    uint8_t active_count;
    bool real_routes_loaded; /* True when loaded .dsmt tiles supply PTST routes */
    bool schedule_loaded;    /* True when loaded .dsmt tiles supply PTSH timetables */
    uint32_t rng_state;
    float blink_clock;

    /* Live/in-game local time-of-day (seconds since midnight, 0..86400) driving timetables & DFI boards */
    double day_time_s;
    double last_day_time_s;
    bool has_day_time;

    /* Per-step StVO § 20 & collision feedback */
    bool bus_hazard_pass_violation;
    bool bus_hazard_safe_pass;
    bool player_collided;
} ds_transit_t;

void ds_transit_init(ds_transit_t *tr, uint32_t seed);
void ds_transit_clear(ds_transit_t *tr);

/* Sets current local time-of-day in seconds since midnight [0, 86400) for timetable-driven
 * bus/tram spawning, pacing, and electronic stop DFI departure countdowns.
 */
void ds_transit_set_time_of_day(ds_transit_t *tr, double tod_s);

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

/* Computes live synchronized departure board rows (up to 3) for a specific Haltestelle stop,
 * combining baked PTSH NVV/KVG timetables with real-time approaching simulator vehicles.
 */
void ds_transit_query_stop_dfi(
    const ds_transit_t *tr,
    const ds_world_view_t *world,
    const ds_tile_data_t *tile,
    uint32_t stop_idx,
    ds_dfi_board_t *out
);

bool ds_transit_collide_player(
    ds_transit_t *tr,
    ds_vehicle_state_t *player,
    const ds_vehicle_def_t *player_def
);

#endif /* DRIVESIM_TRAFFIC_TRANSIT_H */
