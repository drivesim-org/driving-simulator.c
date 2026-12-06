/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — WebAssembly / WebGL2 entry point */

#include "core/geo.h"
#include "core/sun.h"
#include "core/types.h"
#include "i18n/changelog.h"
#include "i18n/i18n.h"
#include "render/gl_ctx.h"
#include "rules/country_profile.h"
#include "rules/license_cat.h"

#include <stdio.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>

static ds_gl_ctx_t g_gl = {};
static ds_country_profile_t g_country = {};
static ds_lang_t g_lang = DS_LANG_EN;
static ds_time_mode_t g_time_mode = DS_TIME_DAYTIME_DEFAULT;
static float g_manual_hour = 11.5f;

static GLuint g_sky_prog = 0;
static GLuint g_sky_vao = 0;
static GLint g_u_zenith = -1;
static GLint g_u_horizon = -1;

static const char *const DS_SKY_VS =
    "#version 300 es\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "  vec2 pos = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);\n"
    "  v_uv = pos * 0.5 + 0.5;\n"
    "  gl_Position = vec4(pos, 0.999, 1.0);\n"
    "}\n";

static const char *const DS_SKY_FS =
    "#version 300 es\n"
    "precision mediump float;\n"
    "in vec2 v_uv;\n"
    "uniform vec3 u_zenith;\n"
    "uniform vec3 u_horizon;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "  float t = clamp(v_uv.y, 0.0, 1.0);\n"
    "  vec3 col = mix(u_horizon, u_zenith, pow(t, 0.65));\n"
    "  frag_color = vec4(col, 1.0);\n"
    "}\n";

static void ds_frame(void) {
    ds_gl_ctx_resize(&g_gl, "#canvas");

    ds_latlon_t pos = {DS_BAUNATAL_DEFAULT_LAT, DS_BAUNATAL_DEFAULT_LON};
    ds_utc_datetime_t fallback_utc = {2026, 6, 21, 10.0};
    ds_sun_state_t sun = ds_sun_compute(g_time_mode, pos, fallback_utc, g_manual_hour);

    glClearColor(sun.sky_horizon_color.x, sun.sky_horizon_color.y, sun.sky_horizon_color.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (g_sky_prog != 0) {
        glDisable(GL_DEPTH_TEST);
        glUseProgram(g_sky_prog);
        glUniform3f(g_u_zenith, sun.sky_zenith_color.x, sun.sky_zenith_color.y, sun.sky_zenith_color.z);
        glUniform3f(g_u_horizon, sun.sky_horizon_color.x, sun.sky_horizon_color.y, sun.sky_horizon_color.z);
        glBindVertexArray(g_sky_vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        glEnable(GL_DEPTH_TEST);
    }
}

EMSCRIPTEN_KEEPALIVE
const char *ds_get_version(void) {
    return DS_VERSION_STR;
}

EMSCRIPTEN_KEEPALIVE
const char *ds_get_i18n(int lang, int str_id) {
    return ds_i18n_get((ds_lang_t)lang, (ds_str_id_t)str_id);
}

EMSCRIPTEN_KEEPALIVE
void ds_set_lang(int lang) {
    if (lang >= 0 && lang < DS_LANG_COUNT) {
        g_lang = (ds_lang_t)lang;
    }
}

EMSCRIPTEN_KEEPALIVE
int ds_get_lang(void) {
    return (int)g_lang;
}

EMSCRIPTEN_KEEPALIVE
const char *ds_get_changelog_title(int idx, int lang) {
    const ds_changelog_entry_t *e = ds_changelog_get((size_t)idx);
    if (e == nullptr || lang < 0 || lang >= DS_LANG_COUNT) return "";
    return e->title[lang];
}

EMSCRIPTEN_KEEPALIVE
const char *ds_get_changelog_body(int idx, int lang) {
    const ds_changelog_entry_t *e = ds_changelog_get((size_t)idx);
    if (e == nullptr || lang < 0 || lang >= DS_LANG_COUNT) return "";
    return e->body[lang];
}

int main(void) {
    ds_country_profile_init_de(&g_country);

    if (ds_gl_ctx_init(&g_gl, "#canvas") != DS_OK) {
        fprintf(stderr, "[DriveSim] WebGL2 initialization failed.\n");
        return 1;
    }

    g_sky_prog = ds_gl_compile_program(DS_SKY_VS, DS_SKY_FS);
    if (g_sky_prog != 0) {
        g_u_zenith = glGetUniformLocation(g_sky_prog, "u_zenith");
        g_u_horizon = glGetUniformLocation(g_sky_prog, "u_horizon");
        glGenVertexArrays(1, &g_sky_vao);
    }

    printf("[DriveSim %s] Ready (%s / %s, %zu license categories)\n",
           DS_VERSION_STR, g_country.iso, g_country.law_code, ds_license_cat_count());

    emscripten_set_main_loop(ds_frame, 0, true);
    return 0;
}

#else

int main(void) {
    printf("DriveSim %s native stub.\n", DS_VERSION_STR);
    return 0;
}

#endif /* __EMSCRIPTEN__ */
