/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Pure C23 Pedestrians, Zebra Crossers & Urban Cyclists */

#include "traffic/pedestrians.h"

#include "map/road_surface.h"
#include "map/traffic_lights.h"

#include <math.h>

static uint32_t ped_rng(uint32_t *state) {
    uint32_t x = *state;
    if (x == 0U) x = 0x51A7F319U;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static float ped_f01(uint32_t *state) {
    return (float)(ped_rng(state) & 0xFFFFU) / 65535.0f;
}

ds_vec3_t ds_ped_jacket_color(uint8_t idx) {
    static const ds_vec3_t JACKETS[8] = {
        {0.18f, 0.34f, 0.58f}, /* Navy parka */
        {0.72f, 0.22f, 0.20f}, /* Autumn red jacket */
        {0.20f, 0.48f, 0.32f}, /* Pine green coat */
        {0.84f, 0.62f, 0.14f}, /* Hi-vis mustard / cyclist yellow */
        {0.28f, 0.26f, 0.32f}, /* Charcoal coat */
        {0.58f, 0.36f, 0.24f}, /* Warm camel trench */
        {0.46f, 0.26f, 0.54f}, /* Plum jacket */
        {0.22f, 0.56f, 0.68f}, /* Teal windbreaker */
    };
    return JACKETS[idx % 8U];
}

static const ds_world_tile_ref_t *find_ped_tile(
    const ds_world_view_t *world,
    uint32_t tx,
    uint32_t ty
) {
    for (size_t i = 0; i < world->tile_count; ++i) {
        if (world->tiles[i].tile != nullptr &&
            world->tiles[i].tile_x == tx &&
            world->tiles[i].tile_y == ty) {
            return &world->tiles[i];
        }
    }
    return nullptr;
}

static bool eval_ped_road_pos(
    const ds_world_tile_ref_t *tref,
    uint32_t road_idx,
    uint32_t seg_idx,
    float seg_t,
    int8_t dir,
    float lateral_off,
    ds_vec3_t *out_pos,
    float *out_yaw,
    float *out_len
) {
    if (tref == nullptr || tref->tile == nullptr || road_idx >= tref->tile->road_count) return false;
    const ds_dsmt_road_t *r = &tref->tile->roads[road_idx];
    if (r->pt_count < 2U || seg_idx + 1U >= r->pt_count) return false;

    ds_dsmt_pt3_t p0 = tref->tile->road_pts[r->first_pt + seg_idx];
    ds_dsmt_pt3_t p1 = tref->tile->road_pts[r->first_pt + seg_idx + 1U];
    float ax = p0.x * tref->scale.x + tref->offset.x;
    float az = p0.z * tref->scale.z + tref->offset.z;
    float bx = p1.x * tref->scale.x + tref->offset.x;
    float bz = p1.z * tref->scale.z + tref->offset.z;

    float dx = (dir > 0) ? (bx - ax) : (ax - bx);
    float dz = (dir > 0) ? (bz - az) : (az - bz);
    float len = hypotf(dx, dz);
    if (len < 0.2f) return false;

    float ux = dx / len;
    float uz = dz / len;
    float rx = -uz;
    float rz = ux;

    float u = (dir > 0) ? ds_clampf(seg_t, 0.0f, 1.0f) : (1.0f - ds_clampf(seg_t, 0.0f, 1.0f));
    float wx = ax + (bx - ax) * u + rx * lateral_off;
    float wz = az + (bz - az) * u + rz * lateral_off;
    float lx = (wx - tref->offset.x) / (tref->scale.x > 0.01f ? tref->scale.x : 1.0f);
    float lz = (wz - tref->offset.z) / (tref->scale.z > 0.01f ? tref->scale.z : 1.0f);
    float wy = ds_road_surface_eval(tref->tile, r, p0, p1, u, lx, lz) + tref->offset.y;

    if (out_pos) *out_pos = (ds_vec3_t){wx, wy, wz};
    if (out_yaw) *out_yaw = atan2f(-ux, -uz);
    if (out_len) *out_len = len;
    return true;
}

/* Returns true if local tile coordinate (lx, lz) is inside an urban activity area
 * (near a transit stop, shop/civic POI, or built-up block), avoiding empty outskirts crowds.
 * Synthetic unit-test tiles with no stops/POIs/buildings bypass clustering cleanly.
 */
static bool ped_spot_is_urban(const ds_tile_data_t *tile, float lx, float lz) {
    if (tile == nullptr) return false;
    if (tile->pt_stop_count == 0U && tile->poi_count == 0U && tile->bldg_count == 0U) {
        return true;
    }
    for (uint32_t i = 0; i < tile->pt_stop_count; ++i) {
        float dx = tile->pt_stops[i].x - lx;
        float dz = tile->pt_stops[i].z - lz;
        if (dx * dx + dz * dz <= 42.0f * 42.0f) return true;
    }
    for (uint32_t i = 0; i < tile->poi_count; ++i) {
        float dx = tile->pois[i].x - lx;
        float dz = tile->pois[i].z - lz;
        if (dx * dx + dz * dz <= 50.0f * 50.0f) return true;
    }
    for (uint32_t i = 0; i < tile->bldg_count; ++i) {
        const ds_dsmt_bldg_t *b = &tile->bldgs[i];
        if (b->pt_count == 0U || b->first_pt >= tile->bldg_pt_count) continue;
        float dx = tile->bldg_pts[b->first_pt].x - lx;
        float dz = tile->bldg_pts[b->first_pt].z - lz;
        if (dx * dx + dz * dz <= 28.0f * 28.0f) return true;
    }
    return false;
}

static bool ped_too_close_to_others(const ds_pedestrians_t *p, float wx, float wz, float min_dist) {
    float min_sq = min_dist * min_dist;
    for (int j = 0; j < DS_PED_MAX_AGENTS; ++j) {
        if (!p->agents[j].active) continue;
        float dx = p->agents[j].pos.x - wx;
        float dz = p->agents[j].pos.z - wz;
        if (dx * dx + dz * dz < min_sq) return true;
    }
    return false;
}

static bool try_spawn_crosswalk_ped(
    ds_pedestrians_t *p,
    const ds_world_view_t *world,
    const ds_vehicle_state_t *player,
    int slot
) {
    for (int attempt = 0; attempt < 18; ++attempt) {
        const ds_world_tile_ref_t *tref = &world->tiles[ped_rng(&p->rng_state) % world->tile_count];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr || tile->xing_count == 0U) continue;

        uint32_t xi = ped_rng(&p->rng_state) % tile->xing_count;
        const ds_dsmt_xing_t *x = &tile->xings[xi];
        if (x->kind != DS_XING_ZEBRA && x->kind != DS_XING_SIGNALIZED) continue;

        float wx = x->x * tref->scale.x + tref->offset.x;
        float wz = x->z * tref->scale.z + tref->offset.z;
        float d = hypotf(wx - player->pos.x, wz - player->pos.z);
        if (d < 18.0f || d > 125.0f) continue;

        /* Avoid crowding same crosswalk or nearby walkers */
        if (ped_too_close_to_others(p, wx, wz, 16.0f)) continue;

        /* Crosswalk spans laterally across road width perpendicular to road heading */
        float span = fmaxf(x->width_m * 0.55f, 3.6f);
        float rx = cosf(x->yaw_rad);
        float rz = sinf(x->yaw_rad);
        float dem_y = ds_tile_sample_elev(tile, x->x, x->z, nullptr, nullptr);
        float wy = ((x->y > dem_y + 0.35f) ? x->y : dem_y) + 0.05f + tref->offset.y;

        ds_ped_agent_t *a = &p->agents[slot];
        *a = (ds_ped_agent_t){};
        a->active = true;
        a->role = DS_PED_CROSSWALK;
        a->jacket_idx = (uint8_t)(ped_rng(&p->rng_state) % 8U);
        a->tile_x = tref->tile_x;
        a->tile_y = tref->tile_y;
        a->cross_a = (ds_vec3_t){wx - rx * span, wy, wz - rz * span};
        a->cross_b = (ds_vec3_t){wx + rx * span, wy, wz + rz * span};
        a->cross_t = 0.0f;
        a->dir = (ped_rng(&p->rng_state) & 1U) ? 1 : -1;
        a->wait_timer = 1.6f + ped_f01(&p->rng_state) * 3.0f;
        a->speed_mps = 1.28f + ped_f01(&p->rng_state) * 0.24f;
        a->pos = (a->dir > 0) ? a->cross_a : a->cross_b;
        a->yaw_rad = atan2f(-(rx * (float)a->dir), -(rz * (float)a->dir));
        return true;
    }
    return false;
}

static bool try_spawn_road_agent(
    ds_pedestrians_t *p,
    const ds_world_view_t *world,
    const ds_country_profile_t *country,
    const ds_vehicle_state_t *player,
    ds_ped_role_t role,
    int slot
) {
    float drive_sign = (country && country->drive_side == DS_DRIVE_LEFT) ? -1.0f : 1.0f;

    for (int attempt = 0; attempt < 28; ++attempt) {
        const ds_world_tile_ref_t *tref = &world->tiles[ped_rng(&p->rng_state) % world->tile_count];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr || tile->road_count == 0U) continue;

        uint32_t ri = ped_rng(&p->rng_state) % tile->road_count;
        const ds_dsmt_road_t *r = &tile->roads[ri];
        if (r->pt_count < 2U) continue;
        if (r->road_class <= DS_ROAD_TRUNK) continue; /* No pedestrians or bicycles on Autobahns! */
        if ((r->flags & DS_ROAD_FLAG_BRIDGE) != 0U) continue;

        if (role == DS_PED_SIDEWALK && (r->flags & (DS_ROAD_FLAG_SIDEWALK_L | DS_ROAD_FLAG_SIDEWALK_R)) == 0U &&
            r->road_class != DS_ROAD_RESIDENTIAL && r->road_class != DS_ROAD_LIVING_STREET &&
            r->road_class != DS_ROAD_PEDESTRIAN) {
            continue;
        }
        if (role == DS_PED_CYCLIST && (r->road_class == DS_ROAD_PEDESTRIAN || r->road_class == DS_ROAD_SERVICE)) continue;

        uint32_t seg = ped_rng(&p->rng_state) % (r->pt_count - 1U);
        int8_t dir = ((r->flags & DS_ROAD_FLAG_ONEWAY) == 0U && (ped_rng(&p->rng_state) & 1U)) ? -1 : 1;
        int8_t side_sign = (ped_rng(&p->rng_state) & 1U) ? 1 : -1;
        float t = 0.1f + ped_f01(&p->rng_state) * 0.8f;

        float lat = (role == DS_PED_CYCLIST)
            ? (drive_sign * fmaxf(r->width_m * 0.5f - 0.72f, 0.85f))
            : ((float)side_sign * (r->width_m * 0.5f + 1.15f));

        ds_vec3_t pos = {};
        float yaw = 0.0f, slen = 0.0f;
        if (!eval_ped_road_pos(tref, ri, seg, t, dir, lat, &pos, &yaw, &slen)) continue;
        if (slen < 5.0f) continue;

        float dp = hypotf(pos.x - player->pos.x, pos.z - player->pos.z);
        if (dp < 20.0f || dp > 125.0f) continue;

        /* Cluster sidewalk walkers around urban blocks, transit stops & POIs (no rural outskirts crowds). */
        float sx = tref->scale.x > 0.01f ? tref->scale.x : 1.0f;
        float sz = tref->scale.z > 0.01f ? tref->scale.z : 1.0f;
        float lx = (pos.x - tref->offset.x) / sx;
        float lz = (pos.z - tref->offset.z) / sz;
        if (role == DS_PED_SIDEWALK && !ped_spot_is_urban(tile, lx, lz)) continue;

        if (ped_too_close_to_others(p, pos.x, pos.z, 18.0f)) continue;

        ds_ped_agent_t *a = &p->agents[slot];
        *a = (ds_ped_agent_t){};
        a->active = true;
        a->role = role;
        a->jacket_idx = (role == DS_PED_CYCLIST) ? 3U : (uint8_t)(ped_rng(&p->rng_state) % 8U);
        a->tile_x = tref->tile_x;
        a->tile_y = tref->tile_y;
        a->road_idx = ri;
        a->seg_idx = seg;
        a->seg_t = t;
        a->dir = dir;
        a->side_sign = side_sign;
        a->pos = pos;
        a->yaw_rad = yaw;
        a->speed_mps = (role == DS_PED_CYCLIST)
            ? (4.3f + ped_f01(&p->rng_state) * 1.3f)
            : (1.20f + ped_f01(&p->rng_state) * 0.30f);
        return true;
    }
    return false;
}

void ds_pedestrians_init(ds_pedestrians_t *p, uint32_t seed) {
    if (p == nullptr) return;
    *p = (ds_pedestrians_t){};
    p->rng_state = seed != 0U ? seed : 0x77123456U;
}

void ds_pedestrians_clear(ds_pedestrians_t *p) {
    if (p == nullptr) return;
    uint32_t seed = p->rng_state;
    *p = (ds_pedestrians_t){};
    p->rng_state = seed != 0U ? seed : 0x77123456U;
}

void ds_pedestrians_step(
    ds_pedestrians_t *p,
    const ds_world_view_t *world,
    const ds_country_profile_t *country,
    const ds_vehicle_state_t *player,
    uint8_t density,
    double sim_time_s,
    float dt
) {
    if (p == nullptr || world == nullptr || player == nullptr) return;
    dt = ds_clampf(dt, 0.0f, 0.05f);

    p->zebra_yield_violation = false;
    p->cyclist_too_close_violation = false;
    p->ped_collision_violation = false;

    /* Calm German mid-size town pedestrian density (v0.6.3: ~3.5x reduction). */
    uint32_t max_agents = 0U;
    if (density == 1U) max_agents = 3U;
    else if (density == 2U) max_agents = 5U;
    else if (density >= 3U) max_agents = 9U;

    if (max_agents == 0U || world->tile_count == 0U) {
        for (int i = 0; i < DS_PED_MAX_AGENTS; ++i) p->agents[i].active = false;
        p->active_count = 0U;
        return;
    }

    uint32_t active = 0U;
    for (int i = 0; i < DS_PED_MAX_AGENTS; ++i) {
        if (p->agents[i].active) {
            if (active >= max_agents) p->agents[i].active = false;
            else active++;
        }
    }

    p->spawn_accum += dt;
    if (active < max_agents && p->spawn_accum >= 0.30f) {
        p->spawn_accum = 0.0f;
        int batch = (active == 0U) ? 2 : 1;
        for (int i = 0; i < DS_PED_MAX_AGENTS && batch > 0 && active < max_agents; ++i) {
            if (p->agents[i].active) continue;
            uint32_t r = ped_rng(&p->rng_state) % 10U;
            bool ok = false;
            if (r < 2U) ok = try_spawn_crosswalk_ped(p, world, player, i);
            else if (r < 4U) ok = try_spawn_road_agent(p, world, country, player, DS_PED_CYCLIST, i);
            if (!ok) ok = try_spawn_road_agent(p, world, country, player, DS_PED_SIDEWALK, i);
            if (ok) active++;
            batch--;
        }
    }

    float drive_sign = (country && country->drive_side == DS_DRIVE_LEFT) ? -1.0f : 1.0f;
    float pfx = -sinf(player->yaw_rad);
    float pfz = -cosf(player->yaw_rad);
    float prx = cosf(player->yaw_rad);
    float prz = -sinf(player->yaw_rad);
    float abs_p_speed = fabsf(player->speed_mps);

    active = 0U;
    for (int i = 0; i < DS_PED_MAX_AGENTS; ++i) {
        ds_ped_agent_t *a = &p->agents[i];
        if (!a->active) continue;

        float dp = hypotf(a->pos.x - player->pos.x, a->pos.z - player->pos.z);
        if (dp > 165.0f) {
            a->active = false;
            continue;
        }

        if (a->role == DS_PED_CROSSWALK) {
            float span = hypotf(a->cross_b.x - a->cross_a.x, a->cross_b.z - a->cross_a.z);
            if (span < 1.0f) {
                a->active = false;
                continue;
            }
            if (a->wait_timer > 0.0f) {
                a->wait_timer -= dt;
                a->crossing_active = (a->wait_timer < 0.8f); /* Signals intent to step onto zebra */
            } else {
                a->crossing_active = true;
                a->cross_t += (a->speed_mps * dt) / span;
                a->phase_rad += a->speed_mps * dt * 4.2f;
                if (a->cross_t >= 1.0f) {
                    a->cross_t = 0.0f;
                    a->dir = (int8_t)(-a->dir);
                    a->wait_timer = 2.0f + ped_f01(&p->rng_state) * 3.5f;
                    a->crossing_active = false;
                }
            }
            float u = (a->dir > 0) ? a->cross_t : (1.0f - a->cross_t);
            a->pos = ds_vec3_lerp(a->cross_a, a->cross_b, ds_clampf(u, 0.0f, 1.0f));
            float dx = (a->dir > 0) ? (a->cross_b.x - a->cross_a.x) : (a->cross_a.x - a->cross_b.x);
            float dz = (a->dir > 0) ? (a->cross_b.z - a->cross_a.z) : (a->cross_a.z - a->cross_b.z);
            a->yaw_rad = atan2f(-dx, -dz);

            /* StVO § 26 Abs. 1 check: driving fast right through an active crosswalk pedestrian */
            if (a->crossing_active && abs_p_speed > 3.2f && dp < 7.5f) {
                float dxp = a->pos.x - player->pos.x;
                float dzp = a->pos.z - player->pos.z;
                float ahead = dxp * pfx + dzp * pfz;
                float lat = fabsf(dxp * prx + dzp * prz);
                if (ahead > -1.5f && ahead < 6.5f && lat < 3.6f) {
                    p->zebra_yield_violation = true;
                }
            }
        } else {
            const ds_world_tile_ref_t *tref = find_ped_tile(world, a->tile_x, a->tile_y);
            if (tref == nullptr || tref->tile == nullptr || a->road_idx >= tref->tile->road_count) {
                a->active = false;
                continue;
            }
            const ds_dsmt_road_t *r = &tref->tile->roads[a->road_idx];
            if (r->pt_count < 2U || a->seg_idx + 1U >= r->pt_count) {
                a->active = false;
                continue;
            }

            float lat = (a->role == DS_PED_CYCLIST)
                ? (drive_sign * fmaxf(r->width_m * 0.5f - 0.72f, 0.85f))
                : ((float)a->side_sign * (r->width_m * 0.5f + 1.15f));

            /* Cyclists also obey red lights! */
            float cur_v = a->speed_mps;
            if (a->role == DS_PED_CYCLIST) {
                float cfx = -sinf(a->yaw_rad);
                float cfz = -cosf(a->yaw_rad);
                for (uint32_t li = 0; li < tref->tile->tlight_count; ++li) {
                    const ds_dsmt_tlight_t *tl = &tref->tile->tlights[li];
                    float lx = tl->x * tref->scale.x + tref->offset.x;
                    float lz = tl->z * tref->scale.z + tref->offset.z;
                    float tdx = lx - a->pos.x;
                    float tdz = lz - a->pos.z;
                    float ahead = tdx * cfx + tdz * cfz;
                    if (ahead > 1.5f && ahead < 10.0f && hypotf(tdx, tdz) < 11.0f) {
                        float nx = sinf(tl->yaw_rad), nz = -cosf(tl->yaw_rad);
                        if (cfx * nx + cfz * nz < -0.45f) {
                            if (ds_traffic_light_aspect(country, tl->intersection_id, tl->phase_group, sim_time_s) != DS_SIGNAL_GREEN) {
                                cur_v = 0.0f;
                                break;
                            }
                        }
                    }
                }
            }

            ds_vec3_t npos = a->pos;
            float nyaw = a->yaw_rad, slen = 1.0f;
            if (!eval_ped_road_pos(tref, a->road_idx, a->seg_idx, a->seg_t, a->dir, lat, &npos, &nyaw, &slen)) {
                a->active = false;
                continue;
            }

            float step = cur_v * dt;
            a->seg_t += step / fmaxf(slen, 0.5f);
            a->phase_rad += step * (a->role == DS_PED_CYCLIST ? 3.2f : 4.2f);
            if (a->seg_t >= 1.0f) {
                a->seg_t = 0.0f;
                if (a->dir > 0) {
                    if (a->seg_idx + 2U < r->pt_count) a->seg_idx++;
                    else a->dir = -1;
                } else {
                    if (a->seg_idx > 0U) a->seg_idx--;
                    else a->dir = 1;
                }
            }
            if (eval_ped_road_pos(tref, a->road_idx, a->seg_idx, a->seg_t, a->dir, lat, &npos, &nyaw, &slen)) {
                a->pos.x = npos.x;
                a->pos.z = npos.z;
                if (fabsf(npos.y - a->pos.y) > 2.0f) {
                    a->pos.y = npos.y;
                } else {
                    a->pos.y += (npos.y - a->pos.y) * (1.0f - expf(-dt * 10.0f));
                }
                a->yaw_rad = nyaw;
            }

            /* StVO § 5 Abs. 4: passing cyclist closer than 1.5 m lateral clearance in urban traffic */
            if (a->role == DS_PED_CYCLIST && abs_p_speed > 3.5f && dp < 4.5f) {
                float dxp = a->pos.x - player->pos.x;
                float dzp = a->pos.z - player->pos.z;
                float lon = fabsf(dxp * pfx + dzp * pfz);
                float lat_c = fabsf(dxp * prx + dzp * prz);
                /* Car half-width ~0.92m + cyclist half-width ~0.35m + 1.5m StVO safety margin = ~2.65m center-to-center */
                if (lon < 2.3f && lat_c < 2.45f && lat_c > 1.15f) {
                    p->cyclist_too_close_violation = true;
                }
            }
        }

        /* Direct physical collision check with pedestrian or cyclist */
        if (fabsf(a->pos.y - player->pos.y) < 1.8f && dp < 1.65f && abs_p_speed > 1.0f) {
            p->ped_collision_violation = true;
        }

        active++;
    }
    p->active_count = active;
}

size_t ds_pedestrians_collect_ai_hints(
    const ds_pedestrians_t *p,
    ds_ai_ped_hint_t *out_hints,
    size_t max_hints
) {
    if (p == nullptr || out_hints == nullptr || max_hints == 0U) return 0U;
    size_t n = 0U;
    for (int i = 0; i < DS_PED_MAX_AGENTS && n < max_hints; ++i) {
        const ds_ped_agent_t *a = &p->agents[i];
        if (!a->active) continue;
        if (a->role == DS_PED_CROSSWALK && a->crossing_active) {
            out_hints[n++] = (ds_ai_ped_hint_t){.pos = a->pos, .crossing_active = true};
        }
    }
    return n;
}
