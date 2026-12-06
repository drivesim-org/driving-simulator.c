/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — 3rd-person, hood, and cockpit camera controller */

#include "render/camera.h"
#include <math.h>

static ds_vec3_t transform_local(ds_vec3_t origin, float yaw, ds_vec3_t local) {
    float c = cosf(yaw);
    float s = sinf(yaw);
    /* Matches ds_mat4_rotate_y(yaw):
     * x' = c*x + s*z
     * z' = -s*x + c*z
     */
    return (ds_vec3_t){
        .x = origin.x + c * local.x + s * local.z,
        .y = origin.y + local.y,
        .z = origin.z - s * local.x + c * local.z,
    };
}

static ds_mat4_t mat4_invert_rigid_vp(ds_vec3_t eye, ds_vec3_t target, float fov_y_rad, float aspect) {
    /* Construct inverse view-projection for sky ray direction directly without heavy general 4x4 inversion. */
    ds_vec3_t f = ds_vec3_norm(ds_vec3_sub(target, eye));
    ds_vec3_t r = ds_vec3_norm(ds_vec3_cross(f, (ds_vec3_t){0.0f, 1.0f, 0.0f}));
    ds_vec3_t u = ds_vec3_cross(r, f);

    float tan_half = tanf(fov_y_rad * 0.5f);
    ds_vec3_t rx = ds_vec3_scale(r, tan_half * aspect);
    ds_vec3_t uy = ds_vec3_scale(u, tan_half);

    /* For clip point (ndc_x, ndc_y, 1, 1): ray_dir = rx * ndc_x + uy * ndc_y + f. */
    ds_mat4_t inv = {};
    inv.m[0] = rx.x; inv.m[1] = rx.y; inv.m[2] = rx.z; inv.m[3] = 0.0f;
    inv.m[4] = uy.x; inv.m[5] = uy.y; inv.m[6] = uy.z; inv.m[7] = 0.0f;
    inv.m[8] = f.x;  inv.m[9] = f.y;  inv.m[10] = f.z; inv.m[11] = 0.0f;
    inv.m[12] = 0.0f; inv.m[13] = 0.0f; inv.m[14] = 0.0f; inv.m[15] = 1.0f;
    return inv;
}

void ds_camera_reset(ds_camera_t *cam, const ds_vehicle_state_t *veh) {
    if (cam == nullptr || veh == nullptr) return;
    cam->smooth_yaw = veh->yaw_rad;
    cam->initialized = false;
}

void ds_camera_update(
    ds_camera_t *cam,
    ds_camera_mode_t mode,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *def,
    float aspect,
    float dt
) {
    if (cam == nullptr || veh == nullptr || def == nullptr) return;
    if (aspect < 0.2f) aspect = 0.2f;

    float fov_deg = 58.0f;
    if (mode == DS_CAM_CHASE) {
        if (!cam->initialized) {
            cam->smooth_yaw = veh->yaw_rad;
            cam->initialized = true;
        } else {
            float dyaw = ds_wrap_angle(veh->yaw_rad - cam->smooth_yaw);
            cam->smooth_yaw = ds_wrap_angle(cam->smooth_yaw + dyaw * ds_clampf(dt * 6.5f, 0.0f, 1.0f));
        }
        /* Frame the car cleanly above the bottom HUD cluster with the rear maureranton.com plate crisp and centered. */
        ds_vec3_t offset = {def->cam_chase_offset.x, def->cam_chase_offset.y + 0.38f, def->cam_chase_offset.z + 0.55f};
        ds_vec3_t look = {def->cam_chase_target.x, 0.55f, -4.2f};
        cam->eye = transform_local(veh->pos, cam->smooth_yaw, offset);
        cam->target = transform_local(veh->pos, cam->smooth_yaw, look);
        fov_deg = 52.0f;
    } else if (mode == DS_CAM_HOOD) {
        cam->eye = transform_local(veh->pos, veh->yaw_rad, def->cam_hood_pos);
        cam->target = transform_local(veh->pos, veh->yaw_rad, (ds_vec3_t){0.0f, def->cam_hood_pos.y - 0.12f, -24.0f});
        cam->smooth_yaw = veh->yaw_rad;
        cam->initialized = true;
        fov_deg = 62.0f;
    } else {
        /* Cockpit view inside the cabin looking over the animated steering wheel. */
        cam->eye = transform_local(veh->pos, veh->yaw_rad, def->cam_cockpit_pos);
        cam->target = transform_local(
            veh->pos, veh->yaw_rad,
            (ds_vec3_t){def->cam_cockpit_pos.x, def->cam_cockpit_pos.y - 0.14f, -22.0f}
        );
        cam->smooth_yaw = veh->yaw_rad;
        cam->initialized = true;
        fov_deg = def->cam_cockpit_fov_deg > 40.0f ? def->cam_cockpit_fov_deg : 68.0f;
    }

    float fov_rad = fov_deg * DS_DEG2RAD_F;
    cam->view = ds_mat4_look_at(cam->eye, cam->target, (ds_vec3_t){0.0f, 1.0f, 0.0f});
    cam->proj = ds_mat4_perspective(fov_rad, aspect, 0.15f, 900.0f);
    cam->vp = ds_mat4_mul(cam->proj, cam->view);
    cam->inv_vp = mat4_invert_rigid_vp(cam->eye, cam->target, fov_rad, aspect);
}
