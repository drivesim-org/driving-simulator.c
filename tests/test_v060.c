/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — v0.6.0 Living Public Transit (PTST, Emissive LED Font & Offline Fallback) Tests */

#include "map/dsmt_format.h"
#include "render/led_font.h"
#include "rules/country_profile.h"
#include "traffic/transit.h"
#include "vehicle/vehicle_physics.h"
#include "test_harness.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint32_t add_str_to_pool(char *pool, uint32_t *len, const char *s) {
    uint32_t off = *len;
    size_t n = strlen(s) + 1U;
    memcpy(pool + off, s, n);
    *len += (uint32_t)n;
    return off;
}

static int count_lit_led_pixels(const uint8_t *rgba, int w, int h, int x0, int x1) {
    int lit = 0;
    if (x0 < 0) x0 = 0;
    if (x1 > w) x1 = w;
    for (int y = 0; y < h; ++y) {
        for (int x = x0; x < x1; ++x) {
            const uint8_t *p = &rgba[(y * w + x) * 4];
            /* Warm Mobitec/Lawo amber LED dot: high red + medium/high green, brighter than dark bezel. */
            if (p[0] > 170U && p[1] > 100U && p[0] > p[2] + 60U) {
                lit++;
            }
        }
    }
    return lit;
}

static void test_ptst_binary_roundtrip(void) {
    char str_pool[512];
    uint32_t str_len = 1U;
    str_pool[0] = '\0';

    uint32_t off_road_name = add_str_to_pool(str_pool, &str_len, "Friedrich-Ebert-Allee");
    uint32_t off_ref_tram = add_str_to_pool(str_pool, &str_len, "5");
    uint32_t off_dest_tram = add_str_to_pool(str_pool, &str_len, "Baunatal");
    uint32_t off_ref_bus = add_str_to_pool(str_pool, &str_len, "61");
    uint32_t off_dest_bus = add_str_to_pool(str_pool, &str_len, "Großenritte");
    uint32_t off_stop_tram = add_str_to_pool(str_pool, &str_len, "Baunatal Stadtmitte");
    uint32_t off_stop_bus = add_str_to_pool(str_pool, &str_len, "Großenritte Bahnhof");

    ds_dsmt_pt3_t road_pts[2] = {{-10.0f, 0.0f, -150.0f}, {-10.0f, 0.0f, 150.0f}};
    ds_dsmt_road_t road = {
        .osm_id = 1001ULL,
        .name_off = off_road_name,
        .ref_off = 0U,
        .first_pt = 0U,
        .pt_count = 2U,
        .road_class = DS_ROAD_SECONDARY,
        .surface = DS_SURF_ASPHALT,
        .lanes_fwd = 1U,
        .lanes_bwd = 1U,
        .speed_limit_kmh = 50U,
        .flags = DS_ROAD_FLAG_CURBS,
        .width_m = 7.0f,
    };

    ds_dsmt_pt3_t pt_pts[6] = {
        {14.0f, 0.0f, -120.0f},
        {14.0f, 0.0f, 0.0f},
        {14.0f, 0.0f, 120.0f},
        {-10.0f, 0.0f, -120.0f},
        {-10.0f, 0.0f, 0.0f},
        {-10.0f, 0.0f, 120.0f},
    };
    ds_dsmt_pt_route_t pt_routes[2] = {
        {
            .ref_off = off_ref_tram,
            .dest_off = off_dest_tram,
            .first_pt = 0U,
            .pt_count = 3U,
            .headway_s = 600U,
            .kind = DS_PT_TRAM,
            .flags = DS_PT_FLAG_DEDICATED_TRACK,
            .color_rgb = 0xE6B012U,
        },
        {
            .ref_off = off_ref_bus,
            .dest_off = off_dest_bus,
            .first_pt = 3U,
            .pt_count = 3U,
            .headway_s = 900U,
            .kind = DS_PT_BUS,
            .flags = DS_PT_FLAG_ONEWAY,
            .color_rgb = 0x0A7EC2U,
        },
    };
    ds_dsmt_pt_stop_t pt_stops[2] = {
        {
            .x = 16.5f, .y = 0.0f, .z = 20.0f, .yaw_rad = 0.0f,
            .name_off = off_stop_tram, .kind = DS_PT_TRAM, .flags = 1U,
        },
        {
            .x = -7.0f, .y = 0.0f, .z = 40.0f, .yaw_rad = 3.14159f,
            .name_off = off_stop_bus, .kind = DS_PT_BUS, .flags = 0U,
        },
    };

    ds_tile_data_t src = {};
    src.header.version = DSMT_FORMAT_VERSION;
    src.header.zoom = 15U;
    memcpy(src.header.country_iso, "DE", 3U);
    src.header.tile_x = 17240U;
    src.header.tile_y = 10870U;
    src.header.origin_lat = 51.2558;
    src.header.origin_lon = 9.4135;
    src.header.min_x = -200.0f;
    src.header.max_x = 200.0f;
    src.header.min_z = -200.0f;
    src.header.max_z = 200.0f;
    src.strings = str_pool;
    src.strings_len = str_len;
    src.roads = &road;
    src.road_count = 1U;
    src.road_pts = road_pts;
    src.road_pt_count = 2U;
    src.pt_routes = pt_routes;
    src.pt_route_count = 2U;
    src.pt_pts = pt_pts;
    src.pt_pt_count = 6U;
    src.pt_stops = pt_stops;
    src.pt_stop_count = 2U;

    uint8_t *blob = nullptr;
    size_t blob_len = 0U;
    DS_CHECK(ds_tile_serialize(&src, &blob, &blob_len) == DS_OK);
    DS_CHECK(blob != nullptr && blob_len > DSMT_HEADER_SIZE);

    ds_tile_data_t parsed = {};
    DS_CHECK(ds_tile_parse(blob, blob_len, &parsed) == DS_OK);
    DS_CHECK((parsed.header.flags & 2U) != 0U);
    DS_CHECK(parsed.pt_route_count == 2U);
    DS_CHECK(parsed.pt_pt_count == 6U);
    DS_CHECK(parsed.pt_stop_count == 2U);

    DS_CHECK(parsed.pt_routes[0].kind == DS_PT_TRAM);
    DS_CHECK((parsed.pt_routes[0].flags & DS_PT_FLAG_DEDICATED_TRACK) != 0U);
    DS_CHECK(parsed.pt_routes[0].headway_s == 600U);
    DS_CHECK(parsed.pt_routes[0].color_rgb == 0xE6B012U);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.pt_routes[0].ref_off), "5") == 0);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.pt_routes[0].dest_off), "Baunatal") == 0);

    DS_CHECK(parsed.pt_routes[1].kind == DS_PT_BUS);
    DS_CHECK((parsed.pt_routes[1].flags & DS_PT_FLAG_ONEWAY) != 0U);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.pt_routes[1].ref_off), "61") == 0);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.pt_routes[1].dest_off), "Großenritte") == 0);

    DS_CHECK(parsed.pt_stops[0].kind == DS_PT_TRAM && parsed.pt_stops[0].flags == 1U);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.pt_stops[0].name_off), "Baunatal Stadtmitte") == 0);
    DS_CHECK(parsed.pt_stops[1].kind == DS_PT_BUS && parsed.pt_stops[1].flags == 0U);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.pt_stops[1].name_off), "Großenritte Bahnhof") == 0);
    DS_CHECK_NEAR(parsed.pt_pts[0].x, 14.0f, 1e-4f);
    DS_CHECK_NEAR(parsed.pt_pts[5].z, 120.0f, 1e-4f);

    ds_tile_free(&parsed);
    free(blob);
}

static void test_led_matrix_rasterizer(void) {
    uint8_t front[DS_LED_FRONT_W * DS_LED_SLOT_H * 4];
    uint8_t rear[DS_LED_REAR_W * DS_LED_SLOT_H * 4];

    /* 1. Tram front LED: "5  Baunatal" — left box has route number, right zone has destination */
    ds_led_rasterize_front("5", "Baunatal", true, front, DS_LED_FRONT_W, DS_LED_SLOT_H);
    int left_lit = count_lit_led_pixels(front, DS_LED_FRONT_W, DS_LED_SLOT_H, 0, 84);
    int right_lit = count_lit_led_pixels(front, DS_LED_FRONT_W, DS_LED_SLOT_H, 84, DS_LED_FRONT_W);
    DS_CHECK(left_lit > 20);
    DS_CHECK(right_lit > 60);
    /* Top-left corner pixel must remain dark charcoal bezel/housing */
    DS_CHECK(front[0] < 40U && front[1] < 40U && front[2] < 40U && front[3] == 255U);

    /* 2. Bus front LED with German UTF-8 umlauts & sharp-s: "61  Großenritte" & "Königsplatz" */
    ds_led_rasterize_front("61", "Großenritte", false, front, DS_LED_FRONT_W, DS_LED_SLOT_H);
    int bus_left = count_lit_led_pixels(front, DS_LED_FRONT_W, DS_LED_SLOT_H, 0, 96);
    int bus_right = count_lit_led_pixels(front, DS_LED_FRONT_W, DS_LED_SLOT_H, 96, DS_LED_FRONT_W);
    DS_CHECK(bus_left > 35);
    DS_CHECK(bus_right > 80);

    ds_led_rasterize_front("51", "Königsplatz ÄÖÜß", false, front, DS_LED_FRONT_W, DS_LED_SLOT_H);
    DS_CHECK(count_lit_led_pixels(front, DS_LED_FRONT_W, DS_LED_SLOT_H, 96, DS_LED_FRONT_W) > 100);

    /* 3. Rear LED board: large centered route number "61" & "5" */
    ds_led_rasterize_rear("61", false, rear, DS_LED_REAR_W, DS_LED_SLOT_H);
    int rear_lit = count_lit_led_pixels(rear, DS_LED_REAR_W, DS_LED_SLOT_H, 10, DS_LED_REAR_W - 10);
    DS_CHECK(rear_lit > 50);
    DS_CHECK(rear[0] < 40U && rear[3] == 255U);

    ds_led_rasterize_rear("5", true, rear, DS_LED_REAR_W, DS_LED_SLOT_H);
    DS_CHECK(count_lit_led_pixels(rear, DS_LED_REAR_W, DS_LED_SLOT_H, 10, DS_LED_REAR_W - 10) > 25);
}

static void test_real_route_transit_and_offline_fallback(void) {
    char str_pool[512];
    uint32_t str_len = 1U;
    str_pool[0] = '\0';

    uint32_t off_st = add_str_to_pool(str_pool, &str_len, "Marktplatz");
    uint32_t off_r5 = add_str_to_pool(str_pool, &str_len, "5");
    uint32_t off_d5 = add_str_to_pool(str_pool, &str_len, "Baunatal");
    uint32_t off_r61 = add_str_to_pool(str_pool, &str_len, "61");
    uint32_t off_d61 = add_str_to_pool(str_pool, &str_len, "Großenritte");
    uint32_t off_stop_name = add_str_to_pool(str_pool, &str_len, "Baunatal Stadtmitte");

    ds_dsmt_pt3_t road_pts[2] = {{-12.0f, 0.0f, -150.0f}, {-12.0f, 0.0f, 150.0f}};
    ds_dsmt_road_t road = {
        .osm_id = 2001ULL,
        .name_off = off_st,
        .first_pt = 0U,
        .pt_count = 2U,
        .road_class = DS_ROAD_SECONDARY,
        .surface = DS_SURF_ASPHALT,
        .lanes_fwd = 1U,
        .lanes_bwd = 1U,
        .speed_limit_kmh = 50U,
        .width_m = 7.5f,
    };

    /* Dedicated tram track strictly along x = 18.0 m, bus route strictly along x = -12.0 m */
    ds_dsmt_pt3_t pt_pts[6] = {
        {18.0f, 0.0f, -130.0f},
        {18.0f, 0.0f, 0.0f},
        {18.0f, 0.0f, 130.0f},
        {-12.0f, 0.0f, -130.0f},
        {-12.0f, 0.0f, 0.0f},
        {-12.0f, 0.0f, 130.0f},
    };
    ds_dsmt_pt_route_t pt_routes[2] = {
        {
            .ref_off = off_r5, .dest_off = off_d5,
            .first_pt = 0U, .pt_count = 3U, .headway_s = 600U,
            .kind = DS_PT_TRAM, .flags = DS_PT_FLAG_DEDICATED_TRACK, .color_rgb = 0xE6B012U,
        },
        {
            .ref_off = off_r61, .dest_off = off_d61,
            .first_pt = 3U, .pt_count = 3U, .headway_s = 900U,
            .kind = DS_PT_BUS, .flags = 0U, .color_rgb = 0x0A7EC2U,
        },
    };
    ds_dsmt_pt_stop_t pt_stops[1] = {
        {
            .x = -10.5f, .y = 0.0f, .z = 25.0f, .yaw_rad = 0.0f,
            .name_off = off_stop_name, .kind = DS_PT_BUS, .flags = 1U,
        },
    };

    ds_tile_data_t tile = {};
    tile.header.version = DSMT_FORMAT_VERSION;
    tile.header.tile_x = 17240U;
    tile.header.tile_y = 10870U;
    tile.header.min_x = -200.0f;
    tile.header.max_x = 200.0f;
    tile.header.min_z = -200.0f;
    tile.header.max_z = 200.0f;
    tile.strings = str_pool;
    tile.strings_len = str_len;
    tile.roads = &road;
    tile.road_count = 1U;
    tile.road_pts = road_pts;
    tile.road_pt_count = 2U;
    tile.pt_routes = pt_routes;
    tile.pt_route_count = 2U;
    tile.pt_pts = pt_pts;
    tile.pt_pt_count = 6U;
    tile.pt_stops = pt_stops;
    tile.pt_stop_count = 1U;

    ds_world_tile_ref_t tref = {
        .tile = &tile,
        .offset = {0.0f, 0.0f, 0.0f},
        .scale = {1.0f, 1.0f, 1.0f},
        .tile_x = 17240U,
        .tile_y = 10870U,
    };
    ds_world_view_t world = {.tiles = &tref, .tile_count = 1U};

    ds_country_profile_t country = {};
    ds_country_profile_init_de(&country);
    ds_vehicle_state_t player = {};
    ds_vehicle_state_init(&player, (ds_vec3_t){-60.0f, 0.0f, 0.0f}, 0.0f);

    ds_transit_t tr = {};
    ds_transit_init(&tr, 0x12345678U);

    for (int f = 0; f < 40; ++f) {
        ds_transit_step(&tr, &world, &country, &player, true, false, (double)f * 0.05, 0.05f);
    }

    DS_CHECK(tr.real_routes_loaded);
    DS_CHECK(tr.active_count >= 2U);

    bool found_tram = false;
    bool found_bus = false;
    int bus_idx = -1;
    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        const ds_transit_veh_t *v = &tr.vehs[i];
        if (!v->active) continue;
        DS_CHECK(v->using_pt_route);
        DS_CHECK(v->line_ref[0] != '\0');
        DS_CHECK(v->destination[0] != '\0');
        if (v->kind == DS_TRANSIT_TRAM) {
            found_tram = true;
            DS_CHECK(strcmp(v->line_ref, "5") == 0);
            DS_CHECK(strcmp(v->destination, "Baunatal") == 0);
            /* Tram must ride strictly on its real railway=tram track centerline (x = 18.0 m)
             * and strictly on top of the steel rail heads (y = base_y + 0.238 m, never sunk!).
             */
            DS_CHECK_NEAR(v->pos.x, 18.0f, 0.25f);
            DS_CHECK_NEAR(v->pos.y, 0.238f, 0.005f);
        } else if (v->kind == DS_TRANSIT_BUS) {
            found_bus = true;
            bus_idx = i;
            DS_CHECK(strcmp(v->line_ref, "61") == 0);
            DS_CHECK(strcmp(v->destination, "Großenritte") == 0);
            /* Bus tires must sit cleanly on top of the secondary asphalt layer (+0.190 + 0.006 m). */
            DS_CHECK(v->pos.y >= 0.190f);
        }
    }
    DS_CHECK(found_tram);
    DS_CHECK(found_bus);

    /* Position bus just ahead of the real Haltestelle stop and step until it stops with StVO § 20 hazard lights! */
    if (bus_idx >= 0) {
        ds_transit_veh_t *bus = &tr.vehs[bus_idx];
        bus->seg_idx = 1U;
        bus->seg_t = 0.05f;
        bus->dir_sign = 1;
        bus->dist_since_stop_m = 80.0f;
        bus->at_stop = false;
        bus->hazard_on = false;
        bool stopped_at_haltestelle = false;
        for (int f = 0; f < 160; ++f) {
            ds_transit_step(&tr, &world, &country, &player, true, false, 10.0 + (double)f * 0.05, 0.05f);
            if (bus->at_stop && bus->hazard_on) {
                stopped_at_haltestelle = true;
                break;
            }
        }
        DS_CHECK(stopped_at_haltestelle);
        DS_CHECK(strcmp(bus->stop_name, "Baunatal Stadtmitte") == 0);

        /* Passing a stopped bus with flashing Warnblinker at 35 km/h triggers StVO § 20 violation! */
        player.pos = (ds_vec3_t){bus->pos.x + 2.8f, 0.0f, bus->pos.z};
        player.speed_mps = 35.0f / 3.6f;
        bus->player_passed_this_stop = false;
        ds_transit_step(&tr, &world, &country, &player, true, false, 30.0, 0.05f);
        DS_CHECK(tr.bus_hazard_pass_violation);
    }

    /* Offline legacy tile fallback: tile without PTST must still run buses cleanly with LED metadata! */
    ds_tile_data_t legacy = tile;
    legacy.pt_routes = nullptr;
    legacy.pt_route_count = 0U;
    legacy.pt_pts = nullptr;
    legacy.pt_pt_count = 0U;
    legacy.pt_stops = nullptr;
    legacy.pt_stop_count = 0U;
    ds_world_tile_ref_t lref = {
        .tile = &legacy,
        .offset = {0.0f, 0.0f, 0.0f},
        .scale = {1.0f, 1.0f, 1.0f},
        .tile_x = 17241U,
        .tile_y = 10870U,
    };
    ds_world_view_t lworld = {.tiles = &lref, .tile_count = 1U};
    ds_transit_t ltr = {};
    ds_transit_init(&ltr, 0x87654321U);
    player.pos = (ds_vec3_t){-60.0f, 0.0f, 0.0f};
    player.speed_mps = 0.0f;
    for (int f = 0; f < 25; ++f) {
        ds_transit_step(&ltr, &lworld, &country, &player, true, false, (double)f * 0.05, 0.05f);
    }
    DS_CHECK(!ltr.real_routes_loaded);
    DS_CHECK(ltr.active_count >= 1U);
    bool fallback_has_led = false;
    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        if (!ltr.vehs[i].active) continue;
        DS_CHECK(!ltr.vehs[i].using_pt_route);
        DS_CHECK(ltr.vehs[i].kind == DS_TRANSIT_BUS);
        DS_CHECK(ltr.vehs[i].line_ref[0] != '\0');
        DS_CHECK(ltr.vehs[i].destination[0] != '\0');
        fallback_has_led = true;
    }
    DS_CHECK(fallback_has_led);
}

static void test_v063_ptsh_timetable_and_dfi(void) {
    char str_pool[512];
    uint32_t str_len = 1U;
    str_pool[0] = '\0';

    uint32_t off_road = add_str_to_pool(str_pool, &str_len, "Marktplatz");
    uint32_t off_r5 = add_str_to_pool(str_pool, &str_len, "5");
    uint32_t off_d5 = add_str_to_pool(str_pool, &str_len, "Baunatal");
    uint32_t off_r61 = add_str_to_pool(str_pool, &str_len, "61");
    uint32_t off_d61 = add_str_to_pool(str_pool, &str_len, "Großenritte");
    uint32_t off_stop = add_str_to_pool(str_pool, &str_len, "Baunatal Stadtmitte");

    ds_dsmt_pt3_t road_pts[3] = {
        {-12.0f, 0.0f, -130.0f},
        {-12.0f, 1.5f, 0.0f},
        {-12.0f, 3.0f, 130.0f},
    };
    ds_dsmt_road_t road = {
        .osm_id = 3001ULL,
        .name_off = off_road,
        .first_pt = 0U,
        .pt_count = 3U,
        .road_class = DS_ROAD_SECONDARY,
        .surface = DS_SURF_ASPHALT,
        .lanes_fwd = 1U,
        .lanes_bwd = 1U,
        .speed_limit_kmh = 50U,
        .width_m = 7.2f,
    };

    ds_dsmt_pt3_t pt_pts[6] = {
        {18.0f, 0.0f, -130.0f},
        {18.0f, 1.2f, 0.0f},
        {18.0f, 2.4f, 130.0f},
        {-12.0f, 0.0f, -130.0f},
        {-12.0f, 1.5f, 0.0f},
        {-12.0f, 3.0f, 130.0f},
    };
    ds_dsmt_pt_route_t pt_routes[2] = {
        {
            .ref_off = off_r5, .dest_off = off_d5,
            .first_pt = 0U, .pt_count = 3U, .headway_s = 600U,
            .kind = DS_PT_TRAM, .flags = DS_PT_FLAG_DEDICATED_TRACK | DS_PT_FLAG_ONEWAY,
            .color_rgb = 0xE6B012U,
        },
        {
            .ref_off = off_r61, .dest_off = off_d61,
            .first_pt = 3U, .pt_count = 3U, .headway_s = 900U,
            .kind = DS_PT_BUS, .flags = DS_PT_FLAG_ONEWAY,
            .color_rgb = 0x0A7EC2U,
        },
    };
    ds_dsmt_pt_stop_t pt_stops[1] = {
        {
            .x = -10.2f, .y = 2.0f, .z = 45.0f, .yaw_rad = 0.0f,
            .name_off = off_stop, .kind = DS_PT_BUS, .flags = 1U,
        },
    };
    ds_dsmt_pt_sched_t pt_scheds[2] = {
        {
            .route_uid = 0x11110005U,
            .first_dep_s = 0U,
            .night_headway_s = 1200U,
            .start_time_s = 60U,
            .end_time_s = 120U,
            .total_time_s = 600U,
        },
        {
            .route_uid = 0x22220061U,
            .first_dep_s = 300U,
            .night_headway_s = 1800U,
            .start_time_s = 20U,
            .end_time_s = 90U,
            .total_time_s = 900U,
        },
    };
    ds_dsmt_pt_stop_dep_t pt_deps[1] = {
        {
            .stop_idx = 0U,
            .route_uid = 0x22220061U,
            .ref_off = off_r61,
            .dest_off = off_d61,
            .headway_s = 900U,
            .night_headway_s = 1800U,
            .arrival_phase_s = 365U,
            .kind = DS_PT_BUS,
            .flags = 0U,
        },
    };

    ds_tile_data_t src = {};
    src.header.version = DSMT_FORMAT_VERSION;
    src.header.flags = DSMT_FLAG_HVBG_TERRAIN;
    src.header.zoom = 15U;
    memcpy(src.header.country_iso, "DE", 3U);
    src.header.tile_x = 17242U;
    src.header.tile_y = 10870U;
    src.header.origin_lat = 51.2558;
    src.header.origin_lon = 9.4135;
    src.header.min_x = -200.0f;
    src.header.max_x = 200.0f;
    src.header.min_z = -200.0f;
    src.header.max_z = 200.0f;
    src.strings = str_pool;
    src.strings_len = str_len;
    src.roads = &road;
    src.road_count = 1U;
    src.road_pts = road_pts;
    src.road_pt_count = 3U;
    src.pt_routes = pt_routes;
    src.pt_route_count = 2U;
    src.pt_pts = pt_pts;
    src.pt_pt_count = 6U;
    src.pt_stops = pt_stops;
    src.pt_stop_count = 1U;
    src.pt_scheds = pt_scheds;
    src.pt_sched_count = 2U;
    src.pt_stop_deps = pt_deps;
    src.pt_stop_dep_count = 1U;

    /* 1. PTSH binary serialize / parse round-trip */
    uint8_t *blob = nullptr;
    size_t blob_len = 0U;
    DS_CHECK(ds_tile_serialize(&src, &blob, &blob_len) == DS_OK);
    ds_tile_data_t parsed = {};
    DS_CHECK(ds_tile_parse(blob, blob_len, &parsed) == DS_OK);
    DS_CHECK((parsed.header.flags & DSMT_FLAG_HAS_PTSH) != 0U);
    DS_CHECK(parsed.pt_sched_count == 2U);
    DS_CHECK(parsed.pt_stop_dep_count == 1U);
    DS_CHECK(parsed.pt_scheds[0].route_uid == 0x11110005U);
    DS_CHECK(parsed.pt_scheds[1].night_headway_s == 1800U);
    DS_CHECK(parsed.pt_stop_deps[0].stop_idx == 0U);
    DS_CHECK(parsed.pt_stop_deps[0].arrival_phase_s == 365U);
    DS_CHECK(strcmp(ds_tile_str(&parsed, parsed.pt_stop_deps[0].ref_off), "61") == 0);

    /* 2. Strictly timetable-driven transit spawning & time-of-day resync */
    ds_world_tile_ref_t tref = {
        .tile = &parsed,
        .offset = {0.0f, 0.0f, 0.0f},
        .scale = {1.0f, 1.0f, 1.0f},
        .tile_x = parsed.header.tile_x,
        .tile_y = parsed.header.tile_y,
    };
    ds_world_view_t world = {.tiles = &tref, .tile_count = 1U};
    ds_country_profile_t de = {};
    ds_country_profile_init_de(&de);
    ds_vehicle_state_t player = {};
    ds_vehicle_state_init(&player, (ds_vec3_t){-60.0f, 1.5f, 0.0f}, 0.0f);

    ds_transit_t tr = {};
    ds_transit_init(&tr, 0xCAFEBABEU);
    /* 09:01:25 -> Tram 5 trip t=85s in [60..120] spawns; Bus 61 trip t=685s outside [20..90] does NOT! */
    ds_transit_set_time_of_day(&tr, 9.0 * 3600.0 + 85.0);
    ds_transit_step(&tr, &world, &de, &player, true, false, 0.0, 0.05f);
    DS_CHECK(tr.schedule_loaded);
    DS_CHECK(tr.active_count == 1U);
    bool tram5_only = false;
    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        if (tr.vehs[i].active) {
            DS_CHECK(tr.vehs[i].kind == DS_TRANSIT_TRAM);
            DS_CHECK(strcmp(tr.vehs[i].line_ref, "5") == 0);
            tram5_only = true;
        }
    }
    DS_CHECK(tram5_only);

    /* Jump time-of-day to 09:05:45 -> Bus 61 trip t=45s in [20..90] spawns & Tram 5 clears! */
    ds_transit_set_time_of_day(&tr, 9.0 * 3600.0 + 345.0);
    ds_transit_step(&tr, &world, &de, &player, true, false, 1.0, 0.05f);
    DS_CHECK(tr.active_count == 1U);
    int bidx = -1;
    for (int i = 0; i < DS_MAX_TRANSIT; ++i) {
        if (tr.vehs[i].active) {
            DS_CHECK(tr.vehs[i].kind == DS_TRANSIT_BUS);
            DS_CHECK(strcmp(tr.vehs[i].line_ref, "61") == 0);
            bidx = i;
        }
    }
    DS_CHECK(bidx >= 0);

    /* 3. Smooth non-jumping motion check across sloped segments */
    if (bidx >= 0) {
        float prev_y = tr.vehs[bidx].pos.y;
        float prev_pitch = tr.vehs[bidx].pitch_rad;
        for (int f = 0; f < 25; ++f) {
            ds_transit_set_time_of_day(&tr, 9.0 * 3600.0 + 345.0 + (double)f * 0.05);
            ds_transit_step(&tr, &world, &de, &player, true, false, 1.0 + (double)f * 0.05, 0.05f);
            float dy = fabsf(tr.vehs[bidx].pos.y - prev_y);
            float dp = fabsf(tr.vehs[bidx].pitch_rad - prev_pitch);
            DS_CHECK(dy <= 0.065f);
            DS_CHECK(dp <= 0.06f);
            prev_y = tr.vehs[bidx].pos.y;
            prev_pitch = tr.vehs[bidx].pitch_rad;
        }

        /* 4. Live-synced Haltestelle electronic DFI departure board query */
        ds_dfi_board_t board = {};
        ds_transit_query_stop_dfi(&tr, &world, &parsed, 0U, &board);
        DS_CHECK(strcmp(board.stop_name, "Baunatal Stadtmitte") == 0);
        DS_CHECK(board.clock_hour == 9U && board.clock_min == 5U);
        DS_CHECK(board.row_count >= 1U);
        DS_CHECK(strcmp(board.rows[0].line_ref, "61") == 0);
        DS_CHECK(strcmp(board.rows[0].destination, "Großenritte") == 0);
        DS_CHECK(board.rows[0].live_tracked);
        DS_CHECK(board.rows[0].eta_min <= 2U);

        /* When Bus 61 is physically stopped at the Haltestelle, DFI shows 0 MIN (SOFORT)! */
        tr.vehs[bidx].pos = (ds_vec3_t){-10.2f, 2.0f, 45.0f};
        tr.vehs[bidx].at_stop = true;
        ds_transit_query_stop_dfi(&tr, &world, &parsed, 0U, &board);
        DS_CHECK(board.row_count >= 1U);
        DS_CHECK(board.rows[0].eta_min == 0U);
        DS_CHECK(board.rows[0].live_tracked);

        /* 5. Electronic DFI LED matrix rasterizer produces crisp lit text */
        uint8_t dfi_rgba[DS_DFI_SLOT_W * DS_DFI_SLOT_H * 4];
        ds_led_dfi_row_t lrows[2] = {
            {.line_ref = "61", .destination = "Großenritte", .eta_min = 0U, .is_tram = false, .live_tracked = true},
            {.line_ref = "5", .destination = "Baunatal", .eta_min = 8U, .is_tram = true, .live_tracked = false},
        };
        ds_led_rasterize_dfi("Baunatal Stadtmitte", 9U, 5U, lrows, 2, dfi_rgba, DS_DFI_SLOT_W, DS_DFI_SLOT_H);
        int lit_dfi = count_lit_led_pixels(dfi_rgba, DS_DFI_SLOT_W, DS_DFI_SLOT_H, 0, DS_DFI_SLOT_W);
        DS_CHECK(lit_dfi > 600);
        DS_CHECK(dfi_rgba[0] < 40U && dfi_rgba[3] == 255U);
    }

    ds_tile_free(&parsed);
    free(blob);
}

void test_v060_run(void) {
    test_ptst_binary_roundtrip();
    test_led_matrix_rasterizer();
    test_real_route_transit_and_offline_fallback();
    test_v063_ptsh_timetable_and_dfi();
}
