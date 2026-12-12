/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — v0.8.1 Full Kassel/Baunatal Map & Modern 3D Vehicle Fleet tests */

#include "core/geo.h"
#include "core/types.h"
#include "drive/tours.h"
#include "i18n/changelog.h"
#include "test_harness.h"
#include "vehicle/vehicle_def.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *read_repo_file(const char *rel_path, size_t *out_len) {
    const char *prefixes[] = { "", "../", "../../" };
    char full_path[512];
    FILE *fp = nullptr;
    for (size_t i = 0; i < DS_ARRAY_LEN(prefixes); ++i) {
        snprintf(full_path, sizeof(full_path), "%s%s", prefixes[i], rel_path);
        fp = fopen(full_path, "rb");
        if (fp != nullptr) break;
    }
    if (fp == nullptr) return nullptr;

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return nullptr;
    }
    long sz = ftell(fp);
    if (sz <= 0 || sz > 4 * 1024 * 1024) {
        fclose(fp);
        return nullptr;
    }
    rewind(fp);
    uint8_t *buf = malloc((size_t)sz + 1U);
    if (buf == nullptr) {
        fclose(fp);
        return nullptr;
    }
    size_t nread = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    buf[nread] = '\0';
    *out_len = nread;
    return buf;
}

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void test_v081_run(void) {
    /* 1. Version bump & 5-language v0.8.1 changelog verification */
    DS_CHECK(strcmp(DS_VERSION_STR, "0.8.1") == 0);
    DS_CHECK(DS_VERSION_MAJOR == 0 && DS_VERSION_MINOR == 8 && DS_VERSION_PATCH == 1);

    const ds_changelog_entry_t *latest = ds_changelog_get(0);
    DS_CHECK(latest != nullptr);
    DS_CHECK(strcmp(latest->version, "0.8.1") == 0);
    for (uint8_t lang = 0; lang < DS_LANG_COUNT; ++lang) {
        DS_CHECK(latest->title[lang] != nullptr && strlen(latest->title[lang]) > 20);
        DS_CHECK(latest->body[lang] != nullptr && strlen(latest->body[lang]) > 100);
    }

    /* 2. All 8 redesigned modern GLB 2.0 vehicle assets exist and are valid glTF 2.0 binaries */
    static const char *const GLB_IDS[] = {
        "compact_hatch",
        "city_sedan",
        "family_suv",
        "box_truck_c",
        "city_bus_d",
        "city_scooter_am",
        "sport_moto_a",
        "farm_tractor_l",
    };
    for (size_t i = 0; i < DS_ARRAY_LEN(GLB_IDS); ++i) {
        char path[160];
        snprintf(path, sizeof(path), "assets/vehicles/%s/model.glb", GLB_IDS[i]);
        size_t len = 0;
        uint8_t *glb = read_repo_file(path, &len);
        DS_CHECK(glb != nullptr);
        if (glb != nullptr) {
            DS_CHECK(len >= 10000U); /* High-detail sculpted mesh, not a placeholder box */
            DS_CHECK(read_u32_le(glb + 0) == 0x46546C67U); /* "glTF" */
            DS_CHECK(read_u32_le(glb + 4) == 2U);          /* glTF version 2 */
            DS_CHECK(read_u32_le(glb + 8) == (uint32_t)len);
            free(glb);
        }
    }

    /* 3. All 12 vehicle.json definitions parse cleanly via pure-C23 loader */
    static const char *const ALL_VEH_IDS[] = {
        "city_scooter_am",
        "sport_moto_a",
        "compact_hatch",
        "city_sedan",
        "family_suv",
        "suv_trailer",
        "box_truck_c",
        "box_truck_ce",
        "city_bus_d",
        "city_bus_de",
        "farm_tractor_l",
        "farm_tractor_t",
    };
    for (size_t i = 0; i < DS_ARRAY_LEN(ALL_VEH_IDS); ++i) {
        char path[160];
        snprintf(path, sizeof(path), "assets/vehicles/%s/vehicle.json", ALL_VEH_IDS[i]);
        size_t len = 0;
        uint8_t *raw = read_repo_file(path, &len);
        DS_CHECK(raw != nullptr && len > 80U);
        if (raw != nullptr) {
            ds_vehicle_def_t vdef = {};
            ds_vehicle_def_init_builtin(&vdef, ALL_VEH_IDS[i]);
            DS_CHECK(ds_vehicle_def_parse_json((const char *)raw, len, &vdef) == DS_OK);
            DS_CHECK(vdef.wheel_count == 2U || vdef.wheel_count == 4U);
            for (uint8_t w = 0; w < vdef.wheel_count; ++w) {
                DS_CHECK(vdef.wheels[w].radius_m > 0.20f && vdef.wheels[w].radius_m < 1.05f);
                DS_CHECK(vdef.wheels[w].pos.y > 0.20f && vdef.wheels[w].pos.y < 1.05f);
            }
            free(raw);
        }
    }

    /* 4. Catalog & LICENSES provenance check */
    size_t cat_len = 0;
    uint8_t *cat_raw = read_repo_file("assets/vehicles/catalog.json", &cat_len);
    DS_CHECK(cat_raw != nullptr && cat_len > 2000U);
    if (cat_raw != nullptr) {
        DS_CHECK(strstr((const char *)cat_raw, "Stuttgart Executive Sedan (C/E-Class)") != nullptr);
        DS_CHECK(strstr((const char *)cat_raw, "Wolfsburg Compact (Golf-Class)") != nullptr);
        DS_CHECK(strstr((const char *)cat_raw, "Berlin Aero Urban Scooter") != nullptr);
        free(cat_raw);
    }

    size_t lic_len = 0;
    uint8_t *lic_raw = read_repo_file("assets/vehicles/LICENSES.md", &lic_len);
    DS_CHECK(lic_raw != nullptr && lic_len > 200U);
    if (lic_raw != nullptr) {
        DS_CHECK(strstr((const char *)lic_raw, "v0.8.1") != nullptr);
        DS_CHECK(strstr((const char *)lic_raw, "AGPL-3.0-only") != nullptr);
        free(lic_raw);
    }

    /* 5. Full Kassel & Baunatal metropolitan bounding box covers every key district */
    const ds_geo_bounds_t full_bounds = {
        .min_lat = 51.222,
        .max_lat = 51.356,
        .min_lon = 9.362,
        .max_lon = 9.562,
    };
    static const ds_latlon_t METRO_DISTRICTS[] = {
        { 51.2292, 9.4610 }, /* Baunatal-Guntershausen */
        { 51.2610, 9.3890 }, /* Baunatal-Großenritte */
        { 51.2550, 9.3740 }, /* Baunatal-Altenritte */
        { 51.2558, 9.4135 }, /* Baunatal Marktplatz (Altenbauna) */
        { 51.3130, 9.4970 }, /* Kassel Mitte */
        { 51.3162, 9.3935 }, /* Kassel Bad Wilhelmshöhe / Herkules */
        { 51.3352, 9.4418 }, /* Kassel Harleshausen */
        { 51.3430, 9.4620 }, /* Kassel Jungfernkopf */
        { 51.3390, 9.5370 }, /* Kassel Wolfsanger */
        { 51.3130, 9.5550 }, /* Kassel Bettenhausen */
        { 51.3020, 9.5410 }, /* Kassel Forstfeld */
        { 51.2790, 9.5480 }, /* Kassel Waldau / Kasseler Kreuz */
    };
    for (size_t i = 0; i < DS_ARRAY_LEN(METRO_DISTRICTS); ++i) {
        DS_CHECK(ds_geo_in_bounds(METRO_DISTRICTS[i], full_bounds));
    }

    /* All 4 built-in Guided Street Tours remain strictly inside full metro bounds */
    for (size_t t = 0; t < ds_tour_builtin_count(); ++t) {
        const ds_builtin_tour_t *bt = ds_tour_builtin_get(t);
        DS_CHECK(bt != nullptr);
        if (bt != nullptr) {
            for (uint8_t s = 0; s < bt->stop_count; ++s) {
                DS_CHECK(ds_geo_in_bounds((ds_latlon_t){ bt->stops[s].lat, bt->stops[s].lon }, full_bounds));
            }
        }
    }
}
