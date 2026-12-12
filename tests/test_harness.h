/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Lightweight C23 unit test harness */

#ifndef DRIVESIM_TESTS_HARNESS_H
#define DRIVESIM_TESTS_HARNESS_H

#include <math.h>
#include <stdio.h>

extern int g_tests_run;
extern int g_tests_failed;

#define DS_CHECK(cond) do { \
    g_tests_run++; \
    if (!(cond)) { \
        fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond); \
        g_tests_failed++; \
    } \
} while (0)

#define DS_CHECK_NEAR(a, b, eps) do { \
    double _va = (double)(a); \
    double _vb = (double)(b); \
    g_tests_run++; \
    if (fabs(_va - _vb) > (double)(eps)) { \
        fprintf(stderr, "FAIL [%s:%d]: |%.6f - %.6f| > %.6f\n", __FILE__, __LINE__, _va, _vb, (double)(eps)); \
        g_tests_failed++; \
    } \
} while (0)

void test_geo_run(void);
void test_sun_run(void);
void test_i18n_run(void);
void test_dsmt_run(void);
void test_physics_run(void);
void test_stvo_run(void);
void test_env_run(void);
void test_v050_run(void);
void test_v060_run(void);
void test_v067_run(void);
void test_v070_run(void);
void test_v080_run(void);
void test_v081_run(void);

#endif /* DRIVESIM_TESTS_HARNESS_H */
