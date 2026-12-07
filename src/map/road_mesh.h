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
    GLuint ebo;
    GLsizei vert_count;
    GLsizei idx_count;
} ds_gpu_mesh_t;

typedef struct {
    float x, y, z, scale;
    float yaw;
} ds_vegt_inst_t;

typedef struct {
    ds_gpu_mesh_t terrain;    /* Indexed HVBG DGM1 terrain mesh with 0..1 UVs for DOP20 WebP orthophoto or meadow */
    ds_gpu_mesh_t asphalt;    /* PBR-grain asphalt & interlocking paving road ribbons bound to DEMH + 0.08m */
    ds_gpu_mesh_t sidewalks;  /* Procedural German concrete paver sidewalks (Gehwegplatten) & granite kerbs */
    ds_gpu_mesh_t solid;      /* Bridge structures, lane arrows, StVO markings, crossings, lamps, Leitpfosten, poles, DFI cabinets */
    ds_gpu_mesh_t bldg_walls; /* Procedural German facade walls (Kellersockel plinth, shopfronts, Kippfenster) */
    ds_gpu_mesh_t bldg_roofs; /* Procedural German Satteldach/Walmdach/Pultdach tiled roofs with eaves overhangs */
    ds_gpu_mesh_t signs;      /* Textured DE StVO traffic sign faces (signs/DE/atlas.png) */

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
