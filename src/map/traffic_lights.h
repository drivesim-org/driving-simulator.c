/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Synchronized intersection traffic light state machine */

#ifndef DRIVESIM_MAP_TRAFFIC_LIGHTS_H
#define DRIVESIM_MAP_TRAFFIC_LIGHTS_H

#include "core/types.h"
#include "rules/country_profile.h"

typedef enum : uint8_t {
    DS_SIGNAL_RED = 0,
    DS_SIGNAL_RED_YELLOW = 1, /* StVO Rot-Gelb before green */
    DS_SIGNAL_GREEN = 2,
    DS_SIGNAL_YELLOW = 3,
} ds_signal_aspect_t;

/* Evaluates current signal aspect for a traffic light belonging to
 * (intersection_id, phase_group) at simulation time sim_time_s, strictly
 * respecting the active CountryRuleProfile timings.
 */
ds_signal_aspect_t ds_traffic_light_aspect(
    const ds_country_profile_t *profile,
    uint32_t intersection_id,
    uint8_t phase_group,
    double sim_time_s
);

#endif /* DRIVESIM_MAP_TRAFFIC_LIGHTS_H */
