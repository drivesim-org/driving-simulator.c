/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — GPS Snap-to-Road onto nearest drivable lane */

#include "map/snap_to_road.h"

#include <math.h>
#include <string.h>

static bool ds_road_is_drivable(ds_road_class_t rc) {
    return rc >= DS_ROAD_MOTORWAY && rc <= DS_ROAD_SERVICE;
}

void ds_snap_query_tile_scaled(
    const ds_tile_data_t *tile,
    ds_vec3_t tile_world_offset,
    ds_vec3_t tile_world_scale,
    ds_vec3_t query_pos,
    const ds_country_profile_t *profile,
    ds_snap_result_t *best
) {
    if (tile == nullptr || best == nullptr) return;

    float sx = tile_world_scale.x > 0.01f ? tile_world_scale.x : 1.0f;
    float sz = tile_world_scale.z > 0.01f ? tile_world_scale.z : 1.0f;
    float drive_sign = (profile && profile->drive_side == DS_DRIVE_LEFT) ? -1.0f : 1.0f;

    for (uint32_t ri = 0; ri < tile->road_count; ++ri) {
        const ds_dsmt_road_t *r = &tile->roads[ri];
        if (!ds_road_is_drivable(r->road_class) || r->pt_count < 2U) continue;

        /* Prefer main/residential streets slightly over narrow service alleys when equidistant. */
        float class_penalty = (r->road_class == DS_ROAD_SERVICE) ? 4.0f : 0.0f;

        for (uint32_t pi = 0; pi + 1U < r->pt_count; ++pi) {
            ds_dsmt_pt3_t a = tile->road_pts[r->first_pt + pi];
            ds_dsmt_pt3_t b = tile->road_pts[r->first_pt + pi + 1U];

            float ax = a.x * sx + tile_world_offset.x;
            float az = a.z * sz + tile_world_offset.z;
            float bx = b.x * sx + tile_world_offset.x;
            float bz = b.z * sz + tile_world_offset.z;

            float dx = bx - ax;
            float dz = bz - az;
            float len_sq = dx * dx + dz * dz;
            if (len_sq < 0.01f) continue;

            float t = ((query_pos.x - ax) * dx + (query_pos.z - az) * dz) / len_sq;
            t = ds_clampf(t, 0.0f, 1.0f);

            float cx = ax + dx * t;
            float cz = az + dz * t;
            float dist = hypotf(query_pos.x - cx, query_pos.z - cz);
            float score = dist + class_penalty;

            if (!best->found || score < best->dist_m) {
                float len = sqrtf(len_sq);
                float ux = dx / len;
                float uz = dz / len;
                /* Right normal of forward vector (ux, uz) in (+X East, -Z North) plane is (-uz, ux). */
                float rx = -uz;
                float rz = ux;

                /* Offset from road centerline into the proper driving lane. */
                float lane_offset = 0.0f;
                if ((r->flags & DS_ROAD_FLAG_ONEWAY) == 0U && r->lanes_bwd > 0U) {
                    float total_lanes = (float)(r->lanes_fwd + r->lanes_bwd);
                    float lane_w = total_lanes > 0.0f ? (r->width_m / total_lanes) : 3.0f;
                    lane_offset = drive_sign * (0.5f * lane_w);
                }

                best->found = true;
                best->pos = (ds_vec3_t){
                    .x = cx + rx * lane_offset,
                    .y = 0.0f,
                    .z = cz + rz * lane_offset,
                };
                /* yaw = 0 faces -Z; rotate_y(yaw) maps (0,0,-1) to (-sin(yaw), 0, -cos(yaw)).
                 * Wait: check ds_mat4_rotate_y(rad):
                 *   col0=(c, 0, -s), col2=(s, 0, c) => R*(0,0,-1) = (-s, 0, -c).
                 * So forward vector (ux, uz) corresponds to yaw = atan2(-ux, -uz).
                 */
                best->yaw_rad = atan2f(-ux, -uz);
                best->dist_m = score;
                best->speed_limit_kmh = r->speed_limit_kmh;

                const char *sname = ds_tile_str(tile, r->name_off);
                if (sname != nullptr && sname[0] != '\0') {
                    size_t slen = strlen(sname);
                    if (slen >= sizeof(best->street_name)) slen = sizeof(best->street_name) - 1U;
                    memcpy(best->street_name, sname, slen);
                    best->street_name[slen] = '\0';
                } else {
                    best->street_name[0] = '\0';
                }
            }
        }
    }
}

void ds_snap_query_tile(
    const ds_tile_data_t *tile,
    ds_vec3_t tile_world_offset,
    ds_vec3_t query_pos,
    const ds_country_profile_t *profile,
    ds_snap_result_t *best
) {
    ds_snap_query_tile_scaled(tile, tile_world_offset, (ds_vec3_t){1.0f, 1.0f, 1.0f}, query_pos, profile, best);
}
