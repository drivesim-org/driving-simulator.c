/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — 3rd-person, hood, and cockpit camera controller */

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
    bool initialized;
    ds_mat4_t view;
    ds_mat4_t proj;
    ds_mat4_t vp;
    ds_mat4_t inv_vp;
} ds_camera_t;

void ds_camera_reset(ds_camera_t *cam, const ds_vehicle_state_t *veh);
void ds_camera_update(
    ds_camera_t *cam,
    ds_camera_mode_t mode,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *def,
    float aspect,
    float dt
);

#endif /* DRIVESIM_RENDER_CAMERA_H */
