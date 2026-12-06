/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — GLSL ES 3.00 shader suite */

#ifndef DRIVESIM_RENDER_SHADERS_H
#define DRIVESIM_RENDER_SHADERS_H

#include "core/types.h"

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>

typedef struct {
    /* Sky gradient + solar disc */
    GLuint sky_prog;
    GLuint sky_vao;
    GLint sky_u_inv_vp;
    GLint sky_u_zenith;
    GLint sky_u_horizon;
    GLint sky_u_sun_dir;
    GLint sky_u_sun_color;

    /* Lit 3D world, asphalt, vehicles, signs, traffic lights */
    GLuint world_prog;
    GLint u_mvp;
    GLint u_model;
    GLint u_sun_dir;
    GLint u_sun_color;
    GLint u_ambient;
    GLint u_fog_color;
    GLint u_fog_density;
    GLint u_cam_pos;
    GLint u_use_tex;
    GLint u_alpha_cutout;
    GLint u_asphalt_mode;
    GLint u_emissive;
    GLint u_tint;
    GLint u_headlight_pos;
    GLint u_headlight_dir;
    GLint u_headlight_strength;
    GLint u_tex;

    /* 2D orthographic HUD / live minimap */
    GLuint hud_prog;
    GLint hud_u_proj;
} ds_shaders_t;

ds_result_t ds_shaders_init(ds_shaders_t *sh);
void ds_shaders_destroy(ds_shaders_t *sh);

#endif /* __EMSCRIPTEN__ */

#endif /* DRIVESIM_RENDER_SHADERS_H */
