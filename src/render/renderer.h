/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Full 3D WebGL2 scene renderer */

#ifndef DRIVESIM_RENDER_RENDERER_H
#define DRIVESIM_RENDER_RENDERER_H

#include "core/sun.h"
#include "core/types.h"
#include "map/tile_loader.h"
#include "render/camera.h"
#include "render/glb_loader.h"
#include "render/gl_ctx.h"
#include "render/hud_render.h"
#include "render/shaders.h"
#include "rules/country_profile.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_physics.h"

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>

typedef struct {
    ds_shaders_t shaders;
    ds_hud_renderer_t hud;

    /* Shared unit primitives */
    GLuint ground_vao;
    GLuint ground_vbo;
    GLuint quad_vao;
    GLuint quad_vbo;

    /* Loaded textures and models */
    GLuint signs_atlas_tex;
    ds_glb_model_t vehicle_model;
    bool initialized;
} ds_renderer_t;

ds_result_t ds_renderer_init(ds_renderer_t *r);
void ds_renderer_set_signs_atlas(ds_renderer_t *r, const uint8_t *png_bytes, size_t len);
ds_result_t ds_renderer_set_vehicle_glb(ds_renderer_t *r, const uint8_t *glb_bytes, size_t len);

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
);

void ds_renderer_destroy(ds_renderer_t *r);

#endif /* __EMSCRIPTEN__ */

#endif /* DRIVESIM_RENDER_RENDERER_H */
