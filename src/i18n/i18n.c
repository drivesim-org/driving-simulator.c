/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — 5-language localization tables */

#include "i18n/i18n.h"
#include <string.h>

static const char *const DS_LANG_CODES[DS_LANG_COUNT] = {
    [DS_LANG_EN] = "en",
    [DS_LANG_DE] = "de",
    [DS_LANG_RU] = "ru",
    [DS_LANG_ES] = "es",
    [DS_LANG_FR] = "fr",
};

static const char *const DS_LANG_NAMES[DS_LANG_COUNT] = {
    [DS_LANG_EN] = "English",
    [DS_LANG_DE] = "Deutsch",
    [DS_LANG_RU] = "Русский",
    [DS_LANG_ES] = "Español",
    [DS_LANG_FR] = "Français",
};

static const char *const DS_STRINGS[DS_LANG_COUNT][DS_STR_COUNT] = {
    [DS_LANG_EN] = {
        [DS_STR_APP_TITLE] = "DriveSim 2: Your Streets",
        [DS_STR_SUBTITLE] = "3D Web Driving Simulator on Real Streets (DE / StVO)",
        [DS_STR_SELECT_CATEGORY] = "Choose Driving License Category",
        [DS_STR_SELECT_VEHICLE] = "Choose Vehicle",
        [DS_STR_COMING_SOON] = "Coming soon",
        [DS_STR_START_DRIVING] = "Start Driving",
        [DS_STR_BACK] = "Back",
        [DS_STR_SETTINGS] = "Settings",
        [DS_STR_WHATS_NEW] = "What's new",
        [DS_STR_CLOSE] = "Close",
        [DS_STR_LANGUAGE] = "Language",
        [DS_STR_TIME_MODE] = "Time of day",
        [DS_STR_TIME_DAYTIME] = "Daytime (default)",
        [DS_STR_TIME_REAL] = "Real astronomical time",
        [DS_STR_TIME_MANUAL] = "Manual time slider",
        [DS_STR_TIME_HOUR] = "Local hour",
        [DS_STR_AUDIO_ENABLED] = "Sound effects",
        [DS_STR_CAMERA_MODE] = "Camera view",
        [DS_STR_CAM_CHASE] = "Third-person",
        [DS_STR_CAM_HOOD] = "Hood",
        [DS_STR_CAM_COCKPIT] = "Cockpit",
        [DS_STR_GPS_LOCATING] = "Requesting GPS position...",
        [DS_STR_GPS_FALLBACK_NOTICE] = "Spawned on Friedrich-Ebert-Allee, 34225 Baunatal (outside map or GPS unavailable).",
        [DS_STR_GPS_SNAPPED_NOTICE] = "Position snapped to the nearest road lane.",
        [DS_STR_EXIT_CONFIRM_TITLE] = "Leave DriveSim 2?",
        [DS_STR_EXIT_CONFIRM_BODY] = "Do you want to continue driving or exit to the menu?",
        [DS_STR_CONTINUE] = "Continue",
        [DS_STR_EXIT] = "Exit",
        [DS_STR_HANDBRAKE] = "HANDBRAKE",
        [DS_STR_CRUISE_CONTROL] = "TEMPOMAT",
        [DS_STR_SPEED_UNIT_KMH] = "km/h",
        [DS_STR_COUNTRY_ACTIVE] = "Rules: Germany (StVO)",
        [DS_STR_TRANSMISSION_AUTO] = "Automatic (AT)",
        [DS_STR_CONTROLS_HINT] = "W/S Gas/Brake · A/D Steer · Space Handbrake · Q/E Blinkers · X Hazard · L Lights · K High Beam · H Horn · T Tempomat · C Camera",
        [DS_STR_LICENSE_NOTICE] = "100% FOSS · GNU AGPLv3-only",
    },
    [DS_LANG_DE] = {
        [DS_STR_APP_TITLE] = "DriveSim 2: Deine Straßen",
        [DS_STR_SUBTITLE] = "3D-Web-Fahrsimulator auf echten Straßen (DE / StVO)",
        [DS_STR_SELECT_CATEGORY] = "Führerscheinklasse wählen",
        [DS_STR_SELECT_VEHICLE] = "Fahrzeug wählen",
        [DS_STR_COMING_SOON] = "Demnächst",
        [DS_STR_START_DRIVING] = "Fahrt starten",
        [DS_STR_BACK] = "Zurück",
        [DS_STR_SETTINGS] = "Einstellungen",
        [DS_STR_WHATS_NEW] = "Was ist neu",
        [DS_STR_CLOSE] = "Schließen",
        [DS_STR_LANGUAGE] = "Sprache",
        [DS_STR_TIME_MODE] = "Tageszeit",
        [DS_STR_TIME_DAYTIME] = "Tag (Standard)",
        [DS_STR_TIME_REAL] = "Echte astronomische Zeit",
        [DS_STR_TIME_MANUAL] = "Manueller Zeitregler",
        [DS_STR_TIME_HOUR] = "Ortszeit",
        [DS_STR_AUDIO_ENABLED] = "Soundeffekte",
        [DS_STR_CAMERA_MODE] = "Kameraperspektive",
        [DS_STR_CAM_CHASE] = "Verfolgerkamera",
        [DS_STR_CAM_HOOD] = "Motorhaube",
        [DS_STR_CAM_COCKPIT] = "Cockpit",
        [DS_STR_GPS_LOCATING] = "GPS-Position wird ermittelt...",
        [DS_STR_GPS_FALLBACK_NOTICE] = "Start auf der Friedrich-Ebert-Allee, 34225 Baunatal (GPS nicht verfügbar oder außerhalb der Karte).",
        [DS_STR_GPS_SNAPPED_NOTICE] = "Position auf die nächste Fahrspur ausgerichtet.",
        [DS_STR_EXIT_CONFIRM_TITLE] = "DriveSim 2 verlassen?",
        [DS_STR_EXIT_CONFIRM_BODY] = "Möchtest du weiterfahren oder beenden?",
        [DS_STR_CONTINUE] = "Weiter",
        [DS_STR_EXIT] = "Beenden",
        [DS_STR_HANDBRAKE] = "HANDBREMSE",
        [DS_STR_CRUISE_CONTROL] = "TEMPOMAT",
        [DS_STR_SPEED_UNIT_KMH] = "km/h",
        [DS_STR_COUNTRY_ACTIVE] = "Regeln: Deutschland (StVO)",
        [DS_STR_TRANSMISSION_AUTO] = "Automatik (AT)",
        [DS_STR_CONTROLS_HINT] = "W/S Gas/Bremse · A/D Lenken · Leertaste Handbremse · Q/E Blinker · X Warnblinker · L Licht · K Fernlicht · H Hupe · T Tempomat · C Kamera",
        [DS_STR_LICENSE_NOTICE] = "100% FOSS · GNU AGPLv3-only",
    },
    [DS_LANG_RU] = {
        [DS_STR_APP_TITLE] = "DriveSim 2: Твои Улицы",
        [DS_STR_SUBTITLE] = "3D веб-симулятор вождения по реальным улицам (DE / StVO)",
        [DS_STR_SELECT_CATEGORY] = "Выберите категорию водительских прав",
        [DS_STR_SELECT_VEHICLE] = "Выберите автомобиль",
        [DS_STR_COMING_SOON] = "Скоро",
        [DS_STR_START_DRIVING] = "Поехать",
        [DS_STR_BACK] = "Назад",
        [DS_STR_SETTINGS] = "Настройки",
        [DS_STR_WHATS_NEW] = "Что нового",
        [DS_STR_CLOSE] = "Закрыть",
        [DS_STR_LANGUAGE] = "Язык интерфейса",
        [DS_STR_TIME_MODE] = "Время суток",
        [DS_STR_TIME_DAYTIME] = "Дневное время (по умолчанию)",
        [DS_STR_TIME_REAL] = "Реальное астрономическое время",
        [DS_STR_TIME_MANUAL] = "Ручной ползунок времени",
        [DS_STR_TIME_HOUR] = "Местный час",
        [DS_STR_AUDIO_ENABLED] = "Звуковые эффекты",
        [DS_STR_CAMERA_MODE] = "Камера",
        [DS_STR_CAM_CHASE] = "От третьего лица",
        [DS_STR_CAM_HOOD] = "От капота",
        [DS_STR_CAM_COCKPIT] = "Из кабины",
        [DS_STR_GPS_LOCATING] = "Определение GPS-позиции...",
        [DS_STR_GPS_FALLBACK_NOTICE] = "Спавн на Friedrich-Ebert-Allee, 34225 Baunatal (GPS недоступен или вы вне карты).",
        [DS_STR_GPS_SNAPPED_NOTICE] = "Автомобиль установлен на ближайшую проезжую часть.",
        [DS_STR_EXIT_CONFIRM_TITLE] = "Выйти из DriveSim 2?",
        [DS_STR_EXIT_CONFIRM_BODY] = "Продолжить поездку или выйти в меню?",
        [DS_STR_CONTINUE] = "Продолжить",
        [DS_STR_EXIT] = "Выйти",
        [DS_STR_HANDBRAKE] = "РУЧНИК",
        [DS_STR_CRUISE_CONTROL] = "КРУИЗ",
        [DS_STR_SPEED_UNIT_KMH] = "км/ч",
        [DS_STR_COUNTRY_ACTIVE] = "Правила: Германия (StVO)",
        [DS_STR_TRANSMISSION_AUTO] = "АКПП",
        [DS_STR_CONTROLS_HINT] = "W/S Газ/Тормоз · A/D Руль · Пробел Ручник · Q/E Поворотники · X Аварийка · L Свет · K Дальний · H Сигнал · T Круиз · C Камера",
        [DS_STR_LICENSE_NOTICE] = "100% FOSS · GNU AGPLv3-only",
    },
    [DS_LANG_ES] = {
        [DS_STR_APP_TITLE] = "DriveSim 2: Tus Calles",
        [DS_STR_SUBTITLE] = "Simulador de conducción 3D en calles reales (DE / StVO)",
        [DS_STR_SELECT_CATEGORY] = "Elige la categoría del permiso",
        [DS_STR_SELECT_VEHICLE] = "Elige el vehículo",
        [DS_STR_COMING_SOON] = "Próximamente",
        [DS_STR_START_DRIVING] = "Conducir",
        [DS_STR_BACK] = "Atrás",
        [DS_STR_SETTINGS] = "Ajustes",
        [DS_STR_WHATS_NEW] = "Novedades",
        [DS_STR_CLOSE] = "Cerrar",
        [DS_STR_LANGUAGE] = "Idioma",
        [DS_STR_TIME_MODE] = "Hora del día",
        [DS_STR_TIME_DAYTIME] = "Día (predeterminado)",
        [DS_STR_TIME_REAL] = "Hora astronómica real",
        [DS_STR_TIME_MANUAL] = "Control manual de hora",
        [DS_STR_TIME_HOUR] = "Hora local",
        [DS_STR_AUDIO_ENABLED] = "Efectos de sonido",
        [DS_STR_CAMERA_MODE] = "Cámara",
        [DS_STR_CAM_CHASE] = "Tercera persona",
        [DS_STR_CAM_HOOD] = "Capó",
        [DS_STR_CAM_COCKPIT] = "Cabina",
        [DS_STR_GPS_LOCATING] = "Obteniendo posición GPS...",
        [DS_STR_GPS_FALLBACK_NOTICE] = "Inicio en Friedrich-Ebert-Allee, 34225 Baunatal (GPS no disponible o fuera del mapa).",
        [DS_STR_GPS_SNAPPED_NOTICE] = "Posición ajustada al carril más cercano.",
        [DS_STR_EXIT_CONFIRM_TITLE] = "¿Salir de DriveSim 2?",
        [DS_STR_EXIT_CONFIRM_BODY] = "¿Deseas continuar conduciendo o salir?",
        [DS_STR_CONTINUE] = "Continuar",
        [DS_STR_EXIT] = "Salir",
        [DS_STR_HANDBRAKE] = "FRENO DE MANO",
        [DS_STR_CRUISE_CONTROL] = "CRUCERO",
        [DS_STR_SPEED_UNIT_KMH] = "km/h",
        [DS_STR_COUNTRY_ACTIVE] = "Normas: Alemania (StVO)",
        [DS_STR_TRANSMISSION_AUTO] = "Automático (AT)",
        [DS_STR_CONTROLS_HINT] = "W/S Gas/Freno · A/D Dirección · Espacio Freno mano · Q/E Intermitentes · X Emergencia · L Luces · K Largas · H Claxon · T Crucero · C Cámara",
        [DS_STR_LICENSE_NOTICE] = "100% FOSS · GNU AGPLv3-only",
    },
    [DS_LANG_FR] = {
        [DS_STR_APP_TITLE] = "DriveSim 2: Tes Rues",
        [DS_STR_SUBTITLE] = "Simulateur de conduite 3D sur des rues réelles (DE / StVO)",
        [DS_STR_SELECT_CATEGORY] = "Choisir la catégorie de permis",
        [DS_STR_SELECT_VEHICLE] = "Choisir le véhicule",
        [DS_STR_COMING_SOON] = "Bientôt",
        [DS_STR_START_DRIVING] = "Conduire",
        [DS_STR_BACK] = "Retour",
        [DS_STR_SETTINGS] = "Paramètres",
        [DS_STR_WHATS_NEW] = "Nouveautés",
        [DS_STR_CLOSE] = "Fermer",
        [DS_STR_LANGUAGE] = "Langue",
        [DS_STR_TIME_MODE] = "Heure du jour",
        [DS_STR_TIME_DAYTIME] = "Jour (par défaut)",
        [DS_STR_TIME_REAL] = "Heure astronomique réelle",
        [DS_STR_TIME_MANUAL] = "Curseur horaire manuel",
        [DS_STR_TIME_HOUR] = "Heure locale",
        [DS_STR_AUDIO_ENABLED] = "Effets sonores",
        [DS_STR_CAMERA_MODE] = "Caméra",
        [DS_STR_CAM_CHASE] = "Troisième personne",
        [DS_STR_CAM_HOOD] = "Capot",
        [DS_STR_CAM_COCKPIT] = "Habitacle",
        [DS_STR_GPS_LOCATING] = "Recherche de la position GPS...",
        [DS_STR_GPS_FALLBACK_NOTICE] = "Départ sur Friedrich-Ebert-Allee, 34225 Baunatal (GPS indisponible ou hors carte).",
        [DS_STR_GPS_SNAPPED_NOTICE] = "Véhicule aligné sur la voie la plus proche.",
        [DS_STR_EXIT_CONFIRM_TITLE] = "Quitter DriveSim 2 ?",
        [DS_STR_EXIT_CONFIRM_BODY] = "Voulez-vous continuer à conduire ou quitter ?",
        [DS_STR_CONTINUE] = "Continuer",
        [DS_STR_EXIT] = "Quitter",
        [DS_STR_HANDBRAKE] = "FREIN À MAIN",
        [DS_STR_CRUISE_CONTROL] = "RÉGULATEUR",
        [DS_STR_SPEED_UNIT_KMH] = "km/h",
        [DS_STR_COUNTRY_ACTIVE] = "Règles : Allemagne (StVO)",
        [DS_STR_TRANSMISSION_AUTO] = "Automatique (AT)",
        [DS_STR_CONTROLS_HINT] = "W/S Gaz/Frein · A/D Direction · Espace Frein à main · Q/E Clignotants · X Détresse · L Feux · K Route · H Klaxon · T Régulateur · C Caméra",
        [DS_STR_LICENSE_NOTICE] = "100% FOSS · GNU AGPLv3-only",
    },
};

const char *ds_lang_code(ds_lang_t lang) {
    if (lang >= DS_LANG_COUNT) return "en";
    return DS_LANG_CODES[lang];
}

const char *ds_lang_native_name(ds_lang_t lang) {
    if (lang >= DS_LANG_COUNT) return "English";
    return DS_LANG_NAMES[lang];
}

ds_lang_t ds_lang_from_code(const char *code) {
    if (code == nullptr) return DS_LANG_EN;
    for (uint8_t i = 0; i < DS_LANG_COUNT; ++i) {
        if (strncmp(code, DS_LANG_CODES[i], 2) == 0) {
            return (ds_lang_t)i;
        }
    }
    return DS_LANG_EN;
}

const char *ds_i18n_get(ds_lang_t lang, ds_str_id_t id) {
    if (id >= DS_STR_COUNT) return "";
    if (lang >= DS_LANG_COUNT) lang = DS_LANG_EN;
    const char *s = DS_STRINGS[lang][id];
    if (s == nullptr || s[0] == '\0') {
        s = DS_STRINGS[DS_LANG_EN][id];
    }
    return s != nullptr ? s : "";
}
