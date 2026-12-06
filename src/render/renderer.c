/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Full 3D WebGL2 scene renderer */

#include "render/renderer.h"

#ifdef __EMSCRIPTEN__

#include "map/traffic_lights.h"
#include <math.h>
#include <stddef.h>

typedef struct {
    float px, py, pz;
    float nx, ny, nz;
    float u, v;
    float r, g, b, a;
} ds_rvtx_t;

static void init_ground_and_quad(ds_renderer_t *r) {
    /* Large summer green ground plane around player (1400m x 1400m). */
    const float s = 750.0f;
    const ds_rvtx_t gverts[6] = {
        {-s, 0.0f,  s, 0, 1, 0, 0, 0, 0.34f, 0.56f, 0.27f, 1.0f},
        { s, 0.0f,  s, 0, 1, 0, 1, 0, 0.34f, 0.56f, 0.27f, 1.0f},
        { s, 0.0f, -s, 0, 1, 0, 1, 1, 0.34f, 0.56f, 0.27f, 1.0f},
        {-s, 0.0f,  s, 0, 1, 0, 0, 0, 0.34f, 0.56f, 0.27f, 1.0f},
        { s, 0.0f, -s, 0, 1, 0, 1, 1, 0.34f, 0.56f, 0.27f, 1.0f},
        {-s, 0.0f, -s, 0, 1, 0, 0, 1, 0.34f, 0.56f, 0.27f, 1.0f},
    };
    glGenVertexArrays(1, &r->ground_vao);
    glGenBuffers(1, &r->ground_vbo);
    glBindVertexArray(r->ground_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->ground_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(gverts), gverts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, r));

    /* Unit quad in XY plane facing -Z (used for glowing traffic light lenses). */
    const ds_rvtx_t qverts[6] = {
        { 0.5f, -0.5f, 0.0f, 0, 0, -1, 0, 1, 1, 1, 1, 1},
        {-0.5f, -0.5f, 0.0f, 0, 0, -1, 1, 1, 1, 1, 1, 1},
        {-0.5f,  0.5f, 0.0f, 0, 0, -1, 1, 0, 1, 1, 1, 1},
        { 0.5f, -0.5f, 0.0f, 0, 0, -1, 0, 1, 1, 1, 1, 1},
        {-0.5f,  0.5f, 0.0f, 0, 0, -1, 1, 0, 1, 1, 1, 1},
        { 0.5f,  0.5f, 0.0f, 0, 0, -1, 0, 0, 1, 1, 1, 1},
    };
    glGenVertexArrays(1, &r->quad_vao);
    glGenBuffers(1, &r->quad_vbo);
    glBindVertexArray(r->quad_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->quad_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(qverts), qverts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_rvtx_t), (void *)offsetof(ds_rvtx_t, r));

    glBindVertexArray(0);
}

ds_result_t ds_renderer_init(ds_renderer_t *r) {
    if (r == nullptr) return DS_ERR_INVALID_ARG;
    *r = (ds_renderer_t){};
    ds_result_t res = ds_shaders_init(&r->shaders);
    if (res != DS_OK) return res;
    ds_hud_init(&r->hud);
    init_ground_and_quad(r);
    r->initialized = true;
    return DS_OK;
}

void ds_renderer_set_signs_atlas(ds_renderer_t *r, const uint8_t *png_bytes, size_t len) {
    if (r == nullptr || png_bytes == nullptr || len == 0) return;
    if (r->signs_atlas_tex != 0) glDeleteTextures(1, &r->signs_atlas_tex);
    r->signs_atlas_tex = ds_gl_texture_from_png(png_bytes, len, false);
}

ds_result_t ds_renderer_set_vehicle_glb(ds_renderer_t *r, const uint8_t *glb_bytes, size_t len) {
    if (r == nullptr || glb_bytes == nullptr || len == 0) return DS_ERR_INVALID_ARG;
    return ds_glb_load_memory(glb_bytes, len, &r->vehicle_model);
}

static void draw_vehicle(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_vehicle_state_t *veh,
    ds_camera_mode_t cam_mode
) {
    if (!r->vehicle_model.loaded) return;
    const ds_shaders_t *sh = &r->shaders;

    ds_mat4_t car_world = ds_mat4_mul(ds_mat4_translate(veh->pos), ds_mat4_rotate_y(veh->yaw_rad));
    bool left_blink = ds_vehicle_lights_left_lit(&veh->lights);
    bool right_blink = ds_vehicle_lights_right_lit(&veh->lights);

    glUniform1i(sh->u_asphalt_mode, 0);
    glUniform1i(sh->u_alpha_cutout, 0);

    for (size_t ni = 0; ni < r->vehicle_model.node_count; ++ni) {
        const ds_glb_node_t *node = &r->vehicle_model.nodes[ni];

        /* Hide outer chassis shell in cockpit view while keeping steering wheel visible. */
        if (cam_mode == DS_CAM_COCKPIT && node->role != DS_NODE_STEERING_WHEEL) {
            continue;
        }

        ds_mat4_t local = ds_mat4_translate(node->translation);
        if (node->role == DS_NODE_WHEEL_FL || node->role == DS_NODE_WHEEL_FR) {
            local = ds_mat4_mul(local, ds_mat4_rotate_y(veh->steer_angle_rad));
            local = ds_mat4_mul(local, ds_mat4_rotate_x(veh->wheel_roll_rad));
        } else if (node->role == DS_NODE_WHEEL_RL || node->role == DS_NODE_WHEEL_RR) {
            local = ds_mat4_mul(local, ds_mat4_rotate_x(veh->wheel_roll_rad));
        } else if (node->role == DS_NODE_STEERING_WHEEL) {
            local = ds_mat4_mul(local, ds_mat4_rotate_z(veh->steer_angle_rad * 2.8f));
        }

        ds_vec3_t emissive = {0.0f, 0.0f, 0.0f};
        if (node->role == DS_NODE_HEADLIGHT_L || node->role == DS_NODE_HEADLIGHT_R) {
            if (veh->lights.high_beam) emissive = (ds_vec3_t){1.4f, 1.38f, 1.25f};
            else if (veh->lights.low_beam) emissive = (ds_vec3_t){0.9f, 0.88f, 0.78f};
        } else if (node->role == DS_NODE_TAILLIGHT_L || node->role == DS_NODE_TAILLIGHT_R) {
            if (veh->lights.brake_lights) emissive = (ds_vec3_t){1.25f, 0.06f, 0.04f};
            else if (veh->lights.low_beam) emissive = (ds_vec3_t){0.45f, 0.03f, 0.02f};
        } else if (node->role == DS_NODE_BLINKER_FL || node->role == DS_NODE_BLINKER_RL) {
            if (left_blink) emissive = (ds_vec3_t){1.35f, 0.65f, 0.0f};
        } else if (node->role == DS_NODE_BLINKER_FR || node->role == DS_NODE_BLINKER_RR) {
            if (right_blink) emissive = (ds_vec3_t){1.35f, 0.65f, 0.0f};
        }

        ds_mat4_t model = ds_mat4_mul(car_world, local);
        ds_mat4_t mvp = ds_mat4_mul(cam->vp, model);
        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, model.m);
        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
        glUniform3f(sh->u_emissive, emissive.x, emissive.y, emissive.z);
        glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);

        for (size_t pi = 0; pi < node->prim_count; ++pi) {
            const ds_glb_prim_t *dp = &node->prims[pi];
            if (dp->has_texture && dp->texture != 0) {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, dp->texture);
                glUniform1i(sh->u_use_tex, 1);
                glUniform1i(sh->u_tex, 0);
            } else {
                glUniform1i(sh->u_use_tex, 0);
            }
            glBindVertexArray(dp->vao);
            glDrawElements(GL_TRIANGLES, dp->index_count, GL_UNSIGNED_INT, nullptr);
        }
    }
    glBindVertexArray(0);
    glUniform1i(sh->u_use_tex, 0);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
}

static void draw_traffic_light_lenses(
    const ds_renderer_t *r,
    const ds_camera_t *cam,
    const ds_tile_data_t *tile,
    ds_vec3_t tile_off,
    const ds_country_profile_t *country,
    double sim_time_s
) {
    if (tile->tlight_count == 0) return;
    const ds_shaders_t *sh = &r->shaders;

    glBindVertexArray(r->quad_vao);
    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 0);

    static const float LENS_Y[3] = {3.88f, 3.55f, 3.22f}; /* Top Red, Mid Yellow, Bottom Green */

    for (uint32_t i = 0; i < tile->tlight_count; ++i) {
        const ds_dsmt_tlight_t *t = &tile->tlights[i];
        float wx = t->x + tile_off.x;
        float wz = t->z + tile_off.z;
        /* Quick 240m culling for individual light lenses. */
        if (fabsf(wx - cam->eye.x) > 240.0f || fabsf(wz - cam->eye.z) > 240.0f) continue;

        ds_signal_aspect_t aspect = ds_traffic_light_aspect(country, t->intersection_id, t->phase_group, sim_time_s);
        bool red_on = (aspect == DS_SIGNAL_RED || aspect == DS_SIGNAL_RED_YELLOW);
        bool yel_on = (aspect == DS_SIGNAL_YELLOW || aspect == DS_SIGNAL_RED_YELLOW);
        bool grn_on = (aspect == DS_SIGNAL_GREEN);

        float nx = sinf(t->yaw_rad);
        float nz = -cosf(t->yaw_rad);
        float lens_yaw = -t->yaw_rad;

        const bool on[3] = {red_on, yel_on, grn_on};
        const ds_vec3_t on_col[3] = {
            {1.15f, 0.12f, 0.08f},
            {1.15f, 0.85f, 0.05f},
            {0.10f, 1.05f, 0.32f},
        };
        const ds_vec3_t off_col[3] = {
            {0.18f, 0.04f, 0.04f},
            {0.18f, 0.14f, 0.03f},
            {0.03f, 0.16f, 0.06f},
        };

        for (int li = 0; li < 3; ++li) {
            ds_vec3_t lpos = {wx + nx * 0.355f, LENS_Y[li], wz + nz * 0.355f};
            ds_mat4_t model = ds_mat4_mul(
                ds_mat4_translate(lpos),
                ds_mat4_mul(ds_mat4_rotate_y(lens_yaw), ds_mat4_scale((ds_vec3_t){0.24f, 0.24f, 1.0f}))
            );
            ds_mat4_t mvp = ds_mat4_mul(cam->vp, model);
            glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, model.m);
            glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
            if (on[li]) {
                glUniform4f(sh->u_tint, 0.1f, 0.1f, 0.1f, 1.0f);
                glUniform3f(sh->u_emissive, on_col[li].x, on_col[li].y, on_col[li].z);
            } else {
                glUniform4f(sh->u_tint, off_col[li].x, off_col[li].y, off_col[li].z, 1.0f);
                glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
            }
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    }
    glBindVertexArray(0);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
}

void ds_renderer_draw_frame(
    ds_renderer_t *r,
    const ds_gl_ctx_t *gl,
    const ds_camera_t *cam,
    const ds_sun_state_t *sun,
    const ds_tile_manager_t *tiles,
    const ds_country_profile_t *country,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *vdef,
    ds_camera_mode_t cam_mode,
    double sim_time_s,
    bool show_hud,
    bool minimap_expanded
) {
    if (r == nullptr || !r->initialized || gl == nullptr || cam == nullptr || sun == nullptr) return;
    (void)vdef;

    glClearColor(sun->sky_horizon_color.x, sun->sky_horizon_color.y, sun->sky_horizon_color.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    /* 1. Sky dome + astronomical sun disc. */
    const ds_shaders_t *sh = &r->shaders;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glUseProgram(sh->sky_prog);
    glUniformMatrix4fv(sh->sky_u_inv_vp, 1, GL_FALSE, cam->inv_vp.m);
    glUniform3f(sh->sky_u_zenith, sun->sky_zenith_color.x, sun->sky_zenith_color.y, sun->sky_zenith_color.z);
    glUniform3f(sh->sky_u_horizon, sun->sky_horizon_color.x, sun->sky_horizon_color.y, sun->sky_horizon_color.z);
    glUniform3f(sh->sky_u_sun_dir, sun->direction.x, sun->direction.y, sun->direction.z);
    glUniform3f(sh->sky_u_sun_color, sun->sun_color.x, sun->sun_color.y, sun->sun_color.z);
    glBindVertexArray(sh->sky_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    /* 2. Common world shader uniforms. */
    glUseProgram(sh->world_prog);
    glUniform3f(sh->u_sun_dir, sun->direction.x, sun->direction.y, sun->direction.z);
    glUniform3f(sh->u_sun_color, sun->sun_color.x, sun->sun_color.y, sun->sun_color.z);
    glUniform3f(sh->u_ambient, sun->ambient_color.x, sun->ambient_color.y, sun->ambient_color.z);
    glUniform3f(sh->u_fog_color, sun->sky_horizon_color.x, sun->sky_horizon_color.y, sun->sky_horizon_color.z);
    glUniform1f(sh->u_fog_density, 0.00145f);
    glUniform3f(sh->u_cam_pos, cam->eye.x, cam->eye.y, cam->eye.z);
    glUniform4f(sh->u_tint, 1.0f, 1.0f, 1.0f, 1.0f);
    glUniform3f(sh->u_emissive, 0.0f, 0.0f, 0.0f);
    glUniform1i(sh->u_use_tex, 0);
    glUniform1i(sh->u_alpha_cutout, 0);
    glUniform1i(sh->u_asphalt_mode, 0);

    float hl_strength = 0.0f;
    ds_vec3_t hl_pos = {0, 0, 0};
    ds_vec3_t hl_dir = {0, 0, -1};
    if (veh != nullptr) {
        float fx = -sinf(veh->yaw_rad);
        float fz = -cosf(veh->yaw_rad);
        hl_pos = (ds_vec3_t){veh->pos.x + fx * 1.8f, veh->pos.y + 0.72f, veh->pos.z + fz * 1.8f};
        hl_dir = ds_vec3_norm((ds_vec3_t){fx, veh->lights.high_beam ? -0.04f : -0.10f, fz});
        if (veh->lights.high_beam) hl_strength = 2.0f;
        else if (veh->lights.low_beam) hl_strength = 1.0f;
    }
    glUniform3f(sh->u_headlight_pos, hl_pos.x, hl_pos.y, hl_pos.z);
    glUniform3f(sh->u_headlight_dir, hl_dir.x, hl_dir.y, hl_dir.z);
    glUniform1f(sh->u_headlight_strength, hl_strength);

    /* 3. Summer grass ground plane tracking player XZ. */
    {
        ds_vec3_t gpos = veh ? (ds_vec3_t){veh->pos.x, -0.02f, veh->pos.z} : (ds_vec3_t){0, -0.02f, 0};
        ds_mat4_t model = ds_mat4_translate(gpos);
        ds_mat4_t mvp = ds_mat4_mul(cam->vp, model);
        glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, model.m);
        glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);
        glBindVertexArray(r->ground_vao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
    }

    /* 4. Streamed Baunatal .dsmt tiles. */
    if (tiles != nullptr) {
        for (int si = 0; si < DS_TILE_CACHE_SLOTS; ++si) {
            const ds_tile_slot_t *slot = &tiles->slots[si];
            if (slot->state != DS_TILE_READY) continue;

            ds_vec3_t off = ds_tile_mgr_slot_offset(tiles, slot);
            ds_mat4_t model = ds_mat4_translate(off);
            ds_mat4_t mvp = ds_mat4_mul(cam->vp, model);
            glUniformMatrix4fv(sh->u_model, 1, GL_FALSE, model.m);
            glUniformMatrix4fv(sh->u_mvp, 1, GL_FALSE, mvp.m);

            /* 4a. Procedural-grain asphalt roads */
            if (slot->gpu.asphalt.vert_count > 0) {
                glUniform1i(sh->u_asphalt_mode, 1);
                glUniform1i(sh->u_use_tex, 0);
                glUniform1i(sh->u_alpha_cutout, 0);
                glBindVertexArray(slot->gpu.asphalt.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.asphalt.vert_count);
            }

            /* 4b. Curbs, sidewalks, German StVO markings, buildings, posts & signal housings */
            if (slot->gpu.solid.vert_count > 0) {
                glUniform1i(sh->u_asphalt_mode, 0);
                glUniform1i(sh->u_use_tex, 0);
                glUniform1i(sh->u_alpha_cutout, 0);
                glBindVertexArray(slot->gpu.solid.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.solid.vert_count);
            }

            /* 4c. Textured German StVO traffic sign faces */
            if (slot->gpu.signs.vert_count > 0 && r->signs_atlas_tex != 0) {
                glUniform1i(sh->u_asphalt_mode, 0);
                glUniform1i(sh->u_use_tex, 1);
                glUniform1i(sh->u_alpha_cutout, 1);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, r->signs_atlas_tex);
                glUniform1i(sh->u_tex, 0);
                glBindVertexArray(slot->gpu.signs.vao);
                glDrawArrays(GL_TRIANGLES, 0, slot->gpu.signs.vert_count);
            }

            /* 4d. Synchronized live traffic light lenses */
            draw_traffic_light_lenses(r, cam, &slot->data, off, country, sim_time_s);
        }
        glBindVertexArray(0);
    }

    /* 5. Player 3D vehicle (.glb with spinning/steering wheels, lights & maureranton.com rear plate). */
    if (veh != nullptr) {
        draw_vehicle(r, cam, veh, cam_mode);
    }

    /* 6. Live WebGL2 road minimap HUD (corner or enlarged overview mode). */
    if (show_hud && tiles != nullptr && veh != nullptr) {
        ds_hud_draw_minimap(&r->hud, sh, tiles, veh, gl->width, gl->height, gl->dpr, minimap_expanded);
    }
}

void ds_renderer_destroy(ds_renderer_t *r) {
    if (r == nullptr) return;
    ds_glb_destroy(&r->vehicle_model);
    ds_hud_destroy(&r->hud);
    if (r->signs_atlas_tex) glDeleteTextures(1, &r->signs_atlas_tex);
    if (r->ground_vao) glDeleteVertexArrays(1, &r->ground_vao);
    if (r->ground_vbo) glDeleteBuffers(1, &r->ground_vbo);
    if (r->quad_vao) glDeleteVertexArrays(1, &r->quad_vao);
    if (r->quad_vbo) glDeleteBuffers(1, &r->quad_vbo);
    ds_shaders_destroy(&r->shaders);
    *r = (ds_renderer_t){};
}

#endif /* __EMSCRIPTEN__ */
