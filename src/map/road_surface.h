/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Unified road/bridge surface elevation & 4-wheel contact query (pure C23)
 *
 * Shared directly between 3D mesh generation (road_mesh.c), vehicle physics (app.c),
 * Snap-to-Road / teleporting, route ribbon draping, and native C23 unit tests so rendered
 * road/bridge geometry and vehicle tire contact always agree to millimeter accuracy.
 */

#ifndef DRIVESIM_MAP_ROAD_SURFACE_H
#define DRIVESIM_MAP_ROAD_SURFACE_H

#include "core/math3d.h"
#include "core/types.h"
#include "map/dsmt_format.h"

typedef struct {
    bool found;
    bool on_road;
    bool on_bridge;
    float y;
    float road_edge_dist; /* <= 0 inside carriageway, > 0 on curb/shoulder margin */
    float vert_err;       /* |y - ref_y| when has_ref_y is true */
    uint16_t flags;
    ds_road_class_t road_class;
} ds_surface_hit_t;

typedef struct {
    float ground_y;
    float slope_fwd;   /* dh / d(forward) : >0 uphill */
    float slope_right; /* dh / d(right)   : >0 right wheels higher */
    bool on_road;
    bool on_bridge;
} ds_chassis_sample_t;

/* Small vertical tire-bottom clearance (6mm) above mathematical asphalt plane so GLB tire
 * meshes (whose bottom verts sit ~1.5-1.9mm below y=0) never clip into the road surface.
 */
#define DS_TIRE_SURFACE_BIAS_M 0.006f

/* Canonical vertical road layering offset above terrain/deck baseline by road importance (legacy tiles). */
float ds_road_layer_y(ds_road_class_t rc);

/* Tile-aware road layering offset:
 * - On DSMT_FLAG_HVBG_TERRAIN tiles (v0.6.2+), ground roads already bake +0.08m into stored vertex Y,
 *   so only a tiny 0.000..0.025m class priority offset is added to prevent intersection Z-fighting.
 * - On legacy tiles, returns ds_road_layer_y(rc) (0.14..0.22m).
 */
float ds_road_layer_y_tile(const ds_tile_data_t *tile, ds_road_class_t rc);

/* Exact top-of-rail vertical offset above stored PTST polyline Y matching emit_tram_track(). */
float ds_tram_rail_offset_y(const ds_tile_data_t *tile);

/* Evaluates the exact height of road segment (pa -> pb) at parameter t in [0..1]
 * and tile-local coordinates (lx, lz).
 * - On DSMT_FLAG_CONFORMED_DEM / DSMT_FLAG_HVBG_TERRAIN tiles, returns exact planar
 *   ds_lerpf(pa.y, pb.y, t) + ds_road_layer_y_tile(tile, road->road_class) so rendered
 *   road quads and vehicle tire physics agree to 0.000mm across all roads/bridges.
 * - On legacy tiles, preserves backward-compatible DEM draping.
 */
float ds_road_surface_eval(
    const ds_tile_data_t *tile,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pa,
    ds_dsmt_pt3_t pb,
    float t,
    float lx,
    float lz
);

/* Returns true when segment (pa -> pb) is structurally elevated above DEM (bridge or ramp). */
bool ds_road_seg_is_elevated(
    const ds_tile_data_t *tile,
    const ds_dsmt_road_t *road,
    ds_dsmt_pt3_t pa,
    ds_dsmt_pt3_t pb,
    float *out_mid_clearance
);

/* Queries all road & bridge surfaces in a single tile at tile-local (lx, lz) and updates
 * `best` using multi-level disambiguation around `ref_y` (when `has_ref_y` is true).
 */
void ds_surface_query_tile_local(
    const ds_tile_data_t *tile,
    float lx,
    float lz,
    float ref_y,
    bool has_ref_y,
    ds_surface_hit_t *best
);

/* Computes chassis ground elevation, longitudinal grade, and lateral roll slope from
 * 4 wheel contact heights (FL, FR, RL, RR) + center height, guarding against single-wheel
 * cliff/bridge-edge outliers.
 */
ds_chassis_sample_t ds_chassis_from_wheels(
    float y_fl,
    float y_fr,
    float y_rl,
    float y_rr,
    float y_center,
    float wheelbase_m,
    float track_m,
    bool center_on_road,
    bool center_on_bridge
);

#endif /* DRIVESIM_MAP_ROAD_SURFACE_H */
