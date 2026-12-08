/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Physics, lights, Snap-to-Road, traffic lights & settings unit tests */

#include "core/settings.h"
#include "map/road_surface.h"
#include "map/router.h"
#include "map/snap_to_road.h"
#include "map/traffic_lights.h"
#include "rules/country_profile.h"
#include "test_harness.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_lights.h"
#include "vehicle/vehicle_physics.h"

#include <string.h>

static void wr_u16_le(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static void wr_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static void wr_f32_le(uint8_t *p, float f) {
    uint32_t u = 0;
    memcpy(&u, &f, sizeof(u));
    wr_u32_le(p, u);
}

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

    /* 7. Settings JSON persistence round-trip including all v0.2.0 fields. */
    ds_settings_t s1 = {}, s2 = {};
    ds_settings_init_defaults(&s1);
    s1.lang = DS_LANG_RU;
    s1.time_mode = DS_TIME_MANUAL_SLIDER;
    s1.manual_hour = 21.5f;
    s1.audio_enabled = false;
    s1.camera_mode = DS_CAM_COCKPIT;
    memcpy(s1.selected_vehicle, "family_suv", 11);
    s1.transmission = DS_TRANS_MANUAL_ASSIST;
    s1.engine_power_pct = 145U;
    s1.engine_power_ps = 115U;
    s1.truck_loaded = true;
    s1.bus_type = DS_BUS_INTERCITY;
    s1.gfx_quality = DS_GFX_HIGH;
    s1.shadows_enabled = false;
    s1.antialias_enabled = false;
    s1.satellite_layer = true;
    s1.virtual_mirrors = true;
    s1.smart_cockpit_look = false;
    s1.cockpit_opacity = 0.65f;
    s1.seat_x = 0.08f;
    s1.seat_y = -0.05f;
    s1.seat_z = 0.12f;
    s1.cockpit_fov = 78.0f;
    s1.poi_filter_mask = 0x2A5U;
    s1.poi_3d_markers = false;
    s1.voice_guidance = false;
    s1.controls_opacity = 0.35f;

    char jbuf[1280];
    size_t jlen = ds_settings_to_json(&s1, jbuf, sizeof(jbuf));
    DS_CHECK(jlen > 100 && jlen < sizeof(jbuf));
    ds_settings_init_defaults(&s2);
    /* v0.6.4 defaults: all regular POI categories OFF, ONLY Public Transit Stops (bit 9) ON; controls semi-transparent 55% */
    DS_CHECK(s2.poi_filter_mask == DS_POI_MASK_TRANSIT);
    DS_CHECK((s2.poi_filter_mask & 0x1FFU) == 0U);
    DS_CHECK_NEAR(s2.controls_opacity, 0.55f, 0.01f);
    ds_settings_from_json(&s2, jbuf, jlen);
    DS_CHECK(s2.lang == DS_LANG_RU);
    DS_CHECK(s2.time_mode == DS_TIME_MANUAL_SLIDER);
    DS_CHECK_NEAR(s2.manual_hour, 21.5f, 0.05f);
    DS_CHECK(!s2.audio_enabled);
    DS_CHECK(s2.camera_mode == DS_CAM_COCKPIT);
    DS_CHECK(strcmp(s2.selected_vehicle, "family_suv") == 0);
    DS_CHECK(s2.transmission == DS_TRANS_MANUAL_ASSIST);
    DS_CHECK(s2.engine_power_pct == 145U);
    DS_CHECK(s2.engine_power_ps == 115U);
    DS_CHECK(s2.truck_loaded);
    DS_CHECK(s2.bus_type == DS_BUS_INTERCITY);
    DS_CHECK(s2.gfx_quality == DS_GFX_HIGH);
    DS_CHECK(!s2.shadows_enabled);
    DS_CHECK(!s2.antialias_enabled);
    DS_CHECK(s2.satellite_layer);
    DS_CHECK(s2.virtual_mirrors);
    DS_CHECK(!s2.smart_cockpit_look);
    DS_CHECK_NEAR(s2.cockpit_opacity, 0.65f, 0.02f);
    DS_CHECK_NEAR(s2.seat_x, 0.08f, 0.005f);
    DS_CHECK_NEAR(s2.seat_y, -0.05f, 0.005f);
    DS_CHECK_NEAR(s2.seat_z, 0.12f, 0.005f);
    DS_CHECK_NEAR(s2.cockpit_fov, 78.0f, 0.2f);
    DS_CHECK(s2.poi_filter_mask == 0x2A5U);
    DS_CHECK(!s2.poi_3d_markers);
    DS_CHECK(!s2.voice_guidance);
    DS_CHECK_NEAR(s2.controls_opacity, 0.35f, 0.02f);

    /* 8. Manual Transmission (MT): shifting, clutch launch, stall (Abwuergen) & ignition restart. */
    ds_vehicle_state_t mt = {};
    ds_vehicle_state_init(&mt, (ds_vec3_t){0, 0, 0}, 0.0f);
    ds_vehicle_set_transmission(&mt, DS_TRANS_MANUAL);
    DS_CHECK(mt.transmission == DS_TRANS_MANUAL);
    DS_CHECK(mt.manual_gear == 0); /* Starts safely in Neutral at standstill */
    ds_vehicle_shift_up(&mt);
    ds_vehicle_shift_up(&mt);
    ds_vehicle_shift_up(&mt);
    DS_CHECK(mt.manual_gear == 3);

    /* Dump clutch in 3rd gear from standstill with zero throttle -> must stall! */
    ds_vehicle_input_t stall_in = {.throttle = 0.0f, .clutch = 0.0f};
    for (int i = 0; i < 60; ++i) {
        ds_vehicle_step(&mt, &def, &stall_in, 0.02f);
    }
    DS_CHECK(mt.stalled);
    DS_CHECK_NEAR(mt.engine_rpm, 0.0f, 1.0f);

    /* Ignition restart brings engine back to idle smoothly. */
    ds_vehicle_restart_engine(&mt);
    DS_CHECK(!mt.stalled);
    DS_CHECK(mt.engine_rpm > 600.0f);

    /* Hill rollback test: on a +10% uphill grade in neutral without handbrake, car rolls backwards (< 0). */
    ds_vehicle_set_manual_gear(&mt, 0);
    mt.speed_mps = 0.0f;
    ds_vehicle_input_t idle_in = {};
    for (int i = 0; i < 100; ++i) {
        ds_vehicle_step_terrain(&mt, &def, &idle_in, 10.0f, 0.10f, 0.0f, 0.02f);
    }
    DS_CHECK(mt.speed_mps < -0.5f);
    DS_CHECK(mt.pitch_rad > 0.05f);

    /* Hill start with handbrake (clutch pressed while holding on hill) -> release + 1st gear climbs uphill (> 0). */
    mt.speed_mps = 0.0f;
    ds_vehicle_set_manual_gear(&mt, 1);
    ds_vehicle_toggle_handbrake(&mt);
    ds_vehicle_input_t hold_clutch = {.clutch = 1.0f};
    for (int i = 0; i < 40; ++i) {
        ds_vehicle_step_terrain(&mt, &def, &hold_clutch, 10.0f, 0.10f, 0.0f, 0.02f);
    }
    DS_CHECK_NEAR(mt.speed_mps, 0.0f, 0.02f); /* Handbrake holds on hill */
    DS_CHECK(!mt.stalled);
    ds_vehicle_toggle_handbrake(&mt);
    ds_vehicle_input_t hill_go = {.throttle = 0.9f, .clutch = 0.35f};
    for (int i = 0; i < 50; ++i) {
        ds_vehicle_step_terrain(&mt, &def, &hill_go, 10.0f, 0.10f, 0.0f, 0.02f);
    }
    ds_vehicle_input_t hill_full = {.throttle = 1.0f, .clutch = 0.0f};
    for (int i = 0; i < 100; ++i) {
        ds_vehicle_step_terrain(&mt, &def, &hill_full, 10.0f, 0.10f, 0.0f, 0.02f);
    }
    DS_CHECK(!mt.stalled);
    DS_CHECK(mt.speed_mps > 3.0f);

    /* Engine power scaling check: 180% accelerates faster than 60%. */
    ds_vehicle_state_t low_p = {}, high_p = {};
    ds_vehicle_state_init(&low_p, (ds_vec3_t){0, 0, 0}, 0.0f);
    ds_vehicle_state_init(&high_p, (ds_vec3_t){0, 0, 0}, 0.0f);
    low_p.power_scale = 0.6f;
    high_p.power_scale = 1.8f;
    for (int i = 0; i < 100; ++i) {
        ds_vehicle_step(&low_p, &def, &gas, 0.02f);
        ds_vehicle_step(&high_p, &def, &gas, 0.02f);
    }
    DS_CHECK(high_p.speed_mps > low_p.speed_mps * 1.3f);

    /* 9. Pure C23 DSRG binary parser, A* shortest-time router, maneuver detection & driven trail. */
    /* Build synthetic 4-node L-shaped road network:
     *   0 (51.2550, 9.4130) --110m North--> 1 (51.2560, 9.4130) --70m East (turn RIGHT)--> 2 (51.2560, 9.4140)
     *   plus a slower detour 0 -> 3 -> 2 so A* chooses 0 -> 1 -> 2.
     */
    const char strtab[] = "\0Friedrich-Ebert-Allee\0Marktplatz";
    uint32_t ncnt = 4U;
    uint32_t ecnt = 4U;
    uint32_t slen = (uint32_t)sizeof(strtab);
    uint8_t rg_buf[20 + 4 * 8 + 4 * 20 + sizeof(strtab)];
    memset(rg_buf, 0, sizeof(rg_buf));
    memcpy(rg_buf, "DSRG", 4);
    wr_u32_le(rg_buf + 4, 1U);
    wr_u32_le(rg_buf + 8, ncnt);
    wr_u32_le(rg_buf + 12, ecnt);
    wr_u32_le(rg_buf + 16, slen);

    int32_t ncoords[4][2] = {
        {51255000, 9413000},
        {51256000, 9413000},
        {51256000, 9414000},
        {51255000, 9416000},
    };
    uint8_t *wp = rg_buf + 20;
    for (uint32_t i = 0; i < ncnt; ++i) {
        wr_u32_le(wp, (uint32_t)ncoords[i][0]);
        wr_u32_le(wp + 4, (uint32_t)ncoords[i][1]);
        wp += 8;
    }
    struct {
        uint32_t u, v;
        float dist;
        uint16_t spd;
        uint32_t name_off;
    } edges_spec[4] = {
        {0, 1, 111.0f, 50, 1U},
        {1, 2, 70.0f, 30, 23U},
        {0, 3, 210.0f, 30, 1U},
        {3, 2, 180.0f, 30, 23U},
    };
    for (uint32_t i = 0; i < ecnt; ++i) {
        wr_u32_le(wp + 0, edges_spec[i].u);
        wr_u32_le(wp + 4, edges_spec[i].v);
        wr_f32_le(wp + 8, edges_spec[i].dist);
        wr_u16_le(wp + 12, edges_spec[i].spd);
        wp[14] = 0;
        wp[15] = DS_ROAD_SECONDARY;
        wr_u32_le(wp + 16, edges_spec[i].name_off);
        wp += 20;
    }
    memcpy(wp, strtab, slen);

    ds_routing_graph_t rg = {};
    DS_CHECK(ds_rg_parse(rg_buf, sizeof(rg_buf), &rg) == DS_OK);
    DS_CHECK(rg.loaded && rg.node_count == 4U && rg.edge_count == 4U);

    ds_route_t route = {};
    DS_CHECK(ds_route_compute(
        &rg,
        (ds_latlon_t){51.2550, 9.4130},
        (ds_latlon_t){51.2560, 9.4140},
        "Marktplatz",
        &route
    ) == DS_OK);
    DS_CHECK(route.active);
    DS_CHECK(route.pt_count == 3U);
    DS_CHECK_NEAR(route.total_dist_m, 181.0f, 2.0f);
    DS_CHECK(route.next_maneuver == DS_MANEUVER_RIGHT);
    DS_CHECK(strcmp(route.next_street, "Marktplatz") == 0);

    ds_route_update_progress(&rg, &route, (ds_latlon_t){51.2557, 9.4130});
    DS_CHECK(route.remaining_dist_m < route.total_dist_m);

    ds_route_clear(&route);
    ds_rg_free(&rg);

    /* Driven trail records points spaced >= 8m apart. */
    ds_driven_trail_t trail = {};
    ds_trail_reset(&trail);
    ds_trail_record(&trail, (ds_latlon_t){51.2550, 9.4130});
    ds_trail_record(&trail, (ds_latlon_t){51.25501, 9.4130}); /* ~1.1m: ignored */
    DS_CHECK(trail.count == 1U);
    ds_trail_record(&trail, (ds_latlon_t){51.2552, 9.4130}); /* ~22m: recorded */
    DS_CHECK(trail.count == 2U);

    /* 10. 4-wheel contact pitch/roll, bridge-edge outlier clamp, anti-sink floor & positive roll sign. */
    ds_chassis_sample_t cs_slope = ds_chassis_from_wheels(
        10.26f, 10.42f, /* FL, FR (+0.16m right higher over 1.6m track => +10% right slope) */
        10.00f, 10.16f, /* RL, RR (+0.26m front higher over 2.6m wheelbase => +10% uphill) */
        10.21f, 2.60f, 1.60f, true, false
    );
    DS_CHECK_NEAR(cs_slope.ground_y, 10.21f, 0.01f);
    DS_CHECK_NEAR(cs_slope.slope_fwd, 0.10f, 0.005f);
    DS_CHECK_NEAR(cs_slope.slope_right, 0.10f, 0.005f);

    /* Bridge-edge outlier clamp: if one wheel dips 5m off a bridge, chassis remains level on bridge! */
    ds_chassis_sample_t cs_br = ds_chassis_from_wheels(
        15.0f, 9.8f, /* FR dipped off bridge edge onto ground 5.2m below */
        15.0f, 15.0f,
        15.0f, 2.60f, 1.60f, true, true
    );
    DS_CHECK_NEAR(cs_br.ground_y, 15.0f, 0.01f);
    DS_CHECK_NEAR(cs_br.slope_right, 0.0f, 0.01f);

    /* Twisted/concave transition check: all 4 tilted wheel contact points on the resulting
     * chassis plane must remain >= their sampled surface heights (zero tire clipping!).
     */
    ds_chassis_sample_t cs_twist = ds_chassis_from_wheels(
        10.06f, 10.00f, /* FL slightly higher */
        10.00f, 10.06f, /* RR slightly higher (saddle/twist) */
        10.01f, 2.60f, 1.60f, true, false
    );
    float w_fl_h = cs_twist.ground_y + cs_twist.slope_fwd * 1.30f - cs_twist.slope_right * 0.80f;
    float w_fr_h = cs_twist.ground_y + cs_twist.slope_fwd * 1.30f + cs_twist.slope_right * 0.80f;
    float w_rl_h = cs_twist.ground_y - cs_twist.slope_fwd * 1.30f - cs_twist.slope_right * 0.80f;
    float w_rr_h = cs_twist.ground_y - cs_twist.slope_fwd * 1.30f + cs_twist.slope_right * 0.80f;
    DS_CHECK(w_fl_h >= 10.06f - 1e-4f);
    DS_CHECK(w_fr_h >= 10.00f - 1e-4f);
    DS_CHECK(w_rl_h >= 10.00f - 1e-4f);
    DS_CHECK(w_rr_h >= 10.06f - 1e-4f);

    /* Anti-sink floor + right-hand roll sign check:
     * When right side of road is higher (slope_right > 0), Rz(+roll) lifts local +X (right wheel) UP,
     * so roll_rad MUST be positive, and pos.y MUST NEVER lag below rising ground_y!
     */
    ds_vehicle_state_t anti = {};
    ds_vehicle_state_init(&anti, (ds_vec3_t){0.0f, 10.0f, 0.0f}, 0.0f);
    for (int i = 0; i < 40; ++i) {
        float rising_y = 10.0f + (float)(i + 1) * 0.12f;
        ds_vehicle_step_terrain(&anti, &def, &coast, rising_y, 0.10f, 0.10f, 0.02f);
        DS_CHECK(anti.pos.y >= rising_y - 1e-4f);
    }
    DS_CHECK(anti.pitch_rad > 0.05f);
    DS_CHECK(anti.roll_rad > 0.05f);

    /* 11. v0.6.6 Vehicle Parameters: PS power scaling, Manual-Assist, CVT, C cargo load & D bus type. */
    /* 11a. Engine Power (PS) scales BOTH acceleration and top speed monotonically (60 < 115 < 200 PS). */
    ds_vehicle_state_t p60 = {}, p115 = {}, p200 = {};
    ds_vehicle_state_init(&p60, (ds_vec3_t){0, 0, 0}, 0.0f);
    ds_vehicle_state_init(&p115, (ds_vec3_t){0, 0, 0}, 0.0f);
    ds_vehicle_state_init(&p200, (ds_vec3_t){0, 0, 0}, 0.0f);
    ds_vehicle_set_tuning(&p60, 60.0f, false, DS_BUS_CITY);
    ds_vehicle_set_tuning(&p115, 115.0f, false, DS_BUS_CITY);
    ds_vehicle_set_tuning(&p200, 200.0f, false, DS_BUS_CITY);
    for (int i = 0; i < 200; ++i) { /* 4.0 s acceleration */
        ds_vehicle_step(&p60, &def, &gas, 0.02f);
        ds_vehicle_step(&p115, &def, &gas, 0.02f);
        ds_vehicle_step(&p200, &def, &gas, 0.02f);
    }
    DS_CHECK(p115.speed_mps > p60.speed_mps * 1.25f);
    DS_CHECK(p200.speed_mps > p115.speed_mps * 1.15f);
    for (int i = 0; i < 2200; ++i) { /* +44 s approaching top speed */
        ds_vehicle_step(&p60, &def, &gas, 0.02f);
        ds_vehicle_step(&p115, &def, &gas, 0.02f);
        ds_vehicle_step(&p200, &def, &gas, 0.02f);
    }
    DS_CHECK(p115.speed_mps * 3.6f > p60.speed_mps * 3.6f + 15.0f);
    DS_CHECK(p200.speed_mps * 3.6f > p115.speed_mps * 3.6f + 15.0f);

    /* 11b. Manual with clutch assist: starts in 1st gear, accelerates without clutch, never stalls, shifts manually. */
    ds_vehicle_state_t mta = {};
    ds_vehicle_state_init(&mta, (ds_vec3_t){0, 0, 0}, 0.0f);
    ds_vehicle_set_transmission(&mta, DS_TRANS_MANUAL_ASSIST);
    DS_CHECK(mta.manual_gear == 1);
    ds_vehicle_input_t zero_in = {};
    for (int i = 0; i < 80; ++i) {
        ds_vehicle_step(&mta, &def, &zero_in, 0.02f);
    }
    DS_CHECK(!mta.stalled);
    DS_CHECK(mta.engine_rpm >= 750.0f);
    for (int i = 0; i < 150; ++i) {
        ds_vehicle_step(&mta, &def, &gas, 0.02f);
    }
    DS_CHECK(!mta.stalled);
    DS_CHECK(mta.speed_mps * 3.6f > 35.0f);
    float spd_g1 = mta.speed_mps;
    ds_vehicle_shift_up(&mta);
    DS_CHECK(mta.manual_gear == 2);
    for (int i = 0; i < 150; ++i) {
        ds_vehicle_step(&mta, &def, &gas, 0.02f);
    }
    DS_CHECK(!mta.stalled);
    DS_CHECK(mta.speed_mps > spd_g1 + 3.0f);

    /* 11c. Stepless CVT (AM scooter & L tractor): smooth continuous acceleration, single stepless gear, never stalls. */
    ds_vehicle_def_t scooter = {};
    ds_vehicle_def_init_builtin(&scooter, "city_scooter_am");
    ds_vehicle_state_t cvt = {};
    ds_vehicle_state_init(&cvt, (ds_vec3_t){0, 0, 0}, 0.0f);
    ds_vehicle_set_transmission(&cvt, DS_TRANS_CVT);
    ds_vehicle_set_tuning(&cvt, 15.0f, false, DS_BUS_CITY);
    for (int i = 0; i < 150; ++i) {
        ds_vehicle_step(&cvt, &scooter, &gas, 0.02f);
    }
    DS_CHECK(!cvt.stalled);
    DS_CHECK(cvt.auto_gear_num == 1U);
    DS_CHECK(cvt.speed_mps * 3.6f > 30.0f);
    DS_CHECK(cvt.engine_rpm > 2400.0f);

    /* 11d. Category C Cargo Load: loaded truck accelerates slower and brakes longer than empty truck. */
    ds_vehicle_def_t truck = {};
    ds_vehicle_def_init_builtin(&truck, "box_truck_c");
    ds_vehicle_state_t tr_empty = {}, tr_loaded = {};
    ds_vehicle_state_init(&tr_empty, (ds_vec3_t){0, 0, 0}, 0.0f);
    ds_vehicle_state_init(&tr_loaded, (ds_vec3_t){0, 0, 0}, 0.0f);
    ds_vehicle_set_tuning(&tr_empty, 280.0f, false, DS_BUS_CITY);
    ds_vehicle_set_tuning(&tr_loaded, 280.0f, true, DS_BUS_CITY);
    for (int i = 0; i < 200; ++i) {
        ds_vehicle_step(&tr_empty, &truck, &gas, 0.02f);
        ds_vehicle_step(&tr_loaded, &truck, &gas, 0.02f);
    }
    DS_CHECK(tr_empty.speed_mps > tr_loaded.speed_mps * 1.25f);
    /* Braking distance from 60 km/h: loaded truck needs longer distance to stop. */
    tr_empty.pos = (ds_vec3_t){0, 0, 0};
    tr_loaded.pos = (ds_vec3_t){0, 0, 0};
    tr_empty.speed_mps = 60.0f / 3.6f;
    tr_loaded.speed_mps = 60.0f / 3.6f;
    ds_vehicle_input_t full_brake = {.brake = 1.0f};
    for (int i = 0; i < 250; ++i) {
        ds_vehicle_step(&tr_empty, &truck, &full_brake, 0.02f);
        ds_vehicle_step(&tr_loaded, &truck, &full_brake, 0.02f);
    }
    DS_CHECK(fabsf(tr_loaded.pos.z) > fabsf(tr_empty.pos.z) * 1.12f);

    /* 11e. Category D Bus Type: intercity coach achieves substantially higher top speed than city bus. */
    ds_vehicle_def_t bus = {};
    ds_vehicle_def_init_builtin(&bus, "city_bus_d");
    ds_vehicle_state_t bus_city = {}, bus_inter = {};
    ds_vehicle_state_init(&bus_city, (ds_vec3_t){0, 0, 0}, 0.0f);
    ds_vehicle_state_init(&bus_inter, (ds_vec3_t){0, 0, 0}, 0.0f);
    ds_vehicle_set_tuning(&bus_city, 320.0f, false, DS_BUS_CITY);
    ds_vehicle_set_tuning(&bus_inter, 320.0f, false, DS_BUS_INTERCITY);
    for (int i = 0; i < 2000; ++i) {
        ds_vehicle_step(&bus_city, &bus, &gas, 0.02f);
        ds_vehicle_step(&bus_inter, &bus, &gas, 0.02f);
    }
    DS_CHECK(bus_inter.speed_mps * 3.6f > bus_city.speed_mps * 3.6f + 18.0f);
    DS_CHECK(bus_city.speed_mps * 3.6f < 84.0f);
    DS_CHECK(bus_inter.speed_mps * 3.6f > 95.0f);
}
