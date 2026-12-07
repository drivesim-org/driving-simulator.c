/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Async CORS .dsmt v1 tile & DOP20 satellite orthophoto streamer */

#include "map/tile_loader.h"

#ifdef __EMSCRIPTEN__

#include "map/road_surface.h"
#include "render/glb_loader.h"
#include <emscripten/fetch.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    ds_tile_manager_t *mgr;
    int slot_idx;
    ds_tile_id_t expected_id;
    bool is_fallback;
} ds_tile_fetch_ctx_t;

static void destroy_slot_resources(ds_tile_slot_t *slot) {
    ds_tile_free(&slot->data);
    ds_tile_gpu_destroy(&slot->gpu);
    if (slot->sat_tex != 0) {
        glDeleteTextures(1, &slot->sat_tex);
        slot->sat_tex = 0;
    }
    slot->sat_state = 0;
}

static void request_satellite(ds_tile_manager_t *mgr, int slot_idx, bool fallback);

static void on_sat_loaded(emscripten_fetch_t *fetch) {
    ds_tile_fetch_ctx_t *ctx = (ds_tile_fetch_ctx_t *)fetch->userData;
    if (ctx != nullptr && ctx->mgr != nullptr && ctx->slot_idx >= 0 && ctx->slot_idx < DS_TILE_CACHE_SLOTS) {
        ds_tile_slot_t *slot = &ctx->mgr->slots[ctx->slot_idx];
        if (slot->state == DS_TILE_READY &&
            slot->id.zoom == ctx->expected_id.zoom &&
            slot->id.x == ctx->expected_id.x &&
            slot->id.y == ctx->expected_id.y) {
            if (fetch->numBytes > 512) {
                GLuint tex = ds_gl_texture_from_png((const uint8_t *)fetch->data, (size_t)fetch->numBytes, false);
                if (tex != 0) {
                    if (slot->sat_tex != 0) glDeleteTextures(1, &slot->sat_tex);
                    slot->sat_tex = tex;
                    slot->sat_state = 2;
                } else if (!ctx->is_fallback) {
                    request_satellite(ctx->mgr, ctx->slot_idx, true);
                } else {
                    slot->sat_state = 3;
                }
            } else if (!ctx->is_fallback) {
                request_satellite(ctx->mgr, ctx->slot_idx, true);
            } else {
                slot->sat_state = 3;
            }
        }
    }
    free(ctx);
    emscripten_fetch_close(fetch);
}

static void on_sat_failed(emscripten_fetch_t *fetch) {
    ds_tile_fetch_ctx_t *ctx = (ds_tile_fetch_ctx_t *)fetch->userData;
    if (ctx != nullptr && ctx->mgr != nullptr && ctx->slot_idx >= 0 && ctx->slot_idx < DS_TILE_CACHE_SLOTS) {
        ds_tile_slot_t *slot = &ctx->mgr->slots[ctx->slot_idx];
        if (slot->state == DS_TILE_READY &&
            slot->id.x == ctx->expected_id.x &&
            slot->id.y == ctx->expected_id.y) {
            if (!ctx->is_fallback) {
                request_satellite(ctx->mgr, ctx->slot_idx, true);
            } else {
                slot->sat_state = 3;
            }
        }
    }
    free(ctx);
    emscripten_fetch_close(fetch);
}

/* Convert WGS84 lat/lon to Web Mercator EPSG:3857 meters for Hesse DOP20 WMS GetMap. */
static void wgs84_to_mercator(double lat, double lon, double *out_x, double *out_y) {
    *out_x = lon * 20037508.342789244 / 180.0;
    double rad = lat * DS_DEG2RAD;
    *out_y = log(tan(DS_PI * 0.25 + rad * 0.5)) * 6378137.0;
}

static void request_satellite(ds_tile_manager_t *mgr, int slot_idx, bool fallback) {
    ds_tile_slot_t *slot = &mgr->slots[slot_idx];
    if (slot->state != DS_TILE_READY) return;
    slot->sat_state = 1;

    ds_tile_fetch_ctx_t *ctx = malloc(sizeof(ds_tile_fetch_ctx_t));
    if (ctx == nullptr) {
        slot->sat_state = 0;
        return;
    }
    ctx->mgr = mgr;
    ctx->slot_idx = slot_idx;
    ctx->expected_id = slot->id;
    ctx->is_fallback = fallback;

    ds_geo_bounds_t b = ds_tile_bounds(slot->id);
    bool in_hesse = (b.min_lat >= 49.3 && b.max_lat <= 51.7 && b.min_lon >= 7.7 && b.max_lon <= 10.3);

    char url[512];
    if (!fallback && in_hesse) {
        /* Open Hesse Geodatenservice DOP20 aerial orthophoto (CORS enabled, crisp 20cm/px). */
        double minx = 0, miny = 0, maxx = 0, maxy = 0;
        wgs84_to_mercator(b.min_lat, b.min_lon, &minx, &miny);
        wgs84_to_mercator(b.max_lat, b.max_lon, &maxx, &maxy);
        snprintf(
            url, sizeof(url),
            "https://www.gds-srv.hessen.de/cgi-bin/lika-services/ogc-free-images.ows"
            "?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap&LAYERS=he_dop_rgb&STYLES="
            "&CRS=EPSG:3857&BBOX=%.2f,%.2f,%.2f,%.2f&WIDTH=512&HEIGHT=512&FORMAT=image/jpeg",
            minx, miny, maxx, maxy
        );
    } else {
        /* Global open fallback: Esri World Imagery Slippy tile (CORS enabled). */
        ctx->is_fallback = true;
        snprintf(
            url, sizeof(url),
            "https://server.arcgisonline.com/ArcGIS/rest/services/World_Imagery/MapServer/tile/%u/%u/%u",
            (unsigned)slot->id.zoom, slot->id.y, slot->id.x
        );
    }

    emscripten_fetch_attr_t attr;
    emscripten_fetch_attr_init(&attr);
    strcpy(attr.requestMethod, "GET");
    attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY;
    attr.onsuccess = on_sat_loaded;
    attr.onerror = on_sat_failed;
    attr.userData = ctx;
    emscripten_fetch(&attr, url);
}

static void on_tile_loaded(emscripten_fetch_t *fetch) {
    ds_tile_fetch_ctx_t *ctx = (ds_tile_fetch_ctx_t *)fetch->userData;
    if (ctx != nullptr && ctx->mgr != nullptr && ctx->slot_idx >= 0 && ctx->slot_idx < DS_TILE_CACHE_SLOTS) {
        ds_tile_slot_t *slot = &ctx->mgr->slots[ctx->slot_idx];
        if (slot->state == DS_TILE_LOADING &&
            slot->id.zoom == ctx->expected_id.zoom &&
            slot->id.x == ctx->expected_id.x &&
            slot->id.y == ctx->expected_id.y) {
            ds_tile_data_t parsed = {};
            if (fetch->numBytes >= DSMT_HEADER_SIZE &&
                ds_tile_parse((const uint8_t *)fetch->data, (size_t)fetch->numBytes, &parsed) == DS_OK) {
                destroy_slot_resources(slot);
                slot->data = parsed;
                slot->tile_origin = ds_geo_origin_make((ds_latlon_t){
                    slot->data.header.origin_lat,
                    slot->data.header.origin_lon,
                });
                ds_tile_gpu_build(&slot->data, ctx->mgr->country, &slot->gpu);
                slot->state = DS_TILE_READY;
                ctx->mgr->loaded_count++;
                ctx->mgr->newly_loaded_flag = true;
                if (ctx->mgr->satellite_enabled) {
                    request_satellite(ctx->mgr, ctx->slot_idx, false);
                }
            } else {
                slot->state = DS_TILE_MISSING;
            }
        }
    }
    free(ctx);
    emscripten_fetch_close(fetch);
}

static void on_tile_failed(emscripten_fetch_t *fetch) {
    ds_tile_fetch_ctx_t *ctx = (ds_tile_fetch_ctx_t *)fetch->userData;
    if (ctx != nullptr && ctx->mgr != nullptr && ctx->slot_idx >= 0 && ctx->slot_idx < DS_TILE_CACHE_SLOTS) {
        ds_tile_slot_t *slot = &ctx->mgr->slots[ctx->slot_idx];
        if (slot->state == DS_TILE_LOADING &&
            slot->id.x == ctx->expected_id.x &&
            slot->id.y == ctx->expected_id.y) {
            slot->state = DS_TILE_MISSING;
        }
    }
    free(ctx);
    emscripten_fetch_close(fetch);
}

void ds_tile_mgr_init(
    ds_tile_manager_t *mgr,
    const char *base_url,
    ds_latlon_t initial_origin,
    const ds_country_profile_t *country
) {
    if (mgr == nullptr) return;
    *mgr = (ds_tile_manager_t){};
    if (base_url != nullptr) {
        size_t n = strlen(base_url);
        if (n >= sizeof(mgr->base_url)) n = sizeof(mgr->base_url) - 1U;
        memcpy(mgr->base_url, base_url, n);
        mgr->base_url[n] = '\0';
    }
    mgr->world_origin = ds_geo_origin_make(initial_origin);
    mgr->country = country;
    mgr->tile_radius = 1;
}

void ds_tile_mgr_set_origin(ds_tile_manager_t *mgr, ds_latlon_t new_origin) {
    if (mgr == nullptr) return;
    mgr->world_origin = ds_geo_origin_make(new_origin);
}

void ds_tile_mgr_set_satellite(ds_tile_manager_t *mgr, bool enabled) {
    if (mgr == nullptr) return;
    mgr->satellite_enabled = enabled;
    if (enabled) {
        for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
            if (mgr->slots[i].state == DS_TILE_READY && mgr->slots[i].sat_state == 0) {
                request_satellite(mgr, i, false);
            }
        }
    }
}

void ds_tile_mgr_set_radius(ds_tile_manager_t *mgr, int radius) {
    if (mgr == nullptr) return;
    if (radius < 1) radius = 1;
    if (radius > 2) radius = 2;
    mgr->tile_radius = radius;
}

static int find_slot(const ds_tile_manager_t *mgr, ds_tile_id_t id) {
    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        if (mgr->slots[i].state != DS_TILE_EMPTY &&
            mgr->slots[i].id.zoom == id.zoom &&
            mgr->slots[i].id.x == id.x &&
            mgr->slots[i].id.y == id.y) {
            return i;
        }
    }
    return -1;
}

static int alloc_slot(ds_tile_manager_t *mgr) {
    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        if (mgr->slots[i].state == DS_TILE_EMPTY) return i;
    }
    int victim = -1;
    uint32_t oldest = UINT32_MAX;
    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        if (mgr->slots[i].state != DS_TILE_LOADING && mgr->slots[i].last_used_frame < oldest) {
            oldest = mgr->slots[i].last_used_frame;
            victim = i;
        }
    }
    if (victim >= 0) {
        destroy_slot_resources(&mgr->slots[victim]);
        mgr->slots[victim].state = DS_TILE_EMPTY;
    }
    return victim;
}

static void request_tile(ds_tile_manager_t *mgr, ds_tile_id_t id) {
    int idx = find_slot(mgr, id);
    if (idx >= 0) {
        mgr->slots[idx].last_used_frame = mgr->frame_counter;
        if (mgr->satellite_enabled && mgr->slots[idx].state == DS_TILE_READY && mgr->slots[idx].sat_state == 0) {
            request_satellite(mgr, idx, false);
        }
        return;
    }

    idx = alloc_slot(mgr);
    if (idx < 0) return;

    ds_tile_slot_t *slot = &mgr->slots[idx];
    slot->id = id;
    slot->state = DS_TILE_LOADING;
    slot->last_used_frame = mgr->frame_counter;

    ds_tile_fetch_ctx_t *ctx = malloc(sizeof(ds_tile_fetch_ctx_t));
    if (ctx == nullptr) {
        slot->state = DS_TILE_EMPTY;
        return;
    }
    ctx->mgr = mgr;
    ctx->slot_idx = idx;
    ctx->expected_id = id;
    ctx->is_fallback = false;

    char url[320];
    snprintf(url, sizeof(url), "%s/tiles/%u/%u/%u.dsmt?v=0.6.1", mgr->base_url, (unsigned)id.zoom, id.x, id.y);

    emscripten_fetch_attr_t attr;
    emscripten_fetch_attr_init(&attr);
    strcpy(attr.requestMethod, "GET");
    attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY;
    attr.onsuccess = on_tile_loaded;
    attr.onerror = on_tile_failed;
    attr.userData = ctx;
    emscripten_fetch(&attr, url);
}

void ds_tile_mgr_update(ds_tile_manager_t *mgr, ds_vec3_t player_local_pos) {
    if (mgr == nullptr) return;
    mgr->frame_counter++;

    ds_latlon_t cur = ds_local_to_geo(&mgr->world_origin, player_local_pos);
    ds_tile_id_t center = ds_geo_to_tile(cur, DS_DEFAULT_TILE_ZOOM);

    int rad = mgr->tile_radius;
    if (rad < 1) rad = 1;
    if (rad > 2) rad = 2;

    for (int dy = -rad; dy <= rad; ++dy) {
        for (int dx = -rad; dx <= rad; ++dx) {
            ds_tile_id_t tid = {
                .zoom = center.zoom,
                .x = (uint32_t)((int)center.x + dx),
                .y = (uint32_t)((int)center.y + dy),
            };
            request_tile(mgr, tid);
        }
    }
}

ds_vec3_t ds_tile_mgr_slot_offset(const ds_tile_manager_t *mgr, const ds_tile_slot_t *slot) {
    if (mgr == nullptr || slot == nullptr) return (ds_vec3_t){0, 0, 0};
    ds_latlon_t tile_origin = {slot->data.header.origin_lat, slot->data.header.origin_lon};
    return ds_geo_to_local(&mgr->world_origin, tile_origin, 0.0f);
}

ds_vec3_t ds_tile_mgr_slot_scale(const ds_tile_manager_t *mgr, const ds_tile_slot_t *slot) {
    if (mgr == nullptr || slot == nullptr) return (ds_vec3_t){1.0f, 1.0f, 1.0f};
    const ds_geo_origin_t *to = &slot->tile_origin;
    float sx = (to->meters_per_deg_lon > 1.0)
        ? (float)(mgr->world_origin.meters_per_deg_lon / to->meters_per_deg_lon)
        : 1.0f;
    float sz = (to->meters_per_deg_lat > 1.0)
        ? (float)(mgr->world_origin.meters_per_deg_lat / to->meters_per_deg_lat)
        : 1.0f;
    return (ds_vec3_t){sx, 1.0f, sz};
}

static void world_to_slot_local(
    const ds_tile_manager_t *mgr,
    const ds_tile_slot_t *slot,
    ds_vec3_t world_pos,
    float *out_lx,
    float *out_lz
) {
    ds_vec3_t off = ds_tile_mgr_slot_offset(mgr, slot);
    ds_vec3_t sc = ds_tile_mgr_slot_scale(mgr, slot);
    *out_lx = (world_pos.x - off.x) / (sc.x > 0.1f ? sc.x : 1.0f);
    *out_lz = (world_pos.z - off.z) / (sc.z > 0.1f ? sc.z : 1.0f);
}

static float sample_dem_seamless(
    const ds_tile_manager_t *mgr,
    ds_vec3_t world_pos,
    float fallback_y,
    bool has_fallback,
    float *out_dh_dx,
    float *out_dh_dz
) {
    if (out_dh_dx) *out_dh_dx = 0.0f;
    if (out_dh_dz) *out_dh_dz = 0.0f;
    if (mgr == nullptr) return has_fallback ? fallback_y : 0.0f;

    /* 1. Fast exact Slippy tile lookup (eliminates latitude-scale drift gaps at tile seams). */
    ds_latlon_t ll = ds_local_to_geo(&mgr->world_origin, world_pos);
    ds_tile_id_t tid = ds_geo_to_tile(ll, DS_DEFAULT_TILE_ZOOM);
    int exact_idx = find_slot(mgr, tid);
    if (exact_idx >= 0 && mgr->slots[exact_idx].state == DS_TILE_READY) {
        float lx = 0.0f, lz = 0.0f;
        world_to_slot_local(mgr, &mgr->slots[exact_idx], world_pos, &lx, &lz);
        return ds_tile_sample_elev(&mgr->slots[exact_idx].data, lx, lz, out_dh_dx, out_dh_dz);
    }

    /* 2. Seamless fallback: clamp to the nearest loaded tile's boundary (never return 0.0f at a tile seam!). */
    const ds_tile_slot_t *best_slot = nullptr;
    float best_d2 = 1e30f;
    float best_lx = 0.0f, best_lz = 0.0f;

    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        const ds_tile_slot_t *slot = &mgr->slots[i];
        if (slot->state != DS_TILE_READY) continue;
        float lx = 0.0f, lz = 0.0f;
        world_to_slot_local(mgr, slot, world_pos, &lx, &lz);
        float cx = ds_clampf(lx, slot->data.header.min_x, slot->data.header.max_x);
        float cz = ds_clampf(lz, slot->data.header.min_z, slot->data.header.max_z);
        float dx = lx - cx;
        float dz = lz - cz;
        float d2 = dx * dx + dz * dz;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_slot = slot;
            best_lx = lx;
            best_lz = lz;
            if (d2 <= 1e-6f) break;
        }
    }

    if (best_slot != nullptr) {
        return ds_tile_sample_elev(&best_slot->data, best_lx, best_lz, out_dh_dx, out_dh_dz);
    }
    return has_fallback ? fallback_y : 0.0f;
}

float ds_tile_mgr_sample_ground(
    const ds_tile_manager_t *mgr,
    ds_vec3_t world_pos,
    float *out_dh_dx,
    float *out_dh_dz
) {
    return sample_dem_seamless(mgr, world_pos, world_pos.y, false, out_dh_dx, out_dh_dz);
}

float ds_tile_mgr_sample_surface(
    const ds_tile_manager_t *mgr,
    ds_vec3_t world_pos,
    float ref_y,
    bool has_ref_y,
    bool *out_on_road,
    bool *out_on_bridge
) {
    if (out_on_road) *out_on_road = false;
    if (out_on_bridge) *out_on_bridge = false;
    if (mgr == nullptr) return has_ref_y ? ref_y : 0.0f;

    ds_surface_hit_t best = {};
    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        const ds_tile_slot_t *slot = &mgr->slots[i];
        if (slot->state != DS_TILE_READY) continue;
        float lx = 0.0f, lz = 0.0f;
        world_to_slot_local(mgr, slot, world_pos, &lx, &lz);
        /* Expand bounding test so roads crossing tile boundaries are tested seamlessly on both sides. */
        if (lx < slot->data.header.min_x - 40.0f || lx > slot->data.header.max_x + 40.0f ||
            lz < slot->data.header.min_z - 40.0f || lz > slot->data.header.max_z + 40.0f) {
            continue;
        }
        ds_surface_query_tile_local(&slot->data, lx, lz, ref_y, has_ref_y, &best);
    }

    if (best.found) {
        if (out_on_road) *out_on_road = best.on_road;
        if (out_on_bridge) *out_on_bridge = best.on_bridge;
        return best.y;
    }

    return sample_dem_seamless(mgr, world_pos, ref_y, has_ref_y, nullptr, nullptr);
}

bool ds_tile_mgr_has_tile_at(const ds_tile_manager_t *mgr, ds_latlon_t ll, bool *out_missing) {
    if (out_missing) *out_missing = false;
    if (mgr == nullptr) return false;
    ds_tile_id_t tid = ds_geo_to_tile(ll, DS_DEFAULT_TILE_ZOOM);
    int idx = find_slot(mgr, tid);
    if (idx < 0) return false;
    if (mgr->slots[idx].state == DS_TILE_READY) return true;
    if (mgr->slots[idx].state == DS_TILE_MISSING && out_missing) *out_missing = true;
    return false;
}

void ds_tile_mgr_destroy(ds_tile_manager_t *mgr) {
    if (mgr == nullptr) return;
    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        destroy_slot_resources(&mgr->slots[i]);
        mgr->slots[i].state = DS_TILE_EMPTY;
    }
}

#endif /* __EMSCRIPTEN__ */
