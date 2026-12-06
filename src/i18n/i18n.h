/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — 5-language localization engine (EN, DE, RU, ES, FR) */

#ifndef DRIVESIM_I18N_H
#define DRIVESIM_I18N_H

#include "core/types.h"

typedef enum : uint8_t {
    DS_LANG_EN = 0,
    DS_LANG_DE = 1,
    DS_LANG_RU = 2,
    DS_LANG_ES = 3,
    DS_LANG_FR = 4,
    DS_LANG_COUNT = 5,
} ds_lang_t;

typedef enum : uint16_t {
    DS_STR_APP_TITLE = 0,
    DS_STR_SUBTITLE,
    DS_STR_SELECT_CATEGORY,
    DS_STR_SELECT_VEHICLE,
    DS_STR_COMING_SOON,
    DS_STR_START_DRIVING,
    DS_STR_BACK,
    DS_STR_SETTINGS,
    DS_STR_WHATS_NEW,
    DS_STR_CLOSE,
    DS_STR_LANGUAGE,
    DS_STR_TIME_MODE,
    DS_STR_TIME_DAYTIME,
    DS_STR_TIME_REAL,
    DS_STR_TIME_MANUAL,
    DS_STR_TIME_HOUR,
    DS_STR_AUDIO_ENABLED,
    DS_STR_CAMERA_MODE,
    DS_STR_CAM_CHASE,
    DS_STR_CAM_HOOD,
    DS_STR_CAM_COCKPIT,
    DS_STR_GPS_LOCATING,
    DS_STR_GPS_FALLBACK_NOTICE,
    DS_STR_GPS_SNAPPED_NOTICE,
    DS_STR_EXIT_CONFIRM_TITLE,
    DS_STR_EXIT_CONFIRM_BODY,
    DS_STR_CONTINUE,
    DS_STR_EXIT,
    DS_STR_HANDBRAKE,
    DS_STR_CRUISE_CONTROL,
    DS_STR_SPEED_UNIT_KMH,
    DS_STR_COUNTRY_ACTIVE,
    DS_STR_TRANSMISSION_AUTO,
    DS_STR_CONTROLS_HINT,
    DS_STR_LICENSE_NOTICE,
    DS_STR_CURRENT_VERSION,
    DS_STR_OPEN_LATEST,
    DS_STR_ARCHIVE_BANNER,
    DS_STR_VERSION_HISTORY,
    DS_STR_MAP_OVERVIEW,
    DS_STR_COUNT,
} ds_str_id_t;

const char *ds_lang_code(ds_lang_t lang);
const char *ds_lang_native_name(ds_lang_t lang);
ds_lang_t ds_lang_from_code(const char *code);

const char *ds_i18n_get(ds_lang_t lang, ds_str_id_t id);

#endif /* DRIVESIM_I18N_H */
