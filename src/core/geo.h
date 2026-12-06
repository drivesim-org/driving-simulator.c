/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Global WGS84 / Slippy Map / local ENU geodesy */

#ifndef DRIVESIM_CORE_GEO_H
#define DRIVESIM_CORE_GEO_H

#include "core/math3d.h"
#include "core/types.h"

/* Default simulation tile zoom level (z = 15 -> ~766m tiles at Baunatal). */
#define DS_DEFAULT_TILE_ZOOM 15U

/* Default fallback spawn: Friedrich-Ebert-Allee, 34225 Baunatal (Rathaus / Marktplatz). */
#define DS_BAUNATAL_DEFAULT_LAT 51.255815
#define DS_BAUNATAL_DEFAULT_LON 9.413452

typedef struct {
    double lat;
    double lon;
} ds_latlon_t;

typedef struct {
    uint8_t zoom;
    uint32_t x;
    uint32_t y;
} ds_tile_id_t;

typedef struct {
    double min_lat;
    double max_lat;
    double min_lon;
    double max_lon;
} ds_geo_bounds_t;

/* Local tangent-plane projection anchored at a floating WGS84 origin.
 * Coordinate system matches OpenGL right-handed convention:
 *   +X = East (meters)
 *   +Y = Up   (meters)
 *   -Z = North (meters)  =>  +Z = South
 */
typedef struct {
    ds_latlon_t origin;
    double meters_per_deg_lat;
    double meters_per_deg_lon;
} ds_geo_origin_t;

ds_geo_origin_t ds_geo_origin_make(ds_latlon_t origin);
ds_vec3_t ds_geo_to_local(const ds_geo_origin_t *origin, ds_latlon_t ll, float elev_m);
ds_latlon_t ds_local_to_geo(const ds_geo_origin_t *origin, ds_vec3_t pos);

ds_tile_id_t ds_geo_to_tile(ds_latlon_t ll, uint8_t zoom);
ds_latlon_t ds_tile_center(ds_tile_id_t id);
ds_geo_bounds_t ds_tile_bounds(ds_tile_id_t id);

double ds_geo_distance_m(ds_latlon_t a, ds_latlon_t b);
bool ds_geo_in_bounds(ds_latlon_t ll, ds_geo_bounds_t bounds);

#endif /* DRIVESIM_CORE_GEO_H */
