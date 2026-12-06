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

typedef struct {
    ds_lang_t lang;
    ds_time_mode_t time_mode;
    float manual_hour; /* 0.0 .. 24.0 */
    bool audio_enabled;
    ds_camera_mode_t camera_mode;
    char selected_vehicle[32];
} ds_settings_t;

void ds_settings_init_defaults(ds_settings_t *s);
size_t ds_settings_to_json(const ds_settings_t *s, char *buf, size_t cap);
void ds_settings_from_json(ds_settings_t *s, const char *json, size_t len);

#endif /* DRIVESIM_CORE_SETTINGS_H */
