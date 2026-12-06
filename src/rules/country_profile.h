/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Modular country traffic rule profile (CountryRuleProfile) */

#ifndef DRIVESIM_RULES_COUNTRY_PROFILE_H
#define DRIVESIM_RULES_COUNTRY_PROFILE_H

#include "core/math3d.h"
#include "core/types.h"

typedef enum : uint8_t {
    DS_DRIVE_RIGHT = 0,
    DS_DRIVE_LEFT = 1,
} ds_drive_side_t;

typedef enum : uint8_t {
    DS_SPEED_KMH = 0,
    DS_SPEED_MPH = 1,
} ds_speed_unit_t;

typedef struct {
    char iso[4]; /* ISO 3166-1 alpha-2, e.g. "DE", "FI", "RU", "PL", "BR" */
    char name[32];
    char law_code[24]; /* e.g. "StVO", "Tieliikennelaki", "PDD RF", "PoRD", "CTB" */
    char law_base_url[128];
    char signs_dir[64];

    ds_drive_side_t drive_side;
    ds_speed_unit_t speed_unit;

    uint16_t limit_living_street_kmh;
    uint16_t limit_urban_kmh;
    uint16_t limit_rural_kmh;
    uint16_t limit_motorway_kmh;

    bool signal_has_red_yellow;
    bool signal_has_blinking_green;
    float signal_green_s;
    float signal_yellow_s;
    float signal_all_red_s;
    float signal_red_yellow_s;

    ds_vec3_t center_line_color;
    ds_vec3_t edge_line_color;
    ds_vec3_t crossing_color;
    ds_vec3_t workzone_color;
    float default_lane_width_m;
} ds_country_profile_t;

void ds_country_profile_init_de(ds_country_profile_t *out);
ds_result_t ds_country_profile_parse_json(const char *json, size_t len, ds_country_profile_t *out);

#endif /* DRIVESIM_RULES_COUNTRY_PROFILE_H */
