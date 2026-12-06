/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Driving license category registry */

#ifndef DRIVESIM_RULES_LICENSE_CAT_H
#define DRIVESIM_RULES_LICENSE_CAT_H

#include "core/types.h"
#include "i18n/i18n.h"

typedef enum : uint8_t {
    DS_LIC_AM = 0, /* AM — Mopeds & light scooters */
    DS_LIC_A = 1, /* A1 / A2 / A — Motorcycles */
    DS_LIC_B = 2, /* B — Passenger cars up to 3.5 t */
    DS_LIC_BE = 3, /* BE — Passenger cars with heavy trailer */
    DS_LIC_C = 4, /* C1 / C — Trucks */
    DS_LIC_CE = 5, /* C1E / CE — Trucks with trailer */
    DS_LIC_D = 6, /* D1 / D — Buses */
    DS_LIC_DE = 7, /* D1E / DE — Buses with trailer */
    DS_LIC_LT = 8, /* L / T — Agricultural & forestry tractors */
    DS_LIC_COUNT = 9,
} ds_license_cat_id_t;

typedef struct {
    ds_license_cat_id_t id;
    const char *code;
    const char *short_label;
    bool available;
    bool has_trailer;
    uint32_t max_mass_kg;
    uint16_t max_speed_rural_kmh;
    uint16_t max_speed_motorway_kmh;
    const char *desc[DS_LANG_COUNT];
} ds_license_cat_t;

size_t ds_license_cat_count(void);
const ds_license_cat_t *ds_license_cat_get(ds_license_cat_id_t id);
const ds_license_cat_t *ds_license_cat_find_by_code(const char *code);

#endif /* DRIVESIM_RULES_LICENSE_CAT_H */
