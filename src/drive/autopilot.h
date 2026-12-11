/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Pure C23 Autonomous StVO Driver (Demo Drive & Auto-Tour, v0.8.0) */

#ifndef DRIVESIM_DRIVE_AUTOPILOT_H
#define DRIVESIM_DRIVE_AUTOPILOT_H

#include "core/geo.h"
#include "core/types.h"
#include "map/router.h"
#include "rules/country_profile.h"
#include "traffic/ai_traffic.h"
#include "traffic/pedestrians.h"
#include "traffic/transit.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_physics.h"

typedef enum : uint8_t {
    DS_AP_OFF = 0,
    DS_AP_CRUISING = 1,
    DS_AP_CURVE_SLOW = 2,
    DS_AP_RED_LIGHT = 3,
    DS_AP_TRAFFIC_AHEAD = 4,
    DS_AP_PEDESTRIAN = 5,
    DS_AP_TRANSIT_YIELD = 6,
    DS_AP_TURNING_LEFT = 7,
    DS_AP_TURNING_RIGHT = 8,
    DS_AP_ARRIVED = 9,
} ds_autopilot_reason_t;

typedef struct {
    bool active;
    bool continuous_demo;     /* When true (#2 Demo Drive), auto-chains scenic Baunatal-Kassel legs */
    uint8_t demo_waypoint_idx;
    ds_autopilot_reason_t reason;
    float target_speed_kmh;
    float smoothed_steer;
    float stuck_timer;
    float manual_override_grace_s;
    bool auto_blinker_left;
    bool auto_blinker_right;
    bool request_next_demo_leg;
} ds_autopilot_t;

void ds_autopilot_init(ds_autopilot_t *ap);
void ds_autopilot_start(ds_autopilot_t *ap, bool continuous_demo);
void ds_autopilot_stop(ds_autopilot_t *ap);

/* Returns true if raw player input indicates intentional manual takeover. */
bool ds_autopilot_detect_takeover(const ds_autopilot_t *ap, const ds_vehicle_input_t *manual_in);

/* Computes smooth, StVO-compliant vehicle controls (throttle, brake, steer, auto-blinkers)
 * following the active A* route polyline in the right-hand lane while obeying speed limits,
 * corners, synchronized StVO traffic lights, AI traffic, public transit (§ 20), and zebra crossings (§ 26).
 */
void ds_autopilot_compute(
    ds_autopilot_t *ap,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *vdef,
    const ds_route_t *route,
    const ds_geo_origin_t *world_origin,
    const ds_world_view_t *world,
    const ds_country_profile_t *country,
    const ds_ai_traffic_t *traffic,
    const ds_pedestrians_t *peds,
    const ds_transit_t *transit,
    uint16_t speed_limit_kmh,
    double sim_time_s,
    float dt,
    ds_vehicle_input_t *out_in
);

/* Returns the next scenic Baunatal-Kassel destination for endless Demo Drive mode. */
ds_latlon_t ds_autopilot_next_demo_target(ds_autopilot_t *ap, const char **out_label);

/* Human-readable enum code for HUD JSON serialization. */
const char *ds_autopilot_reason_code(ds_autopilot_reason_t r);

#endif /* DRIVESIM_DRIVE_AUTOPILOT_H */
