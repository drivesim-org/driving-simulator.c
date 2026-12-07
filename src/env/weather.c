/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Dynamic weather, atmosphere, live WMO mapping & grip physics */

#include "env/weather.h"

#include <math.h>

uint8_t ds_weather_map_wmo_code(int wmo_code) {
    /* WMO Weather interpretation codes (WW) from Open-Meteo / DWD */
    if (wmo_code == 45 || wmo_code == 48) {
        return DS_WEATHER_FOG;
    }
    if ((wmo_code >= 71 && wmo_code <= 77) || wmo_code == 85 || wmo_code == 86) {
        return DS_WEATHER_SNOW;
    }
    if ((wmo_code >= 51 && wmo_code <= 67) || (wmo_code >= 80 && wmo_code <= 82) || wmo_code >= 95) {
        return DS_WEATHER_RAIN;
    }
    return DS_WEATHER_CLEAR;
}

static float default_temp_for_kind(uint8_t kind) {
    switch (kind) {
        case DS_WEATHER_FOG: return 7.0f;
        case DS_WEATHER_RAIN: return 11.0f;
        case DS_WEATHER_SNOW: return -1.5f;
        default: return 18.0f;
    }
}

void ds_weather_init(ds_weather_state_t *w) {
    if (w == nullptr) return;
    *w = (ds_weather_state_t){
        .mode = DS_WEATHER_CLEAR,
        .effective_kind = DS_WEATHER_CLEAR,
        .live_loaded = false,
        .live_wmo_code = 0,
        .temp_c = 18.0f,
        .wind_kmh = 8.0f,
        .wetness = 0.0f,
        .snow_cover = 0.0f,
        .fog_density = 0.0019f,
        .precip_intensity = 0.0f,
        .precip_is_snow = false,
        .surface_grip = 1.0f,
        .headlights_required = false,
        .wiper_phase = 0.0f,
        .wiper_angle_rad = 0.0f,
        .precip_clock = 0.0f,
    };
}

void ds_weather_set_mode(ds_weather_state_t *w, ds_weather_mode_t mode) {
    if (w == nullptr) return;
    if (mode >= DS_WEATHER_MODE_COUNT) mode = DS_WEATHER_CLEAR;
    w->mode = mode;
    if (mode == DS_WEATHER_LIVE) {
        w->effective_kind = w->live_loaded ? ds_weather_map_wmo_code(w->live_wmo_code) : DS_WEATHER_CLEAR;
    } else {
        w->effective_kind = (uint8_t)mode;
        w->temp_c = default_temp_for_kind(w->effective_kind);
    }
}

void ds_weather_set_live_wmo(ds_weather_state_t *w, int wmo_code, float temp_c, float wind_kmh) {
    if (w == nullptr) return;
    w->live_loaded = true;
    w->live_wmo_code = wmo_code;
    w->temp_c = ds_clampf(temp_c, -40.0f, 55.0f);
    w->wind_kmh = ds_clampf(wind_kmh, 0.0f, 160.0f);
    if (w->mode == DS_WEATHER_LIVE) {
        w->effective_kind = ds_weather_map_wmo_code(wmo_code);
    }
}

void ds_weather_step(ds_weather_state_t *w, float sun_elev_deg, float dt) {
    if (w == nullptr) return;
    dt = ds_clampf(dt, 0.0f, 0.1f);

    uint8_t kind = (w->mode == DS_WEATHER_LIVE)
        ? (w->live_loaded ? ds_weather_map_wmo_code(w->live_wmo_code) : DS_WEATHER_CLEAR)
        : (uint8_t)w->mode;
    w->effective_kind = kind;

    float t_wet = 0.0f;
    float t_snow = 0.0f;
    float t_fog = 0.0019f;
    float t_precip = 0.0f;
    float t_grip = 1.0f;
    bool snow_precip = false;

    switch (kind) {
        case DS_WEATHER_FOG:
            t_wet = 0.25f;
            t_fog = 0.0175f;
            t_grip = 0.92f;
            break;
        case DS_WEATHER_RAIN:
            t_wet = 1.0f;
            t_fog = 0.0068f;
            t_precip = 1.0f;
            t_grip = 0.72f;
            break;
        case DS_WEATHER_SNOW:
            t_wet = 0.30f;
            t_snow = 1.0f;
            t_fog = 0.0095f;
            t_precip = 0.90f;
            t_grip = 0.46f;
            snow_precip = true;
            break;
        default:
            break;
    }

    float blend = ds_clampf(dt * 2.2f, 0.0f, 1.0f);
    w->wetness = ds_lerpf(w->wetness, t_wet, blend);
    w->snow_cover = ds_lerpf(w->snow_cover, t_snow, blend);
    w->fog_density = ds_lerpf(w->fog_density, t_fog, blend);
    w->precip_intensity = ds_lerpf(w->precip_intensity, t_precip, blend);
    w->surface_grip = ds_lerpf(w->surface_grip, t_grip, blend);
    w->precip_is_snow = snow_precip;

    /* StVO § 17 Abs. 1 & 3: Headlights mandatory during darkness/dusk, fog, rain, or snow. */
    w->headlights_required = (kind == DS_WEATHER_FOG || kind == DS_WEATHER_RAIN || kind == DS_WEATHER_SNOW || sun_elev_deg < 6.0f);

    w->precip_clock += dt;
    if (w->precip_clock > 10000.0f) w->precip_clock -= 10000.0f;

    if (w->precip_intensity > 0.15f) {
        float speed = snow_precip ? 2.4f : 4.2f;
        w->wiper_phase += dt * speed;
        w->wiper_angle_rad = sinf(w->wiper_phase) * 0.72f;
    } else {
        w->wiper_angle_rad = ds_lerpf(w->wiper_angle_rad, -0.72f, ds_clampf(dt * 4.5f, 0.0f, 1.0f));
    }
}

void ds_weather_modulate_sun(const ds_weather_state_t *w, ds_sun_state_t *sun) {
    if (w == nullptr || sun == nullptr) return;

    float overcast = 0.0f;
    ds_vec3_t haze_zenith = {0.58f, 0.64f, 0.71f};
    ds_vec3_t haze_horizon = {0.72f, 0.76f, 0.80f};

    if (w->effective_kind == DS_WEATHER_FOG) {
        overcast = 0.82f;
        haze_zenith = (ds_vec3_t){0.74f, 0.78f, 0.82f};
        haze_horizon = (ds_vec3_t){0.83f, 0.86f, 0.89f};
    } else if (w->effective_kind == DS_WEATHER_RAIN) {
        overcast = 0.72f * fmaxf(0.3f, w->wetness);
        haze_zenith = (ds_vec3_t){0.36f, 0.43f, 0.52f};
        haze_horizon = (ds_vec3_t){0.55f, 0.60f, 0.66f};
    } else if (w->effective_kind == DS_WEATHER_SNOW) {
        overcast = 0.78f * fmaxf(0.3f, w->snow_cover);
        haze_zenith = (ds_vec3_t){0.66f, 0.72f, 0.79f};
        haze_horizon = (ds_vec3_t){0.82f, 0.86f, 0.91f};
    }

    if (overcast <= 0.001f) return;

    /* Preserve darkness at night while tinting overcast sky cleanly during day/dusk. */
    float dl = ds_clampf(sun->daylight_factor, 0.08f, 1.0f);
    haze_zenith = ds_vec3_scale(haze_zenith, dl);
    haze_horizon = ds_vec3_scale(haze_horizon, dl);

    sun->sky_zenith_color = ds_vec3_lerp(sun->sky_zenith_color, haze_zenith, overcast);
    sun->sky_horizon_color = ds_vec3_lerp(sun->sky_horizon_color, haze_horizon, overcast);
    sun->sun_color = ds_vec3_scale(sun->sun_color, 1.0f - overcast * 0.55f);
    sun->ambient_color = ds_vec3_lerp(sun->ambient_color, ds_vec3_scale(haze_horizon, 0.82f), overcast * 0.65f);
}
