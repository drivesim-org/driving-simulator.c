/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — WebGL2 context and GLSL ES 3.00 shader helpers */

#include "render/gl_ctx.h"

#ifdef __EMSCRIPTEN__

#include <stdio.h>

ds_result_t ds_gl_ctx_init(ds_gl_ctx_t *ctx, const char *canvas_selector) {
    if (ctx == nullptr || canvas_selector == nullptr) return DS_ERR_INVALID_ARG;
    *ctx = (ds_gl_ctx_t){};

    EmscriptenWebGLContextAttributes attrs;
    emscripten_webgl_init_context_attributes(&attrs);
    attrs.majorVersion = 2;
    attrs.minorVersion = 0;
    attrs.alpha = EM_FALSE;
    attrs.depth = EM_TRUE;
    attrs.stencil = EM_FALSE;
    attrs.antialias = EM_TRUE;
    attrs.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
    attrs.preserveDrawingBuffer = EM_FALSE;

    ctx->handle = emscripten_webgl_create_context(canvas_selector, &attrs);
    if (ctx->handle <= 0) {
        fprintf(stderr, "[DriveSim] Failed to create WebGL2 context on %s (err=%ld)\n",
                canvas_selector, (long)ctx->handle);
        return DS_ERR_UNSUPPORTED;
    }

    if (emscripten_webgl_make_context_current(ctx->handle) != EMSCRIPTEN_RESULT_SUCCESS) {
        fprintf(stderr, "[DriveSim] Failed to make WebGL2 context current\n");
        return DS_ERR_UNSUPPORTED;
    }

    ds_gl_ctx_resize(ctx, canvas_selector);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    return DS_OK;
}

void ds_gl_ctx_resize_scaled(ds_gl_ctx_t *ctx, const char *canvas_selector, float scale, float max_dpr) {
    if (ctx == nullptr || canvas_selector == nullptr) return;
    double css_w = 0.0;
    double css_h = 0.0;
    if (emscripten_get_element_css_size(canvas_selector, &css_w, &css_h) != EMSCRIPTEN_RESULT_SUCCESS) {
        return;
    }
    if (css_w < 1.0) css_w = 1.0;
    if (css_h < 1.0) css_h = 1.0;

    double dpr = emscripten_get_device_pixel_ratio();
    if (dpr < 1.0) dpr = 1.0;
    if (dpr > (double)max_dpr) dpr = (double)max_dpr;
    double eff_dpr = dpr * (double)scale;
    if (eff_dpr < 0.5) eff_dpr = 0.5;

    int fb_w = (int)(css_w * eff_dpr);
    int fb_h = (int)(css_h * eff_dpr);
    if (fb_w < 64) fb_w = 64;
    if (fb_h < 64) fb_h = 64;
    if (fb_w != ctx->width || fb_h != ctx->height) {
        emscripten_set_canvas_element_size(canvas_selector, fb_w, fb_h);
        ctx->width = fb_w;
        ctx->height = fb_h;
        ctx->dpr = (float)eff_dpr;
    }
    glViewport(0, 0, ctx->width, ctx->height);
}

void ds_gl_ctx_resize(ds_gl_ctx_t *ctx, const char *canvas_selector) {
    ds_gl_ctx_resize_scaled(ctx, canvas_selector, 1.0f, 2.0f);
}

static GLuint ds_gl_compile_shader(GLenum type, const char *src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);

    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        GLsizei len = 0;
        glGetShaderInfoLog(sh, (GLsizei)sizeof(log), &len, log);
        fprintf(stderr, "[DriveSim] Shader compile error (%s): %s\n",
                type == GL_VERTEX_SHADER ? "VS" : "FS", log);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

GLuint ds_gl_compile_program(const char *vs_src, const char *fs_src) {
    GLuint vs = ds_gl_compile_shader(GL_VERTEX_SHADER, vs_src);
    if (vs == 0) return 0;
    GLuint fs = ds_gl_compile_shader(GL_FRAGMENT_SHADER, fs_src);
    if (fs == 0) {
        glDeleteShader(vs);
        return 0;
    }

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        GLsizei len = 0;
        glGetProgramInfoLog(prog, (GLsizei)sizeof(log), &len, log);
        fprintf(stderr, "[DriveSim] Program link error: %s\n", log);
        glDeleteProgram(prog);
        return 0;
    }
    return prog;
}

#endif /* __EMSCRIPTEN__ */
