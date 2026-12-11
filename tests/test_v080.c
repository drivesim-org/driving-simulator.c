/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — v0.8.0 Autonomous StVO Autopilot, Street Tours & Favorite Routes tests */

#include "core/geo.h"
#include "core/types.h"
#include "drive/autopilot.h"
#include "drive/tours.h"
#include "rules/country_profile.h"
#include "test_harness.h"

#include <math.h>
#include <string.h>

void test_v080_run(void) {
    /* 1. Version bump check */
    DS_CHECK(strcmp(DS_VERSION_STR, "0.8.0") == 0);
    DS_CHECK(DS_VERSION_MAJOR == 0 && DS_VERSION_MINOR == 8 && DS_VERSION_PATCH == 0);

    /* 2. Autonomous StVO Autopilot tests */
    ds_autopilot_t ap = {};
    ds_autopilot_init(&ap);
    DS_CHECK(!ap.active);

    ds_autopilot_start(&ap, true);
    DS_CHECK(ap.active && ap.continuous_demo);

    /* Grace period prevents immediate false takeover during first 0.65s */
    ds_vehicle_input_t manual = {.throttle = 0.8f};
    DS_CHECK(!ds_autopilot_detect_takeover(&ap, &manual));
    ap.manual_override_grace_s = 0.0f;
    DS_CHECK(ds_autopilot_detect_takeover(&ap, &manual));

    /* Set up synthetic straight + left-turn route going North then West from Baunatal origin */
    ds_latlon_t origin_ll = { DS_BAUNATAL_DEFAULT_LAT, DS_BAUNATAL_DEFAULT_LON };
    ds_geo_origin_t origin = ds_geo_origin_make(origin_ll);

    ds_latlon_t route_pts[4] = {
        origin_ll,
        ds_local_to_geo(&origin, (ds_vec3_t){ 0.0f, 0.0f, -20.0f }),
        ds_local_to_geo(&origin, (ds_vec3_t){ -18.0f, 0.0f, -40.0f }),
        ds_local_to_geo(&origin, (ds_vec3_t){ -45.0f, 0.0f, -40.0f }),
    };
    uint16_t route_spds[4] = { 50, 50, 50, 50 };
    ds_route_t route = {
        .active = true,
        .pts = route_pts,
        .speeds = route_spds,
        .pt_count = 4,
        .progress_idx = 0,
        .current_limit_kmh = 50,
        .dist_to_maneuver_m = 25.0f,
        .next_maneuver = DS_MANEUVER_LEFT,
    };

    ds_vehicle_def_t vdef = {};
    ds_vehicle_def_init_builtin(&vdef, "compact_hatch");
    ds_vehicle_state_t veh = {};
    ds_vehicle_state_init(&veh, (ds_vec3_t){ 1.55f, 0.0f, 0.0f }, 0.0f); /* Facing North (-Z), right lane */
    veh.speed_mps = 5.0f;

    ds_country_profile_t country = {};
    ds_country_profile_init_de(&country);

    /* 2a. Normal cruise along route + automatic left blinker ahead of left turn */
    ds_vehicle_input_t cmd = {};
    ds_autopilot_compute(&ap, &veh, &vdef, &route, &origin, nullptr, &country, nullptr, nullptr, nullptr, 50, 10.0, 0.05f, &cmd);
    DS_CHECK(cmd.throttle > 0.0f);
    DS_CHECK(ap.auto_blinker_left);
    DS_CHECK(!ap.auto_blinker_right);
    DS_CHECK(ap.target_speed_kmh <= 50.0f);

    /* 2b. Left-turning route ahead -> pure-pursuit steers LEFT (+steer) when approaching bend */
    veh.pos = (ds_vec3_t){ 1.55f, 0.0f, -15.0f };
    veh.speed_mps = 8.0f;
    ap.smoothed_steer = 0.0f;
    for (int k = 0; k < 10; ++k) {
        ds_autopilot_compute(&ap, &veh, &vdef, &route, &origin, nullptr, &country, nullptr, nullptr, nullptr, 50, 10.0, 0.05f, &cmd);
    }
    DS_CHECK(cmd.steer > 0.05f);

    /* 2c. Stopped AI vehicle directly ahead in same lane -> autopilot brakes to stop */
    ds_ai_traffic_t traffic = {};
    ds_ai_traffic_init(&traffic, 1U);
    traffic.cars[0] = (ds_ai_vehicle_t){
        .active = true,
        .pos = { 1.55f, 0.0f, -24.0f }, /* 9m ahead of veh at z=-15 */
        .yaw_rad = 0.0f,
        .speed_mps = 0.0f,
        .length_m = 4.4f,
        .width_m = 1.85f,
    };
    traffic.active_count = 1;
    ds_autopilot_compute(&ap, &veh, &vdef, &route, &origin, nullptr, &country, &traffic, nullptr, nullptr, 50, 10.0, 0.05f, &cmd);
    DS_CHECK(ap.reason == DS_AP_TRAFFIC_AHEAD);
    DS_CHECK(cmd.brake > 0.1f && cmd.throttle == 0.0f);

    /* 2d. Active zebra-crossing pedestrian directly ahead -> autopilot yields */
    ds_pedestrians_t peds = {};
    ds_pedestrians_init(&peds, 2U);
    peds.agents[0] = (ds_ped_agent_t){
        .active = true,
        .role = DS_PED_CROSSWALK,
        .crossing_active = true,
        .pos = { 1.2f, 0.0f, -21.0f }, /* 6m ahead */
    };
    peds.active_count = 1;
    ds_autopilot_compute(&ap, &veh, &vdef, &route, &origin, nullptr, &country, nullptr, &peds, nullptr, 50, 10.0, 0.05f, &cmd);
    DS_CHECK(ap.reason == DS_AP_PEDESTRIAN);
    DS_CHECK(cmd.brake > 0.1f);

    /* 2e. Flashing NVV bus at Haltestelle (StVO § 20) -> autopilot slows to <= 10 km/h walking speed */
    ds_transit_t transit = {};
    ds_transit_init(&transit, 3U);
    transit.vehs[0] = (ds_transit_veh_t){
        .active = true,
        .kind = DS_TRANSIT_BUS,
        .hazard_on = true,
        .pos = { 4.2f, 0.0f, -25.0f }, /* Adjacent stop bay 10m ahead */
        .length_m = 12.0f,
        .width_m = 2.55f,
    };
    transit.active_count = 1;
    veh.speed_mps = 10.0f; /* 36 km/h */
    ds_autopilot_compute(&ap, &veh, &vdef, &route, &origin, nullptr, &country, nullptr, nullptr, &transit, 50, 10.0, 0.05f, &cmd);
    DS_CHECK(ap.reason == DS_AP_TRANSIT_YIELD);
    DS_CHECK(ap.target_speed_kmh <= 10.0f);
    DS_CHECK(cmd.brake > 0.1f);

    /* 2f. Endless Demo Drive loop cycles valid Baunatal-Kassel targets */
    const ds_geo_bounds_t bounds = { 51.235, 51.335, 9.380, 9.530 };
    for (int i = 0; i < 8; ++i) {
        const char *lbl = nullptr;
        ds_latlon_t target = ds_autopilot_next_demo_target(&ap, &lbl);
        DS_CHECK(lbl != nullptr && lbl[0] != '\0');
        DS_CHECK(ds_geo_in_bounds(target, bounds));
    }

    /* 3. Guided Street Tours catalog: 4 curated tours, all 5 languages non-empty, all coords in bounds */
    DS_CHECK(ds_tour_builtin_count() == 4U);
    DS_CHECK(ds_tour_builtin_find_by_id("baunatal_center") == 0);
    DS_CHECK(ds_tour_builtin_find_by_id("kassel_royal") == 2);
    for (size_t i = 0U; i < ds_tour_builtin_count(); ++i) {
        const ds_builtin_tour_t *bt = ds_tour_builtin_get(i);
        DS_CHECK(bt != nullptr && bt->stop_count >= 4U);
        for (uint8_t lang = 0U; lang < DS_LANG_COUNT; ++lang) {
            DS_CHECK(bt->title[lang] != nullptr && bt->title[lang][0] != '\0');
            DS_CHECK(bt->summary[lang] != nullptr && bt->summary[lang][0] != '\0');
            for (uint8_t s = 0U; s < bt->stop_count; ++s) {
                DS_CHECK(ds_geo_in_bounds((ds_latlon_t){ bt->stops[s].lat, bt->stops[s].lon }, bounds));
                DS_CHECK(bt->stops[s].name[lang] != nullptr && bt->stops[s].name[lang][0] != '\0');
                DS_CHECK(bt->stops[s].guide[lang] != nullptr && bt->stops[s].guide[lang][0] != '\0');
            }
        }
    }

    /* Catalog JSON serialization strictly parses as valid JSON across all 5 languages */
    for (uint8_t lang = 0U; lang < DS_LANG_COUNT; ++lang) {
        char cat_json[12288];
        size_t clen = ds_tour_write_catalog_json((ds_lang_t)lang, cat_json, sizeof(cat_json));
        DS_CHECK(clen > 200 && clen < sizeof(cat_json));
        DS_CHECK(strstr(cat_json, "\"baunatal_center\"") != nullptr);
        DS_CHECK(strstr(cat_json, "\"kassel_royal\"") != nullptr);
        DS_CHECK(strstr(cat_json, ",\"lon\":9.") != nullptr);
        /* Verify balanced braces and brackets (catches snprintf truncation immediately) */
        int brace = 0, brack = 0;
        bool in_str = false;
        for (size_t k = 0U; k < clen; ++k) {
            char ch = cat_json[k];
            if (ch == '\\' && in_str && k + 1U < clen) { ++k; continue; }
            if (ch == '"') { in_str = !in_str; continue; }
            if (!in_str) {
                if (ch == '{') brace++;
                else if (ch == '}') brace--;
                else if (ch == '[') brack++;
                else if (ch == ']') brack--;
            }
        }
        DS_CHECK(!in_str && brace == 0 && brack == 0);
    }

    /* 4. Multi-waypoint Street Tour leg advancement & completion */
    ds_tour_runner_t tr = {};
    ds_tour_runner_init(&tr);
    DS_CHECK(ds_tour_runner_start_builtin(&tr, 0U, DS_LANG_DE, true) == DS_OK);
    DS_CHECK(tr.state == DS_TOUR_RUNNING);
    DS_CHECK(tr.kind == DS_TOUR_KIND_STREET_TOUR);
    DS_CHECK(tr.current_stop == 1U);
    DS_CHECK(tr.auto_drive_requested);
    DS_CHECK(tr.stop_arrived_pulse);

    /* Drive close to Stop 1 -> should advance to Stop 2 and set need_compute_leg */
    tr.stop_arrived_pulse = false;
    tr.need_compute_leg = false;
    ds_tour_runner_step(&tr, (ds_latlon_t){ tr.stops[1].lat, tr.stops[1].lon }, 1.0f);
    DS_CHECK(tr.current_stop == 2U);
    DS_CHECK(tr.need_compute_leg);
    DS_CHECK(tr.stop_arrived_pulse);

    /* Skip remaining stops until completion */
    while (tr.state == DS_TOUR_RUNNING) {
        DS_CHECK(ds_tour_runner_skip_stop(&tr));
    }
    DS_CHECK(tr.state == DS_TOUR_COMPLETED);

    /* 5. Custom Multi-Stop Favorite Route JSON parsing & progression */
    const char *custom_json =
        "{\"id\":\"rt_home\",\"name\":\"Home to Orangerie\",\"auto\":true,\"stops\":["
        "{\"lat\":51.255815,\"lon\":9.413452,\"name\":\"Home\"},"
        "{\"lat\":51.258751,\"lon\":9.406349,\"name\":\"AquaPark\"},"
        "{\"lat\":51.309977,\"lon\":9.501560,\"name\":\"Orangerie\"}"
        "]}";
    DS_CHECK(ds_tour_runner_start_custom_json(&tr, custom_json, strlen(custom_json), true) == DS_OK);
    DS_CHECK(tr.kind == DS_TOUR_KIND_FAV_ROUTE);
    DS_CHECK(tr.stop_count == 3U);
    DS_CHECK(tr.current_stop == 1U);
    DS_CHECK(tr.auto_drive_requested);
    DS_CHECK(strcmp(tr.title, "Home to Orangerie") == 0);

    char st_json[2048];
    size_t slen = ds_tour_write_state_json(&tr, st_json, sizeof(st_json));
    DS_CHECK(slen > 40 && slen < sizeof(st_json));
    DS_CHECK(strstr(st_json, "\"active\":true") != nullptr);
    DS_CHECK(strstr(st_json, "\"Home to Orangerie\"") != nullptr);

    /* Arrival at Stop 1 then Stop 2 completes the Favorite Route */
    ds_tour_runner_step(&tr, (ds_latlon_t){ 51.258751, 9.406349 }, 0.5f);
    DS_CHECK(tr.current_stop == 2U && tr.state == DS_TOUR_RUNNING);
    ds_tour_runner_step(&tr, (ds_latlon_t){ 51.309977, 9.501560 }, 0.5f);
    DS_CHECK(tr.state == DS_TOUR_COMPLETED);
}
