/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — WebAssembly entry point and exported C23 API */

#include "app.h"
#include "i18n/changelog.h"
#include "i18n/i18n.h"

#include <stdio.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

static ds_app_t g_app = {};

static void ds_main_loop(void) {
    ds_app_frame(&g_app);
}

EMSCRIPTEN_KEEPALIVE const char *ds_get_version(void) { return DS_VERSION_STR; }

EMSCRIPTEN_KEEPALIVE const char *ds_get_i18n(int lang, int str_id) {
    return ds_i18n_get((ds_lang_t)lang, (ds_str_id_t)str_id);
}

EMSCRIPTEN_KEEPALIVE void ds_set_lang(int lang) {
    if (lang >= 0 && lang < DS_LANG_COUNT) {
        g_app.settings.lang = (ds_lang_t)lang;
    }
}

EMSCRIPTEN_KEEPALIVE int ds_get_lang(void) { return (int)g_app.settings.lang; }

EMSCRIPTEN_KEEPALIVE int ds_get_changelog_count(void) { return (int)ds_changelog_count(); }

EMSCRIPTEN_KEEPALIVE const char *ds_get_changelog_version(int idx) {
    const ds_changelog_entry_t *e = ds_changelog_get((size_t)idx);
    if (e == nullptr || e->version == nullptr) return "";
    return e->version;
}

EMSCRIPTEN_KEEPALIVE const char *ds_get_changelog_title(int idx, int lang) {
    const ds_changelog_entry_t *e = ds_changelog_get((size_t)idx);
    if (e == nullptr || lang < 0 || lang >= DS_LANG_COUNT) return "";
    return e->title[lang];
}

EMSCRIPTEN_KEEPALIVE const char *ds_get_changelog_body(int idx, int lang) {
    const ds_changelog_entry_t *e = ds_changelog_get((size_t)idx);
    if (e == nullptr || lang < 0 || lang >= DS_LANG_COUNT) return "";
    return e->body[lang];
}

EMSCRIPTEN_KEEPALIVE const char *ds_get_categories_json(void) {
    return ds_app_build_categories_json(&g_app);
}

EMSCRIPTEN_KEEPALIVE const char *ds_get_hud_json(void) {
    return ds_app_build_hud_json(&g_app);
}

EMSCRIPTEN_KEEPALIVE const char *ds_get_route_json(void) {
    return ds_app_build_route_json(&g_app);
}

EMSCRIPTEN_KEEPALIVE const char *ds_get_trail_json(void) {
    return ds_app_build_trail_json(&g_app);
}

EMSCRIPTEN_KEEPALIVE const char *ds_get_settings_json(void) {
    ds_settings_to_json(&g_app.settings, g_app.settings_json, sizeof(g_app.settings_json));
    return g_app.settings_json;
}

EMSCRIPTEN_KEEPALIVE void ds_load_settings_json(const char *json) {
    if (json == nullptr) return;
    ds_settings_from_json(&g_app.settings, json, strlen(json));
    ds_app_apply_settings(&g_app);
    ds_app_select_vehicle(&g_app, g_app.settings.selected_vehicle);
}

EMSCRIPTEN_KEEPALIVE void ds_set_time_mode(int mode) {
    if (mode >= 0 && mode <= DS_TIME_MANUAL_SLIDER) g_app.settings.time_mode = (ds_time_mode_t)mode;
}

EMSCRIPTEN_KEEPALIVE void ds_set_manual_hour(float hour) {
    g_app.settings.manual_hour = ds_clampf(hour, 0.0f, 24.0f);
}

EMSCRIPTEN_KEEPALIVE void ds_set_audio_enabled(int enabled) {
    g_app.settings.audio_enabled = (enabled != 0);
}

EMSCRIPTEN_KEEPALIVE void ds_set_camera_mode(int mode) {
    if (mode >= 0 && mode < DS_CAM_COUNT) {
        g_app.settings.camera_mode = (ds_camera_mode_t)mode;
        ds_camera_reset_look(&g_app.camera);
    }
}

EMSCRIPTEN_KEEPALIVE void ds_set_utc_clock(int year, int month, int day, double hour_utc) {
    g_app.utc_now = (ds_utc_datetime_t){year, month, day, hour_utc};
}

EMSCRIPTEN_KEEPALIVE void ds_set_screen(int screen) {
    if (screen >= 0 && screen <= DS_SCREEN_DRIVING) {
        g_app.screen = (ds_screen_t)screen;
        if (g_app.screen == DS_SCREEN_DRIVING) {
            ds_app_start_driving(&g_app);
        }
    }
}

EMSCRIPTEN_KEEPALIVE void ds_select_vehicle(const char *vehicle_id) {
    ds_app_select_vehicle(&g_app, vehicle_id);
}

EMSCRIPTEN_KEEPALIVE void ds_on_gps_position(double lat, double lon) {
    ds_app_on_gps_position(&g_app, lat, lon);
}

EMSCRIPTEN_KEEPALIVE void ds_on_gps_fallback(void) {
    ds_app_on_gps_fallback(&g_app);
}

EMSCRIPTEN_KEEPALIVE void ds_input_analog(float throttle, float brake, float steer, int horn) {
    g_app.input.throttle = throttle;
    g_app.input.brake = brake;
    g_app.input.steer = steer;
    g_app.input.horn = (horn != 0);
}

EMSCRIPTEN_KEEPALIVE void ds_input_analog_v2(float throttle, float brake, float clutch, float steer, int horn) {
    g_app.input.throttle = throttle;
    g_app.input.brake = brake;
    g_app.input.clutch = clutch;
    g_app.input.steer = steer;
    g_app.input.horn = (horn != 0);
}

EMSCRIPTEN_KEEPALIVE void ds_action_handbrake(void) { ds_vehicle_toggle_handbrake(&g_app.vehicle); }
EMSCRIPTEN_KEEPALIVE void ds_action_blinker_left(void) { ds_vehicle_lights_toggle_left(&g_app.vehicle.lights); }
EMSCRIPTEN_KEEPALIVE void ds_action_blinker_right(void) { ds_vehicle_lights_toggle_right(&g_app.vehicle.lights); }
EMSCRIPTEN_KEEPALIVE void ds_action_hazard(void) { ds_vehicle_lights_toggle_hazard(&g_app.vehicle.lights); }
EMSCRIPTEN_KEEPALIVE void ds_action_low_beam(void) { ds_vehicle_lights_toggle_low_beam(&g_app.vehicle.lights); }
EMSCRIPTEN_KEEPALIVE void ds_action_high_beam(void) { ds_vehicle_lights_toggle_high_beam(&g_app.vehicle.lights); }
EMSCRIPTEN_KEEPALIVE void ds_action_cruise(void) { ds_vehicle_toggle_cruise(&g_app.vehicle); }
EMSCRIPTEN_KEEPALIVE void ds_action_cruise_adj(float delta) { ds_vehicle_adjust_cruise(&g_app.vehicle, delta); }
EMSCRIPTEN_KEEPALIVE void ds_action_cycle_camera(void) {
    g_app.settings.camera_mode = (ds_camera_mode_t)((g_app.settings.camera_mode + 1U) % DS_CAM_COUNT);
    ds_camera_reset_look(&g_app.camera);
}

/* v0.2.0 Manual transmission & driving settings */
EMSCRIPTEN_KEEPALIVE void ds_action_shift_up(void) { ds_vehicle_shift_up(&g_app.vehicle); }
EMSCRIPTEN_KEEPALIVE void ds_action_shift_down(void) { ds_vehicle_shift_down(&g_app.vehicle); }
EMSCRIPTEN_KEEPALIVE void ds_action_set_gear(int gear) { ds_vehicle_set_manual_gear(&g_app.vehicle, (int8_t)gear); }
EMSCRIPTEN_KEEPALIVE void ds_action_restart_engine(void) { ds_vehicle_restart_engine(&g_app.vehicle); }

EMSCRIPTEN_KEEPALIVE void ds_set_transmission(int mode) {
    if (mode >= 0 && mode < (int)DS_TRANS_COUNT) {
        g_app.settings.transmission = (ds_transmission_t)mode;
        ds_app_apply_settings(&g_app);
    }
}

EMSCRIPTEN_KEEPALIVE void ds_set_vehicle_tuning(int trans_mode, int engine_ps, int truck_loaded, int bus_type) {
    if (trans_mode >= 0 && trans_mode < (int)DS_TRANS_COUNT) {
        g_app.settings.transmission = (ds_transmission_t)trans_mode;
    }
    if (engine_ps >= 0 && engine_ps <= 1200) {
        g_app.settings.engine_power_ps = (uint16_t)engine_ps;
    }
    g_app.settings.truck_loaded = (truck_loaded != 0);
    g_app.settings.bus_type = (bus_type == (int)DS_BUS_INTERCITY) ? DS_BUS_INTERCITY : DS_BUS_CITY;
    ds_app_apply_settings(&g_app);
}

EMSCRIPTEN_KEEPALIVE void ds_set_engine_power(int pct) {
    if (pct < 50) pct = 50;
    if (pct > 200) pct = 200;
    g_app.settings.engine_power_pct = (uint16_t)pct;
    ds_app_apply_settings(&g_app);
}

EMSCRIPTEN_KEEPALIVE void ds_set_gfx_quality(int q) {
    if (q >= 0 && q <= DS_GFX_HIGH) {
        g_app.settings.gfx_quality = (ds_gfx_quality_t)q;
        ds_app_apply_settings(&g_app);
    }
}

EMSCRIPTEN_KEEPALIVE void ds_set_shadows(int on) { g_app.settings.shadows_enabled = (on != 0); }
EMSCRIPTEN_KEEPALIVE void ds_set_antialias(int on) { g_app.settings.antialias_enabled = (on != 0); }
EMSCRIPTEN_KEEPALIVE void ds_set_satellite(int on) {
    g_app.settings.satellite_layer = (on != 0);
    ds_app_apply_settings(&g_app);
}
EMSCRIPTEN_KEEPALIVE void ds_set_virtual_mirrors(int on) { g_app.settings.virtual_mirrors = (on != 0); }
EMSCRIPTEN_KEEPALIVE void ds_action_toggle_mirrors(void) {
    g_app.settings.virtual_mirrors = !g_app.settings.virtual_mirrors;
}
EMSCRIPTEN_KEEPALIVE void ds_set_smart_look(int on) { g_app.settings.smart_cockpit_look = (on != 0); }
EMSCRIPTEN_KEEPALIVE void ds_set_cockpit_opacity(float alpha) {
    g_app.settings.cockpit_opacity = ds_clampf(alpha, 0.25f, 1.0f);
}
EMSCRIPTEN_KEEPALIVE void ds_set_seat_fov(float x, float y, float z, float fov) {
    g_app.settings.seat_x = ds_clampf(x, -0.25f, 0.25f);
    g_app.settings.seat_y = ds_clampf(y, -0.20f, 0.25f);
    g_app.settings.seat_z = ds_clampf(z, -0.30f, 0.30f);
    g_app.settings.cockpit_fov = ds_clampf(fov, 50.0f, 90.0f);
}
EMSCRIPTEN_KEEPALIVE void ds_set_poi_mask(int mask) { g_app.settings.poi_filter_mask = (uint16_t)((unsigned)mask & DS_POI_MASK_ALL); }
EMSCRIPTEN_KEEPALIVE void ds_set_poi_3d(int on) { g_app.settings.poi_3d_markers = (on != 0); }
EMSCRIPTEN_KEEPALIVE void ds_set_voice_guidance(int on) { g_app.settings.voice_guidance = (on != 0); }
EMSCRIPTEN_KEEPALIVE void ds_set_controls_opacity(float alpha) {
    g_app.settings.controls_opacity = ds_clampf(alpha, 0.20f, 1.0f);
}
EMSCRIPTEN_KEEPALIVE void ds_set_minimap_rect(float css_x, float css_y, float css_size) {
    ds_hud_set_minimap_rect(&g_app.renderer.hud, css_x, css_y, css_size);
}

/* v0.2.0 Camera look, Schulterblick & Photo Mode (F) */
EMSCRIPTEN_KEEPALIVE void ds_cam_free_look(float dyaw, float dpitch) {
    ds_camera_add_free_look(&g_app.camera, dyaw, dpitch);
}
EMSCRIPTEN_KEEPALIVE void ds_cam_reset_look(void) { ds_camera_reset_look(&g_app.camera); }
EMSCRIPTEN_KEEPALIVE void ds_cam_shoulder(int dir) {
    ds_camera_set_shoulder(&g_app.camera, (int8_t)dir);
    if (dir != 0) ds_stvo_note_shoulder_check(&g_app.stvo);
}
EMSCRIPTEN_KEEPALIVE void ds_action_toggle_photo(void) {
    ds_camera_set_photo_mode(&g_app.camera, !g_app.camera.photo_mode, &g_app.vehicle);
}
EMSCRIPTEN_KEEPALIVE void ds_photo_move(float fwd, float right, float up, int fast) {
    g_app.photo_fwd = fwd;
    g_app.photo_right = right;
    g_app.photo_up = up;
    g_app.photo_fast = (fast != 0);
}

/* v0.2.0 Teleport & Route Advisor A->B */
EMSCRIPTEN_KEEPALIVE void ds_teleport_geo(double lat, double lon) {
    ds_app_teleport_geo(&g_app, lat, lon);
}
EMSCRIPTEN_KEEPALIVE int ds_teleport_screen(float ndc_x, float ndc_y) {
    return ds_app_teleport_screen(&g_app, ndc_x, ndc_y) ? 1 : 0;
}
EMSCRIPTEN_KEEPALIVE int ds_route_to(double lat, double lon, const char *label) {
    return ds_app_route_to(&g_app, lat, lon, label) ? 1 : 0;
}
EMSCRIPTEN_KEEPALIVE void ds_action_route_clear(void) {
    ds_app_route_clear(&g_app);
}
EMSCRIPTEN_KEEPALIVE void ds_set_render_paused(int paused) {
    g_app.render_paused = (paused != 0);
}

/* v0.3.0 AI Traffic, Pedestrians, StVO Rules Engine & TÜV Practical Exam */
EMSCRIPTEN_KEEPALIVE const char *ds_get_violations_json(void) {
    return ds_app_build_violations_json(&g_app);
}
EMSCRIPTEN_KEEPALIVE const char *ds_get_traffic_json(void) {
    return ds_app_build_traffic_json(&g_app);
}
EMSCRIPTEN_KEEPALIVE void ds_set_traffic_density(int density) {
    if (density < 0) density = 0;
    if (density > 3) density = 3;
    g_app.settings.traffic_density = (uint8_t)density;
    if (density == 0) {
        ds_ai_traffic_clear(&g_app.traffic);
        ds_pedestrians_clear(&g_app.pedestrians);
    }
}
EMSCRIPTEN_KEEPALIVE void ds_set_stvo_instructor(int on) {
    g_app.settings.stvo_instructor = (on != 0);
}
EMSCRIPTEN_KEEPALIVE void ds_action_start_exam(void) {
    ds_stvo_start_exam(&g_app.stvo);
}
EMSCRIPTEN_KEEPALIVE void ds_action_stop_exam(void) {
    ds_stvo_stop_exam(&g_app.stvo);
}
EMSCRIPTEN_KEEPALIVE void ds_action_reset_stvo(void) {
    ds_stvo_reset_session(&g_app.stvo);
}

/* v0.4.0 Dynamic Weather, RSA 21 Roadworks & Public Transit */
EMSCRIPTEN_KEEPALIVE const char *ds_get_env_json(void) {
    return ds_app_build_env_json(&g_app);
}
EMSCRIPTEN_KEEPALIVE void ds_set_weather_mode(int mode) {
    if (mode < 0) mode = 0;
    if (mode >= (int)DS_WEATHER_MODE_COUNT) mode = 0;
    g_app.settings.weather_mode = (uint8_t)mode;
    ds_weather_set_mode(&g_app.weather, (ds_weather_mode_t)mode);
}
EMSCRIPTEN_KEEPALIVE void ds_action_cycle_weather(void) {
    uint8_t next = (uint8_t)((g_app.settings.weather_mode + 1U) % 4U);
    g_app.settings.weather_mode = next;
    ds_weather_set_mode(&g_app.weather, (ds_weather_mode_t)next);
}
EMSCRIPTEN_KEEPALIVE void ds_set_live_weather(int wmo_code, float temp_c, float wind_kmh) {
    ds_weather_set_live_wmo(&g_app.weather, wmo_code, temp_c, wind_kmh);
}
EMSCRIPTEN_KEEPALIVE void ds_set_roadworks_enabled(int on) {
    g_app.settings.roadworks_enabled = (on != 0);
    if (!g_app.settings.roadworks_enabled) {
        ds_roadworks_clear(&g_app.roadworks);
    }
}
EMSCRIPTEN_KEEPALIVE void ds_set_transit_enabled(int on) {
    g_app.settings.transit_enabled = (on != 0);
    if (!g_app.settings.transit_enabled) {
        ds_transit_clear(&g_app.transit);
    }
}

/* v0.5.0 License Categories BE/C & Driving School Maneuvers (Grundfahraufgaben) */
EMSCRIPTEN_KEEPALIVE void ds_set_category(int cat_id) {
    if (cat_id >= 0 && cat_id < (int)DS_LIC_COUNT) {
        g_app.selected_category = (ds_license_cat_id_t)cat_id;
    }
}
EMSCRIPTEN_KEEPALIVE void ds_action_start_maneuver(int kind) {
    ds_app_start_maneuver(&g_app, (ds_maneuver_kind_t)kind);
}
EMSCRIPTEN_KEEPALIVE void ds_action_stop_maneuver(void) {
    ds_app_stop_maneuver(&g_app);
}

/* v0.7.0 Modular TheoryExamPack, Theory Lessons, Smart Study & German TÜV Mock Exam */
EMSCRIPTEN_KEEPALIVE void ds_theory_load_pack(const char *cat_code) {
    ds_app_load_theory_pack(&g_app, cat_code);
}
EMSCRIPTEN_KEEPALIVE void ds_theory_set_modal_open(int open) {
    g_app.theory_modal_open = (open != 0);
}
EMSCRIPTEN_KEEPALIVE int ds_theory_start_session(int mode, const char *topic_filter, unsigned int seed) {
    ds_theory_mode_t m = (mode >= 0 && mode <= 2) ? (ds_theory_mode_t)mode : DS_THEORY_MODE_LESSON;
    g_app.theory_pending_mode = m;
    g_app.theory_pending_topic[0] = '\0';
    if (topic_filter != nullptr && topic_filter[0] != '\0') {
        size_t n = strlen(topic_filter);
        if (n >= sizeof(g_app.theory_pending_topic)) n = sizeof(g_app.theory_pending_topic) - 1U;
        memcpy(g_app.theory_pending_topic, topic_filter, n);
        g_app.theory_pending_topic[n] = '\0';
    }
    if (g_app.theory_pack.total_questions == 0U) {
        g_app.theory_pending_start = true;
        return 0;
    }
    g_app.theory_pending_start = false;
    return ds_theory_session_start(&g_app.theory_session, &g_app.theory_pack, m, topic_filter, (uint32_t)seed) == DS_OK ? 1 : 0;
}
EMSCRIPTEN_KEEPALIVE int ds_theory_toggle_choice(int choice_idx) {
    if (choice_idx < 0 || choice_idx >= DS_EXAM_MAX_CHOICES) return 0;
    return ds_theory_session_toggle_choice(&g_app.theory_session, (uint8_t)choice_idx) ? 1 : 0;
}
EMSCRIPTEN_KEEPALIVE void ds_theory_toggle_flag(void) {
    ds_theory_session_toggle_flag(&g_app.theory_session);
}
EMSCRIPTEN_KEEPALIVE int ds_theory_goto(int index) {
    if (index < 0) return 0;
    return ds_theory_session_goto(&g_app.theory_session, (uint16_t)index) ? 1 : 0;
}
EMSCRIPTEN_KEEPALIVE int ds_theory_check_current(void) {
    return ds_theory_session_check_current(&g_app.theory_session) ? 1 : 0;
}
EMSCRIPTEN_KEEPALIVE void ds_theory_submit(void) {
    ds_theory_session_submit(&g_app.theory_session);
}
EMSCRIPTEN_KEEPALIVE const char *ds_theory_get_state_json(void) {
    return ds_app_build_theory_json(&g_app);
}
EMSCRIPTEN_KEEPALIVE void ds_theory_load_mastery_json(const char *json) {
    if (json != nullptr) {
        ds_theory_session_load_mastery_json(&g_app.theory_session, json, strlen(json));
    }
}
EMSCRIPTEN_KEEPALIVE const char *ds_theory_get_mastery_json(void) {
    return ds_app_build_mastery_json(&g_app);
}

/* v0.8.0 Autonomous StVO Demo Drive, Guided Street Tours & Custom Favorite Routes */
EMSCRIPTEN_KEEPALIVE void ds_autopilot_start_demo(void) {
    ds_app_autopilot_start_demo(&g_app);
}
EMSCRIPTEN_KEEPALIVE void ds_autopilot_set_enabled(int enabled) {
    ds_app_autopilot_set_enabled(&g_app, enabled != 0);
}
EMSCRIPTEN_KEEPALIVE const char *ds_tour_get_catalog_json(void) {
    return ds_app_build_tour_catalog_json(&g_app);
}
EMSCRIPTEN_KEEPALIVE int ds_tour_start_builtin(int tour_idx, int auto_drive) {
    return ds_app_tour_start_builtin(&g_app, tour_idx, auto_drive != 0) ? 1 : 0;
}
EMSCRIPTEN_KEEPALIVE int ds_tour_start_custom_json(const char *json, int teleport_start) {
    if (json == nullptr) return 0;
    return ds_app_tour_start_custom_json(&g_app, json, strlen(json), teleport_start != 0) ? 1 : 0;
}
EMSCRIPTEN_KEEPALIVE int ds_tour_skip_stop(void) {
    return ds_app_tour_skip_stop(&g_app) ? 1 : 0;
}
EMSCRIPTEN_KEEPALIVE void ds_tour_stop(void) {
    ds_app_tour_stop(&g_app);
}
EMSCRIPTEN_KEEPALIVE const char *ds_tour_get_state_json(void) {
    return ds_app_build_tour_state_json(&g_app);
}

int main(void) {
    if (ds_app_init(&g_app) != DS_OK) {
        fprintf(stderr, "[DriveSim] Initialization failed.\n");
        return 1;
    }
    printf("[DriveSim %s] Ready on Baunatal-Kassel OSM+DEM tiles.\n", DS_VERSION_STR);
    emscripten_set_main_loop(ds_main_loop, 0, true);
    return 0;
}

#else

int main(void) {
    printf("DriveSim %s native stub.\n", DS_VERSION_STR);
    return 0;
}

#endif /* __EMSCRIPTEN__ */
