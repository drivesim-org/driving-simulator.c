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

EMSCRIPTEN_KEEPALIVE const char *ds_get_settings_json(void) {
    ds_settings_to_json(&g_app.settings, g_app.settings_json, sizeof(g_app.settings_json));
    return g_app.settings_json;
}

EMSCRIPTEN_KEEPALIVE void ds_load_settings_json(const char *json) {
    if (json == nullptr) return;
    ds_settings_from_json(&g_app.settings, json, strlen(json));
    ds_app_select_vehicle(&g_app, g_app.settings.selected_vehicle);
}

EMSCRIPTEN_KEEPALIVE void ds_set_time_mode(int mode) {
    if (mode >= 0 && mode <= DS_TIME_MANUAL_SLIDER) {
        g_app.settings.time_mode = (ds_time_mode_t)mode;
    }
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
}
EMSCRIPTEN_KEEPALIVE void ds_set_minimap_expanded(int expanded) {
    g_app.minimap_expanded = (expanded != 0);
}
EMSCRIPTEN_KEEPALIVE void ds_set_render_paused(int paused) {
    g_app.render_paused = (paused != 0);
}

int main(void) {
    if (ds_app_init(&g_app) != DS_OK) {
        fprintf(stderr, "[DriveSim] Initialization failed.\n");
        return 1;
    }
    printf("[DriveSim %s] Ready on Baunatal real OSM tiles.\n", DS_VERSION_STR);
    emscripten_set_main_loop(ds_main_loop, 0, true);
    return 0;
}

#else

int main(void) {
    printf("DriveSim %s native stub.\n", DS_VERSION_STR);
    return 0;
}

#endif /* __EMSCRIPTEN__ */
