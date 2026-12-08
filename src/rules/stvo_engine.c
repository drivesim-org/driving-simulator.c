/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Pure C23 Real-Time StVO Rules Engine & Practical Driving Exam */

#include "rules/stvo_engine.h"

#include "map/traffic_lights.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *law_ref;
    const char *law_url;
    uint8_t penalty;
    ds_stvo_severity_t severity;
    float cooldown_s;
    const char *title[DS_LANG_COUNT];
    const char *tip[DS_LANG_COUNT];
} ds_stvo_meta_t;

static const ds_stvo_meta_t DS_STVO_META[DS_VIOL_RULE_COUNT] = {
    [DS_VIOL_NONE] = {
        .law_ref = "StVO",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/",
        .penalty = 0,
        .severity = DS_SEV_MINOR,
        .cooldown_s = 1.0f,
        .title = {"", "", "", "", ""},
        .tip = {"", "", "", "", ""},
    },
    [DS_VIOL_SPEED_MINOR] = {
        .law_ref = "StVO § 3 Abs. 3",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__3.html",
        .penalty = 5,
        .severity = DS_SEV_MINOR,
        .cooldown_s = 9.0f,
        .title = {
            [DS_LANG_EN] = "Speeding (Minor)",
            [DS_LANG_DE] = "Geschwindigkeitsüberschreitung",
            [DS_LANG_RU] = "Превышение скорости",
            [DS_LANG_ES] = "Exceso de velocidad (leve)",
            [DS_LANG_FR] = "Excès de vitesse (léger)",
        },
        .tip = {
            [DS_LANG_EN] = "Reduce speed to match the posted StVO limit sign.",
            [DS_LANG_DE] = "Tempo an die zulässige Höchstgeschwindigkeit anpassen.",
            [DS_LANG_RU] = "Снизьте скорость до разрешённого знака StVO.",
            [DS_LANG_ES] = "Reduzca la velocidad al límite indicado por la señal.",
            [DS_LANG_FR] = "Réduisez votre vitesse à la limite autorisée.",
        },
    },
    [DS_VIOL_SPEED_MAJOR] = {
        .law_ref = "StVO § 3 Abs. 3",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__3.html",
        .penalty = 15,
        .severity = DS_SEV_MAJOR,
        .cooldown_s = 9.0f,
        .title = {
            [DS_LANG_EN] = "Excessive Speeding (+16 km/h)",
            [DS_LANG_DE] = "Erhebliche Geschwindigkeitsüberschreitung",
            [DS_LANG_RU] = "Грубое превышение скорости (+16 км/ч)",
            [DS_LANG_ES] = "Exceso grave de velocidad (+16 km/h)",
            [DS_LANG_FR] = "Grand excès de vitesse (+16 km/h)",
        },
        .tip = {
            [DS_LANG_EN] = "Brake immediately! Exceeding the limit by >15 km/h fails the German exam.",
            [DS_LANG_DE] = "Sofort abbremsen! Über 15 km/h zu schnell gefährdet die Prüfung.",
            [DS_LANG_RU] = "Срочно притормозите! Превышение более чем на 15 км/ч критично на экзамене.",
            [DS_LANG_ES] = "¡Frene de inmediato! Superar el límite en >15 km/h suspende el examen.",
            [DS_LANG_FR] = "Freinez immédiatement ! Dépasser de >15 km/h compromet l'examen.",
        },
    },
    [DS_VIOL_RED_LIGHT] = {
        .law_ref = "StVO § 37 Abs. 2",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__37.html",
        .penalty = 25,
        .severity = DS_SEV_CRITICAL,
        .cooldown_s = 6.0f,
        .title = {
            [DS_LANG_EN] = "Red Light Violation",
            [DS_LANG_DE] = "Rotlichtverstoß (Ampel)",
            [DS_LANG_RU] = "Проезд на красный сигнал светофора",
            [DS_LANG_ES] = "Salto de semáforo en rojo",
            [DS_LANG_FR] = "Franchissement d'un feu rouge",
        },
        .tip = {
            [DS_LANG_EN] = "Always stop behind the stop line until the signal turns solid green.",
            [DS_LANG_DE] = "Immer vor der Haltelinie warten, bis die Ampel Grün zeigt.",
            [DS_LANG_RU] = "Останавливайтесь перед стоп-линией и ждите зелёный сигнал (не трогайтесь на красно-жёлтый).",
            [DS_LANG_ES] = "Deténgase siempre ante la línea hasta que la luz esté en verde.",
            [DS_LANG_FR] = "Arrêtez-vous toujours avant la ligne jusqu'au feu vert.",
        },
    },
    [DS_VIOL_STOP_SIGN] = {
        .law_ref = "Anlage 2 StVO Z. 206",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/anlage_2.html",
        .penalty = 20,
        .severity = DS_SEV_CRITICAL,
        .cooldown_s = 6.0f,
        .title = {
            [DS_LANG_EN] = "STOP Sign Violation",
            [DS_LANG_DE] = "STOP-Schild überfahren (Z. 206)",
            [DS_LANG_RU] = "Проезд знака STOP без остановки",
            [DS_LANG_ES] = "Señal de STOP sin detenerse",
            [DS_LANG_FR] = "Non-respect du panneau STOP",
        },
        .tip = {
            [DS_LANG_EN] = "Come to a complete standstill at the stop line before proceeding.",
            [DS_LANG_DE] = "An der Haltelinie vollständig anhalten (Räder müssen stehen!).",
            [DS_LANG_RU] = "Требуется полная остановка колёс перед стоп-линией знака 206.",
            [DS_LANG_ES] = "Detenga el vehículo por completo ante la línea de STOP.",
            [DS_LANG_FR] = "Marquez un arrêt complet des roues à la ligne STOP.",
        },
    },
    [DS_VIOL_WRONG_WAY] = {
        .law_ref = "Anlage 2 StVO Z. 220/267",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/anlage_2.html",
        .penalty = 25,
        .severity = DS_SEV_CRITICAL,
        .cooldown_s = 7.0f,
        .title = {
            [DS_LANG_EN] = "Wrong-Way on One-Way Street",
            [DS_LANG_DE] = "Fahren entgegen der Einbahnstraße",
            [DS_LANG_RU] = "Движение против шерсти (односторонняя)",
            [DS_LANG_ES] = "Sentido contrario en calle única",
            [DS_LANG_FR] = "Sens interdit (rue à sens unique)",
        },
        .tip = {
            [DS_LANG_EN] = "Turn around safely — never enter a street against signs 220 / 267.",
            [DS_LANG_DE] = "Vorsichtig wenden — Einfahrt entgegen Zeichen 220 / 267 verboten.",
            [DS_LANG_RU] = "Въезд под знак 267 / против знака 220 строго запрещён.",
            [DS_LANG_ES] = "No circule en sentido contrario a las señales 220 / 267.",
            [DS_LANG_FR] = "Ne circulez jamais à contresens des panneaux 220 / 267.",
        },
    },
    [DS_VIOL_NO_BLINKER] = {
        .law_ref = "StVO § 9 Abs. 1",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__9.html",
        .penalty = 8,
        .severity = DS_SEV_MINOR,
        .cooldown_s = 7.0f,
        .title = {
            [DS_LANG_EN] = "Turn Signal Forgotten",
            [DS_LANG_DE] = "Blinken beim Abbiegen vergessen",
            [DS_LANG_RU] = "Поворот без указателя поворота",
            [DS_LANG_ES] = "Giro sin intermitente",
            [DS_LANG_FR] = "Oubli du clignotant",
        },
        .tip = {
            [DS_LANG_EN] = "Signal early with Q (left) or E (right) and check your blind spot (Z/B).",
            [DS_LANG_DE] = "Rechtzeitig mit Q/E blinken und Schulterblick (Z/B) nicht vergessen.",
            [DS_LANG_RU] = "Заранее включайте поворотник (Q/E) и делайте взгляд через плечо (Z/B).",
            [DS_LANG_ES] = "Señalice con antelación (Q/E) y revise el ángulo muerto (Z/B).",
            [DS_LANG_FR] = "Activez le clignotant (Q/E) et vérifiez l'angle mort (Z/B).",
        },
    },
    [DS_VIOL_WRONG_LANE] = {
        .law_ref = "StVO § 2 Abs. 1–2",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__2.html",
        .penalty = 10,
        .severity = DS_SEV_MAJOR,
        .cooldown_s = 7.0f,
        .title = {
            [DS_LANG_EN] = "Driving in Oncoming Lane",
            [DS_LANG_DE] = "Verstoß gegen Rechtsfahrgebot",
            [DS_LANG_RU] = "Выезд на встречную полосу",
            [DS_LANG_ES] = "Circulación en carril contrario",
            [DS_LANG_FR] = "Circulation à contresens / voie opposée",
        },
        .tip = {
            [DS_LANG_EN] = "Keep cleanly within the right-hand lane (Rechtsfahrgebot).",
            [DS_LANG_DE] = "Bitte möglichst weit rechts auf der eigenen Fahrspur fahren.",
            [DS_LANG_RU] = "Вернитесь в свою правую полосу (Rechtsfahrgebot).",
            [DS_LANG_ES] = "Manténgase en el carril derecho de circulación.",
            [DS_LANG_FR] = "Restez bien dans votre voie de droite.",
        },
    },
    [DS_VIOL_PED_ZEBRA] = {
        .law_ref = "StVO § 26 Abs. 1",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__26.html",
        .penalty = 25,
        .severity = DS_SEV_CRITICAL,
        .cooldown_s = 6.0f,
        .title = {
            [DS_LANG_EN] = "Failed to Yield at Zebra Crossing",
            [DS_LANG_DE] = "Fußgänger am Zebrastreifen gefährdet",
            [DS_LANG_RU] = "Не уступили пешеходу на зебре",
            [DS_LANG_ES] = "No ceder paso en paso de peatones",
            [DS_LANG_FR] = "Refus de priorité au passage piéton",
        },
        .tip = {
            [DS_LANG_EN] = "Approach zebra crossings (Z. 350) slowly and stop for crossing pedestrians.",
            [DS_LANG_DE] = "Am Fußgängerüberweg (Z. 350) mäßig fahren und bei Bedarf anhalten.",
            [DS_LANG_RU] = "Снижайте скорость перед знаком 350 и полностью пропускайте пешеходов.",
            [DS_LANG_ES] = "Reduzca la velocidad y ceda el paso en los pasos de cebra (Z. 350).",
            [DS_LANG_FR] = "Ralentissez et cédez toujours le passage aux piétons (Z. 350).",
        },
    },
    [DS_VIOL_CYCLIST_GAP] = {
        .law_ref = "StVO § 5 Abs. 4",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__5.html",
        .penalty = 12,
        .severity = DS_SEV_MAJOR,
        .cooldown_s = 6.0f,
        .title = {
            [DS_LANG_EN] = "Unsafe Passing Distance to Cyclist",
            [DS_LANG_DE] = "Seitenabstand zu Radfahrer (< 1,5 m)",
            [DS_LANG_RU] = "Опасный боковой интервал до велосипедиста (< 1,5 м)",
            [DS_LANG_ES] = "Distancia lateral insuficiente al ciclista (< 1,5 m)",
            [DS_LANG_FR] = "Distance latérale insuffisante avec cycliste (< 1,5 m)",
        },
        .tip = {
            [DS_LANG_EN] = "Keep at least 1.5 m lateral clearance in town (2.0 m outside town) when passing cyclists.",
            [DS_LANG_DE] = "Innerorts mind. 1,5 m (außerorts 2,0 m) Seitenabstand zu Radfahrern halten.",
            [DS_LANG_RU] = "В городе держите боковой интервал не менее 1,5 м (вне города — 2,0 м) при опережении велосипедиста.",
            [DS_LANG_ES] = "Mantenga al menos 1,5 m en ciudad (2,0 m fuera) al adelantar ciclistas.",
            [DS_LANG_FR] = "Gardez au moins 1,5 m en ville (2,0 m hors agglomération) avec les cyclistes.",
        },
    },
    [DS_VIOL_TAILGATING] = {
        .law_ref = "StVO § 4 Abs. 1",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__4.html",
        .penalty = 8,
        .severity = DS_SEV_MINOR,
        .cooldown_s = 8.0f,
        .title = {
            [DS_LANG_EN] = "Unsafe Following Distance",
            [DS_LANG_DE] = "Sicherheitsabstand unterschritten",
            [DS_LANG_RU] = "Несоблюдение безопасной дистанции",
            [DS_LANG_ES] = "Distancia de seguridad insuficiente",
            [DS_LANG_FR] = "Distance de sécurité insuffisante",
        },
        .tip = {
            [DS_LANG_EN] = "Keep at least half the speedometer reading in meters (or 2 seconds) behind traffic.",
            [DS_LANG_DE] = "Faustregel: mindestens halber Tacho in Metern (ca. 2 Sekunden Abstand).",
            [DS_LANG_RU] = "Держите дистанцию не менее 2 секунд («половина спидометра в метрах»).",
            [DS_LANG_ES] = "Mantenga al menos 2 segundos de separación respecto al vehículo delantero.",
            [DS_LANG_FR] = "Maintenez au moins 2 secondes d'intervalle avec le véhicule devant vous.",
        },
    },
    [DS_VIOL_RIGHT_OF_WAY] = {
        .law_ref = "StVO § 8 Abs. 1",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__8.html",
        .penalty = 20,
        .severity = DS_SEV_CRITICAL,
        .cooldown_s = 7.0f,
        .title = {
            [DS_LANG_EN] = "Right-of-Way Violation (Rechts vor Links)",
            [DS_LANG_DE] = "Vorfahrt missachtet (Rechts vor Links)",
            [DS_LANG_RU] = "Нарушение приоритета (помеха справа)",
            [DS_LANG_ES] = "Infracción de prioridad (derecha primero)",
            [DS_LANG_FR] = "Refus de priorité (priorité à droite)",
        },
        .tip = {
            [DS_LANG_EN] = "Yield to vehicles approaching from the right at unmarked intersections.",
            [DS_LANG_DE] = "An gleichrangigen Kreuzungen hat immer der Verkehr von rechts Vorfahrt.",
            [DS_LANG_RU] = "На равнозначных перекрёстках уступайте транспорту справа (Rechts vor Links).",
            [DS_LANG_ES] = "Ceda el paso a los vehículos que se aproximan por la derecha.",
            [DS_LANG_FR] = "Cédez la priorité aux véhicules venant de droite.",
        },
    },
    [DS_VIOL_COLLISION] = {
        .law_ref = "StVO § 1 Abs. 2",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__1.html",
        .penalty = 30,
        .severity = DS_SEV_CRITICAL,
        .cooldown_s = 4.5f,
        .title = {
            [DS_LANG_EN] = "Traffic Collision",
            [DS_LANG_DE] = "Unfall / Kollision im Verkehr",
            [DS_LANG_RU] = "ДТП / Столкновение с участником движения",
            [DS_LANG_ES] = "Colisión de tráfico",
            [DS_LANG_FR] = "Collision routière",
        },
        .tip = {
            [DS_LANG_EN] = "Drive defensively and maintain safe clearance from vehicles and pedestrians.",
            [DS_LANG_DE] = "Ständige Vorsicht und gegenseitige Rücksichtnahme verhindern Unfälle.",
            [DS_LANG_RU] = "Соблюдайте осторожность (§ 1 StVO) и держите дистанцию до машин и пешеходов.",
            [DS_LANG_ES] = "Conduzca a la defensiva manteniendo distancia con vehículos y peatones.",
            [DS_LANG_FR] = "Conduisez prudemment en évitant tout contact avec les autres usagers.",
        },
    },
    [DS_VIOL_NO_HEADLIGHTS] = {
        .law_ref = "StVO § 17 Abs. 1 & 3",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__17.html",
        .penalty = 10,
        .severity = DS_SEV_MAJOR,
        .cooldown_s = 12.0f,
        .title = {
            [DS_LANG_EN] = "Headlights Required (Low Visibility)",
            [DS_LANG_DE] = "Fahren ohne Abblendlicht (§ 17 StVO)",
            [DS_LANG_RU] = "Езда без ближнего света фар",
            [DS_LANG_ES] = "Luces de cruce obligatorias",
            [DS_LANG_FR] = "Feux de croisement obligatoires",
        },
        .tip = {
            [DS_LANG_EN] = "Switch on low beam (L) in fog, rain, snow, or darkness.",
            [DS_LANG_DE] = "Bei Nebel, Regen, Schnee oder Dunkelheit Abblendlicht (L) einschalten!",
            [DS_LANG_RU] = "Включайте ближний свет (L) в туман, дождь, снег и в тёмное время суток.",
            [DS_LANG_ES] = "Encienda las luces de cruce (L) con niebla, lluvia, nieve o de noche.",
            [DS_LANG_FR] = "Allumez les feux de croisement (L) par brouillard, pluie, neige ou nuit.",
        },
    },
    [DS_VIOL_WORKZONE_SPEED] = {
        .law_ref = "StVO § 3 Abs. 1 / RSA 21",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__3.html",
        .penalty = 15,
        .severity = DS_SEV_MAJOR,
        .cooldown_s = 9.0f,
        .title = {
            [DS_LANG_EN] = "Roadwork Zone Violation (Baustelle)",
            [DS_LANG_DE] = "Verstoß in der Baustelle (RSA 21)",
            [DS_LANG_RU] = "Нарушение в зоне дорожных работ",
            [DS_LANG_ES] = "Infracción en zona de obras",
            [DS_LANG_FR] = "Infraction en zone de travaux",
        },
        .tip = {
            [DS_LANG_EN] = "Slow to 30 km/h and follow yellow temporary markings past RSA 21 barriers.",
            [DS_LANG_DE] = "In Baustellen max. 30 km/h fahren und gelben Markierungen / Leitbaken folgen.",
            [DS_LANG_RU] = "Снизьте скорость до 30 км/ч и объезжайте ограждения по жёлтой разметке.",
            [DS_LANG_ES] = "Reduzca a 30 km/h y siga las marcas amarillas temporales de obra.",
            [DS_LANG_FR] = "Ralentissez à 30 km/h et suivez le marquage jaune temporaire.",
        },
    },
    [DS_VIOL_BUS_HAZARD] = {
        .law_ref = "StVO § 20 Abs. 3 & 4",
        .law_url = "https://www.gesetze-im-internet.de/stvo_2013/__20.html",
        .penalty = 20,
        .severity = DS_SEV_CRITICAL,
        .cooldown_s = 8.0f,
        .title = {
            [DS_LANG_EN] = "Passed Hazard-Flashing Bus Too Fast",
            [DS_LANG_DE] = "Vorbeifahrt am Bus mit Warnblinker!",
            [DS_LANG_RU] = "Опасный объезд автобуса с аварийкой",
            [DS_LANG_ES] = "Adelantamiento rápido a autobús detenido",
            [DS_LANG_FR] = "Dépassement trop rapide d'un bus à l'arrêt",
        },
        .tip = {
            [DS_LANG_EN] = "Pass buses stopped with hazard lights ONLY at walking speed (<= 15 km/h)!",
            [DS_LANG_DE] = "An Linienbussen mit Warnblinklicht nur in Schrittgeschwindigkeit vorbeifahren!",
            [DS_LANG_RU] = "Объезжайте автобус с включённой аварийкой на остановке только со скоростью шага!",
            [DS_LANG_ES] = "Pase junto a autobuses con luces de emergencia solo a paso de peatón.",
            [DS_LANG_FR] = "Dépassez les bus à l'arrêt avec feux de détresse uniquement au pas.",
        },
    },
};

const char *ds_stvo_rule_law_ref(ds_stvo_rule_t rule) {
    if (rule >= DS_VIOL_RULE_COUNT) return "StVO";
    return DS_STVO_META[rule].law_ref;
}

const char *ds_stvo_rule_law_url(ds_stvo_rule_t rule) {
    if (rule >= DS_VIOL_RULE_COUNT) return "https://www.gesetze-im-internet.de/stvo_2013/";
    return DS_STVO_META[rule].law_url;
}

const char *ds_stvo_rule_title(ds_stvo_rule_t rule, ds_lang_t lang) {
    if (rule >= DS_VIOL_RULE_COUNT) return "";
    if (lang >= DS_LANG_COUNT) lang = DS_LANG_EN;
    return DS_STVO_META[rule].title[lang];
}

const char *ds_stvo_rule_tip(ds_stvo_rule_t rule, ds_lang_t lang) {
    if (rule >= DS_VIOL_RULE_COUNT) return "";
    if (lang >= DS_LANG_COUNT) lang = DS_LANG_EN;
    return DS_STVO_META[rule].tip[lang];
}

uint8_t ds_stvo_rule_penalty(ds_stvo_rule_t rule) {
    if (rule >= DS_VIOL_RULE_COUNT) return 0U;
    return DS_STVO_META[rule].penalty;
}

ds_stvo_severity_t ds_stvo_rule_severity(ds_stvo_rule_t rule) {
    if (rule >= DS_VIOL_RULE_COUNT) return DS_SEV_MINOR;
    return DS_STVO_META[rule].severity;
}

static float norm_angle_diff(float a, float b) {
    float d = fmodf(a - b + DS_PI_F, 2.0f * DS_PI_F);
    if (d < 0.0f) d += 2.0f * DS_PI_F;
    return d - DS_PI_F;
}

static void record_violation(
    ds_stvo_engine_t *eng,
    ds_stvo_rule_t rule,
    const char *street,
    double sim_time_s
) {
    if (eng == nullptr || rule == DS_VIOL_NONE || rule >= DS_VIOL_RULE_COUNT) return;
    if (eng->cooldown[rule] > 0.0f) return;

    const ds_stvo_meta_t *m = &DS_STVO_META[rule];
    eng->cooldown[rule] = m->cooldown_s;
    eng->score -= (int32_t)m->penalty;
    if (eng->score < 0) eng->score = 0;
    eng->total_violations++;

    ds_stvo_event_t ev = {
        .seq_id = ++eng->next_seq_id,
        .rule = rule,
        .severity = m->severity,
        .penalty_pts = m->penalty,
        .sim_time_s = sim_time_s,
    };
    if (street != nullptr && street[0] != '\0') {
        size_t n = strlen(street);
        if (n >= sizeof(ev.street)) n = sizeof(ev.street) - 1U;
        memcpy(ev.street, street, n);
        ev.street[n] = '\0';
    }

    if (eng->log_count < DS_STVO_LOG_CAP) {
        eng->log[eng->log_count++] = ev;
    } else {
        memmove(&eng->log[0], &eng->log[1], (DS_STVO_LOG_CAP - 1U) * sizeof(ds_stvo_event_t));
        eng->log[DS_STVO_LOG_CAP - 1U] = ev;
    }

    eng->active_toast = ev;
    eng->toast_timer = 2.75f;

    /* Practical Exam instant-fail on critical StVO infraction or score < 75 */
    if (eng->exam_state == DS_EXAM_RUNNING) {
        if (m->severity == DS_SEV_CRITICAL || eng->score < 75) {
            eng->exam_state = DS_EXAM_FAILED;
            eng->exam_fail_rule = rule;
        }
    }
}

void ds_stvo_init(ds_stvo_engine_t *eng) {
    if (eng == nullptr) return;
    *eng = (ds_stvo_engine_t){};
    eng->score = 100;
    eng->exam_time_limit_s = 300.0f;
    eng->exam_target_m = 1200.0f;
}

void ds_stvo_reset_session(ds_stvo_engine_t *eng) {
    if (eng == nullptr) return;
    uint32_t seq = eng->next_seq_id;
    ds_stvo_init(eng);
    eng->next_seq_id = seq;
}

void ds_stvo_start_exam(ds_stvo_engine_t *eng) {
    if (eng == nullptr) return;
    ds_stvo_reset_session(eng);
    eng->exam_state = DS_EXAM_RUNNING;
    eng->exam_elapsed_s = 0.0f;
    eng->exam_dist_m = 0.0f;
}

void ds_stvo_stop_exam(ds_stvo_engine_t *eng) {
    if (eng == nullptr) return;
    eng->exam_state = DS_EXAM_IDLE;
}

void ds_stvo_note_shoulder_check(ds_stvo_engine_t *eng) {
    if (eng == nullptr) return;
    eng->recent_shoulder = 4.5f;
}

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
) {
    if (eng == nullptr || player == nullptr) return;
    dt = ds_clampf(dt, 0.0f, 0.05f);

    for (int i = 0; i < DS_VIOL_RULE_COUNT; ++i) {
        if (eng->cooldown[i] > 0.0f) {
            eng->cooldown[i] = fmaxf(0.0f, eng->cooldown[i] - dt);
        }
    }
    if (eng->toast_timer > 0.0f) {
        eng->toast_timer = fmaxf(0.0f, eng->toast_timer - dt);
    }

    float abs_v = fabsf(player->speed_mps);
    float speed_kmh = abs_v * 3.6f;
    float step_m = abs_v * dt;
    eng->driven_dist_m += step_m;

    if (eng->exam_state == DS_EXAM_RUNNING) {
        eng->exam_elapsed_s += dt;
        eng->exam_dist_m += step_m;
        if (eng->exam_dist_m >= eng->exam_target_m && eng->score >= 75) {
            eng->exam_state = DS_EXAM_PASSED;
        } else if (eng->exam_elapsed_s >= eng->exam_time_limit_s) {
            if (eng->score >= 75 && eng->exam_dist_m >= eng->exam_target_m * 0.5f) {
                eng->exam_state = DS_EXAM_PASSED;
            } else {
                eng->exam_state = DS_EXAM_FAILED;
            }
        }
    }

    /* Update recent turn-signal & shoulder-check timers */
    if (player->lights.blinker == DS_BLINK_LEFT) eng->recent_blinker_l = 4.0f;
    else eng->recent_blinker_l = fmaxf(0.0f, eng->recent_blinker_l - dt);
    if (player->lights.blinker == DS_BLINK_RIGHT) eng->recent_blinker_r = 4.0f;
    else eng->recent_blinker_r = fmaxf(0.0f, eng->recent_blinker_r - dt);
    eng->recent_shoulder = fmaxf(0.0f, eng->recent_shoulder - dt);

    /* 1. Speed limit check (StVO § 3 Abs. 3) with +4 km/h calibration grace */
    uint16_t lim = speed_limit_kmh > 0U ? speed_limit_kmh : 50U;
    float over = speed_kmh - (float)lim;
    if (over >= 16.0f) {
        eng->speed_major_timer += dt;
        eng->speed_minor_timer = 0.0f;
        if (eng->speed_major_timer >= 1.5f) {
            record_violation(eng, DS_VIOL_SPEED_MAJOR, current_street, sim_time_s);
            eng->speed_major_timer = 0.0f;
        }
    } else if (over >= 5.0f) {
        eng->speed_minor_timer += dt;
        eng->speed_major_timer = 0.0f;
        if (eng->speed_minor_timer >= 2.0f) {
            record_violation(eng, DS_VIOL_SPEED_MINOR, current_street, sim_time_s);
            eng->speed_minor_timer = 0.0f;
        }
    } else {
        eng->speed_minor_timer = fmaxf(0.0f, eng->speed_minor_timer - dt * 2.0f);
        eng->speed_major_timer = fmaxf(0.0f, eng->speed_major_timer - dt * 2.0f);
    }

    /* 2. Turn signal enforcement (StVO § 9 Abs. 1) */
    if (eng->has_prev_yaw) {
        float dyaw = norm_angle_diff(player->yaw_rad, eng->prev_yaw_rad);
        if (player->speed_mps > 1.8f && fabsf(player->steer_angle_rad) > 0.14f) {
            eng->turn_yaw_accum += dyaw;
            eng->straight_timer = 0.0f;
            /* Positive yaw delta = left turn; negative = right turn */
            if (eng->turn_yaw_accum > 0.92f) {
                if (eng->recent_blinker_l <= 0.0f) {
                    record_violation(eng, DS_VIOL_NO_BLINKER, current_street, sim_time_s);
                } else if (eng->recent_shoulder > 0.0f) {
                    eng->good_habits++;
                }
                eng->turn_yaw_accum = 0.0f;
            } else if (eng->turn_yaw_accum < -0.92f) {
                if (eng->recent_blinker_r <= 0.0f) {
                    record_violation(eng, DS_VIOL_NO_BLINKER, current_street, sim_time_s);
                } else if (eng->recent_shoulder > 0.0f) {
                    eng->good_habits++;
                }
                eng->turn_yaw_accum = 0.0f;
            }
        } else {
            eng->straight_timer += dt;
            if (eng->straight_timer > 0.85f) {
                eng->turn_yaw_accum = 0.0f;
            }
        }
    }
    eng->prev_yaw_rad = player->yaw_rad;
    eng->has_prev_yaw = true;

    /* 3. Traffic, pedestrian & collision interaction rules */
    if (traffic != nullptr) {
        if (traffic->player_collided_this_step) {
            record_violation(eng, DS_VIOL_COLLISION, current_street, sim_time_s);
        }
        if (traffic->priority_conflict_detected) {
            record_violation(eng, DS_VIOL_RIGHT_OF_WAY, current_street, sim_time_s);
        }
        if (player->speed_mps > 7.5f && traffic->nearest_ahead_gap_m < player->speed_mps * 0.65f) {
            eng->tailgate_timer += dt;
            if (eng->tailgate_timer >= 2.0f) {
                record_violation(eng, DS_VIOL_TAILGATING, current_street, sim_time_s);
                eng->tailgate_timer = 0.0f;
            }
        } else {
            eng->tailgate_timer = fmaxf(0.0f, eng->tailgate_timer - dt * 2.0f);
        }
    }

    if (peds != nullptr) {
        if (peds->ped_collision_violation) {
            record_violation(eng, DS_VIOL_COLLISION, current_street, sim_time_s);
        }
        if (peds->zebra_yield_violation) {
            record_violation(eng, DS_VIOL_PED_ZEBRA, current_street, sim_time_s);
        }
        if (peds->cyclist_too_close_violation) {
            record_violation(eng, DS_VIOL_CYCLIST_GAP, current_street, sim_time_s);
        }
    }

    /* 4. Tile-geometry rules: Red light running, STOP signs, One-way & Right-hand lane discipline */
    if (world == nullptr || world->tile_count == 0U) return;

    float fx = -sinf(player->yaw_rad);
    float fz = -cosf(player->yaw_rad);
    float rx = cosf(player->yaw_rad);
    float rz = -sinf(player->yaw_rad);
    float drive_sign = (country && country->drive_side == DS_DRIVE_LEFT) ? -1.0f : 1.0f;

    /* 4a. Check armed red traffic light line-crossing (StVO § 37 Abs. 2) */
    if (eng->tl_armed) {
        float dx = eng->tl_pos.x - player->pos.x;
        float dz = eng->tl_pos.z - player->pos.z;
        float dist = hypotf(dx, dz);
        float ahead = dx * fx + dz * fz;
        float lat = fabsf(dx * rx + dz * rz);
        ds_signal_aspect_t asp = ds_traffic_light_aspect(country, eng->tl_inter_id, eng->tl_phase_group, sim_time_s);
        if (dist > 22.0f || lat > 8.5f) {
            eng->tl_armed = false;
        } else if (ahead <= 0.2f && player->speed_mps > 2.0f) {
            if (asp == DS_SIGNAL_RED || asp == DS_SIGNAL_RED_YELLOW) {
                record_violation(eng, DS_VIOL_RED_LIGHT, current_street, sim_time_s);
            } else if (asp == DS_SIGNAL_GREEN) {
                eng->good_habits++;
            }
            eng->tl_armed = false;
        }
    }

    /* 4b. Check armed STOP sign (Anlage 2 StVO Z. 206) */
    if (eng->stop_armed) {
        float dx = eng->stop_pos.x - player->pos.x;
        float dz = eng->stop_pos.z - player->pos.z;
        float dist = hypotf(dx, dz);
        float ahead = dx * fx + dz * fz;
        if (dist > 22.0f) {
            eng->stop_armed = false;
        } else {
            if (ahead > -0.5f && ahead < 13.0f && abs_v < 0.48f) {
                eng->stop_dwell_s += dt;
            }
            if (ahead < -1.0f && player->speed_mps > 1.8f) {
                if (eng->stop_dwell_s < 0.45f) {
                    record_violation(eng, DS_VIOL_STOP_SIGN, current_street, sim_time_s);
                } else {
                    eng->good_habits++;
                }
                eng->stop_armed = false;
            }
        }
    }

    /* Scan nearby tile objects for arming traffic lights / STOP signs and lane alignment */
    float best_road_d = 999.0f;
    bool best_oneway = false;
    float best_road_dot = 0.0f;
    float best_lat_signed = 0.0f;
    float best_road_w = 0.0f;

    for (size_t ti = 0; ti < world->tile_count; ++ti) {
        const ds_world_tile_ref_t *tref = &world->tiles[ti];
        const ds_tile_data_t *tile = tref->tile;
        if (tile == nullptr) continue;

        float min_x = tref->offset.x + tile->header.min_x * tref->scale.x - 25.0f;
        float max_x = tref->offset.x + tile->header.max_x * tref->scale.x + 25.0f;
        float min_z = tref->offset.z + tile->header.min_z * tref->scale.z - 25.0f;
        float max_z = tref->offset.z + tile->header.max_z * tref->scale.z + 25.0f;
        if (player->pos.x < min_x || player->pos.x > max_x || player->pos.z < min_z || player->pos.z > max_z) continue;

        /* Arm approaching facing traffic lights */
        if (!eng->tl_armed) {
            for (uint32_t li = 0; li < tile->tlight_count; ++li) {
                const ds_dsmt_tlight_t *tl = &tile->tlights[li];
                float lx = tl->x * tref->scale.x + tref->offset.x;
                float lz = tl->z * tref->scale.z + tref->offset.z;
                float dx = lx - player->pos.x;
                float dz = lz - player->pos.z;
                if (fabsf(dx) > 16.0f || fabsf(dz) > 16.0f) continue;

                float nx = sinf(tl->yaw_rad);
                float nz = -cosf(tl->yaw_rad);
                if (fx * nx + fz * nz > -0.45f) continue;

                float ahead = dx * fx + dz * fz;
                float lat = fabsf(dx * rx + dz * rz);
                if (ahead > 2.0f && ahead < 14.0f && lat < 6.8f) {
                    eng->tl_armed = true;
                    eng->tl_inter_id = tl->intersection_id;
                    eng->tl_phase_group = tl->phase_group;
                    eng->tl_pos = (ds_vec3_t){lx, tl->y + tref->offset.y, lz};
                    eng->tl_yaw = tl->yaw_rad;
                    break;
                }
            }
        }

        /* Arm approaching facing STOP signs (DE:206) */
        if (!eng->stop_armed) {
            for (uint32_t si = 0; si < tile->sign_count; ++si) {
                const ds_dsmt_sign_t *s = &tile->signs[si];
                if (s->kind != DS_SIGN_STOP) continue;
                float sx = s->x * tref->scale.x + tref->offset.x;
                float sz = s->z * tref->scale.z + tref->offset.z;
                float dx = sx - player->pos.x;
                float dz = sz - player->pos.z;
                if (fabsf(dx) > 16.0f || fabsf(dz) > 16.0f) continue;

                float nx = sinf(s->yaw_rad);
                float nz = -cosf(s->yaw_rad);
                if (fx * nx + fz * nz > -0.45f) continue;

                float ahead = dx * fx + dz * fz;
                float lat = fabsf(dx * rx + dz * rz);
                if (ahead > 1.8f && ahead < 13.5f && lat < 7.5f) {
                    eng->stop_armed = true;
                    eng->stop_pos = (ds_vec3_t){sx, s->y + tref->offset.y, sz};
                    eng->stop_yaw = s->yaw_rad;
                    eng->stop_dwell_s = 0.0f;
                    break;
                }
            }
        }

        /* Closest road segment for one-way & Rechtsfahrgebot evaluation */
        for (uint32_t ri = 0; ri < tile->road_count; ++ri) {
            const ds_dsmt_road_t *r = &tile->roads[ri];
            if (r->road_class < DS_ROAD_MOTORWAY || r->road_class > DS_ROAD_UNCLASSIFIED || r->pt_count < 2U) continue;
            for (uint32_t pi = 0; pi + 1U < r->pt_count; ++pi) {
                ds_dsmt_pt3_t a = tile->road_pts[r->first_pt + pi];
                ds_dsmt_pt3_t b = tile->road_pts[r->first_pt + pi + 1U];
                float ax = a.x * tref->scale.x + tref->offset.x;
                float az = a.z * tref->scale.z + tref->offset.z;
                float bx = b.x * tref->scale.x + tref->offset.x;
                float bz = b.z * tref->scale.z + tref->offset.z;

                float dx = bx - ax, dz = bz - az;
                float l2 = dx * dx + dz * dz;
                if (l2 < 0.04f) continue;
                float t = ds_clampf(((player->pos.x - ax) * dx + (player->pos.z - az) * dz) / l2, 0.0f, 1.0f);
                float cx = ax + dx * t;
                float cz = az + dz * t;
                float d = hypotf(player->pos.x - cx, player->pos.z - cz);
                if (d < best_road_d && d <= r->width_m * 0.55f + 1.5f) {
                    float l = sqrtf(l2);
                    float ux = dx / l, uz = dz / l;
                    float dot = fx * ux + fz * uz;
                    /* Signed lateral offset relative to player's travel direction along road centerline */
                    float travel_ux = (dot >= 0.0f) ? ux : -ux;
                    float travel_uz = (dot >= 0.0f) ? uz : -uz;
                    float tr_rx = -travel_uz;
                    float tr_rz = travel_ux;
                    float lat_s = (player->pos.x - cx) * tr_rx + (player->pos.z - cz) * tr_rz;

                    best_road_d = d;
                    best_oneway = (r->flags & DS_ROAD_FLAG_ONEWAY) != 0U;
                    best_road_dot = dot;
                    best_lat_signed = lat_s;
                    best_road_w = r->width_m;
                }
            }
        }
    }

    /* 4c. Wrong-way on one-way street (Z. 220/267) */
    if (best_road_d < 8.0f && best_oneway && player->speed_mps > 2.2f && best_road_dot < -0.60f) {
        eng->wrong_way_timer += dt;
        if (eng->wrong_way_timer >= 1.2f) {
            record_violation(eng, DS_VIOL_WRONG_WAY, current_street, sim_time_s);
            eng->wrong_way_timer = 0.0f;
        }
    } else {
        eng->wrong_way_timer = fmaxf(0.0f, eng->wrong_way_timer - dt * 2.0f);
    }

    /* 4d. Prolonged oncoming lane driving (StVO § 2 Abs. 1-2 Rechtsfahrgebot) */
    if (best_road_d < 8.0f && !best_oneway && best_road_w >= 5.6f &&
        player->speed_mps > 4.5f && fabsf(best_road_dot) > 0.72f &&
        (best_lat_signed * drive_sign) < -1.25f) {
        eng->wrong_lane_timer += dt;
        if (eng->wrong_lane_timer >= 2.2f) {
            record_violation(eng, DS_VIOL_WRONG_LANE, current_street, sim_time_s);
            eng->wrong_lane_timer = 0.0f;
        }
    } else {
        eng->wrong_lane_timer = fmaxf(0.0f, eng->wrong_lane_timer - dt * 2.0f);
    }
}

void ds_stvo_step_env(
    ds_stvo_engine_t *eng,
    const ds_vehicle_state_t *player,
    const ds_weather_state_t *weather,
    const ds_roadworks_t *roadworks,
    const ds_transit_t *transit,
    const char *current_street,
    double sim_time_s,
    float dt
) {
    if (eng == nullptr || player == nullptr) return;
    dt = ds_clampf(dt, 0.0f, 0.05f);
    float speed_kmh = fabsf(player->speed_mps) * 3.6f;

    /* 5. StVO § 17 Abs. 1 & 3: Headlights required in fog, rain, snow, or dusk/night */
    if (weather != nullptr && weather->headlights_required && speed_kmh > 15.0f &&
        !player->lights.low_beam && !player->lights.high_beam) {
        eng->no_headlights_timer += dt;
        if (eng->no_headlights_timer >= 2.8f) {
            record_violation(eng, DS_VIOL_NO_HEADLIGHTS, current_street, sim_time_s);
            eng->no_headlights_timer = 0.0f;
        }
    } else {
        eng->no_headlights_timer = fmaxf(0.0f, eng->no_headlights_timer - dt * 2.0f);
    }

    /* 6. StVO § 3 / RSA 21: Baustelle workzone 30 km/h speed limit & barrier safety */
    if (roadworks != nullptr) {
        if (roadworks->player_hit_barrier) {
            record_violation(eng, DS_VIOL_WORKZONE_SPEED, current_street, sim_time_s);
        }
        uint16_t wz_lim = roadworks->active_workzone_limit_kmh > 0U ? roadworks->active_workzone_limit_kmh : 30U;
        if (roadworks->player_in_workzone && speed_kmh > (float)wz_lim + 5.0f) {
            eng->workzone_speed_timer += dt;
            if (eng->workzone_speed_timer >= 1.6f) {
                record_violation(eng, DS_VIOL_WORKZONE_SPEED, current_street, sim_time_s);
                eng->workzone_speed_timer = 0.0f;
            }
        } else {
            eng->workzone_speed_timer = fmaxf(0.0f, eng->workzone_speed_timer - dt * 2.0f);
        }
    }

    /* 7. StVO § 20 Abs. 3 & 4: Public bus stopped with Warnblinker + transit collision */
    if (transit != nullptr) {
        if (transit->player_collided) {
            record_violation(eng, DS_VIOL_COLLISION, current_street, sim_time_s);
        }
        if (transit->bus_hazard_pass_violation) {
            record_violation(eng, DS_VIOL_BUS_HAZARD, current_street, sim_time_s);
        } else if (transit->bus_hazard_safe_pass) {
            eng->good_habits++;
        }
    }
}

static void json_esc(const char *src, char *dst, size_t cap) {
    if (cap == 0U) return;
    size_t j = 0U;
    for (size_t i = 0U; src != nullptr && src[i] != '\0' && j + 2U < cap; ++i) {
        char c = src[i];
        if (c == '"' || c == '\\') {
            dst[j++] = '\\';
            dst[j++] = c;
        } else if ((unsigned char)c >= 0x20U) {
            dst[j++] = c;
        }
    }
    dst[j] = '\0';
}

size_t ds_stvo_log_to_json(
    const ds_stvo_engine_t *eng,
    ds_lang_t lang,
    char *buf,
    size_t cap
) {
    if (eng == nullptr || buf == nullptr || cap < 32U) return 0U;
    size_t pos = 0U;
    pos += (size_t)snprintf(
        buf + pos, cap - pos,
        "{\"score\":%d,\"violations\":%u,\"good_habits\":%u,\"driven_m\":%.0f,"
        "\"exam_state\":%u,\"exam_elapsed_s\":%.1f,\"exam_limit_s\":%.0f,"
        "\"exam_dist_m\":%.0f,\"exam_target_m\":%.0f,\"fail_rule\":%u,\"items\":[",
        (int)eng->score,
        (unsigned)eng->total_violations,
        (unsigned)eng->good_habits,
        (double)eng->driven_dist_m,
        (unsigned)eng->exam_state,
        (double)eng->exam_elapsed_s,
        (double)eng->exam_time_limit_s,
        (double)eng->exam_dist_m,
        (double)eng->exam_target_m,
        (unsigned)eng->exam_fail_rule
    );

    /* Emit newest-first for crisp UI log reading */
    bool first = true;
    for (size_t k = eng->log_count; k > 0U && pos + 256U < cap; --k) {
        const ds_stvo_event_t *ev = &eng->log[k - 1U];
        char t_esc[128], tip_esc[224], st_esc[64];
        json_esc(ds_stvo_rule_title(ev->rule, lang), t_esc, sizeof(t_esc));
        json_esc(ds_stvo_rule_tip(ev->rule, lang), tip_esc, sizeof(tip_esc));
        json_esc(ev->street, st_esc, sizeof(st_esc));
        pos += (size_t)snprintf(
            buf + pos, cap - pos,
            "%s{\"id\":%u,\"rule\":%u,\"sev\":%u,\"pts\":%u,\"t\":%.1f,"
            "\"ref\":\"%s\",\"url\":\"%s\",\"title\":\"%s\",\"tip\":\"%s\",\"street\":\"%s\"}",
            first ? "" : ",",
            (unsigned)ev->seq_id,
            (unsigned)ev->rule,
            (unsigned)ev->severity,
            (unsigned)ev->penalty_pts,
            ev->sim_time_s,
            ds_stvo_rule_law_ref(ev->rule),
            ds_stvo_rule_law_url(ev->rule),
            t_esc,
            tip_esc,
            st_esc
        );
        first = false;
    }

    pos += (size_t)snprintf(buf + pos, cap - pos, "]}");
    return pos;
}
