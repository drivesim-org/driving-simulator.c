/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Top-level application state & C23 simulation loop */

#include "app.h"

#ifdef __EMSCRIPTEN__

#include "map/road_surface.h"
#include "map/snap_to_road.h"

#include <emscripten.h>
#include <emscripten/fetch.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const DS_TILES_BASE_URL = "https://drivesim-org.github.io/driving-simulator.c";

/* Full Kassel & Baunatal (Hesse) metropolitan map bounding box (matches Map Builder manifest). */
static const ds_geo_bounds_t DS_COVERAGE_BOUNDS = {
    .min_lat = 51.222,
    .max_lat = 51.356,
    .min_lon = 9.362,
    .max_lon = 9.562,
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

static void on_facade_tex_fetched(emscripten_fetch_t *fetch) {
    ds_app_t *app = (ds_app_t *)fetch->userData;
    if (app != nullptr && fetch->numBytes > 0) {
        ds_renderer_set_facade_tex(&app->renderer, (const uint8_t *)fetch->data, (size_t)fetch->numBytes);
    }
    emscripten_fetch_close(fetch);
}

static void on_roof_tex_fetched(emscripten_fetch_t *fetch) {
    ds_app_t *app = (ds_app_t *)fetch->userData;
    if (app != nullptr && fetch->numBytes > 0) {
        ds_renderer_set_roof_tex(&app->renderer, (const uint8_t *)fetch->data, (size_t)fetch->numBytes);
    }
    emscripten_fetch_close(fetch);
}

static void on_routing_graph_fetched(emscripten_fetch_t *fetch) {
    ds_app_t *app = (ds_app_t *)fetch->userData;
    if (app != nullptr && fetch->numBytes > 20) {
        ds_rg_parse((const uint8_t *)fetch->data, (size_t)fetch->numBytes, &app->routing_graph);
    }
    emscripten_fetch_close(fetch);
}

static void on_vehicle_json_fetched(emscripten_fetch_t *fetch) {
    ds_app_t *app = (ds_app_t *)fetch->userData;
    if (app != nullptr && fetch->numBytes > 0) {
        ds_vehicle_def_parse_json(fetch->data, (size_t)fetch->numBytes, &app->vehicle_def);
        if (app->vehicle_def.has_trailer && !app->vehicle.trailer_active) {
            ds_vehicle_reset_trailer(&app->vehicle, &app->vehicle_def);
        } else if (!app->vehicle_def.has_trailer) {
            app->vehicle.trailer_active = false;
        }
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

static void on_theory_pack_fetched(emscripten_fetch_t *fetch) {
    ds_app_t *app = (ds_app_t *)fetch->userData;
    if (app != nullptr && fetch->numBytes > 16) {
        if (ds_theory_pack_load_json(fetch->data, (size_t)fetch->numBytes, &app->theory_pack) == DS_OK) {
            ds_theory_mode_t start_mode = app->theory_pending_start ? app->theory_pending_mode : DS_THEORY_MODE_LESSON;
            const char *flt = app->theory_pending_start ? app->theory_pending_topic : "";
            uint32_t seed = (uint32_t)(emscripten_get_now() * 13.0) ^ 0x702026U;
            ds_theory_session_start(&app->theory_session, &app->theory_pack, start_mode, flt, seed);
            app->theory_pending_start = false;
        }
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

static ds_chassis_sample_t sample_vehicle_chassis(
    const ds_tile_manager_t *tiles,
    ds_vec3_t pos,
    float yaw_rad,
    const ds_vehicle_def_t *def,
    bool has_ref_y
) {
    float fwd_front = fmaxf((def && def->wheelbase_m > 0.8f ? def->wheelbase_m : 2.63f) * 0.5f, 1.0f);
    float fwd_rear = -fwd_front;
    float half_tr = fmaxf((def && def->width_m > 0.8f ? def->width_m : 1.80f) * 0.42f, 0.65f);

    /* Use exact GLB wheel axle & track coordinates from vehicle_def when defined (-Z is forward). */
    if (def != nullptr && def->wheel_count >= 4U) {
        float min_z = 1e9f, max_z = -1e9f, max_abs_x = 0.0f;
        for (uint8_t i = 0; i < def->wheel_count; ++i) {
            if (def->wheels[i].pos.z < min_z) min_z = def->wheels[i].pos.z;
            if (def->wheels[i].pos.z > max_z) max_z = def->wheels[i].pos.z;
            float ax = fabsf(def->wheels[i].pos.x);
            if (ax > max_abs_x) max_abs_x = ax;
        }
        if (max_z - min_z > 0.8f && max_abs_x > 0.4f) {
            fwd_front = -min_z; /* Local -Z is +forward */
            fwd_rear = -max_z;  /* Local +Z is -forward */
            half_tr = max_abs_x;
        }
    }
    float wb = fmaxf(fwd_front - fwd_rear, 1.0f);

    float fwd_x = -sinf(yaw_rad);
    float fwd_z = -cosf(yaw_rad);
    float right_x = cosf(yaw_rad);
    float right_z = -sinf(yaw_rad);

    bool c_road = false, c_bridge = false;
    float y_c = ds_tile_mgr_sample_surface(tiles, pos, pos.y, has_ref_y, &c_road, &c_bridge);
    float ref_w = y_c;

    ds_vec3_t p_fl = {pos.x + fwd_x * fwd_front - right_x * half_tr, ref_w, pos.z + fwd_z * fwd_front - right_z * half_tr};
    ds_vec3_t p_fr = {pos.x + fwd_x * fwd_front + right_x * half_tr, ref_w, pos.z + fwd_z * fwd_front + right_z * half_tr};
    ds_vec3_t p_rl = {pos.x + fwd_x * fwd_rear  - right_x * half_tr, ref_w, pos.z + fwd_z * fwd_rear  - right_z * half_tr};
    ds_vec3_t p_rr = {pos.x + fwd_x * fwd_rear  + right_x * half_tr, ref_w, pos.z + fwd_z * fwd_rear  + right_z * half_tr};

    float y_fl = ds_tile_mgr_sample_surface(tiles, p_fl, ref_w, true, nullptr, nullptr);
    float y_fr = ds_tile_mgr_sample_surface(tiles, p_fr, ref_w, true, nullptr, nullptr);
    float y_rl = ds_tile_mgr_sample_surface(tiles, p_rl, ref_w, true, nullptr, nullptr);
    float y_rr = ds_tile_mgr_sample_surface(tiles, p_rr, ref_w, true, nullptr, nullptr);

    ds_chassis_sample_t cs = ds_chassis_from_wheels(y_fl, y_fr, y_rl, y_rr, y_c, wb, half_tr * 2.0f, c_road, c_bridge);
    cs.ground_y += DS_TIRE_SURFACE_BIAS_M;
    return cs;
}

static void try_snap_to_road(ds_app_t *app) {
    /* Wait until the exact destination tile has finished downloading so we NEVER
     * snap to an old cached tile from a previous city (e.g. Baunatal when teleporting to Kassel)
     * or to an outer corner tile that happened to arrive before the center tile on boot.
     */
    bool target_missing = false;
    if (!ds_tile_mgr_has_tile_at(&app->tiles, app->target_spawn, &target_missing)) {
        if (target_missing) {
            app->pending_snap = false;
        }
        return;
    }

    ds_vec3_t target_local = ds_geo_to_local(&app->tiles.world_origin, app->target_spawn, 0.0f);
    ds_snap_result_t best = {};
    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        const ds_tile_slot_t *slot = &app->tiles.slots[i];
        if (slot->state != DS_TILE_READY) continue;
        ds_vec3_t toff = ds_tile_mgr_slot_offset(&app->tiles, slot);
        ds_vec3_t tsc = ds_tile_mgr_slot_scale(&app->tiles, slot);
        if (target_local.x < toff.x + slot->data.header.min_x * tsc.x - 160.0f ||
            target_local.x > toff.x + slot->data.header.max_x * tsc.x + 160.0f ||
            target_local.z < toff.z + slot->data.header.min_z * tsc.z - 160.0f ||
            target_local.z > toff.z + slot->data.header.max_z * tsc.z + 160.0f) {
            continue;
        }
        ds_snap_query_tile_scaled(&slot->data, toff, tsc, target_local, &app->country, &best);
    }

    if (best.found && best.dist_m <= 160.0f) {
        ds_chassis_sample_t cs = sample_vehicle_chassis(&app->tiles, best.pos, best.yaw_rad, &app->vehicle_def, false);
        app->vehicle.pos = (ds_vec3_t){best.pos.x, cs.ground_y, best.pos.z};
        app->vehicle.yaw_rad = best.yaw_rad;
        app->vehicle.pitch_rad = atanf(cs.slope_fwd);
        app->vehicle.roll_rad = atanf(cs.slope_right);
        app->vehicle.slope_grade = cs.slope_fwd;
        app->vehicle.speed_mps = 0.0f;
        app->vehicle.steer_angle_rad = 0.0f;
        app->current_speed_limit_kmh = best.speed_limit_kmh > 0U ? best.speed_limit_kmh : 50U;
        ds_vehicle_reset_trailer(&app->vehicle, &app->vehicle_def);
        ds_camera_reset(&app->camera, &app->vehicle);
        if (best.street_name[0] != '\0') {
            memcpy(app->current_street, best.street_name, sizeof(app->current_street));
        }
        app->pending_snap = false;
        app->snapped_once = true;
    } else {
        /* Destination tile is ready but has no road within 160m: place cleanly on terrain surface. */
        float gy = ds_tile_mgr_sample_surface(&app->tiles, target_local, 0.0f, false, nullptr, nullptr) + DS_TIRE_SURFACE_BIAS_M;
        app->vehicle.pos = (ds_vec3_t){target_local.x, gy, target_local.z};
        app->vehicle.speed_mps = 0.0f;
        ds_vehicle_reset_trailer(&app->vehicle, &app->vehicle_def);
        ds_camera_reset(&app->camera, &app->vehicle);
        app->pending_snap = false;
        app->snapped_once = true;
    }
}

void ds_app_apply_settings(ds_app_t *app) {
    if (app == nullptr) return;
    ds_vehicle_set_transmission(&app->vehicle, app->settings.transmission);
    ds_vehicle_set_tuning(
        &app->vehicle,
        (float)app->settings.engine_power_ps,
        app->settings.truck_loaded,
        app->settings.bus_type
    );
    app->vehicle.power_scale = (float)app->settings.engine_power_pct / 100.0f;
    ds_tile_mgr_set_satellite(&app->tiles, app->settings.satellite_layer);
    ds_tile_mgr_set_radius(&app->tiles, app->settings.gfx_quality == DS_GFX_HIGH ? 2 : 1);
    ds_weather_set_mode(&app->weather, (ds_weather_mode_t)app->settings.weather_mode);
    if (!app->settings.roadworks_enabled) ds_roadworks_clear(&app->roadworks);
    if (!app->settings.transit_enabled) ds_transit_clear(&app->transit);
}

void ds_app_select_vehicle(ds_app_t *app, const char *vehicle_id) {
    if (app == nullptr || vehicle_id == nullptr || vehicle_id[0] == '\0') return;

    size_t len = strlen(vehicle_id);
    if (len >= sizeof(app->settings.selected_vehicle)) len = sizeof(app->settings.selected_vehicle) - 1U;
    memcpy(app->settings.selected_vehicle, vehicle_id, len);
    app->settings.selected_vehicle[len] = '\0';

    ds_vehicle_def_init_builtin(&app->vehicle_def, app->settings.selected_vehicle);
    app->selected_category = app->vehicle_def.license_category;
    ds_vehicle_reset_trailer(&app->vehicle, &app->vehicle_def);
    if (app->vehicle.trailer_active && app->snapped_once) {
        float ty = ds_tile_mgr_sample_surface(
            &app->tiles, app->vehicle.trailer_pos, app->vehicle.pos.y, true, nullptr, nullptr
        ) + DS_TIRE_SURFACE_BIAS_M;
        ds_vehicle_update_trailer_ground(&app->vehicle, &app->vehicle_def, ty);
    }

    char cfg_url[160];
    snprintf(cfg_url, sizeof(cfg_url), "assets/vehicles/%s/vehicle.json?v=0.8.1-1", app->settings.selected_vehicle);
    fetch_asset(cfg_url, on_vehicle_json_fetched, app);

    char glb_url[192];
    snprintf(glb_url, sizeof(glb_url), "%s?v=0.8.1-1", app->vehicle_def.model_path);
    fetch_asset(glb_url, on_vehicle_glb_fetched, app);
}

void ds_app_load_theory_pack(ds_app_t *app, const char *cat_code) {
    if (app == nullptr) return;
    const char *norm = "B";
    if (cat_code != nullptr) {
        if (strcmp(cat_code, "AM") == 0 || strcmp(cat_code, "A") == 0 ||
            strcmp(cat_code, "A1") == 0 || strcmp(cat_code, "A2") == 0) {
            norm = "AM";
        } else if (strcmp(cat_code, "BE") == 0) {
            norm = "BE";
        } else if (strcmp(cat_code, "C") == 0 || strcmp(cat_code, "C1") == 0 ||
                   strcmp(cat_code, "CE") == 0 || strcmp(cat_code, "C1E") == 0) {
            norm = "C";
        } else if (strcmp(cat_code, "D") == 0 || strcmp(cat_code, "D1") == 0 ||
                   strcmp(cat_code, "DE") == 0 || strcmp(cat_code, "D1E") == 0) {
            norm = "D";
        } else if (strcmp(cat_code, "L") == 0 || strcmp(cat_code, "T") == 0 || strcmp(cat_code, "LT") == 0) {
            norm = "L";
        }
    }
    if (app->theory_pack.total_questions > 0U && strcmp(app->theory_requested_cat, norm) == 0) {
        return;
    }
    ds_theory_pack_free(&app->theory_pack);
    app->theory_session.pack = nullptr;
    app->theory_session.state = DS_THEORY_IDLE;
    app->theory_session.question_count = 0U;

    size_t n = strlen(norm);
    if (n >= sizeof(app->theory_requested_cat)) n = sizeof(app->theory_requested_cat) - 1U;
    memcpy(app->theory_requested_cat, norm, n);
    app->theory_requested_cat[n] = '\0';

    char url[192];
    snprintf(url, sizeof(url), "assets/exams/%s/%s/pack.json?v=0.8.1-1",
             app->country.iso[0] ? app->country.iso : "DE", norm);
    fetch_asset(url, on_theory_pack_fetched, app);
}

static void prepare_vehicle_for_autopilot(ds_app_t *app) {
    if (app == nullptr) return;
    app->vehicle.handbrake = false;
    if (app->vehicle.stalled) ds_vehicle_restart_engine(&app->vehicle);
    if (app->vehicle.transmission == DS_TRANS_MANUAL || app->vehicle.transmission == DS_TRANS_MANUAL_ASSIST) {
        if (app->vehicle.manual_gear <= 0) app->vehicle.manual_gear = 1;
    } else {
        app->vehicle.gear = DS_GEAR_D;
    }
}

void ds_app_autopilot_start_demo(ds_app_t *app) {
    if (app == nullptr) return;
    ds_tour_runner_stop(&app->tour);
    ds_maneuvers_stop(&app->maneuvers);
    prepare_vehicle_for_autopilot(app);
    ds_autopilot_start(&app->autopilot, true);
    app->autopilot_takeover_pulse = false;
    app->autopilot_prev_blinker_l = false;
    app->autopilot_prev_blinker_r = false;
    const char *label = nullptr;
    ds_latlon_t dst = ds_autopilot_next_demo_target(&app->autopilot, &label);
    if (app->routing_graph.loaded && !app->pending_snap) {
        ds_app_route_to(app, dst.lat, dst.lon, label);
    } else {
        app->autopilot.request_next_demo_leg = true;
    }
}

void ds_app_autopilot_set_enabled(ds_app_t *app, bool enabled) {
    if (app == nullptr) return;
    if (enabled) {
        prepare_vehicle_for_autopilot(app);
        bool keep_demo = (app->tour.state != DS_TOUR_RUNNING && !app->route.active);
        ds_autopilot_start(&app->autopilot, keep_demo);
        app->autopilot_takeover_pulse = false;
        if (keep_demo) {
            app->autopilot.request_next_demo_leg = true;
        }
    } else {
        ds_autopilot_stop(&app->autopilot);
        if (app->autopilot_prev_blinker_l || app->autopilot_prev_blinker_r) {
            app->vehicle.lights.blinker = DS_BLINK_OFF;
            app->autopilot_prev_blinker_l = false;
            app->autopilot_prev_blinker_r = false;
        }
    }
}

static void launch_tour_after_init(ds_app_t *app) {
    if (app == nullptr || app->tour.state != DS_TOUR_RUNNING || app->tour.stop_count < 2U) return;
    ds_maneuvers_stop(&app->maneuvers);
    if (app->tour.need_teleport_start) {
        ds_app_teleport_geo(app, app->tour.stops[0].lat, app->tour.stops[0].lon);
        app->tour.need_teleport_start = false;
    }
    if (app->routing_graph.loaded && !app->pending_snap) {
        const ds_tour_stop_t *nxt = &app->tour.stops[app->tour.current_stop];
        ds_app_route_to(app, nxt->lat, nxt->lon, nxt->name);
        app->tour.need_compute_leg = false;
    } else {
        app->tour.need_compute_leg = true;
    }
    if (app->tour.auto_drive_requested) {
        prepare_vehicle_for_autopilot(app);
        ds_autopilot_start(&app->autopilot, false);
    } else {
        ds_autopilot_stop(&app->autopilot);
    }
}

bool ds_app_tour_start_builtin(ds_app_t *app, int tour_idx, bool auto_drive) {
    if (app == nullptr || tour_idx < 0) return false;
    if (ds_tour_runner_start_builtin(&app->tour, (size_t)tour_idx, app->settings.lang, auto_drive) != DS_OK) {
        return false;
    }
    launch_tour_after_init(app);
    return true;
}

bool ds_app_tour_start_custom_json(ds_app_t *app, const char *json, size_t len, bool teleport_start) {
    if (app == nullptr) return false;
    if (ds_tour_runner_start_custom_json(&app->tour, json, len, teleport_start) != DS_OK) {
        return false;
    }
    launch_tour_after_init(app);
    return true;
}

bool ds_app_tour_skip_stop(ds_app_t *app) {
    if (app == nullptr) return false;
    bool ok = ds_tour_runner_skip_stop(&app->tour);
    if (ok && app->tour.state == DS_TOUR_RUNNING && app->tour.need_compute_leg && app->routing_graph.loaded) {
        const ds_tour_stop_t *nxt = &app->tour.stops[app->tour.current_stop];
        ds_app_route_to(app, nxt->lat, nxt->lon, nxt->name);
        app->tour.need_compute_leg = false;
    } else if (app->tour.state == DS_TOUR_COMPLETED) {
        ds_route_clear(&app->route);
        if (app->autopilot.active && !app->autopilot.continuous_demo) {
            ds_autopilot_stop(&app->autopilot);
        }
    }
    return ok;
}

void ds_app_tour_stop(ds_app_t *app) {
    if (app == nullptr) return;
    ds_tour_runner_stop(&app->tour);
    ds_route_clear(&app->route);
    if (app->autopilot.active && !app->autopilot.continuous_demo) {
        ds_autopilot_stop(&app->autopilot);
    }
}

void ds_app_teleport_geo(ds_app_t *app, double lat, double lon) {
    if (app == nullptr) return;
    ds_latlon_t ll = {lat, lon};
    app->target_spawn = ll;
    ds_tile_mgr_set_origin(&app->tiles, ll);
    ds_ai_traffic_clear(&app->traffic);
    ds_pedestrians_clear(&app->pedestrians);
    ds_roadworks_clear(&app->roadworks);
    ds_transit_clear(&app->transit);
    ds_maneuvers_stop(&app->maneuvers);
    bool dest_missing = false;
    bool dest_ready = ds_tile_mgr_has_tile_at(&app->tiles, ll, &dest_missing);
    float gy = dest_ready
        ? ds_tile_mgr_sample_surface(&app->tiles, (ds_vec3_t){0, 0, 0}, 0.0f, false, nullptr, nullptr)
        : 0.0f;
    ds_vehicle_state_init(&app->vehicle, (ds_vec3_t){0.0f, gy, 0.0f}, 0.0f);
    ds_vehicle_reset_trailer(&app->vehicle, &app->vehicle_def);
    ds_app_apply_settings(app);
    app->camera.photo_mode = false;
    app->pending_snap = true;
    app->snapped_once = false;
    app->current_street[0] = '\0';
    ds_tile_mgr_update(&app->tiles, app->vehicle.pos);
    try_snap_to_road(app);
    ds_trail_reset(&app->trail);
    ds_trail_record(&app->trail, ds_local_to_geo(&app->tiles.world_origin, app->vehicle.pos));
    if (app->route.active) {
        ds_route_update_progress(&app->routing_graph, &app->route, ds_local_to_geo(&app->tiles.world_origin, app->vehicle.pos));
    }
}

bool ds_app_teleport_screen(ds_app_t *app, float ndc_x, float ndc_y) {
    if (app == nullptr || app->screen != DS_SCREEN_DRIVING) return false;
    ds_vec3_t dir = ds_camera_screen_ray(&app->camera, ndc_x, ndc_y);
    if (dir.y >= -0.015f) return false; /* Clicked sky above horizon */

    /* Iterative ray-surface march up to 480m to hit sloped terrain, roads & elevated bridges accurately. */
    ds_vec3_t hit = app->camera.eye;
    bool found = false;
    for (float t = 4.0f; t <= 480.0f; t += 4.0f) {
        ds_vec3_t p = ds_vec3_add(app->camera.eye, ds_vec3_scale(dir, t));
        float gy = ds_tile_mgr_sample_surface(&app->tiles, p, p.y, false, nullptr, nullptr);
        if (p.y <= gy + 0.15f) {
            /* Refine between t-4 and t with 6 binary steps. */
            float lo = t - 4.0f, hi = t;
            for (int k = 0; k < 6; ++k) {
                float mid = 0.5f * (lo + hi);
                ds_vec3_t mp = ds_vec3_add(app->camera.eye, ds_vec3_scale(dir, mid));
                float mgy = ds_tile_mgr_sample_surface(&app->tiles, mp, mp.y, false, nullptr, nullptr);
                if (mp.y <= mgy + 0.15f) hi = mid;
                else lo = mid;
            }
            hit = ds_vec3_add(app->camera.eye, ds_vec3_scale(dir, hi));
            found = true;
            break;
        }
    }
    if (!found) return false;

    ds_latlon_t ll = ds_local_to_geo(&app->tiles.world_origin, hit);
    ds_app_teleport_geo(app, ll.lat, ll.lon);
    return true;
}

bool ds_app_route_to(ds_app_t *app, double lat, double lon, const char *label) {
    if (app == nullptr || !app->routing_graph.loaded) return false;
    ds_latlon_t cur = ds_local_to_geo(&app->tiles.world_origin, app->vehicle.pos);
    return ds_route_compute(&app->routing_graph, cur, (ds_latlon_t){lat, lon}, label, &app->route) == DS_OK;
}

void ds_app_route_clear(ds_app_t *app) {
    if (app == nullptr) return;
    ds_route_clear(&app->route);
}

void ds_app_start_maneuver(ds_app_t *app, ds_maneuver_kind_t kind) {
    if (app == nullptr) return;
    ds_maneuvers_start(&app->maneuvers, kind, &app->vehicle, &app->vehicle_def, app->weather.surface_grip);
    /* Drape 3D target bay and driving-school pylons flush onto real Baunatal/Kassel road/terrain elevation! */
    if (app->maneuvers.has_bay) {
        app->maneuvers.bay_center.y = ds_tile_mgr_sample_surface(
            &app->tiles, app->maneuvers.bay_center, app->vehicle.pos.y, true, nullptr, nullptr
        );
    }
    for (uint8_t i = 0; i < app->maneuvers.cone_count; ++i) {
        app->maneuvers.cones[i].pos.y = ds_tile_mgr_sample_surface(
            &app->tiles, app->maneuvers.cones[i].pos, app->vehicle.pos.y, true, nullptr, nullptr
        );
    }
}

void ds_app_stop_maneuver(ds_app_t *app) {
    if (app == nullptr) return;
    ds_maneuvers_stop(&app->maneuvers);
}

void ds_app_on_gps_position(ds_app_t *app, double lat, double lon) {
    if (app == nullptr) return;
    ds_latlon_t ll = {lat, lon};
    if (ds_geo_in_bounds(ll, DS_COVERAGE_BOUNDS)) {
        ds_app_teleport_geo(app, lat, lon);
        app->notice_str_id = (int)DS_STR_GPS_SNAPPED_NOTICE;
        app->notice_timer = 2.75f;
    } else {
        ds_app_on_gps_fallback(app);
    }
}

void ds_app_on_gps_fallback(ds_app_t *app) {
    if (app == nullptr) return;
    ds_app_teleport_geo(app, DS_BAUNATAL_DEFAULT_LAT, DS_BAUNATAL_DEFAULT_LON);
    memcpy(app->current_street, "Friedrich-Ebert-Allee", 22);
    app->notice_str_id = (int)DS_STR_GPS_FALLBACK_NOTICE;
    app->notice_timer = 3.5f;
}

void ds_app_start_driving(ds_app_t *app) {
    if (app == nullptr) return;
    app->screen = DS_SCREEN_DRIVING;
    if (!app->snapped_once) {
        try_snap_to_road(app);
    }
    ds_vehicle_reset_trailer(&app->vehicle, &app->vehicle_def);
    ds_camera_reset(&app->camera, &app->vehicle);
    ds_trail_record(&app->trail, ds_local_to_geo(&app->tiles.world_origin, app->vehicle.pos));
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
    app->current_speed_limit_kmh = 50U;

    if (ds_gl_ctx_init(&app->gl, "#canvas") != DS_OK) {
        return DS_ERR_UNSUPPORTED;
    }
    if (ds_renderer_init(&app->renderer) != DS_OK) {
        return DS_ERR_UNSUPPORTED;
    }

    ds_tile_mgr_init(&app->tiles, DS_TILES_BASE_URL, app->target_spawn, &app->country);
    ds_vehicle_state_init(&app->vehicle, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
    ds_ai_traffic_init(&app->traffic, 0x20260300U);
    ds_pedestrians_init(&app->pedestrians, 0x77123456U);
    ds_weather_init(&app->weather);
    ds_roadworks_init(&app->roadworks);
    ds_transit_init(&app->transit, 0x40405161U);
    ds_maneuvers_init(&app->maneuvers);
    ds_theory_session_init(&app->theory_session);
    ds_autopilot_init(&app->autopilot);
    ds_tour_runner_init(&app->tour);
    ds_stvo_init(&app->stvo);
    ds_camera_reset(&app->camera, &app->vehicle);
    ds_app_apply_settings(app);
    app->pending_snap = true;

    /* Fetch modular external assets (country profile, signs, German facades & roofs, A* routing graph, vehicle .glb, theory pack). */
    fetch_asset("assets/rules/DE/profile.json?v=0.8.1-1", on_profile_fetched, app);
    fetch_asset("assets/signs/DE/atlas.png?v=0.8.1-1", on_signs_atlas_fetched, app);
    fetch_asset("assets/textures/facade_de.png?v=0.8.1-1", on_facade_tex_fetched, app);
    fetch_asset("assets/textures/roof_tiles_de.png?v=0.8.1-1", on_roof_tex_fetched, app);

    char rg_url[256];
    snprintf(rg_url, sizeof(rg_url), "%s/routing_graph.dsrg?v=0.8.1", DS_TILES_BASE_URL);
    fetch_asset(rg_url, on_routing_graph_fetched, app);

    ds_app_select_vehicle(app, app->settings.selected_vehicle);
    ds_app_load_theory_pack(app, "B");

    /* Begin streaming Baunatal-Kassel tiles immediately behind start screens. */
    ds_tile_mgr_update(&app->tiles, app->vehicle.pos);
    app->last_time_s = emscripten_get_now() * 0.001;
    return DS_OK;
}

static uint16_t apply_category_speed_cap(const ds_vehicle_def_t *vdef, ds_bus_type_t bus_type, uint16_t road_lim) {
    uint16_t lim = road_lim > 0U ? road_lim : 50U;
    if (vdef == nullptr) return lim;
    const ds_license_cat_t *cat = ds_license_cat_get(vdef->license_category);
    if (cat == nullptr) return lim;
    if (vdef->license_category == DS_LIC_AM) {
        if (lim > 45U) lim = 45U;
    } else if (vdef->license_category == DS_LIC_BE || vdef->license_category == DS_LIC_DE) {
        if (lim > cat->max_speed_rural_kmh) lim = cat->max_speed_rural_kmh;
    } else if (vdef->license_category == DS_LIC_C || vdef->license_category == DS_LIC_CE) {
        /* German StVO § 3 Abs. 3 & § 18 Abs. 5: LKW > 7.5t max 60 km/h rural, 80 km/h Autobahn */
        if (lim >= 110U) {
            if (cat->max_speed_motorway_kmh > 0U && lim > cat->max_speed_motorway_kmh) lim = cat->max_speed_motorway_kmh;
        } else if (lim > cat->max_speed_rural_kmh && cat->max_speed_rural_kmh > 0U) {
            lim = cat->max_speed_rural_kmh;
        }
    } else if (vdef->license_category == DS_LIC_D) {
        /* German StVO § 18 Abs. 5: City bus max 80 km/h Autobahn; certified Intercity coach Tempo-100 */
        if (lim >= 110U) {
            uint16_t bus_hwy_cap = (bus_type == DS_BUS_INTERCITY) ? 100U : 80U;
            if (lim > bus_hwy_cap) lim = bus_hwy_cap;
        } else if (lim > cat->max_speed_rural_kmh && cat->max_speed_rural_kmh > 0U) {
            lim = cat->max_speed_rural_kmh;
        }
    } else if (vdef->license_category == DS_LIC_LT) {
        uint16_t cap = (vdef->max_speed_kmh > 45.0f) ? 60U : 40U;
        if (lim > cap) lim = cap;
    }
    return lim;
}

static void update_current_street(ds_app_t *app) {
    ds_snap_result_t best = {};
    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        const ds_tile_slot_t *slot = &app->tiles.slots[i];
        if (slot->state != DS_TILE_READY) continue;
        ds_vec3_t toff = ds_tile_mgr_slot_offset(&app->tiles, slot);
        ds_vec3_t tsc = ds_tile_mgr_slot_scale(&app->tiles, slot);
        if (app->vehicle.pos.x < toff.x + slot->data.header.min_x * tsc.x - 80.0f ||
            app->vehicle.pos.x > toff.x + slot->data.header.max_x * tsc.x + 80.0f ||
            app->vehicle.pos.z < toff.z + slot->data.header.min_z * tsc.z - 80.0f ||
            app->vehicle.pos.z > toff.z + slot->data.header.max_z * tsc.z + 80.0f) {
            continue;
        }
        ds_snap_query_tile_scaled(&slot->data, toff, tsc, app->vehicle.pos, &app->country, &best);
    }
    if (best.found && best.dist_m <= 55.0f) {
        if (best.street_name[0] != '\0') {
            memcpy(app->current_street, best.street_name, sizeof(app->current_street));
        }
        if (best.speed_limit_kmh > 0U) {
            app->current_speed_limit_kmh = best.speed_limit_kmh;
        }
    }
}

void ds_app_frame(ds_app_t *app) {
    if (app == nullptr) return;
    double now_s = emscripten_get_now() * 0.001;
    float wall_dt = ds_clampf((float)(now_s - app->last_time_s), 0.0f, 0.25f);
    if (app->theory_modal_open &&
        app->theory_session.state == DS_THEORY_IN_PROGRESS &&
        app->theory_session.mode == DS_THEORY_MODE_EXAM) {
        ds_theory_session_tick(&app->theory_session, wall_dt);
    }
    if (app->render_paused) {
        app->last_time_s = now_s;
        return;
    }

    float res_scale = app->settings.antialias_enabled ? 1.0f : 0.72f;
    float max_dpr = (app->settings.gfx_quality == DS_GFX_LOW) ? 1.0f : ((app->settings.gfx_quality == DS_GFX_HIGH) ? 2.0f : 1.5f);
    ds_gl_ctx_resize_scaled(&app->gl, "#canvas", res_scale, max_dpr);

    float dt = (float)(now_s - app->last_time_s);
    app->last_time_s = now_s;
    dt = ds_clampf(dt, 0.001f, 0.05f);
    if (!app->camera.photo_mode) {
        app->sim_time_s += (double)dt;
    }

    if (app->screen == DS_SCREEN_DRIVING && app->notice_timer > 0.0f) {
        app->notice_timer -= dt;
        if (app->notice_timer <= 0.0f) {
            app->notice_timer = 0.0f;
            app->notice_str_id = 0;
        }
    }

    /* Stream tiles around player (or Photo Mode camera if flying!). */
    ds_vec3_t stream_pos = app->camera.photo_mode ? app->camera.photo_pos : app->vehicle.pos;
    ds_tile_mgr_update(&app->tiles, stream_pos);
    if (app->tiles.newly_loaded_flag) {
        app->tiles.newly_loaded_flag = false;
        if (app->pending_snap) {
            try_snap_to_road(app);
        }
    }

    /* Build portable view over currently loaded tiles for AI traffic, pedestrians & StVO rules engine. */
    ds_world_tile_ref_t wrefs[DS_TILE_CACHE_SLOTS];
    size_t wcount = 0U;
    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        const ds_tile_slot_t *slot = &app->tiles.slots[i];
        if (slot->state != DS_TILE_READY) continue;
        wrefs[wcount++] = (ds_world_tile_ref_t){
            .tile = &slot->data,
            .offset = ds_tile_mgr_slot_offset(&app->tiles, slot),
            .scale = ds_tile_mgr_slot_scale(&app->tiles, slot),
            .tile_x = slot->id.x,
            .tile_y = slot->id.y,
        };
    }
    ds_world_view_t wview = {.tiles = wrefs, .tile_count = wcount};

    ds_latlon_t cur_ll = ds_local_to_geo(&app->tiles.world_origin, stream_pos);
    ds_sun_state_t sun = ds_sun_compute(
        app->settings.time_mode,
        cur_ll,
        app->utc_now,
        app->settings.manual_hour
    );
    ds_weather_step(&app->weather, sun.elevation_deg, dt);
    ds_weather_modulate_sun(&app->weather, &sun);

    /* Synchronize public transit timetables & electronic Haltestelle DFI clocks to local time of day. */
    double tod_s = 9.0 * 3600.0;
    if (app->settings.time_mode == DS_TIME_MANUAL_SLIDER) {
        tod_s = (double)app->settings.manual_hour * 3600.0 + app->sim_time_s;
    } else {
        double tz_h = (cur_ll.lon >= 5.0 && cur_ll.lon <= 16.0)
            ? ((app->utc_now.month >= 4 && app->utc_now.month <= 10) ? 2.0 : 1.0)
            : round(cur_ll.lon / 15.0);
        tod_s = (app->utc_now.hour_utc + tz_h) * 3600.0;
    }
    ds_transit_set_time_of_day(&app->transit, tod_s);

    float aspect = app->gl.height > 0 ? ((float)app->gl.width / (float)app->gl.height) : 1.77f;

    if (app->screen == DS_SCREEN_DRIVING) {
        if (app->camera.photo_mode) {
            /* Physics frozen in Photo Mode (F): free-fly camera across Baunatal & Kassel! */
            ds_camera_step_photo(&app->camera, app->photo_fwd, app->photo_right, app->photo_up, app->photo_fast, aspect, dt);
        } else if (app->pending_snap) {
            /* Hold vehicle cleanly while destination .dsmt tile streams in after teleport/spawn. */
            try_snap_to_road(app);
            ds_camera_update_v2(&app->camera, &app->settings, &app->vehicle, &app->vehicle_def, aspect, dt);
        } else {
            /* v0.8.0 Multi-waypoint Street Tour / Favorite Route & endless Demo Drive leg scheduler */
            ds_latlon_t pre_ll = ds_local_to_geo(&app->tiles.world_origin, app->vehicle.pos);
            if (app->tour.state == DS_TOUR_RUNNING) {
                ds_tour_runner_step(&app->tour, pre_ll, dt);
                if (app->tour.state == DS_TOUR_RUNNING && app->tour.need_compute_leg && app->routing_graph.loaded) {
                    const ds_tour_stop_t *nxt = &app->tour.stops[app->tour.current_stop];
                    ds_app_route_to(app, nxt->lat, nxt->lon, nxt->name);
                    app->tour.need_compute_leg = false;
                } else if (app->tour.state == DS_TOUR_COMPLETED) {
                    ds_route_clear(&app->route);
                    if (app->autopilot.active && !app->autopilot.continuous_demo) {
                        ds_autopilot_stop(&app->autopilot);
                    }
                }
            }
            if (app->autopilot.active && app->autopilot.continuous_demo && app->routing_graph.loaded) {
                if (!app->route.active || app->autopilot.request_next_demo_leg) {
                    const char *dlabel = nullptr;
                    ds_latlon_t dst = ds_autopilot_next_demo_target(&app->autopilot, &dlabel);
                    ds_app_route_to(app, dst.lat, dst.lon, dlabel);
                }
            }

            /* Unified 4-wheel contact query against exact road/bridge surface geometry (with DEM fallback). */
            ds_chassis_sample_t cs = sample_vehicle_chassis(
                &app->tiles, app->vehicle.pos, app->vehicle.yaw_rad, &app->vehicle_def, true
            );
            app->vehicle.surface_grip = app->weather.surface_grip;

            /* v0.8.0 Autonomous StVO Autopilot & instant manual takeover */
            ds_vehicle_input_t step_in = app->input;
            if (app->autopilot.active) {
                if (ds_autopilot_detect_takeover(&app->autopilot, &app->input)) {
                    ds_app_autopilot_set_enabled(app, false);
                    app->autopilot_takeover_pulse = true;
                } else {
                    prepare_vehicle_for_autopilot(app);
                    /* Auto-shift gears smoothly when autopilot drives a Manual Transmission vehicle */
                    if (app->vehicle.transmission == DS_TRANS_MANUAL ||
                        app->vehicle.transmission == DS_TRANS_MANUAL_ASSIST) {
                        float kmh_now = fabsf(app->vehicle.speed_mps) * 3.6f;
                        int8_t want_g = 1;
                        if (kmh_now > 78.0f) want_g = 5;
                        else if (kmh_now > 56.0f) want_g = 4;
                        else if (kmh_now > 36.0f) want_g = 3;
                        else if (kmh_now > 18.0f) want_g = 2;
                        app->vehicle.manual_gear = want_g;
                    }
                    uint16_t ap_lim = (app->route.active && app->route.current_limit_kmh > 0U)
                        ? app->route.current_limit_kmh
                        : app->current_speed_limit_kmh;
                    ap_lim = apply_category_speed_cap(&app->vehicle_def, app->vehicle.bus_type, ap_lim);
                    if (app->roadworks.player_in_workzone && app->roadworks.active_workzone_limit_kmh > 0U) {
                        ap_lim = app->roadworks.active_workzone_limit_kmh;
                    }
                    ds_autopilot_compute(
                        &app->autopilot, &app->vehicle, &app->vehicle_def,
                        &app->route, &app->tiles.world_origin, &wview, &app->country,
                        &app->traffic, &app->pedestrians, &app->transit,
                        ap_lim, app->sim_time_s, dt, &step_in
                    );
                    if (app->autopilot.auto_blinker_left && !app->autopilot_prev_blinker_l) {
                        app->vehicle.lights.blinker = DS_BLINK_LEFT;
                    } else if (app->autopilot.auto_blinker_right && !app->autopilot_prev_blinker_r) {
                        app->vehicle.lights.blinker = DS_BLINK_RIGHT;
                    } else if (!app->autopilot.auto_blinker_left && !app->autopilot.auto_blinker_right &&
                               (app->autopilot_prev_blinker_l || app->autopilot_prev_blinker_r)) {
                        app->vehicle.lights.blinker = DS_BLINK_OFF;
                    }
                    app->autopilot_prev_blinker_l = app->autopilot.auto_blinker_left;
                    app->autopilot_prev_blinker_r = app->autopilot.auto_blinker_right;
                }
            }

            ds_vehicle_step_terrain(
                &app->vehicle, &app->vehicle_def, &step_in,
                cs.ground_y, cs.slope_fwd, cs.slope_right, dt
            );
            for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
                const ds_tile_slot_t *slot = &app->tiles.slots[i];
                if (slot->state != DS_TILE_READY) continue;
                ds_vec3_t toff = ds_tile_mgr_slot_offset(&app->tiles, slot);
                ds_vehicle_collide_tile_buildings(&app->vehicle, &app->vehicle_def, &slot->data, toff);
            }
            /* Smooth critically-damped post-step 4-wheel alignment: guarantees tires never sink
             * below asphalt while eliminating vertical micro-hopping across junctions and crests.
             */
            ds_chassis_sample_t cs_post = sample_vehicle_chassis(
                &app->tiles, app->vehicle.pos, app->vehicle.yaw_rad, &app->vehicle_def, true
            );
            if (cs_post.ground_y >= app->vehicle.pos.y) {
                app->vehicle.pos.y = cs_post.ground_y;
            } else {
                float y_alpha = 1.0f - expf(-dt * 14.0f);
                float ny = ds_lerpf(app->vehicle.pos.y, cs_post.ground_y, y_alpha);
                if (ny > cs_post.ground_y + 0.06f) ny = cs_post.ground_y + 0.06f;
                app->vehicle.pos.y = ny;
            }
            float att_alpha = 1.0f - expf(-dt * 9.0f);
            app->vehicle.pitch_rad = ds_lerpf(app->vehicle.pitch_rad, atanf(cs_post.slope_fwd), att_alpha);
            app->vehicle.roll_rad = ds_lerpf(app->vehicle.roll_rad, atanf(cs_post.slope_right), att_alpha);
            app->vehicle.slope_grade = cs_post.slope_fwd;

            if (app->vehicle.trailer_active) {
                float ty = ds_tile_mgr_sample_surface(
                    &app->tiles, app->vehicle.trailer_pos, app->vehicle.pos.y, true, nullptr, nullptr
                ) + DS_TIRE_SURFACE_BIAS_M;
                ds_vehicle_update_trailer_ground(&app->vehicle, &app->vehicle_def, ty);
            }
            ds_maneuvers_step(&app->maneuvers, &app->vehicle, &app->vehicle_def, &step_in, dt);
            if (app->vehicle.lights.click_pulse) {
                app->pending_click_audio = true;
            }

            /* Step pedestrians/cyclists, RSA 21 roadworks, AI road traffic, public transit & StVO rules. */
            if (wcount > 0U) {
                ds_roadworks_step(
                    &app->roadworks, &wview, &app->vehicle, &app->vehicle_def,
                    app->settings.roadworks_enabled, dt
                );
                ds_pedestrians_step(
                    &app->pedestrians, &wview, &app->country, &app->vehicle,
                    app->settings.traffic_density, app->sim_time_s, dt
                );
                ds_ai_ped_hint_t ped_hints[DS_PED_MAX_AGENTS];
                size_t hint_cnt = ds_pedestrians_collect_ai_hints(&app->pedestrians, ped_hints, DS_ARRAY_LEN(ped_hints));
                bool force_hl = (sun.direction.y < 0.16f) || app->weather.headlights_required;
                ds_ai_traffic_step(
                    &app->traffic, &wview, &app->country, &app->vehicle,
                    ped_hints, hint_cnt, app->settings.traffic_density,
                    force_hl, app->sim_time_s, dt
                );
                ds_ai_traffic_collide_player(&app->traffic, &app->vehicle, &app->vehicle_def);

                ds_transit_step(
                    &app->transit, &wview, &app->country, &app->vehicle,
                    app->settings.transit_enabled, force_hl, app->sim_time_s, dt
                );
                ds_transit_collide_player(&app->transit, &app->vehicle, &app->vehicle_def);

                uint16_t active_lim = (app->route.active && app->route.current_limit_kmh > 0U)
                    ? app->route.current_limit_kmh
                    : app->current_speed_limit_kmh;
                active_lim = apply_category_speed_cap(&app->vehicle_def, app->vehicle.bus_type, active_lim);
                if (app->roadworks.player_in_workzone && app->roadworks.active_workzone_limit_kmh > 0U) {
                    active_lim = app->roadworks.active_workzone_limit_kmh;
                }
                ds_stvo_step(
                    &app->stvo, &wview, &app->country, &app->vehicle,
                    &app->traffic, &app->pedestrians, active_lim,
                    app->current_street, app->sim_time_s, dt
                );
                ds_stvo_step_env(
                    &app->stvo, &app->vehicle, &app->weather,
                    &app->roadworks, &app->transit,
                    app->current_street, app->sim_time_s, dt
                );
            }

            ds_latlon_t car_ll = ds_local_to_geo(&app->tiles.world_origin, app->vehicle.pos);
            ds_trail_record(&app->trail, car_ll);

            if ((app->tiles.frame_counter % 15U) == 0U || app->autopilot.active) {
                if (app->route.active) {
                    ds_route_update_progress(&app->routing_graph, &app->route, car_ll);
                }
            }
            if ((app->tiles.frame_counter % 30U) == 0U) {
                update_current_street(app);
            }
            ds_camera_update_v2(&app->camera, &app->settings, &app->vehicle, &app->vehicle_def, aspect, dt);
        }
    } else {
        /* Keep living AI traffic & public transit rolling gently behind start/vehicle screens! */
        bool force_hl = (sun.direction.y < 0.16f) || app->weather.headlights_required;
        if (wcount > 0U && app->settings.traffic_density > 0U) {
            ds_ai_traffic_step(
                &app->traffic, &wview, &app->country, &app->vehicle,
                nullptr, 0U, app->settings.traffic_density,
                force_hl, app->sim_time_s, dt
            );
        }
        if (wcount > 0U && app->settings.transit_enabled) {
            ds_transit_step(
                &app->transit, &wview, &app->country, &app->vehicle,
                true, force_hl, app->sim_time_s, dt
            );
        }
        /* Keep articulated trailer flush on sloped terrain during start-screen 3D preview. */
        if (app->vehicle.trailer_active && app->snapped_once) {
            float ty = ds_tile_mgr_sample_surface(
                &app->tiles, app->vehicle.trailer_pos, app->vehicle.pos.y, true, nullptr, nullptr
            ) + DS_TIRE_SURFACE_BIAS_M;
            ds_vehicle_update_trailer_ground(&app->vehicle, &app->vehicle_def, ty);
        }

        /* Smooth, slow continuous 360-degree circular orbit around the selected 3D vehicle. */
        app->preview_angle += dt * 0.24f;
        if (app->preview_angle > 2.0f * DS_PI_F) {
            app->preview_angle -= 2.0f * DS_PI_F;
        }
        float ang = app->vehicle.yaw_rad + (DS_PI_F - 0.92f) + app->preview_angle;

        float rig_len = app->vehicle_def.length_m;
        float rig_h = app->vehicle_def.height_m;
        float want_shift_z = 0.0f;
        if (app->vehicle.trailer_active) {
            rig_len += app->vehicle_def.trailer_length_m + 0.9f;
            if (app->vehicle_def.trailer_height_m > rig_h) rig_h = app->vehicle_def.trailer_height_m;
            want_shift_z = 0.5f * (app->vehicle_def.trailer_axle_offset_m + 1.15f);
        }

        float fov_deg = (aspect < 0.85f) ? 50.0f : 46.0f;
        float base_dist = ds_clampf(rig_len * 1.38f + 0.75f, 3.65f, 16.0f);
        float aspect_boost = (aspect < 1.0f) ? ds_clampf(0.88f / fmaxf(aspect, 0.48f), 1.0f, 1.72f) : 1.0f;
        float want_dist = base_dist * aspect_boost;
        float want_height = fmaxf(rig_h * 0.82f + want_dist * 0.24f, 1.45f);
        /* Aim slightly below vehicle midpoint so the 3D model frames cleanly above the 3 bottom control rows. */
        float y_shift = (aspect < 0.85f) ? (want_dist * 0.14f) : ((aspect > 1.85f) ? (want_dist * 0.13f) : (want_dist * 0.10f));
        float want_tgt_y = rig_h * 0.46f - y_shift;

        if (!app->preview_cam_init) {
            app->preview_dist = want_dist;
            app->preview_height = want_height;
            app->preview_shift_z = want_shift_z;
            app->preview_tgt_y = want_tgt_y;
            app->preview_cam_init = true;
        } else {
            float k = 1.0f - expf(-dt * 7.0f);
            app->preview_dist = ds_lerpf(app->preview_dist, want_dist, k);
            app->preview_height = ds_lerpf(app->preview_height, want_height, k);
            app->preview_shift_z = ds_lerpf(app->preview_shift_z, want_shift_z, k);
            app->preview_tgt_y = ds_lerpf(app->preview_tgt_y, want_tgt_y, k);
        }

        float pivot_x = app->vehicle.pos.x + sinf(app->vehicle.yaw_rad) * app->preview_shift_z;
        float pivot_z = app->vehicle.pos.z + cosf(app->vehicle.yaw_rad) * app->preview_shift_z;
        ds_vec3_t eye = {
            pivot_x + sinf(ang) * app->preview_dist,
            app->vehicle.pos.y + app->preview_height,
            pivot_z + cosf(ang) * app->preview_dist,
        };
        ds_vec3_t target = {pivot_x, app->vehicle.pos.y + app->preview_tgt_y, pivot_z};
        app->camera.eye = eye;
        app->camera.target = target;
        app->camera.view = ds_mat4_look_at(eye, target, (ds_vec3_t){0, 1, 0});
        app->camera.proj = ds_mat4_perspective(fov_deg * DS_DEG2RAD_F, aspect, 0.15f, 900.0f);
        app->camera.vp = ds_mat4_mul(app->camera.proj, app->camera.view);
        ds_vec3_t f = ds_vec3_norm(ds_vec3_sub(target, eye));
        ds_vec3_t r = ds_vec3_norm(ds_vec3_cross(f, (ds_vec3_t){0, 1, 0}));
        ds_vec3_t u = ds_vec3_cross(r, f);
        float th = tanf(fov_deg * DS_DEG2RAD_F * 0.5f);
        ds_vec3_t rx = ds_vec3_scale(r, th * aspect);
        ds_vec3_t uy = ds_vec3_scale(u, th);
        app->camera.inv_vp = (ds_mat4_t){.m = {
            rx.x, rx.y, rx.z, 0,
            uy.x, uy.y, uy.z, 0,
            f.x,  f.y,  f.z,  0,
            0,    0,    0,    1,
        }};
    }

    ds_renderer_draw_frame(
        &app->renderer,
        &app->gl,
        &app->camera,
        &sun,
        &app->tiles,
        &app->country,
        &app->settings,
        &app->vehicle,
        &app->vehicle_def,
        &app->traffic,
        &app->pedestrians,
        &app->weather,
        &app->roadworks,
        &app->transit,
        &app->maneuvers,
        &app->route,
        &app->trail,
        app->screen == DS_SCREEN_DRIVING ? app->settings.camera_mode : DS_CAM_CHASE,
        app->sim_time_s,
        app->screen == DS_SCREEN_DRIVING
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
    ds_latlon_t photo_ll = ds_local_to_geo(&app->tiles.world_origin, app->camera.photo_pos);

    char gear_str[8];
    if (app->vehicle.transmission == DS_TRANS_MANUAL || app->vehicle.transmission == DS_TRANS_MANUAL_ASSIST) {
        if (app->vehicle.manual_gear < 0) strcpy(gear_str, "R");
        else if (app->vehicle.manual_gear == 0) strcpy(gear_str, "N");
        else snprintf(gear_str, sizeof(gear_str), "%d", (int)app->vehicle.manual_gear);
    } else {
        strcpy(gear_str, (app->vehicle.gear == DS_GEAR_R) ? "R" : ((app->vehicle.gear == DS_GEAR_N) ? "N" : "D"));
    }

    const char *notice_raw = app->notice_str_id > 0 ? ds_i18n_get(app->settings.lang, (ds_str_id_t)app->notice_str_id) : "";

    char street_esc[96], notice_esc[192], nav_street_esc[96], nav_dest_esc[96];
    char v_title_esc[128], v_tip_esc[224];
    json_escape(app->current_street, street_esc, sizeof(street_esc));
    json_escape(notice_raw, notice_esc, sizeof(notice_esc));
    json_escape(app->route.next_street, nav_street_esc, sizeof(nav_street_esc));
    json_escape(app->route.dest_label, nav_dest_esc, sizeof(nav_dest_esc));

    bool toast_on = app->settings.stvo_instructor && app->stvo.toast_timer > 0.0f && app->stvo.active_toast.rule != DS_VIOL_NONE;
    ds_stvo_rule_t vrule = toast_on ? app->stvo.active_toast.rule : DS_VIOL_NONE;
    json_escape(ds_stvo_rule_title(vrule, app->settings.lang), v_title_esc, sizeof(v_title_esc));
    json_escape(ds_stvo_rule_tip(vrule, app->settings.lang), v_tip_esc, sizeof(v_tip_esc));

    bool click = app->pending_click_audio;
    app->pending_click_audio = false;
    bool voice_ping = app->route.voice_trigger_pending;
    app->route.voice_trigger_pending = false;

    uint16_t spd_lim = (app->route.active && app->route.current_limit_kmh > 0U)
        ? app->route.current_limit_kmh
        : app->current_speed_limit_kmh;
    spd_lim = apply_category_speed_cap(&app->vehicle_def, app->vehicle.bus_type, spd_lim);
    if (app->roadworks.player_in_workzone && app->roadworks.active_workzone_limit_kmh > 0U) {
        spd_lim = app->roadworks.active_workzone_limit_kmh;
    }
    const ds_license_cat_t *cur_cat = ds_license_cat_get(app->vehicle_def.license_category);
    const char *cat_code = (cur_cat != nullptr) ? cur_cat->code : "B";
    float exam_rem = fmaxf(0.0f, app->stvo.exam_time_limit_s - app->stvo.exam_elapsed_s);

    bool ap_takeover = app->autopilot_takeover_pulse;
    app->autopilot_takeover_pulse = false;
    bool tour_pulse = app->tour.stop_arrived_pulse;
    app->tour.stop_arrived_pulse = false;

    char tour_title_esc[160], tour_next_esc[140], tour_guide_esc[320], tour_aname_esc[140], tour_aguide_esc[320];
    const char *tnext = (app->tour.state == DS_TOUR_RUNNING && app->tour.current_stop < app->tour.stop_count)
        ? app->tour.stops[app->tour.current_stop].name : "";
    const char *tguide = (app->tour.state == DS_TOUR_RUNNING && app->tour.current_stop < app->tour.stop_count)
        ? app->tour.stops[app->tour.current_stop].guide : "";
    json_escape(app->tour.title, tour_title_esc, sizeof(tour_title_esc));
    json_escape(tnext, tour_next_esc, sizeof(tour_next_esc));
    json_escape(tguide, tour_guide_esc, sizeof(tour_guide_esc));
    json_escape(app->tour.arrived_stop_name, tour_aname_esc, sizeof(tour_aname_esc));
    json_escape(app->tour.arrived_stop_guide, tour_aguide_esc, sizeof(tour_aguide_esc));

    snprintf(
        app->hud_json, sizeof(app->hud_json),
        "{\"screen\":%u,\"speed_kmh\":%.1f,\"rpm\":%.0f,\"gear\":\"%s\",\"gear_num\":%u,"
        "\"trans\":%u,\"stalled\":%s,\"clutch\":%.2f,\"ps\":%u,\"loaded\":%s,\"bus_type\":%u,"
        "\"grade_pct\":%.1f,\"elev_m\":%.0f,"
        "\"handbrake\":%s,\"cruise_on\":%s,\"cruise_kmh\":%.0f,\"limit_kmh\":%u,"
        "\"blink_l\":%s,\"blink_r\":%s,\"hazard\":%s,\"low_beam\":%s,\"high_beam\":%s,"
        "\"brake\":%s,\"horn\":%s,\"click\":%s,\"cam\":%u,\"mirrors\":%s,"
        "\"photo\":%s,\"photo_lat\":%.6f,\"photo_lon\":%.6f,"
        "\"lat\":%.6f,\"lon\":%.6f,\"yaw\":%.3f,\"tiles\":%u,\"rg_ready\":%s,"
        "\"street\":\"%s\",\"notice\":\"%s\","
        "\"nav_on\":%s,\"nav_man\":%u,\"nav_dist\":%.0f,\"nav_rem\":%.0f,"
        "\"nav_street\":\"%s\",\"nav_dest\":\"%s\",\"nav_voice\":%s,"
        "\"stvo_on\":%s,\"score\":%d,\"viol_cnt\":%u,\"good_cnt\":%u,"
        "\"ai_cnt\":%u,\"ped_cnt\":%u,"
        "\"exam_state\":%u,\"exam_rem_s\":%.0f,\"exam_dist_m\":%.0f,\"exam_target_m\":%.0f,"
        "\"toast_on\":%s,\"v_id\":%u,\"v_sev\":%u,\"v_pts\":%u,"
        "\"v_ref\":\"%s\",\"v_url\":\"%s\",\"v_title\":\"%s\",\"v_tip\":\"%s\","
        "\"weather_mode\":%u,\"weather\":%u,\"temp_c\":%.0f,\"grip\":%.2f,"
        "\"in_wz\":%s,\"wz_cnt\":%u,\"tr_cnt\":%u,\"pt_real\":%s,\"hl_req\":%s,"
        "\"lic_cat\":\"%s\",\"has_trailer\":%s,\"hitch_deg\":%.1f,\"jackknife\":%s,"
        "\"man_kind\":%u,\"man_state\":%u,\"man_pct\":%u,\"man_dist\":%.1f,"
        "\"man_target\":%.1f,\"man_spd\":%.0f,\"man_react\":%.2f,\"man_done\":%u,"
        "\"ap_on\":%s,\"ap_demo\":%s,\"ap_reason\":\"%s\",\"ap_tgt_kmh\":%.0f,\"ap_takeover\":%s,"
        "\"tour_on\":%s,\"tour_kind\":%u,\"tour_state\":%u,\"tour_stop\":%u,\"tour_stops\":%u,"
        "\"tour_dist_m\":%.0f,\"tour_title\":\"%s\",\"tour_next\":\"%s\",\"tour_guide\":\"%s\","
        "\"tour_pulse\":%s,\"tour_aname\":\"%s\",\"tour_aguide\":\"%s\"}",
        (unsigned)app->screen,
        (double)(fabsf(app->vehicle.speed_mps) * 3.6f),
        (double)app->vehicle.engine_rpm,
        gear_str,
        (unsigned)app->vehicle.auto_gear_num,
        (unsigned)app->vehicle.transmission,
        app->vehicle.stalled ? "true" : "false",
        (double)app->input.clutch,
        (unsigned)app->settings.engine_power_ps,
        app->vehicle.truck_loaded ? "true" : "false",
        (unsigned)app->vehicle.bus_type,
        (double)(app->vehicle.slope_grade * 100.0f),
        (double)(app->vehicle.pos.y + DS_ELEV_REF_M),
        app->vehicle.handbrake ? "true" : "false",
        app->vehicle.cruise_active ? "true" : "false",
        (double)app->vehicle.cruise_target_kmh,
        (unsigned)spd_lim,
        ds_vehicle_lights_left_lit(&app->vehicle.lights) ? "true" : "false",
        ds_vehicle_lights_right_lit(&app->vehicle.lights) ? "true" : "false",
        app->vehicle.lights.hazard ? "true" : "false",
        app->vehicle.lights.low_beam ? "true" : "false",
        app->vehicle.lights.high_beam ? "true" : "false",
        app->vehicle.lights.brake_lights ? "true" : "false",
        app->vehicle.lights.horn_active ? "true" : "false",
        click ? "true" : "false",
        (unsigned)app->settings.camera_mode,
        app->settings.virtual_mirrors ? "true" : "false",
        app->camera.photo_mode ? "true" : "false",
        photo_ll.lat,
        photo_ll.lon,
        ll.lat,
        ll.lon,
        (double)app->vehicle.yaw_rad,
        (unsigned)app->tiles.loaded_count,
        app->routing_graph.loaded ? "true" : "false",
        street_esc,
        notice_esc,
        app->route.active ? "true" : "false",
        (unsigned)app->route.next_maneuver,
        (double)app->route.dist_to_maneuver_m,
        (double)app->route.remaining_dist_m,
        nav_street_esc,
        nav_dest_esc,
        voice_ping ? "true" : "false",
        app->settings.stvo_instructor ? "true" : "false",
        (int)app->stvo.score,
        (unsigned)app->stvo.total_violations,
        (unsigned)app->stvo.good_habits,
        (unsigned)app->traffic.active_count,
        (unsigned)app->pedestrians.active_count,
        (unsigned)app->stvo.exam_state,
        (double)exam_rem,
        (double)app->stvo.exam_dist_m,
        (double)app->stvo.exam_target_m,
        toast_on ? "true" : "false",
        (unsigned)app->stvo.active_toast.seq_id,
        (unsigned)app->stvo.active_toast.severity,
        (unsigned)app->stvo.active_toast.penalty_pts,
        ds_stvo_rule_law_ref(vrule),
        ds_stvo_rule_law_url(vrule),
        v_title_esc,
        v_tip_esc,
        (unsigned)app->weather.mode,
        (unsigned)app->weather.effective_kind,
        (double)app->weather.temp_c,
        (double)app->weather.surface_grip,
        app->roadworks.player_in_workzone ? "true" : "false",
        (unsigned)app->roadworks.active_count,
        (unsigned)app->transit.active_count,
        app->transit.real_routes_loaded ? "true" : "false",
        app->weather.headlights_required ? "true" : "false",
        cat_code,
        app->vehicle.trailer_active ? "true" : "false",
        (double)app->vehicle.trailer_hitch_angle_deg,
        app->vehicle.trailer_jackknife_warn ? "true" : "false",
        (unsigned)app->maneuvers.kind,
        (unsigned)app->maneuvers.state,
        (unsigned)app->maneuvers.progress_pct,
        (double)app->maneuvers.measured_brake_dist_m,
        (double)app->maneuvers.target_brake_dist_m,
        (double)app->maneuvers.target_speed_kmh,
        (double)app->maneuvers.measured_react_s,
        (unsigned)app->maneuvers.completed_mask,
        app->autopilot.active ? "true" : "false",
        app->autopilot.continuous_demo ? "true" : "false",
        ds_autopilot_reason_code(app->autopilot.reason),
        (double)app->autopilot.target_speed_kmh,
        ap_takeover ? "true" : "false",
        app->tour.state == DS_TOUR_RUNNING ? "true" : "false",
        (unsigned)app->tour.kind,
        (unsigned)app->tour.state,
        (unsigned)app->tour.current_stop,
        (unsigned)app->tour.stop_count,
        (double)app->tour.dist_to_stop_m,
        tour_title_esc,
        tour_next_esc,
        tour_guide_esc,
        tour_pulse ? "true" : "false",
        tour_aname_esc,
        tour_aguide_esc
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

const char *ds_app_build_route_json(ds_app_t *app) {
    if (app == nullptr || !app->route.active || app->route.pt_count == 0U) return "[]";
    size_t pos = 0;
    size_t cap = sizeof(app->route_json);
    pos += (size_t)snprintf(app->route_json + pos, cap - pos, "[");
    /* Decimate smoothly if route has >600 vertices so JSON stays tiny & instant for 2D map. */
    size_t step = (app->route.pt_count > 600U) ? (app->route.pt_count / 600U + 1U) : 1U;
    bool first = true;
    for (size_t i = 0; i < app->route.pt_count; i += step) {
        if (pos + 32U >= cap) break;
        pos += (size_t)snprintf(
            app->route_json + pos, cap - pos,
            "%s[%.5f,%.5f]",
            first ? "" : ",",
            app->route.pts[i].lat,
            app->route.pts[i].lon
        );
        first = false;
    }
    if (app->route.pt_count > 1U && pos + 32U < cap) {
        size_t last = app->route.pt_count - 1U;
        pos += (size_t)snprintf(
            app->route_json + pos, cap - pos,
            ",[%.5f,%.5f]",
            app->route.pts[last].lat,
            app->route.pts[last].lon
        );
    }
    snprintf(app->route_json + pos, cap - pos, "]");
    return app->route_json;
}

const char *ds_app_build_trail_json(ds_app_t *app) {
    if (app == nullptr || app->trail.count == 0U) return "[]";
    size_t pos = 0;
    size_t cap = sizeof(app->trail_json);
    pos += (size_t)snprintf(app->trail_json + pos, cap - pos, "[");
    size_t start_i = (app->trail.count == DS_TRAIL_MAX_PTS) ? app->trail.head : 0U;
    for (size_t k = 0; k < app->trail.count; ++k) {
        if (pos + 32U >= cap) break;
        ds_latlon_t p = app->trail.pts[(start_i + k) % DS_TRAIL_MAX_PTS];
        pos += (size_t)snprintf(
            app->trail_json + pos, cap - pos,
            "%s[%.5f,%.5f]",
            k == 0U ? "" : ",",
            p.lat, p.lon
        );
    }
    snprintf(app->trail_json + pos, cap - pos, "]");
    return app->trail_json;
}

const char *ds_app_build_violations_json(ds_app_t *app) {
    if (app == nullptr) return "{}";
    ds_stvo_log_to_json(&app->stvo, app->settings.lang, app->violations_json, sizeof(app->violations_json));
    return app->violations_json;
}

const char *ds_app_build_traffic_json(ds_app_t *app) {
    if (app == nullptr) return "[]";
    size_t pos = 0U;
    size_t cap = sizeof(app->traffic_json);
    pos += (size_t)snprintf(app->traffic_json + pos, cap - pos, "[");
    bool first = true;
    for (int i = 0; i < DS_AI_MAX_VEHICLES && pos + 48U < cap; ++i) {
        const ds_ai_vehicle_t *c = &app->traffic.cars[i];
        if (!c->active) continue;
        ds_latlon_t ll = ds_local_to_geo(&app->tiles.world_origin, c->pos);
        pos += (size_t)snprintf(
            app->traffic_json + pos, cap - pos,
            "%s[%.5f,%.5f,%.2f,%u]",
            first ? "" : ",",
            ll.lat, ll.lon, (double)c->yaw_rad, (unsigned)c->style
        );
        first = false;
    }
    snprintf(app->traffic_json + pos, cap - pos, "]");
    return app->traffic_json;
}

const char *ds_app_build_env_json(ds_app_t *app) {
    if (app == nullptr) return "{\"pt_real\":false,\"roadworks\":[],\"transit\":[],\"pt_stops\":[]}";
    size_t pos = 0U;
    size_t cap = sizeof(app->env_json);
    pos += (size_t)snprintf(
        app->env_json + pos, cap - pos,
        "{\"pt_real\":%s,\"roadworks\":[",
        app->transit.real_routes_loaded ? "true" : "false"
    );
    bool first = true;
    for (int i = 0; i < DS_MAX_ROADWORKS && pos + 48U < cap; ++i) {
        const ds_roadwork_t *z = &app->roadworks.zones[i];
        if (!z->active) continue;
        ds_latlon_t ll = ds_local_to_geo(&app->tiles.world_origin, z->center_pos);
        pos += (size_t)snprintf(
            app->env_json + pos, cap - pos,
            "%s[%.5f,%.5f]",
            first ? "" : ",",
            ll.lat, ll.lon
        );
        first = false;
    }
    pos += (size_t)snprintf(app->env_json + pos, cap - pos, "],\"transit\":[");
    first = true;
    for (int i = 0; i < DS_MAX_TRANSIT && pos + 200U < cap; ++i) {
        const ds_transit_veh_t *v = &app->transit.vehs[i];
        if (!v->active) continue;
        ds_latlon_t ll = ds_local_to_geo(&app->tiles.world_origin, v->pos);
        char line_esc[24], ref_esc[20], dest_esc[64], stop_esc[64];
        json_escape(v->line_code, line_esc, sizeof(line_esc));
        json_escape(v->line_ref, ref_esc, sizeof(ref_esc));
        json_escape(v->destination, dest_esc, sizeof(dest_esc));
        json_escape(v->stop_name, stop_esc, sizeof(stop_esc));
        pos += (size_t)snprintf(
            app->env_json + pos, cap - pos,
            "%s[%.5f,%.5f,%.2f,%u,\"%s\",%s,\"%s\",\"%s\",\"%s\"]",
            first ? "" : ",",
            ll.lat, ll.lon, (double)v->yaw_rad,
            (unsigned)v->kind, line_esc,
            v->at_stop ? "true" : "false",
            ref_esc, dest_esc, stop_esc
        );
        first = false;
    }
    pos += (size_t)snprintf(app->env_json + pos, cap - pos, "],\"pt_stops\":[");
    first = true;
    uint32_t stops_emitted = 0U;
    for (int si = 0; si < DS_TILE_CACHE_SLOTS && stops_emitted < 80U && pos + 128U < cap; ++si) {
        const ds_tile_slot_t *slot = &app->tiles.slots[si];
        if (slot->state != DS_TILE_READY) continue;
        ds_vec3_t toff = ds_tile_mgr_slot_offset(&app->tiles, slot);
        for (uint32_t pi = 0; pi < slot->data.pt_stop_count && stops_emitted < 80U && pos + 128U < cap; ++pi) {
            const ds_dsmt_pt_stop_t *st = &slot->data.pt_stops[pi];
            ds_vec3_t wp = {st->x + toff.x, st->y + toff.y, st->z + toff.z};
            ds_latlon_t ll = ds_local_to_geo(&app->tiles.world_origin, wp);
            char name_esc[64];
            json_escape(ds_tile_str(&slot->data, st->name_off), name_esc, sizeof(name_esc));
            pos += (size_t)snprintf(
                app->env_json + pos, cap - pos,
                "%s[%.5f,%.5f,%u,\"%s\"]",
                first ? "" : ",",
                ll.lat, ll.lon, (unsigned)st->kind, name_esc
            );
            first = false;
            stops_emitted++;
        }
    }
    snprintf(app->env_json + pos, cap - pos, "]}");
    return app->env_json;
}

const char *ds_app_build_theory_json(ds_app_t *app) {
    if (app == nullptr) return "{\"loaded\":false}";
    ds_theory_session_write_state_json(
        &app->theory_session,
        app->settings.lang,
        app->theory_json,
        sizeof(app->theory_json)
    );
    return app->theory_json;
}

const char *ds_app_build_mastery_json(ds_app_t *app) {
    if (app == nullptr) return "[]";
    ds_theory_session_write_mastery_json(
        &app->theory_session,
        app->mastery_json,
        sizeof(app->mastery_json)
    );
    return app->mastery_json;
}

const char *ds_app_build_tour_catalog_json(ds_app_t *app) {
    if (app == nullptr) return "{\"tours\":[]}";
    ds_tour_write_catalog_json(app->settings.lang, app->tour_json, sizeof(app->tour_json));
    return app->tour_json;
}

const char *ds_app_build_tour_state_json(ds_app_t *app) {
    if (app == nullptr) return "{\"active\":false,\"state\":0}";
    ds_tour_write_state_json(&app->tour, app->tour_json, sizeof(app->tour_json));
    return app->tour_json;
}

#endif /* __EMSCRIPTEN__ */
