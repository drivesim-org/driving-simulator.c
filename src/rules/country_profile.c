/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Modular country traffic rule profile parser */

#include "rules/country_profile.h"

#define JSMN_STATIC
#include "jsmn/jsmn.h"

#include <stdlib.h>
#include <string.h>

static void ds_copy_str(char *dst, size_t dst_cap, const char *src, size_t src_len) {
    if (dst_cap == 0) return;
    size_t n = src_len < (dst_cap - 1) ? src_len : (dst_cap - 1);
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static bool ds_tok_eq(const char *json, const jsmntok_t *tok, const char *lit) {
    size_t lit_len = strlen(lit);
    return tok->type == JSMN_STRING &&
           (size_t)(tok->end - tok->start) == lit_len &&
           memcmp(json + tok->start, lit, lit_len) == 0;
}

static int ds_skip_token(const jsmntok_t *toks, int idx) {
    int count = 1;
    if (toks[idx].type == JSMN_OBJECT) {
        int pairs = toks[idx].size;
        int cur = idx + 1;
        for (int i = 0; i < pairs; ++i) {
            cur = ds_skip_token(toks, cur); /* key */
            cur = ds_skip_token(toks, cur); /* value */
        }
        return cur;
    }
    if (toks[idx].type == JSMN_ARRAY) {
        int elems = toks[idx].size;
        int cur = idx + 1;
        for (int i = 0; i < elems; ++i) {
            cur = ds_skip_token(toks, cur);
        }
        return cur;
    }
    return idx + count;
}

static double ds_tok_double(const char *json, const jsmntok_t *tok) {
    char buf[64];
    ds_copy_str(buf, sizeof(buf), json + tok->start, (size_t)(tok->end - tok->start));
    return strtod(buf, nullptr);
}

static bool ds_tok_bool(const char *json, const jsmntok_t *tok) {
    return (tok->end - tok->start) >= 4 && memcmp(json + tok->start, "true", 4) == 0;
}

void ds_country_profile_init_de(ds_country_profile_t *out) {
    *out = (ds_country_profile_t){
        .iso = "DE",
        .name = "Germany",
        .law_code = "StVO",
        .law_base_url = "https://www.gesetze-im-internet.de/stvo_2013/",
        .signs_dir = "assets/signs/DE",
        .drive_side = DS_DRIVE_RIGHT,
        .speed_unit = DS_SPEED_KMH,
        .limit_living_street_kmh = 7,
        .limit_urban_kmh = 50,
        .limit_rural_kmh = 100,
        .limit_motorway_kmh = 130,
        .signal_has_red_yellow = true,
        .signal_has_blinking_green = false,
        .signal_green_s = 18.0f,
        .signal_yellow_s = 3.0f,
        .signal_all_red_s = 2.0f,
        .signal_red_yellow_s = 1.5f,
        .center_line_color = {0.95f, 0.95f, 0.95f},
        .edge_line_color = {0.95f, 0.95f, 0.95f},
        .crossing_color = {0.96f, 0.96f, 0.96f},
        .workzone_color = {0.95f, 0.78f, 0.12f},
        .default_lane_width_m = 3.25f,
    };
}

ds_result_t ds_country_profile_parse_json(const char *json, size_t len, ds_country_profile_t *out) {
    if (json == nullptr || out == nullptr || len == 0) return DS_ERR_INVALID_ARG;
    ds_country_profile_init_de(out);

    jsmn_parser parser;
    jsmn_init(&parser);
    jsmntok_t toks[256];
    int ntoks = jsmn_parse(&parser, json, len, toks, DS_ARRAY_LEN(toks));
    if (ntoks < 1 || toks[0].type != JSMN_OBJECT) return DS_ERR_FORMAT;

    int cur = 1;
    for (int i = 0; i < toks[0].size && cur < ntoks; ++i) {
        const jsmntok_t *k = &toks[cur];
        const jsmntok_t *v = &toks[cur + 1];
        if (ds_tok_eq(json, k, "iso")) {
            ds_copy_str(out->iso, sizeof(out->iso), json + v->start, (size_t)(v->end - v->start));
        } else if (ds_tok_eq(json, k, "name")) {
            ds_copy_str(out->name, sizeof(out->name), json + v->start, (size_t)(v->end - v->start));
        } else if (ds_tok_eq(json, k, "law_code")) {
            ds_copy_str(out->law_code, sizeof(out->law_code), json + v->start, (size_t)(v->end - v->start));
        } else if (ds_tok_eq(json, k, "law_base_url")) {
            ds_copy_str(out->law_base_url, sizeof(out->law_base_url), json + v->start, (size_t)(v->end - v->start));
        } else if (ds_tok_eq(json, k, "signs_dir")) {
            ds_copy_str(out->signs_dir, sizeof(out->signs_dir), json + v->start, (size_t)(v->end - v->start));
        } else if (ds_tok_eq(json, k, "drive_side")) {
            out->drive_side = ds_tok_eq(json, v, "left") ? DS_DRIVE_LEFT : DS_DRIVE_RIGHT;
        } else if (ds_tok_eq(json, k, "speed_unit")) {
            out->speed_unit = ds_tok_eq(json, v, "mph") ? DS_SPEED_MPH : DS_SPEED_KMH;
        } else if (ds_tok_eq(json, k, "default_limits_kmh") && v->type == JSMN_OBJECT) {
            int sub = cur + 2;
            for (int j = 0; j < v->size && sub < ntoks; ++j) {
                const jsmntok_t *sk = &toks[sub];
                const jsmntok_t *sv = &toks[sub + 1];
                if (ds_tok_eq(json, sk, "living_street")) out->limit_living_street_kmh = (uint16_t)ds_tok_double(json, sv);
                else if (ds_tok_eq(json, sk, "urban")) out->limit_urban_kmh = (uint16_t)ds_tok_double(json, sv);
                else if (ds_tok_eq(json, sk, "rural")) out->limit_rural_kmh = (uint16_t)ds_tok_double(json, sv);
                else if (ds_tok_eq(json, sk, "motorway_advisory")) out->limit_motorway_kmh = (uint16_t)ds_tok_double(json, sv);
                sub = ds_skip_token(toks, sub + 1);
            }
        } else if (ds_tok_eq(json, k, "traffic_light") && v->type == JSMN_OBJECT) {
            int sub = cur + 2;
            for (int j = 0; j < v->size && sub < ntoks; ++j) {
                const jsmntok_t *sk = &toks[sub];
                const jsmntok_t *sv = &toks[sub + 1];
                if (ds_tok_eq(json, sk, "has_red_yellow")) out->signal_has_red_yellow = ds_tok_bool(json, sv);
                else if (ds_tok_eq(json, sk, "has_blinking_green")) out->signal_has_blinking_green = ds_tok_bool(json, sv);
                else if (ds_tok_eq(json, sk, "green_duration_s")) out->signal_green_s = (float)ds_tok_double(json, sv);
                else if (ds_tok_eq(json, sk, "yellow_duration_s")) out->signal_yellow_s = (float)ds_tok_double(json, sv);
                else if (ds_tok_eq(json, sk, "all_red_clearance_s")) out->signal_all_red_s = (float)ds_tok_double(json, sv);
                else if (ds_tok_eq(json, sk, "red_yellow_duration_s")) out->signal_red_yellow_s = (float)ds_tok_double(json, sv);
                sub = ds_skip_token(toks, sub + 1);
            }
        } else if (ds_tok_eq(json, k, "markings") && v->type == JSMN_OBJECT) {
            int sub = cur + 2;
            for (int j = 0; j < v->size && sub < ntoks; ++j) {
                const jsmntok_t *sk = &toks[sub];
                const jsmntok_t *sv = &toks[sub + 1];
                if (ds_tok_eq(json, sk, "default_lane_width_m")) {
                    out->default_lane_width_m = (float)ds_tok_double(json, sv);
                }
                sub = ds_skip_token(toks, sub + 1);
            }
        }
        cur = ds_skip_token(toks, cur + 1);
    }

    return DS_OK;
}
