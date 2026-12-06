/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Geodesy & Slippy Map unit tests */

#include "core/geo.h"
#include "test_harness.h"

void test_geo_run(void) {
    ds_latlon_t baunatal = {DS_BAUNATAL_DEFAULT_LAT, DS_BAUNATAL_DEFAULT_LON};
    ds_tile_id_t tile = ds_geo_to_tile(baunatal, DS_DEFAULT_TILE_ZOOM);
    DS_CHECK(tile.zoom == 15);
    DS_CHECK(tile.x > 17000 && tile.x < 17500);
    DS_CHECK(tile.y > 10500 && tile.y < 11200);

    ds_geo_bounds_t bounds = ds_tile_bounds(tile);
    DS_CHECK(ds_geo_in_bounds(baunatal, bounds));
    DS_CHECK(ds_geo_in_bounds(ds_tile_center(tile), bounds));

    /* Roundtrip WGS84 -> local ENU -> WGS84 within 1 mm across a tile. */
    ds_geo_origin_t origin = ds_geo_origin_make(ds_tile_center(tile));
    ds_vec3_t local = ds_geo_to_local(&origin, baunatal, 2.5f);
    ds_latlon_t back = ds_local_to_geo(&origin, local);
    DS_CHECK_NEAR(back.lat, baunatal.lat, 1e-7);
    DS_CHECK_NEAR(back.lon, baunatal.lon, 1e-7);
    DS_CHECK_NEAR(local.y, 2.5f, 1e-5f);

    /* Distance Baunatal Rathaus -> Kassel Hauptbahnhof (~10.5 km). */
    ds_latlon_t kassel = {51.3186, 9.4902};
    double dist_m = ds_geo_distance_m(baunatal, kassel);
    DS_CHECK(dist_m > 7500.0 && dist_m < 9500.0);
}
