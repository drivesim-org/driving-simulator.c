/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Persistent player settings (synced to localStorage) */

#ifndef DRIVESIM_CORE_SETTINGS_H
#define DRIVESIM_CORE_SETTINGS_H

#include "core/sun.h"
#include "core/types.h"
#include "i18n/i18n.h"

typedef enum : uint8_t {
    DS_CAM_CHASE = 0, /* Third-person default */
    DS_CAM_HOOD = 1,
    DS_CAM_COCKPIT = 2,
    DS_CAM_COUNT = 3,
} ds_camera_mode_t;

typedef enum : uint8_t {
    DS_TRANS_AUTO = 0,          /* Automatic transmission (default) */
    DS_TRANS_MANUAL = 1,        /* Manual transmission with full manual clutch, stall & hill rollback */
    DS_TRANS_MANUAL_ASSIST = 2, /* Manual gear shifts with auto-clutch assist (never stalls) */
    DS_TRANS_CVT = 3,           /* Continuously variable transmission (variator / stepless CVT) */
    DS_TRANS_COUNT = 4,
} ds_transmission_t;

typedef enum : uint8_t {
    DS_BUS_CITY = 0,      /* Urban low-floor city bus gearing & speed governor */
    DS_BUS_INTERCITY = 1, /* Intercity / regional coach gearing & Tempo-100 Autobahn cap */
} ds_bus_type_t;

typedef enum : uint8_t {
    DS_GFX_LOW = 0,
    DS_GFX_MEDIUM = 1,
    DS_GFX_HIGH = 2,
} ds_gfx_quality_t;

typedef struct {
    ds_lang_t lang;
    ds_time_mode_t time_mode;
    float manual_hour; /* 0.0 .. 24.0 */
    bool audio_enabled;
    ds_camera_mode_t camera_mode;
    char selected_vehicle[32];

    /* v0.2.0 / v0.6.6 driving, gearbox & vehicle tuning parameters */
    ds_transmission_t transmission;
    uint16_t engine_power_pct; /* 50 .. 200 (global fine multiplier, default 100) */
    uint16_t engine_power_ps;  /* 0 = vehicle default, or explicit horsepower in PS (e.g. 60..540) */
    bool truck_loaded;         /* Category C/CE payload state: false=empty, true=loaded */
    ds_bus_type_t bus_type;    /* Category D/DE variant: city vs intercity coach */

    /* v0.2.0 graphics & satellite layer */
    ds_gfx_quality_t gfx_quality; /* Controls draw distance, tree density & shadow resolution */
    bool shadows_enabled;
    bool antialias_enabled;
    bool satellite_layer; /* Open Hesse DOP20 orthophoto ground layer */

    /* v0.2.0 mirrors, cockpit & seat/FOV (F2 / F4) */
    bool virtual_mirrors; /* F2 virtual mirrors on screen */
    bool smart_cockpit_look; /* Auto glance into steering/blinker direction */
    float cockpit_opacity; /* 0.25 .. 1.0 */
    float seat_x; /* -0.25 .. +0.25 m */
    float seat_y; /* -0.20 .. +0.25 m */
    float seat_z; /* -0.30 .. +0.30 m */
    float cockpit_fov; /* 50 .. 90 deg */

    /* v0.2.0 / v0.6.4 POI & Route Advisor */
    uint16_t poi_filter_mask; /* 10-bit mask: bits 0..8 ds_poi_cat_t + bit 9 Public Transit Stops */
    bool poi_3d_markers;
    bool voice_guidance;

    /* v0.3.0 AI traffic, pedestrians & live StVO driving instructor */
    uint8_t traffic_density; /* 0 = Off, 1 = Low, 2 = Normal (default), 3 = Heavy */
    bool stvo_instructor; /* Live StVO violation alerts & coaching */

    /* v0.4.0 Dynamic weather, RSA 21 roadworks & public transit */
    uint8_t weather_mode; /* 0=Clear, 1=Fog, 2=Rain, 3=Snow, 4=Live Weather */
    bool roadworks_enabled; /* German RSA 21 Baustellen */
    bool transit_enabled; /* NVV City Bus & KVG Tram */

    /* v0.6.4 Mobile HUD & semi-transparent touch controls */
    float controls_opacity; /* 0.20 .. 1.0 (default 0.55) */
} ds_settings_t;

void ds_settings_init_defaults(ds_settings_t *s);
size_t ds_settings_to_json(const ds_settings_t *s, char *buf, size_t cap);
void ds_settings_from_json(ds_settings_t *s, const char *json, size_t len);

#endif /* DRIVESIM_CORE_SETTINGS_H */
