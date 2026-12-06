/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Global WGS84 / Slippy Map / local ENU geodesy */

#include "core/geo.h"
#include <math.h>

static const double DS_EARTH_RADIUS_M = 6378137.0;
static const double DS_MAX_MERCATOR_LAT = 85.05112877980659;

ds_geo_origin_t ds_geo_origin_make(ds_latlon_t origin) {
    double lat_rad = origin.lat * DS_DEG2RAD;
    /* WGS84 meridional and parallel meters per degree approximation. */
    double m_lat = 111132.92 - 559.82 * cos(2.0 * lat_rad) + 1.175 * cos(4.0 * lat_rad);
    double m_lon = 111412.84 * cos(lat_rad) - 93.5 * cos(3.0 * lat_rad);
    if (m_lon < 1.0) m_lon = 1.0;

    return (ds_geo_origin_t){
        .origin = origin,
        .meters_per_deg_lat = m_lat,
        .meters_per_deg_lon = m_lon,
    };
}

ds_vec3_t ds_geo_to_local(const ds_geo_origin_t *origin, ds_latlon_t ll, float elev_m) {
    double east_m = (ll.lon - origin->origin.lon) * origin->meters_per_deg_lon;
    double north_m = (ll.lat - origin->origin.lat) * origin->meters_per_deg_lat;
    return (ds_vec3_t){
        .x = (float)east_m,
        .y = elev_m,
        .z = (float)(-north_m),
    };
}

ds_latlon_t ds_local_to_geo(const ds_geo_origin_t *origin, ds_vec3_t pos) {
    double lon = origin->origin.lon + ((double)pos.x / origin->meters_per_deg_lon);
    double lat = origin->origin.lat + ((double)(-pos.z) / origin->meters_per_deg_lat);
    return (ds_latlon_t){.lat = lat, .lon = lon};
}

ds_tile_id_t ds_geo_to_tile(ds_latlon_t ll, uint8_t zoom) {
    double clamped_lat = ds_clampd(ll.lat, -DS_MAX_MERCATOR_LAT, DS_MAX_MERCATOR_LAT);
    double lat_rad = clamped_lat * DS_DEG2RAD;
    double n = ldexp(1.0, zoom);

    double xf = ((ll.lon + 180.0) / 360.0) * n;
    double yf = (1.0 - asinh(tan(lat_rad)) / DS_PI) * 0.5 * n;

    double max_idx = n - 1.0;
    uint32_t tx = (uint32_t)ds_clampd(floor(xf), 0.0, max_idx);
    uint32_t ty = (uint32_t)ds_clampd(floor(yf), 0.0, max_idx);

    return (ds_tile_id_t){.zoom = zoom, .x = tx, .y = ty};
}

static double ds_tile_y_to_lat(double y_frac, uint8_t zoom) {
    double n = ldexp(1.0, zoom);
    double merc = DS_PI * (1.0 - 2.0 * y_frac / n);
    return atan(sinh(merc)) * DS_RAD2DEG;
}

static double ds_tile_x_to_lon(double x_frac, uint8_t zoom) {
    double n = ldexp(1.0, zoom);
    return (x_frac / n) * 360.0 - 180.0;
}

ds_latlon_t ds_tile_center(ds_tile_id_t id) {
    return (ds_latlon_t){
        .lat = ds_tile_y_to_lat((double)id.y + 0.5, id.zoom),
        .lon = ds_tile_x_to_lon((double)id.x + 0.5, id.zoom),
    };
}

ds_geo_bounds_t ds_tile_bounds(ds_tile_id_t id) {
    return (ds_geo_bounds_t){
        .min_lat = ds_tile_y_to_lat((double)id.y + 1.0, id.zoom),
        .max_lat = ds_tile_y_to_lat((double)id.y, id.zoom),
        .min_lon = ds_tile_x_to_lon((double)id.x, id.zoom),
        .max_lon = ds_tile_x_to_lon((double)id.x + 1.0, id.zoom),
    };
}

double ds_geo_distance_m(ds_latlon_t a, ds_latlon_t b) {
    double lat1 = a.lat * DS_DEG2RAD;
    double lat2 = b.lat * DS_DEG2RAD;
    double dlat = (b.lat - a.lat) * DS_DEG2RAD;
    double dlon = (b.lon - a.lon) * DS_DEG2RAD;

    double s1 = sin(dlat * 0.5);
    double s2 = sin(dlon * 0.5);
    double h = s1 * s1 + cos(lat1) * cos(lat2) * s2 * s2;
    if (h > 1.0) h = 1.0;
    return 2.0 * DS_EARTH_RADIUS_M * asin(sqrt(h));
}

bool ds_geo_in_bounds(ds_latlon_t ll, ds_geo_bounds_t bounds) {
    return ll.lat >= bounds.min_lat && ll.lat <= bounds.max_lat &&
           ll.lon >= bounds.min_lon && ll.lon <= bounds.max_lon;
}
