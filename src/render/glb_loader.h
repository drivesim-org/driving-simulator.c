/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — glTF 2.0 (.glb) & PNG texture loader for WebGL2 */

#ifndef DRIVESIM_RENDER_GLB_LOADER_H
#define DRIVESIM_RENDER_GLB_LOADER_H

#include "core/math3d.h"
#include "core/types.h"

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>

typedef enum : uint8_t {
    DS_NODE_STATIC = 0,
    DS_NODE_WHEEL_FL,
    DS_NODE_WHEEL_FR,
    DS_NODE_WHEEL_RL,
    DS_NODE_WHEEL_RR,
    DS_NODE_HEADLIGHT_L,
    DS_NODE_HEADLIGHT_R,
    DS_NODE_TAILLIGHT_L,
    DS_NODE_TAILLIGHT_R,
    DS_NODE_BLINKER_FL,
    DS_NODE_BLINKER_FR,
    DS_NODE_BLINKER_RL,
    DS_NODE_BLINKER_RR,
    DS_NODE_STEERING_WHEEL,
    DS_NODE_COCKPIT_INTERIOR,
} ds_glb_node_role_t;

typedef struct {
    GLuint vao;
    GLuint vbo;
    GLuint ebo;
    GLsizei index_count;
    GLuint texture;
    ds_vec4_t base_color;
    float metallic;
    float roughness;
    bool has_texture;
    bool is_transparent;
} ds_glb_prim_t;

typedef struct {
    ds_glb_node_role_t role;
    ds_vec3_t translation;
    ds_glb_prim_t *prims;
    size_t prim_count;
} ds_glb_node_t;

typedef struct {
    ds_glb_node_t *nodes;
    size_t node_count;
    GLuint *textures;
    size_t texture_count;
    bool loaded;
} ds_glb_model_t;

GLuint ds_gl_texture_from_png(const uint8_t *data, size_t len, bool repeat);
ds_result_t ds_glb_load_memory(const uint8_t *data, size_t len, ds_glb_model_t *out);
void ds_glb_destroy(ds_glb_model_t *m);

#endif /* __EMSCRIPTEN__ */

#endif /* DRIVESIM_RENDER_GLB_LOADER_H */
