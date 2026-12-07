/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Dynamic weather, atmosphere, live WMO mapping & grip physics */

#ifndef DRIVESIM_ENV_WEATHER_H
#define DRIVESIM_ENV_WEATHER_H

#include "core/sun.h"
#include "core/types.h"

typedef enum : uint8_t {
    DS_WEATHER_CLEAR = 0,
    DS_WEATHER_FOG = 1,
    DS_WEATHER_RAIN = 2,
    DS_WEATHER_SNOW = 3,
    DS_WEATHER_LIVE = 4,
    DS_WEATHER_MODE_COUNT = 5,
} ds_weather_mode_t;

typedef struct {
    ds_weather_mode_t mode;
    uint8_t effective_kind; /* Resolved 0=Clear, 1=Fog, 2=Rain, 3=Snow */
    bool live_loaded;
    int live_wmo_code;
    float temp_c;
    float wind_kmh;

    /* Smoothly interpolated atmosphere & surface physics parameters */
    float wetness; /* 0..1 wet reflective asphalt */
    float snow_cover; /* 0..1 snow dusting on terrain/roofs/trees */
    float fog_density; /* Exponential fog factor passed to WebGL2 shaders */
    float precip_intensity; /* 0..1 falling rain/snow density */
    bool precip_is_snow;
    float surface_grip; /* 0.45..1.00 tire friction factor */
    bool headlights_required; /* True in fog/rain/snow or darkness (StVO § 17) */
    float wiper_phase; /* Continuous animation clock */
    float wiper_angle_rad; /* Cockpit windshield wiper sweep angle */
    float precip_clock; /* Animation timer for 3D rain/snow particles */
} ds_weather_state_t;

void ds_weather_init(ds_weather_state_t *w);
void ds_weather_set_mode(ds_weather_state_t *w, ds_weather_mode_t mode);
void ds_weather_set_live_wmo(ds_weather_state_t *w, int wmo_code, float temp_c, float wind_kmh);
uint8_t ds_weather_map_wmo_code(int wmo_code);
void ds_weather_step(ds_weather_state_t *w, float sun_elev_deg, float dt);
void ds_weather_modulate_sun(const ds_weather_state_t *w, ds_sun_state_t *sun);

#endif /* DRIVESIM_ENV_WEATHER_H */
