/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Physics, lights, Snap-to-Road, traffic lights & settings unit tests */

#include "core/settings.h"
#include "map/snap_to_road.h"
#include "map/traffic_lights.h"
#include "rules/country_profile.h"
#include "test_harness.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_lights.h"
#include "vehicle/vehicle_physics.h"

#include <string.h>

void test_physics_run(void) {
    ds_vehicle_def_t def = {};
    ds_vehicle_def_init_builtin(&def, "compact_hatch");

    /* 1. Speed-sensitive steering narrows smoothly at higher speeds. */
    float steer_low = ds_vehicle_max_steer_at_speed(&def, 0.0f);
    float steer_city = ds_vehicle_max_steer_at_speed(&def, 50.0f / 3.6f);
    float steer_hwy = ds_vehicle_max_steer_at_speed(&def, 120.0f / 3.6f);
    DS_CHECK(steer_low > steer_city);
    DS_CHECK(steer_city > steer_hwy);
    DS_CHECK(steer_hwy > 0.05f);

    /* 2. AT acceleration + Tempomat engage & speed hold + brake cancel. */
    ds_vehicle_state_t st = {};
    ds_vehicle_state_init(&st, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
    ds_vehicle_input_t gas = {.throttle = 1.0f};
    for (int i = 0; i < 200; ++i) {
        ds_vehicle_step(&st, &def, &gas, 0.02f);
    }
    DS_CHECK(st.speed_mps * 3.6f > 35.0f);
    DS_CHECK(st.pos.z < -20.0f); /* yaw=0 moves toward -Z (North) */

    st.speed_mps = 50.8f / 3.6f;
    ds_vehicle_toggle_cruise(&st);
    DS_CHECK(st.cruise_active);
    DS_CHECK_NEAR(st.cruise_target_kmh, 50.0f, 0.01f);

    ds_vehicle_input_t coast = {};
    for (int i = 0; i < 150; ++i) {
        ds_vehicle_step(&st, &def, &coast, 0.02f);
    }
    DS_CHECK_NEAR(st.speed_mps * 3.6f, 50.0f, 2.0f);

    ds_vehicle_input_t brake = {.brake = 0.5f};
    ds_vehicle_step(&st, &def, &brake, 0.02f);
    DS_CHECK(!st.cruise_active);
    DS_CHECK(st.lights.brake_lights);

    /* 3. Handbrake stops car and prevents throttle movement. */
    ds_vehicle_toggle_handbrake(&st);
    DS_CHECK(st.handbrake);
    for (int i = 0; i < 150; ++i) {
        ds_vehicle_step(&st, &def, &gas, 0.02f);
    }
    DS_CHECK_NEAR(st.speed_mps, 0.0f, 0.01f);

    /* 4. Turn signal auto-cancels after turning left and straightening wheel. */
    ds_vehicle_lights_t lights = {};
    ds_vehicle_lights_init(&lights);
    ds_vehicle_lights_toggle_left(&lights);
    DS_CHECK(lights.blinker == DS_BLINK_LEFT);
    ds_vehicle_lights_update(&lights, 0.02f, 0.28f, false, false);
    DS_CHECK(lights.blinker == DS_BLINK_LEFT);
    ds_vehicle_lights_update(&lights, 0.02f, 0.02f, false, false);
    DS_CHECK(lights.blinker == DS_BLINK_OFF);

    /* 5. German StVO traffic light sequence: Red+Yellow -> Green -> Yellow -> Red, opposite phase groups never both Green. */
    ds_country_profile_t de = {};
    ds_country_profile_init_de(&de);
    bool saw_ry = false, saw_g = false, saw_y = false, saw_r = false;
    for (int s = 0; s < 100; ++s) {
        double t = (double)s * 0.5;
        ds_signal_aspect_t a0 = ds_traffic_light_aspect(&de, 1U, 0U, t);
        ds_signal_aspect_t a1 = ds_traffic_light_aspect(&de, 1U, 1U, t);
        DS_CHECK(!(a0 == DS_SIGNAL_GREEN && a1 == DS_SIGNAL_GREEN));
        if (a0 == DS_SIGNAL_RED_YELLOW) saw_ry = true;
        if (a0 == DS_SIGNAL_GREEN) saw_g = true;
        if (a0 == DS_SIGNAL_YELLOW) saw_y = true;
        if (a0 == DS_SIGNAL_RED) saw_r = true;
    }
    DS_CHECK(saw_ry && saw_g && saw_y && saw_r);

    /* 6. Snap-to-Road projects onto right-hand lane & building collision prevents entering building. */
    static char str_pool[] = "\0Friedrich-Ebert-Allee";
    ds_dsmt_pt3_t rpts[2] = {{0.0f, 0.0f, 50.0f}, {0.0f, 0.0f, -50.0f}};
    ds_dsmt_road_t road = {
        .osm_id = 1, .name_off = 1, .first_pt = 0, .pt_count = 2,
        .road_class = DS_ROAD_SECONDARY, .lanes_fwd = 1, .lanes_bwd = 1,
        .speed_limit_kmh = 50, .width_m = 6.4f,
    };
    ds_dsmt_pt2_t bpts[4] = {{8.0f, -10.0f}, {18.0f, -10.0f}, {18.0f, 10.0f}, {8.0f, 10.0f}};
    ds_dsmt_bldg_t bldg = {.first_pt = 0, .pt_count = 4, .height_m = 10.0f};
    ds_tile_data_t tile = {
        .strings = str_pool, .strings_len = (uint32_t)sizeof(str_pool),
        .roads = &road, .road_count = 1, .road_pts = rpts, .road_pt_count = 2,
        .bldgs = &bldg, .bldg_count = 1, .bldg_pts = bpts, .bldg_pt_count = 4,
    };

    ds_snap_result_t snap = {};
    ds_snap_query_tile(&tile, (ds_vec3_t){0, 0, 0}, (ds_vec3_t){1.0f, 0.0f, 0.0f}, &de, &snap);
    DS_CHECK(snap.found);
    DS_CHECK_NEAR(snap.pos.x, 1.6f, 0.1f); /* Right-hand lane of 6.4m two-lane road heading North (-Z) */
    DS_CHECK_NEAR(snap.yaw_rad, 0.0f, 0.01f);
    DS_CHECK(strcmp(snap.street_name, "Friedrich-Ebert-Allee") == 0);

    ds_vehicle_state_init(&st, (ds_vec3_t){8.2f, 0.0f, 0.0f}, 0.0f);
    st.speed_mps = 10.0f;
    bool hit = ds_vehicle_collide_tile_buildings(&st, &def, &tile, (ds_vec3_t){0, 0, 0});
    DS_CHECK(hit);
    DS_CHECK(st.pos.x < 7.5f); /* Pushed safely outside the building wall at x=8 */

    /* 7. Settings JSON persistence round-trip. */
    ds_settings_t s1 = {}, s2 = {};
    ds_settings_init_defaults(&s1);
    s1.lang = DS_LANG_RU;
    s1.time_mode = DS_TIME_MANUAL_SLIDER;
    s1.manual_hour = 21.5f;
    s1.audio_enabled = false;
    s1.camera_mode = DS_CAM_COCKPIT;
    memcpy(s1.selected_vehicle, "family_suv", 11);

    char jbuf[256];
    size_t jlen = ds_settings_to_json(&s1, jbuf, sizeof(jbuf));
    DS_CHECK(jlen > 20);
    ds_settings_init_defaults(&s2);
    ds_settings_from_json(&s2, jbuf, jlen);
    DS_CHECK(s2.lang == DS_LANG_RU);
    DS_CHECK(s2.time_mode == DS_TIME_MANUAL_SLIDER);
    DS_CHECK_NEAR(s2.manual_hour, 21.5f, 0.05f);
    DS_CHECK(!s2.audio_enabled);
    DS_CHECK(s2.camera_mode == DS_CAM_COCKPIT);
    DS_CHECK(strcmp(s2.selected_vehicle, "family_suv") == 0);
}
