/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Modular external vehicle package definitions */

#ifndef DRIVESIM_VEHICLE_DEF_H
#define DRIVESIM_VEHICLE_DEF_H

#include "core/math3d.h"
#include "core/types.h"
#include "rules/license_cat.h"

#define DS_VEHICLE_MAX_WHEELS 6

typedef struct {
    char node_name[24];
    ds_vec3_t pos;
    float radius_m;
    bool steerable;
    bool driven;
} ds_wheel_def_t;

typedef struct {
    char id[32];
    char model_path[128];
    ds_license_cat_id_t license_category;

    float length_m;
    float width_m;
    float height_m;
    float wheelbase_m;
    float mass_kg;

    float power_kw;
    float max_speed_kmh;
    float max_steer_deg;
    float accel_mps2;
    float brake_mps2;
    float drag_coeff;

    /* Trailer hitch & articulated trailer spec (Category BE / CE / DE). */
    bool hitch_supported;
    ds_vec3_t hitch_pos;
    bool has_trailer;
    float trailer_length_m;
    float trailer_width_m;
    float trailer_height_m;
    float trailer_axle_offset_m;

    /* Camera presets relative to vehicle local space (-Z forward, +Z rear, +Y up). */
    ds_vec3_t cam_chase_offset;
    ds_vec3_t cam_chase_target;
    ds_vec3_t cam_hood_pos;
    ds_vec3_t cam_cockpit_pos;
    float cam_cockpit_fov_deg;

    uint8_t wheel_count;
    ds_wheel_def_t wheels[DS_VEHICLE_MAX_WHEELS];
} ds_vehicle_def_t;

void ds_vehicle_def_init_builtin(ds_vehicle_def_t *def, const char *vehicle_id);
ds_result_t ds_vehicle_def_parse_json(const char *json, size_t len, ds_vehicle_def_t *out);

#endif /* DRIVESIM_VEHICLE_DEF_H */
