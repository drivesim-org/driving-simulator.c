/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — StVO Rules Engine, AI Traffic & Pedestrians unit tests */

#include "map/traffic_lights.h"
#include "rules/country_profile.h"
#include "rules/stvo_engine.h"
#include "test_harness.h"
#include "traffic/ai_traffic.h"
#include "traffic/pedestrians.h"

#include <string.h>

static void build_test_tile(
    ds_tile_data_t *tile,
    ds_dsmt_road_t *roads,
    ds_dsmt_pt3_t *pts,
    ds_dsmt_tlight_t *tlights,
    ds_dsmt_sign_t *signs,
    ds_dsmt_xing_t *xings
) {
    *tile = (ds_tile_data_t){};
    tile->header.min_x = -200.0f;
    tile->header.max_x = 200.0f;
    tile->header.min_z = -200.0f;
    tile->header.max_z = 200.0f;

    /* Road 0: Two-way main street running North along x=0 from z=+160 to z=-160 */
    pts[0] = (ds_dsmt_pt3_t){0.0f, 0.0f, 160.0f};
    pts[1] = (ds_dsmt_pt3_t){0.0f, 0.0f, -160.0f};
    roads[0] = (ds_dsmt_road_t){
        .first_pt = 0U,
        .pt_count = 2U,
        .road_class = DS_ROAD_PRIMARY,
        .lanes_fwd = 1U,
        .lanes_bwd = 1U,
        .speed_limit_kmh = 50U,
        .flags = DS_ROAD_FLAG_SIDEWALK_L | DS_ROAD_FLAG_SIDEWALK_R | DS_ROAD_FLAG_CURBS,
        .width_m = 7.0f,
    };

    /* Road 1: One-way street running North along x=40 from z=+120 to z=-120 */
    pts[2] = (ds_dsmt_pt3_t){40.0f, 0.0f, 120.0f};
    pts[3] = (ds_dsmt_pt3_t){40.0f, 0.0f, -120.0f};
    roads[1] = (ds_dsmt_road_t){
        .first_pt = 2U,
        .pt_count = 2U,
        .road_class = DS_ROAD_RESIDENTIAL,
        .lanes_fwd = 1U,
        .lanes_bwd = 0U,
        .speed_limit_kmh = 30U,
        .flags = DS_ROAD_FLAG_ONEWAY | DS_ROAD_FLAG_SIDEWALK_R,
        .width_m = 4.5f,
    };

    /* Traffic light at (3.5, 0, -40) facing South (yaw=PI => normal=(0,+1)) for northbound cars */
    tlights[0] = (ds_dsmt_tlight_t){
        .x = 3.5f,
        .y = 0.0f,
        .z = -40.0f,
        .yaw_rad = DS_PI_F,
        .intersection_id = 100U,
        .phase_group = 1U, /* Phase group 1 starts RED at t=0..23s! */
        .signal_type = DS_TLIGHT_STANDARD_3,
    };

    /* STOP sign (DE:206) at (3.5, 0, -90) facing South */
    signs[0] = (ds_dsmt_sign_t){
        .x = 3.5f,
        .y = 0.0f,
        .z = -90.0f,
        .yaw_rad = DS_PI_F,
        .kind = DS_SIGN_STOP,
    };

    /* Zebra crossing at (0, 0, 20) */
    xings[0] = (ds_dsmt_xing_t){
        .x = 0.0f,
        .y = 0.0f,
        .z = 20.0f,
        .yaw_rad = 0.0f,
        .width_m = 7.0f,
        .kind = DS_XING_ZEBRA,
    };

    tile->roads = roads;
    tile->road_count = 2U;
    tile->road_pts = pts;
    tile->road_pt_count = 4U;
    tile->tlights = tlights;
    tile->tlight_count = 1U;
    tile->signs = signs;
    tile->sign_count = 1U;
    tile->xings = xings;
    tile->xing_count = 1U;
}

void test_stvo_run(void) {
    ds_country_profile_t de = {};
    ds_country_profile_init_de(&de);

    /* 1. Verify all 12 StVO rules have valid non-empty localized titles, tips, law refs & URLs. */
    for (uint8_t r = 1U; r < DS_VIOL_RULE_COUNT; ++r) {
        DS_CHECK(strlen(ds_stvo_rule_law_ref((ds_stvo_rule_t)r)) >= 4U);
        DS_CHECK(strncmp(ds_stvo_rule_law_url((ds_stvo_rule_t)r), "https://www.gesetze-im-internet.de/stvo_2013/", 45U) == 0);
        DS_CHECK(ds_stvo_rule_penalty((ds_stvo_rule_t)r) >= 5U);
        for (uint8_t l = 0U; l < DS_LANG_COUNT; ++l) {
            DS_CHECK(strlen(ds_stvo_rule_title((ds_stvo_rule_t)r, (ds_lang_t)l)) > 5U);
            DS_CHECK(strlen(ds_stvo_rule_tip((ds_stvo_rule_t)r, (ds_lang_t)l)) > 15U);
        }
    }

    ds_tile_data_t tile = {};
    ds_dsmt_road_t roads[2];
    ds_dsmt_pt3_t pts[4];
    ds_dsmt_tlight_t tlights[1];
    ds_dsmt_sign_t signs[1];
    ds_dsmt_xing_t xings[1];
    build_test_tile(&tile, roads, pts, tlights, signs, xings);

    ds_world_tile_ref_t wref = {
        .tile = &tile,
        .offset = {0, 0, 0},
        .scale = {1, 1, 1},
        .tile_x = 1U,
        .tile_y = 1U,
    };
    ds_world_view_t world = {.tiles = &wref, .tile_count = 1U};

    /* 2. Speeding rule: driving 60 km/h in 50 zone for 2.2s triggers DS_VIOL_SPEED_MINOR. */
    {
        ds_stvo_engine_t eng = {};
        ds_stvo_init(&eng);
        ds_vehicle_state_t v = {};
        ds_vehicle_state_init(&v, (ds_vec3_t){1.75f, 0.0f, 100.0f}, 0.0f);
        v.speed_mps = 60.0f / 3.6f;

        for (int k = 0; k < 50; ++k) {
            ds_stvo_step(&eng, &world, &de, &v, nullptr, nullptr, 50U, "Teststraße", k * 0.05, 0.05f);
        }
        DS_CHECK(eng.total_violations >= 1U);
        DS_CHECK(eng.score == 95);
        DS_CHECK(eng.active_toast.rule == DS_VIOL_SPEED_MINOR);
        DS_CHECK(eng.toast_timer > 2.0f && eng.toast_timer <= 2.80f);
    }

    /* 3. Red light running rule (StVO § 37 Abs. 2) fails Practical Exam immediately. */
    {
        ds_stvo_engine_t eng = {};
        ds_stvo_start_exam(&eng);
        DS_CHECK(eng.exam_state == DS_EXAM_RUNNING);

        /* Find a simulation timestamp where intersection 100 phase_group 1 is strictly RED. */
        double t_red = 0.0;
        for (double ts = 0.0; ts < 60.0; ts += 0.5) {
            if (ds_traffic_light_aspect(&de, 100U, 1U, ts) == DS_SIGNAL_RED) {
                t_red = ts;
                break;
            }
        }
        DS_CHECK(ds_traffic_light_aspect(&de, 100U, 1U, t_red) == DS_SIGNAL_RED);

        ds_vehicle_state_t v = {};
        ds_vehicle_state_init(&v, (ds_vec3_t){1.75f, 0.0f, -31.0f}, 0.0f);
        v.speed_mps = 10.0f; /* 36 km/h northbound toward traffic light at z=-40 */
        for (int k = 0; k < 30; ++k) {
            v.pos.z -= v.speed_mps * 0.05f;
            ds_stvo_step(&eng, &world, &de, &v, nullptr, nullptr, 50U, "Ampelstraße", t_red, 0.05f);
        }
        DS_CHECK(eng.total_violations >= 1U);
        DS_CHECK(eng.active_toast.rule == DS_VIOL_RED_LIGHT);
        DS_CHECK(eng.exam_state == DS_EXAM_FAILED);
        DS_CHECK(eng.exam_fail_rule == DS_VIOL_RED_LIGHT);
    }

    /* 4. STOP sign rule (Anlage 2 StVO Z. 206): rolling through triggers violation, full stop succeeds. */
    {
        ds_stvo_engine_t eng = {};
        ds_stvo_init(&eng);
        ds_vehicle_state_t v = {};
        ds_vehicle_state_init(&v, (ds_vec3_t){1.75f, 0.0f, -82.0f}, 0.0f);
        v.speed_mps = 6.0f; /* Rolls past STOP at z=-90 without stopping */
        for (int k = 0; k < 45; ++k) {
            v.pos.z -= v.speed_mps * 0.05f;
            ds_stvo_step(&eng, &world, &de, &v, nullptr, nullptr, 50U, "Stoppstraße", k * 0.05, 0.05f);
        }
        DS_CHECK(eng.total_violations == 1U);
        DS_CHECK(eng.active_toast.rule == DS_VIOL_STOP_SIGN);

        /* Proper full stop (>= 0.6s at 0 m/s) earns good_habits with zero violations. */
        ds_stvo_reset_session(&eng);
        ds_vehicle_state_init(&v, (ds_vec3_t){1.75f, 0.0f, -84.0f}, 0.0f);
        v.speed_mps = 0.0f;
        for (int k = 0; k < 20; ++k) {
            ds_stvo_step(&eng, &world, &de, &v, nullptr, nullptr, 50U, "Stoppstraße", k * 0.05, 0.05f);
        }
        v.speed_mps = 5.0f;
        for (int k = 20; k < 60; ++k) {
            v.pos.z -= v.speed_mps * 0.05f;
            ds_stvo_step(&eng, &world, &de, &v, nullptr, nullptr, 50U, "Stoppstraße", k * 0.05, 0.05f);
        }
        DS_CHECK(eng.total_violations == 0U);
        DS_CHECK(eng.good_habits >= 1U);
    }

    /* 5. One-way wrong-way rule (Z. 220/267): driving South (yaw=PI) on Northbound oneway street. */
    {
        ds_stvo_engine_t eng = {};
        ds_stvo_init(&eng);
        ds_vehicle_state_t v = {};
        ds_vehicle_state_init(&v, (ds_vec3_t){40.0f, 0.0f, 0.0f}, DS_PI_F);
        v.speed_mps = 8.0f;
        for (int k = 0; k < 35; ++k) {
            ds_stvo_step(&eng, &world, &de, &v, nullptr, nullptr, 30U, "Einbahnstraße", k * 0.05, 0.05f);
        }
        DS_CHECK(eng.total_violations >= 1U);
        DS_CHECK(eng.active_toast.rule == DS_VIOL_WRONG_WAY);
    }

    /* 6. Turn signal enforcement (StVO § 9 Abs. 1): turning 70° left without blinker triggers DS_VIOL_NO_BLINKER. */
    {
        ds_stvo_engine_t eng = {};
        ds_stvo_init(&eng);
        ds_vehicle_state_t v = {};
        ds_vehicle_state_init(&v, (ds_vec3_t){1.75f, 0.0f, 100.0f}, 0.0f);
        v.speed_mps = 6.0f;
        v.steer_angle_rad = 0.35f;
        for (int k = 0; k < 30; ++k) {
            v.yaw_rad += 0.045f;
            ds_stvo_step(&eng, &world, &de, &v, nullptr, nullptr, 50U, "Abbiegestraße", k * 0.05, 0.05f);
        }
        DS_CHECK(eng.total_violations >= 1U);
        DS_CHECK(eng.active_toast.rule == DS_VIOL_NO_BLINKER);
    }

    /* 7. Practical Exam PASS check: driving cleanly >= 1200m at legal speed passes! */
    {
        ds_stvo_engine_t eng = {};
        ds_stvo_start_exam(&eng);
        ds_vehicle_state_t v = {};
        ds_vehicle_state_init(&v, (ds_vec3_t){1.75f, 0.0f, 140.0f}, 0.0f);
        v.speed_mps = 12.0f; /* 43.2 km/h in 50 zone */
        for (int k = 0; k < 2100 && eng.exam_state == DS_EXAM_RUNNING; ++k) {
            ds_stvo_step(&eng, nullptr, &de, &v, nullptr, nullptr, 50U, "Prüfungsstraße", k * 0.05, 0.05f);
        }
        DS_CHECK(eng.exam_state == DS_EXAM_PASSED);
        DS_CHECK(eng.score == 100);

        char jbuf[2048];
        size_t jlen = ds_stvo_log_to_json(&eng, DS_LANG_RU, jbuf, sizeof(jbuf));
        DS_CHECK(jlen > 20U && strstr(jbuf, "\"exam_state\":2") != nullptr);
    }

    /* 8. AI Traffic & Pedestrians simulation sanity (spawning, advancing, density=0 clear, collision). */
    {
        ds_ai_traffic_t tr = {};
        ds_ai_traffic_init(&tr, 42U);
        ds_pedestrians_t peds = {};
        ds_pedestrians_init(&peds, 99U);

        ds_vehicle_state_t player = {};
        ds_vehicle_state_init(&player, (ds_vec3_t){1.75f, 0.0f, 150.0f}, 0.0f);
        ds_vehicle_def_t pdef = {};
        ds_vehicle_def_init_builtin(&pdef, "compact_hatch");

        for (int k = 0; k < 40; ++k) {
            ds_pedestrians_step(&peds, &world, &de, &player, 2U, k * 0.05, 0.05f);
            ds_ai_ped_hint_t hints[DS_PED_MAX_AGENTS];
            size_t hcnt = ds_pedestrians_collect_ai_hints(&peds, hints, DS_ARRAY_LEN(hints));
            ds_ai_traffic_step(&tr, &world, &de, &player, hints, hcnt, 2U, false, k * 0.05, 0.05f);
        }
        DS_CHECK(tr.active_count > 0U && tr.active_count <= 5U);
        DS_CHECK(peds.active_count > 0U && peds.active_count <= 5U);

        /* Place player directly on top of first active AI car -> collision must trigger and separate! */
        for (int i = 0; i < DS_AI_MAX_VEHICLES; ++i) {
            if (tr.cars[i].active) {
                player.pos = tr.cars[i].pos;
                player.pos.x += 0.3f;
                player.speed_mps = 8.0f;
                bool hit = ds_ai_traffic_collide_player(&tr, &player, &pdef);
                DS_CHECK(hit);
                DS_CHECK(tr.player_collided_this_step);
                break;
            }
        }

        /* Density 0 clears all active traffic cleanly */
        ds_ai_traffic_step(&tr, &world, &de, &player, nullptr, 0U, 0U, false, 3.0, 0.05f);
        ds_pedestrians_step(&peds, &world, &de, &player, 0U, 3.0, 0.05f);
        DS_CHECK(tr.active_count == 0U);
        DS_CHECK(peds.active_count == 0U);
    }
}
