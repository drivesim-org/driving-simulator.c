/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Full 3D WebGL2 scene renderer (shadows, instanced trees, mirrors, route ribbon, 3D POIs) */

#ifndef DRIVESIM_RENDER_RENDERER_H
#define DRIVESIM_RENDER_RENDERER_H

#include "core/settings.h"
#include "core/sun.h"
#include "core/types.h"
#include "env/roadworks.h"
#include "env/weather.h"
#include "exam/maneuvers.h"
#include "map/router.h"
#include "map/tile_loader.h"
#include "render/camera.h"
#include "render/glb_loader.h"
#include "render/gl_ctx.h"
#include "render/hud_render.h"
#include "render/led_font.h"
#include "render/shaders.h"
#include "rules/country_profile.h"
#include "traffic/ai_traffic.h"
#include "traffic/pedestrians.h"
#include "traffic/transit.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_physics.h"

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>

typedef struct {
    GLuint vao;
    GLuint vbo;
    GLuint ebo;
    GLsizei index_count;
} ds_vegt_proto_t;

typedef struct {
    GLuint body_vao;
    GLuint body_vbo;
    GLsizei body_verts;
    GLuint trim_vao;
    GLuint trim_vbo;
    GLsizei trim_verts;
    GLuint chrome_vao;
    GLuint chrome_vbo;
    GLsizei chrome_verts;
    GLuint glass_vao;
    GLuint glass_vbo;
    GLsizei glass_verts;
    float wheel_x;
    float wheel_y;
    float wheel_zf;
    float wheel_zr;
    float wheel_r;
    float hl_x, hl_y, hl_z;
    float tl_x, tl_y, tl_z;
    float drl_half_w;
    bool has_light_bar;
} ds_ai_car_proto_t;

typedef struct {
    GLuint paint_vao;
    GLuint paint_vbo;
    GLsizei paint_verts;
    GLuint trim_vao;
    GLuint trim_vbo;
    GLsizei trim_verts;
    GLuint glass_vao;
    GLuint glass_vbo;
    GLsizei glass_verts;
} ds_transit_proto_t;

typedef struct {
    ds_shaders_t shaders;
    ds_hud_renderer_t hud;

    /* Shared unit primitives */
    GLuint ground_vao;
    GLuint ground_vbo;
    GLuint quad_vao;
    GLuint quad_vbo;
    GLuint contact_vao;
    GLuint contact_vbo;
    GLuint box_vao;
    GLuint box_vbo;
    GLuint ai_wheel_vao;
    GLuint ai_wheel_vbo;
    GLsizei ai_wheel_verts;
    GLuint poi_vao;
    GLuint poi_vbo;
    GLsizei poi_vert_count;

    /* 4 modern sculpted European AI vehicle prototypes (VW Golf, Mercedes C/E, Mercedes GLC, Aero Van) */
    ds_ai_car_proto_t ai_car_proto[DS_AI_STYLE_COUNT];

    /* Sculpted modern NVV Citaro/Lion's City Bus & Kassel KVG/RegioTram Tram prototypes (normalized 1x1x1 length-scaled) */
    ds_transit_proto_t transit_bus_proto;
    ds_transit_proto_t transit_tram_proto;

    /* Dynamic 3D route ribbon & weather precipitation VBOs */
    GLuint route_vao;
    GLuint route_vbo;
    GLuint precip_vao;
    GLuint precip_vbo;

    /* 4 lightweight GPU-instanced vegetation models (broadleaf, conifer, shrub, street tree) */
    ds_vegt_proto_t vegt_proto[DS_VEGT_KIND_COUNT];

    /* Directional sun shadow map FBO */
    GLuint shadow_fbo;
    GLuint shadow_tex;
    int shadow_size;

    /* Offscreen Virtual Rear-View Mirror FBO (F2) */
    GLuint mirror_fbo;
    GLuint mirror_tex_l;
    GLuint mirror_tex_r;
    GLuint mirror_depth_rbo;
    int mirror_w;
    int mirror_h;

    /* Loaded textures and models */
    GLuint signs_atlas_tex;
    GLuint facade_tex;
    GLuint roof_tex;

    /* Dynamic C23 procedural emissive LED destination matrix atlas for public transit */
    GLuint led_atlas_tex;
    GLuint led_quad_vao;
    GLuint led_quad_vbo;
    char led_cache_key[DS_MAX_TRANSIT][64];

    /* Dynamic C23 emissive NVV/KVG Haltestelle DFI electronic departure board atlas */
    GLuint dfi_atlas_tex;
    char dfi_cache_key[DS_DFI_MAX_SLOTS][160];

    ds_glb_model_t vehicle_model;
    uint32_t frame_idx;
    bool initialized;
} ds_renderer_t;

ds_result_t ds_renderer_init(ds_renderer_t *r);
void ds_renderer_set_signs_atlas(ds_renderer_t *r, const uint8_t *png_bytes, size_t len);
void ds_renderer_set_facade_tex(ds_renderer_t *r, const uint8_t *png_bytes, size_t len);
void ds_renderer_set_roof_tex(ds_renderer_t *r, const uint8_t *png_bytes, size_t len);
ds_result_t ds_renderer_set_vehicle_glb(ds_renderer_t *r, const uint8_t *glb_bytes, size_t len);

void ds_renderer_draw_frame(
    ds_renderer_t *r,
    const ds_gl_ctx_t *gl,
    const ds_camera_t *cam,
    const ds_sun_state_t *sun,
    const ds_tile_manager_t *tiles,
    const ds_country_profile_t *country,
    const ds_settings_t *settings,
    const ds_vehicle_state_t *veh,
    const ds_vehicle_def_t *vdef,
    const ds_ai_traffic_t *traffic,
    const ds_pedestrians_t *peds,
    const ds_weather_state_t *weather,
    const ds_roadworks_t *roadworks,
    const ds_transit_t *transit,
    const ds_maneuvers_t *maneuvers,
    const ds_route_t *route,
    const ds_driven_trail_t *trail,
    ds_camera_mode_t cam_mode,
    double sim_time_s,
    bool show_hud
);

void ds_renderer_destroy(ds_renderer_t *r);

#endif /* __EMSCRIPTEN__ */

#endif /* DRIVESIM_RENDER_RENDERER_H */
