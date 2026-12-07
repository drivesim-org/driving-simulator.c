/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Binary .dsmt v1 tile format & DEM unit tests */

#include "map/dsmt_format.h"
#include "map/road_surface.h"
#include "test_harness.h"

#include <stdlib.h>
#include <string.h>

void test_dsmt_run(void) {
    static char pool[] = "\0Friedrich-Ebert-Allee\0DE:206\0Rathaus\0Aral Tankstelle";
    ds_dsmt_pt3_t rpts[3] = {
        {-20.0f, 1.0f, 0.0f},
        {0.0f, 2.0f, 0.0f},
        {25.0f, 3.0f, 5.0f},
    };
    ds_dsmt_road_t road = {
        .osm_id = 123456789ULL, .name_off = 1U, .ref_off = 0U,
        .first_pt = 0U, .pt_count = 3U,
        .road_class = DS_ROAD_SECONDARY, .surface = DS_SURF_ASPHALT,
        .lanes_fwd = 1U, .lanes_bwd = 1U, .speed_limit_kmh = 50U,
        .flags = DS_ROAD_FLAG_CURBS | DS_ROAD_FLAG_SIDEWALK_L | DS_ROAD_FLAG_SIDEWALK_R,
        .width_m = 6.5f,
    };
    ds_dsmt_pt2_t bpts[4] = {{10, 10}, {20, 10}, {20, 20}, {10, 20}};
    ds_dsmt_bldg_t bldg = {
        .first_pt = 0U, .pt_count = 4U, .base_y = 2.0f, .height_m = 11.5f,
        .levels = 3U, .roof_shape = DS_ROOF_GABLED, .color_rgb = 0xE6DAC3U, .name_off = 30U,
    };
    ds_dsmt_sign_t sign = {
        .x = 5.0f, .y = 2.0f, .z = 4.0f, .yaw_rad = 1.57f,
        .code_off = 23U, .kind = DS_SIGN_STOP,
    };
    ds_dsmt_tlight_t tl = {
        .x = 6.0f, .y = 2.0f, .z = -3.0f, .yaw_rad = 3.14f,
        .intersection_id = 42U, .phase_group = 1U, .signal_type = DS_TLIGHT_STANDARD_3,
    };
    ds_dsmt_xing_t xing = {
        .x = 0.0f, .y = 2.0f, .z = 0.0f, .yaw_rad = 0.5f, .width_m = 6.5f, .kind = DS_XING_ZEBRA,
    };

    /* 2x2 sloped DEM: rises +10m along +X (10% grade over 100m), flat along Z. */
    float dem_grid[4] = {0.0f, 10.0f, 0.0f, 10.0f};
    ds_dsmt_vegt_t vegt = {.x = 12.0f, .y = 3.0f, .z = -8.0f, .scale = 1.25f, .yaw_rad = 0.7f, .kind = DS_VEGT_CONIFER};
    ds_dsmt_prop_t prop = {.x = 4.0f, .y = 2.0f, .z = 1.0f, .yaw_rad = 0.2f, .kind = DS_PROP_LEITPFOSTEN};
    ds_dsmt_poi_t poi = {.x = -10.0f, .y = 1.5f, .z = 5.0f, .name_off = 38U, .category = DS_POI_FUEL};

    ds_tile_data_t src = {
        .header = {
            .version = DSMT_FORMAT_VERSION, .zoom = 15U, .country_iso = "DE",
            .tile_x = 17241U, .tile_y = 10917U,
            .origin_lat = 51.255815, .origin_lon = 9.413452,
            .min_x = -50.0f, .max_x = 50.0f, .min_z = -50.0f, .max_z = 50.0f,
        },
        .strings = pool, .strings_len = (uint32_t)sizeof(pool),
        .roads = &road, .road_count = 1U, .road_pts = rpts, .road_pt_count = 3U,
        .bldgs = &bldg, .bldg_count = 1U, .bldg_pts = bpts, .bldg_pt_count = 4U,
        .signs = &sign, .sign_count = 1U,
        .tlights = &tl, .tlight_count = 1U,
        .xings = &xing, .xing_count = 1U,
        .dem_w = 2U, .dem_h = 2U, .dem_heights = dem_grid,
        .vegts = &vegt, .vegt_count = 1U,
        .props = &prop, .prop_count = 1U,
        .pois = &poi, .poi_count = 1U,
    };

    uint8_t *bin = nullptr;
    size_t bin_len = 0;
    DS_CHECK(ds_tile_serialize(&src, &bin, &bin_len) == DS_OK);

    ds_tile_data_t parsed = {};
    DS_CHECK(ds_tile_parse(bin, bin_len, &parsed) == DS_OK);
    DS_CHECK(parsed.header.zoom == 15U);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.roads[0].name_off), "Friedrich-Ebert-Allee") == 0);
    DS_CHECK(parsed.dem_w == 2U && parsed.dem_h == 2U);
    DS_CHECK(parsed.vegt_count == 1U && parsed.vegts[0].kind == DS_VEGT_CONIFER);
    DS_CHECK(parsed.prop_count == 1U && parsed.props[0].kind == DS_PROP_LEITPFOSTEN);
    DS_CHECK(parsed.poi_count == 1U && parsed.pois[0].category == DS_POI_FUEL);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.pois[0].name_off), "Aral Tankstelle") == 0);

    /* Verify bilinear DEM elevation and 10% slope gradient (+0.10 along +X). */
    float dhdx = 0.0f, dhdz = 0.0f;
    float h_mid = ds_tile_sample_elev(&parsed, 0.0f, 0.0f, &dhdx, &dhdz);
    DS_CHECK_NEAR(h_mid, 5.0f, 1e-4f);
    DS_CHECK_NEAR(dhdx, 0.10f, 1e-4f);
    DS_CHECK_NEAR(dhdz, 0.0f, 1e-4f);

    /* Verify ground road surface is strictly above DEM everywhere on slope. */
    float road_y0 = ds_road_surface_eval(&parsed, &parsed.roads[0], parsed.road_pts[0], parsed.road_pts[1], 0.5f, -10.0f, 0.0f);
    float dem_y0 = ds_tile_sample_elev(&parsed, -10.0f, 0.0f, nullptr, nullptr);
    DS_CHECK(road_y0 > dem_y0 + 0.15f);
    ds_tile_free(&parsed);

    /* Multi-level overpass/underpass & smooth bridge abutment continuity test:
     * - Underpass road runs East-West at z=0 on sloped DEM (DEM at (0,0) = 5.0m)
     * - Bridge runs North-South at x=0 at deck y = 10.4m (+5.4m clearance above DEM)
     * - Ramp connects smoothly from z=-50 (DEM 5.0m) up to z=-20 abutment (10.4m)
     */
    ds_dsmt_pt3_t ml_pts[6] = {
        {-40.0f, 1.0f, 0.0f},  {40.0f, 9.0f, 0.0f},   /* Road 0: ground underpass */
        {0.0f, 10.4f, -20.0f}, {0.0f, 10.4f, 20.0f},  /* Road 1: elevated bridge */
        {0.0f, 5.0f, -50.0f},  {0.0f, 10.4f, -20.0f}, /* Road 2: approach ramp */
    };
    ds_dsmt_road_t ml_roads[3] = {
        {.osm_id = 10, .first_pt = 0, .pt_count = 2, .road_class = DS_ROAD_SECONDARY, .width_m = 7.0f},
        {.osm_id = 11, .first_pt = 2, .pt_count = 2, .road_class = DS_ROAD_PRIMARY, .flags = DS_ROAD_FLAG_BRIDGE, .width_m = 8.0f},
        {.osm_id = 12, .first_pt = 4, .pt_count = 2, .road_class = DS_ROAD_PRIMARY, .flags = DS_ROAD_FLAG_RAMP, .width_m = 8.0f},
    };
    ds_tile_data_t ml_tile = {
        .header = src.header,
        .roads = ml_roads, .road_count = 3U,
        .road_pts = ml_pts, .road_pt_count = 6U,
        .dem_w = 2U, .dem_h = 2U, .dem_heights = dem_grid,
    };

    /* Bridge deck must remain laterally level across sloped terrain beneath it! */
    float br_left = ds_road_surface_eval(&ml_tile, &ml_roads[1], ml_pts[2], ml_pts[3], 0.5f, -3.5f, 0.0f);
    float br_right = ds_road_surface_eval(&ml_tile, &ml_roads[1], ml_pts[2], ml_pts[3], 0.5f, 3.5f, 0.0f);
    DS_CHECK_NEAR(br_left, br_right, 1e-4f);
    DS_CHECK_NEAR(br_left, 10.4f + ds_road_layer_y(DS_ROAD_PRIMARY), 1e-4f);

    /* Ramp top meets bridge abutment with zero vertical discontinuity! */
    float ramp_top = ds_road_surface_eval(&ml_tile, &ml_roads[2], ml_pts[4], ml_pts[5], 1.0f, 0.0f, -20.0f);
    float bridge_start = ds_road_surface_eval(&ml_tile, &ml_roads[1], ml_pts[2], ml_pts[3], 0.0f, 0.0f, -20.0f);
    DS_CHECK_NEAR(ramp_top, bridge_start, 1e-4f);

    /* Driving UNDER bridge at (0,0) with ref_y = 5.2m stays on underpass street (~5.19m), NOT pulled up to bridge! */
    ds_surface_hit_t hit_under = {};
    ds_surface_query_tile_local(&ml_tile, 0.0f, 0.0f, 5.2f, true, &hit_under);
    DS_CHECK(hit_under.found && hit_under.on_road && !hit_under.on_bridge);
    DS_CHECK_NEAR(hit_under.y, 5.0f + ds_road_layer_y(DS_ROAD_SECONDARY), 0.02f);

    /* Driving ON TOP of bridge at (0,0) with ref_y = 10.6m stays on bridge deck (~10.6m)! */
    ds_surface_hit_t hit_over = {};
    ds_surface_query_tile_local(&ml_tile, 0.0f, 0.0f, 10.6f, true, &hit_over);
    DS_CHECK(hit_over.found && hit_over.on_road && hit_over.on_bridge);
    DS_CHECK_NEAR(hit_over.y, 10.4f + ds_road_layer_y(DS_ROAD_PRIMARY), 0.02f);

    /* Spawn/teleport without ref_y at (0,0) places vehicle cleanly ON TOP of the bridge! */
    ds_surface_hit_t hit_spawn = {};
    ds_surface_query_tile_local(&ml_tile, 0.0f, 0.0f, 0.0f, false, &hit_spawn);
    DS_CHECK(hit_spawn.found && hit_spawn.on_bridge);
    DS_CHECK_NEAR(hit_spawn.y, 10.4f + ds_road_layer_y(DS_ROAD_PRIMARY), 0.02f);

    /* Conformed v0.6.1 tile test: DSMT_FLAG_CONFORMED_DEM persists across binary round-trip and
     * ds_road_surface_eval() returns EXACT planar ds_lerpf(pa.y, pb.y, t) + layer with zero lateral
     * cross-slope distortion even over a 10% sideways DEM hillside!
     */
    ds_tile_data_t conf_src = ml_tile;
    conf_src.header.flags = DSMT_FLAG_CONFORMED_DEM;
    conf_src.strings = pool;
    conf_src.strings_len = (uint32_t)sizeof(pool);
    uint8_t *conf_bin = nullptr;
    size_t conf_len = 0;
    DS_CHECK(ds_tile_serialize(&conf_src, &conf_bin, &conf_len) == DS_OK);
    ds_tile_data_t conf_parsed = {};
    DS_CHECK(ds_tile_parse(conf_bin, conf_len, &conf_parsed) == DS_OK);
    DS_CHECK((conf_parsed.header.flags & DSMT_FLAG_CONFORMED_DEM) != 0U);
    float p_left = ds_road_surface_eval(&conf_parsed, &conf_parsed.roads[0], conf_parsed.road_pts[0], conf_parsed.road_pts[1], 0.25f, -20.0f, -3.5f);
    float p_right = ds_road_surface_eval(&conf_parsed, &conf_parsed.roads[0], conf_parsed.road_pts[0], conf_parsed.road_pts[1], 0.25f, -20.0f, 3.5f);
    DS_CHECK_NEAR(p_left, p_right, 1e-5f);
    DS_CHECK_NEAR(p_left, 3.0f + ds_road_layer_y(DS_ROAD_SECONDARY), 1e-5f);
    ds_tile_free(&conf_parsed);
    free(conf_bin);

    /* HVBG v0.6.2 tile test: DSMT_FLAG_HVBG_TERRAIN persists across round-trip, ds_tile_sample_elev()
     * matches exact WebGL2 triangle split (tx <= tz vs tx > tz), road_layer_y_tile stays strictly
     * inside [0.00..0.025m] on top of baked +0.08m vertices, and LoD2 roof ridge decimeters persist.
     */
    float saddle_dem[4] = {0.0f, 0.0f, 0.0f, 4.0f};
    ds_dsmt_bldg_t lod2_b = {
        .first_pt = 0U, .pt_count = 4U, .base_y = 0.0f, .height_m = 6.2f,
        .levels = 2U, .roof_shape = DS_ROOF_SHED, .bldg_type = 1U, .flags = 34U, /* 3.4m LoD2 ridge */
        .color_rgb = 0xEFE8DCU, .name_off = 30U,
    };
    ds_tile_data_t hvbg_src = ml_tile;
    hvbg_src.header.flags = DSMT_FLAG_CONFORMED_DEM | DSMT_FLAG_HVBG_TERRAIN;
    hvbg_src.dem_heights = saddle_dem;
    hvbg_src.bldgs = &lod2_b;
    hvbg_src.bldg_count = 1U;
    hvbg_src.bldg_pts = bpts;
    hvbg_src.bldg_pt_count = 4U;
    hvbg_src.strings = pool;
    hvbg_src.strings_len = (uint32_t)sizeof(pool);
    uint8_t *hvbg_bin = nullptr;
    size_t hvbg_len = 0;
    DS_CHECK(ds_tile_serialize(&hvbg_src, &hvbg_bin, &hvbg_len) == DS_OK);
    ds_tile_data_t hvbg_parsed = {};
    DS_CHECK(ds_tile_parse(hvbg_bin, hvbg_len, &hvbg_parsed) == DS_OK);
    DS_CHECK((hvbg_parsed.header.flags & DSMT_FLAG_HVBG_TERRAIN) != 0U);
    DS_CHECK(hvbg_parsed.bldg_count == 1U && hvbg_parsed.bldgs[0].roof_shape == DS_ROOF_SHED && hvbg_parsed.bldgs[0].flags == 34U);
    /* At (0,0) -> tx=0.5, tz=0.5 -> triangle (0,0)-(0,1)-(1,1) gives 0.5*h11 = 2.0m (whereas bilinear gives 1.0m)! */
    DS_CHECK_NEAR(ds_tile_sample_elev(&hvbg_parsed, 0.0f, 0.0f, nullptr, nullptr), 2.0f, 1e-4f);
    DS_CHECK_NEAR(ds_road_layer_y_tile(&hvbg_parsed, DS_ROAD_SECONDARY), 0.010f, 1e-5f);
    DS_CHECK_NEAR(ds_tram_rail_offset_y(&hvbg_parsed), 0.095f, 1e-5f);
    ds_tile_free(&hvbg_parsed);
    free(hvbg_bin);

    /* Corrupt payload -> CRC32 rejection. */
    bin[bin_len - 1] ^= 0xFFU;
    ds_tile_data_t bad = {};
    DS_CHECK(ds_tile_parse(bin, bin_len, &bad) == DS_ERR_FORMAT);
    ds_tile_free(&bad);
    free(bin);
}
