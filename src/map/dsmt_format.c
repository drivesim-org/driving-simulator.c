/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Binary .dsmt v1 tile serializer and parser */

#include "map/dsmt_format.h"

#include <stdlib.h>
#include <string.h>

/* IEEE 802.3 CRC32 (tableless bit-by-bit or 256-entry lazy table — compact & deterministic). */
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
    *tile = (ds_tile_data_t){};
}

const char *ds_tile_str(const ds_tile_data_t *tile, uint32_t offset) {
    if (tile == nullptr || tile->strings == nullptr || offset >= tile->strings_len) {
        return "";
    }
    return tile->strings + offset;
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
        }
        /* Unknown future chunks (DEMH, VEGT, PROP, POIS, ADDR, PTST) are safely skipped. */
    }

    return DS_OK;
}

ds_result_t ds_tile_serialize(const ds_tile_data_t *tile, uint8_t **out_buf, size_t *out_len) {
    if (tile == nullptr || out_buf == nullptr || out_len == nullptr) {
        return DS_ERR_INVALID_ARG;
    }

    const uint32_t chunk_count = 6U;
    size_t strt_len = 4U + (size_t)tile->strings_len;
    size_t road_len = 8U + (size_t)tile->road_count * 40U + (size_t)tile->road_pt_count * 12U;
    size_t bldg_len = 8U + (size_t)tile->bldg_count * 28U + (size_t)tile->bldg_pt_count * 8U;
    size_t sign_len = 4U + (size_t)tile->sign_count * 24U;
    size_t tlgt_len = 4U + (size_t)tile->tlight_count * 24U;
    size_t xing_len = 4U + (size_t)tile->xing_count * 24U;

    size_t dir_off = DSMT_HEADER_SIZE;
    size_t strt_off = dir_off + (size_t)chunk_count * DSMT_CHUNK_ENTRY_SIZE;
    size_t road_off = strt_off + strt_len;
    size_t bldg_off = road_off + road_len;
    size_t sign_off = bldg_off + bldg_len;
    size_t tlgt_off = sign_off + sign_len;
    size_t xing_off = tlgt_off + tlgt_len;
    size_t total_len = xing_off + xing_len;

    uint8_t *buf = calloc(1, total_len);
    if (buf == nullptr) return DS_ERR_OUT_OF_MEMORY;

    /* Chunk directory entries. */
    struct {
        const char *code;
        size_t off;
        size_t len;
    } dirs[6] = {
        {"STRT", strt_off, strt_len},
        {"ROAD", road_off, road_len},
        {"BLDG", bldg_off, bldg_len},
        {"SIGN", sign_off, sign_len},
        {"TLGT", tlgt_off, tlgt_len},
        {"XING", xing_off, xing_len},
    };
    for (uint32_t i = 0; i < chunk_count; ++i) {
        uint8_t *ent = buf + dir_off + (size_t)i * DSMT_CHUNK_ENTRY_SIZE;
        memcpy(ent, dirs[i].code, 4);
        wr_u32(ent + 4, 1U);
        wr_u32(ent + 8, (uint32_t)dirs[i].off);
        wr_u32(ent + 12, (uint32_t)dirs[i].len);
    }

    /* STRT */
    wr_u32(buf + strt_off, tile->strings_len);
    if (tile->strings_len > 0U && tile->strings != nullptr) {
        memcpy(buf + strt_off + 4, tile->strings, tile->strings_len);
    }

    /* ROAD */
    {
        uint8_t *p = buf + road_off;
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
        uint8_t *p = buf + bldg_off;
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
        uint8_t *p = buf + sign_off;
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
        uint8_t *p = buf + tlgt_off;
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
        uint8_t *p = buf + xing_off;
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

    /* Header (64 bytes) + CRC32 over payload. */
    uint32_t crc = ds_crc32(buf + DSMT_HEADER_SIZE, total_len - DSMT_HEADER_SIZE);
    buf[0] = DSMT_MAGIC_0;
    buf[1] = DSMT_MAGIC_1;
    buf[2] = DSMT_MAGIC_2;
    buf[3] = DSMT_MAGIC_3;
    wr_u16(buf + 4, DSMT_FORMAT_VERSION);
    wr_u16(buf + 6, tile->header.flags);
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
