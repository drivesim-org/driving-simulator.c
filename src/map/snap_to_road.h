/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — GPS Snap-to-Road onto nearest drivable lane */

#ifndef DRIVESIM_MAP_SNAP_TO_ROAD_H
#define DRIVESIM_MAP_SNAP_TO_ROAD_H

#include "core/math3d.h"
#include "core/types.h"
#include "map/dsmt_format.h"
#include "rules/country_profile.h"

typedef struct {
    bool found;
    ds_vec3_t pos;
    float yaw_rad; /* Vehicle heading (+X East, -Z North; yaw=0 faces -Z) */
    float dist_m;
    uint16_t speed_limit_kmh;
    char street_name[64];
} ds_snap_result_t;

/* Searches a single tile (shifted by tile_world_offset) for the nearest drivable road lane
 * to query_pos and updates `best` if closer than best->dist_m (or !best->found).
 */
void ds_snap_query_tile(
    const ds_tile_data_t *tile,
    ds_vec3_t tile_world_offset,
    ds_vec3_t query_pos,
    const ds_country_profile_t *profile,
    ds_snap_result_t *best
);

void ds_snap_query_tile_scaled(
    const ds_tile_data_t *tile,
    ds_vec3_t tile_world_offset,
    ds_vec3_t tile_world_scale,
    ds_vec3_t query_pos,
    const ds_country_profile_t *profile,
    ds_snap_result_t *best
);

#endif /* DRIVESIM_MAP_SNAP_TO_ROAD_H */
