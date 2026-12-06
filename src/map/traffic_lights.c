/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Synchronized intersection traffic light state machine */

#include "map/traffic_lights.h"
#include <math.h>

ds_signal_aspect_t ds_traffic_light_aspect(
    const ds_country_profile_t *profile,
    uint32_t intersection_id,
    uint8_t phase_group,
    double sim_time_s
) {
    double t_ry = (profile && profile->signal_has_red_yellow) ? (double)profile->signal_red_yellow_s : 0.0;
    double t_g = profile ? (double)profile->signal_green_s : 18.0;
    double t_y = profile ? (double)profile->signal_yellow_s : 3.0;
    double t_clr = profile ? (double)profile->signal_all_red_s : 2.0;

    double half_cycle = t_ry + t_g + t_y + t_clr;
    if (half_cycle < 4.0) half_cycle = 24.5;
    double full_cycle = half_cycle * 2.0;

    /* Deterministic per-intersection time offset so nearby junctions feel organic. */
    double offset = (double)((intersection_id * 7U) % 19U) * 2.3;
    double t = fmod(sim_time_s + offset, full_cycle);
    if (t < 0.0) t += full_cycle;

    /* Group 0 runs during [0, half_cycle), Group 1 during [half_cycle, full_cycle). */
    double local_t = (phase_group & 1U) == 0U ? t : (t - half_cycle);
    if (local_t < 0.0 || local_t >= half_cycle) {
        return DS_SIGNAL_RED;
    }

    if (local_t < t_ry) return DS_SIGNAL_RED_YELLOW;
    if (local_t < t_ry + t_g) return DS_SIGNAL_GREEN;
    if (local_t < t_ry + t_g + t_y) return DS_SIGNAL_YELLOW;
    return DS_SIGNAL_RED;
}
