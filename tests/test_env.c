/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — v0.4.0 Weather, Grip Physics, RSA 21 Roadworks & Public Transit tests */

#include "core/settings.h"
#include "env/roadworks.h"
#include "env/weather.h"
#include "rules/country_profile.h"
#include "rules/stvo_engine.h"
#include "test_harness.h"
#include "traffic/transit.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_physics.h"

#include <string.h>

static float simulate_braking_distance(float surface_grip) {
    ds_vehicle_def_t def = {};
    ds_vehicle_def_init_builtin(&def, "compact_hatch");
    ds_vehicle_state_t v = {};
    ds_vehicle_state_init(&v, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
    v.speed_mps = 20.0f; /* 72 km/h */
    v.surface_grip = surface_grip;

    ds_vehicle_input_t in = {.brake = 1.0f};
    for (int i = 0; i < 600 && v.speed_mps > 0.05f; ++i) {
        ds_vehicle_step_terrain(&v, &def, &in, 0.0f, 0.0f, 0.0f, 0.02f);
    }
    return -v.pos.z; /* Yaw=0 faces -Z */
}

static void build_env_test_tile(
    ds_tile_data_t *tile,
    ds_dsmt_road_t *roads,
    ds_dsmt_pt3_t *pts
) {
    *tile = (ds_tile_data_t){};
    tile->header.min_x = -300.0f;
    tile->header.max_x = 300.0f;
    tile->header.min_z = -300.0f;
    tile->header.max_z = 300.0f;

    /* Long 260m primary road along x=0, wide enough (8.0m) for RSA 21 roadwork + NVV Bus */
    pts[0] = (ds_dsmt_pt3_t){0.0f, 0.0f, 130.0f};
    pts[1] = (ds_dsmt_pt3_t){0.0f, 0.0f, -130.0f};
    roads[0] = (ds_dsmt_road_t){
        .first_pt = 0U,
        .pt_count = 2U,
        .road_class = DS_ROAD_PRIMARY,
        .lanes_fwd = 1U,
        .lanes_bwd = 1U,
        .speed_limit_kmh = 50U,
        .flags = DS_ROAD_FLAG_SIDEWALK_L | DS_ROAD_FLAG_SIDEWALK_R,
        .width_m = 8.0f,
    };

    /* Parallel 240m secondary road along x=60 for additional transit spawning */
    pts[2] = (ds_dsmt_pt3_t){60.0f, 0.0f, 120.0f};
    pts[3] = (ds_dsmt_pt3_t){60.0f, 0.0f, -120.0f};
    roads[1] = (ds_dsmt_road_t){
        .first_pt = 2U,
        .pt_count = 2U,
        .road_class = DS_ROAD_SECONDARY,
        .lanes_fwd = 1U,
        .lanes_bwd = 1U,
        .speed_limit_kmh = 50U,
        .flags = DS_ROAD_FLAG_SIDEWALK_L | DS_ROAD_FLAG_SIDEWALK_R,
        .width_m = 7.6f,
    };

    tile->roads = roads;
    tile->road_count = 2U;
    tile->road_pts = pts;
    tile->road_pt_count = 4U;
}

void test_env_run(void) {
    /* 1. WMO Weather interpretation code mapping (Open-Meteo / DWD) */
    DS_CHECK(ds_weather_map_wmo_code(0) == DS_WEATHER_CLEAR);
    DS_CHECK(ds_weather_map_wmo_code(3) == DS_WEATHER_CLEAR);
    DS_CHECK(ds_weather_map_wmo_code(45) == DS_WEATHER_FOG);
    DS_CHECK(ds_weather_map_wmo_code(48) == DS_WEATHER_FOG);
    DS_CHECK(ds_weather_map_wmo_code(51) == DS_WEATHER_RAIN);
    DS_CHECK(ds_weather_map_wmo_code(63) == DS_WEATHER_RAIN);
    DS_CHECK(ds_weather_map_wmo_code(95) == DS_WEATHER_RAIN);
    DS_CHECK(ds_weather_map_wmo_code(71) == DS_WEATHER_SNOW);
    DS_CHECK(ds_weather_map_wmo_code(75) == DS_WEATHER_SNOW);
    DS_CHECK(ds_weather_map_wmo_code(86) == DS_WEATHER_SNOW);

    /* 2. Dynamic weather state blending, headlight mandate & sun modulation */
    ds_weather_state_t w = {};
    ds_weather_init(&w);
    DS_CHECK(w.effective_kind == DS_WEATHER_CLEAR);
    DS_CHECK_NEAR(w.surface_grip, 1.0f, 0.01f);
    DS_CHECK(!w.headlights_required);

    ds_weather_set_mode(&w, DS_WEATHER_LIVE);
    ds_weather_set_live_wmo(&w, 73, -2.0f, 18.0f);
    for (int i = 0; i < 60; ++i) {
        ds_weather_step(&w, 35.0f, 0.05f);
    }
    DS_CHECK(w.effective_kind == DS_WEATHER_SNOW);
    DS_CHECK(w.snow_cover > 0.90f);
    DS_CHECK(w.precip_is_snow);
    DS_CHECK(w.surface_grip < 0.55f);
    DS_CHECK(w.headlights_required);

    ds_sun_state_t sun_clear = ds_sun_compute(DS_TIME_MANUAL_SLIDER, (ds_latlon_t){51.258, 9.418}, (ds_utc_datetime_t){2026, 6, 21, 12.0}, 12.0f);
    ds_sun_state_t sun_snow = sun_clear;
    ds_weather_modulate_sun(&w, &sun_snow);
    DS_CHECK(sun_snow.sun_color.x < sun_clear.sun_color.x);

    /* 3. Surface grip physics: dry < wet rain < winter snow braking distance */
    float dist_dry = simulate_braking_distance(1.0f);
    float dist_rain = simulate_braking_distance(0.72f);
    float dist_snow = simulate_braking_distance(0.46f);
    DS_CHECK(dist_dry > 15.0f && dist_dry < 45.0f);
    DS_CHECK(dist_rain > dist_dry * 1.25f);
    DS_CHECK(dist_snow > dist_rain * 1.35f);

    /* 4. Settings persistence for v0.4.0 fields */
    ds_settings_t s_out = {};
    ds_settings_init_defaults(&s_out);
    s_out.weather_mode = DS_WEATHER_RAIN;
    s_out.roadworks_enabled = false;
    s_out.transit_enabled = false;
    char sbuf[1024];
    size_t slen = ds_settings_to_json(&s_out, sbuf, sizeof(sbuf));
    DS_CHECK(slen > 20U);
    ds_settings_t s_in = {};
    ds_settings_init_defaults(&s_in);
    ds_settings_from_json(&s_in, sbuf, slen);
    DS_CHECK(s_in.weather_mode == DS_WEATHER_RAIN);
    DS_CHECK(!s_in.roadworks_enabled);
    DS_CHECK(!s_in.transit_enabled);

    /* 5. RSA 21 Roadworks spawning, 30 km/h speed limit query & StVO § 3 violation */
    ds_tile_data_t tile = {};
    ds_dsmt_road_t roads[2];
    ds_dsmt_pt3_t pts[4];
    build_env_test_tile(&tile, roads, pts);
    ds_world_tile_ref_t wref = {
        .tile = &tile,
        .offset = {0.0f, 0.0f, 0.0f},
        .scale = {1.0f, 1.0f, 1.0f},
        .tile_x = 12U,
        .tile_y = 34U,
    };
    ds_world_view_t world = {.tiles = &wref, .tile_count = 1U};

    ds_vehicle_def_t vdef = {};
    ds_vehicle_def_init_builtin(&vdef, "compact_hatch");
    ds_vehicle_state_t car = {};
    ds_vehicle_state_init(&car, (ds_vec3_t){0.0f, 0.0f, 115.0f}, 0.0f);

    ds_roadworks_t rw = {};
    ds_roadworks_init(&rw);
    ds_roadworks_step(&rw, &world, &car, &vdef, true, 0.05f);
    DS_CHECK(rw.active_count >= 1U);
    DS_CHECK(ds_roadworks_query_limit(&rw, rw.zones[0].center_pos) == 30U);

    /* Drive through the workzone open lane at 46 km/h -> triggers DS_VIOL_WORKZONE_SPEED */
    ds_stvo_engine_t stvo = {};
    ds_stvo_init(&stvo);
    ds_weather_init(&w);
    ds_transit_t tr = {};
    ds_transit_init(&tr, 0x12345U);

    car.pos = (ds_vec3_t){rw.zones[0].center_pos.x - rw.zones[0].right_x * 1.5f, 0.0f, rw.zones[0].center_pos.z - rw.zones[0].right_z * 1.5f};
    car.speed_mps = 46.0f / 3.6f;
    for (int i = 0; i < 40; ++i) {
        ds_roadworks_step(&rw, &world, &car, &vdef, true, 0.05f);
        ds_stvo_step_env(&stvo, &car, &w, &rw, &tr, "Friedrich-Ebert-Allee", (double)i * 0.05, 0.05f);
    }
    DS_CHECK(rw.player_in_workzone);
    DS_CHECK(stvo.total_violations >= 1U);
    DS_CHECK(stvo.active_toast.rule == DS_VIOL_WORKZONE_SPEED);

    /* 6. StVO § 17: Driving >15 km/h in Rain with headlights OFF triggers DS_VIOL_NO_HEADLIGHTS */
    ds_stvo_init(&stvo);
    ds_roadworks_clear(&rw);
    ds_weather_set_mode(&w, DS_WEATHER_RAIN);
    for (int i = 0; i < 40; ++i) ds_weather_step(&w, 30.0f, 0.05f);
    car.pos = (ds_vec3_t){0.0f, 0.0f, 100.0f};
    car.speed_mps = 35.0f / 3.6f;
    car.lights.low_beam = false;
    car.lights.high_beam = false;
    for (int i = 0; i < 70; ++i) {
        ds_stvo_step_env(&stvo, &car, &w, &rw, &tr, "Kasseler Str.", (double)i * 0.05, 0.05f);
    }
    DS_CHECK(stvo.total_violations >= 1U);
    DS_CHECK(stvo.active_toast.rule == DS_VIOL_NO_HEADLIGHTS);

    /* Turning headlights ON prevents further StVO § 17 violations */
    ds_stvo_init(&stvo);
    car.lights.low_beam = true;
    for (int i = 0; i < 80; ++i) {
        ds_stvo_step_env(&stvo, &car, &w, &rw, &tr, "Kasseler Str.", (double)i * 0.05, 0.05f);
    }
    DS_CHECK(stvo.total_violations == 0U);

    /* 7. Public Transit & StVO § 20 Abs. 3-4: Bus hazard lights walking-speed pass */
    ds_country_profile_t de = {};
    ds_country_profile_init_de(&de);
    ds_transit_init(&tr, 0x998877U);
    car.pos = (ds_vec3_t){0.0f, 0.0f, 110.0f};
    car.speed_mps = 0.0f;
    ds_transit_step(&tr, &world, &de, &car, true, false, 1.0, 0.05f);
    DS_CHECK(tr.active_count >= 1U);

    /* Set bus 0 stopped at Haltestelle with flashing Warnblinker at (2, 0, 0) */
    ds_transit_clear(&tr);
    tr.vehs[0] = (ds_transit_veh_t){
        .active = true,
        .kind = DS_TRANSIT_BUS,
        .line_code = "Bus 61",
        .tile_x = 12,
        .tile_y = 34,
        .road_idx = 0U,
        .seg_idx = 0U,
        .seg_t = 0.5f,
        .dir_sign = 1,
        .pos = {2.0f, 0.0f, 0.0f},
        .yaw_rad = 0.0f,
        .length_m = 12.2f,
        .width_m = 2.55f,
        .at_stop = true,
        .stop_timer_s = 6.0f,
        .hazard_on = true,
    };
    tr.active_count = 1U;

    /* 7a. Passing stopped bus at safe walking speed (10 km/h) -> good_habits++ and NO violation! */
    ds_stvo_init(&stvo);
    ds_weather_init(&w);
    car.pos = (ds_vec3_t){-1.5f, 0.0f, 0.0f};
    car.speed_mps = 10.0f / 3.6f;
    ds_transit_step(&tr, &world, &de, &car, true, false, 2.0, 0.05f);
    ds_stvo_step_env(&stvo, &car, &w, &rw, &tr, "Marktplatz", 2.0, 0.05f);
    DS_CHECK(tr.bus_hazard_safe_pass);
    DS_CHECK(!tr.bus_hazard_pass_violation);
    DS_CHECK(stvo.total_violations == 0U);
    DS_CHECK(stvo.good_habits >= 1U);

    /* 7b. Passing stopped bus with Warnblinker at 40 km/h during Exam -> Critical DS_VIOL_BUS_HAZARD + Exam FAIL! */
    tr.vehs[0].player_passed_this_stop = false;
    ds_stvo_init(&stvo);
    ds_stvo_start_exam(&stvo);
    car.speed_mps = 40.0f / 3.6f;
    ds_transit_step(&tr, &world, &de, &car, true, false, 3.0, 0.05f);
    ds_stvo_step_env(&stvo, &car, &w, &rw, &tr, "Marktplatz", 3.0, 0.05f);
    DS_CHECK(tr.bus_hazard_pass_violation);
    DS_CHECK(stvo.total_violations >= 1U);
    DS_CHECK(stvo.active_toast.rule == DS_VIOL_BUS_HAZARD);
    DS_CHECK(stvo.exam_state == DS_EXAM_FAILED);
}
