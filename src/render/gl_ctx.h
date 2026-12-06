/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — WebGL2 context and GLSL ES 3.00 shader helpers */

#ifndef DRIVESIM_RENDER_GL_CTX_H
#define DRIVESIM_RENDER_GL_CTX_H

#include "core/types.h"

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#include <emscripten/html5.h>

typedef struct {
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE handle;
    int width;
    int height;
    float dpr;
} ds_gl_ctx_t;

ds_result_t ds_gl_ctx_init(ds_gl_ctx_t *ctx, const char *canvas_selector);
void ds_gl_ctx_resize(ds_gl_ctx_t *ctx, const char *canvas_selector);
void ds_gl_ctx_resize_scaled(ds_gl_ctx_t *ctx, const char *canvas_selector, float scale, float max_dpr);
GLuint ds_gl_compile_program(const char *vs_src, const char *fs_src);

#endif /* __EMSCRIPTEN__ */

#endif /* DRIVESIM_RENDER_GL_CTX_H */
