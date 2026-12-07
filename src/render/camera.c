/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Upgraded cameras, smart look, shoulder check, mirrors & Photo Mode */

#include "render/camera.h"
#include <math.h>

static ds_vec3_t transform_local(ds_vec3_t origin, float yaw, float pitch, ds_vec3_t local) {
    /* Apply vehicle pitch around local X (nose up = +pitch lifts -Z) then yaw around Y. */
    float cp = cosf(pitch);
    float sp = sinf(pitch);
    float py = cp * local.y - sp * local.z;
    float pz = sp * local.y + cp * local.z;

    float cy = cosf(yaw);
    float sy = sinf(yaw);
    return (ds_vec3_t){
        .x = origin.x + cy * local.x + sy * pz,
        .y = origin.y + py,
        .z = origin.z - sy * local.x + cy * pz,
    };
}

static ds_mat4_t mat4_invert_rigid_vp(ds_vec3_t eye, ds_vec3_t target, float fov_y_rad, float aspect) {
    ds_vec3_t f = ds_vec3_norm(ds_vec3_sub(target, eye));
    ds_vec3_t r = ds_vec3_norm(ds_vec3_cross(f, (ds_vec3_t){0.0f, 1.0f, 0.0f}));
    ds_vec3_t u = ds_vec3_cross(r, f);

    float tan_half = tanf(fov_y_rad * 0.5f);
    ds_vec3_t rx = ds_vec3_scale(r, tan_half * aspect);
    ds_vec3_t uy = ds_vec3_scale(u, tan_half);

    ds_mat4_t inv = {};
    inv.m[0] = rx.x; inv.m[1] = rx.y; inv.m[2] = rx.z; inv.m[3] = 0.0f;
    inv.m[4] = uy.x; inv.m[5] = uy.y; inv.m[6] = uy.z; inv.m[7] = 0.0f;
    inv.m[8] = f.x;  inv.m[9] = f.y;  inv.m[10] = f.z; inv.m[11] = 0.0f;
    inv.m[12] = 0.0f; inv.m[13] = 0.0f; inv.m[14] = 0.0f; inv.m[15] = 1.0f;
    return inv;
}

static void finalize_matrices(ds_camera_t *cam, float fov_deg, float aspect, float near_p, float far_p) {
    if (aspect < 0.2f) aspect = 0.2f;
    if (far_p < 180.0f) far_p = 680.0f;
    cam->fov_deg = fov_deg;
    cam->far_plane = far_p;
    float fov_rad = fov_deg * DS_DEG2RAD_F;
    cam->view = ds_mat4_look_at(cam->eye, cam->target, (ds_vec3_t){0.0f, 1.0f, 0.0f});
    cam->proj = ds_mat4_perspective(fov_rad, aspect, near_p, far_p);
    cam->vp = ds_mat4_mul(cam->proj, cam->view);
    cam->inv_vp = mat4_invert_rigid_vp(cam->eye, cam->target, fov_rad, aspect);
}

void ds_camera_reset(ds_camera_t *cam, const ds_vehicle_state_t *veh) {
    if (cam == nullptr || veh == nullptr) return;
    cam->smooth_yaw = veh->yaw_rad;
    cam->smooth_y = veh->pos.y;
    cam->smooth_pitch = veh->pitch_rad;
    cam->smart_yaw = 0.0f;
    cam->shoulder_yaw = 0.0f;
    cam->free_yaw = 0.0f;
    cam->free_pitch = 0.0f;
    cam->shoulder_dir = 0;
    cam->initialized = false;
}

void ds_camera_reset_look(ds_camera_t *cam) {
    if (cam == nullptr) return;
    cam->free_yaw = 0.0f;
    cam->free_pitch = 0.0f;
    cam->shoulder_dir = 0;
}

void ds_camera_add_free_look(ds_camera_t *cam, float dyaw_rad, float dpitch_rad) {
    if (cam == nullptr) return;
    if (cam->photo_mode) {
        cam->photo_yaw = ds_wrap_angle(cam->photo_yaw + dyaw_rad);
        cam->photo_pitch = ds_clampf(cam->photo_pitch + dpitch_rad, -1.35f, 1.35f);
    } else {
        cam->free_yaw = ds_clampf(cam->free_yaw + dyaw_rad, -2.55f, 2.55f);
        cam->free_pitch = ds_clampf(cam->free_pitch + dpitch_rad, -0.65f, 0.75f);
    }
}

void ds_camera_set_shoulder(ds_camera_t *cam, int8_t dir) {
    if (cam == nullptr) return;
    if (dir < -1) dir = -1;
    if (dir > 1) dir = 1;
    cam->shoulder_dir = dir;
}

void ds_camera_set_photo_mode(ds_camera_t *cam, bool enabled, const ds_vehicle_state_t *veh) {
    if (cam == nullptr) return;
    cam->photo_mode = enabled;
    if (enabled) {
        ds_vec3_t dir = ds_vec3_norm(ds_vec3_sub(cam->target, cam->eye));
        cam->photo_pos = cam->eye;
        if (veh != nullptr && cam->photo_pos.y < veh->pos.y + 1.2f) {
            cam->photo_pos.y = veh->pos.y + 2.5f;
        }
        /* Match local forward (-sin(yaw), 0, -cos(yaw)). */
        cam->photo_yaw = atan2f(-dir.x, -dir.z);
        cam->photo_pitch = asinf(ds_clampf(dir.y, -0.95f, 0.95f));
    }
}

void ds_camera_step_photo(
    ds_camera_t *cam,
    float move_fwd,
    float move_right,
    float move_up,
    bool fast,
    float aspect,
    float dt
) {
    if (cam == nullptr) return;
    float spd = fast ? 65.0f : 22.0f;
    float cp = cosf(cam->photo_pitch);
    float sp = sinf(cam->photo_pitch);
    float sy = sinf(cam->photo_yaw);
    float cy = cosf(cam->photo_yaw);

    ds_vec3_t fwd = {-sy * cp, sp, -cy * cp};
    ds_vec3_t right = {cy, 0.0f, -sy};

    cam->photo_pos.x += (fwd.x * move_fwd + right.x * move_right) * spd * dt;
    cam->photo_pos.y += (fwd.y * move_fwd + move_up) * spd * dt;
    cam->photo_pos.z += (fwd.z * move_fwd + right.z * move_right) * spd * dt;
    if (cam->photo_pos.y < -40.0f) cam->photo_pos.y = -40.0f;
    if (cam->photo_pos.y > 420.0f) cam->photo_pos.y = 420.0f;

    cam->eye = cam->photo_pos;
    cam->target = ds_vec3_add(cam->photo_pos, ds_vec3_scale(fwd, 25.0f));
    finalize_matrices(cam, 58.0f, aspect, 0.2f, cam->far_plane > 200.0f ? cam->far_plane : 1050.0f);
}

void ds_camera_update_v2(
    ds_camera_t *cam,
    const ds_settings_t *settings,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *def,
    float aspect,
    float dt
) {
    if (cam == nullptr || veh == nullptr || def == nullptr) return;

    ds_camera_mode_t mode = settings ? settings->camera_mode : DS_CAM_CHASE;
    float far_p = 680.0f;
    if (settings != nullptr) {
        if (settings->gfx_quality == DS_GFX_LOW) far_p = 390.0f;
        else if (settings->gfx_quality == DS_GFX_HIGH) far_p = 1150.0f;
    }

    /* Smooth vertical & pitch suspension filtering for calm, bump-free horizon tracking */
    if (!cam->initialized || fabsf(veh->pos.y - cam->smooth_y) > 2.5f) {
        cam->smooth_y = veh->pos.y;
        cam->smooth_pitch = veh->pitch_rad;
    } else {
        float yt = 1.0f - expf(-dt * 11.0f);
        float pt = 1.0f - expf(-dt * 7.5f);
        cam->smooth_y = ds_lerpf(cam->smooth_y, veh->pos.y, yt);
        cam->smooth_y = ds_clampf(cam->smooth_y, veh->pos.y - 0.14f, veh->pos.y + 0.14f);
        cam->smooth_pitch = ds_lerpf(cam->smooth_pitch, veh->pitch_rad, pt);
    }
    ds_vec3_t cam_anchor = {veh->pos.x, cam->smooth_y, veh->pos.z};

    /* Smooth Schulterblick (+/-122 deg) and smart cockpit look into steering/blinker. */
    float target_shoulder = (cam->shoulder_dir < 0) ? 2.12f : ((cam->shoulder_dir > 0) ? -2.12f : 0.0f);
    cam->shoulder_yaw = ds_lerpf(cam->shoulder_yaw, target_shoulder, ds_clampf(dt * 11.0f, 0.0f, 1.0f));

    float target_smart = 0.0f;
    if (settings != nullptr && settings->smart_cockpit_look && mode == DS_CAM_COCKPIT && cam->shoulder_dir == 0) {
        target_smart += veh->steer_angle_rad * 0.62f;
        if (veh->lights.blinker == DS_BLINK_LEFT) target_smart += 0.24f;
        else if (veh->lights.blinker == DS_BLINK_RIGHT) target_smart -= 0.24f;
        target_smart = ds_clampf(target_smart, -0.52f, 0.52f);
    }
    cam->smart_yaw = ds_lerpf(cam->smart_yaw, target_smart, ds_clampf(dt * 5.5f, 0.0f, 1.0f));

    float fov_deg = 58.0f;
    float near_p = 0.14f;

    if (mode == DS_CAM_CHASE) {
        if (!cam->initialized) {
            cam->smooth_yaw = veh->yaw_rad;
            cam->initialized = true;
        } else {
            float dyaw = ds_wrap_angle(veh->yaw_rad - cam->smooth_yaw);
            cam->smooth_yaw = ds_wrap_angle(cam->smooth_yaw + dyaw * ds_clampf(dt * 6.5f, 0.0f, 1.0f));
        }
        float orbit_yaw = ds_wrap_angle(cam->smooth_yaw + cam->free_yaw + cam->shoulder_yaw * 0.6f);
        float pitch_off = cam->free_pitch;
        float dist = def->cam_chase_offset.z + 0.86f;
        float base_h = def->cam_chase_offset.y + 0.30f;
        ds_vec3_t offset = {
            def->cam_chase_offset.x,
            base_h + sinf(-pitch_off) * dist * 0.45f,
            dist * cosf(pitch_off * 0.5f),
        };
        ds_vec3_t look = {def->cam_chase_target.x, 0.25f, -2.4f};
        cam->eye = transform_local(cam_anchor, orbit_yaw, cam->smooth_pitch * 0.32f, offset);
        cam->target = transform_local(cam_anchor, orbit_yaw, cam->smooth_pitch * 0.32f, look);
        fov_deg = 56.0f;
    } else if (mode == DS_CAM_HOOD) {
        float look_yaw = ds_wrap_angle(veh->yaw_rad + cam->free_yaw + cam->shoulder_yaw);
        cam->eye = transform_local(cam_anchor, veh->yaw_rad, cam->smooth_pitch, def->cam_hood_pos);
        float look_pitch = cam->smooth_pitch + cam->free_pitch - 0.01f;
        ds_vec3_t dir = {
            -sinf(look_yaw) * cosf(look_pitch),
            sinf(look_pitch),
            -cosf(look_yaw) * cosf(look_pitch),
        };
        cam->target = ds_vec3_add(cam->eye, ds_vec3_scale(dir, 24.0f));
        cam->smooth_yaw = veh->yaw_rad;
        cam->initialized = true;
        fov_deg = 62.0f;
    } else {
        /* Cockpit view with ETS2-style seat X/Y/Z adjustment, FOV, smart look & Schulterblick. */
        ds_vec3_t seat_pos = def->cam_cockpit_pos;
        if (settings != nullptr) {
            seat_pos.x += settings->seat_x;
            seat_pos.y += settings->seat_y;
            seat_pos.z += settings->seat_z;
        }
        cam->eye = transform_local(cam_anchor, veh->yaw_rad, cam->smooth_pitch, seat_pos);
        float total_yaw = ds_wrap_angle(veh->yaw_rad + cam->smart_yaw + cam->free_yaw + cam->shoulder_yaw);
        float total_pitch = ds_clampf(cam->smooth_pitch + cam->free_pitch - 0.03f, -0.75f, 0.65f);
        ds_vec3_t dir = {
            -sinf(total_yaw) * cosf(total_pitch),
            sinf(total_pitch),
            -cosf(total_yaw) * cosf(total_pitch),
        };
        cam->target = ds_vec3_add(cam->eye, ds_vec3_scale(dir, 22.0f));
        cam->smooth_yaw = veh->yaw_rad;
        cam->initialized = true;
        fov_deg = (settings != nullptr && settings->cockpit_fov >= 45.0f)
            ? settings->cockpit_fov
            : (def->cam_cockpit_fov_deg > 40.0f ? def->cam_cockpit_fov_deg : 68.0f);
        near_p = 0.08f;
    }

    finalize_matrices(cam, fov_deg, aspect, near_p, far_p);
}

void ds_camera_update(
    ds_camera_t *cam,
    ds_camera_mode_t mode,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *def,
    float aspect,
    float dt
) {
    ds_settings_t tmp = {};
    ds_settings_init_defaults(&tmp);
    tmp.camera_mode = mode;
    ds_camera_update_v2(cam, &tmp, veh, def, aspect, dt);
}

void ds_camera_build_mirror(
    ds_camera_t *out,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *def,
    bool is_right_mirror,
    float aspect,
    float far_plane
) {
    if (out == nullptr || veh == nullptr || def == nullptr) return;
    *out = (ds_camera_t){};
    float hw = def->width_m * 0.5f;
    float side = is_right_mirror ? 1.0f : -1.0f;
    ds_vec3_t local_eye = {side * (hw + 0.14f), def->height_m * 0.66f, -0.55f};
    /* Look backward (+Z) and slightly outward along the flank of the vehicle. */
    ds_vec3_t local_tgt = {side * (hw + 2.6f), def->height_m * 0.58f, 24.0f};
    out->eye = transform_local(veh->pos, veh->yaw_rad, veh->pitch_rad, local_eye);
    out->target = transform_local(veh->pos, veh->yaw_rad, veh->pitch_rad, local_tgt);
    finalize_matrices(out, 46.0f, aspect, 0.25f, far_plane > 250.0f ? 280.0f : far_plane);
}

ds_vec3_t ds_camera_screen_ray(const ds_camera_t *cam, float ndc_x, float ndc_y) {
    if (cam == nullptr) return (ds_vec3_t){0.0f, -1.0f, 0.0f};
    /* inv_vp columns: col0 = rx, col1 = uy, col2 = f. */
    ds_vec3_t d = {
        cam->inv_vp.m[0] * ndc_x + cam->inv_vp.m[4] * ndc_y + cam->inv_vp.m[8],
        cam->inv_vp.m[1] * ndc_x + cam->inv_vp.m[5] * ndc_y + cam->inv_vp.m[9],
        cam->inv_vp.m[2] * ndc_x + cam->inv_vp.m[6] * ndc_y + cam->inv_vp.m[10],
    };
    return ds_vec3_norm(d);
}
