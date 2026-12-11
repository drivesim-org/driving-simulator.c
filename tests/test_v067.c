/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — v0.6.7 German City Style preset, DSMT median/cycleway/prop round-trip & daylight tests */

#include "core/sun.h"
#include "core/types.h"
#include "map/dsmt_format.h"
#include "render/city_style.h"
#include "test_harness.h"

#include <stdlib.h>
#include <string.h>

void test_v067_run(void) {
    /* 1. Version >= 0.6.7 check */
    DS_CHECK(DS_VERSION_STR[0] != '\0');
    DS_CHECK(DS_VERSION_MAJOR > 0 || DS_VERSION_MINOR > 6 || (DS_VERSION_MINOR == 6 && DS_VERSION_PATCH >= 7));

    /* 2. Reusable 'German City Style' preset lookup, activation & safe fallback */
    const ds_city_style_t *st = ds_city_style_preset("german-city");
    DS_CHECK(st != nullptr);
    DS_CHECK(strcmp(st->id, "german-city") == 0);
    DS_CHECK(strcmp(st->name, "German City Style") == 0);

    /* Fallback on unknown or null ID must still return valid 'german-city' preset */
    const ds_city_style_t *fb_null = ds_city_style_preset(nullptr);
    const ds_city_style_t *fb_unknown = ds_city_style_preset("nonexistent-city-style");
    DS_CHECK(fb_null == st);
    DS_CHECK(fb_unknown == st);

    DS_CHECK(ds_city_style_set_active("german-city") == true);
    DS_CHECK(ds_city_style_active() == st);
    DS_CHECK(ds_city_style_set_active("unknown-preset") == false);
    DS_CHECK(ds_city_style_active() == st);

    /* 3. Calibrated Baunatal road/sidewalk dimensions & natural atmosphere invariants */
    DS_CHECK(st->gutter_width_m > 0.20f && st->gutter_width_m < 0.60f);
    DS_CHECK(st->kerb_height_m > 0.08f && st->kerb_height_m < 0.18f);
    DS_CHECK(st->cycleway_width_m >= 1.2f && st->cycleway_width_m <= 2.2f);
    DS_CHECK(st->median_min_road_width_m >= 8.0f && st->median_min_road_width_m <= 10.0f);
    DS_CHECK(st->eave_overhang_m > 0.15f && st->eave_overhang_m < 0.60f);
    DS_CHECK(st->flat_parapet_height_m > 0.15f && st->flat_parapet_height_m < 0.80f);
    DS_CHECK(st->fog_density_low > 0.0f && st->fog_density_med > 0.0f && st->fog_density_high > 0.0f);
    DS_CHECK(st->aerial_desaturation > 0.10f && st->aerial_desaturation <= 0.60f);

    /* Sunlit German asphalt is weathered medium slate grey (not pitch black) */
    DS_CHECK(st->arterial_asphalt.x > 0.24f && st->arterial_asphalt.x < 0.42f);
    DS_CHECK(st->cycleway_red.x > st->cycleway_red.z + 0.15f);

    /* 4. Deterministic roof color selection across roof shapes & architectural types */
    ds_vec3_t flat_col = ds_city_style_roof_color(st, DS_ROOF_FLAT, DS_BLDG_COMMERCIAL, 42U);
    DS_CHECK_NEAR(flat_col.x, st->roof_flat_gravel.x, 1e-4f);
    DS_CHECK_NEAR(flat_col.y, st->roof_flat_gravel.y, 1e-4f);

    ds_vec3_t ind_col = ds_city_style_roof_color(st, DS_ROOF_GABLED, DS_BLDG_INDUSTRIAL, 7U);
    DS_CHECK_NEAR(ind_col.x, st->roof_anthracite_slate.x, 1e-4f);

    bool saw_clay = false;
    bool saw_anthracite = false;
    for (uint32_t h = 0; h < 20U; ++h) {
        ds_vec3_t rc = ds_city_style_roof_color(st, DS_ROOF_GABLED, DS_BLDG_RESIDENTIAL_PLASTER, h);
        if (rc.x > rc.z + 0.15f) saw_clay = true;
        if (rc.x < 0.30f && rc.z < 0.34f) saw_anthracite = true;
    }
    DS_CHECK(saw_clay && saw_anthracite);

    /* 5. Daytime sun computation tracks active city style palette smoothly */
    ds_utc_datetime_t noon = {2026, 6, 21, 11.0};
    ds_sun_state_t sun = ds_sun_compute(DS_TIME_DAYTIME_DEFAULT, (ds_latlon_t){51.2558, 9.4135}, noon, 13.0f);
    DS_CHECK(sun.daylight_factor > 0.95f);
    DS_CHECK_NEAR(sun.sky_zenith_color.x, st->day_sky_zenith.x, 0.04f);
    DS_CHECK_NEAR(sun.sky_horizon_color.z, st->day_sky_horizon.z, 0.04f);
    DS_CHECK(sun.ambient_color.z > 0.35f);

    /* 6. DSMT v1 backwards-compatible round-trip of v0.6.7 flags, Klinker building type & railing/bollard props */
    ds_tile_data_t src = {};
    src.header.version = DSMT_FORMAT_VERSION;
    src.header.flags = DSMT_FLAG_CONFORMED_DEM | DSMT_FLAG_HVBG_TERRAIN;
    src.header.zoom = 15;
    src.header.tile_x = 17240;
    src.header.tile_y = 10906;
    memcpy(src.header.country_iso, "DE", 2);
    src.header.origin_lat = 51.2558;
    src.header.origin_lon = 9.4135;
    src.header.min_x = -380.0f;
    src.header.max_x = 380.0f;
    src.header.min_z = -380.0f;
    src.header.max_z = 380.0f;

    ds_dsmt_pt3_t road_pts[2] = {{0.0f, 10.0f, -20.0f}, {0.0f, 10.0f, 20.0f}};
    ds_dsmt_road_t road = {
        .road_class = DS_ROAD_SECONDARY,
        .surface = DS_SURF_ASPHALT,
        .lanes_fwd = 2,
        .lanes_bwd = 2,
        .speed_limit_kmh = 50,
        .flags = DS_ROAD_FLAG_SIDEWALK_L | DS_ROAD_FLAG_SIDEWALK_R |
                 DS_ROAD_FLAG_MEDIAN | DS_ROAD_FLAG_CYCLEWAY_L | DS_ROAD_FLAG_CYCLEWAY_R,
        .width_m = 11.2f,
        .first_pt = 0,
        .pt_count = 2,
    };
    src.roads = &road;
    src.road_count = 1;
    src.road_pts = road_pts;
    src.road_pt_count = 2;

    ds_dsmt_pt2_t bldg_pts[4] = {{10.0f, 0.0f}, {22.0f, 0.0f}, {22.0f, 10.0f}, {10.0f, 10.0f}};
    ds_dsmt_bldg_t bldg = {
        .base_y = 10.0f,
        .height_m = 9.5f,
        .levels = 3,
        .roof_shape = DS_ROOF_GABLED,
        .bldg_type = DS_BLDG_RESIDENTIAL_KLINKER,
        .flags = 30U,
        .color_rgb = 0x9A5542U,
        .first_pt = 0,
        .pt_count = 4,
    };
    src.bldgs = &bldg;
    src.bldg_count = 1;
    src.bldg_pts = bldg_pts;
    src.bldg_pt_count = 4;

    ds_dsmt_prop_t props[2] = {
        {.x = 6.2f, .y = 10.0f, .z = -4.0f, .yaw_rad = 0.0f, .kind = DS_PROP_RAILING},
        {.x = -6.2f, .y = 10.0f, .z = 4.0f, .yaw_rad = 1.57f, .kind = DS_PROP_BOLLARD},
    };
    src.props = props;
    src.prop_count = 2;

    uint8_t *buf = nullptr;
    size_t len = 0;
    DS_CHECK(ds_tile_serialize(&src, &buf, &len) == DS_OK);
    DS_CHECK(buf != nullptr && len > DSMT_HEADER_SIZE);

    ds_tile_data_t dst = {};
    DS_CHECK(ds_tile_parse(buf, len, &dst) == DS_OK);
    DS_CHECK(dst.road_count == 1U);
    DS_CHECK((dst.roads[0].flags & DS_ROAD_FLAG_MEDIAN) != 0U);
    DS_CHECK((dst.roads[0].flags & DS_ROAD_FLAG_CYCLEWAY_L) != 0U);
    DS_CHECK((dst.roads[0].flags & DS_ROAD_FLAG_CYCLEWAY_R) != 0U);
    DS_CHECK(dst.bldg_count == 1U);
    DS_CHECK(dst.bldgs[0].bldg_type == DS_BLDG_RESIDENTIAL_KLINKER);
    DS_CHECK(dst.bldgs[0].color_rgb == 0x9A5542U);
    DS_CHECK(dst.prop_count == 2U);
    DS_CHECK(dst.props[0].kind == DS_PROP_RAILING);
    DS_CHECK(dst.props[1].kind == DS_PROP_BOLLARD);

    ds_tile_free(&dst);
    free(buf);
}
