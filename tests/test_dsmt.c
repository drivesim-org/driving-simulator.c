/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Binary .dsmt v1 tile format unit tests */

#include "map/dsmt_format.h"
#include "test_harness.h"

#include <stdlib.h>
#include <string.h>

void test_dsmt_run(void) {
    /* Construct a synthetic Baunatal tile with roads, building, sign, traffic light, crossing. */
    static char pool[] = "\0Friedrich-Ebert-Allee\0DE:206\0Rathaus";
    ds_dsmt_pt3_t rpts[3] = {
        {-20.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f},
        {25.0f, 0.0f, 5.0f},
    };
    ds_dsmt_road_t road = {
        .osm_id = 123456789ULL,
        .name_off = 1U,
        .ref_off = 0U,
        .first_pt = 0U,
        .pt_count = 3U,
        .road_class = DS_ROAD_SECONDARY,
        .surface = DS_SURF_ASPHALT,
        .lanes_fwd = 1U,
        .lanes_bwd = 1U,
        .speed_limit_kmh = 50U,
        .flags = DS_ROAD_FLAG_CURBS | DS_ROAD_FLAG_SIDEWALK_L | DS_ROAD_FLAG_SIDEWALK_R,
        .width_m = 6.5f,
    };
    ds_dsmt_pt2_t bpts[4] = {
        {10.0f, 10.0f},
        {20.0f, 10.0f},
        {20.0f, 20.0f},
        {10.0f, 20.0f},
    };
    ds_dsmt_bldg_t bldg = {
        .first_pt = 0U,
        .pt_count = 4U,
        .base_y = 0.0f,
        .height_m = 11.5f,
        .levels = 3U,
        .roof_shape = DS_ROOF_GABLED,
        .bldg_type = 0U,
        .color_rgb = 0xE6DAC3U,
        .name_off = 30U,
    };
    ds_dsmt_sign_t sign = {
        .x = 5.0f,
        .y = 0.0f,
        .z = 4.0f,
        .yaw_rad = 1.57f,
        .code_off = 23U,
        .param = 0,
        .kind = DS_SIGN_STOP,
        .flags = 0U,
    };
    ds_dsmt_tlight_t tl = {
        .x = 6.0f,
        .y = 0.0f,
        .z = -3.0f,
        .yaw_rad = 3.14f,
        .intersection_id = 42U,
        .phase_group = 1U,
        .signal_type = DS_TLIGHT_STANDARD_3,
    };
    ds_dsmt_xing_t xing = {
        .x = 0.0f,
        .y = 0.0f,
        .z = 0.0f,
        .yaw_rad = 0.5f,
        .width_m = 6.5f,
        .kind = DS_XING_ZEBRA,
    };

    ds_tile_data_t src = {
        .header = {
            .version = DSMT_FORMAT_VERSION,
            .flags = 0U,
            .zoom = 15U,
            .country_iso = "DE",
            .tile_x = 17241U,
            .tile_y = 10917U,
            .origin_lat = 51.258180,
            .origin_lon = 9.419350,
            .min_x = -383.0f,
            .max_x = 383.0f,
            .min_z = -383.0f,
            .max_z = 383.0f,
        },
        .strings = pool,
        .strings_len = (uint32_t)sizeof(pool),
        .roads = &road,
        .road_count = 1U,
        .road_pts = rpts,
        .road_pt_count = 3U,
        .bldgs = &bldg,
        .bldg_count = 1U,
        .bldg_pts = bpts,
        .bldg_pt_count = 4U,
        .signs = &sign,
        .sign_count = 1U,
        .tlights = &tl,
        .tlight_count = 1U,
        .xings = &xing,
        .xing_count = 1U,
    };

    uint8_t *bin = nullptr;
    size_t bin_len = 0;
    DS_CHECK(ds_tile_serialize(&src, &bin, &bin_len) == DS_OK);
    DS_CHECK(bin != nullptr && bin_len > DSMT_HEADER_SIZE);

    /* Round-trip parse verification. */
    ds_tile_data_t parsed = {};
    DS_CHECK(ds_tile_parse(bin, bin_len, &parsed) == DS_OK);
    DS_CHECK(parsed.header.zoom == 15U);
    DS_CHECK(parsed.header.tile_x == 17241U);
    DS_CHECK(parsed.header.tile_y == 10917U);
    DS_CHECK(strcmp(parsed.header.country_iso, "DE") == 0);
    DS_CHECK_NEAR(parsed.header.origin_lat, 51.258180, 1e-7);
    DS_CHECK(parsed.road_count == 1U);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.roads[0].name_off), "Friedrich-Ebert-Allee") == 0);
    DS_CHECK(parsed.roads[0].speed_limit_kmh == 50U);
    DS_CHECK(parsed.bldg_count == 1U);
    DS_CHECK(parsed.bldgs[0].roof_shape == DS_ROOF_GABLED);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.bldgs[0].name_off), "Rathaus") == 0);
    DS_CHECK(parsed.sign_count == 1U);
    DS_CHECK(parsed.signs[0].kind == DS_SIGN_STOP);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.signs[0].code_off), "DE:206") == 0);
    DS_CHECK(parsed.tlight_count == 1U);
    DS_CHECK(parsed.tlights[0].intersection_id == 42U);
    DS_CHECK(parsed.xing_count == 1U);
    DS_CHECK(parsed.xings[0].kind == DS_XING_ZEBRA);
    ds_tile_free(&parsed);

    /* Corrupt a payload byte -> CRC32 must reject. */
    bin[bin_len - 1] ^= 0xFFU;
    ds_tile_data_t bad = {};
    DS_CHECK(ds_tile_parse(bin, bin_len, &bad) == DS_ERR_FORMAT);
    ds_tile_free(&bad);

    free(bin);
}
