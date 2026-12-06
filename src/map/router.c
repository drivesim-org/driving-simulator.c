/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Pure C23 A* road graph router & Route Advisor */

#include "map/router.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint16_t rd_u16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rd_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int32_t rd_i32(const uint8_t *p) {
    return (int32_t)rd_u32(p);
}

static float rd_f32(const uint8_t *p) {
    uint32_t u = rd_u32(p);
    float f = 0.0f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static ds_latlon_t node_ll(const ds_rg_node_t *n) {
    return (ds_latlon_t){(double)n->lat_e6 * 1e-6, (double)n->lon_e6 * 1e-6};
}

const char *ds_rg_str(const ds_routing_graph_t *g, uint32_t off) {
    if (g == nullptr || g->strings == nullptr || off >= g->str_len) return "";
    return g->strings + off;
}

void ds_rg_free(ds_routing_graph_t *g) {
    if (g == nullptr) return;
    free(g->nodes);
    free(g->edges);
    free(g->strings);
    free(g->adj_head);
    free(g->adj_edge_idx);
    *g = (ds_routing_graph_t){};
}

ds_result_t ds_rg_parse(const uint8_t *buf, size_t len, ds_routing_graph_t *out) {
    if (buf == nullptr || out == nullptr || len < 20U) return DS_ERR_INVALID_ARG;
    ds_rg_free(out);

    if (memcmp(buf, "DSRG", 4) != 0) return DS_ERR_FORMAT;
    uint32_t ver = rd_u32(buf + 4);
    if (ver != 1U) return DS_ERR_UNSUPPORTED;

    uint32_t ncnt = rd_u32(buf + 8);
    uint32_t ecnt = rd_u32(buf + 12);
    uint32_t slen = rd_u32(buf + 16);

    size_t expected = 20U + (size_t)ncnt * 8U + (size_t)ecnt * 20U + (size_t)slen;
    if (ncnt == 0U || expected > len) return DS_ERR_FORMAT;

    out->nodes = calloc(ncnt, sizeof(ds_rg_node_t));
    out->edges = calloc(ecnt > 0U ? ecnt : 1U, sizeof(ds_rg_edge_t));
    out->strings = malloc((size_t)slen + 1U);
    out->adj_head = calloc((size_t)ncnt + 1U, sizeof(uint32_t));
    out->adj_edge_idx = calloc(ecnt > 0U ? ecnt : 1U, sizeof(uint32_t));
    if (!out->nodes || !out->edges || !out->strings || !out->adj_head || !out->adj_edge_idx) {
        ds_rg_free(out);
        return DS_ERR_OUT_OF_MEMORY;
    }

    const uint8_t *p = buf + 20;
    for (uint32_t i = 0; i < ncnt; ++i) {
        out->nodes[i].lat_e6 = rd_i32(p);
        out->nodes[i].lon_e6 = rd_i32(p + 4);
        p += 8;
    }
    for (uint32_t i = 0; i < ecnt; ++i) {
        ds_rg_edge_t *e = &out->edges[i];
        e->from = rd_u32(p + 0);
        e->to = rd_u32(p + 4);
        e->dist_m = rd_f32(p + 8);
        e->speed_kmh = rd_u16(p + 12);
        e->flags = p[14];
        e->road_class = p[15];
        e->name_off = rd_u32(p + 16);
        p += 20;
        if (e->from >= ncnt || e->to >= ncnt) {
            ds_rg_free(out);
            return DS_ERR_FORMAT;
        }
        out->adj_head[e->from + 1U]++;
    }
    if (slen > 0U) memcpy(out->strings, p, slen);
    out->strings[slen] = '\0';

    /* Build CSR outgoing adjacency array in O(V + E). */
    for (uint32_t i = 1; i <= ncnt; ++i) {
        out->adj_head[i] += out->adj_head[i - 1U];
    }
    uint32_t *cursor = calloc(ncnt, sizeof(uint32_t));
    if (cursor == nullptr) {
        ds_rg_free(out);
        return DS_ERR_OUT_OF_MEMORY;
    }
    for (uint32_t i = 0; i < ecnt; ++i) {
        uint32_t u = out->edges[i].from;
        out->adj_edge_idx[out->adj_head[u] + cursor[u]++] = i;
    }
    free(cursor);

    out->node_count = ncnt;
    out->edge_count = ecnt;
    out->str_len = slen;
    out->loaded = true;
    return DS_OK;
}

static uint32_t find_nearest_node(const ds_routing_graph_t *g, ds_latlon_t pos, bool require_outgoing) {
    uint32_t best = 0;
    double best_d2 = DBL_MAX;
    double cos_lat = cos(pos.lat * DS_DEG2RAD);
    for (uint32_t i = 0; i < g->node_count; ++i) {
        if (require_outgoing && g->adj_head[i] == g->adj_head[i + 1U]) continue;
        double dlat = ((double)g->nodes[i].lat_e6 * 1e-6) - pos.lat;
        double dlon = (((double)g->nodes[i].lon_e6 * 1e-6) - pos.lon) * cos_lat;
        double d2 = dlat * dlat + dlon * dlon;
        if (d2 < best_d2) {
            best_d2 = d2;
            best = i;
        }
    }
    return best;
}

typedef struct {
    uint32_t node;
    float f_score;
} heap_item_t;

typedef struct {
    heap_item_t *data;
    size_t len;
    size_t cap;
} min_heap_t;

static void heap_push(min_heap_t *h, uint32_t node, float f) {
    if (h->len >= h->cap) {
        size_t nc = h->cap == 0 ? 1024U : h->cap * 2U;
        heap_item_t *nx = realloc(h->data, nc * sizeof(heap_item_t));
        if (nx == nullptr) return;
        h->data = nx;
        h->cap = nc;
    }
    size_t i = h->len++;
    h->data[i] = (heap_item_t){node, f};
    while (i > 0) {
        size_t p = (i - 1U) / 2U;
        if (h->data[p].f_score <= h->data[i].f_score) break;
        heap_item_t tmp = h->data[p];
        h->data[p] = h->data[i];
        h->data[i] = tmp;
        i = p;
    }
}

static heap_item_t heap_pop(min_heap_t *h) {
    heap_item_t top = h->data[0];
    h->data[0] = h->data[--h->len];
    size_t i = 0;
    while (true) {
        size_t l = 2U * i + 1U;
        size_t r = l + 1U;
        size_t sm = i;
        if (l < h->len && h->data[l].f_score < h->data[sm].f_score) sm = l;
        if (r < h->len && h->data[r].f_score < h->data[sm].f_score) sm = r;
        if (sm == i) break;
        heap_item_t tmp = h->data[i];
        h->data[i] = h->data[sm];
        h->data[sm] = tmp;
        i = sm;
    }
    return top;
}

void ds_route_clear(ds_route_t *r) {
    if (r == nullptr) return;
    free(r->pts);
    free(r->speeds);
    free(r->edge_indices);
    *r = (ds_route_t){};
}

static float approx_dist_m(ds_latlon_t a, ds_latlon_t b) {
    double lat_r = 0.5 * (a.lat + b.lat) * DS_DEG2RAD;
    double dy = (b.lat - a.lat) * 111132.0;
    double dx = (b.lon - a.lon) * 111320.0 * cos(lat_r);
    return (float)hypot(dx, dy);
}

static float segment_bearing_rad(ds_latlon_t a, ds_latlon_t b) {
    double lat_r = 0.5 * (a.lat + b.lat) * DS_DEG2RAD;
    double dx = (b.lon - a.lon) * cos(lat_r);
    double dy = (b.lat - a.lat);
    return (float)atan2(dx, dy); /* 0=North, +pi/2=East */
}

ds_result_t ds_route_compute(
    const ds_routing_graph_t *g,
    ds_latlon_t start,
    ds_latlon_t dest,
    const char *dest_label,
    ds_route_t *out
) {
    if (g == nullptr || !g->loaded || out == nullptr) return DS_ERR_INVALID_ARG;
    ds_route_clear(out);

    uint32_t s_node = find_nearest_node(g, start, true);
    uint32_t t_node = find_nearest_node(g, dest, false);
    if (s_node == t_node) return DS_ERR_NOT_FOUND;

    uint32_t n = g->node_count;
    float *g_score = malloc((size_t)n * sizeof(float));
    uint32_t *prev_node = malloc((size_t)n * sizeof(uint32_t));
    uint32_t *prev_edge = malloc((size_t)n * sizeof(uint32_t));
    uint8_t *closed = calloc(n, 1);
    if (!g_score || !prev_node || !prev_edge || !closed) {
        free(g_score);
        free(prev_node);
        free(prev_edge);
        free(closed);
        return DS_ERR_OUT_OF_MEMORY;
    }

    for (uint32_t i = 0; i < n; ++i) {
        g_score[i] = FLT_MAX;
        prev_node[i] = UINT32_MAX;
        prev_edge[i] = UINT32_MAX;
    }

    ds_latlon_t goal_ll = node_ll(&g->nodes[t_node]);
    const float max_mps = 130.0f / 3.6f;

    min_heap_t open = {};
    g_score[s_node] = 0.0f;
    heap_push(&open, s_node, approx_dist_m(node_ll(&g->nodes[s_node]), goal_ll) / max_mps);

    bool found = false;
    while (open.len > 0) {
        heap_item_t cur = heap_pop(&open);
        uint32_t u = cur.node;
        if (closed[u]) continue;
        closed[u] = 1;
        if (u == t_node) {
            found = true;
            break;
        }

        uint32_t e_begin = g->adj_head[u];
        uint32_t e_end = g->adj_head[u + 1U];
        for (uint32_t k = e_begin; k < e_end; ++k) {
            uint32_t ei = g->adj_edge_idx[k];
            const ds_rg_edge_t *e = &g->edges[ei];
            if (closed[e->to]) continue;

            float spd_mps = ((float)(e->speed_kmh > 5U ? e->speed_kmh : 30U)) / 3.6f;
            /* Mild preference for higher-class arterials over tiny alleys. */
            float penalty = (e->road_class >= 8U) ? 1.35f : 1.0f;
            float ng = g_score[u] + (e->dist_m / spd_mps) * penalty;
            if (ng < g_score[e->to]) {
                g_score[e->to] = ng;
                prev_node[e->to] = u;
                prev_edge[e->to] = ei;
                float h = approx_dist_m(node_ll(&g->nodes[e->to]), goal_ll) / max_mps;
                heap_push(&open, e->to, ng + h);
            }
        }
    }

    free(open.data);
    if (!found) {
        free(g_score);
        free(prev_node);
        free(prev_edge);
        free(closed);
        return DS_ERR_NOT_FOUND;
    }

    /* Reconstruct path in reverse then flip. */
    size_t count = 0;
    for (uint32_t cur = t_node; cur != UINT32_MAX; cur = prev_node[cur]) {
        count++;
        if (cur == s_node) break;
    }

    out->pts = calloc(count, sizeof(ds_latlon_t));
    out->speeds = calloc(count, sizeof(uint16_t));
    out->edge_indices = calloc(count, sizeof(uint32_t));
    if (!out->pts || !out->speeds || !out->edge_indices) {
        free(g_score);
        free(prev_node);
        free(prev_edge);
        free(closed);
        ds_route_clear(out);
        return DS_ERR_OUT_OF_MEMORY;
    }

    size_t idx = count;
    float total_m = 0.0f;
    for (uint32_t cur = t_node; cur != UINT32_MAX && idx > 0; cur = prev_node[cur]) {
        idx--;
        out->pts[idx] = node_ll(&g->nodes[cur]);
        uint32_t ei = prev_edge[cur];
        out->edge_indices[idx] = ei;
        if (ei != UINT32_MAX) {
            out->speeds[idx] = g->edges[ei].speed_kmh;
            total_m += g->edges[ei].dist_m;
        } else {
            out->speeds[idx] = 50U;
        }
        if (cur == s_node) break;
    }
    if (count > 1U) out->speeds[0] = out->speeds[1];

    free(g_score);
    free(prev_node);
    free(prev_edge);
    free(closed);

    out->active = true;
    out->dest = dest;
    if (dest_label != nullptr) {
        size_t l = strlen(dest_label);
        if (l >= sizeof(out->dest_label)) l = sizeof(out->dest_label) - 1U;
        memcpy(out->dest_label, dest_label, l);
        out->dest_label[l] = '\0';
    }
    out->pt_count = count;
    out->progress_idx = 0;
    out->total_dist_m = total_m;
    out->remaining_dist_m = total_m;
    out->last_announced_stage = 0;
    out->last_announced_node = SIZE_MAX;

    ds_route_update_progress(g, out, start);
    return DS_OK;
}

void ds_route_update_progress(const ds_routing_graph_t *g, ds_route_t *r, ds_latlon_t car_pos) {
    if (r == nullptr || !r->active || r->pt_count < 2U) return;

    /* Advance progress window locally around current index (or scan full route if teleported). */
    size_t search_start = r->progress_idx > 4U ? r->progress_idx - 4U : 0U;
    size_t search_end = r->progress_idx + 28U;
    if (search_end > r->pt_count) search_end = r->pt_count;

    size_t best_i = r->progress_idx;
    float best_d = FLT_MAX;
    for (size_t i = search_start; i < search_end; ++i) {
        float d = approx_dist_m(car_pos, r->pts[i]);
        if (d < best_d) {
            best_d = d;
            best_i = i;
        }
    }
    if (best_d > 90.0f) {
        for (size_t i = 0; i < r->pt_count; ++i) {
            float d = approx_dist_m(car_pos, r->pts[i]);
            if (d < best_d) {
                best_d = d;
                best_i = i;
            }
        }
    }
    r->progress_idx = best_i;
    r->current_limit_kmh = r->speeds[best_i] > 0U ? r->speeds[best_i] : 50U;

    /* Sum remaining distance & detect next significant turn maneuver (>28 deg heading change or roundabout). */
    float rem = 0.0f;
    float dist_to_turn = 0.0f;
    ds_maneuver_t man = DS_MANEUVER_ARRIVE;
    size_t man_node = r->pt_count - 1U;
    bool found_turn = false;
    r->next_street[0] = '\0';

    for (size_t i = best_i; i + 1U < r->pt_count; ++i) {
        float seg_d = approx_dist_m(r->pts[i], r->pts[i + 1U]);
        rem += seg_d;

        if (!found_turn && i + 2U < r->pt_count) {
            dist_to_turn += seg_d;
            uint32_t next_ei = r->edge_indices[i + 2U];
            bool is_rb = (g != nullptr && next_ei < g->edge_count && (g->edges[next_ei].flags & 1U) != 0U);
            if (is_rb) {
                man = DS_MANEUVER_ROUNDABOUT;
                man_node = i + 1U;
                found_turn = true;
            } else {
                float b0 = segment_bearing_rad(r->pts[i], r->pts[i + 1U]);
                float b1 = segment_bearing_rad(r->pts[i + 1U], r->pts[i + 2U]);
                float delta = ds_wrap_angle(b1 - b0); /* +delta = right (East of North), -delta = left */
                float deg = fabsf(delta) * DS_RAD2DEG_F;
                if (deg >= 32.0f) {
                    if (deg >= 140.0f) man = DS_MANEUVER_UTURN;
                    else if (delta > 0.0f) man = (deg >= 58.0f) ? DS_MANEUVER_RIGHT : DS_MANEUVER_SLIGHT_RIGHT;
                    else man = (deg >= 58.0f) ? DS_MANEUVER_LEFT : DS_MANEUVER_SLIGHT_LEFT;
                    man_node = i + 1U;
                    found_turn = true;
                }
            }
            if (found_turn && g != nullptr && next_ei < g->edge_count) {
                const char *sn = ds_rg_str(g, g->edges[next_ei].name_off);
                if (sn != nullptr && sn[0] != '\0') {
                    size_t l = strlen(sn);
                    if (l >= sizeof(r->next_street)) l = sizeof(r->next_street) - 1U;
                    memcpy(r->next_street, sn, l);
                    r->next_street[l] = '\0';
                }
            }
        }
    }

    if (!found_turn) {
        dist_to_turn = rem;
        man = (rem < 22.0f) ? DS_MANEUVER_ARRIVE : DS_MANEUVER_STRAIGHT;
    }

    r->remaining_dist_m = rem;
    r->dist_to_maneuver_m = dist_to_turn;
    r->next_maneuver = man;

    /* Voice trigger at 160m, 45m, and arrival (<20m). */
    uint8_t stage = 0;
    if (rem < 20.0f) stage = 3;
    else if (found_turn && dist_to_turn < 48.0f) stage = 2;
    else if (found_turn && dist_to_turn < 170.0f) stage = 1;

    if (man_node != r->last_announced_node) {
        r->last_announced_node = man_node;
        r->last_announced_stage = 0;
    }
    if (stage > r->last_announced_stage) {
        r->last_announced_stage = stage;
        r->voice_trigger_pending = true;
    }
}

void ds_trail_reset(ds_driven_trail_t *t) {
    if (t == nullptr) return;
    *t = (ds_driven_trail_t){};
}

void ds_trail_record(ds_driven_trail_t *t, ds_latlon_t pos) {
    if (t == nullptr) return;
    if (t->has_last && approx_dist_m(t->last_recorded, pos) < 8.0f) {
        return;
    }
    t->pts[t->head] = pos;
    t->head = (t->head + 1U) % DS_TRAIL_MAX_PTS;
    if (t->count < DS_TRAIL_MAX_PTS) t->count++;
    t->last_recorded = pos;
    t->has_last = true;
}
