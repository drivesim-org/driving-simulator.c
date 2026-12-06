/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — GLSL ES 3.00 shader programs */

#include "render/shaders.h"
#include "render/gl_ctx.h"

#ifdef __EMSCRIPTEN__

static const char *const DS_SKY_VS =
    "#version 300 es\n"
    "out vec2 v_ndc;\n"
    "void main() {\n"
    "  vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);\n"
    "  v_ndc = p;\n"
    "  gl_Position = vec4(p, 0.9999, 1.0);\n"
    "}\n";

static const char *const DS_SKY_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 v_ndc;\n"
    "uniform mat4 u_inv_vp;\n"
    "uniform vec3 u_zenith;\n"
    "uniform vec3 u_horizon;\n"
    "uniform vec3 u_sun_dir;\n"
    "uniform vec3 u_sun_color;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "  vec4 far_pt = u_inv_vp * vec4(v_ndc, 1.0, 1.0);\n"
    "  vec3 dir = normalize(far_pt.xyz / max(far_pt.w, 1e-5));\n"
    "  float h = clamp(dir.y, 0.0, 1.0);\n"
    "  vec3 col = mix(u_horizon, u_zenith, pow(h, 0.58));\n"
    "  float sdot = max(dot(dir, normalize(u_sun_dir)), 0.0);\n"
    "  float sun_halo = pow(sdot, 18.0) * 0.25;\n"
    "  float sun_disc = smoothstep(0.9985, 0.9994, sdot) * 1.4;\n"
    "  float sun_vis = smoothstep(-0.04, 0.04, u_sun_dir.y);\n"
    "  col += u_sun_color * (sun_halo + sun_disc) * sun_vis;\n"
    "  frag_color = vec4(col, 1.0);\n"
    "}\n";

static const char *const DS_WORLD_VS =
    "#version 300 es\n"
    "layout(location = 0) in vec3 a_pos;\n"
    "layout(location = 1) in vec3 a_norm;\n"
    "layout(location = 2) in vec2 a_uv;\n"
    "layout(location = 3) in vec4 a_color;\n"
    "uniform mat4 u_mvp;\n"
    "uniform mat4 u_model;\n"
    "out vec3 v_world_pos;\n"
    "out vec3 v_world_norm;\n"
    "out vec2 v_uv;\n"
    "out vec4 v_color;\n"
    "void main() {\n"
    "  vec4 wp = u_model * vec4(a_pos, 1.0);\n"
    "  v_world_pos = wp.xyz;\n"
    "  v_world_norm = normalize(mat3(u_model) * a_norm);\n"
    "  v_uv = a_uv;\n"
    "  v_color = a_color;\n"
    "  gl_Position = u_mvp * vec4(a_pos, 1.0);\n"
    "}\n";

static const char *const DS_WORLD_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec3 v_world_pos;\n"
    "in vec3 v_world_norm;\n"
    "in vec2 v_uv;\n"
    "in vec4 v_color;\n"
    "uniform vec3 u_sun_dir;\n"
    "uniform vec3 u_sun_color;\n"
    "uniform vec3 u_ambient;\n"
    "uniform vec3 u_fog_color;\n"
    "uniform float u_fog_density;\n"
    "uniform vec3 u_cam_pos;\n"
    "uniform int u_use_tex;\n"
    "uniform int u_alpha_cutout;\n"
    "uniform int u_asphalt_mode;\n"
    "uniform vec3 u_emissive;\n"
    "uniform vec4 u_tint;\n"
    "uniform vec3 u_headlight_pos;\n"
    "uniform vec3 u_headlight_dir;\n"
    "uniform float u_headlight_strength;\n"
    "uniform sampler2D u_tex;\n"
    "out vec4 frag_color;\n"
    "\n"
    "float hash21(vec2 p) {\n"
    "  p = fract(p * vec2(123.34, 456.21));\n"
    "  p += dot(p, p + 45.32);\n"
    "  return fract(p.x * p.y);\n"
    "}\n"
    "\n"
    "void main() {\n"
    "  vec4 base = v_color * u_tint;\n"
    "  if (u_use_tex == 1) {\n"
    "    vec4 tc = texture(u_tex, v_uv);\n"
    "    if (u_alpha_cutout == 1 && tc.a < 0.35) discard;\n"
    "    base.rgb *= tc.rgb;\n"
    "    base.a *= tc.a;\n"
    "  }\n"
    "  if (u_asphalt_mode == 1) {\n"
    "    /* Multi-scale procedural asphalt aggregate grain + subtle tire-track wear */\n"
    "    float fine = hash21(floor(v_world_pos.xz * 22.0));\n"
    "    float med = hash21(floor(v_world_pos.xz * 4.5));\n"
    "    float grain = (fine - 0.5) * 0.085 + (med - 0.5) * 0.045;\n"
    "    float lane_u = abs(v_uv.x - 0.5) * 2.0;\n"
    "    float track_wear = -0.03 * exp(-pow((lane_u - 0.45) * 5.0, 2.0));\n"
    "    base.rgb += vec3(grain + track_wear);\n"
    "  }\n"
    "  vec3 N = normalize(v_world_norm);\n"
    "  vec3 L = normalize(u_sun_dir);\n"
    "  float ndl = max(dot(N, L), 0.0);\n"
    "  float back_fill = max(dot(N, -L), 0.0) * 0.14;\n"
    "  float sun_vis = smoothstep(-0.05, 0.12, L.y);\n"
    "  /* Hemisphere ambient: brighter sky above, warm bounce from street */\n"
    "  float hemi = N.y * 0.5 + 0.5;\n"
    "  vec3 amb = mix(u_ambient * 0.78, u_ambient * 1.12, hemi);\n"
    "  vec3 lit = base.rgb * (amb + u_sun_color * (ndl * 0.72 + back_fill) * sun_vis);\n"
    "  /* Headlight beam cone illumination at dusk & night */\n"
    "  if (u_headlight_strength > 0.01) {\n"
    "    vec3 to_frag = v_world_pos - u_headlight_pos;\n"
    "    float dist = length(to_frag);\n"
    "    float max_range = (u_headlight_strength > 1.5) ? 95.0 : 48.0;\n"
    "    if (dist > 0.5 && dist < max_range) {\n"
    "      vec3 dir_f = to_frag / dist;\n"
    "      float cone = dot(dir_f, normalize(u_headlight_dir));\n"
    "      float cone_edge = (u_headlight_strength > 1.5) ? 0.86 : 0.82;\n"
    "      float spot = smoothstep(cone_edge, 0.96, cone);\n"
    "      float atten = 1.0 - (dist / max_range);\n"
    "      atten = atten * atten;\n"
    "      float beam_ndl = max(dot(N, -dir_f), 0.25);\n"
    "      lit += base.rgb * vec3(1.0, 0.96, 0.86) * spot * atten * beam_ndl * u_headlight_strength * 1.35;\n"
    "    }\n"
    "  }\n"
    "  lit += u_emissive;\n"
    "  float cam_dist = length(v_world_pos - u_cam_pos);\n"
    "  float fog = 1.0 - exp(-pow(cam_dist * u_fog_density, 1.6));\n"
    "  fog = clamp(fog, 0.0, 0.92);\n"
    "  vec3 final_col = mix(lit, u_fog_color, fog);\n"
    "  frag_color = vec4(final_col, base.a);\n"
    "}\n";

static const char *const DS_HUD_VS =
    "#version 300 es\n"
    "layout(location = 0) in vec2 a_pos;\n"
    "layout(location = 1) in vec4 a_color;\n"
    "uniform mat4 u_proj;\n"
    "out vec4 v_color;\n"
    "void main() {\n"
    "  v_color = a_color;\n"
    "  gl_Position = u_proj * vec4(a_pos, 0.0, 1.0);\n"
    "}\n";

static const char *const DS_HUD_FS =
    "#version 300 es\n"
    "precision mediump float;\n"
    "in vec4 v_color;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "  frag_color = v_color;\n"
    "}\n";

ds_result_t ds_shaders_init(ds_shaders_t *sh) {
    if (sh == nullptr) return DS_ERR_INVALID_ARG;
    *sh = (ds_shaders_t){};

    sh->sky_prog = ds_gl_compile_program(DS_SKY_VS, DS_SKY_FS);
    sh->world_prog = ds_gl_compile_program(DS_WORLD_VS, DS_WORLD_FS);
    sh->hud_prog = ds_gl_compile_program(DS_HUD_VS, DS_HUD_FS);
    if (sh->sky_prog == 0 || sh->world_prog == 0 || sh->hud_prog == 0) {
        return DS_ERR_UNSUPPORTED;
    }

    glGenVertexArrays(1, &sh->sky_vao);
    sh->sky_u_inv_vp = glGetUniformLocation(sh->sky_prog, "u_inv_vp");
    sh->sky_u_zenith = glGetUniformLocation(sh->sky_prog, "u_zenith");
    sh->sky_u_horizon = glGetUniformLocation(sh->sky_prog, "u_horizon");
    sh->sky_u_sun_dir = glGetUniformLocation(sh->sky_prog, "u_sun_dir");
    sh->sky_u_sun_color = glGetUniformLocation(sh->sky_prog, "u_sun_color");

    sh->u_mvp = glGetUniformLocation(sh->world_prog, "u_mvp");
    sh->u_model = glGetUniformLocation(sh->world_prog, "u_model");
    sh->u_sun_dir = glGetUniformLocation(sh->world_prog, "u_sun_dir");
    sh->u_sun_color = glGetUniformLocation(sh->world_prog, "u_sun_color");
    sh->u_ambient = glGetUniformLocation(sh->world_prog, "u_ambient");
    sh->u_fog_color = glGetUniformLocation(sh->world_prog, "u_fog_color");
    sh->u_fog_density = glGetUniformLocation(sh->world_prog, "u_fog_density");
    sh->u_cam_pos = glGetUniformLocation(sh->world_prog, "u_cam_pos");
    sh->u_use_tex = glGetUniformLocation(sh->world_prog, "u_use_tex");
    sh->u_alpha_cutout = glGetUniformLocation(sh->world_prog, "u_alpha_cutout");
    sh->u_asphalt_mode = glGetUniformLocation(sh->world_prog, "u_asphalt_mode");
    sh->u_emissive = glGetUniformLocation(sh->world_prog, "u_emissive");
    sh->u_tint = glGetUniformLocation(sh->world_prog, "u_tint");
    sh->u_headlight_pos = glGetUniformLocation(sh->world_prog, "u_headlight_pos");
    sh->u_headlight_dir = glGetUniformLocation(sh->world_prog, "u_headlight_dir");
    sh->u_headlight_strength = glGetUniformLocation(sh->world_prog, "u_headlight_strength");
    sh->u_tex = glGetUniformLocation(sh->world_prog, "u_tex");

    sh->hud_u_proj = glGetUniformLocation(sh->hud_prog, "u_proj");
    return DS_OK;
}

void ds_shaders_destroy(ds_shaders_t *sh) {
    if (sh == nullptr) return;
    if (sh->sky_vao) glDeleteVertexArrays(1, &sh->sky_vao);
    if (sh->sky_prog) glDeleteProgram(sh->sky_prog);
    if (sh->world_prog) glDeleteProgram(sh->world_prog);
    if (sh->hud_prog) glDeleteProgram(sh->hud_prog);
    *sh = (ds_shaders_t){};
}

#endif /* __EMSCRIPTEN__ */
