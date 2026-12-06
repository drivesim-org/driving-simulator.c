/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Persistent player settings JSON serialization */

#include "core/settings.h"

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
    };
}

size_t ds_settings_to_json(const ds_settings_t *s, char *buf, size_t cap) {
    if (s == nullptr || buf == nullptr || cap == 0) return 0;
    int n = snprintf(
        buf, cap,
        "{\"lang\":\"%s\",\"time_mode\":%u,\"manual_hour\":%.2f,"
        "\"audio_enabled\":%s,\"camera_mode\":%u,\"selected_vehicle\":\"%s\"}",
        ds_lang_code(s->lang),
        (unsigned)s->time_mode,
        (double)s->manual_hour,
        s->audio_enabled ? "true" : "false",
        (unsigned)s->camera_mode,
        s->selected_vehicle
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
    jsmntok_t toks[64];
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
            float h = strtof(tmp, nullptr);
            s->manual_hour = ds_clampf(h, 0.0f, 24.0f);
        } else if (tok_eq(json, k, "audio_enabled")) {
            s->audio_enabled = (strcmp(tmp, "true") == 0);
        } else if (tok_eq(json, k, "camera_mode")) {
            unsigned long cm = strtoul(tmp, nullptr, 10);
            if (cm < DS_CAM_COUNT) s->camera_mode = (ds_camera_mode_t)cm;
        } else if (tok_eq(json, k, "selected_vehicle")) {
            if (clen > 0U && clen < sizeof(s->selected_vehicle)) {
                memcpy(s->selected_vehicle, tmp, clen + 1U);
            }
        }
    }
}
