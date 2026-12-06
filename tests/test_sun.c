/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Astronomical solar position tests */

#include "core/sun.h"
#include "test_harness.h"

void test_sun_run(void) {
    ds_latlon_t baunatal = {DS_BAUNATAL_DEFAULT_LAT, DS_BAUNATAL_DEFAULT_LON};

    /* Summer solstice solar noon at ~51.26N is ~62.2 degrees elevation, due South (~180 deg). */
    ds_utc_datetime_t summer_noon_utc = {2026, 6, 21, 11.4};
    ds_sun_state_t noon = ds_sun_compute_astronomical(baunatal, summer_noon_utc);
    DS_CHECK(noon.elevation_deg > 58.0f && noon.elevation_deg < 66.0f);
    DS_CHECK(noon.azimuth_deg > 165.0f && noon.azimuth_deg < 195.0f);
    DS_CHECK(noon.daylight_factor > 0.99f);

    /* Winter midnight in Germany must be well below horizon. */
    ds_utc_datetime_t winter_night_utc = {2026, 12, 21, 23.0};
    ds_sun_state_t midnight = ds_sun_compute_astronomical(baunatal, winter_night_utc);
    DS_CHECK(midnight.elevation_deg < -45.0f);
    DS_CHECK_NEAR(midnight.daylight_factor, 0.0f, 1e-4f);

    /* Daytime default must always produce bright daylight regardless of real UTC clock. */
    ds_sun_state_t def_sun = ds_sun_compute(DS_TIME_DAYTIME_DEFAULT, baunatal, winter_night_utc, 0.0f);
    DS_CHECK(def_sun.elevation_deg > 50.0f);
    DS_CHECK(def_sun.daylight_factor > 0.99f);

    /* Manual slider at 01:00 is dark, at 13:00 is bright. */
    ds_sun_state_t manual_night = ds_sun_compute(DS_TIME_MANUAL_SLIDER, baunatal, summer_noon_utc, 1.0f);
    ds_sun_state_t manual_day = ds_sun_compute(DS_TIME_MANUAL_SLIDER, baunatal, winter_night_utc, 13.0f);
    DS_CHECK(manual_night.daylight_factor < 0.05f);
    DS_CHECK(manual_day.daylight_factor > 0.95f);
}
