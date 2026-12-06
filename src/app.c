/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Top-level application state & C23 simulation loop */

#include "app.h"

#ifdef __EMSCRIPTEN__

#include "map/snap_to_road.h"

#include <emscripten.h>
#include <emscripten/fetch.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const DS_TILES_BASE_URL = "https://drivesim-org.github.io/driving-simulator.c";

/* Baunatal built map bounding box (matches Map Builder manifest). */
static const ds_geo_bounds_t DS_BAUNATAL_BOUNDS = {
    .min_lat = 51.238,
    .max_lat = 51.278,
    .min_lon = 9.392,
    .max_lon = 9.448,
};

static void on_profile_fetched(emscripten_fetch_t *fetch) {
    ds_app_t *app = (ds_app_t *)fetch->userData;
    if (app != nullptr && fetch->numBytes > 0) {
        ds_country_profile_parse_json(fetch->data, (size_t)fetch->numBytes, &app->country);
    }
    emscripten_fetch_close(fetch);
}

static void on_signs_atlas_fetched(emscripten_fetch_t *fetch) {
    ds_app_t *app = (ds_app_t *)fetch->userData;
    if (app != nullptr && fetch->numBytes > 0) {
        ds_renderer_set_signs_atlas(&app->renderer, (const uint8_t *)fetch->data, (size_t)fetch->numBytes);
    }
    emscripten_fetch_close(fetch);
}

static void on_vehicle_json_fetched(emscripten_fetch_t *fetch) {
    ds_app_t *app = (ds_app_t *)fetch->userData;
    if (app != nullptr && fetch->numBytes > 0) {
        ds_vehicle_def_parse_json(fetch->data, (size_t)fetch->numBytes, &app->vehicle_def);
    }
    emscripten_fetch_close(fetch);
}

static void on_vehicle_glb_fetched(emscripten_fetch_t *fetch) {
    ds_app_t *app = (ds_app_t *)fetch->userData;
    if (app != nullptr && fetch->numBytes > 0) {
        ds_renderer_set_vehicle_glb(&app->renderer, (const uint8_t *)fetch->data, (size_t)fetch->numBytes);
    }
    emscripten_fetch_close(fetch);
}

static void on_fetch_noop_error(emscripten_fetch_t *fetch) {
    emscripten_fetch_close(fetch);
}

static void fetch_asset(const char *url, void (*on_ok)(emscripten_fetch_t *), ds_app_t *app) {
    emscripten_fetch_attr_t attr;
    emscripten_fetch_attr_init(&attr);
    strcpy(attr.requestMethod, "GET");
    attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY;
    attr.onsuccess = on_ok;
    attr.onerror = on_fetch_noop_error;
    attr.userData = app;
    emscripten_fetch(&attr, url);
}

static void try_snap_to_road(ds_app_t *app) {
    ds_snap_result_t best = {};
    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        const ds_tile_slot_t *slot = &app->tiles.slots[i];
        if (slot->state != DS_TILE_READY) continue;
        ds_vec3_t toff = ds_tile_mgr_slot_offset(&app->tiles, slot);
        ds_snap_query_tile(&slot->data, toff, app->vehicle.pos, &app->country, &best);
    }

    if (best.found) {
        app->vehicle.pos = best.pos;
        app->vehicle.yaw_rad = best.yaw_rad;
        app->vehicle.speed_mps = 0.0f;
        app->vehicle.steer_angle_rad = 0.0f;
        ds_camera_reset(&app->camera, &app->vehicle);
        if (best.street_name[0] != '\0') {
            memcpy(app->current_street, best.street_name, sizeof(app->current_street));
        }
        app->pending_snap = false;
        app->snapped_once = true;
    }
}

void ds_app_select_vehicle(ds_app_t *app, const char *vehicle_id) {
    if (app == nullptr || vehicle_id == nullptr || vehicle_id[0] == '\0') return;

    size_t len = strlen(vehicle_id);
    if (len >= sizeof(app->settings.selected_vehicle)) len = sizeof(app->settings.selected_vehicle) - 1U;
    memcpy(app->settings.selected_vehicle, vehicle_id, len);
    app->settings.selected_vehicle[len] = '\0';

    ds_vehicle_def_init_builtin(&app->vehicle_def, app->settings.selected_vehicle);

    char cfg_url[160];
    snprintf(cfg_url, sizeof(cfg_url), "assets/vehicles/%s/vehicle.json", app->settings.selected_vehicle);
    fetch_asset(cfg_url, on_vehicle_json_fetched, app);

    char glb_url[160];
    snprintf(glb_url, sizeof(glb_url), "assets/vehicles/%s/model.glb", app->settings.selected_vehicle);
    fetch_asset(glb_url, on_vehicle_glb_fetched, app);
}

void ds_app_on_gps_position(ds_app_t *app, double lat, double lon) {
    if (app == nullptr) return;
    ds_latlon_t ll = {lat, lon};
    if (ds_geo_in_bounds(ll, DS_BAUNATAL_BOUNDS)) {
        app->target_spawn = ll;
        ds_tile_mgr_set_origin(&app->tiles, ll);
        ds_vehicle_state_init(&app->vehicle, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
        app->pending_snap = true;
        app->snapped_once = false;
        app->notice_str_id = (int)DS_STR_GPS_SNAPPED_NOTICE;
        app->notice_timer = 5.5f;
        ds_tile_mgr_update(&app->tiles, app->vehicle.pos);
        try_snap_to_road(app);
    } else {
        ds_app_on_gps_fallback(app);
    }
}

void ds_app_on_gps_fallback(ds_app_t *app) {
    if (app == nullptr) return;
    ds_latlon_t def_ll = {DS_BAUNATAL_DEFAULT_LAT, DS_BAUNATAL_DEFAULT_LON};
    app->target_spawn = def_ll;
    ds_tile_mgr_set_origin(&app->tiles, def_ll);
    ds_vehicle_state_init(&app->vehicle, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
    memcpy(app->current_street, "Friedrich-Ebert-Allee", 22);
    app->pending_snap = true;
    app->snapped_once = false;
    app->notice_str_id = (int)DS_STR_GPS_FALLBACK_NOTICE;
    app->notice_timer = 7.0f;
    ds_tile_mgr_update(&app->tiles, app->vehicle.pos);
    try_snap_to_road(app);
}

void ds_app_start_driving(ds_app_t *app) {
    if (app == nullptr) return;
    app->screen = DS_SCREEN_DRIVING;
    if (!app->snapped_once) {
        try_snap_to_road(app);
    }
    ds_camera_reset(&app->camera, &app->vehicle);
}

ds_result_t ds_app_init(ds_app_t *app) {
    if (app == nullptr) return DS_ERR_INVALID_ARG;
    *app = (ds_app_t){};

    ds_country_profile_init_de(&app->country);
    ds_settings_init_defaults(&app->settings);
    app->utc_now = (ds_utc_datetime_t){2026, 6, 21, 10.5};
    app->screen = DS_SCREEN_CATEGORY;
    app->selected_category = DS_LIC_B;
    app->target_spawn = (ds_latlon_t){DS_BAUNATAL_DEFAULT_LAT, DS_BAUNATAL_DEFAULT_LON};
    memcpy(app->current_street, "Friedrich-Ebert-Allee", 22);

    if (ds_gl_ctx_init(&app->gl, "#canvas") != DS_OK) {
        return DS_ERR_UNSUPPORTED;
    }
    if (ds_renderer_init(&app->renderer) != DS_OK) {
        return DS_ERR_UNSUPPORTED;
    }

    ds_tile_mgr_init(&app->tiles, DS_TILES_BASE_URL, app->target_spawn, &app->country);
    ds_vehicle_state_init(&app->vehicle, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
    ds_camera_reset(&app->camera, &app->vehicle);
    app->pending_snap = true;

    /* Fetch modular external assets (country profile, German StVO sign atlas, default vehicle .glb). */
    fetch_asset("assets/rules/DE/profile.json", on_profile_fetched, app);
    fetch_asset("assets/signs/DE/atlas.png", on_signs_atlas_fetched, app);
    ds_app_select_vehicle(app, app->settings.selected_vehicle);

    /* Begin streaming Baunatal tiles right away so the real 3D city appears behind the start screens. */
    ds_tile_mgr_update(&app->tiles, app->vehicle.pos);
    app->last_time_s = emscripten_get_now() * 0.001;
    return DS_OK;
}

static void update_current_street(ds_app_t *app) {
    ds_snap_result_t best = {};
    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        const ds_tile_slot_t *slot = &app->tiles.slots[i];
        if (slot->state != DS_TILE_READY) continue;
        ds_vec3_t toff = ds_tile_mgr_slot_offset(&app->tiles, slot);
        ds_snap_query_tile(&slot->data, toff, app->vehicle.pos, &app->country, &best);
    }
    if (best.found && best.street_name[0] != '\0') {
        memcpy(app->current_street, best.street_name, sizeof(app->current_street));
    }
}

void ds_app_frame(ds_app_t *app) {
    if (app == nullptr) return;
    if (app->render_paused) {
        app->last_time_s = emscripten_get_now() * 0.001;
        return;
    }
    ds_gl_ctx_resize(&app->gl, "#canvas");

    double now_s = emscripten_get_now() * 0.001;
    float dt = (float)(now_s - app->last_time_s);
    app->last_time_s = now_s;
    dt = ds_clampf(dt, 0.001f, 0.05f);
    app->sim_time_s += (double)dt;

    if (app->screen == DS_SCREEN_DRIVING && app->notice_timer > 0.0f) {
        app->notice_timer -= dt;
        if (app->notice_timer <= 0.0f) {
            app->notice_timer = 0.0f;
            app->notice_str_id = 0;
        }
    }

    /* Stream nearby 3x3 Baunatal .dsmt tiles around player. */
    ds_tile_mgr_update(&app->tiles, app->vehicle.pos);
    if (app->tiles.newly_loaded_flag) {
        app->tiles.newly_loaded_flag = false;
        if (app->pending_snap) {
            try_snap_to_road(app);
        }
    }

    float aspect = app->gl.height > 0 ? ((float)app->gl.width / (float)app->gl.height) : 1.77f;

    if (app->screen == DS_SCREEN_DRIVING) {
        ds_vehicle_step(&app->vehicle, &app->vehicle_def, &app->input, dt);
        if (app->vehicle.lights.click_pulse) {
            app->pending_click_audio = true;
        }
        for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
            const ds_tile_slot_t *slot = &app->tiles.slots[i];
            if (slot->state != DS_TILE_READY) continue;
            ds_vec3_t toff = ds_tile_mgr_slot_offset(&app->tiles, slot);
            ds_vehicle_collide_tile_buildings(&app->vehicle, &app->vehicle_def, &slot->data, toff);
        }
        /* Refresh displayed street name twice per second. */
        if ((app->tiles.frame_counter % 30U) == 0U) {
            update_current_street(app);
        }
        ds_camera_update(&app->camera, app->settings.camera_mode, &app->vehicle, &app->vehicle_def, aspect, dt);
    } else {
        /* Gentle showroom orbit around the vehicle on Baunatal's real streets during menu screens. */
        app->preview_angle += dt * 0.28f;
        /* Focus rear-3/4 angle on vehicle selection screen so the car + maureranton.com bumper shine. */
        float ang = (app->screen == DS_SCREEN_VEHICLE)
            ? (app->vehicle.yaw_rad + sinf(app->preview_angle) * 0.72f)
            : (app->vehicle.yaw_rad + app->preview_angle * 0.5f);
        float dist = (app->screen == DS_SCREEN_VEHICLE) ? 6.2f : 11.0f;
        float h = (app->screen == DS_SCREEN_VEHICLE) ? 2.15f : 4.2f;
        ds_vec3_t eye = {
            app->vehicle.pos.x + sinf(ang) * dist,
            app->vehicle.pos.y + h,
            app->vehicle.pos.z + cosf(ang) * dist,
        };
        ds_vec3_t target = {app->vehicle.pos.x, app->vehicle.pos.y + 0.85f, app->vehicle.pos.z};
        app->camera.eye = eye;
        app->camera.target = target;
        app->camera.view = ds_mat4_look_at(eye, target, (ds_vec3_t){0, 1, 0});
        app->camera.proj = ds_mat4_perspective(52.0f * DS_DEG2RAD_F, aspect, 0.15f, 900.0f);
        app->camera.vp = ds_mat4_mul(app->camera.proj, app->camera.view);
        /* Reuse camera update inverse VP cleanly via a simple basis rebuild. */
        ds_vec3_t f = ds_vec3_norm(ds_vec3_sub(target, eye));
        ds_vec3_t r = ds_vec3_norm(ds_vec3_cross(f, (ds_vec3_t){0, 1, 0}));
        ds_vec3_t u = ds_vec3_cross(r, f);
        float th = tanf(52.0f * DS_DEG2RAD_F * 0.5f);
        ds_vec3_t rx = ds_vec3_scale(r, th * aspect);
        ds_vec3_t uy = ds_vec3_scale(u, th);
        app->camera.inv_vp = (ds_mat4_t){.m = {
            rx.x, rx.y, rx.z, 0,
            uy.x, uy.y, uy.z, 0,
            f.x,  f.y,  f.z,  0,
            0,    0,    0,    1,
        }};
    }

    ds_latlon_t cur_ll = ds_local_to_geo(&app->tiles.world_origin, app->vehicle.pos);
    ds_sun_state_t sun = ds_sun_compute(
        app->settings.time_mode,
        cur_ll,
        app->utc_now,
        app->settings.manual_hour
    );

    ds_renderer_draw_frame(
        &app->renderer,
        &app->gl,
        &app->camera,
        &sun,
        &app->tiles,
        &app->country,
        &app->vehicle,
        &app->vehicle_def,
        app->screen == DS_SCREEN_DRIVING ? app->settings.camera_mode : DS_CAM_CHASE,
        app->sim_time_s,
        app->screen == DS_SCREEN_DRIVING,
        app->minimap_expanded
    );
}

static void json_escape(const char *src, char *dst, size_t cap) {
    if (cap == 0) return;
    size_t o = 0;
    for (size_t i = 0; src != nullptr && src[i] != '\0' && o + 2U < cap; ++i) {
        char c = src[i];
        if (c == '"' || c == '\\') {
            dst[o++] = '\\';
            dst[o++] = c;
        } else if ((unsigned char)c >= 0x20U) {
            dst[o++] = c;
        }
    }
    dst[o] = '\0';
}

const char *ds_app_build_hud_json(ds_app_t *app) {
    if (app == nullptr) return "{}";
    ds_latlon_t ll = ds_local_to_geo(&app->tiles.world_origin, app->vehicle.pos);
    const char *gear_ch = (app->vehicle.gear == DS_GEAR_R) ? "R" : ((app->vehicle.gear == DS_GEAR_N) ? "N" : "D");
    const char *notice_raw = app->notice_str_id > 0 ? ds_i18n_get(app->settings.lang, (ds_str_id_t)app->notice_str_id) : "";

    char street_esc[96];
    char notice_esc[192];
    json_escape(app->current_street, street_esc, sizeof(street_esc));
    json_escape(notice_raw, notice_esc, sizeof(notice_esc));

    bool click = app->pending_click_audio;
    app->pending_click_audio = false;

    snprintf(
        app->hud_json, sizeof(app->hud_json),
        "{\"screen\":%u,\"speed_kmh\":%.1f,\"rpm\":%.0f,\"gear\":\"%s\",\"gear_num\":%u,"
        "\"handbrake\":%s,\"cruise_on\":%s,\"cruise_kmh\":%.0f,"
        "\"blink_l\":%s,\"blink_r\":%s,\"hazard\":%s,\"low_beam\":%s,\"high_beam\":%s,"
        "\"brake\":%s,\"horn\":%s,\"click\":%s,\"cam\":%u,"
        "\"lat\":%.6f,\"lon\":%.6f,\"tiles\":%u,\"street\":\"%s\",\"notice\":\"%s\"}",
        (unsigned)app->screen,
        (double)(fabsf(app->vehicle.speed_mps) * 3.6f),
        (double)app->vehicle.engine_rpm,
        gear_ch,
        (unsigned)app->vehicle.auto_gear_num,
        app->vehicle.handbrake ? "true" : "false",
        app->vehicle.cruise_active ? "true" : "false",
        (double)app->vehicle.cruise_target_kmh,
        ds_vehicle_lights_left_lit(&app->vehicle.lights) ? "true" : "false",
        ds_vehicle_lights_right_lit(&app->vehicle.lights) ? "true" : "false",
        app->vehicle.lights.hazard ? "true" : "false",
        app->vehicle.lights.low_beam ? "true" : "false",
        app->vehicle.lights.high_beam ? "true" : "false",
        app->vehicle.lights.brake_lights ? "true" : "false",
        app->vehicle.lights.horn_active ? "true" : "false",
        click ? "true" : "false",
        (unsigned)app->settings.camera_mode,
        ll.lat,
        ll.lon,
        (unsigned)app->tiles.loaded_count,
        street_esc,
        notice_esc
    );
    return app->hud_json;
}

const char *ds_app_build_categories_json(ds_app_t *app) {
    if (app == nullptr) return "[]";
    size_t pos = 0;
    size_t cap = sizeof(app->categories_json);
    pos += (size_t)snprintf(app->categories_json + pos, cap - pos, "[");
    for (uint8_t i = 0; i < DS_LIC_COUNT; ++i) {
        const ds_license_cat_t *c = ds_license_cat_get((ds_license_cat_id_t)i);
        if (c == nullptr) continue;
        pos += (size_t)snprintf(
            app->categories_json + pos, cap - pos,
            "%s{\"id\":%u,\"code\":\"%s\",\"label\":\"%s\",\"available\":%s,\"desc\":\"%s\"}",
            i == 0 ? "" : ",",
            (unsigned)c->id,
            c->code,
            c->short_label,
            c->available ? "true" : "false",
            c->desc[app->settings.lang]
        );
    }
    snprintf(app->categories_json + pos, cap - pos, "]");
    return app->categories_json;
}

#endif /* __EMSCRIPTEN__ */
