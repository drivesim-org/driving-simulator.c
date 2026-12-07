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
    "  vec3 col = mix(u_horizon, u_zenith, pow(h, 0.56));\n"
    "  float sdot = max(dot(dir, normalize(u_sun_dir)), 0.0);\n"
    "  float sun_halo = pow(sdot, 18.0) * 0.26;\n"
    "  float sun_disc = smoothstep(0.9985, 0.9994, sdot) * 1.45;\n"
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
    "uniform mat4 u_light_vp;\n"
    "out vec3 v_world_pos;\n"
    "out vec3 v_world_norm;\n"
    "out vec2 v_uv;\n"
    "out vec4 v_color;\n"
    "out vec4 v_shadow_coord;\n"
    "void main() {\n"
    "  vec4 wp = u_model * vec4(a_pos, 1.0);\n"
    "  v_world_pos = wp.xyz;\n"
    "  v_world_norm = normalize(mat3(u_model) * a_norm);\n"
    "  v_uv = a_uv;\n"
    "  v_color = a_color;\n"
    "  v_shadow_coord = u_light_vp * wp;\n"
    "  gl_Position = u_mvp * vec4(a_pos, 1.0);\n"
    "}\n";

static const char *const DS_WORLD_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec3 v_world_pos;\n"
    "in vec3 v_world_norm;\n"
    "in vec2 v_uv;\n"
    "in vec4 v_color;\n"
    "in vec4 v_shadow_coord;\n"
    "uniform vec3 u_sun_dir;\n"
    "uniform vec3 u_sun_color;\n"
    "uniform vec3 u_ambient;\n"
    "uniform vec3 u_fog_color;\n"
    "uniform float u_fog_density;\n"
    "uniform vec3 u_cam_pos;\n"
    "uniform int u_use_tex;\n"
    "uniform int u_alpha_cutout;\n"
    "uniform int u_asphalt_mode;\n"
    "uniform int u_shadows_on;\n"
    "uniform vec3 u_emissive;\n"
    "uniform vec4 u_tint;\n"
    "uniform vec2 u_pbr_params;\n"
    "uniform vec3 u_sky_zenith;\n"
    "uniform vec3 u_headlight_pos;\n"
    "uniform vec3 u_headlight_dir;\n"
    "uniform float u_headlight_strength;\n"
    "uniform vec2 u_weather_params;\n"
    "uniform sampler2D u_tex;\n"
    "uniform sampler2D u_shadow_map;\n"
    "out vec4 frag_color;\n"
    "\n"
    "float hash21(vec2 p) {\n"
    "  p = fract(p * vec2(123.34, 456.21));\n"
    "  p += dot(p, p + 45.32);\n"
    "  return fract(p.x * p.y);\n"
    "}\n"
    "\n"
    "float sample_shadow(vec4 sc, float ndl) {\n"
    "  if (u_shadows_on == 0) return 1.0;\n"
    "  vec3 proj = sc.xyz / max(sc.w, 1e-5) * 0.5 + 0.5;\n"
    "  if (proj.x < 0.01 || proj.x > 0.99 || proj.y < 0.01 || proj.y > 0.99 || proj.z > 0.995) return 1.0;\n"
    "  float bias = max(0.0018 * (1.0 - ndl), 0.00055);\n"
    "  vec2 texel = 1.0 / vec2(textureSize(u_shadow_map, 0));\n"
    "  float vis = 0.0;\n"
    "  for (int x = -1; x <= 1; ++x) {\n"
    "    for (int y = -1; y <= 1; ++y) {\n"
    "      float d = texture(u_shadow_map, proj.xy + vec2(float(x), float(y)) * texel).r;\n"
    "      vis += (proj.z - bias <= d) ? 1.0 : 0.0;\n"
    "    }\n"
    "  }\n"
    "  vis /= 9.0;\n"
    "  /* Smoothly fade shadow edges near frustum boundary */\n"
    "  float edge = max(abs(proj.x - 0.5), abs(proj.y - 0.5));\n"
    "  float fade = smoothstep(0.49, 0.40, edge);\n"
    "  return mix(1.0, vis, fade);\n"
    "}\n"
    "\n"
    "void main() {\n"
    "  if (u_asphalt_mode == 4) {\n"
    "    /* Soft ambient-occlusion ground contact shadow + 4 tire contact patches under the vehicle */\n"
    "    vec2 p = v_uv * 2.0 - 1.0;\n"
    "    vec2 q = abs(p) - vec2(0.54, 0.68);\n"
    "    float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.14;\n"
    "    float body_ao = 1.0 - smoothstep(-0.08, 0.34, d);\n"
    "    vec2 wp = abs(p) - vec2(0.58, 0.48);\n"
    "    float wheel_ao = exp(-dot(wp * vec2(5.2, 4.4), wp * vec2(5.2, 4.4))) * 0.48;\n"
    "    float ao = clamp(body_ao * 0.60 + wheel_ao, 0.0, 0.80);\n"
    "    float cam_dist = length(v_world_pos - u_cam_pos);\n"
    "    float fog = clamp(1.0 - exp(-pow(cam_dist * u_fog_density, 1.65)), 0.0, 0.92);\n"
    "    frag_color = vec4(mix(vec3(0.03, 0.04, 0.06), u_fog_color, fog), ao * (1.0 - fog * 0.85));\n"
    "    return;\n"
    "  }\n"
    "  if (u_asphalt_mode == 5) {\n"
    "    /* Self-illuminating HDR emissive LED transit destination matrix (crisp day & night) */\n"
    "    vec4 tc = texture(u_tex, v_uv);\n"
    "    float glow = smoothstep(0.18, 0.85, max(tc.r, tc.g));\n"
    "    vec3 col = tc.rgb * mix(u_ambient * 0.38 + vec3(0.05), vec3(1.62), glow);\n"
    "    float cam_dist = length(v_world_pos - u_cam_pos);\n"
    "    float fog = clamp(1.0 - exp(-pow(cam_dist * u_fog_density, 1.65)), 0.0, 0.86);\n"
    "    frag_color = vec4(mix(col, u_fog_color, fog), 1.0);\n"
    "    return;\n"
    "  }\n"
    "\n"
    "  vec4 base = v_color * u_tint;\n"
    "  if (u_use_tex == 1) {\n"
    "    vec4 tc = texture(u_tex, v_uv);\n"
    "    if (u_alpha_cutout == 1 && tc.a < 0.35) discard;\n"
    "    base.rgb *= tc.rgb;\n"
    "    base.a *= tc.a;\n"
    "  }\n"
    "  vec3 N = normalize(v_world_norm);\n"
    "  vec3 L = normalize(u_sun_dir);\n"
    "  vec3 V = normalize(u_cam_pos - v_world_pos);\n"
    "\n"
    "  if (u_asphalt_mode == 3) {\n"
    "    /* Automotive metallic clearcoat PBR + Fresnel sky/horizon reflection + semi-transparent tinted glass */\n"
    "    float met = clamp(u_pbr_params.x, 0.0, 1.0);\n"
    "    float rgh = clamp(u_pbr_params.y, 0.04, 1.0);\n"
    "    float ndv = max(dot(N, V), 0.001);\n"
    "    vec3 H = normalize(L + V);\n"
    "    float ndh = max(dot(N, H), 0.0);\n"
    "    vec3 R = reflect(-V, N);\n"
    "    float fresnel_pow = pow(1.0 - ndv, 4.5);\n"
    "    float sun_vis = smoothstep(-0.05, 0.12, L.y);\n"
    "\n"
    "    /* Procedural sky dome + sunlit horizon band + dark road reflection along R */\n"
    "    float ry = R.y;\n"
    "    vec3 sky_env = mix(u_fog_color * 1.08, u_sky_zenith * 1.15, pow(clamp(ry, 0.0, 1.0), 0.55));\n"
    "    vec3 gnd_env = mix(u_fog_color * 0.52, vec3(0.10, 0.11, 0.14), clamp(-ry * 2.5, 0.0, 1.0));\n"
    "    vec3 env_col = mix(gnd_env, sky_env, smoothstep(-0.08, 0.10, ry));\n"
    "    float sun_refl = pow(max(dot(R, L), 0.0), mix(140.0, 14.0, rgh)) * sun_vis;\n"
    "    env_col += u_sun_color * sun_refl * (1.08 - rgh * 0.65);\n"
    "\n"
    "    float gloss = 1.0 - rgh;\n"
    "    float spec_base = pow(ndh, mix(10.0, 110.0, gloss)) * mix(0.08, 0.85, gloss);\n"
    "    float clearcoat = smoothstep(0.55, 0.94, gloss);\n"
    "    float spec_coat = pow(ndh, 160.0) * 0.72 * clearcoat;\n"
    "\n"
    "    vec3 f0 = mix(vec3(0.04), base.rgb, met);\n"
    "    vec3 fres = f0 + (vec3(1.0) - f0) * fresnel_pow;\n"
    "    float env_w = mix(0.08, 0.76, gloss * gloss) * (0.32 + 0.68 * met + 0.46 * clearcoat * fresnel_pow);\n"
    "\n"
    "    float ndl = max(dot(N, L), 0.0);\n"
    "    float back_fill = max(dot(N, -L), 0.0) * 0.16;\n"
    "    float shadow = (sun_vis > 0.05) ? sample_shadow(v_shadow_coord, ndl) : 1.0;\n"
    "    float hemi = N.y * 0.5 + 0.5;\n"
    "    vec3 amb = mix(u_ambient * 0.72, u_ambient * 1.18, hemi);\n"
    "    vec3 diff_albedo = base.rgb * (1.0 - met * 0.42);\n"
    "    vec3 direct = u_sun_color * ((ndl * 0.78 * shadow) + back_fill) * sun_vis;\n"
    "    vec3 spec_col = mix(vec3(1.0), base.rgb, met * 0.55) * spec_base + vec3(spec_coat);\n"
    "    vec3 lit = diff_albedo * (amb + direct)\n"
    "             + env_col * mix(fres, vec3(0.92), clearcoat * 0.32) * env_w\n"
    "             + u_sun_color * spec_col * (0.35 + 0.65 * shadow) * sun_vis\n"
    "             + u_emissive;\n"
    "\n"
    "    float out_a = base.a;\n"
    "    if (out_a < 0.98) {\n"
    "      /* Semi-transparent tinted glass: crisp Fresnel sky sheen & oblique opacity boost */\n"
    "      lit = mix(lit, env_col * 1.12 + u_sun_color * spec_coat * sun_vis, clamp(0.26 + fresnel_pow * 0.62, 0.0, 0.88));\n"
    "      out_a = clamp(out_a + (1.0 - out_a) * fresnel_pow * 0.68, 0.0, 0.94);\n"
    "    }\n"
    "    float cam_dist = length(v_world_pos - u_cam_pos);\n"
    "    float fog = clamp(1.0 - exp(-pow(cam_dist * u_fog_density, 1.65)), 0.0, 0.92);\n"
    "    frag_color = vec4(mix(lit, u_fog_color, fog), out_a);\n"
    "    return;\n"
    "  }\n"
    "\n"
    "  float wet = clamp(u_weather_params.x, 0.0, 1.0);\n"
    "  float snow = clamp(u_weather_params.y, 0.0, 1.0);\n"
    "  float spec_term = 0.0;\n"
    "  vec3 wet_sky_refl = vec3(0.0);\n"
    "  if (u_asphalt_mode == 1) {\n"
    "    /* PBR-style asphalt: micro-aggregate, worn tire tracks, glossy rain puddles & winter slush */\n"
    "    float fine = hash21(floor(v_world_pos.xz * 26.0));\n"
    "    float med = hash21(floor(v_world_pos.xz * 5.0));\n"
    "    float macro = hash21(floor(v_world_pos.xz * 0.65));\n"
    "    float grain = (fine - 0.5) * 0.075 + (med - 0.5) * 0.045 + (macro - 0.5) * 0.025;\n"
    "    float lane_u = abs(v_uv.x - 0.5) * 2.0;\n"
    "    float track = exp(-pow((lane_u - 0.45) * 5.2, 2.0));\n"
    "    base.rgb += vec3(grain - 0.035 * track);\n"
    "    /* Darken wet asphalt & create glossy sky reflection in shallow rain puddles */\n"
    "    float puddle = smoothstep(0.32, 0.78, 0.5 + 0.5 * sin(v_world_pos.x * 0.17) * cos(v_world_pos.z * 0.15));\n"
    "    base.rgb *= (1.0 - wet * (0.28 + 0.14 * puddle));\n"
    "    /* Snow slush accumulates toward road edges while tire tracks remain darker */\n"
    "    float road_snow = snow * clamp((1.0 - track * 0.72) * (0.35 + 0.55 * lane_u), 0.0, 0.78);\n"
    "    base.rgb = mix(base.rgb, vec3(0.84, 0.88, 0.94), road_snow);\n"
    "    float nx = (hash21(floor(v_world_pos.xz * 18.0 + vec2(17.3, 4.1))) - 0.5) * 0.14 * (1.0 - wet * 0.65);\n"
    "    float nz = (hash21(floor(v_world_pos.xz * 18.0 + vec2(3.7, 29.5))) - 0.5) * 0.14 * (1.0 - wet * 0.65);\n"
    "    N = normalize(N + vec3(nx, 0.0, nz));\n"
    "    vec3 H = normalize(L + V);\n"
    "    float roughness = mix(mix(0.76, 0.44, track), 0.10, wet * (0.45 + 0.55 * puddle));\n"
    "    float shininess = mix(10.0, 96.0, 1.0 - roughness);\n"
    "    spec_term = pow(max(dot(N, H), 0.0), shininess) * mix(0.06, 0.55, wet * 0.7 + track * 0.3);\n"
    "    float fres = pow(1.0 - max(dot(N, V), 0.05), 3.2);\n"
    "    wet_sky_refl = mix(u_fog_color, u_sky_zenith, 0.4) * fres * wet * (0.28 + 0.42 * puddle);\n"
    "  } else if (u_asphalt_mode == 2) {\n"
    "    if (u_use_tex == 0) {\n"
    "      /* Procedural Hessian meadow/grass fallback when DOP20 aerial texture is unavailable */\n"
    "      float p1 = sin(v_world_pos.x * 0.045) * cos(v_world_pos.z * 0.042);\n"
    "      float p2 = hash21(floor(v_world_pos.xz * 1.4));\n"
    "      float slope = 1.0 - clamp(N.y, 0.0, 1.0);\n"
    "      vec3 meadow = mix(vec3(0.32, 0.54, 0.24), vec3(0.41, 0.60, 0.29), 0.5 + 0.5 * p1);\n"
    "      meadow += vec3((p2 - 0.5) * 0.035);\n"
    "      base.rgb = mix(meadow, vec3(0.46, 0.44, 0.36), clamp(slope * 3.5, 0.0, 0.55));\n"
    "    } else {\n"
    "      /* Official HVBG DOP20 aerial orthophoto ground texture: subtle micro-grain & sunlight warmth */\n"
    "      float g = (hash21(floor(v_world_pos.xz * 6.0)) - 0.5) * 0.025;\n"
    "      base.rgb = clamp(base.rgb * 1.04 + vec3(g), 0.0, 1.0);\n"
    "    }\n"
    "    base.rgb *= (1.0 - wet * 0.14);\n"
    "    base.rgb = mix(base.rgb, vec3(0.88, 0.92, 0.96), snow * clamp(N.y * 1.15 - 0.15, 0.0, 0.88));\n"
    "  } else if (u_asphalt_mode == 6) {\n"
    "    /* German architectural facades: crisp procedural windows, sills, plaster grain & warm dusk glow */\n"
    "    vec2 cell = fract(v_uv);\n"
    "    vec2 cid = floor(v_uv);\n"
    "    float plaster = (hash21(floor(v_world_pos.xz * 7.0 + vec2(v_world_pos.y * 7.0))) - 0.5) * 0.045;\n"
    "    vec3 wall_rgb = base.rgb + vec3(plaster);\n"
    "    /* Subtle darker stone plinth on bottom course */\n"
    "    if (v_uv.y > 0.0) {\n"
    "      float win_x = step(0.20, cell.x) * step(cell.x, 0.80);\n"
    "      float win_y = step(0.22, cell.y) * step(cell.y, 0.74);\n"
    "      float frame_x = step(0.15, cell.x) * step(cell.x, 0.85);\n"
    "      float frame_y = step(0.17, cell.y) * step(cell.y, 0.79);\n"
    "      float in_win = win_x * win_y;\n"
    "      float in_frame = clamp(frame_x * frame_y - in_win, 0.0, 1.0);\n"
    "      float sill = step(0.13, cell.x) * step(cell.x, 0.87) * step(0.74, cell.y) * step(cell.y, 0.82);\n"
    "      float mullion = in_win * (step(0.47, cell.x) * step(cell.x, 0.53) + step(0.46, cell.y) * step(cell.y, 0.51));\n"
    "      mullion = clamp(mullion, 0.0, 1.0);\n"
    "      float room_seed = hash21(cid + floor(v_world_pos.xz * 0.12));\n"
    "      float night_w = clamp((0.18 - L.y) * 5.0, 0.0, 1.0);\n"
    "      float lit_room = step(0.42, room_seed) * night_w;\n"
    "      vec3 glass_day = mix(vec3(0.16, 0.22, 0.30), u_sky_zenith * 0.55 + vec3(0.14), 0.38);\n"
    "      vec3 glass_col = mix(glass_day, vec3(0.95, 0.78, 0.45), lit_room);\n"
    "      vec3 frame_col = vec3(0.86, 0.87, 0.88);\n"
    "      vec3 sill_col = vec3(0.62, 0.63, 0.65);\n"
    "      wall_rgb = mix(wall_rgb, frame_col, in_frame * 0.75);\n"
    "      wall_rgb = mix(wall_rgb, sill_col, sill * 0.80);\n"
    "      wall_rgb = mix(wall_rgb, glass_col, in_win * (1.0 - mullion * 0.82));\n"
    "      wall_rgb = mix(wall_rgb, frame_col, mullion * 0.75);\n"
    "      if (in_win > 0.5 && mullion < 0.5) {\n"
    "        vec3 Hw = normalize(L + V);\n"
    "        spec_term = pow(max(dot(N, Hw), 0.0), 64.0) * 0.48;\n"
    "      }\n"
    "    }\n"
    "    base.rgb = wall_rgb;\n"
    "  } else if (u_asphalt_mode == 7) {\n"
    "    /* Procedural German roof tiles (Ziegel courses & interlock grooves) + winter snow dusting */\n"
    "    float row_f = fract(v_uv.y * 5.5);\n"
    "    float col_f = fract(v_uv.x * 4.5 + 0.5 * floor(v_uv.y * 5.5));\n"
    "    float tile_id = hash21(vec2(floor(v_uv.x * 4.5), floor(v_uv.y * 5.5)));\n"
    "    float course_lip = smoothstep(0.0, 0.16, row_f) * (1.0 - 0.18 * smoothstep(0.82, 1.0, row_f));\n"
    "    float flute = 0.92 + 0.12 * sin(col_f * 6.28318);\n"
    "    float flat_mask = smoothstep(0.94, 0.995, N.y);\n"
    "    vec3 pitched_col = base.rgb * mix(0.82, 1.10, course_lip) * flute * (0.94 + 0.12 * tile_id);\n"
    "    vec3 flat_col = base.rgb * (0.94 + 0.10 * hash21(floor(v_world_pos.xz * 2.2)));\n"
    "    base.rgb = mix(pitched_col, flat_col, flat_mask);\n"
    "    if (snow > 0.02 && N.y > 0.35) {\n"
    "      base.rgb = mix(base.rgb, vec3(0.90, 0.94, 0.98), snow * smoothstep(0.35, 0.80, N.y) * 0.80);\n"
    "    }\n"
    "    vec3 Hr = normalize(L + V);\n"
    "    spec_term = pow(max(dot(N, Hr), 0.0), 22.0) * (0.06 + wet * 0.18);\n"
    "  } else {\n"
    "    /* Sidewalks, bridges & props: subtle snow dusting on upward-facing surfaces */\n"
    "    if (snow > 0.02 && N.y > 0.45) {\n"
    "      base.rgb = mix(base.rgb, vec3(0.89, 0.93, 0.97), snow * smoothstep(0.45, 0.85, N.y) * 0.72);\n"
    "    }\n"
    "    vec3 H = normalize(L + V);\n"
    "    spec_term = pow(max(dot(N, H), 0.0), 28.0) * (0.07 + wet * 0.12);\n"
    "  }\n"
    "\n"
    "  float ndl = max(dot(N, L), 0.0);\n"
    "  float back_fill = max(dot(N, -L), 0.0) * 0.14;\n"
    "  float sun_vis = smoothstep(-0.05, 0.12, L.y);\n"
    "  float shadow = (sun_vis > 0.05) ? sample_shadow(v_shadow_coord, ndl) : 1.0;\n"
    "  float hemi = N.y * 0.5 + 0.5;\n"
    "  vec3 amb = mix(u_ambient * 0.78, u_ambient * 1.14, hemi);\n"
    "  vec3 direct = u_sun_color * ((ndl * 0.74 * shadow) + back_fill) * sun_vis;\n"
    "  vec3 lit = base.rgb * (amb + direct) + u_sun_color * spec_term * shadow * sun_vis + wet_sky_refl;\n"
    "\n"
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
    "  float fog = 1.0 - exp(-pow(cam_dist * u_fog_density, 1.65));\n"
    "  fog = clamp(fog, 0.0, 0.92);\n"
    "  vec3 final_col = mix(lit, u_fog_color, fog);\n"
    "  frag_color = vec4(final_col, base.a);\n"
    "}\n";

static const char *const DS_INST_VS =
    "#version 300 es\n"
    "layout(location = 0) in vec3 a_pos;\n"
    "layout(location = 1) in vec3 a_norm;\n"
    "layout(location = 2) in vec4 a_color;\n"
    "layout(location = 4) in vec4 a_inst_pos_scale;\n"
    "layout(location = 5) in float a_inst_yaw;\n"
    "uniform mat4 u_vp;\n"
    "uniform vec3 u_tile_off;\n"
    "uniform mat4 u_light_vp;\n"
    "out vec3 v_world_pos;\n"
    "out vec3 v_world_norm;\n"
    "out vec4 v_color;\n"
    "out vec4 v_shadow_coord;\n"
    "void main() {\n"
    "  float c = cos(a_inst_yaw);\n"
    "  float s = sin(a_inst_yaw);\n"
    "  vec3 lp = a_pos * a_inst_pos_scale.w;\n"
    "  vec3 rp = vec3(c * lp.x + s * lp.z, lp.y, -s * lp.x + c * lp.z);\n"
    "  vec3 rn = vec3(c * a_norm.x + s * a_norm.z, a_norm.y, -s * a_norm.x + c * a_norm.z);\n"
    "  vec3 wp = u_tile_off + a_inst_pos_scale.xyz + rp;\n"
    "  v_world_pos = wp;\n"
    "  v_world_norm = normalize(rn);\n"
    "  /* Subtle per-tree organic color tint from instance yaw */\n"
    "  float tint = 0.90 + 0.20 * fract(sin(a_inst_yaw * 17.3) * 43758.5);\n"
    "  v_color = vec4(a_color.rgb * tint, a_color.a);\n"
    "  v_shadow_coord = u_light_vp * vec4(wp, 1.0);\n"
    "  gl_Position = u_vp * vec4(wp, 1.0);\n"
    "}\n";

static const char *const DS_INST_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec3 v_world_pos;\n"
    "in vec3 v_world_norm;\n"
    "in vec4 v_color;\n"
    "in vec4 v_shadow_coord;\n"
    "uniform vec3 u_sun_dir;\n"
    "uniform vec3 u_sun_color;\n"
    "uniform vec3 u_ambient;\n"
    "uniform vec3 u_fog_color;\n"
    "uniform float u_fog_density;\n"
    "uniform vec3 u_cam_pos;\n"
    "uniform int u_shadows_on;\n"
    "uniform vec2 u_weather_params;\n"
    "uniform sampler2D u_shadow_map;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "  vec3 N = normalize(v_world_norm);\n"
    "  vec3 L = normalize(u_sun_dir);\n"
    "  float ndl = max(dot(N, L), 0.0);\n"
    "  float wrap = max(dot(N, L) * 0.5 + 0.5, 0.0);\n"
    "  float sun_vis = smoothstep(-0.05, 0.12, L.y);\n"
    "  float sh = 1.0;\n"
    "  if (u_shadows_on == 1 && sun_vis > 0.05) {\n"
    "    vec3 proj = v_shadow_coord.xyz / max(v_shadow_coord.w, 1e-5) * 0.5 + 0.5;\n"
    "    if (proj.x > 0.01 && proj.x < 0.99 && proj.y > 0.01 && proj.y < 0.99 && proj.z < 0.995) {\n"
    "      float d = texture(u_shadow_map, proj.xy).r;\n"
    "      sh = (proj.z - 0.002 <= d) ? 1.0 : 0.52;\n"
    "    }\n"
    "  }\n"
    "  float snow = clamp(u_weather_params.y, 0.0, 1.0);\n"
    "  vec3 col = mix(v_color.rgb, vec3(0.90, 0.94, 0.98), snow * smoothstep(0.25, 0.78, N.y) * 0.80);\n"
    "  float hemi = N.y * 0.5 + 0.5;\n"
    "  vec3 amb = mix(u_ambient * 0.72, u_ambient * 1.15, hemi);\n"
    "  vec3 lit = col * (amb + u_sun_color * (ndl * 0.55 + wrap * 0.25) * sh * sun_vis);\n"
    "  float cam_dist = length(v_world_pos - u_cam_pos);\n"
    "  float fog = clamp(1.0 - exp(-pow(cam_dist * u_fog_density, 1.65)), 0.0, 0.92);\n"
    "  frag_color = vec4(mix(lit, u_fog_color, fog), 1.0);\n"
    "}\n";

static const char *const DS_SHADOW_VS =
    "#version 300 es\n"
    "layout(location = 0) in vec3 a_pos;\n"
    "uniform mat4 u_mvp;\n"
    "void main() {\n"
    "  gl_Position = u_mvp * vec4(a_pos, 1.0);\n"
    "}\n";

static const char *const DS_INST_SHADOW_VS =
    "#version 300 es\n"
    "layout(location = 0) in vec3 a_pos;\n"
    "layout(location = 4) in vec4 a_inst_pos_scale;\n"
    "layout(location = 5) in float a_inst_yaw;\n"
    "uniform mat4 u_vp;\n"
    "uniform vec3 u_tile_off;\n"
    "void main() {\n"
    "  float c = cos(a_inst_yaw);\n"
    "  float s = sin(a_inst_yaw);\n"
    "  vec3 lp = a_pos * a_inst_pos_scale.w;\n"
    "  vec3 rp = vec3(c * lp.x + s * lp.z, lp.y, -s * lp.x + c * lp.z);\n"
    "  gl_Position = u_vp * vec4(u_tile_off + a_inst_pos_scale.xyz + rp, 1.0);\n"
    "}\n";

static const char *const DS_SHADOW_FS =
    "#version 300 es\n"
    "precision mediump float;\n"
    "void main() {}\n";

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

static const char *const DS_MIRROR_VS =
    "#version 300 es\n"
    "uniform vec4 u_rect;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "  const vec2 corners[6] = vec2[6](\n"
    "    vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(1.0, 1.0),\n"
    "    vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 1.0)\n"
    "  );\n"
    "  vec2 c = corners[gl_VertexID];\n"
    "  /* Horizontally mirror U so rear-view reflection matches real automotive mirrors */\n"
    "  v_uv = vec2(1.0 - c.x, c.y);\n"
    "  gl_Position = vec4(u_rect.xy + c * u_rect.zw, 0.0, 1.0);\n"
    "}\n";

static const char *const DS_MIRROR_FS =
    "#version 300 es\n"
    "precision mediump float;\n"
    "in vec2 v_uv;\n"
    "uniform sampler2D u_tex;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "  vec2 d = min(v_uv, 1.0 - v_uv);\n"
    "  float border = min(d.x, d.y * 1.75);\n"
    "  if (border < 0.032) {\n"
    "    frag_color = vec4(0.11, 0.14, 0.19, 0.96);\n"
    "    return;\n"
    "  }\n"
    "  vec3 col = texture(u_tex, v_uv).rgb;\n"
    "  /* Subtle crisp automotive mirror glass tint */\n"
    "  frag_color = vec4(col * vec3(0.95, 0.98, 1.0), 1.0);\n"
    "}\n";

ds_result_t ds_shaders_init(ds_shaders_t *sh) {
    if (sh == nullptr) return DS_ERR_INVALID_ARG;
    *sh = (ds_shaders_t){};

    sh->sky_prog = ds_gl_compile_program(DS_SKY_VS, DS_SKY_FS);
    sh->world_prog = ds_gl_compile_program(DS_WORLD_VS, DS_WORLD_FS);
    sh->inst_prog = ds_gl_compile_program(DS_INST_VS, DS_INST_FS);
    sh->shadow_prog = ds_gl_compile_program(DS_SHADOW_VS, DS_SHADOW_FS);
    sh->inst_shadow_prog = ds_gl_compile_program(DS_INST_SHADOW_VS, DS_SHADOW_FS);
    sh->hud_prog = ds_gl_compile_program(DS_HUD_VS, DS_HUD_FS);
    sh->mirror_prog = ds_gl_compile_program(DS_MIRROR_VS, DS_MIRROR_FS);

    if (!sh->sky_prog || !sh->world_prog || !sh->inst_prog || !sh->shadow_prog ||
        !sh->inst_shadow_prog || !sh->hud_prog || !sh->mirror_prog) {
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
    sh->u_light_vp = glGetUniformLocation(sh->world_prog, "u_light_vp");
    sh->u_sun_dir = glGetUniformLocation(sh->world_prog, "u_sun_dir");
    sh->u_sun_color = glGetUniformLocation(sh->world_prog, "u_sun_color");
    sh->u_ambient = glGetUniformLocation(sh->world_prog, "u_ambient");
    sh->u_fog_color = glGetUniformLocation(sh->world_prog, "u_fog_color");
    sh->u_fog_density = glGetUniformLocation(sh->world_prog, "u_fog_density");
    sh->u_cam_pos = glGetUniformLocation(sh->world_prog, "u_cam_pos");
    sh->u_use_tex = glGetUniformLocation(sh->world_prog, "u_use_tex");
    sh->u_alpha_cutout = glGetUniformLocation(sh->world_prog, "u_alpha_cutout");
    sh->u_asphalt_mode = glGetUniformLocation(sh->world_prog, "u_asphalt_mode");
    sh->u_shadows_on = glGetUniformLocation(sh->world_prog, "u_shadows_on");
    sh->u_emissive = glGetUniformLocation(sh->world_prog, "u_emissive");
    sh->u_tint = glGetUniformLocation(sh->world_prog, "u_tint");
    sh->u_headlight_pos = glGetUniformLocation(sh->world_prog, "u_headlight_pos");
    sh->u_headlight_dir = glGetUniformLocation(sh->world_prog, "u_headlight_dir");
    sh->u_headlight_strength = glGetUniformLocation(sh->world_prog, "u_headlight_strength");
    sh->u_weather_params = glGetUniformLocation(sh->world_prog, "u_weather_params");
    sh->u_pbr_params = glGetUniformLocation(sh->world_prog, "u_pbr_params");
    sh->u_sky_zenith = glGetUniformLocation(sh->world_prog, "u_sky_zenith");
    sh->u_tex = glGetUniformLocation(sh->world_prog, "u_tex");
    sh->u_shadow_map = glGetUniformLocation(sh->world_prog, "u_shadow_map");

    sh->inst_u_vp = glGetUniformLocation(sh->inst_prog, "u_vp");
    sh->inst_u_tile_off = glGetUniformLocation(sh->inst_prog, "u_tile_off");
    sh->inst_u_light_vp = glGetUniformLocation(sh->inst_prog, "u_light_vp");
    sh->inst_u_sun_dir = glGetUniformLocation(sh->inst_prog, "u_sun_dir");
    sh->inst_u_sun_color = glGetUniformLocation(sh->inst_prog, "u_sun_color");
    sh->inst_u_ambient = glGetUniformLocation(sh->inst_prog, "u_ambient");
    sh->inst_u_fog_color = glGetUniformLocation(sh->inst_prog, "u_fog_color");
    sh->inst_u_fog_density = glGetUniformLocation(sh->inst_prog, "u_fog_density");
    sh->inst_u_cam_pos = glGetUniformLocation(sh->inst_prog, "u_cam_pos");
    sh->inst_u_shadows_on = glGetUniformLocation(sh->inst_prog, "u_shadows_on");
    sh->inst_u_weather_params = glGetUniformLocation(sh->inst_prog, "u_weather_params");
    sh->inst_u_shadow_map = glGetUniformLocation(sh->inst_prog, "u_shadow_map");

    sh->shadow_u_mvp = glGetUniformLocation(sh->shadow_prog, "u_mvp");
    sh->inst_shadow_u_vp = glGetUniformLocation(sh->inst_shadow_prog, "u_vp");
    sh->inst_shadow_u_tile_off = glGetUniformLocation(sh->inst_shadow_prog, "u_tile_off");

    sh->hud_u_proj = glGetUniformLocation(sh->hud_prog, "u_proj");

    sh->mirror_u_rect = glGetUniformLocation(sh->mirror_prog, "u_rect");
    sh->mirror_u_tex = glGetUniformLocation(sh->mirror_prog, "u_tex");
    return DS_OK;
}

void ds_shaders_destroy(ds_shaders_t *sh) {
    if (sh == nullptr) return;
    if (sh->sky_vao) glDeleteVertexArrays(1, &sh->sky_vao);
    if (sh->sky_prog) glDeleteProgram(sh->sky_prog);
    if (sh->world_prog) glDeleteProgram(sh->world_prog);
    if (sh->inst_prog) glDeleteProgram(sh->inst_prog);
    if (sh->shadow_prog) glDeleteProgram(sh->shadow_prog);
    if (sh->inst_shadow_prog) glDeleteProgram(sh->inst_shadow_prog);
    if (sh->hud_prog) glDeleteProgram(sh->hud_prog);
    if (sh->mirror_prog) glDeleteProgram(sh->mirror_prog);
    *sh = (ds_shaders_t){};
}

#endif /* __EMSCRIPTEN__ */
