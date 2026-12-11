/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Reusable city visual style presets (default: "German City Style") */

#ifndef DRIVESIM_RENDER_CITY_STYLE_H
#define DRIVESIM_RENDER_CITY_STYLE_H

#include "core/math3d.h"
#include "core/types.h"

/* Architectural building material/function categories encoded in ds_dsmt_bldg_t.bldg_type */
typedef enum : uint8_t {
    DS_BLDG_RESIDENTIAL_PLASTER = 1, /* Warm Hessian Putz plaster + Kippfenster + Haustuer */
    DS_BLDG_COMMERCIAL = 2,          /* Town-center mixed-use: Schaufenster ground floor + upper floors */
    DS_BLDG_CIVIC = 3,               /* Rathaus, school, Kulturhalle: rhythmic pilasters & tall glazing */
    DS_BLDG_INDUSTRIAL = 4,          /* Warehouse / Gewerbe: horizontal strip glazing & cladding */
    DS_BLDG_RESIDENTIAL_KLINKER = 5, /* North Hessian red-brown/buff exposed Klinker brick masonry */
} ds_bldg_style_t;

typedef struct {
    const char *id;
    const char *name;

    /* Road & pavement surfaces */
    ds_vec3_t arterial_asphalt;
    ds_vec3_t residential_asphalt;
    ds_vec3_t service_asphalt;
    ds_vec3_t paving_stones;
    ds_vec3_t gravel;
    ds_vec3_t median_cobble;
    ds_vec3_t median_border;
    ds_vec3_t cycleway_red;
    ds_vec3_t gutter_cobble;
    ds_vec3_t kerb_granite_top;
    ds_vec3_t kerb_granite_face;
    ds_vec3_t sidewalk_slab;
    ds_vec3_t marking_white;

    /* Road cross-section dimensions (meters) */
    float gutter_width_m;
    float kerb_width_m;
    float kerb_height_m;
    float cycleway_width_m;
    float sidewalk_width_m;
    float median_min_road_width_m;

    /* Architectural roof & building metrics */
    float eave_overhang_m;
    float flat_parapet_height_m;
    ds_vec3_t roof_clay_red;
    ds_vec3_t roof_terracotta_brown;
    ds_vec3_t roof_russet_clay;
    ds_vec3_t roof_anthracite_slate;
    ds_vec3_t roof_flat_gravel;
    ds_vec3_t roof_flat_parapet;

    /* Natural daytime atmosphere & tone parameters */
    ds_vec3_t day_sky_zenith;
    ds_vec3_t day_sky_horizon;
    ds_vec3_t day_sun_color;
    ds_vec3_t day_ambient_sky;
    ds_vec3_t day_ambient_ground;
    float fog_density_low;
    float fog_density_med;
    float fog_density_high;
    float aerial_desaturation;
    float filmic_exposure;
} ds_city_style_t;

/* Look up a named visual preset (e.g. "german-city"); falls back cleanly to "german-city". */
const ds_city_style_t *ds_city_style_preset(const char *id);

/* Return the currently active city visual style preset. */
const ds_city_style_t *ds_city_style_active(void);

/* Select the active city visual style preset by ID. Returns true if the requested ID matched. */
bool ds_city_style_set_active(const char *id);

/* Pick deterministic roof albedo from the active preset for a building roof shape, type, and hash. */
ds_vec3_t ds_city_style_roof_color(
    const ds_city_style_t *style,
    uint8_t roof_shape,
    uint8_t bldg_type,
    uint32_t hash
);

#endif /* DRIVESIM_RENDER_CITY_STYLE_H */
