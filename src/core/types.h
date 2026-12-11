/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Core C23 types and constants */

#ifndef DRIVESIM_CORE_TYPES_H
#define DRIVESIM_CORE_TYPES_H

#include <stddef.h>
#include <stdint.h>

#define DS_VERSION_MAJOR 0
#define DS_VERSION_MINOR 6
#define DS_VERSION_PATCH 7
#define DS_VERSION_STR "0.6.7"

#define DS_PI 3.14159265358979323846
#define DS_PI_F 3.14159265358979323846f
#define DS_DEG2RAD (DS_PI / 180.0)
#define DS_RAD2DEG (180.0 / DS_PI)
#define DS_DEG2RAD_F (DS_PI_F / 180.0f)
#define DS_RAD2DEG_F (180.0f / DS_PI_F)

#define DS_ARRAY_LEN(arr) (sizeof(arr) / sizeof((arr)[0]))

typedef enum : uint8_t {
    DS_OK = 0,
    DS_ERR_INVALID_ARG = 1,
    DS_ERR_OUT_OF_MEMORY = 2,
    DS_ERR_FORMAT = 3,
    DS_ERR_NOT_FOUND = 4,
    DS_ERR_IO = 5,
    DS_ERR_UNSUPPORTED = 6,
} ds_result_t;

#endif /* DRIVESIM_CORE_TYPES_H */
