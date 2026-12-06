/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — glTF 2.0 (.glb) & PNG texture loader for WebGL2 */

#include "render/glb_loader.h"

#ifdef __EMSCRIPTEN__

#include "cgltf/cgltf.h"
#include "stb/stb_image.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    float px, py, pz;
    float nx, ny, nz;
    float u, v;
    float r, g, b, a;
} ds_world_vert_t;

GLuint ds_gl_texture_from_png(const uint8_t *data, size_t len, bool repeat) {
    if (data == nullptr || len == 0) return 0;
    int w = 0, h = 0, ch = 0;
    stbi_set_flip_vertically_on_load(0);
    unsigned char *pixels = stbi_load_from_memory(data, (int)len, &w, &h, &ch, 4);
    if (pixels == nullptr || w <= 0 || h <= 0) {
        return 0;
    }

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glGenerateMipmap(GL_TEXTURE_2D);

    GLint wrap = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);

    stbi_image_free(pixels);
    return tex;
}

static ds_glb_node_role_t classify_node(const char *name) {
    if (name == nullptr) return DS_NODE_STATIC;
    if (strcmp(name, "wheel_fl") == 0) return DS_NODE_WHEEL_FL;
    if (strcmp(name, "wheel_fr") == 0) return DS_NODE_WHEEL_FR;
    if (strcmp(name, "wheel_rl") == 0) return DS_NODE_WHEEL_RL;
    if (strcmp(name, "wheel_rr") == 0) return DS_NODE_WHEEL_RR;
    if (strcmp(name, "headlight_l") == 0) return DS_NODE_HEADLIGHT_L;
    if (strcmp(name, "headlight_r") == 0) return DS_NODE_HEADLIGHT_R;
    if (strcmp(name, "taillight_l") == 0) return DS_NODE_TAILLIGHT_L;
    if (strcmp(name, "taillight_r") == 0) return DS_NODE_TAILLIGHT_R;
    if (strcmp(name, "blinker_fl") == 0) return DS_NODE_BLINKER_FL;
    if (strcmp(name, "blinker_fr") == 0) return DS_NODE_BLINKER_FR;
    if (strcmp(name, "blinker_rl") == 0) return DS_NODE_BLINKER_RL;
    if (strcmp(name, "blinker_rr") == 0) return DS_NODE_BLINKER_RR;
    if (strcmp(name, "steering_wheel") == 0) return DS_NODE_STEERING_WHEEL;
    if (strcmp(name, "cockpit_interior") == 0) return DS_NODE_COCKPIT_INTERIOR;
    return DS_NODE_STATIC;
}

ds_result_t ds_glb_load_memory(const uint8_t *data, size_t len, ds_glb_model_t *out) {
    if (data == nullptr || len == 0 || out == nullptr) return DS_ERR_INVALID_ARG;
    ds_glb_destroy(out);

    cgltf_options opts = {};
    cgltf_data *gltf = nullptr;
    cgltf_result cres = cgltf_parse(&opts, data, len, &gltf);
    if (cres != cgltf_result_success || gltf == nullptr) {
        return DS_ERR_FORMAT;
    }

    cres = cgltf_load_buffers(&opts, gltf, nullptr);
    if (cres != cgltf_result_success) {
        cgltf_free(gltf);
        return DS_ERR_FORMAT;
    }

    /* Decode embedded PNG/JPEG images into WebGL2 textures. */
    if (gltf->images_count > 0) {
        out->textures = calloc(gltf->images_count, sizeof(GLuint));
        out->texture_count = gltf->images_count;
        for (size_t i = 0; i < gltf->images_count; ++i) {
            const cgltf_image *img = &gltf->images[i];
            if (img->buffer_view != nullptr && img->buffer_view->buffer != nullptr &&
                img->buffer_view->buffer->data != nullptr) {
                const uint8_t *img_bytes = (const uint8_t *)img->buffer_view->buffer->data + img->buffer_view->offset;
                out->textures[i] = ds_gl_texture_from_png(img_bytes, img->buffer_view->size, false);
            }
        }
    }

    out->nodes = calloc(gltf->nodes_count > 0 ? gltf->nodes_count : 1U, sizeof(ds_glb_node_t));
    if (out->nodes == nullptr) {
        cgltf_free(gltf);
        ds_glb_destroy(out);
        return DS_ERR_OUT_OF_MEMORY;
    }

    size_t n_out = 0;
    for (size_t ni = 0; ni < gltf->nodes_count; ++ni) {
        const cgltf_node *cn = &gltf->nodes[ni];
        if (cn->mesh == nullptr) continue;

        ds_glb_node_t *dn = &out->nodes[n_out++];
        dn->role = classify_node(cn->name);
        if (cn->has_translation) {
            dn->translation = (ds_vec3_t){cn->translation[0], cn->translation[1], cn->translation[2]};
        }

        const cgltf_mesh *cm = cn->mesh;
        dn->prims = calloc(cm->primitives_count > 0 ? cm->primitives_count : 1U, sizeof(ds_glb_prim_t));
        dn->prim_count = 0;

        for (size_t pi = 0; pi < cm->primitives_count; ++pi) {
            const cgltf_primitive *cp = &cm->primitives[pi];
            if (cp->type != cgltf_primitive_type_triangles) continue;

            const cgltf_accessor *acc_pos = nullptr;
            const cgltf_accessor *acc_norm = nullptr;
            const cgltf_accessor *acc_uv = nullptr;
            for (size_t ai = 0; ai < cp->attributes_count; ++ai) {
                if (cp->attributes[ai].type == cgltf_attribute_type_position) acc_pos = cp->attributes[ai].data;
                else if (cp->attributes[ai].type == cgltf_attribute_type_normal) acc_norm = cp->attributes[ai].data;
                else if (cp->attributes[ai].type == cgltf_attribute_type_texcoord && cp->attributes[ai].index == 0) {
                    acc_uv = cp->attributes[ai].data;
                }
            }
            if (acc_pos == nullptr || acc_pos->count == 0) continue;

            size_t vcount = acc_pos->count;
            ds_world_vert_t *verts = calloc(vcount, sizeof(ds_world_vert_t));
            if (verts == nullptr) continue;

            ds_vec4_t base_col = {1.0f, 1.0f, 1.0f, 1.0f};
            float metallic = 0.08f;
            float roughness = 0.55f;
            bool is_transparent = false;
            GLuint gl_tex = 0;
            bool has_tex = false;
            if (cp->material != nullptr) {
                if (cp->material->alpha_mode == cgltf_alpha_mode_blend) {
                    is_transparent = true;
                }
                if (cp->material->has_pbr_metallic_roughness) {
                    const cgltf_pbr_metallic_roughness *pbr = &cp->material->pbr_metallic_roughness;
                    base_col = (ds_vec4_t){
                        pbr->base_color_factor[0],
                        pbr->base_color_factor[1],
                        pbr->base_color_factor[2],
                        pbr->base_color_factor[3],
                    };
                    metallic = pbr->metallic_factor;
                    roughness = pbr->roughness_factor;
                    if (base_col.w < 0.98f) {
                        is_transparent = true;
                    }
                    if (pbr->base_color_texture.texture != nullptr &&
                        pbr->base_color_texture.texture->image != nullptr) {
                        ptrdiff_t img_idx = pbr->base_color_texture.texture->image - gltf->images;
                        if (img_idx >= 0 && (size_t)img_idx < out->texture_count && out->textures[img_idx] != 0) {
                            gl_tex = out->textures[img_idx];
                            has_tex = true;
                            base_col = (ds_vec4_t){1.0f, 1.0f, 1.0f, base_col.w};
                        }
                    }
                }
            }

            for (size_t vi = 0; vi < vcount; ++vi) {
                float p[3] = {0, 0, 0};
                float n[3] = {0, 1, 0};
                float uv[2] = {0, 0};
                cgltf_accessor_read_float(acc_pos, vi, p, 3);
                if (acc_norm != nullptr) cgltf_accessor_read_float(acc_norm, vi, n, 3);
                if (acc_uv != nullptr) cgltf_accessor_read_float(acc_uv, vi, uv, 2);
                verts[vi] = (ds_world_vert_t){
                    .px = p[0], .py = p[1], .pz = p[2],
                    .nx = n[0], .ny = n[1], .nz = n[2],
                    .u = uv[0], .v = uv[1],
                    .r = base_col.x, .g = base_col.y, .b = base_col.z, .a = base_col.w,
                };
            }

            size_t icount = (cp->indices != nullptr) ? cp->indices->count : vcount;
            uint32_t *inds = malloc(icount * sizeof(uint32_t));
            if (inds == nullptr) {
                free(verts);
                continue;
            }
            if (cp->indices != nullptr) {
                for (size_t ii = 0; ii < icount; ++ii) {
                    inds[ii] = (uint32_t)cgltf_accessor_read_index(cp->indices, ii);
                }
            } else {
                for (size_t ii = 0; ii < icount; ++ii) inds[ii] = (uint32_t)ii;
            }

            ds_glb_prim_t *dp = &dn->prims[dn->prim_count++];
            dp->base_color = base_col;
            dp->metallic = metallic;
            dp->roughness = roughness;
            dp->texture = gl_tex;
            dp->has_texture = has_tex;
            dp->is_transparent = is_transparent;
            dp->index_count = (GLsizei)icount;

            glGenVertexArrays(1, &dp->vao);
            glGenBuffers(1, &dp->vbo);
            glGenBuffers(1, &dp->ebo);
            glBindVertexArray(dp->vao);

            glBindBuffer(GL_ARRAY_BUFFER, dp->vbo);
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vcount * sizeof(ds_world_vert_t)), verts, GL_STATIC_DRAW);

            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, dp->ebo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(icount * sizeof(uint32_t)), inds, GL_STATIC_DRAW);

            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ds_world_vert_t), (void *)offsetof(ds_world_vert_t, px));
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ds_world_vert_t), (void *)offsetof(ds_world_vert_t, nx));
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ds_world_vert_t), (void *)offsetof(ds_world_vert_t, u));
            glEnableVertexAttribArray(3);
            glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ds_world_vert_t), (void *)offsetof(ds_world_vert_t, r));

            glBindVertexArray(0);
            free(verts);
            free(inds);
        }
    }

    out->node_count = n_out;
    out->loaded = (n_out > 0);
    cgltf_free(gltf);
    return out->loaded ? DS_OK : DS_ERR_FORMAT;
}

void ds_glb_destroy(ds_glb_model_t *m) {
    if (m == nullptr) return;
    for (size_t i = 0; i < m->node_count; ++i) {
        for (size_t j = 0; j < m->nodes[i].prim_count; ++j) {
            ds_glb_prim_t *dp = &m->nodes[i].prims[j];
            if (dp->vao) glDeleteVertexArrays(1, &dp->vao);
            if (dp->vbo) glDeleteBuffers(1, &dp->vbo);
            if (dp->ebo) glDeleteBuffers(1, &dp->ebo);
        }
        free(m->nodes[i].prims);
    }
    free(m->nodes);
    for (size_t i = 0; i < m->texture_count; ++i) {
        if (m->textures[i]) glDeleteTextures(1, &m->textures[i]);
    }
    free(m->textures);
    *m = (ds_glb_model_t){};
}

#endif /* __EMSCRIPTEN__ */
