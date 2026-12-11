/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Astronomical solar position and sky lighting */

#include "core/sun.h"
#include "render/city_style.h"
#include <math.h>

static double ds_julian_day(ds_utc_datetime_t utc) {
    int y = utc.year;
    int m = utc.month;
    if (m <= 2) {
        y -= 1;
        m += 12;
    }
    int a = y / 100;
    int b = 2 - a + (a / 4);
    double jd = floor(365.25 * (double)(y + 4716)) +
                floor(30.6001 * (double)(m + 1)) +
                (double)utc.day + (utc.hour_utc / 24.0) + (double)b - 1524.5;
    return jd;
}

static ds_sun_state_t ds_sun_fill_lighting(float elev_deg, float azim_deg) {
    float el = elev_deg * DS_DEG2RAD_F;
    float az = azim_deg * DS_DEG2RAD_F;

    /* +X = East, +Y = Up, -Z = North */
    ds_vec3_t dir = {
        .x = cosf(el) * sinf(az),
        .y = sinf(el),
        .z = -cosf(el) * cosf(az),
    };
    dir = ds_vec3_norm(dir);

    float day = ds_clampf((elev_deg + 4.0f) / 18.0f, 0.0f, 1.0f);
    float twilight = ds_clampf(1.0f - fabsf(elev_deg - 2.0f) / 12.0f, 0.0f, 1.0f);
    const ds_city_style_t *style = ds_city_style_active();

    /* Natural North European daylight from active city style preset (German City Style). */
    ds_vec3_t night_zenith = {0.03f, 0.05f, 0.12f};
    ds_vec3_t day_zenith = style->day_sky_zenith;
    ds_vec3_t sky_zenith = ds_vec3_lerp(night_zenith, day_zenith, day);

    ds_vec3_t night_horizon = {0.07f, 0.10f, 0.19f};
    ds_vec3_t day_horizon = style->day_sky_horizon;
    ds_vec3_t dusk_horizon = {0.94f, 0.57f, 0.32f};
    ds_vec3_t sky_horizon = ds_vec3_lerp(night_horizon, day_horizon, day);
    sky_horizon = ds_vec3_lerp(sky_horizon, dusk_horizon, twilight * 0.65f);

    ds_vec3_t night_sun = {0.14f, 0.18f, 0.28f};
    ds_vec3_t day_sun = style->day_sun_color;
    ds_vec3_t dusk_sun = {1.00f, 0.65f, 0.36f};
    ds_vec3_t sun_col = ds_vec3_lerp(night_sun, day_sun, day);
    sun_col = ds_vec3_lerp(sun_col, dusk_sun, twilight * 0.55f);

    ds_vec3_t night_amb = {0.11f, 0.14f, 0.22f};
    ds_vec3_t day_amb = ds_vec3_lerp(style->day_ambient_ground, style->day_ambient_sky, 0.55f);
    ds_vec3_t amb_col = ds_vec3_lerp(night_amb, day_amb, day);

    return (ds_sun_state_t){
        .elevation_deg = elev_deg,
        .azimuth_deg = azim_deg,
        .direction = dir,
        .sun_color = sun_col,
        .ambient_color = amb_col,
        .sky_zenith_color = sky_zenith,
        .sky_horizon_color = sky_horizon,
        .daylight_factor = day,
    };
}

ds_sun_state_t ds_sun_compute_astronomical(ds_latlon_t pos, ds_utc_datetime_t utc) {
    /* NOAA compact solar position formulas (accurate to ~0.01 deg). */
    double jd = ds_julian_day(utc);
    double n = jd - 2451545.0;

    double mean_lon = fmod(280.460 + 0.9856474 * n, 360.0);
    if (mean_lon < 0.0) mean_lon += 360.0;

    double mean_anom = fmod(357.528 + 0.9856003 * n, 360.0);
    if (mean_anom < 0.0) mean_anom += 360.0;
    double g = mean_anom * DS_DEG2RAD;

    double eclip_lon = mean_lon + 1.915 * sin(g) + 0.020 * sin(2.0 * g);
    double obliquity = (23.439 - 0.0000004 * n) * DS_DEG2RAD;
    double lam = eclip_lon * DS_DEG2RAD;

    double sin_dec = sin(obliquity) * sin(lam);
    double dec = asin(ds_clampd(sin_dec, -1.0, 1.0));
    double ra = atan2(cos(obliquity) * sin(lam), cos(lam));

    /* Greenwich Mean Sidereal Time in degrees -> local hour angle. */
    double gmst_deg = fmod(280.46061837 + 360.98564736629 * n, 360.0);
    if (gmst_deg < 0.0) gmst_deg += 360.0;
    double lst_rad = (gmst_deg + pos.lon) * DS_DEG2RAD;
    double ha = lst_rad - ra;

    double lat_rad = pos.lat * DS_DEG2RAD;
    double sin_el = sin(lat_rad) * sin(dec) + cos(lat_rad) * cos(dec) * cos(ha);
    double el_rad = asin(ds_clampd(sin_el, -1.0, 1.0));

    double y = -sin(ha) * cos(dec);
    double x = sin(dec) * cos(lat_rad) - cos(dec) * sin(lat_rad) * cos(ha);
    double az_deg = fmod(atan2(y, x) * DS_RAD2DEG + 360.0, 360.0);

    return ds_sun_fill_lighting((float)(el_rad * DS_RAD2DEG), (float)az_deg);
}

ds_sun_state_t ds_sun_compute(ds_time_mode_t mode, ds_latlon_t pos, ds_utc_datetime_t utc, float manual_local_hour) {
    if (mode == DS_TIME_DAYTIME_DEFAULT) {
        /* Summer daytime default (~11:30 local solar time in June). */
        ds_utc_datetime_t summer_noon = {
            .year = 2026,
            .month = 6,
            .day = 21,
            .hour_utc = fmod(11.5 - (pos.lon / 15.0) + 24.0, 24.0),
        };
        return ds_sun_compute_astronomical(pos, summer_noon);
    }

    if (mode == DS_TIME_MANUAL_SLIDER) {
        /* Fixed summer season in v0.1.0, driven by the manual hour slider (0..24 local solar time). */
        double h = fmod((double)manual_local_hour - (pos.lon / 15.0) + 48.0, 24.0);
        ds_utc_datetime_t summer_custom = {
            .year = 2026,
            .month = 6,
            .day = 21,
            .hour_utc = h,
        };
        return ds_sun_compute_astronomical(pos, summer_custom);
    }

    return ds_sun_compute_astronomical(pos, utc);
}
