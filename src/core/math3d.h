/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — 3D linear algebra utilities (pure C23) */

#ifndef DRIVESIM_CORE_MATH3D_H
#define DRIVESIM_CORE_MATH3D_H

#include "core/types.h"
#include <math.h>

typedef struct {
    float x;
    float y;
} ds_vec2_t;

typedef struct {
    float x;
    float y;
    float z;
} ds_vec3_t;

typedef struct {
    float x;
    float y;
    float z;
    float w;
} ds_vec4_t;

/* Column-major 4x4 matrix matching OpenGL / WebGL2 conventions. */
typedef struct {
    float m[16];
} ds_mat4_t;

typedef struct {
    float min_x;
    float min_z;
    float max_x;
    float max_z;
} ds_aabb2_t;

static inline float ds_clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline double ds_clampd(double v, double lo, double hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline float ds_lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

static inline ds_vec3_t ds_vec3_add(ds_vec3_t a, ds_vec3_t b) {
    return (ds_vec3_t){a.x + b.x, a.y + b.y, a.z + b.z};
}

static inline ds_vec3_t ds_vec3_sub(ds_vec3_t a, ds_vec3_t b) {
    return (ds_vec3_t){a.x - b.x, a.y - b.y, a.z - b.z};
}

static inline ds_vec3_t ds_vec3_scale(ds_vec3_t v, float s) {
    return (ds_vec3_t){v.x * s, v.y * s, v.z * s};
}

static inline float ds_vec3_dot(ds_vec3_t a, ds_vec3_t b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline ds_vec3_t ds_vec3_cross(ds_vec3_t a, ds_vec3_t b) {
    return (ds_vec3_t){
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

static inline float ds_vec3_len(ds_vec3_t v) {
    return sqrtf(ds_vec3_dot(v, v));
}

static inline ds_vec3_t ds_vec3_norm(ds_vec3_t v) {
    float len = ds_vec3_len(v);
    if (len < 1e-6f) return (ds_vec3_t){0.0f, 0.0f, 0.0f};
    return ds_vec3_scale(v, 1.0f / len);
}

static inline ds_vec3_t ds_vec3_lerp(ds_vec3_t a, ds_vec3_t b, float t) {
    return (ds_vec3_t){
        ds_lerpf(a.x, b.x, t),
        ds_lerpf(a.y, b.y, t),
        ds_lerpf(a.z, b.z, t),
    };
}

static inline ds_mat4_t ds_mat4_identity(void) {
    ds_mat4_t r = {};
    r.m[0] = 1.0f;
    r.m[5] = 1.0f;
    r.m[10] = 1.0f;
    r.m[15] = 1.0f;
    return r;
}

static inline ds_mat4_t ds_mat4_mul(ds_mat4_t a, ds_mat4_t b) {
    ds_mat4_t r = {};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            r.m[col * 4 + row] =
                a.m[0 * 4 + row] * b.m[col * 4 + 0] +
                a.m[1 * 4 + row] * b.m[col * 4 + 1] +
                a.m[2 * 4 + row] * b.m[col * 4 + 2] +
                a.m[3 * 4 + row] * b.m[col * 4 + 3];
        }
    }
    return r;
}

static inline ds_mat4_t ds_mat4_translate(ds_vec3_t t) {
    ds_mat4_t r = ds_mat4_identity();
    r.m[12] = t.x;
    r.m[13] = t.y;
    r.m[14] = t.z;
    return r;
}

static inline ds_mat4_t ds_mat4_scale(ds_vec3_t s) {
    ds_mat4_t r = {};
    r.m[0] = s.x;
    r.m[5] = s.y;
    r.m[10] = s.z;
    r.m[15] = 1.0f;
    return r;
}

static inline ds_mat4_t ds_mat4_rotate_y(float rad) {
    ds_mat4_t r = ds_mat4_identity();
    float c = cosf(rad);
    float s = sinf(rad);
    r.m[0] = c;
    r.m[2] = -s;
    r.m[8] = s;
    r.m[10] = c;
    return r;
}

static inline ds_mat4_t ds_mat4_rotate_x(float rad) {
    ds_mat4_t r = ds_mat4_identity();
    float c = cosf(rad);
    float s = sinf(rad);
    r.m[5] = c;
    r.m[6] = s;
    r.m[9] = -s;
    r.m[10] = c;
    return r;
}

static inline ds_mat4_t ds_mat4_rotate_z(float rad) {
    ds_mat4_t r = ds_mat4_identity();
    float c = cosf(rad);
    float s = sinf(rad);
    r.m[0] = c;
    r.m[1] = s;
    r.m[4] = -s;
    r.m[5] = c;
    return r;
}

static inline ds_mat4_t ds_mat4_perspective(float fov_y_rad, float aspect, float near_z, float far_z) {
    ds_mat4_t r = {};
    float f = 1.0f / tanf(fov_y_rad * 0.5f);
    float nf = 1.0f / (near_z - far_z);
    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = (far_z + near_z) * nf;
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * far_z * near_z) * nf;
    return r;
}

static inline ds_mat4_t ds_mat4_look_at(ds_vec3_t eye, ds_vec3_t target, ds_vec3_t up) {
    ds_vec3_t f = ds_vec3_norm(ds_vec3_sub(target, eye));
    ds_vec3_t s = ds_vec3_norm(ds_vec3_cross(f, up));
    ds_vec3_t u = ds_vec3_cross(s, f);

    ds_mat4_t r = ds_mat4_identity();
    r.m[0] = s.x;
    r.m[4] = s.y;
    r.m[8] = s.z;

    r.m[1] = u.x;
    r.m[5] = u.y;
    r.m[9] = u.z;

    r.m[2] = -f.x;
    r.m[6] = -f.y;
    r.m[10] = -f.z;

    r.m[12] = -ds_vec3_dot(s, eye);
    r.m[13] = -ds_vec3_dot(u, eye);
    r.m[14] = ds_vec3_dot(f, eye);
    return r;
}

static inline ds_mat4_t ds_mat4_ortho(float l, float r_val, float b, float t, float n, float f) {
    ds_mat4_t m = ds_mat4_identity();
    m.m[0] = 2.0f / (r_val - l);
    m.m[5] = 2.0f / (t - b);
    m.m[10] = -2.0f / (f - n);
    m.m[12] = -(r_val + l) / (r_val - l);
    m.m[13] = -(t + b) / (t - b);
    m.m[14] = -(f + n) / (f - n);
    return m;
}

static inline float ds_wrap_angle(float rad) {
    while (rad > DS_PI_F) rad -= 2.0f * DS_PI_F;
    while (rad < -DS_PI_F) rad += 2.0f * DS_PI_F;
    return rad;
}

#endif /* DRIVESIM_CORE_MATH3D_H */
