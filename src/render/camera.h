/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Upgraded cameras, smart look, shoulder check, mirrors & Photo Mode */

#ifndef DRIVESIM_RENDER_CAMERA_H
#define DRIVESIM_RENDER_CAMERA_H

#include "core/math3d.h"
#include "core/settings.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_physics.h"

typedef struct {
    ds_vec3_t eye;
    ds_vec3_t target;
    float smooth_yaw;
    float smooth_y;
    float smooth_pitch;
    float smart_yaw; /* Smooth automatic glance into steering/blinker */
    float shoulder_yaw; /* Smooth +/-122 deg Schulterblick glance */
    float free_yaw; /* User free-look yaw offset */
    float free_pitch; /* User free-look pitch offset */
    int8_t shoulder_dir; /* -1 left, 0 center, +1 right */

    /* Photo Mode (F) free-fly state */
    bool photo_mode;
    ds_vec3_t photo_pos;
    float photo_yaw;
    float photo_pitch;

    float fov_deg;
    float far_plane;
    bool initialized;
    ds_mat4_t view;
    ds_mat4_t proj;
    ds_mat4_t vp;
    ds_mat4_t inv_vp;
} ds_camera_t;

void ds_camera_reset(ds_camera_t *cam, const ds_vehicle_state_t *veh);
void ds_camera_reset_look(ds_camera_t *cam);
void ds_camera_add_free_look(ds_camera_t *cam, float dyaw_rad, float dpitch_rad);
void ds_camera_set_shoulder(ds_camera_t *cam, int8_t dir);
void ds_camera_set_photo_mode(ds_camera_t *cam, bool enabled, const ds_vehicle_state_t *veh);
void ds_camera_step_photo(
    ds_camera_t *cam,
    float move_fwd,
    float move_right,
    float move_up,
    bool fast,
    float aspect,
    float dt
);

/* Backward-compatible v0.1.0 wrapper. */
void ds_camera_update(
    ds_camera_t *cam,
    ds_camera_mode_t mode,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *def,
    float aspect,
    float dt
);

/* Full v0.2.0 camera update supporting smart look, shoulder check, seat X/Y/Z, FOV & draw distance. */
void ds_camera_update_v2(
    ds_camera_t *cam,
    const ds_settings_t *settings,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *def,
    float aspect,
    float dt
);

/* Build a rear-facing left or right virtual mirror camera (F2). */
void ds_camera_build_mirror(
    ds_camera_t *out,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *def,
    bool is_right_mirror,
    float aspect,
    float far_plane
);

/* Compute normalized world-space ray direction from NDC coordinates (-1..+1). */
ds_vec3_t ds_camera_screen_ray(const ds_camera_t *cam, float ndc_x, float ndc_y);

#endif /* DRIVESIM_RENDER_CAMERA_H */
