/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Async CORS .dsmt v1 tile streamer & LRU cache */

#ifndef DRIVESIM_MAP_TILE_LOADER_H
#define DRIVESIM_MAP_TILE_LOADER_H

#include "core/geo.h"
#include "core/types.h"
#include "map/dsmt_format.h"
#include "map/road_mesh.h"
#include "rules/country_profile.h"

#ifdef __EMSCRIPTEN__

#define DS_TILE_CACHE_SLOTS 25

typedef enum : uint8_t {
    DS_TILE_EMPTY = 0,
    DS_TILE_LOADING = 1,
    DS_TILE_READY = 2,
    DS_TILE_MISSING = 3, /* 404 outside built map coverage */
} ds_tile_state_t;

typedef struct {
    ds_tile_id_t id;
    ds_tile_state_t state;
    uint32_t last_used_frame;
    ds_tile_data_t data;
    ds_tile_gpu_t gpu;
} ds_tile_slot_t;

typedef struct {
    char base_url[192];
    ds_geo_origin_t world_origin;
    const ds_country_profile_t *country;
    uint32_t frame_counter;
    uint32_t loaded_count;
    bool newly_loaded_flag;
    ds_tile_slot_t slots[DS_TILE_CACHE_SLOTS];
} ds_tile_manager_t;

void ds_tile_mgr_init(
    ds_tile_manager_t *mgr,
    const char *base_url,
    ds_latlon_t initial_origin,
    const ds_country_profile_t *country
);

void ds_tile_mgr_set_origin(ds_tile_manager_t *mgr, ds_latlon_t new_origin);
void ds_tile_mgr_update(ds_tile_manager_t *mgr, ds_vec3_t player_local_pos);
ds_vec3_t ds_tile_mgr_slot_offset(const ds_tile_manager_t *mgr, const ds_tile_slot_t *slot);
bool ds_tile_mgr_has_tile_at(const ds_tile_manager_t *mgr, ds_latlon_t ll, bool *out_missing);
void ds_tile_mgr_destroy(ds_tile_manager_t *mgr);

#endif /* __EMSCRIPTEN__ */

#endif /* DRIVESIM_MAP_TILE_LOADER_H */
