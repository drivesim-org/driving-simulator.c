/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Pure C23 Real-Time StVO Rules Engine & Practical Driving Exam */

#ifndef DRIVESIM_RULES_STVO_ENGINE_H
#define DRIVESIM_RULES_STVO_ENGINE_H

#include "core/types.h"
#include "env/roadworks.h"
#include "env/weather.h"
#include "i18n/i18n.h"
#include "rules/country_profile.h"
#include "traffic/ai_traffic.h"
#include "traffic/pedestrians.h"
#include "traffic/transit.h"
#include "vehicle/vehicle_physics.h"

#define DS_STVO_LOG_CAP 24

typedef enum : uint8_t {
    DS_VIOL_NONE = 0,
    DS_VIOL_SPEED_MINOR = 1,    /* StVO § 3 Abs. 3 (+5..15 km/h) */
    DS_VIOL_SPEED_MAJOR = 2,    /* StVO § 3 Abs. 3 (+16 km/h+) */
    DS_VIOL_RED_LIGHT = 3,      /* StVO § 37 Abs. 2 (Rotlichtverstoß) */
    DS_VIOL_STOP_SIGN = 4,      /* Anlage 2 StVO Z. 206 (STOP) */
    DS_VIOL_WRONG_WAY = 5,      /* Anlage 2 StVO Z. 220/267 (One-way) */
    DS_VIOL_NO_BLINKER = 6,     /* StVO § 9 Abs. 1 (Missing turn signal) */
    DS_VIOL_WRONG_LANE = 7,     /* StVO § 2 Abs. 1-2 (Rechtsfahrgebot) */
    DS_VIOL_PED_ZEBRA = 8,      /* StVO § 26 Abs. 1 (Pedestrian crossing) */
    DS_VIOL_CYCLIST_GAP = 9,    /* StVO § 5 Abs. 4 (1.5 m cyclist clearance) */
    DS_VIOL_TAILGATING = 10,    /* StVO § 4 Abs. 1 (Safe following distance) */
    DS_VIOL_RIGHT_OF_WAY = 11,  /* StVO § 8 Abs. 1 (Vorfahrt / Rechts vor Links) */
    DS_VIOL_COLLISION = 12,     /* StVO § 1 Abs. 2 (Collision) */
    DS_VIOL_NO_HEADLIGHTS = 13, /* StVO § 17 Abs. 1 & 3 (Headlights in fog/rain/snow/darkness) */
    DS_VIOL_WORKZONE_SPEED = 14,/* StVO § 3 Abs. 1 / RSA 21 (Speeding/barrier in Baustelle) */
    DS_VIOL_BUS_HAZARD = 15,    /* StVO § 20 Abs. 3 & 4 (Passing hazard-flashing bus > Schrittgeschwindigkeit) */
    DS_VIOL_RULE_COUNT = 16,
} ds_stvo_rule_t;

typedef enum : uint8_t {
    DS_SEV_MINOR = 1,
    DS_SEV_MAJOR = 2,
    DS_SEV_CRITICAL = 3, /* Immediate Practical Exam fail */
} ds_stvo_severity_t;

typedef enum : uint8_t {
    DS_EXAM_IDLE = 0,    /* Free drive + live StVO instructor */
    DS_EXAM_RUNNING = 1, /* Timed TÜV-style practical exam active */
    DS_EXAM_PASSED = 2,  /* Bestanden! */
    DS_EXAM_FAILED = 3,  /* Nicht bestanden */
} ds_exam_state_t;

typedef struct {
    uint32_t seq_id;
    ds_stvo_rule_t rule;
    ds_stvo_severity_t severity;
    uint8_t penalty_pts;
    double sim_time_s;
    char street[48];
} ds_stvo_event_t;

typedef struct {
    int32_t score; /* 0..100 (starts at 100) */
    uint32_t total_violations;
    uint32_t good_habits;
    float driven_dist_m;

    /* Practical driving exam state */
    ds_exam_state_t exam_state;
    float exam_elapsed_s;
    float exam_time_limit_s; /* 300 s (5 min) */
    float exam_dist_m;
    float exam_target_m;     /* 1200 m */
    ds_stvo_rule_t exam_fail_rule;

    /* Ring buffer of recent violations (newest appended) */
    ds_stvo_event_t log[DS_STVO_LOG_CAP];
    size_t log_count;
    uint32_t next_seq_id;

    /* Currently visible HUD violation banner */
    ds_stvo_event_t active_toast;
    float toast_timer;

    /* Per-rule deduplication cooldowns */
    float cooldown[DS_VIOL_RULE_COUNT];

    /* Continuous rule detector state */
    float speed_minor_timer;
    float speed_major_timer;
    float wrong_way_timer;
    float wrong_lane_timer;
    float tailgate_timer;
    float no_headlights_timer;
    float workzone_speed_timer;

    float recent_blinker_l;
    float recent_blinker_r;
    float recent_shoulder;
    float turn_yaw_accum;
    float prev_yaw_rad;
    float straight_timer;
    bool has_prev_yaw;

    /* Armed traffic light crossing detector */
    bool tl_armed;
    uint32_t tl_inter_id;
    uint8_t tl_phase_group;
    ds_vec3_t tl_pos;
    float tl_yaw;

    /* Armed STOP sign (DE:206) detector */
    bool stop_armed;
    ds_vec3_t stop_pos;
    float stop_yaw;
    float stop_dwell_s;
} ds_stvo_engine_t;

void ds_stvo_init(ds_stvo_engine_t *eng);
void ds_stvo_reset_session(ds_stvo_engine_t *eng);
void ds_stvo_start_exam(ds_stvo_engine_t *eng);
void ds_stvo_stop_exam(ds_stvo_engine_t *eng);

/* Notify engine that driver performed a shoulder check (Z/B) for positive coaching feedback. */
void ds_stvo_note_shoulder_check(ds_stvo_engine_t *eng);

/* Evaluates core German StVO rules for the current physics tick. */
void ds_stvo_step(
    ds_stvo_engine_t *eng,
    const ds_world_view_t *world,
    const ds_country_profile_t *country,
    const ds_vehicle_state_t *player,
    const ds_ai_traffic_t *traffic,
    const ds_pedestrians_t *peds,
    uint16_t speed_limit_kmh,
    const char *current_street,
    double sim_time_s,
    float dt
);

/* Evaluates v0.4.0 weather (StVO § 17), RSA 21 workzone (§ 3) & public bus (§ 20) rules. */
void ds_stvo_step_env(
    ds_stvo_engine_t *eng,
    const ds_vehicle_state_t *player,
    const ds_weather_state_t *weather,
    const ds_roadworks_t *roadworks,
    const ds_transit_t *transit,
    const char *current_street,
    double sim_time_s,
    float dt
);

/* Localized metadata & official German statute references for any StVO rule. */
const char *ds_stvo_rule_law_ref(ds_stvo_rule_t rule);
const char *ds_stvo_rule_law_url(ds_stvo_rule_t rule);
const char *ds_stvo_rule_title(ds_stvo_rule_t rule, ds_lang_t lang);
const char *ds_stvo_rule_tip(ds_stvo_rule_t rule, ds_lang_t lang);
uint8_t ds_stvo_rule_penalty(ds_stvo_rule_t rule);
ds_stvo_severity_t ds_stvo_rule_severity(ds_stvo_rule_t rule);

/* Serializes the violation log + exam summary as compact JSON for the UI drawer. */
size_t ds_stvo_log_to_json(
    const ds_stvo_engine_t *eng,
    ds_lang_t lang,
    char *buf,
    size_t cap
);

#endif /* DRIVESIM_RULES_STVO_ENGINE_H */
