/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — ETS2-level 3D terrain, street, German architecture, furniture & GPU-instanced vegetation mesh builder */

#ifndef DRIVESIM_MAP_ROAD_MESH_H
#define DRIVESIM_MAP_ROAD_MESH_H

#include "core/types.h"
#include "map/dsmt_format.h"
#include "rules/country_profile.h"

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>

typedef struct {
    GLuint vao;
    GLuint vbo;
    GLsizei vert_count;
} ds_gpu_mesh_t;

typedef struct {
    float x, y, z, scale;
    float yaw;
} ds_vegt_inst_t;

typedef struct {
    ds_gpu_mesh_t terrain; /* DEM 17x17 elevation mesh with 0..1 UVs for meadow or DOP20 orthophoto */
    ds_gpu_mesh_t asphalt; /* PBR-grain asphalt road ribbons draped over DEM */
    ds_gpu_mesh_t solid; /* Rounded curbs, sidewalks, lane arrows, markings, crossings, lamps, Leitpfosten, guardrails, poles */
    ds_gpu_mesh_t bldg_walls; /* Textured German plaster + window facades (facade_de.png) */
    ds_gpu_mesh_t bldg_roofs; /* Textured German pitched Satteldach/Walmdach roofs (roof_tiles_de.png) */
    ds_gpu_mesh_t signs; /* Textured DE StVO traffic sign faces (signs/DE/atlas.png) */

    /* Per-species GPU instance VBOs for glDrawElementsInstanced */
    GLuint vegt_vbo[DS_VEGT_KIND_COUNT];
    GLsizei vegt_count[DS_VEGT_KIND_COUNT];
} ds_tile_gpu_t;

void ds_tile_gpu_build(
    const ds_tile_data_t *tile,
    const ds_country_profile_t *profile,
    ds_tile_gpu_t *out
);

void ds_tile_gpu_destroy(ds_tile_gpu_t *gpu);

#endif /* __EMSCRIPTEN__ */

#endif /* DRIVESIM_MAP_ROAD_MESH_H */
