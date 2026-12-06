/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Pure C23 A* road graph router & Route Advisor */

#ifndef DRIVESIM_MAP_ROUTER_H
#define DRIVESIM_MAP_ROUTER_H

#include "core/geo.h"
#include "core/types.h"

typedef enum : uint8_t {
    DS_MANEUVER_NONE = 0,
    DS_MANEUVER_STRAIGHT = 1,
    DS_MANEUVER_SLIGHT_LEFT = 2,
    DS_MANEUVER_LEFT = 3,
    DS_MANEUVER_SLIGHT_RIGHT = 4,
    DS_MANEUVER_RIGHT = 5,
    DS_MANEUVER_UTURN = 6,
    DS_MANEUVER_ROUNDABOUT = 7,
    DS_MANEUVER_ARRIVE = 8,
} ds_maneuver_t;

typedef struct {
    int32_t lat_e6;
    int32_t lon_e6;
} ds_rg_node_t;

typedef struct {
    uint32_t from;
    uint32_t to;
    float dist_m;
    uint16_t speed_kmh;
    uint8_t flags;
    uint8_t road_class;
    uint32_t name_off;
} ds_rg_edge_t;

typedef struct {
    bool loaded;
    uint32_t node_count;
    uint32_t edge_count;
    uint32_t str_len;
    ds_rg_node_t *nodes;
    ds_rg_edge_t *edges;
    char *strings;
    /* CSR outgoing adjacency index */
    uint32_t *adj_head;
    uint32_t *adj_edge_idx;
} ds_routing_graph_t;

typedef struct {
    bool active;
    ds_latlon_t dest;
    char dest_label[64];

    ds_latlon_t *pts;
    uint16_t *speeds;
    uint32_t *edge_indices;
    size_t pt_count;
    size_t progress_idx;

    float total_dist_m;
    float remaining_dist_m;
    float dist_to_maneuver_m;
    ds_maneuver_t next_maneuver;
    uint16_t current_limit_kmh;
    char next_street[64];

    /* Voice trigger tracking (150m, 40m, arrive) */
    uint8_t last_announced_stage;
    size_t last_announced_node;
    bool voice_trigger_pending;
} ds_route_t;

#define DS_TRAIL_MAX_PTS 512

typedef struct {
    ds_latlon_t pts[DS_TRAIL_MAX_PTS];
    size_t count;
    size_t head;
    ds_latlon_t last_recorded;
    bool has_last;
} ds_driven_trail_t;

ds_result_t ds_rg_parse(const uint8_t *buf, size_t len, ds_routing_graph_t *out);
void ds_rg_free(ds_routing_graph_t *g);
const char *ds_rg_str(const ds_routing_graph_t *g, uint32_t off);

ds_result_t ds_route_compute(
    const ds_routing_graph_t *g,
    ds_latlon_t start,
    ds_latlon_t dest,
    const char *dest_label,
    ds_route_t *out
);

void ds_route_update_progress(const ds_routing_graph_t *g, ds_route_t *r, ds_latlon_t car_pos);
void ds_route_clear(ds_route_t *r);

void ds_trail_reset(ds_driven_trail_t *t);
void ds_trail_record(ds_driven_trail_t *t, ds_latlon_t pos);

#endif /* DRIVESIM_MAP_ROUTER_H */
