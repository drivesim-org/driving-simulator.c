/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Guided Street Tours & Multi-Waypoint Favorite Routes Engine (v0.8.0) */

#ifndef DRIVESIM_DRIVE_TOURS_H
#define DRIVESIM_DRIVE_TOURS_H

#include "core/geo.h"
#include "core/types.h"
#include "i18n/i18n.h"

#define DS_TOUR_MAX_STOPS 12
#define DS_TOUR_BUILTIN_COUNT 4

typedef enum : uint8_t {
    DS_TOUR_KIND_NONE = 0,
    DS_TOUR_KIND_STREET_TOUR = 1, /* Curated narrated city tour (#3 Street Tour) */
    DS_TOUR_KIND_FAV_ROUTE = 2,   /* User custom multi-waypoint route (#7 Favorite Routes) */
} ds_tour_kind_t;

typedef enum : uint8_t {
    DS_TOUR_IDLE = 0,
    DS_TOUR_RUNNING = 1,
    DS_TOUR_COMPLETED = 2,
} ds_tour_state_t;

typedef struct {
    double lat;
    double lon;
    const char *name[DS_LANG_COUNT];
    const char *guide[DS_LANG_COUNT];
} ds_builtin_tour_stop_t;

typedef struct {
    const char *id;
    uint16_t est_km_x10; /* Estimated distance in tenths of km (e.g. 28 = 2.8 km) */
    uint8_t stop_count;
    const char *title[DS_LANG_COUNT];
    const char *summary[DS_LANG_COUNT];
    ds_builtin_tour_stop_t stops[6];
} ds_builtin_tour_t;

typedef struct {
    double lat;
    double lon;
    char name[64];
    char guide[224];
} ds_tour_stop_t;

typedef struct {
    ds_tour_kind_t kind;
    ds_tour_state_t state;
    char tour_id[32];
    char title[80];

    ds_tour_stop_t stops[DS_TOUR_MAX_STOPS];
    uint8_t stop_count;
    uint8_t current_stop; /* Index of the stop currently being driven TO (1..stop_count-1) */

    bool auto_drive_requested;
    bool need_teleport_start;
    bool need_compute_leg;
    bool stop_arrived_pulse; /* Set true on arrival at a stop for HUD/Speech narration */
    char arrived_stop_name[64];
    char arrived_stop_guide[224];

    float dist_to_stop_m;
    float elapsed_s;
    float total_driven_m;
    ds_latlon_t last_pos;
    bool has_last_pos;
} ds_tour_runner_t;

const ds_builtin_tour_t *ds_tour_builtin_get(size_t index);
size_t ds_tour_builtin_count(void);
int ds_tour_builtin_find_by_id(const char *id);

void ds_tour_runner_init(ds_tour_runner_t *tr);
void ds_tour_runner_stop(ds_tour_runner_t *tr);

/* Start one of the 4 built-in 5-language Baunatal-Kassel Street Tours. */
ds_result_t ds_tour_runner_start_builtin(
    ds_tour_runner_t *tr,
    size_t tour_idx,
    ds_lang_t lang,
    bool auto_drive
);

/* Start a custom multi-waypoint Favorite Route from JSON:
 * {"id":"...","name":"My Route","auto":false,"stops":[{"lat":51.25,"lon":9.41,"name":"Start"}, ...]}
 */
ds_result_t ds_tour_runner_start_custom_json(
    ds_tour_runner_t *tr,
    const char *json,
    size_t len,
    bool teleport_start
);

/* Update tour distance & automatic leg progression as the car drives. */
void ds_tour_runner_step(ds_tour_runner_t *tr, ds_latlon_t car_pos, float dt);

/* Advance manually to the next stop (or complete if on the final stop). */
bool ds_tour_runner_skip_stop(ds_tour_runner_t *tr);

/* Serialize the built-in Street Tours catalog in the requested language for the web shell UI. */
size_t ds_tour_write_catalog_json(ds_lang_t lang, char *out, size_t cap);

/* Serialize active tour / favorite route status for HUD & web shell UI. */
size_t ds_tour_write_state_json(const ds_tour_runner_t *tr, char *out, size_t cap);

#endif /* DRIVESIM_DRIVE_TOURS_H */
