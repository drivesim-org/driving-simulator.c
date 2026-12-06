/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Astronomical solar position and sky lighting */

#ifndef DRIVESIM_CORE_SUN_H
#define DRIVESIM_CORE_SUN_H

#include "core/geo.h"
#include "core/math3d.h"
#include "core/types.h"

typedef enum : uint8_t {
    DS_TIME_DAYTIME_DEFAULT = 0, /* Always comfortable midday lighting (default) */
    DS_TIME_REAL_ASTRONOMICAL = 1, /* Real solar position by (lat, lon, UTC date/time) */
    DS_TIME_MANUAL_SLIDER = 2, /* User-chosen hour of day (0.0 .. 24.0) */
} ds_time_mode_t;

typedef struct {
    int year;
    int month; /* 1..12 */
    int day; /* 1..31 */
    double hour_utc; /* 0.0..24.0 */
} ds_utc_datetime_t;

typedef struct {
    float elevation_deg; /* -90..+90 */
    float azimuth_deg; /* 0=North, 90=East, 180=South, 270=West */
    ds_vec3_t direction; /* Normalized vector pointing toward the sun (+X East, +Y Up, -Z North) */
    ds_vec3_t sun_color;
    ds_vec3_t ambient_color;
    ds_vec3_t sky_zenith_color;
    ds_vec3_t sky_horizon_color;
    float daylight_factor; /* 0.0 (night) .. 1.0 (full daylight) */
} ds_sun_state_t;

ds_sun_state_t ds_sun_compute_astronomical(ds_latlon_t pos, ds_utc_datetime_t utc);
ds_sun_state_t ds_sun_compute(ds_time_mode_t mode, ds_latlon_t pos, ds_utc_datetime_t utc, float manual_local_hour);

#endif /* DRIVESIM_CORE_SUN_H */
