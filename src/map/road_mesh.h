/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Procedural 3D street, curb, marking, building & sign mesh builder */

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
    ds_gpu_mesh_t asphalt; /* Procedural-grain asphalt road surfaces */
    ds_gpu_mesh_t solid; /* Curbs, sidewalks, markings, crossings, buildings, poles, signal housings */
    ds_gpu_mesh_t signs; /* Textured DE StVO traffic sign faces referencing signs atlas */
} ds_tile_gpu_t;

void ds_tile_gpu_build(
    const ds_tile_data_t *tile,
    const ds_country_profile_t *profile,
    ds_tile_gpu_t *out
);

void ds_tile_gpu_destroy(ds_tile_gpu_t *gpu);

#endif /* __EMSCRIPTEN__ */

#endif /* DRIVESIM_MAP_ROAD_MESH_H */
