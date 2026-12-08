/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Persistent player settings JSON serialization */

#include "core/settings.h"
#include "map/dsmt_format.h"

#define JSMN_STATIC
#include "jsmn/jsmn.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void ds_settings_init_defaults(ds_settings_t *s) {
    if (s == nullptr) return;
    *s = (ds_settings_t){
        .lang = DS_LANG_EN,
        .time_mode = DS_TIME_DAYTIME_DEFAULT,
        .manual_hour = 12.0f,
        .audio_enabled = true,
        .camera_mode = DS_CAM_CHASE,
        .selected_vehicle = "compact_hatch",
        .transmission = DS_TRANS_AUTO,
        .engine_power_pct = 100U,
        .engine_power_ps = 0U,
        .truck_loaded = false,
        .bus_type = DS_BUS_CITY,
        .gfx_quality = DS_GFX_MEDIUM,
        .shadows_enabled = true,
        .antialias_enabled = true,
        .satellite_layer = true,
        .virtual_mirrors = false,
        .smart_cockpit_look = true,
        .cockpit_opacity = 1.0f,
        .seat_x = 0.0f,
        .seat_y = 0.0f,
        .seat_z = 0.0f,
        .cockpit_fov = 68.0f,
        .poi_filter_mask = DS_POI_MASK_TRANSIT,
        .poi_3d_markers = true,
        .voice_guidance = true,
        .traffic_density = 2U,
        .stvo_instructor = true,
        .weather_mode = 0U,
        .roadworks_enabled = true,
        .transit_enabled = true,
        .controls_opacity = 0.55f,
    };
}

size_t ds_settings_to_json(const ds_settings_t *s, char *buf, size_t cap) {
    if (s == nullptr || buf == nullptr || cap == 0) return 0;
    int n = snprintf(
        buf, cap,
        "{\"lang\":\"%s\",\"time_mode\":%u,\"manual_hour\":%.2f,"
        "\"audio_enabled\":%s,\"camera_mode\":%u,\"selected_vehicle\":\"%s\","
        "\"transmission\":%u,\"engine_power_pct\":%u,\"engine_power_ps\":%u,"
        "\"truck_loaded\":%s,\"bus_type\":%u,\"gfx_quality\":%u,"
        "\"shadows_enabled\":%s,\"antialias_enabled\":%s,\"satellite_layer\":%s,"
        "\"virtual_mirrors\":%s,\"smart_cockpit_look\":%s,\"cockpit_opacity\":%.2f,"
        "\"seat_x\":%.3f,\"seat_y\":%.3f,\"seat_z\":%.3f,\"cockpit_fov\":%.1f,"
        "\"poi_filter_mask\":%u,\"poi_3d_markers\":%s,\"voice_guidance\":%s,"
        "\"traffic_density\":%u,\"stvo_instructor\":%s,"
        "\"weather_mode\":%u,\"roadworks_enabled\":%s,\"transit_enabled\":%s,"
        "\"controls_opacity\":%.2f}",
        ds_lang_code(s->lang),
        (unsigned)s->time_mode,
        (double)s->manual_hour,
        s->audio_enabled ? "true" : "false",
        (unsigned)s->camera_mode,
        s->selected_vehicle,
        (unsigned)s->transmission,
        (unsigned)s->engine_power_pct,
        (unsigned)s->engine_power_ps,
        s->truck_loaded ? "true" : "false",
        (unsigned)s->bus_type,
        (unsigned)s->gfx_quality,
        s->shadows_enabled ? "true" : "false",
        s->antialias_enabled ? "true" : "false",
        s->satellite_layer ? "true" : "false",
        s->virtual_mirrors ? "true" : "false",
        s->smart_cockpit_look ? "true" : "false",
        (double)s->cockpit_opacity,
        (double)s->seat_x,
        (double)s->seat_y,
        (double)s->seat_z,
        (double)s->cockpit_fov,
        (unsigned)s->poi_filter_mask,
        s->poi_3d_markers ? "true" : "false",
        s->voice_guidance ? "true" : "false",
        (unsigned)s->traffic_density,
        s->stvo_instructor ? "true" : "false",
        (unsigned)s->weather_mode,
        s->roadworks_enabled ? "true" : "false",
        s->transit_enabled ? "true" : "false",
        (double)s->controls_opacity
    );
    return n > 0 ? (size_t)n : 0;
}

static bool tok_eq(const char *json, const jsmntok_t *t, const char *lit) {
    size_t n = strlen(lit);
    return t->type == JSMN_STRING && (size_t)(t->end - t->start) == n && memcmp(json + t->start, lit, n) == 0;
}

void ds_settings_from_json(ds_settings_t *s, const char *json, size_t len) {
    if (s == nullptr || json == nullptr || len == 0) return;

    jsmn_parser p;
    jsmn_init(&p);
    jsmntok_t toks[160];
    int n = jsmn_parse(&p, json, len, toks, DS_ARRAY_LEN(toks));
    if (n < 1 || toks[0].type != JSMN_OBJECT) return;

    for (int i = 1; i + 1 < n; i += 2) {
        const jsmntok_t *k = &toks[i];
        const jsmntok_t *v = &toks[i + 1];
        size_t vlen = (size_t)(v->end - v->start);
        char tmp[64];
        size_t clen = vlen < sizeof(tmp) - 1U ? vlen : sizeof(tmp) - 1U;
        memcpy(tmp, json + v->start, clen);
        tmp[clen] = '\0';

        if (tok_eq(json, k, "lang")) {
            s->lang = ds_lang_from_code(tmp);
        } else if (tok_eq(json, k, "time_mode")) {
            unsigned long tm = strtoul(tmp, nullptr, 10);
            if (tm <= DS_TIME_MANUAL_SLIDER) s->time_mode = (ds_time_mode_t)tm;
        } else if (tok_eq(json, k, "manual_hour")) {
            s->manual_hour = ds_clampf(strtof(tmp, nullptr), 0.0f, 24.0f);
        } else if (tok_eq(json, k, "audio_enabled")) {
            s->audio_enabled = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "camera_mode")) {
            unsigned long cm = strtoul(tmp, nullptr, 10);
            if (cm < DS_CAM_COUNT) s->camera_mode = (ds_camera_mode_t)cm;
        } else if (tok_eq(json, k, "selected_vehicle")) {
            if (clen > 0U && clen < sizeof(s->selected_vehicle)) {
                memcpy(s->selected_vehicle, tmp, clen + 1U);
            }
        } else if (tok_eq(json, k, "transmission")) {
            unsigned long tr = strtoul(tmp, nullptr, 10);
            if (tr < DS_TRANS_COUNT) s->transmission = (ds_transmission_t)tr;
        } else if (tok_eq(json, k, "engine_power_pct")) {
            unsigned long ep = strtoul(tmp, nullptr, 10);
            if (ep < 50U) ep = 50U;
            if (ep > 200U) ep = 200U;
            s->engine_power_pct = (uint16_t)ep;
        } else if (tok_eq(json, k, "engine_power_ps")) {
            unsigned long ps = strtoul(tmp, nullptr, 10);
            if (ps > 800U) ps = 800U;
            s->engine_power_ps = (uint16_t)ps;
        } else if (tok_eq(json, k, "truck_loaded")) {
            s->truck_loaded = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "bus_type")) {
            unsigned long bt = strtoul(tmp, nullptr, 10);
            if (bt <= DS_BUS_INTERCITY) s->bus_type = (ds_bus_type_t)bt;
        } else if (tok_eq(json, k, "gfx_quality")) {
            unsigned long gq = strtoul(tmp, nullptr, 10);
            if (gq <= DS_GFX_HIGH) s->gfx_quality = (ds_gfx_quality_t)gq;
        } else if (tok_eq(json, k, "shadows_enabled")) {
            s->shadows_enabled = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "antialias_enabled")) {
            s->antialias_enabled = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "satellite_layer")) {
            s->satellite_layer = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "virtual_mirrors")) {
            s->virtual_mirrors = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "smart_cockpit_look")) {
            s->smart_cockpit_look = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "cockpit_opacity")) {
            s->cockpit_opacity = ds_clampf(strtof(tmp, nullptr), 0.25f, 1.0f);
        } else if (tok_eq(json, k, "seat_x")) {
            s->seat_x = ds_clampf(strtof(tmp, nullptr), -0.25f, 0.25f);
        } else if (tok_eq(json, k, "seat_y")) {
            s->seat_y = ds_clampf(strtof(tmp, nullptr), -0.20f, 0.25f);
        } else if (tok_eq(json, k, "seat_z")) {
            s->seat_z = ds_clampf(strtof(tmp, nullptr), -0.30f, 0.30f);
        } else if (tok_eq(json, k, "cockpit_fov")) {
            s->cockpit_fov = ds_clampf(strtof(tmp, nullptr), 50.0f, 90.0f);
        } else if (tok_eq(json, k, "poi_filter_mask")) {
            s->poi_filter_mask = (uint16_t)(strtoul(tmp, nullptr, 10) & DS_POI_MASK_ALL);
        } else if (tok_eq(json, k, "poi_3d_markers")) {
            s->poi_3d_markers = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "voice_guidance")) {
            s->voice_guidance = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "traffic_density")) {
            unsigned long td = strtoul(tmp, nullptr, 10);
            if (td <= 3U) s->traffic_density = (uint8_t)td;
        } else if (tok_eq(json, k, "stvo_instructor")) {
            s->stvo_instructor = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "weather_mode")) {
            unsigned long wm = strtoul(tmp, nullptr, 10);
            if (wm <= 4U) s->weather_mode = (uint8_t)wm;
        } else if (tok_eq(json, k, "roadworks_enabled")) {
            s->roadworks_enabled = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "transit_enabled")) {
            s->transit_enabled = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "controls_opacity")) {
            s->controls_opacity = ds_clampf(strtof(tmp, nullptr), 0.20f, 1.0f);
        }
    }
}
