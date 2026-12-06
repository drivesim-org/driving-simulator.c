/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Binary .dsmt v1 tile format & DEM unit tests */

#include "map/dsmt_format.h"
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
    ds_tile_free(&parsed);

    /* Corrupt payload -> CRC32 rejection. */
    bin[bin_len - 1] ^= 0xFFU;
    ds_tile_data_t bad = {};
    DS_CHECK(ds_tile_parse(bin, bin_len, &bad) == DS_ERR_FORMAT);
    ds_tile_free(&bad);
    free(bin);
}
