/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Reusable "German City Style" preset calibrated from central Baunatal */

#include "render/city_style.h"
#include "map/dsmt_format.h"
#include <string.h>

static const ds_city_style_t DS_STYLE_GERMAN_CITY = {
    .id = "german-city",
    .name = "German City Style",

    /* Calibrated from open Wikimedia Commons & DVR street photography of Baunatal */
    .arterial_asphalt    = {0.27f, 0.28f, 0.30f},
    .residential_asphalt = {0.32f, 0.33f, 0.35f},
    .service_asphalt     = {0.36f, 0.37f, 0.39f},
    .paving_stones       = {0.55f, 0.54f, 0.51f},
    .gravel              = {0.56f, 0.53f, 0.47f},
    .median_cobble       = {0.60f, 0.57f, 0.51f},
    .median_border       = {0.68f, 0.66f, 0.61f},
    .cycleway_red        = {0.56f, 0.33f, 0.28f},
    .gutter_cobble       = {0.44f, 0.45f, 0.44f},
    .kerb_granite_top    = {0.63f, 0.63f, 0.61f},
    .kerb_granite_face   = {0.49f, 0.49f, 0.48f},
    .sidewalk_slab       = {0.68f, 0.67f, 0.64f},
    .marking_white       = {0.91f, 0.92f, 0.93f},

    .gutter_width_m          = 0.30f,
    .kerb_width_m            = 0.18f,
    .kerb_height_m           = 0.12f,
    .cycleway_width_m        = 1.35f,
    .sidewalk_width_m        = 1.85f,
    .median_min_road_width_m = 8.40f,

    .eave_overhang_m       = 0.30f,
    .flat_parapet_height_m = 0.36f,
    .roof_clay_red         = {0.62f, 0.30f, 0.21f},
    .roof_terracotta_brown = {0.47f, 0.26f, 0.21f},
    .roof_russet_clay      = {0.54f, 0.25f, 0.18f},
    .roof_anthracite_slate = {0.23f, 0.25f, 0.28f},
    .roof_flat_gravel      = {0.43f, 0.45f, 0.47f},
    .roof_flat_parapet     = {0.56f, 0.58f, 0.60f},

    /* Natural North European daylight — balanced, airy, never oversaturated */
    .day_sky_zenith      = {0.28f, 0.49f, 0.74f},
    .day_sky_horizon     = {0.78f, 0.85f, 0.92f},
    .day_sun_color       = {1.00f, 0.96f, 0.90f},
    .day_ambient_sky     = {0.56f, 0.63f, 0.72f},
    .day_ambient_ground  = {0.48f, 0.46f, 0.42f},
    .fog_density_low     = 0.0024f,
    .fog_density_med     = 0.00145f,
    .fog_density_high    = 0.00095f,
    .aerial_desaturation = 0.26f,
    .filmic_exposure     = 1.12f,
};

static const ds_city_style_t *g_active_style = &DS_STYLE_GERMAN_CITY;

const ds_city_style_t *ds_city_style_preset(const char *id) {
    if (id == nullptr || id[0] == '\0') {
        return &DS_STYLE_GERMAN_CITY;
    }
    if (strcmp(id, "german-city") == 0 || strcmp(id, "de-city") == 0 || strcmp(id, "baunatal") == 0) {
        return &DS_STYLE_GERMAN_CITY;
    }
    return &DS_STYLE_GERMAN_CITY;
}

const ds_city_style_t *ds_city_style_active(void) {
    return g_active_style != nullptr ? g_active_style : &DS_STYLE_GERMAN_CITY;
}

bool ds_city_style_set_active(const char *id) {
    if (id == nullptr || id[0] == '\0') {
        g_active_style = &DS_STYLE_GERMAN_CITY;
        return false;
    }
    if (strcmp(id, "german-city") == 0 || strcmp(id, "de-city") == 0 || strcmp(id, "baunatal") == 0) {
        g_active_style = &DS_STYLE_GERMAN_CITY;
        return true;
    }
    g_active_style = &DS_STYLE_GERMAN_CITY;
    return false;
}

ds_vec3_t ds_city_style_roof_color(
    const ds_city_style_t *style,
    uint8_t roof_shape,
    uint8_t bldg_type,
    uint32_t hash
) {
    const ds_city_style_t *st = style != nullptr ? style : ds_city_style_active();
    if (roof_shape == DS_ROOF_FLAT) {
        return st->roof_flat_gravel;
    }
    if (bldg_type == DS_BLDG_INDUSTRIAL) {
        return st->roof_anthracite_slate;
    }
    /* Realistic North Hessian roof mix: ~32% anthracite slate/Betondachstein, ~68% clay/terracotta Ziegel */
    uint32_t bucket = hash % 10U;
    if (bucket < 3U) {
        return st->roof_anthracite_slate;
    }
    if (bucket < 5U) {
        return st->roof_terracotta_brown;
    }
    if (bucket < 7U) {
        return st->roof_russet_clay;
    }
    return st->roof_clay_red;
}
