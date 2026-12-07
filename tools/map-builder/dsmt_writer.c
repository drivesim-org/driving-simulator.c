/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Native C23 Map Builder (.dsmt v1 binary compiler)
 *
 * Compiles intermediate tile text (including v0.2.0 DEMH, VEGT, PROP, POIS)
 * into binary .dsmt v1 files with CRC32 and round-trip parse verification.
 */

#include "map/dsmt_format.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *data;
    uint32_t len;
    uint32_t cap;
} str_pool_t;

static uint32_t str_pool_add(str_pool_t *pool, const char *s) {
    if (s == nullptr || s[0] == '\0') return 0U;
    size_t slen = strlen(s);

    uint32_t off = 0;
    while (off < pool->len) {
        const char *cur = pool->data + off;
        size_t clen = strlen(cur);
        if (clen == slen && memcmp(cur, s, slen) == 0) {
            return off;
        }
        off += (uint32_t)clen + 1U;
    }

    uint32_t need = pool->len + (uint32_t)slen + 1U;
    if (need > pool->cap) {
        uint32_t new_cap = pool->cap == 0U ? 1024U : pool->cap * 2U;
        while (new_cap < need) new_cap *= 2U;
        char *next = realloc(pool->data, new_cap);
        if (next == nullptr) return 0U;
        pool->data = next;
        pool->cap = new_cap;
    }
    uint32_t pos = pool->len;
    memcpy(pool->data + pos, s, slen + 1U);
    pool->len = need;
    return pos;
}

#define DS_VEC_PUSH(arr, count, cap, val) do { \
    if ((count) >= (cap)) { \
        uint32_t _nc = (cap) == 0U ? 64U : (cap) * 2U; \
        void *_np = realloc((arr), (size_t)_nc * sizeof(*(arr))); \
        if (_np == nullptr) { fprintf(stderr, "OOM\n"); return 1; } \
        (arr) = _np; \
        (cap) = _nc; \
    } \
    (arr)[(count)++] = (val); \
} while (0)

static void strip_eol(char *s) {
    for (char *p = s; *p != '\0'; ++p) {
        if (*p == '\r' || *p == '\n') {
            *p = '\0';
            break;
        }
    }
}

static char *next_field(char **cursor) {
    static char empty_str[1] = {0};
    if (*cursor == nullptr) return empty_str;
    char *start = *cursor;
    char *tab = strchr(start, '\t');
    if (tab != nullptr) {
        *tab = '\0';
        *cursor = tab + 1;
    } else {
        *cursor = nullptr;
    }
    return start;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <input.dsmt.txt> <output.dsmt>\n", argv[0]);
        return 2;
    }

    FILE *fp = fopen(argv[1], "r");
    if (fp == nullptr) {
        fprintf(stderr, "Failed to open input: %s\n", argv[1]);
        return 1;
    }

    ds_tile_data_t tile = {};
    str_pool_t pool = {};
    pool.cap = 1024U;
    pool.data = calloc(1, pool.cap);
    pool.len = 1U;

    uint32_t road_cap = 0, road_pt_cap = 0;
    uint32_t bldg_cap = 0, bldg_pt_cap = 0;
    uint32_t sign_cap = 0, tlight_cap = 0, xing_cap = 0;
    uint32_t vegt_cap = 0, prop_cap = 0, poi_cap = 0;
    uint32_t pt_route_cap = 0, pt_pt_cap = 0, pt_stop_cap = 0;
    uint32_t pt_sched_cap = 0, pt_dep_cap = 0;

    static char line[1048576];
    while (fgets(line, (int)sizeof(line), fp) != nullptr) {
        strip_eol(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *cur = line;
        const char *tag = next_field(&cur);

        if (strcmp(tag, "TILE") == 0) {
            tile.header.zoom = (uint8_t)strtoul(next_field(&cur), nullptr, 10);
            tile.header.tile_x = (uint32_t)strtoul(next_field(&cur), nullptr, 10);
            tile.header.tile_y = (uint32_t)strtoul(next_field(&cur), nullptr, 10);
            const char *iso = next_field(&cur);
            tile.header.country_iso[0] = iso[0] ? iso[0] : 'D';
            tile.header.country_iso[1] = iso[1] ? iso[1] : 'E';
            tile.header.country_iso[2] = '\0';
            tile.header.origin_lat = strtod(next_field(&cur), nullptr);
            tile.header.origin_lon = strtod(next_field(&cur), nullptr);
            tile.header.min_x = strtof(next_field(&cur), nullptr);
            tile.header.max_x = strtof(next_field(&cur), nullptr);
            tile.header.min_z = strtof(next_field(&cur), nullptr);
            tile.header.max_z = strtof(next_field(&cur), nullptr);
        } else if (strcmp(tag, "FLAGS") == 0) {
            tile.header.flags |= (uint16_t)strtoul(next_field(&cur), nullptr, 10);
        } else if (strcmp(tag, "DEMH") == 0) {
            uint16_t dw = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            uint16_t dh = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            size_t cnt = (size_t)dw * (size_t)dh;
            if (dw >= 2U && dh >= 2U && dw <= 257U && dh <= 257U) {
                free(tile.dem_heights);
                tile.dem_heights = calloc(cnt, sizeof(float));
                tile.dem_w = dw;
                tile.dem_h = dh;
                char *p = next_field(&cur);
                for (size_t i = 0; i < cnt && p != nullptr && *p != '\0'; ++i) {
                    tile.dem_heights[i] = strtof(p, &p);
                    if (*p == ',' || *p == ';') p++;
                }
            }
        } else if (strcmp(tag, "ROAD") == 0) {
            ds_dsmt_road_t r = {};
            r.osm_id = strtoull(next_field(&cur), nullptr, 10);
            r.road_class = (ds_road_class_t)strtoul(next_field(&cur), nullptr, 10);
            r.surface = (ds_surface_t)strtoul(next_field(&cur), nullptr, 10);
            r.lanes_fwd = (uint8_t)strtoul(next_field(&cur), nullptr, 10);
            r.lanes_bwd = (uint8_t)strtoul(next_field(&cur), nullptr, 10);
            r.speed_limit_kmh = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            r.flags = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            r.width_m = strtof(next_field(&cur), nullptr);
            r.name_off = str_pool_add(&pool, next_field(&cur));
            r.ref_off = str_pool_add(&pool, next_field(&cur));
            uint32_t npts = (uint32_t)strtoul(next_field(&cur), nullptr, 10);
            r.first_pt = tile.road_pt_count;
            char *p = next_field(&cur);
            uint32_t parsed = 0;
            while (parsed < npts && p != nullptr && *p != '\0') {
                ds_dsmt_pt3_t pt = {};
                pt.x = strtof(p, &p);
                if (*p == ',') p++;
                pt.y = strtof(p, &p);
                if (*p == ',') p++;
                pt.z = strtof(p, &p);
                if (*p == ';') p++;
                DS_VEC_PUSH(tile.road_pts, tile.road_pt_count, road_pt_cap, pt);
                parsed++;
            }
            r.pt_count = parsed;
            if (parsed >= 2U) {
                DS_VEC_PUSH(tile.roads, tile.road_count, road_cap, r);
            }
        } else if (strcmp(tag, "BLDG") == 0) {
            ds_dsmt_bldg_t b = {};
            b.base_y = strtof(next_field(&cur), nullptr);
            b.height_m = strtof(next_field(&cur), nullptr);
            b.levels = (uint8_t)strtoul(next_field(&cur), nullptr, 10);
            b.roof_shape = (ds_roof_shape_t)strtoul(next_field(&cur), nullptr, 10);
            b.bldg_type = (uint8_t)strtoul(next_field(&cur), nullptr, 10);
            b.color_rgb = (uint32_t)strtoul(next_field(&cur), nullptr, 16);
            b.name_off = str_pool_add(&pool, next_field(&cur));
            uint32_t npts = (uint32_t)strtoul(next_field(&cur), nullptr, 10);
            b.first_pt = tile.bldg_pt_count;
            char *p = next_field(&cur);
            char *opt_flags = next_field(&cur);
            if (opt_flags[0] != '\0') {
                unsigned long fv = strtoul(opt_flags, nullptr, 10);
                b.flags = (uint8_t)(fv > 255UL ? 255UL : fv);
            }
            uint32_t parsed = 0;
            while (parsed < npts && p != nullptr && *p != '\0') {
                ds_dsmt_pt2_t pt = {};
                pt.x = strtof(p, &p);
                if (*p == ',') p++;
                pt.z = strtof(p, &p);
                if (*p == ';') p++;
                DS_VEC_PUSH(tile.bldg_pts, tile.bldg_pt_count, bldg_pt_cap, pt);
                parsed++;
            }
            b.pt_count = parsed;
            if (parsed >= 3U) {
                DS_VEC_PUSH(tile.bldgs, tile.bldg_count, bldg_cap, b);
            }
        } else if (strcmp(tag, "SIGN") == 0) {
            ds_dsmt_sign_t s = {};
            s.x = strtof(next_field(&cur), nullptr);
            s.y = strtof(next_field(&cur), nullptr);
            s.z = strtof(next_field(&cur), nullptr);
            s.yaw_rad = strtof(next_field(&cur), nullptr);
            s.kind = (ds_sign_kind_t)strtoul(next_field(&cur), nullptr, 10);
            s.param = (int16_t)strtol(next_field(&cur), nullptr, 10);
            s.flags = (uint8_t)strtoul(next_field(&cur), nullptr, 10);
            s.code_off = str_pool_add(&pool, next_field(&cur));
            DS_VEC_PUSH(tile.signs, tile.sign_count, sign_cap, s);
        } else if (strcmp(tag, "TLGT") == 0) {
            ds_dsmt_tlight_t t = {};
            t.x = strtof(next_field(&cur), nullptr);
            t.y = strtof(next_field(&cur), nullptr);
            t.z = strtof(next_field(&cur), nullptr);
            t.yaw_rad = strtof(next_field(&cur), nullptr);
            t.intersection_id = (uint32_t)strtoul(next_field(&cur), nullptr, 10);
            t.phase_group = (uint8_t)strtoul(next_field(&cur), nullptr, 10);
            t.signal_type = (ds_tlight_type_t)strtoul(next_field(&cur), nullptr, 10);
            DS_VEC_PUSH(tile.tlights, tile.tlight_count, tlight_cap, t);
        } else if (strcmp(tag, "XING") == 0) {
            ds_dsmt_xing_t x = {};
            x.x = strtof(next_field(&cur), nullptr);
            x.y = strtof(next_field(&cur), nullptr);
            x.z = strtof(next_field(&cur), nullptr);
            x.yaw_rad = strtof(next_field(&cur), nullptr);
            x.width_m = strtof(next_field(&cur), nullptr);
            x.kind = (ds_xing_kind_t)strtoul(next_field(&cur), nullptr, 10);
            DS_VEC_PUSH(tile.xings, tile.xing_count, xing_cap, x);
        } else if (strcmp(tag, "VEGT") == 0) {
            ds_dsmt_vegt_t v = {};
            v.x = strtof(next_field(&cur), nullptr);
            v.y = strtof(next_field(&cur), nullptr);
            v.z = strtof(next_field(&cur), nullptr);
            v.scale = strtof(next_field(&cur), nullptr);
            v.yaw_rad = strtof(next_field(&cur), nullptr);
            v.kind = (ds_vegt_kind_t)strtoul(next_field(&cur), nullptr, 10);
            DS_VEC_PUSH(tile.vegts, tile.vegt_count, vegt_cap, v);
        } else if (strcmp(tag, "PROP") == 0) {
            ds_dsmt_prop_t pr = {};
            pr.x = strtof(next_field(&cur), nullptr);
            pr.y = strtof(next_field(&cur), nullptr);
            pr.z = strtof(next_field(&cur), nullptr);
            pr.yaw_rad = strtof(next_field(&cur), nullptr);
            pr.kind = (ds_prop_kind_t)strtoul(next_field(&cur), nullptr, 10);
            DS_VEC_PUSH(tile.props, tile.prop_count, prop_cap, pr);
        } else if (strcmp(tag, "POIS") == 0) {
            ds_dsmt_poi_t po = {};
            po.x = strtof(next_field(&cur), nullptr);
            po.y = strtof(next_field(&cur), nullptr);
            po.z = strtof(next_field(&cur), nullptr);
            po.category = (ds_poi_cat_t)strtoul(next_field(&cur), nullptr, 10);
            po.name_off = str_pool_add(&pool, next_field(&cur));
            DS_VEC_PUSH(tile.pois, tile.poi_count, poi_cap, po);
        } else if (strcmp(tag, "PTROUTE") == 0) {
            ds_dsmt_pt_route_t rt = {};
            rt.kind = (ds_pt_kind_t)strtoul(next_field(&cur), nullptr, 10);
            rt.flags = (uint8_t)strtoul(next_field(&cur), nullptr, 10);
            rt.headway_s = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            rt.color_rgb = (uint32_t)strtoul(next_field(&cur), nullptr, 16);
            rt.ref_off = str_pool_add(&pool, next_field(&cur));
            rt.dest_off = str_pool_add(&pool, next_field(&cur));
            uint32_t npts = (uint32_t)strtoul(next_field(&cur), nullptr, 10);
            rt.first_pt = tile.pt_pt_count;
            char *p = next_field(&cur);
            uint32_t parsed = 0;
            while (parsed < npts && p != nullptr && *p != '\0') {
                ds_dsmt_pt3_t pt = {};
                pt.x = strtof(p, &p);
                if (*p == ',') p++;
                pt.y = strtof(p, &p);
                if (*p == ',') p++;
                pt.z = strtof(p, &p);
                if (*p == ';') p++;
                DS_VEC_PUSH(tile.pt_pts, tile.pt_pt_count, pt_pt_cap, pt);
                parsed++;
            }
            rt.pt_count = parsed;
            if (parsed >= 2U) {
                DS_VEC_PUSH(tile.pt_routes, tile.pt_route_count, pt_route_cap, rt);
            }
        } else if (strcmp(tag, "PTSTOP") == 0) {
            ds_dsmt_pt_stop_t st = {};
            st.x = strtof(next_field(&cur), nullptr);
            st.y = strtof(next_field(&cur), nullptr);
            st.z = strtof(next_field(&cur), nullptr);
            st.yaw_rad = strtof(next_field(&cur), nullptr);
            st.kind = (ds_pt_kind_t)strtoul(next_field(&cur), nullptr, 10);
            st.flags = (uint8_t)strtoul(next_field(&cur), nullptr, 10);
            st.name_off = str_pool_add(&pool, next_field(&cur));
            DS_VEC_PUSH(tile.pt_stops, tile.pt_stop_count, pt_stop_cap, st);
        } else if (strcmp(tag, "PTSCHED") == 0) {
            ds_dsmt_pt_sched_t sc = {};
            sc.route_uid = (uint32_t)strtoul(next_field(&cur), nullptr, 16);
            sc.first_dep_s = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            sc.night_headway_s = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            sc.start_time_s = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            sc.end_time_s = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            sc.total_time_s = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            DS_VEC_PUSH(tile.pt_scheds, tile.pt_sched_count, pt_sched_cap, sc);
        } else if (strcmp(tag, "PTDEP") == 0) {
            ds_dsmt_pt_stop_dep_t dp = {};
            dp.stop_idx = (uint32_t)strtoul(next_field(&cur), nullptr, 10);
            dp.route_uid = (uint32_t)strtoul(next_field(&cur), nullptr, 16);
            dp.kind = (ds_pt_kind_t)strtoul(next_field(&cur), nullptr, 10);
            dp.flags = (uint8_t)strtoul(next_field(&cur), nullptr, 10);
            dp.headway_s = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            dp.night_headway_s = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            dp.arrival_phase_s = (uint16_t)strtoul(next_field(&cur), nullptr, 10);
            dp.ref_off = str_pool_add(&pool, next_field(&cur));
            dp.dest_off = str_pool_add(&pool, next_field(&cur));
            DS_VEC_PUSH(tile.pt_stop_deps, tile.pt_stop_dep_count, pt_dep_cap, dp);
        }
    }
    fclose(fp);

    tile.strings = pool.data;
    tile.strings_len = pool.len;

    uint8_t *bin = nullptr;
    size_t bin_len = 0;
    ds_result_t res = ds_tile_serialize(&tile, &bin, &bin_len);
    if (res != DS_OK) {
        fprintf(stderr, "ds_tile_serialize failed (%d)\n", (int)res);
        ds_tile_free(&tile);
        return 1;
    }

    ds_tile_data_t verify = {};
    res = ds_tile_parse(bin, bin_len, &verify);
    if (res != DS_OK || verify.road_count != tile.road_count || verify.bldg_count != tile.bldg_count ||
        verify.vegt_count != tile.vegt_count || verify.prop_count != tile.prop_count ||
        verify.poi_count != tile.poi_count || verify.pt_route_count != tile.pt_route_count ||
        verify.pt_stop_count != tile.pt_stop_count || verify.pt_sched_count != tile.pt_sched_count ||
        verify.pt_stop_dep_count != tile.pt_stop_dep_count) {
        fprintf(stderr, "Round-trip verification failed (%d)\n", (int)res);
        free(bin);
        ds_tile_free(&verify);
        ds_tile_free(&tile);
        return 1;
    }
    ds_tile_free(&verify);

    FILE *out = fopen(argv[2], "wb");
    if (out == nullptr) {
        fprintf(stderr, "Failed to open output: %s\n", argv[2]);
        free(bin);
        ds_tile_free(&tile);
        return 1;
    }
    if (fwrite(bin, 1, bin_len, out) != bin_len) {
        fprintf(stderr, "Failed to write output: %s\n", argv[2]);
        fclose(out);
        free(bin);
        ds_tile_free(&tile);
        return 1;
    }
    fclose(out);
    free(bin);
    ds_tile_free(&tile);
    return 0;
}
