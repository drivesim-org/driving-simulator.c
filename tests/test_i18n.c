/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Localization, changelog, license categories & country profile tests */

#include "i18n/changelog.h"
#include "i18n/i18n.h"
#include "rules/country_profile.h"
#include "rules/license_cat.h"
#include "test_harness.h"

#include <string.h>

void test_i18n_run(void) {
    /* Exact localized game titles across all 5 languages. */
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_EN, DS_STR_APP_TITLE), "DriveSim 2: Your Streets") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_DE, DS_STR_APP_TITLE), "DriveSim 2: Deine Straßen") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_APP_TITLE), "DriveSim 2: Твои Улицы") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_ES, DS_STR_APP_TITLE), "DriveSim 2: Tus Calles") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_FR, DS_STR_APP_TITLE), "DriveSim 2: Tes Rues") == 0);

    /* Every string ID must resolve to a non-empty string in all 5 languages. */
    for (uint8_t lang = 0; lang < DS_LANG_COUNT; ++lang) {
        for (uint16_t sid = 0; sid < DS_STR_COUNT; ++sid) {
            const char *s = ds_i18n_get((ds_lang_t)lang, (ds_str_id_t)sid);
            DS_CHECK(s != nullptr && s[0] != '\0');
        }
    }

    /* "What's new" changelog MUST be translated into all 5 languages, including Russian. */
    DS_CHECK(ds_changelog_count() >= 17);
    DS_CHECK(strcmp(ds_changelog_get(0)->version, "0.8.1") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_TOUR_TITLE), "Обзорные туры по улицам") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_FAVRT_TITLE), "Избранные маршруты") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_AP_TAKE_OVER), "Перехватить") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_THEORY_TITLE), "Теория и экзамен") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_THEORY_PASSED), "ЭКЗАМЕН ПО ТЕОРИИ СДАН") == 0);
    DS_CHECK(strstr(ds_i18n_get(DS_LANG_RU, DS_STR_THEORY_FIVE_PT_FAIL), "5 баллов") != nullptr);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_POI_TRANSIT), "Остановки общественного транспорта") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_CONTROLS_OPACITY), "Прозрачность кнопок управления") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_SUBDESC_B), "Легковой автомобиль") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_MODE_FREE_DRIVE), "Свободная езда") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_PICK_ON_MAP), "Выбрать на карте") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_TRANS_AUTO_FULL), "Автоматическая коробка") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_TRANS_MANUAL_ASSIST), "Механика (с помощником сцепления)") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_TRANS_MANUAL_CLUTCH), "Механика (сцепление самостоятельно)") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_LOAD_LOADED), "Гружёный") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_BUS_INTERCITY), "Междугородний") == 0);
    DS_CHECK(strcmp(ds_i18n_get(DS_LANG_RU, DS_STR_CLUTCH), "Сцепление") == 0);
    for (size_t i = 0; i < ds_changelog_count(); ++i) {
        const ds_changelog_entry_t *e = ds_changelog_get(i);
        DS_CHECK(e != nullptr);
        DS_CHECK(e->version != nullptr && strlen(e->version) >= 5);
        for (uint8_t lang = 0; lang < DS_LANG_COUNT; ++lang) {
            DS_CHECK(e->title[lang] != nullptr && strlen(e->title[lang]) > 5);
            DS_CHECK(e->body[lang] != nullptr && strlen(e->body[lang]) > 20);
        }
    }

    /* License categories: all 9 registered (AM, A, B, BE, C, CE, D, DE, LT) and active with 3D vehicles in v0.6.5. */
    DS_CHECK(ds_license_cat_count() == DS_LIC_COUNT);
    DS_CHECK(ds_license_cat_count() == 9U);
    const ds_license_cat_t *cat_am = ds_license_cat_find_by_code("AM");
    DS_CHECK(cat_am != nullptr && cat_am->available && !cat_am->has_trailer);
    const ds_license_cat_t *cat_a = ds_license_cat_find_by_code("A");
    DS_CHECK(cat_a != nullptr && cat_a->available && !cat_a->has_trailer);
    const ds_license_cat_t *cat_b = ds_license_cat_find_by_code("B");
    DS_CHECK(cat_b != nullptr && cat_b->available && !cat_b->has_trailer);
    const ds_license_cat_t *cat_be = ds_license_cat_find_by_code("BE");
    DS_CHECK(cat_be != nullptr && cat_be->available && cat_be->has_trailer);
    const ds_license_cat_t *cat_c = ds_license_cat_find_by_code("C");
    DS_CHECK(cat_c != nullptr && cat_c->available && !cat_c->has_trailer);
    const ds_license_cat_t *cat_d = ds_license_cat_find_by_code("D");
    DS_CHECK(cat_d != nullptr && cat_d->available && !cat_d->has_trailer);
    const ds_license_cat_t *cat_lt = ds_license_cat_find_by_code("LT");
    DS_CHECK(cat_lt != nullptr && cat_lt->available && cat_lt->has_trailer);

    /* CountryRuleProfile JSON parser test (validates non-DE profile parsing too). */
    const char *sample_json =
        "{\"iso\":\"FI\",\"name\":\"Finland\",\"law_code\":\"Tieliikennelaki\","
        "\"drive_side\":\"right\",\"speed_unit\":\"km/h\","
        "\"default_limits_kmh\":{\"urban\":50,\"rural\":80,\"motorway_advisory\":120},"
        "\"traffic_light\":{\"has_red_yellow\":true,\"green_duration_s\":20.0}}";
    ds_country_profile_t prof = {};
    DS_CHECK(ds_country_profile_parse_json(sample_json, strlen(sample_json), &prof) == DS_OK);
    DS_CHECK(strcmp(prof.iso, "FI") == 0);
    DS_CHECK(strcmp(prof.law_code, "Tieliikennelaki") == 0);
    DS_CHECK(prof.limit_rural_kmh == 80);
    DS_CHECK_NEAR(prof.signal_green_s, 20.0f, 1e-4f);
}
