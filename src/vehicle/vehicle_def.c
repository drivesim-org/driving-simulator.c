/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — External vehicle.json loader & built-in defaults */

#include "vehicle/vehicle_def.h"

#define JSMN_STATIC
#include "jsmn/jsmn.h"

#include <stdlib.h>
#include <string.h>

static void copy_str(char *dst, size_t cap, const char *src, size_t len) {
    if (cap == 0) return;
    size_t n = len < cap - 1U ? len : cap - 1U;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static bool tok_eq(const char *json, const jsmntok_t *t, const char *lit) {
    size_t n = strlen(lit);
    return t->type == JSMN_STRING && (size_t)(t->end - t->start) == n && memcmp(json + t->start, lit, n) == 0;
}

static int skip_tok(const jsmntok_t *toks, int idx) {
    if (toks[idx].type == JSMN_OBJECT) {
        int cur = idx + 1;
        for (int i = 0; i < toks[idx].size; ++i) {
            cur = skip_tok(toks, cur);
            cur = skip_tok(toks, cur);
        }
        return cur;
    }
    if (toks[idx].type == JSMN_ARRAY) {
        int cur = idx + 1;
        for (int i = 0; i < toks[idx].size; ++i) {
            cur = skip_tok(toks, cur);
        }
        return cur;
    }
    return idx + 1;
}

static float tok_f32(const char *json, const jsmntok_t *t) {
    char buf[48];
    copy_str(buf, sizeof(buf), json + t->start, (size_t)(t->end - t->start));
    return strtof(buf, nullptr);
}

static ds_vec3_t tok_vec3(const char *json, const jsmntok_t *toks, int arr_idx) {
    ds_vec3_t v = {};
    if (toks[arr_idx].type == JSMN_ARRAY && toks[arr_idx].size >= 3) {
        v.x = tok_f32(json, &toks[arr_idx + 1]);
        v.y = tok_f32(json, &toks[arr_idx + 2]);
        v.z = tok_f32(json, &toks[arr_idx + 3]);
    }
    return v;
}

void ds_vehicle_def_init_builtin(ds_vehicle_def_t *def, const char *vehicle_id) {
    if (def == nullptr) return;
    *def = (ds_vehicle_def_t){
        .id = "compact_hatch",
        .model_path = "assets/vehicles/compact_hatch/model.glb",
        .license_category = DS_LIC_B,
        .length_m = 4.28f,
        .width_m = 1.79f,
        .height_m = 1.46f,
        .wheelbase_m = 2.63f,
        .mass_kg = 1340.0f,
        .power_kw = 110.0f,
        .max_speed_kmh = 216.0f,
        .max_steer_deg = 36.0f,
        .accel_mps2 = 4.5f,
        .brake_mps2 = 9.2f,
        .drag_coeff = 0.275f,
        .hitch_supported = true,
        .hitch_pos = {0.0f, 0.34f, 2.29f},
        .cam_chase_offset = {0.0f, 1.87f, 6.29f},
        .cam_chase_target = {0.0f, 1.02f, -2.2f},
        .cam_hood_pos = {0.0f, 1.18f, -0.62f},
        .cam_cockpit_pos = {-0.36f, 1.22f, 0.16f},
        .cam_cockpit_fov_deg = 68.0f,
        .wheel_count = 4U,
        .wheels = {
            {.node_name = "wheel_fl", .pos = {-0.775f, 0.32f, -1.315f}, .radius_m = 0.32f, .steerable = true, .driven = true},
            {.node_name = "wheel_fr", .pos = {0.775f, 0.32f, -1.315f}, .radius_m = 0.32f, .steerable = true, .driven = true},
            {.node_name = "wheel_rl", .pos = {-0.775f, 0.32f, 1.315f}, .radius_m = 0.32f, .steerable = false, .driven = false},
            {.node_name = "wheel_rr", .pos = {0.775f, 0.32f, 1.315f}, .radius_m = 0.32f, .steerable = false, .driven = false},
        },
    };

    if (vehicle_id != nullptr && strcmp(vehicle_id, "city_sedan") == 0) {
        copy_str(def->id, sizeof(def->id), "city_sedan", 10);
        copy_str(def->model_path, sizeof(def->model_path), "assets/vehicles/city_sedan/model.glb", 36);
        def->length_m = 4.71f;
        def->width_m = 1.83f;
        def->height_m = 1.44f;
        def->wheelbase_m = 2.85f;
        def->mass_kg = 1545.0f;
        def->power_kw = 135.0f;
        def->max_speed_kmh = 235.0f;
        def->max_steer_deg = 35.0f;
        def->accel_mps2 = 5.1f;
        def->brake_mps2 = 9.6f;
        def->drag_coeff = 0.23f;
        def->hitch_pos = (ds_vec3_t){0.0f, 0.33f, 2.50f};
        def->cam_chase_offset = (ds_vec3_t){0.0f, 1.85f, 6.51f};
        def->cam_chase_target = (ds_vec3_t){0.0f, 1.00f, -2.2f};
        def->cam_hood_pos = (ds_vec3_t){0.0f, 1.16f, -0.48f};
        def->cam_cockpit_pos = (ds_vec3_t){-0.36f, 1.20f, 0.16f};
        def->wheels[0] = (ds_wheel_def_t){.node_name = "wheel_fl", .pos = {-0.787f, 0.335f, -1.425f}, .radius_m = 0.335f, .steerable = true, .driven = false};
        def->wheels[1] = (ds_wheel_def_t){.node_name = "wheel_fr", .pos = {0.787f, 0.335f, -1.425f}, .radius_m = 0.335f, .steerable = true, .driven = false};
        def->wheels[2] = (ds_wheel_def_t){.node_name = "wheel_rl", .pos = {-0.787f, 0.335f, 1.425f}, .radius_m = 0.335f, .steerable = false, .driven = true};
        def->wheels[3] = (ds_wheel_def_t){.node_name = "wheel_rr", .pos = {0.787f, 0.335f, 1.425f}, .radius_m = 0.335f, .steerable = false, .driven = true};
    } else if (vehicle_id != nullptr && strcmp(vehicle_id, "family_suv") == 0) {
        copy_str(def->id, sizeof(def->id), "family_suv", 10);
        copy_str(def->model_path, sizeof(def->model_path), "assets/vehicles/family_suv/model.glb", 36);
        def->length_m = 4.66f;
        def->width_m = 1.89f;
        def->height_m = 1.64f;
        def->wheelbase_m = 2.87f;
        def->mass_kg = 1790.0f;
        def->power_kw = 150.0f;
        def->max_speed_kmh = 221.0f;
        def->max_steer_deg = 35.0f;
        def->accel_mps2 = 4.8f;
        def->brake_mps2 = 9.0f;
        def->drag_coeff = 0.29f;
        def->hitch_pos = (ds_vec3_t){0.0f, 0.39f, 2.48f};
        def->cam_chase_offset = (ds_vec3_t){0.0f, 2.03f, 6.48f};
        def->cam_chase_target = (ds_vec3_t){0.0f, 1.16f, -2.2f};
        def->cam_hood_pos = (ds_vec3_t){0.0f, 1.32f, -0.54f};
        def->cam_cockpit_pos = (ds_vec3_t){-0.36f, 1.40f, 0.16f};
        def->wheels[0] = (ds_wheel_def_t){.node_name = "wheel_fl", .pos = {-0.809f, 0.365f, -1.435f}, .radius_m = 0.365f, .steerable = true, .driven = true};
        def->wheels[1] = (ds_wheel_def_t){.node_name = "wheel_fr", .pos = {0.809f, 0.365f, -1.435f}, .radius_m = 0.365f, .steerable = true, .driven = true};
        def->wheels[2] = (ds_wheel_def_t){.node_name = "wheel_rl", .pos = {-0.809f, 0.365f, 1.435f}, .radius_m = 0.365f, .steerable = false, .driven = true};
        def->wheels[3] = (ds_wheel_def_t){.node_name = "wheel_rr", .pos = {0.809f, 0.365f, 1.435f}, .radius_m = 0.365f, .steerable = false, .driven = true};
    } else if (vehicle_id != nullptr && strcmp(vehicle_id, "suv_trailer") == 0) {
        ds_vehicle_def_init_builtin(def, "family_suv");
        copy_str(def->id, sizeof(def->id), "suv_trailer", 11);
        def->license_category = DS_LIC_BE;
        def->mass_kg = 3150.0f;
        def->max_speed_kmh = 110.0f;
        def->accel_mps2 = 3.35f;
        def->brake_mps2 = 7.6f;
        def->drag_coeff = 0.44f;
        def->has_trailer = true;
        def->trailer_length_m = 4.20f;
        def->trailer_width_m = 2.02f;
        def->trailer_height_m = 2.15f;
        def->trailer_axle_offset_m = 3.35f;
        def->cam_chase_offset = (ds_vec3_t){0.0f, 2.85f, 10.4f};
        def->cam_chase_target = (ds_vec3_t){0.0f, 1.15f, 0.8f};
    } else if (vehicle_id != nullptr && strcmp(vehicle_id, "box_truck_c") == 0) {
        copy_str(def->id, sizeof(def->id), "box_truck_c", 11);
        copy_str(def->model_path, sizeof(def->model_path), "assets/vehicles/box_truck_c/model.glb", 37);
        def->license_category = DS_LIC_C;
        def->length_m = 7.60f;
        def->width_m = 2.48f;
        def->height_m = 3.32f;
        def->wheelbase_m = 4.30f;
        def->mass_kg = 8400.0f;
        def->power_kw = 185.0f;
        def->max_speed_kmh = 92.0f;
        def->max_steer_deg = 38.0f;
        def->accel_mps2 = 2.45f;
        def->brake_mps2 = 6.8f;
        def->drag_coeff = 0.62f;
        def->hitch_pos = (ds_vec3_t){0.0f, 0.62f, 3.94f};
        def->cam_chase_offset = (ds_vec3_t){0.0f, 3.65f, 10.6f};
        def->cam_chase_target = (ds_vec3_t){0.0f, 1.85f, -1.8f};
        def->cam_hood_pos = (ds_vec3_t){0.0f, 2.22f, -3.55f};
        def->cam_cockpit_pos = (ds_vec3_t){-0.68f, 2.24f, -2.85f};
        def->cam_cockpit_fov_deg = 70.0f;
        def->wheels[0] = (ds_wheel_def_t){.node_name = "wheel_fl", .pos = {-1.065f, 0.48f, -2.35f}, .radius_m = 0.48f, .steerable = true, .driven = false};
        def->wheels[1] = (ds_wheel_def_t){.node_name = "wheel_fr", .pos = {1.065f, 0.48f, -2.35f}, .radius_m = 0.48f, .steerable = true, .driven = false};
        def->wheels[2] = (ds_wheel_def_t){.node_name = "wheel_rl", .pos = {-1.055f, 0.48f, 1.95f}, .radius_m = 0.48f, .steerable = false, .driven = true};
        def->wheels[3] = (ds_wheel_def_t){.node_name = "wheel_rr", .pos = {1.055f, 0.48f, 1.95f}, .radius_m = 0.48f, .steerable = false, .driven = true};
    } else if (vehicle_id != nullptr && strcmp(vehicle_id, "box_truck_ce") == 0) {
        ds_vehicle_def_init_builtin(def, "box_truck_c");
        copy_str(def->id, sizeof(def->id), "box_truck_ce", 12);
        def->license_category = DS_LIC_CE;
        def->mass_kg = 14800.0f;
        def->power_kw = 265.0f;
        def->max_speed_kmh = 88.0f;
        def->accel_mps2 = 2.05f;
        def->brake_mps2 = 6.2f;
        def->drag_coeff = 0.68f;
        def->has_trailer = true;
        def->trailer_length_m = 6.20f;
        def->trailer_width_m = 2.48f;
        def->trailer_height_m = 3.25f;
        def->trailer_axle_offset_m = 4.65f;
        def->cam_chase_offset = (ds_vec3_t){0.0f, 4.10f, 14.5f};
        def->cam_chase_target = (ds_vec3_t){0.0f, 1.85f, 1.2f};
    } else if (vehicle_id != nullptr && strcmp(vehicle_id, "city_scooter_am") == 0) {
        copy_str(def->id, sizeof(def->id), "city_scooter_am", 15);
        copy_str(def->model_path, sizeof(def->model_path), "assets/vehicles/city_scooter_am/model.glb", 41);
        def->license_category = DS_LIC_AM;
        def->length_m = 1.88f;
        def->width_m = 0.72f;
        def->height_m = 1.14f;
        def->wheelbase_m = 1.26f;
        def->mass_kg = 108.0f;
        def->power_kw = 3.5f;
        def->max_speed_kmh = 45.0f;
        def->max_steer_deg = 40.0f;
        def->accel_mps2 = 3.2f;
        def->brake_mps2 = 8.0f;
        def->drag_coeff = 0.42f;
        def->hitch_supported = false;
        def->cam_chase_offset = (ds_vec3_t){0.0f, 1.45f, 3.9f};
        def->cam_chase_target = (ds_vec3_t){0.0f, 0.85f, -1.2f};
        def->cam_hood_pos = (ds_vec3_t){0.0f, 1.10f, -0.35f};
        def->cam_cockpit_pos = (ds_vec3_t){0.0f, 1.32f, 0.12f};
        def->cam_cockpit_fov_deg = 72.0f;
        def->wheel_count = 2U;
        def->wheels[0] = (ds_wheel_def_t){.node_name = "wheel_fl", .pos = {0.0f, 0.25f, -0.64f}, .radius_m = 0.25f, .steerable = true, .driven = false};
        def->wheels[1] = (ds_wheel_def_t){.node_name = "wheel_rl", .pos = {0.0f, 0.25f, 0.62f}, .radius_m = 0.25f, .steerable = false, .driven = true};
    } else if (vehicle_id != nullptr && strcmp(vehicle_id, "sport_moto_a") == 0) {
        copy_str(def->id, sizeof(def->id), "sport_moto_a", 12);
        copy_str(def->model_path, sizeof(def->model_path), "assets/vehicles/sport_moto_a/model.glb", 38);
        def->license_category = DS_LIC_A;
        def->length_m = 2.12f;
        def->width_m = 0.80f;
        def->height_m = 1.12f;
        def->wheelbase_m = 1.45f;
        def->mass_kg = 198.0f;
        def->power_kw = 62.0f;
        def->max_speed_kmh = 195.0f;
        def->max_steer_deg = 35.0f;
        def->accel_mps2 = 6.8f;
        def->brake_mps2 = 9.8f;
        def->drag_coeff = 0.38f;
        def->hitch_supported = false;
        def->cam_chase_offset = (ds_vec3_t){0.0f, 1.50f, 4.3f};
        def->cam_chase_target = (ds_vec3_t){0.0f, 0.90f, -1.5f};
        def->cam_hood_pos = (ds_vec3_t){0.0f, 1.06f, -0.38f};
        def->cam_cockpit_pos = (ds_vec3_t){0.0f, 1.28f, 0.14f};
        def->cam_cockpit_fov_deg = 72.0f;
        def->wheel_count = 2U;
        def->wheels[0] = (ds_wheel_def_t){.node_name = "wheel_fl", .pos = {0.0f, 0.31f, -0.73f}, .radius_m = 0.31f, .steerable = true, .driven = false};
        def->wheels[1] = (ds_wheel_def_t){.node_name = "wheel_rl", .pos = {0.0f, 0.31f, 0.72f}, .radius_m = 0.31f, .steerable = false, .driven = true};
    } else if (vehicle_id != nullptr && strcmp(vehicle_id, "city_bus_d") == 0) {
        copy_str(def->id, sizeof(def->id), "city_bus_d", 10);
        copy_str(def->model_path, sizeof(def->model_path), "assets/vehicles/city_bus_d/model.glb", 36);
        def->license_category = DS_LIC_D;
        def->length_m = 11.40f;
        def->width_m = 2.55f;
        def->height_m = 3.12f;
        def->wheelbase_m = 5.85f;
        def->mass_kg = 12800.0f;
        def->power_kw = 220.0f;
        def->max_speed_kmh = 100.0f;
        def->max_steer_deg = 42.0f;
        def->accel_mps2 = 2.25f;
        def->brake_mps2 = 6.6f;
        def->drag_coeff = 0.58f;
        def->hitch_pos = (ds_vec3_t){0.0f, 0.56f, 5.84f};
        def->cam_chase_offset = (ds_vec3_t){0.0f, 3.85f, 13.8f};
        def->cam_chase_target = (ds_vec3_t){0.0f, 1.85f, -2.5f};
        def->cam_hood_pos = (ds_vec3_t){0.0f, 2.05f, -5.50f};
        def->cam_cockpit_pos = (ds_vec3_t){-0.74f, 2.05f, -4.80f};
        def->cam_cockpit_fov_deg = 72.0f;
        def->wheels[0] = (ds_wheel_def_t){.node_name = "wheel_fl", .pos = {-1.09f, 0.50f, -2.95f}, .radius_m = 0.50f, .steerable = true, .driven = false};
        def->wheels[1] = (ds_wheel_def_t){.node_name = "wheel_fr", .pos = {1.09f, 0.50f, -2.95f}, .radius_m = 0.50f, .steerable = true, .driven = false};
        def->wheels[2] = (ds_wheel_def_t){.node_name = "wheel_rl", .pos = {-1.08f, 0.50f, 2.90f}, .radius_m = 0.50f, .steerable = false, .driven = true};
        def->wheels[3] = (ds_wheel_def_t){.node_name = "wheel_rr", .pos = {1.08f, 0.50f, 2.90f}, .radius_m = 0.50f, .steerable = false, .driven = true};
    } else if (vehicle_id != nullptr && strcmp(vehicle_id, "city_bus_de") == 0) {
        ds_vehicle_def_init_builtin(def, "city_bus_d");
        copy_str(def->id, sizeof(def->id), "city_bus_de", 11);
        def->license_category = DS_LIC_DE;
        def->mass_kg = 15200.0f;
        def->power_kw = 240.0f;
        def->max_speed_kmh = 85.0f;
        def->accel_mps2 = 2.0f;
        def->brake_mps2 = 6.2f;
        def->drag_coeff = 0.62f;
        def->has_trailer = true;
        def->trailer_length_m = 3.80f;
        def->trailer_width_m = 2.15f;
        def->trailer_height_m = 2.05f;
        def->trailer_axle_offset_m = 3.05f;
        def->cam_chase_offset = (ds_vec3_t){0.0f, 4.20f, 16.5f};
        def->cam_chase_target = (ds_vec3_t){0.0f, 1.85f, 0.6f};
    } else if (vehicle_id != nullptr && strcmp(vehicle_id, "farm_tractor_l") == 0) {
        copy_str(def->id, sizeof(def->id), "farm_tractor_l", 14);
        copy_str(def->model_path, sizeof(def->model_path), "assets/vehicles/farm_tractor_l/model.glb", 40);
        def->license_category = DS_LIC_LT;
        def->length_m = 4.65f;
        def->width_m = 2.42f;
        def->height_m = 2.98f;
        def->wheelbase_m = 2.78f;
        def->mass_kg = 6400.0f;
        def->power_kw = 118.0f;
        def->max_speed_kmh = 40.0f;
        def->max_steer_deg = 45.0f;
        def->accel_mps2 = 2.6f;
        def->brake_mps2 = 6.5f;
        def->drag_coeff = 0.78f;
        def->hitch_pos = (ds_vec3_t){0.0f, 0.62f, 2.38f};
        def->cam_chase_offset = (ds_vec3_t){0.0f, 3.30f, 8.2f};
        def->cam_chase_target = (ds_vec3_t){0.0f, 1.65f, -1.6f};
        def->cam_hood_pos = (ds_vec3_t){0.0f, 2.12f, -0.45f};
        def->cam_cockpit_pos = (ds_vec3_t){0.0f, 2.30f, 0.72f};
        def->cam_cockpit_fov_deg = 72.0f;
        def->wheels[0] = (ds_wheel_def_t){.node_name = "wheel_fl", .pos = {-0.94f, 0.52f, -1.48f}, .radius_m = 0.52f, .steerable = true, .driven = true};
        def->wheels[1] = (ds_wheel_def_t){.node_name = "wheel_fr", .pos = {0.94f, 0.52f, -1.48f}, .radius_m = 0.52f, .steerable = true, .driven = true};
        def->wheels[2] = (ds_wheel_def_t){.node_name = "wheel_rl", .pos = {-0.97f, 0.80f, 1.30f}, .radius_m = 0.80f, .steerable = false, .driven = true};
        def->wheels[3] = (ds_wheel_def_t){.node_name = "wheel_rr", .pos = {0.97f, 0.80f, 1.30f}, .radius_m = 0.80f, .steerable = false, .driven = true};
    } else if (vehicle_id != nullptr && strcmp(vehicle_id, "farm_tractor_t") == 0) {
        ds_vehicle_def_init_builtin(def, "farm_tractor_l");
        copy_str(def->id, sizeof(def->id), "farm_tractor_t", 14);
        def->license_category = DS_LIC_LT;
        def->mass_kg = 11200.0f;
        def->power_kw = 165.0f;
        def->max_speed_kmh = 60.0f;
        def->accel_mps2 = 2.3f;
        def->brake_mps2 = 6.0f;
        def->drag_coeff = 0.82f;
        def->has_trailer = true;
        def->trailer_length_m = 5.20f;
        def->trailer_width_m = 2.32f;
        def->trailer_height_m = 2.38f;
        def->trailer_axle_offset_m = 3.95f;
        def->cam_chase_offset = (ds_vec3_t){0.0f, 3.65f, 11.8f};
        def->cam_chase_target = (ds_vec3_t){0.0f, 1.65f, 0.8f};
    }
}

static bool tok_bool(const char *json, const jsmntok_t *t) {
    return t->type == JSMN_PRIMITIVE && (t->end > t->start) && json[t->start] == 't';
}

ds_result_t ds_vehicle_def_parse_json(const char *json, size_t len, ds_vehicle_def_t *out) {
    if (json == nullptr || out == nullptr || len == 0) return DS_ERR_INVALID_ARG;

    jsmn_parser p;
    jsmn_init(&p);
    jsmntok_t toks[512];
    int n = jsmn_parse(&p, json, len, toks, DS_ARRAY_LEN(toks));
    if (n < 1 || toks[0].type != JSMN_OBJECT) return DS_ERR_FORMAT;

    /* Pre-scan "id" so builtin wheel/hitch/trailer defaults match the vehicle package cleanly. */
    char preset_id[32] = "compact_hatch";
    int scan = 1;
    for (int i = 0; i < toks[0].size && scan < n; ++i) {
        if (tok_eq(json, &toks[scan], "id")) {
            const jsmntok_t *v = &toks[scan + 1];
            copy_str(preset_id, sizeof(preset_id), json + v->start, (size_t)(v->end - v->start));
            break;
        }
        scan = skip_tok(toks, scan + 1);
    }
    ds_vehicle_def_init_builtin(out, preset_id);

    int cur = 1;
    for (int i = 0; i < toks[0].size && cur < n; ++i) {
        const jsmntok_t *k = &toks[cur];
        const jsmntok_t *v = &toks[cur + 1];
        if (tok_eq(json, k, "id")) {
            copy_str(out->id, sizeof(out->id), json + v->start, (size_t)(v->end - v->start));
        } else if (tok_eq(json, k, "model")) {
            copy_str(out->model_path, sizeof(out->model_path), json + v->start, (size_t)(v->end - v->start));
        } else if (tok_eq(json, k, "license_category")) {
            char cat_code[8];
            copy_str(cat_code, sizeof(cat_code), json + v->start, (size_t)(v->end - v->start));
            const ds_license_cat_t *cat = ds_license_cat_find_by_code(cat_code);
            if (cat != nullptr) out->license_category = cat->id;
        } else if (tok_eq(json, k, "hitch") && v->type == JSMN_OBJECT) {
            int sub = cur + 2;
            for (int j = 0; j < v->size && sub < n; ++j) {
                const jsmntok_t *sk = &toks[sub];
                const jsmntok_t *sv = &toks[sub + 1];
                if (tok_eq(json, sk, "supported")) out->hitch_supported = tok_bool(json, sv);
                else if (tok_eq(json, sk, "pos")) out->hitch_pos = tok_vec3(json, toks, sub + 1);
                sub = skip_tok(toks, sub + 1);
            }
        } else if (tok_eq(json, k, "trailer") && v->type == JSMN_OBJECT) {
            int sub = cur + 2;
            for (int j = 0; j < v->size && sub < n; ++j) {
                const jsmntok_t *sk = &toks[sub];
                const jsmntok_t *sv = &toks[sub + 1];
                if (tok_eq(json, sk, "enabled")) out->has_trailer = tok_bool(json, sv);
                else if (tok_eq(json, sk, "length_m")) out->trailer_length_m = tok_f32(json, sv);
                else if (tok_eq(json, sk, "width_m")) out->trailer_width_m = tok_f32(json, sv);
                else if (tok_eq(json, sk, "height_m")) out->trailer_height_m = tok_f32(json, sv);
                else if (tok_eq(json, sk, "axle_offset_m")) out->trailer_axle_offset_m = tok_f32(json, sv);
                sub = skip_tok(toks, sub + 1);
            }
        } else if (tok_eq(json, k, "dimensions") && v->type == JSMN_OBJECT) {
            int sub = cur + 2;
            for (int j = 0; j < v->size && sub < n; ++j) {
                const jsmntok_t *sk = &toks[sub];
                const jsmntok_t *sv = &toks[sub + 1];
                if (tok_eq(json, sk, "length_m")) out->length_m = tok_f32(json, sv);
                else if (tok_eq(json, sk, "width_m")) out->width_m = tok_f32(json, sv);
                else if (tok_eq(json, sk, "height_m")) out->height_m = tok_f32(json, sv);
                else if (tok_eq(json, sk, "wheelbase_m")) out->wheelbase_m = tok_f32(json, sv);
                else if (tok_eq(json, sk, "mass_kg")) out->mass_kg = tok_f32(json, sv);
                sub = skip_tok(toks, sub + 1);
            }
        } else if (tok_eq(json, k, "physics") && v->type == JSMN_OBJECT) {
            int sub = cur + 2;
            for (int j = 0; j < v->size && sub < n; ++j) {
                const jsmntok_t *sk = &toks[sub];
                const jsmntok_t *sv = &toks[sub + 1];
                if (tok_eq(json, sk, "engine_power_kw")) out->power_kw = tok_f32(json, sv);
                else if (tok_eq(json, sk, "max_speed_kmh")) out->max_speed_kmh = tok_f32(json, sv);
                else if (tok_eq(json, sk, "max_steer_deg")) out->max_steer_deg = tok_f32(json, sv);
                else if (tok_eq(json, sk, "accel_mps2")) out->accel_mps2 = tok_f32(json, sv);
                else if (tok_eq(json, sk, "brake_mps2")) out->brake_mps2 = tok_f32(json, sv);
                else if (tok_eq(json, sk, "drag_coeff")) out->drag_coeff = tok_f32(json, sv);
                sub = skip_tok(toks, sub + 1);
            }
        } else if (tok_eq(json, k, "cameras") && v->type == JSMN_OBJECT) {
            int sub = cur + 2;
            for (int j = 0; j < v->size && sub < n; ++j) {
                const jsmntok_t *sk = &toks[sub];
                const jsmntok_t *sv = &toks[sub + 1];
                if (tok_eq(json, sk, "chase") && sv->type == JSMN_OBJECT) {
                    int c2 = sub + 2;
                    for (int m = 0; m < sv->size && c2 < n; ++m) {
                        if (tok_eq(json, &toks[c2], "offset")) out->cam_chase_offset = tok_vec3(json, toks, c2 + 1);
                        else if (tok_eq(json, &toks[c2], "look_at")) out->cam_chase_target = tok_vec3(json, toks, c2 + 1);
                        c2 = skip_tok(toks, c2 + 1);
                    }
                } else if (tok_eq(json, sk, "hood") && sv->type == JSMN_OBJECT) {
                    int c2 = sub + 2;
                    for (int m = 0; m < sv->size && c2 < n; ++m) {
                        if (tok_eq(json, &toks[c2], "pos")) out->cam_hood_pos = tok_vec3(json, toks, c2 + 1);
                        c2 = skip_tok(toks, c2 + 1);
                    }
                } else if (tok_eq(json, sk, "cockpit") && sv->type == JSMN_OBJECT) {
                    int c2 = sub + 2;
                    for (int m = 0; m < sv->size && c2 < n; ++m) {
                        if (tok_eq(json, &toks[c2], "pos")) out->cam_cockpit_pos = tok_vec3(json, toks, c2 + 1);
                        else if (tok_eq(json, &toks[c2], "fov_deg")) out->cam_cockpit_fov_deg = tok_f32(json, &toks[c2 + 1]);
                        c2 = skip_tok(toks, c2 + 1);
                    }
                }
                sub = skip_tok(toks, sub + 1);
            }
        }
        cur = skip_tok(toks, cur + 1);
    }

    return DS_OK;
}
