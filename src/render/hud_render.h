/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Live WebGL2 road minimap HUD renderer (with Route Advisor & trail) */

#ifndef DRIVESIM_RENDER_HUD_RENDER_H
#define DRIVESIM_RENDER_HUD_RENDER_H

#include "core/types.h"
#include "env/roadworks.h"
#include "exam/maneuvers.h"
#include "map/router.h"
#include "map/tile_loader.h"
#include "render/shaders.h"
#include "traffic/ai_traffic.h"
#include "traffic/transit.h"
#include "vehicle/vehicle_physics.h"

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>

typedef struct {
    GLuint vao;
    GLuint vbo;
    size_t vbo_cap_bytes;
    float minimap_css_x;
    float minimap_css_y;
    float minimap_css_size;
} ds_hud_renderer_t;

void ds_hud_init(ds_hud_renderer_t *hud);
void ds_hud_set_minimap_rect(ds_hud_renderer_t *hud, float css_x, float css_y, float css_size);
void ds_hud_draw_minimap(
    ds_hud_renderer_t *hud,
    const ds_shaders_t *sh,
    const ds_tile_manager_t *tiles,
    const ds_vehicle_state_t *veh,
    const ds_ai_traffic_t *traffic,
    const ds_roadworks_t *roadworks,
    const ds_transit_t *transit,
    const ds_maneuvers_t *maneuvers,
    const ds_route_t *route,
    const ds_driven_trail_t *trail,
    uint16_t poi_filter_mask,
    int fb_w,
    int fb_h,
    float dpr
);
void ds_hud_destroy(ds_hud_renderer_t *hud);

#endif /* __EMSCRIPTEN__ */

#endif /* DRIVESIM_RENDER_HUD_RENDER_H */
