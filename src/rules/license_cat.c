/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Driving license category registry */

#include "rules/license_cat.h"
#include <string.h>

static const ds_license_cat_t DS_LICENSE_CATS[DS_LIC_COUNT] = {
    [DS_LIC_AM] = {
        .id = DS_LIC_AM,
        .code = "AM",
        .short_label = "AM",
        .available = false,
        .has_trailer = false,
        .max_mass_kg = 350,
        .max_speed_rural_kmh = 45,
        .max_speed_motorway_kmh = 0,
        .desc = {
            [DS_LANG_EN] = "Mopeds & Light Scooters (up to 45 km/h)",
            [DS_LANG_DE] = "Kleinkrafträder & Mopeds (bis 45 km/h)",
            [DS_LANG_RU] = "Мопеды и скутеры (до 45 км/ч)",
            [DS_LANG_ES] = "Ciclomotores (hasta 45 km/h)",
            [DS_LANG_FR] = "Cyclomoteurs (jusqu'à 45 km/h)",
        },
    },
    [DS_LIC_A] = {
        .id = DS_LIC_A,
        .code = "A",
        .short_label = "A1/A2/A",
        .available = false,
        .has_trailer = false,
        .max_mass_kg = 500,
        .max_speed_rural_kmh = 100,
        .max_speed_motorway_kmh = 130,
        .desc = {
            [DS_LANG_EN] = "Motorcycles (A1, A2, A)",
            [DS_LANG_DE] = "Motorräder (A1, A2, A)",
            [DS_LANG_RU] = "Мотоциклы (A1, A2, A)",
            [DS_LANG_ES] = "Motocicletas (A1, A2, A)",
            [DS_LANG_FR] = "Motos (A1, A2, A)",
        },
    },
    [DS_LIC_B] = {
        .id = DS_LIC_B,
        .code = "B",
        .short_label = "B",
        .available = true,
        .has_trailer = false,
        .max_mass_kg = 3500,
        .max_speed_rural_kmh = 100,
        .max_speed_motorway_kmh = 130,
        .desc = {
            [DS_LANG_EN] = "Passenger Cars (up to 3.5 t)",
            [DS_LANG_DE] = "PKW (bis 3,5 t)",
            [DS_LANG_RU] = "Легковые автомобили (до 3,5 т)",
            [DS_LANG_ES] = "Turismos (hasta 3,5 t)",
            [DS_LANG_FR] = "Voitures particulières (jusqu'à 3,5 t)",
        },
    },
    [DS_LIC_BE] = {
        .id = DS_LIC_BE,
        .code = "BE",
        .short_label = "BE",
        .available = false,
        .has_trailer = true,
        .max_mass_kg = 7000,
        .max_speed_rural_kmh = 80,
        .max_speed_motorway_kmh = 80,
        .desc = {
            [DS_LANG_EN] = "Passenger Car + Heavy Trailer",
            [DS_LANG_DE] = "PKW mit schwerem Anhänger",
            [DS_LANG_RU] = "Легковой автомобиль с прицепом",
            [DS_LANG_ES] = "Turismo con remolque pesado",
            [DS_LANG_FR] = "Voiture avec remorque lourde",
        },
    },
    [DS_LIC_C] = {
        .id = DS_LIC_C,
        .code = "C",
        .short_label = "C1 / C",
        .available = false,
        .has_trailer = false,
        .max_mass_kg = 40000,
        .max_speed_rural_kmh = 60,
        .max_speed_motorway_kmh = 80,
        .desc = {
            [DS_LANG_EN] = "Commercial Trucks",
            [DS_LANG_DE] = "LKW",
            [DS_LANG_RU] = "Грузовые автомобили",
            [DS_LANG_ES] = "Camiones",
            [DS_LANG_FR] = "Poids lourds",
        },
    },
    [DS_LIC_CE] = {
        .id = DS_LIC_CE,
        .code = "CE",
        .short_label = "C1E / CE",
        .available = false,
        .has_trailer = true,
        .max_mass_kg = 40000,
        .max_speed_rural_kmh = 60,
        .max_speed_motorway_kmh = 80,
        .desc = {
            [DS_LANG_EN] = "Trucks with Trailer / Semi",
            [DS_LANG_DE] = "LKW mit Anhänger / Sattelzug",
            [DS_LANG_RU] = "Грузовики с прицепом / автопоезда",
            [DS_LANG_ES] = "Camiones con remolque",
            [DS_LANG_FR] = "Poids lourds avec remorque",
        },
    },
    [DS_LIC_D] = {
        .id = DS_LIC_D,
        .code = "D",
        .short_label = "D1 / D",
        .available = false,
        .has_trailer = false,
        .max_mass_kg = 18000,
        .max_speed_rural_kmh = 80,
        .max_speed_motorway_kmh = 100,
        .desc = {
            [DS_LANG_EN] = "Buses & Coaches",
            [DS_LANG_DE] = "Busse",
            [DS_LANG_RU] = "Автобусы",
            [DS_LANG_ES] = "Autobuses",
            [DS_LANG_FR] = "Autobus et autocars",
        },
    },
    [DS_LIC_DE] = {
        .id = DS_LIC_DE,
        .code = "DE",
        .short_label = "D1E / DE",
        .available = false,
        .has_trailer = true,
        .max_mass_kg = 24000,
        .max_speed_rural_kmh = 80,
        .max_speed_motorway_kmh = 80,
        .desc = {
            [DS_LANG_EN] = "Buses with Trailer",
            [DS_LANG_DE] = "Busse mit Anhänger",
            [DS_LANG_RU] = "Автобусы с прицепом",
            [DS_LANG_ES] = "Autobuses con remolque",
            [DS_LANG_FR] = "Autobus avec remorque",
        },
    },
    [DS_LIC_LT] = {
        .id = DS_LIC_LT,
        .code = "LT",
        .short_label = "L / T",
        .available = false,
        .has_trailer = true,
        .max_mass_kg = 40000,
        .max_speed_rural_kmh = 60,
        .max_speed_motorway_kmh = 0,
        .desc = {
            [DS_LANG_EN] = "Agricultural Tractors",
            [DS_LANG_DE] = "Land- und Forstwirtschaft",
            [DS_LANG_RU] = "Сельскохозяйственная техника",
            [DS_LANG_ES] = "Tractores agrícolas",
            [DS_LANG_FR] = "Tracteurs agricoles",
        },
    },
};

size_t ds_license_cat_count(void) {
    return DS_LIC_COUNT;
}

const ds_license_cat_t *ds_license_cat_get(ds_license_cat_id_t id) {
    if (id >= DS_LIC_COUNT) return nullptr;
    return &DS_LICENSE_CATS[id];
}

const ds_license_cat_t *ds_license_cat_find_by_code(const char *code) {
    if (code == nullptr) return nullptr;
    for (uint8_t i = 0; i < DS_LIC_COUNT; ++i) {
        if (strcmp(DS_LICENSE_CATS[i].code, code) == 0) {
            return &DS_LICENSE_CATS[i];
        }
    }
    return nullptr;
}
