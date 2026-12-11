/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Top-level application state & C23 simulation loop */

#ifndef DRIVESIM_APP_H
#define DRIVESIM_APP_H

#include "core/geo.h"
#include "core/settings.h"
#include "core/sun.h"
#include "core/types.h"
#include "drive/autopilot.h"
#include "drive/tours.h"
#include "env/roadworks.h"
#include "env/weather.h"
#include "exam/exam_pack.h"
#include "exam/maneuvers.h"
#include "i18n/i18n.h"
#include "map/router.h"
#include "rules/country_profile.h"
#include "rules/license_cat.h"
#include "rules/stvo_engine.h"
#include "traffic/ai_traffic.h"
#include "traffic/pedestrians.h"
#include "traffic/transit.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_physics.h"

#ifdef __EMSCRIPTEN__

#include "map/tile_loader.h"
#include "render/camera.h"
#include "render/gl_ctx.h"
#include "render/renderer.h"

typedef enum : uint8_t {
    DS_SCREEN_CATEGORY = 0,
    DS_SCREEN_VEHICLE = 1,
    DS_SCREEN_DRIVING = 2,
} ds_screen_t;

typedef struct {
    ds_gl_ctx_t gl;
    ds_renderer_t renderer;
    ds_tile_manager_t tiles;
    ds_camera_t camera;

    ds_country_profile_t country;
    ds_settings_t settings;
    ds_utc_datetime_t utc_now;
    ds_screen_t screen;
    ds_license_cat_id_t selected_category;

    ds_vehicle_def_t vehicle_def;
    ds_vehicle_state_t vehicle;
    ds_vehicle_input_t input;

    /* Pure C23 A* road routing graph, active Route Advisor & driven trail */
    ds_routing_graph_t routing_graph;
    ds_route_t route;
    ds_driven_trail_t trail;

    /* v0.3.0 AI road traffic, animated pedestrians/cyclists & live StVO rules engine */
    ds_ai_traffic_t traffic;
    ds_pedestrians_t pedestrians;
    ds_stvo_engine_t stvo;

    /* v0.4.0 Dynamic weather & grip, German RSA 21 roadworks & Public Transit */
    ds_weather_state_t weather;
    ds_roadworks_t roadworks;
    ds_transit_t transit;

    /* v0.5.0 German Driving School Maneuvers (Grundfahraufgaben) */
    ds_maneuvers_t maneuvers;

    /* v0.7.0 Modular TheoryExamPack, Theory Lessons, Smart Study & TÜV Mock Exam */
    ds_theory_exam_pack_t theory_pack;
    ds_theory_session_t theory_session;
    char theory_requested_cat[8];
    bool theory_modal_open;
    ds_theory_mode_t theory_pending_mode;
    char theory_pending_topic[32];
    bool theory_pending_start;

    /* v0.8.0 Autonomous StVO Demo Drive, Guided Street Tours & Custom Favorite Routes */
    ds_autopilot_t autopilot;
    ds_tour_runner_t tour;
    bool autopilot_takeover_pulse;
    bool autopilot_prev_blinker_l;
    bool autopilot_prev_blinker_r;

    /* Photo Mode (F) input velocities */
    float photo_fwd;
    float photo_right;
    float photo_up;
    bool photo_fast;
    bool render_paused;

    double last_time_s;
    double sim_time_s;
    float preview_angle;
    float preview_dist;
    float preview_height;
    float preview_shift_z;
    float preview_tgt_y;
    bool preview_cam_init;

    /* GPS / Snap-to-Road / Teleports */
    bool pending_snap;
    bool snapped_once;
    ds_latlon_t target_spawn;
    char current_street[64];
    uint16_t current_speed_limit_kmh;
    int notice_str_id;
    float notice_timer;
    bool pending_click_audio;

    /* Cached JSON output buffers for thin JS glue */
    char hud_json[4096];
    char settings_json[1280];
    char categories_json[2048];
    char route_json[32768];
    char trail_json[16384];
    char violations_json[8192];
    char traffic_json[2048];
    char env_json[8192];
    char theory_json[16384];
    char mastery_json[16384];
    char tour_json[12288];
} ds_app_t;

ds_result_t ds_app_init(ds_app_t *app);
void ds_app_frame(ds_app_t *app);
void ds_app_apply_settings(ds_app_t *app);
void ds_app_select_vehicle(ds_app_t *app, const char *vehicle_id);
void ds_app_start_driving(ds_app_t *app);
void ds_app_on_gps_position(ds_app_t *app, double lat, double lon);
void ds_app_on_gps_fallback(ds_app_t *app);
void ds_app_teleport_geo(ds_app_t *app, double lat, double lon);
bool ds_app_teleport_screen(ds_app_t *app, float ndc_x, float ndc_y);
bool ds_app_route_to(ds_app_t *app, double lat, double lon, const char *label);
void ds_app_route_clear(ds_app_t *app);
void ds_app_start_maneuver(ds_app_t *app, ds_maneuver_kind_t kind);
void ds_app_stop_maneuver(ds_app_t *app);
void ds_app_load_theory_pack(ds_app_t *app, const char *cat_code);
void ds_app_autopilot_start_demo(ds_app_t *app);
void ds_app_autopilot_set_enabled(ds_app_t *app, bool enabled);
bool ds_app_tour_start_builtin(ds_app_t *app, int tour_idx, bool auto_drive);
bool ds_app_tour_start_custom_json(ds_app_t *app, const char *json, size_t len, bool teleport_start);
bool ds_app_tour_skip_stop(ds_app_t *app);
void ds_app_tour_stop(ds_app_t *app);
const char *ds_app_build_hud_json(ds_app_t *app);
const char *ds_app_build_categories_json(ds_app_t *app);
const char *ds_app_build_route_json(ds_app_t *app);
const char *ds_app_build_trail_json(ds_app_t *app);
const char *ds_app_build_violations_json(ds_app_t *app);
const char *ds_app_build_traffic_json(ds_app_t *app);
const char *ds_app_build_env_json(ds_app_t *app);
const char *ds_app_build_theory_json(ds_app_t *app);
const char *ds_app_build_mastery_json(ds_app_t *app);
const char *ds_app_build_tour_catalog_json(ds_app_t *app);
const char *ds_app_build_tour_state_json(ds_app_t *app);

#endif /* __EMSCRIPTEN__ */

#endif /* DRIVESIM_APP_H */
