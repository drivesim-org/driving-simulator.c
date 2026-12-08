/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — GLSL ES 3.00 shader suite (PBR asphalt, shadows, instanced foliage, mirrors) */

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

    /* Lit 3D world, PBR asphalt, terrain/DOP20, German architecture, vehicles, signs */
    GLuint world_prog;
    GLint u_mvp;
    GLint u_model;
    GLint u_light_vp;
    GLint u_sun_dir;
    GLint u_sun_color;
    GLint u_ambient;
    GLint u_fog_color;
    GLint u_fog_density;
    GLint u_cam_pos;
    GLint u_use_tex;
    GLint u_alpha_cutout;
    GLint u_asphalt_mode; /* 0 = standard, 1 = PBR asphalt, 2 = terrain/grass, 3 = automotive PBR, 4 = contact shadow */
    GLint u_shadows_on;
    GLint u_emissive;
    GLint u_tint;
    GLint u_pbr_params; /* vec2(metallic, roughness) for automotive PBR mode */
    GLint u_sky_zenith; /* vec3 zenith color for procedural sky/Fresnel reflections */
    GLint u_headlight_pos;
    GLint u_headlight_dir;
    GLint u_headlight_strength;
    GLint u_weather_params; /* vec2(wetness, snow_cover) */
    GLint u_tex;
    GLint u_shadow_map;

    /* GPU-instanced vegetation shader (glDrawElementsInstanced) */
    GLuint inst_prog;
    GLint inst_u_vp;
    GLint inst_u_tile_off;
    GLint inst_u_light_vp;
    GLint inst_u_sun_dir;
    GLint inst_u_sun_color;
    GLint inst_u_ambient;
    GLint inst_u_fog_color;
    GLint inst_u_fog_density;
    GLint inst_u_cam_pos;
    GLint inst_u_shadows_on;
    GLint inst_u_weather_params; /* vec2(wetness, snow_cover) */
    GLint inst_u_shadow_map;

    /* Directional sun shadow depth pass */
    GLuint shadow_prog;
    GLint shadow_u_mvp;
    GLuint inst_shadow_prog;
    GLint inst_shadow_u_vp;
    GLint inst_shadow_u_tile_off;

    /* 2D orthographic HUD / live circular minimap */
    GLuint hud_prog;
    GLint hud_u_proj;
    GLint hud_u_clip_circle;

    /* 2D textured quad for Virtual Rear-View Mirrors (F2) */
    GLuint mirror_prog;
    GLint mirror_u_rect; /* vec4(x0_ndc, y0_ndc, w_ndc, h_ndc) */
    GLint mirror_u_tex;
} ds_shaders_t;

ds_result_t ds_shaders_init(ds_shaders_t *sh);
void ds_shaders_destroy(ds_shaders_t *sh);

#endif /* __EMSCRIPTEN__ */

#endif /* DRIVESIM_RENDER_SHADERS_H */
