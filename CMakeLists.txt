# SPDX-License-Identifier: AGPL-3.0-only
# DriveSim 2: Your Streets — Unified C23 CMake configuration (Emscripten WASM + Native tests)

cmake_minimum_required(VERSION 3.22)
project(drivesim2 LANGUAGES C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(DRIVESIM_SANITIZERS "Enable ASan and UBSan on native builds" OFF)

set(DRIVESIM_CORE_SOURCES
    src/core/geo.c
    src/core/sun.c
    src/core/settings.c
    src/drive/autopilot.c
    src/drive/tours.c
    src/env/weather.c
    src/env/roadworks.c
    src/exam/exam_pack.c
    src/exam/maneuvers.c
    src/i18n/i18n.c
    src/i18n/changelog.c
    src/map/dsmt_format.c
    src/map/road_surface.c
    src/map/router.c
    src/map/snap_to_road.c
    src/map/traffic_lights.c
    src/render/camera.c
    src/render/city_style.c
    src/render/led_font.c
    src/rules/license_cat.c
    src/rules/country_profile.c
    src/rules/stvo_engine.c
    src/traffic/ai_traffic.c
    src/traffic/pedestrians.c
    src/traffic/transit.c
    src/vehicle/vehicle_def.c
    src/vehicle/vehicle_lights.c
    src/vehicle/vehicle_physics.c
)

add_library(drivesim_core STATIC ${DRIVESIM_CORE_SOURCES})
target_include_directories(drivesim_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    SYSTEM PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)
target_compile_options(drivesim_core PRIVATE -Wall -Wextra -Werror)

if(EMSCRIPTEN)
    add_library(drivesim_third_party STATIC src/render/third_party_impl.c)
    target_include_directories(drivesim_third_party SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)

    add_executable(drivesim
        src/main.c
        src/app.c
        src/map/road_mesh.c
        src/map/tile_loader.c
        src/render/gl_ctx.c
        src/render/shaders.c
        src/render/glb_loader.c
        src/render/hud_render.c
        src/render/renderer.c
    )
    target_link_libraries(drivesim PRIVATE drivesim_core drivesim_third_party)
    target_compile_options(drivesim PRIVATE -Wall -Wextra -Werror)

    set_target_properties(drivesim PROPERTIES
        OUTPUT_NAME "drivesim"
        SUFFIX ".js"
    )

    target_link_options(drivesim PRIVATE
        -sUSE_WEBGL2=1
        -sFULL_ES3=1
        -sALLOW_MEMORY_GROWTH=1
        -sFETCH=1
        -sENVIRONMENT=web
        "-sEXPORTED_FUNCTIONS=_main,_ds_get_version,_ds_get_i18n,_ds_set_lang,_ds_get_lang,_ds_get_changelog_count,_ds_get_changelog_version,_ds_get_changelog_title,_ds_get_changelog_body,_ds_get_categories_json,_ds_get_hud_json,_ds_get_route_json,_ds_get_trail_json,_ds_get_settings_json,_ds_load_settings_json,_ds_set_time_mode,_ds_set_manual_hour,_ds_set_audio_enabled,_ds_set_camera_mode,_ds_set_utc_clock,_ds_set_screen,_ds_select_vehicle,_ds_on_gps_position,_ds_on_gps_fallback,_ds_input_analog,_ds_input_analog_v2,_ds_action_handbrake,_ds_action_blinker_left,_ds_action_blinker_right,_ds_action_hazard,_ds_action_low_beam,_ds_action_high_beam,_ds_action_cruise,_ds_action_cruise_adj,_ds_action_cycle_camera,_ds_action_shift_up,_ds_action_shift_down,_ds_action_set_gear,_ds_action_restart_engine,_ds_set_transmission,_ds_set_engine_power,_ds_set_gfx_quality,_ds_set_shadows,_ds_set_antialias,_ds_set_satellite,_ds_set_virtual_mirrors,_ds_action_toggle_mirrors,_ds_set_smart_look,_ds_set_cockpit_opacity,_ds_set_seat_fov,_ds_set_poi_mask,_ds_set_poi_3d,_ds_set_voice_guidance,_ds_set_controls_opacity,_ds_set_minimap_rect,_ds_cam_free_look,_ds_cam_reset_look,_ds_cam_shoulder,_ds_action_toggle_photo,_ds_photo_move,_ds_teleport_geo,_ds_teleport_screen,_ds_route_to,_ds_action_route_clear,_ds_set_render_paused,_ds_get_violations_json,_ds_get_traffic_json,_ds_set_traffic_density,_ds_set_stvo_instructor,_ds_action_start_exam,_ds_action_stop_exam,_ds_action_reset_stvo,_ds_get_env_json,_ds_set_weather_mode,_ds_action_cycle_weather,_ds_set_live_weather,_ds_set_roadworks_enabled,_ds_set_transit_enabled,_ds_set_category,_ds_action_start_maneuver,_ds_action_stop_maneuver,_ds_on_sat_tex_done,_ds_theory_load_pack,_ds_theory_set_modal_open,_ds_theory_start_session,_ds_theory_toggle_choice,_ds_theory_toggle_flag,_ds_theory_goto,_ds_theory_check_current,_ds_theory_submit,_ds_theory_get_state_json,_ds_theory_load_mastery_json,_ds_theory_get_mastery_json,_ds_autopilot_start_demo,_ds_autopilot_set_enabled,_ds_tour_get_catalog_json,_ds_tour_start_builtin,_ds_tour_start_custom_json,_ds_tour_skip_stop,_ds_tour_stop,_ds_tour_get_state_json"
        "-sEXPORTED_RUNTIME_METHODS=ccall,cwrap,UTF8ToString,stringToUTF8,lengthBytesUTF8"
    )

    # Assemble clean static dist/ output alongside the WASM bundle.
    set(DRIVESIM_DIST_DIR "${CMAKE_BINARY_DIR}/dist")
    add_custom_command(TARGET drivesim POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${DRIVESIM_DIST_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/drivesim.js"
            "${CMAKE_BINARY_DIR}/drivesim.wasm"
            "${CMAKE_CURRENT_SOURCE_DIR}/web/index.html"
            "${CMAKE_CURRENT_SOURCE_DIR}/web/style.css"
            "${CMAKE_CURRENT_SOURCE_DIR}/web/glue.js"
            "${CMAKE_CURRENT_SOURCE_DIR}/web/sw.js"
            "${CMAKE_CURRENT_SOURCE_DIR}/web/manifest.webmanifest"
            "${DRIVESIM_DIST_DIR}/"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets"
            "${DRIVESIM_DIST_DIR}/assets"
        COMMENT "Packaging DriveSim 2 static dist/ bundle"
    )
else()
    if(DRIVESIM_SANITIZERS)
        target_compile_options(drivesim_core PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(drivesim_core INTERFACE -fsanitize=address,undefined)
    endif()

    add_executable(dsmt_writer
        tools/map-builder/dsmt_writer.c
    )
    target_link_libraries(dsmt_writer PRIVATE drivesim_core m)
    target_compile_options(dsmt_writer PRIVATE -Wall -Wextra -Werror)

    enable_testing()
    add_executable(drivesim_tests
        tests/test_main.c
        tests/test_geo.c
        tests/test_sun.c
        tests/test_i18n.c
        tests/test_dsmt.c
        tests/test_physics.c
        tests/test_stvo.c
        tests/test_env.c
        tests/test_v050.c
        tests/test_v060.c
        tests/test_v067.c
        tests/test_v070.c
        tests/test_v080.c
        tests/test_v081.c
    )
    target_link_libraries(drivesim_tests PRIVATE drivesim_core m)
    target_compile_options(drivesim_tests PRIVATE -Wall -Wextra -Werror)
    add_test(NAME drivesim_unit_tests COMMAND drivesim_tests)
endif()
