/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Async CORS .dsmt v1 tile streamer & LRU cache */

#include "map/tile_loader.h"

#ifdef __EMSCRIPTEN__

#include <emscripten/fetch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    ds_tile_manager_t *mgr;
    int slot_idx;
    ds_tile_id_t expected_id;
} ds_tile_fetch_ctx_t;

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
                ds_tile_free(&slot->data);
                ds_tile_gpu_destroy(&slot->gpu);
                slot->data = parsed;
                ds_tile_gpu_build(&slot->data, ctx->mgr->country, &slot->gpu);
                slot->state = DS_TILE_READY;
                ctx->mgr->loaded_count++;
                ctx->mgr->newly_loaded_flag = true;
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
}

void ds_tile_mgr_set_origin(ds_tile_manager_t *mgr, ds_latlon_t new_origin) {
    if (mgr == nullptr) return;
    mgr->world_origin = ds_geo_origin_make(new_origin);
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
    /* Evict least-recently-used non-loading slot. */
    int victim = -1;
    uint32_t oldest = UINT32_MAX;
    for (int i = 0; i < DS_TILE_CACHE_SLOTS; ++i) {
        if (mgr->slots[i].state != DS_TILE_LOADING && mgr->slots[i].last_used_frame < oldest) {
            oldest = mgr->slots[i].last_used_frame;
            victim = i;
        }
    }
    if (victim >= 0) {
        ds_tile_free(&mgr->slots[victim].data);
        ds_tile_gpu_destroy(&mgr->slots[victim].gpu);
        mgr->slots[victim].state = DS_TILE_EMPTY;
    }
    return victim;
}

static void request_tile(ds_tile_manager_t *mgr, ds_tile_id_t id) {
    int idx = find_slot(mgr, id);
    if (idx >= 0) {
        mgr->slots[idx].last_used_frame = mgr->frame_counter;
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

    char url[320];
    snprintf(url, sizeof(url), "%s/tiles/%u/%u/%u.dsmt", mgr->base_url, (unsigned)id.zoom, id.x, id.y);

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

    /* Keep a 3x3 ring of ~766m tiles (~2.3km x 2.3km) streamed smoothly around the player. */
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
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
        ds_tile_free(&mgr->slots[i].data);
        ds_tile_gpu_destroy(&mgr->slots[i].gpu);
        mgr->slots[i].state = DS_TILE_EMPTY;
    }
}

#endif /* __EMSCRIPTEN__ */
