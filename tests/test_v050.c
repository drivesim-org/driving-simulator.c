/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — v0.5.0 Unit Tests (BE Trailer Physics, C1/C Box Truck & Grundfahraufgaben) */

#include "exam/maneuvers.h"
#include "rules/license_cat.h"
#include "test_harness.h"
#include "vehicle/vehicle_def.h"
#include "vehicle/vehicle_physics.h"

#include <math.h>
#include <string.h>

static void test_categories_and_vehicles_v050(void) {
    const ds_license_cat_t *b = ds_license_cat_get(DS_LIC_B);
    const ds_license_cat_t *be = ds_license_cat_get(DS_LIC_BE);
    const ds_license_cat_t *c = ds_license_cat_get(DS_LIC_C);
    const ds_license_cat_t *ce = ds_license_cat_get(DS_LIC_CE);

    DS_CHECK(b != nullptr && b->available && !b->has_trailer);
    DS_CHECK(b->max_speed_rural_kmh == 100U && b->max_speed_motorway_kmh == 130U);

    DS_CHECK(be != nullptr && be->available && be->has_trailer);
    DS_CHECK(be->max_speed_rural_kmh == 80U && be->max_speed_motorway_kmh == 80U);

    DS_CHECK(c != nullptr && c->available && !c->has_trailer);
    DS_CHECK(c->max_speed_rural_kmh == 60U && c->max_speed_motorway_kmh == 80U);

    DS_CHECK(ce != nullptr && ce->available && ce->has_trailer);

    /* Builtin suv_trailer (Category BE) */
    ds_vehicle_def_t suv_be = {};
    ds_vehicle_def_init_builtin(&suv_be, "suv_trailer");
    DS_CHECK(strcmp(suv_be.id, "suv_trailer") == 0);
    DS_CHECK(suv_be.license_category == DS_LIC_BE);
    DS_CHECK(suv_be.hitch_supported && suv_be.has_trailer);
    DS_CHECK_NEAR(suv_be.trailer_length_m, 4.20f, 0.05f);
    DS_CHECK_NEAR(suv_be.trailer_axle_offset_m, 3.35f, 0.05f);
    DS_CHECK(strstr(suv_be.model_path, "family_suv/model.glb") != nullptr);

    /* Builtin box_truck_c (Category C1/C) */
    ds_vehicle_def_t truck = {};
    ds_vehicle_def_init_builtin(&truck, "box_truck_c");
    DS_CHECK(strcmp(truck.id, "box_truck_c") == 0);
    DS_CHECK(truck.license_category == DS_LIC_C);
    DS_CHECK(!truck.has_trailer);
    DS_CHECK_NEAR(truck.length_m, 7.60f, 0.05f);
    DS_CHECK_NEAR(truck.wheelbase_m, 4.30f, 0.05f);
    DS_CHECK(truck.mass_kg >= 7000.0f);

    /* Builtin v0.6.5 showcase vehicles across AM, A, CE, D, DE, L, T */
    ds_vehicle_def_t vchk = {};
    ds_vehicle_def_init_builtin(&vchk, "city_scooter_am");
    DS_CHECK(vchk.license_category == DS_LIC_AM && !vchk.has_trailer && vchk.max_speed_kmh <= 46.0f);
    ds_vehicle_def_init_builtin(&vchk, "sport_moto_a");
    DS_CHECK(vchk.license_category == DS_LIC_A && !vchk.has_trailer && vchk.wheel_count == 2U);
    ds_vehicle_def_init_builtin(&vchk, "box_truck_ce");
    DS_CHECK(vchk.license_category == DS_LIC_CE && vchk.has_trailer && vchk.trailer_length_m > 5.5f);
    ds_vehicle_def_init_builtin(&vchk, "city_bus_d");
    DS_CHECK(vchk.license_category == DS_LIC_D && !vchk.has_trailer && vchk.length_m > 10.5f);
    ds_vehicle_def_init_builtin(&vchk, "city_bus_de");
    DS_CHECK(vchk.license_category == DS_LIC_DE && vchk.has_trailer);
    ds_vehicle_def_init_builtin(&vchk, "farm_tractor_l");
    DS_CHECK(vchk.license_category == DS_LIC_LT && !vchk.has_trailer && vchk.max_speed_kmh <= 41.0f);
    ds_vehicle_def_init_builtin(&vchk, "farm_tractor_t");
    DS_CHECK(vchk.license_category == DS_LIC_LT && vchk.has_trailer && vchk.max_speed_kmh >= 59.0f);

    /* JSON parser with hitch & trailer blocks */
    const char *be_json =
        "{"
        "\"id\":\"suv_trailer\","
        "\"license_category\":\"BE\","
        "\"model\":\"assets/vehicles/family_suv/model.glb\","
        "\"dimensions\":{\"length_m\":4.65,\"width_m\":1.94,\"height_m\":1.66,\"wheelbase_m\":2.84,\"mass_kg\":2850},"
        "\"performance\":{\"power_kw\":170,\"max_speed_kmh\":120,\"max_steer_deg\":34,\"accel_mps2\":3.8,\"brake_mps2\":7.8},"
        "\"hitch\":{\"supported\":true,\"pos\":[0.0,0.48,2.40]},"
        "\"trailer\":{\"enabled\":true,\"length_m\":4.20,\"width_m\":2.04,\"height_m\":2.18,\"axle_offset_m\":3.25}"
        "}";
    ds_vehicle_def_t parsed = {};
    DS_CHECK(ds_vehicle_def_parse_json(be_json, strlen(be_json), &parsed) == DS_OK);
    DS_CHECK(strcmp(parsed.id, "suv_trailer") == 0);
    DS_CHECK(parsed.license_category == DS_LIC_BE);
    DS_CHECK(parsed.hitch_supported && parsed.has_trailer);
    DS_CHECK_NEAR(parsed.hitch_pos.z, 2.40f, 1e-3f);
    DS_CHECK_NEAR(parsed.trailer_length_m, 4.20f, 1e-3f);
    DS_CHECK_NEAR(parsed.trailer_axle_offset_m, 3.25f, 1e-3f);
}

static void test_trailer_articulated_physics(void) {
    ds_vehicle_def_t be_def = {};
    ds_vehicle_def_init_builtin(&be_def, "suv_trailer");

    /* 1. Reset aligns trailer straight behind hitch */
    ds_vehicle_state_t st = {};
    ds_vehicle_state_init(&st, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
    ds_vehicle_reset_trailer(&st, &be_def);
    DS_CHECK(st.trailer_active);
    DS_CHECK_NEAR(st.trailer_hitch_angle_deg, 0.0f, 0.01f);
    DS_CHECK(!st.trailer_jackknife_warn);
    DS_CHECK_NEAR(st.trailer_pos.x, 0.0f, 0.02f);
    DS_CHECK(st.trailer_pos.z > be_def.hitch_pos.z + 2.5f);

    /* 2. Forward driving straightens an initially angled trailer */
    st.trailer_yaw_rad = 32.0f * DS_DEG2RAD_F;
    st.speed_mps = 6.0f;
    st.gear = DS_GEAR_D;
    ds_vehicle_input_t fwd_in = {.throttle = 0.55f, .brake = 0.0f, .steer = 0.0f};
    for (int i = 0; i < 120; ++i) {
        ds_vehicle_step(&st, &be_def, &fwd_in, 1.0f / 60.0f);
    }
    DS_CHECK(fabsf(st.trailer_hitch_angle_deg) < 12.0f);
    DS_CHECK(!st.trailer_jackknife_warn);

    /* 3. Reverse driving amplifies initial angle and clamps at mechanical hitch stop (<= 78 deg) */
    ds_vehicle_state_init(&st, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
    ds_vehicle_reset_trailer(&st, &be_def);
    st.trailer_yaw_rad = 10.0f * DS_DEG2RAD_F;
    st.gear = DS_GEAR_R;
    st.speed_mps = -2.2f;
    ds_vehicle_input_t rev_in = {.throttle = 0.0f, .brake = 0.55f, .steer = -0.35f};
    bool saw_warn = false;
    float max_abs_deg = 0.0f;
    for (int i = 0; i < 360; ++i) {
        ds_vehicle_step(&st, &be_def, &rev_in, 1.0f / 60.0f);
        float a = fabsf(st.trailer_hitch_angle_deg);
        if (a > max_abs_deg) max_abs_deg = a;
        if (st.trailer_jackknife_warn) saw_warn = true;
    }
    DS_CHECK(max_abs_deg > 58.0f);
    DS_CHECK(max_abs_deg <= 78.05f);
    DS_CHECK(saw_warn);

    /* 4. Independent trailer ground pitch follows slope between hitch and axle */
    ds_vehicle_state_init(&st, (ds_vec3_t){0.0f, 10.0f, 0.0f}, 0.0f);
    ds_vehicle_reset_trailer(&st, &be_def);
    ds_vehicle_update_trailer_ground(&st, &be_def, 9.20f);
    DS_CHECK(st.trailer_pitch_rad > 0.10f);
    ds_vehicle_update_trailer_ground(&st, &be_def, 10.80f);
    DS_CHECK(st.trailer_pitch_rad < -0.10f);
}

static void test_grundfahraufgaben_maneuvers(void) {
    ds_vehicle_def_t car = {};
    ds_vehicle_def_init_builtin(&car, "compact_hatch");

    /* 1. Parallel Parking: successful reverse park + hold stop */
    ds_vehicle_state_t st = {};
    ds_vehicle_state_init(&st, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
    ds_maneuvers_t m = {};
    ds_maneuvers_init(&m);
    ds_maneuvers_start(&m, DS_MAN_PARALLEL_PARK, &st, &car, 1.0f);

    DS_CHECK(m.kind == DS_MAN_PARALLEL_PARK);
    DS_CHECK(m.state == DS_MAN_STATE_ACTIVE);
    DS_CHECK(m.has_bay && m.cone_count == 5U);

    ds_vehicle_input_t idle_in = {};
    /* Step once reversing toward bay to satisfy used_reverse */
    st.pos = m.bay_center;
    st.yaw_rad = m.bay_yaw_rad + 4.0f * DS_DEG2RAD_F;
    st.speed_mps = -0.8f;
    ds_maneuvers_step(&m, &st, &car, &idle_in, 0.05f);
    DS_CHECK(m.used_reverse && m.aligned_in_bay);

    /* Hold stop inside bay for 0.65s */
    st.speed_mps = 0.0f;
    for (int i = 0; i < 15; ++i) {
        ds_maneuvers_step(&m, &st, &car, &idle_in, 0.05f);
    }
    DS_CHECK(m.state == DS_MAN_STATE_PASSED);
    DS_CHECK(m.progress_pct == 100U);
    DS_CHECK((m.completed_mask & (1U << DS_MAN_PARALLEL_PARK)) != 0U);

    /* 2. Parallel Parking: hitting a pylon fails immediately */
    ds_vehicle_state_init(&st, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
    ds_maneuvers_start(&m, DS_MAN_PARALLEL_PARK, &st, &car, 1.0f);
    st.pos = m.cones[0].pos;
    ds_maneuvers_step(&m, &st, &car, &idle_in, 0.05f);
    DS_CHECK(m.state == DS_MAN_STATE_FAILED);
    DS_CHECK(m.cone_hits == 1U && m.cones[0].knocked);
    /* Completed mask from earlier pass must persist */
    DS_CHECK((m.completed_mask & (1U << DS_MAN_PARALLEL_PARK)) != 0U);

    /* 3. 90-degree Bay Parking: spawns 6 cones & passes when reversed into bay */
    ds_vehicle_state_init(&st, (ds_vec3_t){5.0f, 0.0f, 5.0f}, 0.3f);
    ds_maneuvers_start(&m, DS_MAN_BAY_PARK, &st, &car, 1.0f);
    DS_CHECK(m.has_bay && m.cone_count == 6U);
    st.pos = m.bay_center;
    st.yaw_rad = m.bay_yaw_rad;
    st.speed_mps = -0.5f;
    ds_maneuvers_step(&m, &st, &car, &idle_in, 0.05f);
    st.speed_mps = 0.0f;
    for (int i = 0; i < 15; ++i) {
        ds_maneuvers_step(&m, &st, &car, &idle_in, 0.05f);
    }
    DS_CHECK(m.state == DS_MAN_STATE_PASSED);
    DS_CHECK((m.completed_mask & (1U << DS_MAN_BAY_PARK)) != 0U);

    /* 4. Emergency Braking (Gefahrenbremsung): grip-adapted target + full stop pass */
    ds_vehicle_state_init(&st, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
    ds_maneuvers_start(&m, DS_MAN_EMERGENCY_BRAKE, &st, &car, 0.46f);
    DS_CHECK_NEAR(m.target_speed_kmh, 34.0f, 0.1f);
    float snow_dist = m.target_brake_dist_m;

    ds_maneuvers_start(&m, DS_MAN_EMERGENCY_BRAKE, &st, &car, 1.0f);
    DS_CHECK_NEAR(m.target_speed_kmh, 40.0f, 0.1f);
    DS_CHECK(snow_dist > m.target_brake_dist_m);

    /* Accelerate real vehicle physics until STOP cue fires */
    ds_vehicle_input_t gas_in = {.throttle = 1.0f, .brake = 0.0f};
    for (int i = 0; i < 400 && m.state == DS_MAN_STATE_ACTIVE; ++i) {
        ds_vehicle_step(&st, &car, &gas_in, 1.0f / 60.0f);
        ds_maneuvers_step(&m, &st, &car, &gas_in, 1.0f / 60.0f);
    }
    DS_CHECK(m.state == DS_MAN_STATE_BRAKE_CUE);

    /* Full emergency brake until standstill */
    ds_vehicle_input_t brake_in = {.throttle = 0.0f, .brake = 1.0f};
    for (int i = 0; i < 300 && m.state == DS_MAN_STATE_BRAKE_CUE; ++i) {
        ds_vehicle_step(&st, &car, &brake_in, 1.0f / 60.0f);
        ds_maneuvers_step(&m, &st, &car, &brake_in, 1.0f / 60.0f);
    }
    DS_CHECK(m.state == DS_MAN_STATE_PASSED);
    DS_CHECK(m.brake_applied);
    DS_CHECK(m.measured_brake_dist_m > 2.0f && m.measured_brake_dist_m <= m.target_brake_dist_m);
    DS_CHECK((m.completed_mask & (1U << DS_MAN_EMERGENCY_BRAKE)) != 0U);

    /* 5. 3-Point U-Turn: 180 deg turn in corridor passes */
    ds_vehicle_state_init(&st, (ds_vec3_t){0.0f, 0.0f, 0.0f}, 0.0f);
    ds_maneuvers_start(&m, DS_MAN_UTURN, &st, &car, 1.0f);
    DS_CHECK(m.has_bay && m.cone_count == 4U);
    st.pos = m.bay_center;
    st.yaw_rad = DS_PI_F;
    st.speed_mps = 0.0f;
    for (int i = 0; i < 15; ++i) {
        ds_maneuvers_step(&m, &st, &car, &idle_in, 0.05f);
    }
    DS_CHECK(m.state == DS_MAN_STATE_PASSED);
    DS_CHECK((m.completed_mask & (1U << DS_MAN_UTURN)) != 0U);
}

void test_v050_run(void) {
    test_categories_and_vehicles_v050();
    test_trailer_articulated_physics();
    test_grundfahraufgaben_maneuvers();
}
