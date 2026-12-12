/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Unit test runner */

#include "test_harness.h"
#include <stdio.h>

int g_tests_run = 0;
int g_tests_failed = 0;

int main(void) {
    test_geo_run();
    test_sun_run();
    test_i18n_run();
    test_dsmt_run();
    test_physics_run();
    test_stvo_run();
    test_env_run();
    test_v050_run();
    test_v060_run();
    test_v067_run();
    test_v070_run();
    test_v080_run();
    test_v081_run();

    printf("DriveSim C23 unit tests: %d assertions, %d failed\n", g_tests_run, g_tests_failed);
    return g_tests_failed == 0 ? 0 : 1;
}
