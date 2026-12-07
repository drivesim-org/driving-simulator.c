/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Binary .dsmt v1 tile serializer, parser & DEM sampler */

#include "map/dsmt_format.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

uint32_t ds_crc32(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint32_t)data[i];
        for (int b = 0; b < 8; ++b) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1U);
            crc = (crc >> 1) ^ (0xEDB88320U & mask);
        }
    }
    return ~crc;
}

static uint16_t rd_u16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static int16_t rd_i16(const uint8_t *p) {
    return (int16_t)rd_u16(p);
}

static uint32_t rd_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd_u64(const uint8_t *p) {
    return (uint64_t)rd_u32(p) | ((uint64_t)rd_u32(p + 4) << 32);
}

static float rd_f32(const uint8_t *p) {
    uint32_t u = rd_u32(p);
    float f = 0.0f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static double rd_f64(const uint8_t *p) {
    uint64_t u = rd_u64(p);
    double d = 0.0;
    memcpy(&d, &u, sizeof(d));
    return d;
}

static void wr_u16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static void wr_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static void wr_u64(uint8_t *p, uint64_t v) {
    wr_u32(p, (uint32_t)(v & 0xFFFFFFFFU));
    wr_u32(p + 4, (uint32_t)(v >> 32));
}

static void wr_f32(uint8_t *p, float v) {
    uint32_t u = 0;
    memcpy(&u, &v, sizeof(u));
    wr_u32(p, u);
}

static void wr_f64(uint8_t *p, double v) {
    uint64_t u = 0;
    memcpy(&u, &v, sizeof(u));
    wr_u64(p, u);
}

void ds_tile_free(ds_tile_data_t *tile) {
    if (tile == nullptr) return;
    free(tile->strings);
    free(tile->roads);
    free(tile->road_pts);
    free(tile->bldgs);
    free(tile->bldg_pts);
    free(tile->signs);
    free(tile->tlights);
    free(tile->xings);
    free(tile->dem_heights);
    free(tile->vegts);
    free(tile->props);
    free(tile->pois);
    free(tile->pt_routes);
    free(tile->pt_pts);
    free(tile->pt_stops);
    free(tile->pt_scheds);
    free(tile->pt_stop_deps);
    *tile = (ds_tile_data_t){};
}

const char *ds_tile_str(const ds_tile_data_t *tile, uint32_t offset) {
    if (tile == nullptr || tile->strings == nullptr || offset >= tile->strings_len) {
        return "";
    }
    return tile->strings + offset;
}

float ds_tile_sample_elev(
    const ds_tile_data_t *tile,
    float lx,
    float lz,
    float *out_dh_dx,
    float *out_dh_dz
) {
    if (out_dh_dx) *out_dh_dx = 0.0f;
    if (out_dh_dz) *out_dh_dz = 0.0f;
    if (tile == nullptr || tile->dem_heights == nullptr || tile->dem_w < 2U || tile->dem_h < 2U) {
        return 0.0f;
    }

    float span_x = tile->header.max_x - tile->header.min_x;
    float span_z = tile->header.max_z - tile->header.min_z;
    if (span_x < 1.0f || span_z < 1.0f) return 0.0f;

    float fx = (lx - tile->header.min_x) / span_x;
    float fz = (lz - tile->header.min_z) / span_z;
    if (fx < 0.0f) fx = 0.0f;
    if (fx > 1.0f) fx = 1.0f;
    if (fz < 0.0f) fz = 0.0f;
    if (fz > 1.0f) fz = 1.0f;

    float gx = fx * (float)(tile->dem_w - 1U);
    float gz = fz * (float)(tile->dem_h - 1U);
    uint32_t ix = (uint32_t)gx;
    uint32_t iz = (uint32_t)gz;
    if (ix >= (uint32_t)tile->dem_w - 1U) ix = (uint32_t)tile->dem_w - 2U;
    if (iz >= (uint32_t)tile->dem_h - 1U) iz = (uint32_t)tile->dem_h - 2U;

    float tx = gx - (float)ix;
    float tz = gz - (float)iz;
    uint32_t w = tile->dem_w;

    float h00 = tile->dem_heights[iz * w + ix];
    float h10 = tile->dem_heights[iz * w + ix + 1U];
    float h01 = tile->dem_heights[(iz + 1U) * w + ix];
    float h11 = tile->dem_heights[(iz + 1U) * w + ix + 1U];

    float cell_x = span_x / (float)(tile->dem_w - 1U);
    float cell_z = span_z / (float)(tile->dem_h - 1U);

    if ((tile->header.flags & (DSMT_FLAG_CONFORMED_DEM | DSMT_FLAG_HVBG_TERRAIN)) != 0U) {
        /* Exact barycentric height matching emit_terrain() quad split along (0,0)-(1,1). */
        if (tx <= tz) {
            if (out_dh_dx) *out_dh_dx = (h11 - h01) / cell_x;
            if (out_dh_dz) *out_dh_dz = (h01 - h00) / cell_z;
            return (1.0f - tz) * h00 + (tz - tx) * h01 + tx * h11;
        }
        if (out_dh_dx) *out_dh_dx = (h10 - h00) / cell_x;
        if (out_dh_dz) *out_dh_dz = (h11 - h10) / cell_z;
        return (1.0f - tx) * h00 + (tx - tz) * h10 + tz * h11;
    }

    float hx0 = h00 + (h10 - h00) * tx;
    float hx1 = h01 + (h11 - h01) * tx;
    float h = hx0 + (hx1 - hx0) * tz;

    if (out_dh_dx) {
        float d0 = h10 - h00;
        float d1 = h11 - h01;
        *out_dh_dx = (d0 + (d1 - d0) * tz) / cell_x;
    }
    if (out_dh_dz) {
        *out_dh_dz = (hx1 - hx0) / cell_z;
    }
    return h;
}

static bool fourcc_eq(const uint8_t *p, const char code[4]) {
    return p[0] == (uint8_t)code[0] && p[1] == (uint8_t)code[1] &&
           p[2] == (uint8_t)code[2] && p[3] == (uint8_t)code[3];
}

ds_result_t ds_tile_parse(const uint8_t *buf, size_t len, ds_tile_data_t *out) {
    if (buf == nullptr || out == nullptr || len < DSMT_HEADER_SIZE) {
        return DS_ERR_INVALID_ARG;
    }
    *out = (ds_tile_data_t){};

    if (buf[0] != DSMT_MAGIC_0 || buf[1] != DSMT_MAGIC_1 ||
        buf[2] != DSMT_MAGIC_2 || buf[3] != DSMT_MAGIC_3) {
        return DS_ERR_FORMAT;
    }

    ds_dsmt_header_t *h = &out->header;
    h->version = rd_u16(buf + 4);
    if (h->version != DSMT_FORMAT_VERSION) {
        return DS_ERR_UNSUPPORTED;
    }
    h->flags = rd_u16(buf + 6);
    h->zoom = buf[8];
    h->country_iso[0] = (char)buf[9];
    h->country_iso[1] = (char)buf[10];
    h->country_iso[2] = (char)buf[11];
    h->country_iso[3] = '\0';
    h->tile_x = rd_u32(buf + 12);
    h->tile_y = rd_u32(buf + 16);
    h->origin_lat = rd_f64(buf + 20);
    h->origin_lon = rd_f64(buf + 28);
    h->min_x = rd_f32(buf + 36);
    h->max_x = rd_f32(buf + 40);
    h->min_z = rd_f32(buf + 44);
    h->max_z = rd_f32(buf + 48);
    h->chunk_count = rd_u32(buf + 52);
    h->payload_crc32 = rd_u32(buf + 56);

    uint32_t actual_crc = ds_crc32(buf + DSMT_HEADER_SIZE, len - DSMT_HEADER_SIZE);
    if (actual_crc != h->payload_crc32) {
        return DS_ERR_FORMAT;
    }

    size_t dir_bytes = (size_t)h->chunk_count * DSMT_CHUNK_ENTRY_SIZE;
    if (h->chunk_count > 64U || DSMT_HEADER_SIZE + dir_bytes > len) {
        return DS_ERR_FORMAT;
    }

    for (uint32_t ci = 0; ci < h->chunk_count; ++ci) {
        const uint8_t *ent = buf + DSMT_HEADER_SIZE + (size_t)ci * DSMT_CHUNK_ENTRY_SIZE;
        uint32_t chunk_off = rd_u32(ent + 8);
        uint32_t chunk_len = rd_u32(ent + 12);
        if ((size_t)chunk_off > len || (size_t)chunk_len > len - (size_t)chunk_off) {
            ds_tile_free(out);
            return DS_ERR_FORMAT;
        }
        const uint8_t *cp = buf + chunk_off;

        if (fourcc_eq(ent, "STRT")) {
            if (chunk_len < 4U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint32_t slen = rd_u32(cp);
            if ((size_t)slen + 4U > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            out->strings = malloc((size_t)slen + 1U);
            if (out->strings == nullptr) {
                ds_tile_free(out);
                return DS_ERR_OUT_OF_MEMORY;
            }
            if (slen > 0U) memcpy(out->strings, cp + 4, slen);
            out->strings[slen] = '\0';
            out->strings_len = slen;
        } else if (fourcc_eq(ent, "ROAD")) {
            if (chunk_len < 8U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint32_t rcnt = rd_u32(cp);
            uint32_t pcnt = rd_u32(cp + 4);
            size_t needed = 8U + (size_t)rcnt * 40U + (size_t)pcnt * 12U;
            if (needed > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            if (rcnt > 0U) {
                out->roads = calloc(rcnt, sizeof(ds_dsmt_road_t));
                if (out->roads == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            if (pcnt > 0U) {
                out->road_pts = calloc(pcnt, sizeof(ds_dsmt_pt3_t));
                if (out->road_pts == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            const uint8_t *p = cp + 8;
            for (uint32_t i = 0; i < rcnt; ++i) {
                ds_dsmt_road_t *r = &out->roads[i];
                r->osm_id = rd_u64(p + 0);
                r->name_off = rd_u32(p + 8);
                r->ref_off = rd_u32(p + 12);
                r->first_pt = rd_u32(p + 16);
                r->pt_count = rd_u32(p + 20);
                r->road_class = (ds_road_class_t)p[24];
                r->surface = (ds_surface_t)p[25];
                r->lanes_fwd = p[26];
                r->lanes_bwd = p[27];
                r->speed_limit_kmh = rd_u16(p + 28);
                r->flags = rd_u16(p + 30);
                r->width_m = rd_f32(p + 32);
                if (r->first_pt > pcnt || r->pt_count > pcnt - r->first_pt) {
                    ds_tile_free(out);
                    return DS_ERR_FORMAT;
                }
                p += 40;
            }
            for (uint32_t i = 0; i < pcnt; ++i) {
                out->road_pts[i].x = rd_f32(p + 0);
                out->road_pts[i].y = rd_f32(p + 4);
                out->road_pts[i].z = rd_f32(p + 8);
                p += 12;
            }
            out->road_count = rcnt;
            out->road_pt_count = pcnt;
        } else if (fourcc_eq(ent, "BLDG")) {
            if (chunk_len < 8U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint32_t bcnt = rd_u32(cp);
            uint32_t pcnt = rd_u32(cp + 4);
            size_t needed = 8U + (size_t)bcnt * 28U + (size_t)pcnt * 8U;
            if (needed > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            if (bcnt > 0U) {
                out->bldgs = calloc(bcnt, sizeof(ds_dsmt_bldg_t));
                if (out->bldgs == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            if (pcnt > 0U) {
                out->bldg_pts = calloc(pcnt, sizeof(ds_dsmt_pt2_t));
                if (out->bldg_pts == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            const uint8_t *p = cp + 8;
            for (uint32_t i = 0; i < bcnt; ++i) {
                ds_dsmt_bldg_t *b = &out->bldgs[i];
                b->first_pt = rd_u32(p + 0);
                b->pt_count = rd_u32(p + 4);
                b->base_y = rd_f32(p + 8);
                b->height_m = rd_f32(p + 12);
                b->levels = p[16];
                b->roof_shape = (ds_roof_shape_t)p[17];
                b->bldg_type = p[18];
                b->flags = p[19];
                b->color_rgb = rd_u32(p + 20);
                b->name_off = rd_u32(p + 24);
                if (b->first_pt > pcnt || b->pt_count > pcnt - b->first_pt) {
                    ds_tile_free(out);
                    return DS_ERR_FORMAT;
                }
                p += 28;
            }
            for (uint32_t i = 0; i < pcnt; ++i) {
                out->bldg_pts[i].x = rd_f32(p + 0);
                out->bldg_pts[i].z = rd_f32(p + 4);
                p += 8;
            }
            out->bldg_count = bcnt;
            out->bldg_pt_count = pcnt;
        } else if (fourcc_eq(ent, "SIGN")) {
            if (chunk_len < 4U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint32_t scnt = rd_u32(cp);
            if (4U + (size_t)scnt * 24U > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            if (scnt > 0U) {
                out->signs = calloc(scnt, sizeof(ds_dsmt_sign_t));
                if (out->signs == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            const uint8_t *p = cp + 4;
            for (uint32_t i = 0; i < scnt; ++i) {
                ds_dsmt_sign_t *s = &out->signs[i];
                s->x = rd_f32(p + 0);
                s->y = rd_f32(p + 4);
                s->z = rd_f32(p + 8);
                s->yaw_rad = rd_f32(p + 12);
                s->code_off = rd_u32(p + 16);
                s->param = rd_i16(p + 20);
                s->kind = (ds_sign_kind_t)p[22];
                s->flags = p[23];
                p += 24;
            }
            out->sign_count = scnt;
        } else if (fourcc_eq(ent, "TLGT")) {
            if (chunk_len < 4U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint32_t tcnt = rd_u32(cp);
            if (4U + (size_t)tcnt * 24U > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            if (tcnt > 0U) {
                out->tlights = calloc(tcnt, sizeof(ds_dsmt_tlight_t));
                if (out->tlights == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            const uint8_t *p = cp + 4;
            for (uint32_t i = 0; i < tcnt; ++i) {
                ds_dsmt_tlight_t *t = &out->tlights[i];
                t->x = rd_f32(p + 0);
                t->y = rd_f32(p + 4);
                t->z = rd_f32(p + 8);
                t->yaw_rad = rd_f32(p + 12);
                t->intersection_id = rd_u32(p + 16);
                t->phase_group = p[20];
                t->signal_type = (ds_tlight_type_t)p[21];
                p += 24;
            }
            out->tlight_count = tcnt;
        } else if (fourcc_eq(ent, "XING")) {
            if (chunk_len < 4U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint32_t xcnt = rd_u32(cp);
            if (4U + (size_t)xcnt * 24U > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            if (xcnt > 0U) {
                out->xings = calloc(xcnt, sizeof(ds_dsmt_xing_t));
                if (out->xings == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            const uint8_t *p = cp + 4;
            for (uint32_t i = 0; i < xcnt; ++i) {
                ds_dsmt_xing_t *x = &out->xings[i];
                x->x = rd_f32(p + 0);
                x->y = rd_f32(p + 4);
                x->z = rd_f32(p + 8);
                x->yaw_rad = rd_f32(p + 12);
                x->width_m = rd_f32(p + 16);
                x->kind = (ds_xing_kind_t)p[20];
                p += 24;
            }
            out->xing_count = xcnt;
        } else if (fourcc_eq(ent, "DEMH")) {
            if (chunk_len < 4U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint16_t dw = rd_u16(cp + 0);
            uint16_t dh = rd_u16(cp + 2);
            size_t cnt = (size_t)dw * (size_t)dh;
            if (dw > 257U || dh > 257U || 4U + cnt * 4U > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            if (cnt > 0U) {
                out->dem_heights = calloc(cnt, sizeof(float));
                if (out->dem_heights == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
                const uint8_t *p = cp + 4;
                for (size_t i = 0; i < cnt; ++i) {
                    out->dem_heights[i] = rd_f32(p);
                    p += 4;
                }
                out->dem_w = dw;
                out->dem_h = dh;
            }
        } else if (fourcc_eq(ent, "VEGT")) {
            if (chunk_len < 4U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint32_t vcnt = rd_u32(cp);
            if (4U + (size_t)vcnt * 24U > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            if (vcnt > 0U) {
                out->vegts = calloc(vcnt, sizeof(ds_dsmt_vegt_t));
                if (out->vegts == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
                const uint8_t *p = cp + 4;
                for (uint32_t i = 0; i < vcnt; ++i) {
                    out->vegts[i].x = rd_f32(p + 0);
                    out->vegts[i].y = rd_f32(p + 4);
                    out->vegts[i].z = rd_f32(p + 8);
                    out->vegts[i].scale = rd_f32(p + 12);
                    out->vegts[i].yaw_rad = rd_f32(p + 16);
                    out->vegts[i].kind = (ds_vegt_kind_t)p[20];
                    p += 24;
                }
            }
            out->vegt_count = vcnt;
        } else if (fourcc_eq(ent, "PROP")) {
            if (chunk_len < 4U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint32_t pcnt = rd_u32(cp);
            if (4U + (size_t)pcnt * 20U > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            if (pcnt > 0U) {
                out->props = calloc(pcnt, sizeof(ds_dsmt_prop_t));
                if (out->props == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
                const uint8_t *p = cp + 4;
                for (uint32_t i = 0; i < pcnt; ++i) {
                    out->props[i].x = rd_f32(p + 0);
                    out->props[i].y = rd_f32(p + 4);
                    out->props[i].z = rd_f32(p + 8);
                    out->props[i].yaw_rad = rd_f32(p + 12);
                    out->props[i].kind = (ds_prop_kind_t)p[16];
                    p += 20;
                }
            }
            out->prop_count = pcnt;
        } else if (fourcc_eq(ent, "POIS")) {
            if (chunk_len < 4U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint32_t ocnt = rd_u32(cp);
            if (4U + (size_t)ocnt * 20U > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            if (ocnt > 0U) {
                out->pois = calloc(ocnt, sizeof(ds_dsmt_poi_t));
                if (out->pois == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
                const uint8_t *p = cp + 4;
                for (uint32_t i = 0; i < ocnt; ++i) {
                    out->pois[i].x = rd_f32(p + 0);
                    out->pois[i].y = rd_f32(p + 4);
                    out->pois[i].z = rd_f32(p + 8);
                    out->pois[i].name_off = rd_u32(p + 12);
                    out->pois[i].category = (ds_poi_cat_t)p[16];
                    p += 20;
                }
            }
            out->poi_count = ocnt;
        } else if (fourcc_eq(ent, "PTST")) {
            if (chunk_len < 12U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint32_t rcnt = rd_u32(cp + 0);
            uint32_t pcnt = rd_u32(cp + 4);
            uint32_t scnt = rd_u32(cp + 8);
            size_t needed = 12U + (size_t)rcnt * 24U + (size_t)pcnt * 12U + (size_t)scnt * 24U;
            if (needed > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            if (rcnt > 0U) {
                out->pt_routes = calloc(rcnt, sizeof(ds_dsmt_pt_route_t));
                if (out->pt_routes == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            if (pcnt > 0U) {
                out->pt_pts = calloc(pcnt, sizeof(ds_dsmt_pt3_t));
                if (out->pt_pts == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            if (scnt > 0U) {
                out->pt_stops = calloc(scnt, sizeof(ds_dsmt_pt_stop_t));
                if (out->pt_stops == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            const uint8_t *p = cp + 12;
            for (uint32_t i = 0; i < rcnt; ++i) {
                ds_dsmt_pt_route_t *rt = &out->pt_routes[i];
                rt->ref_off = rd_u32(p + 0);
                rt->dest_off = rd_u32(p + 4);
                rt->first_pt = rd_u32(p + 8);
                rt->pt_count = rd_u32(p + 12);
                rt->headway_s = rd_u16(p + 16);
                rt->kind = (ds_pt_kind_t)p[18];
                rt->flags = p[19];
                rt->color_rgb = rd_u32(p + 20);
                if (rt->first_pt > pcnt || rt->pt_count > pcnt - rt->first_pt) {
                    ds_tile_free(out);
                    return DS_ERR_FORMAT;
                }
                p += 24;
            }
            for (uint32_t i = 0; i < pcnt; ++i) {
                out->pt_pts[i].x = rd_f32(p + 0);
                out->pt_pts[i].y = rd_f32(p + 4);
                out->pt_pts[i].z = rd_f32(p + 8);
                p += 12;
            }
            for (uint32_t i = 0; i < scnt; ++i) {
                ds_dsmt_pt_stop_t *st = &out->pt_stops[i];
                st->x = rd_f32(p + 0);
                st->y = rd_f32(p + 4);
                st->z = rd_f32(p + 8);
                st->yaw_rad = rd_f32(p + 12);
                st->name_off = rd_u32(p + 16);
                st->kind = (ds_pt_kind_t)p[20];
                st->flags = p[21];
                p += 24;
            }
            out->pt_route_count = rcnt;
            out->pt_pt_count = pcnt;
            out->pt_stop_count = scnt;
        } else if (fourcc_eq(ent, "PTSH")) {
            if (chunk_len < 8U) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            uint32_t sh_cnt = rd_u32(cp + 0);
            uint32_t dep_cnt = rd_u32(cp + 4);
            size_t needed = 8U + (size_t)sh_cnt * 16U + (size_t)dep_cnt * 24U;
            if (needed > chunk_len) {
                ds_tile_free(out);
                return DS_ERR_FORMAT;
            }
            if (sh_cnt > 0U) {
                out->pt_scheds = calloc(sh_cnt, sizeof(ds_dsmt_pt_sched_t));
                if (out->pt_scheds == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            if (dep_cnt > 0U) {
                out->pt_stop_deps = calloc(dep_cnt, sizeof(ds_dsmt_pt_stop_dep_t));
                if (out->pt_stop_deps == nullptr) {
                    ds_tile_free(out);
                    return DS_ERR_OUT_OF_MEMORY;
                }
            }
            const uint8_t *p = cp + 8;
            for (uint32_t i = 0; i < sh_cnt; ++i) {
                ds_dsmt_pt_sched_t *sc = &out->pt_scheds[i];
                sc->route_uid = rd_u32(p + 0);
                sc->first_dep_s = rd_u16(p + 4);
                sc->night_headway_s = rd_u16(p + 6);
                sc->start_time_s = rd_u16(p + 8);
                sc->end_time_s = rd_u16(p + 10);
                sc->total_time_s = rd_u16(p + 12);
                sc->reserved = rd_u16(p + 14);
                p += 16;
            }
            for (uint32_t i = 0; i < dep_cnt; ++i) {
                ds_dsmt_pt_stop_dep_t *dp = &out->pt_stop_deps[i];
                dp->stop_idx = rd_u32(p + 0);
                dp->route_uid = rd_u32(p + 4);
                dp->ref_off = rd_u32(p + 8);
                dp->dest_off = rd_u32(p + 12);
                dp->headway_s = rd_u16(p + 16);
                dp->night_headway_s = rd_u16(p + 18);
                dp->arrival_phase_s = rd_u16(p + 20);
                dp->kind = (ds_pt_kind_t)p[22];
                dp->flags = p[23];
                p += 24;
            }
            out->pt_sched_count = sh_cnt;
            out->pt_stop_dep_count = dep_cnt;
        }
    }

    return DS_OK;
}

ds_result_t ds_tile_serialize(const ds_tile_data_t *tile, uint8_t **out_buf, size_t *out_len) {
    if (tile == nullptr || out_buf == nullptr || out_len == nullptr) {
        return DS_ERR_INVALID_ARG;
    }

    bool has_dem = (tile->dem_heights != nullptr && tile->dem_w >= 2U && tile->dem_h >= 2U);
    bool has_vegt = (tile->vegt_count > 0U && tile->vegts != nullptr);
    bool has_prop = (tile->prop_count > 0U && tile->props != nullptr);
    bool has_pois = (tile->poi_count > 0U && tile->pois != nullptr);
    bool has_ptst = ((tile->pt_route_count > 0U && tile->pt_routes != nullptr) ||
                     (tile->pt_stop_count > 0U && tile->pt_stops != nullptr));
    bool has_ptsh = ((tile->pt_sched_count > 0U && tile->pt_scheds != nullptr) ||
                     (tile->pt_stop_dep_count > 0U && tile->pt_stop_deps != nullptr));

    struct {
        const char *code;
        size_t off;
        size_t len;
    } dirs[12];
    uint32_t chunk_count = 0;

    dirs[chunk_count++] = (typeof(dirs[0])){"STRT", 0, 4U + (size_t)tile->strings_len};
    dirs[chunk_count++] = (typeof(dirs[0])){"ROAD", 0, 8U + (size_t)tile->road_count * 40U + (size_t)tile->road_pt_count * 12U};
    dirs[chunk_count++] = (typeof(dirs[0])){"BLDG", 0, 8U + (size_t)tile->bldg_count * 28U + (size_t)tile->bldg_pt_count * 8U};
    dirs[chunk_count++] = (typeof(dirs[0])){"SIGN", 0, 4U + (size_t)tile->sign_count * 24U};
    dirs[chunk_count++] = (typeof(dirs[0])){"TLGT", 0, 4U + (size_t)tile->tlight_count * 24U};
    dirs[chunk_count++] = (typeof(dirs[0])){"XING", 0, 4U + (size_t)tile->xing_count * 24U};
    if (has_dem) {
        dirs[chunk_count++] = (typeof(dirs[0])){"DEMH", 0, 4U + (size_t)tile->dem_w * (size_t)tile->dem_h * 4U};
    }
    if (has_vegt) {
        dirs[chunk_count++] = (typeof(dirs[0])){"VEGT", 0, 4U + (size_t)tile->vegt_count * 24U};
    }
    if (has_prop) {
        dirs[chunk_count++] = (typeof(dirs[0])){"PROP", 0, 4U + (size_t)tile->prop_count * 20U};
    }
    if (has_pois) {
        dirs[chunk_count++] = (typeof(dirs[0])){"POIS", 0, 4U + (size_t)tile->poi_count * 20U};
    }
    if (has_ptst) {
        dirs[chunk_count++] = (typeof(dirs[0])){
            "PTST", 0,
            12U + (size_t)tile->pt_route_count * 24U + (size_t)tile->pt_pt_count * 12U + (size_t)tile->pt_stop_count * 24U
        };
    }
    if (has_ptsh) {
        dirs[chunk_count++] = (typeof(dirs[0])){
            "PTSH", 0,
            8U + (size_t)tile->pt_sched_count * 16U + (size_t)tile->pt_stop_dep_count * 24U
        };
    }

    size_t cur_off = DSMT_HEADER_SIZE + (size_t)chunk_count * DSMT_CHUNK_ENTRY_SIZE;
    for (uint32_t i = 0; i < chunk_count; ++i) {
        dirs[i].off = cur_off;
        cur_off += dirs[i].len;
    }
    size_t total_len = cur_off;

    uint8_t *buf = calloc(1, total_len);
    if (buf == nullptr) return DS_ERR_OUT_OF_MEMORY;

    for (uint32_t i = 0; i < chunk_count; ++i) {
        uint8_t *ent = buf + DSMT_HEADER_SIZE + (size_t)i * DSMT_CHUNK_ENTRY_SIZE;
        memcpy(ent, dirs[i].code, 4);
        wr_u32(ent + 4, 1U);
        wr_u32(ent + 8, (uint32_t)dirs[i].off);
        wr_u32(ent + 12, (uint32_t)dirs[i].len);
    }

    /* Emit chunks by directory order. */
    uint32_t ci = 0;

    /* STRT */
    {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u32(p, tile->strings_len);
        if (tile->strings_len > 0U && tile->strings != nullptr) {
            memcpy(p + 4, tile->strings, tile->strings_len);
        }
    }

    /* ROAD */
    {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u32(p, tile->road_count);
        wr_u32(p + 4, tile->road_pt_count);
        p += 8;
        for (uint32_t i = 0; i < tile->road_count; ++i) {
            const ds_dsmt_road_t *r = &tile->roads[i];
            wr_u64(p + 0, r->osm_id);
            wr_u32(p + 8, r->name_off);
            wr_u32(p + 12, r->ref_off);
            wr_u32(p + 16, r->first_pt);
            wr_u32(p + 20, r->pt_count);
            p[24] = (uint8_t)r->road_class;
            p[25] = (uint8_t)r->surface;
            p[26] = r->lanes_fwd;
            p[27] = r->lanes_bwd;
            wr_u16(p + 28, r->speed_limit_kmh);
            wr_u16(p + 30, r->flags);
            wr_f32(p + 32, r->width_m);
            wr_f32(p + 36, 0.0f);
            p += 40;
        }
        for (uint32_t i = 0; i < tile->road_pt_count; ++i) {
            wr_f32(p + 0, tile->road_pts[i].x);
            wr_f32(p + 4, tile->road_pts[i].y);
            wr_f32(p + 8, tile->road_pts[i].z);
            p += 12;
        }
    }

    /* BLDG */
    {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u32(p, tile->bldg_count);
        wr_u32(p + 4, tile->bldg_pt_count);
        p += 8;
        for (uint32_t i = 0; i < tile->bldg_count; ++i) {
            const ds_dsmt_bldg_t *b = &tile->bldgs[i];
            wr_u32(p + 0, b->first_pt);
            wr_u32(p + 4, b->pt_count);
            wr_f32(p + 8, b->base_y);
            wr_f32(p + 12, b->height_m);
            p[16] = b->levels;
            p[17] = (uint8_t)b->roof_shape;
            p[18] = b->bldg_type;
            p[19] = b->flags;
            wr_u32(p + 20, b->color_rgb);
            wr_u32(p + 24, b->name_off);
            p += 28;
        }
        for (uint32_t i = 0; i < tile->bldg_pt_count; ++i) {
            wr_f32(p + 0, tile->bldg_pts[i].x);
            wr_f32(p + 4, tile->bldg_pts[i].z);
            p += 8;
        }
    }

    /* SIGN */
    {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u32(p, tile->sign_count);
        p += 4;
        for (uint32_t i = 0; i < tile->sign_count; ++i) {
            const ds_dsmt_sign_t *s = &tile->signs[i];
            wr_f32(p + 0, s->x);
            wr_f32(p + 4, s->y);
            wr_f32(p + 8, s->z);
            wr_f32(p + 12, s->yaw_rad);
            wr_u32(p + 16, s->code_off);
            wr_u16(p + 20, (uint16_t)s->param);
            p[22] = (uint8_t)s->kind;
            p[23] = s->flags;
            p += 24;
        }
    }

    /* TLGT */
    {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u32(p, tile->tlight_count);
        p += 4;
        for (uint32_t i = 0; i < tile->tlight_count; ++i) {
            const ds_dsmt_tlight_t *t = &tile->tlights[i];
            wr_f32(p + 0, t->x);
            wr_f32(p + 4, t->y);
            wr_f32(p + 8, t->z);
            wr_f32(p + 12, t->yaw_rad);
            wr_u32(p + 16, t->intersection_id);
            p[20] = t->phase_group;
            p[21] = (uint8_t)t->signal_type;
            p += 24;
        }
    }

    /* XING */
    {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u32(p, tile->xing_count);
        p += 4;
        for (uint32_t i = 0; i < tile->xing_count; ++i) {
            const ds_dsmt_xing_t *x = &tile->xings[i];
            wr_f32(p + 0, x->x);
            wr_f32(p + 4, x->y);
            wr_f32(p + 8, x->z);
            wr_f32(p + 12, x->yaw_rad);
            wr_f32(p + 16, x->width_m);
            p[20] = (uint8_t)x->kind;
            p += 24;
        }
    }

    /* DEMH */
    if (has_dem) {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u16(p + 0, tile->dem_w);
        wr_u16(p + 2, tile->dem_h);
        p += 4;
        size_t cnt = (size_t)tile->dem_w * (size_t)tile->dem_h;
        for (size_t i = 0; i < cnt; ++i) {
            wr_f32(p, tile->dem_heights[i]);
            p += 4;
        }
    }

    /* VEGT */
    if (has_vegt) {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u32(p, tile->vegt_count);
        p += 4;
        for (uint32_t i = 0; i < tile->vegt_count; ++i) {
            const ds_dsmt_vegt_t *v = &tile->vegts[i];
            wr_f32(p + 0, v->x);
            wr_f32(p + 4, v->y);
            wr_f32(p + 8, v->z);
            wr_f32(p + 12, v->scale);
            wr_f32(p + 16, v->yaw_rad);
            p[20] = (uint8_t)v->kind;
            p += 24;
        }
    }

    /* PROP */
    if (has_prop) {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u32(p, tile->prop_count);
        p += 4;
        for (uint32_t i = 0; i < tile->prop_count; ++i) {
            const ds_dsmt_prop_t *pr = &tile->props[i];
            wr_f32(p + 0, pr->x);
            wr_f32(p + 4, pr->y);
            wr_f32(p + 8, pr->z);
            wr_f32(p + 12, pr->yaw_rad);
            p[16] = (uint8_t)pr->kind;
            p += 20;
        }
    }

    /* POIS */
    if (has_pois) {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u32(p, tile->poi_count);
        p += 4;
        for (uint32_t i = 0; i < tile->poi_count; ++i) {
            const ds_dsmt_poi_t *o = &tile->pois[i];
            wr_f32(p + 0, o->x);
            wr_f32(p + 4, o->y);
            wr_f32(p + 8, o->z);
            wr_u32(p + 12, o->name_off);
            p[16] = (uint8_t)o->category;
            p += 20;
        }
    }

    /* PTST */
    if (has_ptst) {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u32(p + 0, tile->pt_route_count);
        wr_u32(p + 4, tile->pt_pt_count);
        wr_u32(p + 8, tile->pt_stop_count);
        p += 12;
        for (uint32_t i = 0; i < tile->pt_route_count; ++i) {
            const ds_dsmt_pt_route_t *rt = &tile->pt_routes[i];
            wr_u32(p + 0, rt->ref_off);
            wr_u32(p + 4, rt->dest_off);
            wr_u32(p + 8, rt->first_pt);
            wr_u32(p + 12, rt->pt_count);
            wr_u16(p + 16, rt->headway_s);
            p[18] = (uint8_t)rt->kind;
            p[19] = rt->flags;
            wr_u32(p + 20, rt->color_rgb);
            p += 24;
        }
        for (uint32_t i = 0; i < tile->pt_pt_count; ++i) {
            wr_f32(p + 0, tile->pt_pts[i].x);
            wr_f32(p + 4, tile->pt_pts[i].y);
            wr_f32(p + 8, tile->pt_pts[i].z);
            p += 12;
        }
        for (uint32_t i = 0; i < tile->pt_stop_count; ++i) {
            const ds_dsmt_pt_stop_t *st = &tile->pt_stops[i];
            wr_f32(p + 0, st->x);
            wr_f32(p + 4, st->y);
            wr_f32(p + 8, st->z);
            wr_f32(p + 12, st->yaw_rad);
            wr_u32(p + 16, st->name_off);
            p[20] = (uint8_t)st->kind;
            p[21] = st->flags;
            p[22] = 0U;
            p[23] = 0U;
            p += 24;
        }
    }

    /* PTSH */
    if (has_ptsh) {
        uint8_t *p = buf + dirs[ci++].off;
        wr_u32(p + 0, tile->pt_sched_count);
        wr_u32(p + 4, tile->pt_stop_dep_count);
        p += 8;
        for (uint32_t i = 0; i < tile->pt_sched_count; ++i) {
            const ds_dsmt_pt_sched_t *sc = &tile->pt_scheds[i];
            wr_u32(p + 0, sc->route_uid);
            wr_u16(p + 4, sc->first_dep_s);
            wr_u16(p + 6, sc->night_headway_s);
            wr_u16(p + 8, sc->start_time_s);
            wr_u16(p + 10, sc->end_time_s);
            wr_u16(p + 12, sc->total_time_s);
            wr_u16(p + 14, sc->reserved);
            p += 16;
        }
        for (uint32_t i = 0; i < tile->pt_stop_dep_count; ++i) {
            const ds_dsmt_pt_stop_dep_t *dp = &tile->pt_stop_deps[i];
            wr_u32(p + 0, dp->stop_idx);
            wr_u32(p + 4, dp->route_uid);
            wr_u32(p + 8, dp->ref_off);
            wr_u32(p + 12, dp->dest_off);
            wr_u16(p + 16, dp->headway_s);
            wr_u16(p + 18, dp->night_headway_s);
            wr_u16(p + 20, dp->arrival_phase_s);
            p[22] = (uint8_t)dp->kind;
            p[23] = dp->flags;
            p += 24;
        }
    }

    uint32_t crc = ds_crc32(buf + DSMT_HEADER_SIZE, total_len - DSMT_HEADER_SIZE);
    buf[0] = DSMT_MAGIC_0;
    buf[1] = DSMT_MAGIC_1;
    buf[2] = DSMT_MAGIC_2;
    buf[3] = DSMT_MAGIC_3;
    wr_u16(buf + 4, DSMT_FORMAT_VERSION);
    wr_u16(
        buf + 6,
        (uint16_t)(tile->header.flags |
                   (has_dem ? (uint16_t)DSMT_FLAG_HAS_DEMH : 0U) |
                   (has_ptst ? (uint16_t)DSMT_FLAG_HAS_PTST : 0U) |
                   (has_ptsh ? (uint16_t)DSMT_FLAG_HAS_PTSH : 0U))
    );
    buf[8] = tile->header.zoom;
    buf[9] = (uint8_t)tile->header.country_iso[0];
    buf[10] = (uint8_t)tile->header.country_iso[1];
    buf[11] = (uint8_t)tile->header.country_iso[2];
    wr_u32(buf + 12, tile->header.tile_x);
    wr_u32(buf + 16, tile->header.tile_y);
    wr_f64(buf + 20, tile->header.origin_lat);
    wr_f64(buf + 28, tile->header.origin_lon);
    wr_f32(buf + 36, tile->header.min_x);
    wr_f32(buf + 40, tile->header.max_x);
    wr_f32(buf + 44, tile->header.min_z);
    wr_f32(buf + 48, tile->header.max_z);
    wr_u32(buf + 52, chunk_count);
    wr_u32(buf + 56, crc);
    wr_u32(buf + 60, 0U);

    *out_buf = buf;
    *out_len = total_len;
    return DS_OK;
}
