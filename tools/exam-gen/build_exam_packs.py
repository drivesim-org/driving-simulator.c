#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Generate & validate modular DriveSim 2 v0.7.0 German StVO/FeV TheoryExamPack JSON files.

Produces external JSON packs under assets/exams/DE/<CAT>/pack.json (B, AM, BE, C, D, L)
strictly conforming to src/exam/exam_pack.h with full 5-language translations (EN, DE, RU, ES, FR),
official StVO/FeV paragraph references, German Fehlerpunkte (2..5), StVO sign / 3D-scene media tags,
and Baunatal 3D practice spot links.
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

LANGS = ("en", "de", "ru", "es", "fr")
VALID_MEDIA_KINDS = ("none", "sign", "image", "scene3d")
VALID_SIGNS = {
    "DE:206", "DE:205", "DE:306", "DE:274-30", "DE:274-50", "DE:274-70",
    "DE:274.1", "DE:325.1", "DE:350", "DE:215", "DE:220", "DE:267",
}


def q(
    qid: int,
    topic: str,
    law_ref: str,
    fp: int,
    media_kind: str,
    media_ref: str,
    practice_spot: str,
    prompt: dict[str, str],
    choices: list[tuple[bool, dict[str, str]]],
    explanation: dict[str, str],
) -> dict:
    return {
        "id": qid,
        "topic": topic,
        "law_ref": law_ref,
        "penalty_points": fp,
        "media_kind": media_kind,
        "media_ref": media_ref,
        "practice_spot": practice_spot,
        "prompt": prompt,
        "choices": [{"correct": ok, "text": txt} for (ok, txt) in choices],
        "explanation": explanation,
    }


# ---------------- 20 Core Grundstoff Questions (shared across all German license classes) ----------------

GRUNDSTOFF: list[dict] = [
    q(
        101, "RIGHT_OF_WAY", "StVO § 8 Abs. 1", 5, "scene3d", "rvl_4way", "zone30_rvl",
        {
            "en": "You approach an unsigned intersection in a Zone 30. A blue car approaches from your right. Who has right of way?",
            "de": "Sie nähern sich einer unbeschilderten Kreuzung in einer Tempo-30-Zone. Von rechts kommt ein blaues Fahrzeug. Wer hat Vorfahrt?",
            "ru": "Вы подъезжаете к нерегулируемому перекрёстку без знаков в Зоне 30. Справа приближается синий автомобиль. У кого преимущество?",
            "es": "Se acerca a un cruce sin señales en una Zona 30. Un coche azul viene por su derecha. ¿Quién tiene prioridad?",
            "fr": "Vous abordez un carrefour sans panneaux en Zone 30. Une voiture bleue arrive par votre droite. Qui a la priorité ?",
        },
        [
            (True, {
                "en": "The blue car approaching from the right (Rechts vor Links).",
                "de": "Das von rechts kommende blaue Fahrzeug (Rechts vor Links).",
                "ru": "Синий автомобиль, приближающийся справа (правило правой руки — Rechts vor Links).",
                "es": "El coche azul que viene por la derecha (prioridad a la derecha).",
                "fr": "La voiture bleue arrivant par la droite (priorité à droite).",
            }),
            (False, {
                "en": "You, because you are driving straight ahead.",
                "de": "Ich, weil ich geradeaus fahre.",
                "ru": "Вы, так как едете прямо.",
                "es": "Usted, porque circula en línea recta.",
                "fr": "Vous, car vous continuez tout droit.",
            }),
            (False, {
                "en": "Whoever reaches the intersection first.",
                "de": "Wer die Kreuzung zuerst erreicht.",
                "ru": "Тот, кто первым подъехал к перекрёстку.",
                "es": "Quien llegue primero al cruce.",
                "fr": "Celui qui arrive en premier au carrefour.",
            }),
        ],
        {
            "en": "Under StVO § 8 Abs. 1, at unsigned intersections (typical in German Tempo-30 zones) traffic coming from the right always has priority.",
            "de": "Nach StVO § 8 Abs. 1 gilt an unbeschilderten Kreuzungen und Einmündungen (typisch in Tempo-30-Zonen) stets „Rechts vor Links“.",
            "ru": "По StVO § 8 Abs. 1 на нерегулируемых перекрёстках без знаков приоритета (типично для немецких Зон 30) всегда действует правило «помеха справа» (Rechts vor Links).",
            "es": "Según StVO § 8 Abs. 1, en cruces sin señales (habituales en Zonas 30) siempre tiene prioridad quien viene por la derecha.",
            "fr": "Selon le StVO § 8 Abs. 1, aux intersections sans panneaux (courantes en Zone 30), la priorité à droite s'applique toujours.",
        },
    ),
    q(
        102, "SIGNS", "Anlage 2 StVO (Z. 206)", 5, "sign", "DE:206", "baunatal_markt",
        {
            "en": "What MUST you do when approaching this sign (Zeichen 206 — STOP)?",
            "de": "Wie müssen Sie sich bei diesem Verkehrszeichen (Zeichen 206 — Halt. Vorfahrt gewähren.) verhalten?",
            "ru": "Как вы ОБЯЗАНЫ поступить перед этим знаком (Zeichen 206 — STOP)?",
            "es": "¿Qué DEBE hacer ante esta señal (Zeichen 206 — STOP)?",
            "fr": "Que DEVEZ-VOUS faire devant ce panneau (Zeichen 206 — STOP) ?",
        },
        [
            (True, {
                "en": "Come to a complete stop at the stop line (or visibility line if none) and yield to cross traffic.",
                "de": "An der Haltlinie (ohne Haltlinie an der Sichtlinie) vollständig anhalten und Vorfahrt gewähren.",
                "ru": "Полностью остановиться у стоп-линии (или на линии видимости) и уступить дорогу поперечному транспорту.",
                "es": "Detenerse por completo en la línea de detención (o línea de visibilidad) y ceder el paso.",
                "fr": "Marquer un arrêt complet à la ligne d'arrêt (ou ligne de visibilité) et céder le passage.",
            }),
            (True, {
                "en": "If the view from the stop line is blocked, pull forward slowly and stop again at the visibility line.",
                "de": "Bei fehlender Sicht von der Haltlinie langsam vorfahren und an der Sichtlinie erneut anhalten.",
                "ru": "Если со стоп-линии нет обзора, медленно выехать к линии видимости и остановиться повторно.",
                "es": "Si no hay visibilidad desde la línea de detención, avanzar despacio y volver a detenerse en la línea de visibilidad.",
                "fr": "Si la visibilité manque depuis la ligne d'arrêt, avancer lentement et s'arrêter à nouveau à la ligne de visibilité.",
            }),
            (False, {
                "en": "Rolling through slowly is permitted when the intersection looks clear.",
                "de": "Langsames Durchrollen genügt, wenn die Kreuzung frei erscheint.",
                "ru": "Разрешается медленно проехать без полной остановки, если перекрёсток свободен.",
                "es": "Se permite pasar despacio sin detenerse si el cruce parece libre.",
                "fr": "Il suffit de ralentir sans s'arrêter si le carrefour semble dégagé.",
            }),
        ],
        {
            "en": "Zeichen 206 always mandates a full wheel stop (0 km/h) at the stop line—even when no cross traffic is visible.",
            "de": "Zeichen 206 verlangt stets einen vollständigen Stillstand (0 km/h) an der Haltlinie – auch wenn kein Querverkehr sichtbar ist.",
            "ru": "Знак 206 требует полной остановки колёс (0 км/ч) у стоп-линии, даже если поперечного движения нет.",
            "es": "La señal 206 exige detener completamente el vehículo (0 km/h), incluso sin tráfico transversal.",
            "fr": "Le panneau 206 impose toujours un arrêt complet (0 km/h), même si la voie semble libre.",
        },
    ),
    q(
        103, "SIGNS", "Anlage 2 StVO (Z. 205)", 4, "sign", "DE:205", "baunatal_markt",
        {
            "en": "What does this inverted triangle sign (Zeichen 205) require?",
            "de": "Was schreibt dieses Verkehrszeichen (Zeichen 205 — Vorfahrt gewähren) vor?",
            "ru": "Что предписывает этот знак перевёрнутого треугольника (Zeichen 205)?",
            "es": "¿Qué exige esta señal triangular invertida (Zeichen 205)?",
            "fr": "Qu'impose ce panneau triangulaire pointe en bas (Zeichen 205) ?",
        },
        [
            (True, {
                "en": "Give way to vehicles on the crossing priority road; stop if necessary.",
                "de": "Fahrzeugen auf der kreuzenden Vorfahrtstraße Vorfahrt gewähren und bei Bedarf anhalten.",
                "ru": "Уступить дорогу транспорту на пересекаемой главной дороге и при необходимости остановиться.",
                "es": "Ceder el paso a los vehículos de la vía prioritaria y detenerse si es necesario.",
                "fr": "Céder le passage aux véhicules sur la voie prioritaire et s'arrêter si nécessaire.",
            }),
            (False, {
                "en": "Always come to a mandatory full stop even if the crossing road is completely empty.",
                "de": "Immer zwingend anhalten, auch wenn die Querstraße völlig frei ist.",
                "ru": "Обязательно полностью остановиться, даже если поперечная дорога пуста.",
                "es": "Detenerse siempre obligatoriamente aunque no haya tráfico.",
                "fr": "Marquer obligatoirement un arrêt même si la route est vide.",
            }),
            (False, {
                "en": "You have priority over vehicles approaching from the left only.",
                "de": "Sie haben nur Vorfahrt gegenüber Fahrzeugen von links.",
                "ru": "У вас преимущество только перед транспортом слева.",
                "es": "Tiene prioridad solo frente a vehículos que vienen por la izquierda.",
                "fr": "Vous avez la priorité uniquement par rapport à la gauche.",
            }),
        ],
        {
            "en": "Zeichen 205 ('Vorfahrt gewähren') requires yielding to cross traffic without forcing a full stop if the road is clearly free.",
            "de": "Zeichen 205 („Vorfahrt gewähren“) verlangt, den Querverkehr durchfahren zu lassen; ein zwingender Halt wie bei STOP besteht nur bei Bedarf.",
            "ru": "Знак 205 («Уступите дорогу») обязывает пропустить поперечный транспорт; полная остановка требуется только при наличии помех.",
            "es": "La señal 205 obliga a ceder el paso al tráfico transversal sin exigir detención total si la vía está despejada.",
            "fr": "Le panneau 205 impose de céder le passage sans arrêt obligatoire lorsque la voie est libre.",
        },
    ),
    q(
        104, "SIGNS", "Anlage 3 StVO (Z. 306)", 3, "sign", "DE:306", "baunatal_markt",
        {
            "en": "You see this yellow diamond sign (Zeichen 306 — Priority Road). Which statements are true?",
            "de": "Sie sehen dieses Zeichen (Zeichen 306 — Vorfahrtstraße). Welche Aussagen sind richtig?",
            "ru": "Вы видите этот жёлтый ромб (Zeichen 306 — Главная дорога). Какие утверждения верны?",
            "es": "Ve esta señal romboidal amarilla (Zeichen 306 — Vía prioritaria). ¿Qué afirmaciones son correctas?",
            "fr": "Vous voyez ce losange jaune (Zeichen 306 — Route prioritaire). Quelles affirmations sont vraies ?",
        },
        [
            (True, {
                "en": "You have right of way at this and subsequent intersections until the priority road is explicitly ended.",
                "de": "Sie haben an dieser und folgenden Kreuzungen Vorfahrt, bis die Vorfahrtstraße aufgehoben wird.",
                "ru": "У вас преимущество на этом и последующих перекрёстках до знака отмены главной дороги.",
                "es": "Tiene prioridad en este y los siguientes cruces hasta que se anule explícitamente.",
                "fr": "Vous êtes prioritaire à ce carrefour et aux suivants jusqu'à la fin de route prioritaire.",
            }),
            (True, {
                "en": "Outside built-up areas, parking on the carriageway of a priority road is prohibited.",
                "de": "Außerhalb geschlossener Ortschaften ist das Parken auf der Fahrbahn einer Vorfahrtstraße verboten.",
                "ru": "Вне населённых пунктов парковка на проезжей части главной дороги запрещена.",
                "es": "Fuera de poblado está prohibido estacionar en la calzada de una vía prioritaria.",
                "fr": "Hors agglomération, le stationnement sur la chaussée d'une route prioritaire est interdit.",
            }),
            (False, {
                "en": "You may ignore red traffic lights while on a priority road.",
                "de": "Rote Ampeln dürfen auf einer Vorfahrtstraße ignoriert werden.",
                "ru": "На главной дороге можно игнорировать красный сигнал светофора.",
                "es": "Puede ignorar los semáforos en rojo en una vía prioritaria.",
                "fr": "Vous pouvez ignorer les feux rouges sur une route prioritaire.",
            }),
        ],
        {
            "en": "Traffic lights always outrank priority signs (StVO § 37). Outside towns, StVO § 12 Abs. 3 prohibits parking on the carriageway of priority roads (Z. 306).",
            "de": "Lichtzeichen (Ampeln) gehen Vorfahrtzeichen immer vor (StVO § 37). Außerorts verbietet § 12 Abs. 3 StVO das Parken auf der Fahrbahn von Vorfahrtstraßen.",
            "ru": "Светофор всегда главнее знаков приоритета (StVO § 37). Вне города § 12 Abs. 3 StVO запрещает парковку на проезжей части главной дороги.",
            "es": "Los semáforos prevalecen sobre las señales (StVO § 37). Fuera de poblado se prohíbe aparcar en la calzada de vías prioritarias.",
            "fr": "Les feux priment toujours sur les panneaux (StVO § 37). Hors agglomération, le stationnement sur la chaussée est interdit.",
        },
    ),
    q(
        105, "RIGHT_OF_WAY", "StVO § 8 Abs. 1a (Z. 215)", 4, "sign", "DE:215", "roundabout",
        {
            "en": "Which rules apply at a signed German roundabout (Zeichen 215 + 205)?",
            "de": "Welche Regeln gelten an einem beschilderten Kreisverkehr (Zeichen 215 + 205)?",
            "ru": "Какие правила действуют на немецком круговом перекрёстке со знаками (Zeichen 215 + 205)?",
            "es": "¿Qué normas rigen en una rotonda alemana señalizada (Zeichen 215 + 205)?",
            "fr": "Quelles règles s'appliquent dans un rond-point allemand signalisé (Zeichen 215 + 205) ?",
        },
        [
            (True, {
                "en": "Vehicles already inside the roundabout have right of way.",
                "de": "Fahrzeuge im Kreisverkehr haben Vorfahrt.",
                "ru": "Транспорт, уже движущийся по кругу, имеет преимущество.",
                "es": "Los vehículos que ya circulan dentro de la rotonda tienen prioridad.",
                "fr": "Les véhicules déjà engagés dans le rond-point ont la priorité.",
            }),
            (True, {
                "en": "Do NOT signal when entering; you MUST signal right when exiting.",
                "de": "Beim Einfahren NICHT blinken; beim Verlassen des Kreisverkehrs MUSS rechts geblinkt werden.",
                "ru": "При въезде на круг поворотник НЕ включается; при съезде с круга ОБЯЗАТЕЛЬНО включить правый поворотник.",
                "es": "NO señalice al entrar; DEBE poner el intermitente derecho al salir.",
                "fr": "Ne mettez PAS le clignotant en entrant ; vous DEVEZ clignoter à droite en sortant.",
            }),
            (False, {
                "en": "You must signal left while entering the roundabout.",
                "de": "Beim Einfahren in den Kreisverkehr muss links geblinkt werden.",
                "ru": "При въезде на круг необходимо включить левый поворотник.",
                "es": "Debe activar el intermitente izquierdo al entrar en la rotonda.",
                "fr": "Vous devez clignoter à gauche en entrant dans le rond-point.",
            }),
        ],
        {
            "en": "In Germany (StVO § 8 Abs. 1a), signaling upon entering a roundabout is explicitly prohibited; you must signal right only when leaving it, and yield to pedestrians/cyclists crossing the exit.",
            "de": "Nach StVO § 8 Abs. 1a ist das Blinken bei der Einfahrt in den Kreisverkehr unzulässig. Geblinkt wird ausschließlich rechts beim Ausfahren!",
            "ru": "В Германии (StVO § 8 Abs. 1a) включать поворотник при въезде на круг прямо запрещено. Правый поворотник включается строго при съезде с круга!",
            "es": "En Alemania (StVO § 8 Abs. 1a) está prohibido poner el intermitente al entrar en la rotonda; solo se señaliza a la derecha al salir.",
            "fr": "En Allemagne (StVO § 8 Abs. 1a), clignoter à l'entrée du rond-point est interdit ; on clignote uniquement à droite pour sortir.",
        },
    ),
    q(
        106, "SIGNS", "Anlage 2 StVO (Z. 274.1)", 3, "sign", "DE:274.1", "zone30_rvl",
        {
            "en": "You pass a Tempo-30-Zone sign (Zeichen 274.1). What must you expect inside the zone?",
            "de": "Sie fahren in eine Tempo-30-Zone (Zeichen 274.1) ein. Womit müssen Sie rechnen?",
            "ru": "Вы въезжаете в Зону 30 (Zeichen 274.1). Что действует внутри этой зоны?",
            "es": "Entra en una Zona 30 (Zeichen 274.1). ¿Qué debe tener en cuenta?",
            "fr": "Vous entrez dans une Zone 30 (Zeichen 274.1). Que devez-vous anticiper ?",
        },
        [
            (True, {
                "en": "Maximum speed 30 km/h across all streets until the Zone-30 end sign appears.",
                "de": "Höchstgeschwindigkeit 30 km/h im gesamten Bereich bis zum Ende-Schild der Zone.",
                "ru": "Ограничение 30 км/ч действует на всех улицах зоны до знака отмены зоны.",
                "es": "Límite máximo de 30 km/h en toda la zona hasta la señal de fin de zona.",
                "fr": "Vitesse maximale de 30 km/h sur toute la zone jusqu'au panneau de fin de zone.",
            }),
            (True, {
                "en": "Intersections typically follow the right-before-left rule (Rechts vor Links).",
                "de": "An Kreuzungen gilt in der Regel „Rechts vor Links“.",
                "ru": "На перекрёстках, как правило, действует правило «помеха справа» (Rechts vor Links).",
                "es": "En los cruces rige normalmente la prioridad a la derecha.",
                "fr": "Aux intersections, la priorité à droite s'applique généralement.",
            }),
            (False, {
                "en": "The 30 km/h limit automatically ends after the very next intersection.",
                "de": "Das Tempolimit 30 endet automatisch nach der nächsten Kreuzung.",
                "ru": "Ограничение 30 км/ч автоматически заканчивается за ближайшим перекрёстком.",
                "es": "El límite de 30 km/h termina automáticamente tras el siguiente cruce.",
                "fr": "La limite de 30 km/h se termine automatiquement après le prochain carrefour.",
            }),
        ],
        {
            "en": "Unlike a standard speed sign, a Zone sign (Z. 274.1) stays in effect across intersections until explicitly ended by Z. 274.2.",
            "de": "Anders als ein Streckenverbot gilt ein Zonenzeichen (Z. 274.1) auch über Kreuzungen hinweg bis zum Aufhebungszeichen Z. 274.2.",
            "ru": "В отличие от обычного знака ограничения скорости, зональный знак 274.1 действует за перекрёстками вплоть до знака окончания зоны 274.2.",
            "es": "A diferencia de una señal puntual, la señal de Zona 30 sigue vigente tras los cruces hasta la señal de fin de zona.",
            "fr": "Contrairement à un panneau classique, une Zone 30 reste valable après les carrefours jusqu'au panneau de fin de zone.",
        },
    ),
    q(
        107, "SIGNS", "Anlage 3 StVO (Z. 325.1)", 4, "sign", "DE:325.1", "zone30_rvl",
        {
            "en": "What rules apply inside a traffic-calmed living street (Zeichen 325.1 — Spielstraße)?",
            "de": "Welche Regeln gelten in einem verkehrsberuhigten Bereich (Zeichen 325.1)?",
            "ru": "Какие правила действуют в жилой зоне (Zeichen 325.1 — Verkehrsberuhigter Bereich)?",
            "es": "¿Qué reglas rigen en una calle residencial calmada (Zeichen 325.1)?",
            "fr": "Quelles règles s'appliquent dans une zone de rencontre (Zeichen 325.1) ?",
        },
        [
            (True, {
                "en": "Drive strictly at walking pace (Schrittgeschwindigkeit, ~4–7 km/h).",
                "de": "Streng Schrittgeschwindigkeit fahren (ca. 4–7 km/h).",
                "ru": "Двигаться строго с шаговой скоростью (около 4–7 км/ч).",
                "es": "Circular estrictamente a paso de peatón (unos 4–7 km/h).",
                "fr": "Rouler strictement au pas (environ 4 à 7 km/h).",
            }),
            (True, {
                "en": "Pedestrians may use the full street width and children may play anywhere; park only in marked spaces.",
                "de": "Fußgänger dürfen die ganze Straßenbreite nutzen, Kinder überall spielen; Parken nur auf gekennzeichneten Flächen.",
                "ru": "Пешеходы могут использовать всю ширину улицы, детям разрешено играть везде; парковка только на размеченных местах.",
                "es": "Los peatones pueden usar toda la calle y los niños jugar en ella; aparcar solo en plazas marcadas.",
                "fr": "Les piétons peuvent utiliser toute la chaussée et les enfants y jouer ; stationnement uniquement sur les emplacements marqués.",
            }),
            (True, {
                "en": "When exiting the living street onto another road, you must yield to ALL other traffic (StVO § 10).",
                "de": "Beim Ausfahren aus dem verkehrsberuhigten Bereich sind Sie gegenüber allen anderen Verkehrsteilnehmern wartepflichtig (§ 10 StVO).",
                "ru": "При выезде из жилой зоны вы обязаны уступить дорогу ВСЕМ участникам движения (StVO § 10).",
                "es": "Al salir de la zona residencial debe ceder el paso a todo el tráfico (StVO § 10).",
                "fr": "En sortant de cette zone, vous devez céder le passage à tous les usagers (StVO § 10).",
            }),
        ],
        {
            "en": "All three rules apply under Anlage 3 StVO (Z. 325.1) and StVO § 10: walking pace, pedestrians/children priority, marked parking only, and yielding upon exit (no right-before-left when leaving!).",
            "de": "Alle drei Punkte gelten nach Anlage 3 StVO (Z. 325.1) und § 10 StVO: Schrittgeschwindigkeit, Vorrang spielender Kinder/Fußgänger, Parken nur in markierten Flächen und Wartepflicht beim Ausfahren!",
            "ru": "Верны все три утверждения (Anlage 3 StVO Z. 325.1 и § 10 StVO): шаговая скорость, приоритет пешеходов/детей, парковка только в карманах и обязанность уступить всем при выезде.",
            "es": "Las tres afirmaciones son correctas según Z. 325.1 y StVO § 10: paso de peatón, prioridad peatonal y ceder el paso al salir.",
            "fr": "Les trois affirmations sont exactes selon Z. 325.1 et StVO § 10 : allure du pas, priorité aux piétons et céder le passage en sortant.",
        },
    ),
    q(
        108, "SIGNS", "Anlage 2 StVO (Z. 220 & Z. 267)", 4, "sign", "DE:267", "baunatal_markt",
        {
            "en": "You encounter this red circular sign with a white horizontal bar (Zeichen 267). What does it mean?",
            "de": "Sie stehen vor diesem Zeichen (Zeichen 267 — Verbot der Einfahrt). Was bedeutet es?",
            "ru": "Перед вами красный круг с белой горизонтальной полосой (Zeichen 267). Что означает этот знак?",
            "es": "Encuentra esta señal circular roja con barra horizontal blanca (Zeichen 267). ¿Qué significa?",
            "fr": "Vous rencontrez ce panneau rond rouge à barre horizontale blanche (Zeichen 267). Que signifie-t-il ?",
        },
        [
            (True, {
                "en": "Entry is prohibited for all vehicles from this direction (e.g., opposite end of a one-way street).",
                "de": "Verbot der Einfahrt für Fahrzeuge aller Art aus dieser Richtung (z. B. Gegenrichtung einer Einbahnstraße).",
                "ru": "Въезд запрещён всем транспортным средствам с данного направления (например, встречный конец улицы с односторонним движением).",
                "es": "Entrada prohibida a todo tipo de vehículos desde esta dirección.",
                "fr": "Sens interdit à tout véhicule depuis cette direction.",
            }),
            (False, {
                "en": "Only trucks over 3.5 t are forbidden to enter.",
                "de": "Nur LKW über 3,5 t dürfen nicht einfahren.",
                "ru": "Въезд запрещён только грузовикам свыше 3,5 т.",
                "es": "Solo está prohibido el paso a camiones de más de 3,5 t.",
                "fr": "Seuls les camions de plus de 3,5 t n'ont pas le droit d'entrer.",
            }),
            (False, {
                "en": "You may reverse carefully into the street for short deliveries.",
                "de": "Rückwärts einfahren ist zum kurzen Entladen erlaubt.",
                "ru": "Разрешается заехать задним ходом для короткой разгрузки.",
                "es": "Puede entrar marcha atrás para una descarga breve.",
                "fr": "Vous pouvez entrer en marche arrière pour une courte livraison.",
            }),
        ],
        {
            "en": "Zeichen 267 strictly forbids entering the carriageway from this side—forward OR in reverse—unless an auxiliary sign explicitly exempts cyclists.",
            "de": "Zeichen 267 verbietet die Einfahrt sowohl vorwärts als auch rückwärts (Ausnahmen gelten nur mit Zusatzzeichen, z. B. „Radfahrer frei“).",
            "ru": "Знак 267 категорически запрещает въезд как передом, так и задним ходом (исключения возможны только по дополнительной табличке, например для велосипедистов).",
            "es": "La señal 267 prohíbe entrar tanto hacia adelante como marcha atrás.",
            "fr": "Le panneau 267 interdit l'entrée aussi bien en marche avant qu'en marche arrière.",
        },
    ),
    q(
        109, "SPEED_DISTANCE", "StVO § 3 Abs. 3 Nr. 1", 3, "sign", "DE:274-50", "baunatal_markt",
        {
            "en": "What is the general maximum speed limit for ALL motor vehicles inside German built-up areas (innerorts) when no other sign is posted?",
            "de": "Welche allgemeine zulässige Höchstgeschwindigkeit gilt innerhalb geschlossener Ortschaften für alle Kraftfahrzeuge, sofern kein anderes Zeichen steht?",
            "ru": "Какое общее ограничение скорости действует в населённых пунктах Германии (innerorts) для всех ТС при отсутствии иных знаков?",
            "es": "¿Cuál es el límite general de velocidad dentro de poblado en Alemania (innerorts) si no hay otra señal?",
            "fr": "Quelle est la vitesse maximale générale en agglomération en Allemagne (innerorts) sans autre panneau ?",
        },
        [
            (True, {
                "en": "50 km/h.",
                "de": "50 km/h.",
                "ru": "50 км/ч.",
                "es": "50 km/h.",
                "fr": "50 km/h.",
            }),
            (False, {
                "en": "60 km/h.",
                "de": "60 km/h.",
                "ru": "60 км/ч.",
                "es": "60 km/h.",
                "fr": "60 km/h.",
            }),
            (False, {
                "en": "30 km/h on all city streets.",
                "de": "30 km/h auf allen Stadtstraßen.",
                "ru": "30 км/ч на всех городских улицах.",
                "es": "30 km/h en todas las calles urbanas.",
                "fr": "30 km/h dans toutes les rues urbaines.",
            }),
        ],
        {
            "en": "StVO § 3 Abs. 3 Nr. 1 sets the general urban limit to 50 km/h starting right at the yellow town entry sign (Zeichen 310).",
            "de": "Nach StVO § 3 Abs. 3 Nr. 1 gilt ab der gelben Ortstafel (Zeichen 310) für alle Kraftfahrzeuge innerorts maximal 50 km/h.",
            "ru": "По StVO § 3 Abs. 3 Nr. 1 сразу от жёлтого знака начала населённого пункта (Zeichen 310) действует лимит 50 км/ч для всех транспортных средств.",
            "es": "Según StVO § 3 Abs. 3 Nr. 1, el límite urbano general es de 50 km/h desde el cartel amarillo de entrada a poblado.",
            "fr": "Selon le StVO § 3 Abs. 3 Nr. 1, la limite générale en ville est de 50 km/h dès le panneau jaune d'entrée d'agglomération.",
        },
    ),
    q(
        110, "SPEED_DISTANCE", "Faustformel StVO § 3", 4, "scene3d", "stopping_50", "baunatal_markt",
        {
            "en": "You are driving at 50 km/h on a dry road. According to the German driving-school rule of thumb (Faustformel), what is your total stopping distance during normal braking?",
            "de": "Sie fahren 50 km/h auf trockener Fahrbahn. Wie lang ist der Anhalteweg nach der Faustformel bei einer normalen Bremsung?",
            "ru": "Вы едете со скоростью 50 км/ч по сухой дороге. Чему равен полный остановочный путь по немецкой формуле (Faustformel) при обычном торможении?",
            "es": "Circula a 50 km/h en calzada seca. Según la fórmula alemana (Faustformel), ¿cuál es la distancia total de detención en una frenada normal?",
            "fr": "Vous roulez à 50 km/h sur route sèche. Selon la règle allemande (Faustformel), quelle est la distance d'arrêt totale en freinage normal ?",
        },
        [
            (True, {
                "en": "40 m (15 m reaction distance + 25 m normal braking distance).",
                "de": "40 m (15 m Reaktionsweg + 25 m normaler Bremsweg).",
                "ru": "40 м (15 м путь реакции + 25 м обычный тормозной путь).",
                "es": "40 m (15 m de reacción + 25 m de frenado normal).",
                "fr": "40 m (15 m de réaction + 25 m de freinage normal).",
            }),
            (False, {
                "en": "27.5 m (15 m reaction distance + 12.5 m braking distance).",
                "de": "27,5 m (15 m Reaktionsweg + 12,5 m Bremsweg).",
                "ru": "27,5 м (15 м путь реакции + 12,5 м тормозной путь).",
                "es": "27,5 m (15 m de reacción + 12,5 m de frenado).",
                "fr": "27,5 m (15 m de réaction + 12,5 m de freinage).",
            }),
            (False, {
                "en": "15 m total.",
                "de": "Insgesamt 15 m.",
                "ru": "Всего 15 м.",
                "es": "15 m en total.",
                "fr": "15 m au total.",
            }),
        ],
        {
            "en": "Reaction distance = (v/10)×3 = 15 m. Normal braking = (v/10)×(v/10) = 25 m. Total = 40 m! (Emergency braking halves the braking part to 12.5 m -> 27.5 m total.)",
            "de": "Reaktionsweg = (50/10)×3 = 15 m; normaler Bremsweg = (50/10)×(50/10) = 25 m -> Anhalteweg = 40 m. (Bei Gefahrenbremsung halbiert sich der Bremsweg auf 12,5 m -> 27,5 m.)",
            "ru": "Путь реакции = (50/10)×3 = 15 м; обычный тормозной путь = (50/10)² = 25 м; итого 40 м. (При экстренном торможении тормозной путь делится на 2 -> 27,5 м.)",
            "es": "Reacción = (50/10)×3 = 15 m; frenado normal = (50/10)² = 25 m -> total 40 m (en frenada de emergencia: 27,5 m).",
            "fr": "Réaction = (50/10)×3 = 15 m ; freinage normal = (50/10)² = 25 m -> 40 m au total (27,5 m en freinage d'urgence).",
        },
    ),
    q(
        111, "SPEED_DISTANCE", "StVO § 4 Abs. 1", 4, "scene3d", "safety_gap", "autobahn_ramp",
        {
            "en": "Outside built-up areas, you follow a car at 100 km/h on a dry road. What minimum safety distance should you keep according to the 'half-speedometer' rule?",
            "de": "Sie fahren außerorts mit 100 km/h auf trockener Fahrbahn hinter einem PKW. Welchen Mindestabstand verlangt die Regel „Halber Tacho“?",
            "ru": "Вне города вы едете со скоростью 100 км/ч по сухой дороге за автомобилем. Какую минимальную дистанцию требует правило «половина спидометра»?",
            "es": "Fuera de poblado circula a 100 km/h en seco detrás de otro coche. ¿Qué distancia mínima exige la regla de 'medio velocímetro'?",
            "fr": "Hors agglomération, vous roulez à 100 km/h sur route sèche derrière une voiture. Quelle distance minimale impose la règle du « demi-compteur » ?",
        },
        [
            (True, {
                "en": "At least 50 m (the exact distance between two standard German roadside delineator posts / Leitpfosten).",
                "de": "Mindestens 50 m (genau der Abstand zwischen zwei deutschen Leitpfosten am Straßenrand).",
                "ru": "Не менее 50 м (ровно расстояние между двумя соседними немецкими дорожными столбиками Leitpfosten).",
                "es": "Al menos 50 m (la distancia exacta entre dos postes delimitadores alemanes Leitpfosten).",
                "fr": "Au moins 50 m (la distance exacte entre deux balises allemandes Leitpfosten).",
            }),
            (False, {
                "en": "20 m is sufficient because modern brakes react quickly.",
                "de": "20 m genügen dank moderner Bremsen.",
                "ru": "Достаточно 20 м благодаря современным тормозам.",
                "es": "Bastan 20 m gracias a los frenos modernos.",
                "fr": "20 m suffisent grâce aux freins modernes.",
            }),
            (False, {
                "en": "10 m, equivalent to two car lengths.",
                "de": "10 m, also etwa zwei Fahrzeuglängen.",
                "ru": "10 м (примерно две длины автомобиля).",
                "es": "10 m, unas dos longitudes de coche.",
                "fr": "10 m, soit environ deux longueurs de voiture.",
            }),
        ],
        {
            "en": "Under StVO § 4 Abs. 1, outside towns the rule of thumb is 'half the speedometer value in meters' (~2 seconds): at 100 km/h -> 50 m, matching the 50 m spacing of German Leitpfosten.",
            "de": "Nach § 4 Abs. 1 StVO gilt außerorts „halber Tachowert in Metern“ (~2 Sekunden): bei 100 km/h also mindestens 50 m – genau der Abstand zweier Leitpfosten.",
            "ru": "По § 4 Abs. 1 StVO вне города действует правило «половина показания спидометра в метрах» (~2 сек): при 100 км/ч это 50 м — ровно шаг немецких столбиков Leitpfosten.",
            "es": "Según StVO § 4 Abs. 1, fuera de poblado se aplica 'medio velocímetro en metros': a 100 km/h son 50 m (distancia entre postes Leitpfosten).",
            "fr": "Selon le StVO § 4 Abs. 1, hors agglomération on garde la moitié du compteur en mètres : 50 m à 100 km/h, soit l'espacement entre deux Leitpfosten.",
        },
    ),
    q(
        112, "TRANSIT_PEDESTRIANS", "StVO § 20 Abs. 3 & 4", 5, "scene3d", "bus_hazard", "baunatal_markt",
        {
            "en": "A city bus (NVV) has stopped at a Haltestelle with its HAZARD LIGHTS flashing. How must you pass it?",
            "de": "Ein Linienbus hält an einer Haltestelle mit eingeschaltetem WARNBLINKLICHT. Wie dürfen Sie vorbeifahren?",
            "ru": "Рейсовый автобус (NVV) остановился на остановке с включённой АВАРИЙНОЙ СИГНАЛИЗАЦИЕЙ. Как разрешено его объезжать?",
            "es": "Un autobús de línea se detiene en una parada con las LUCES DE EMERGENCIA encendidas. ¿Cómo debe rebasarlo?",
            "fr": "Un bus de ligne est arrêté à un arrêt avec ses FEUX DE DÉTRESSE allumés. Comment devez-vous le dépasser ?",
        },
        [
            (True, {
                "en": "Only at walking pace (Schrittgeschwindigkeit, 4–7 km/h) and at a safe lateral distance—even as ONCOMING traffic if there is no physical divider.",
                "de": "Nur mit Schrittgeschwindigkeit (4–7 km/h) und ausreichend Abstand – auch im GEGENVERKEHR ohne bauliche Trennung.",
                "ru": "Только с шаговой скоростью (4–7 км/ч) и безопасным боковым интервалом — в том числе во ВСТРЕЧНОМ направлении без разделительного барьера.",
                "es": "Solo a paso de peatón (4–7 km/h) y con distancia segura, incluso en sentido contrario sin mediana física.",
                "fr": "Uniquement au pas (4 à 7 km/h) avec une distance suffisante, y compris en sens inverse sans séparateur physique.",
            }),
            (True, {
                "en": "Stop immediately if boarding or alighting passengers could be endangered.",
                "de": "Sofort anhalten, wenn ein- oder aussteigende Fahrgäste gefährdet werden könnten.",
                "ru": "Немедленно остановиться при малейшем риске для входящих или выходящих пассажиров.",
                "es": "Detenerse de inmediato si los pasajeros que suben o bajan corren peligro.",
                "fr": "S'arrêter immédiatement si des passagers qui montent ou descendent risquent d'être mis en danger.",
            }),
            (False, {
                "en": "Pass at up to 30 km/h as long as you honk a warning.",
                "de": "Mit bis zu 30 km/h vorbeifahren, sofern Sie vorher hupen.",
                "ru": "Проехать со скоростью до 30 км/ч, предварительно посигналив.",
                "es": "Pasar hasta a 30 km/h tocando el claxon.",
                "fr": "Passer jusqu'à 30 km/h en klaxonnant.",
            }),
        ],
        {
            "en": "StVO § 20 Abs. 4: When a stopped bus flashes hazard lights, BOTH same-direction and oncoming vehicles (without structural median) may pass ONLY at walking pace and must stop if passengers are endangered!",
            "de": "StVO § 20 Abs. 4: Hält ein Bus mit Warnblinklicht, dürfen Fahrzeuge derselben Richtung UND der Gegenrichtung nur mit Schrittgeschwindigkeit vorbeifahren und müssen bei Gefährdung halten!",
            "ru": "StVO § 20 Abs. 4: мимо стоящего автобуса с аварийкой и попутный, и встречный транспорт (без физического барьера) обязан ехать строго шаговой скоростью и при необходимости остановиться!",
            "es": "StVO § 20 Abs. 4: con las luces de emergencia encendidas, ambos sentidos deben pasar solo a paso de peatón y detenerse ante cualquier peligro.",
            "fr": "StVO § 20 Abs. 4 : lorsqu'un bus a ses feux de détresse, les deux sens doivent passer au pas et s'arrêter si nécessaire.",
        },
    ),
    q(
        113, "TRANSIT_PEDESTRIANS", "StVO § 20 Abs. 5", 4, "scene3d", "bus_pullout", "baunatal_markt",
        {
            "en": "A public city bus at a bus stop switches on its LEFT turn signal to pull back into traffic. What must you do?",
            "de": "Ein Linienbus an einer Haltestelle blinkt LINKS, um wieder anzufahren. Wie müssen Sie sich verhalten?",
            "ru": "Городской автобус на остановке включает ЛЕВЫЙ поворотник, чтобы отъехать от остановки. Ваши действия?",
            "es": "Un autobús urbano en una parada activa el intermitente IZQUIERDO para incorporarse. ¿Qué debe hacer?",
            "fr": "Un bus urbain à un arrêt met son clignotant GAUCHE pour repartir. Que devez-vous faire ?",
        },
        [
            (True, {
                "en": "Allow the bus to pull out; slow down or wait if necessary.",
                "de": "Dem Linienbus das Abfahren ermöglichen und nötigenfalls warten.",
                "ru": "Уступить автобусу, при необходимости снизить скорость или остановиться.",
                "es": "Facilitar la salida del autobús, reduciendo la velocidad o esperando si hace falta.",
                "fr": "Laisser le bus s'insérer, en ralentissant ou en vous arrêtant si nécessaire.",
            }),
            (False, {
                "en": "Accelerate quickly to pass before the bus enters your lane.",
                "de": "Zügig beschleunigen, um noch vor dem Bus vorbeizukommen.",
                "ru": "Ускориться, чтобы успеть проскочить перед автобусом.",
                "es": "Acelerar rápido para pasar antes de que salga.",
                "fr": "Accélérer pour passer avant que le bus ne s'engage.",
            }),
            (False, {
                "en": "Keep driving; vehicles pulling out from the curb never have priority.",
                "de": "Weiterfahren; anfahrende Fahrzeuge haben niemals Vorrang.",
                "ru": "Ехать дальше — начинающий движение транспорт никогда не имеет преимущества.",
                "es": "Seguir circulando; quien se incorpora nunca tiene prioridad.",
                "fr": "Continuer ; un véhicule qui démarre n'a jamais la priorité.",
            }),
        ],
        {
            "en": "StVO § 20 Abs. 5 grants scheduled buses and marked school buses the right to pull out from marked stops—other drivers must yield and wait if needed.",
            "de": "Nach StVO § 20 Abs. 5 ist Linienbussen und gekennzeichneten Schulbussen das Abfahren von gekennzeichneten Haltestellen zu ermöglichen – nötigenfalls müssen Sie warten.",
            "ru": "StVO § 20 Abs. 5 обязывает водителей предоставлять рейсовым и школьным автобусам возможность отъехать от обозначенной остановки — вплоть до полной остановки.",
            "es": "StVO § 20 Abs. 5 obliga a facilitar la incorporación de autobuses de línea y escolares desde paradas señalizadas.",
            "fr": "Le StVO § 20 Abs. 5 impose de laisser repartir les bus de ligne et scolaires depuis les arrêts signalisés.",
        },
    ),
    q(
        114, "TRANSIT_PEDESTRIANS", "StVO § 26 Abs. 1 (Z. 350)", 5, "sign", "DE:350", "baunatal_markt",
        {
            "en": "A pedestrian clearly wants to cross at this pedestrian crossing (Zeichen 350 — Zebrastreifen). How must you act?",
            "de": "Ein Fußgänger möchte erkennbar diesen Fußgängerüberweg (Zeichen 350 — Zebrastreifen) überqueren. Wie verhalten Sie sich?",
            "ru": "Пешеход явно намерен перейти дорогу по этому пешеходному переходу (Zeichen 350 — зебра). Как нужно поступить?",
            "es": "Un peatón muestra claramente intención de cruzar este paso de cebra (Zeichen 350). ¿Cómo debe actuar?",
            "fr": "Un piéton manifeste clairement son intention de traverser ce passage piéton (Zeichen 350). Que devez-vous faire ?",
        },
        [
            (True, {
                "en": "Approach at moderate speed and stop if necessary so the pedestrian can cross safely.",
                "de": "Mit mäßiger Geschwindigkeit heranfahren und nötigenfalls warten, um das Überqueren sicher zu ermöglichen.",
                "ru": "Подъехать с умеренной скоростью и при необходимости остановиться, чтобы пропустить пешехода.",
                "es": "Aproximarse a velocidad moderada y detenerse si es necesario para dejar cruzar al peatón.",
                "fr": "Approcher à allure modérée et s'arrêter si nécessaire pour laisser traverser le piéton.",
            }),
            (True, {
                "en": "Never overtake another vehicle at a pedestrian crossing and never stop on top of the stripes in traffic jams.",
                "de": "Am Zebrastreifen nicht überholen und bei stockendem Verkehr nicht auf dem Überweg stehen bleiben.",
                "ru": "Не обгонять другие машины на «зебре» и не останавливаться на самой разметке в заторе.",
                "es": "No adelantar en el paso de cebra ni quedar detenido sobre las franjas en un atasco.",
                "fr": "Ne jamais dépasser sur un passage piéton ni s'y arrêter en cas de bouchon.",
            }),
            (False, {
                "en": "Only stop after the pedestrian has already stepped onto the road.",
                "de": "Erst anhalten, wenn der Fußgänger die Fahrbahn bereits betreten hat.",
                "ru": "Останавливаться только после того, как пешеход уже вышел на проезжую часть.",
                "es": "Detenerse solo cuando el peatón ya haya pisado la calzada.",
                "fr": "S'arrêter uniquement lorsque le piéton est déjà engagé sur la chaussée.",
            }),
        ],
        {
            "en": "StVO § 26 requires yielding as soon as a pedestrian clearly intends to cross, strictly bans overtaking at crossings, and prohibits blocking the crossing in congestion.",
            "de": "StVO § 26 verpflichtet schon bei erkennbarer Überquerungsabsicht zum Anhalten, verbietet das Überholen am Überweg und untersagt das Zufahren bei Stau.",
            "ru": "StVO § 26 обязывает пропустить пешехода при явном намерении перейти, запрещает обгон на «зебре» и остановку на самом переходе.",
            "es": "StVO § 26 exige ceder el paso ante la intención visible de cruzar y prohíbe adelantar o bloquear el paso.",
            "fr": "Le StVO § 26 impose de s'arrêter dès l'intention visible de traverser et interdit tout dépassement ou arrêt sur le passage.",
        },
    ),
    q(
        115, "TRANSIT_PEDESTRIANS", "StVO § 5 Abs. 7 & § 2 Abs. 3", 4, "scene3d", "tram_right", "tram_corridor",
        {
            "en": "A tram (KVG Line 5) is running along tracks in the middle of a two-way street. On which side must you generally overtake it?",
            "de": "Eine Straßenbahn (z. B. KVG Linie 5) fährt auf Gleisen in der Straßenmitte. Auf welcher Seite müssen Sie sie grundsätzlich überholen?",
            "ru": "Трамвай (например, KVG линия 5) движется по путям посередине двухсторонней улицы. С какой стороны его по общему правилу нужно обгонять?",
            "es": "Un tranvía (línea 5 KVG) circula por vías en el centro de la calle. ¿Por qué lado debe adelantarlo por norma general?",
            "fr": "Un tramway (ligne 5 KVG) roule sur des rails au centre de la chaussée. Par quel côté devez-vous en principe le dépasser ?",
        },
        [
            (True, {
                "en": "On the RIGHT side (StVO § 5 Abs. 7), except in one-way streets or when tracks lie on the far right.",
                "de": "RECHTS (StVO § 5 Abs. 7) – Ausnahmen gelten nur in Einbahnstraßen oder bei ganz rechts liegenden Gleisen.",
                "ru": "СПРАВА (StVO § 5 Abs. 7), за исключением односторонних улиц или случаев, когда пути проложены у правого края.",
                "es": "Por la DERECHA (StVO § 5 Abs. 7), salvo en calles de sentido único o vías pegadas al borde derecho.",
                "fr": "Par la DROITE (StVO § 5 Abs. 7), sauf en sens unique ou si les rails longent le bord droit.",
            }),
            (False, {
                "en": "Always on the left, just like overtaking any other car.",
                "de": "Immer links, genau wie beim Überholen eines PKW.",
                "ru": "Всегда слева, как при обгоне любого автомобиля.",
                "es": "Siempre por la izquierda, como a cualquier coche.",
                "fr": "Toujours par la gauche, comme une voiture.",
            }),
            (False, {
                "en": "Overtaking a moving tram is completely forbidden in Germany.",
                "de": "Das Überholen einer fahrenden Straßenbahn ist in Deutschland generell verboten.",
                "ru": "Обгон движущегося трамвая в Германии полностью запрещён.",
                "es": "Está totalmente prohibido adelantar a un tranvía en Alemania.",
                "fr": "Il est totalement interdit de dépasser un tramway en Allemagne.",
            }),
        ],
        {
            "en": "Under StVO § 5 Abs. 7, rail vehicles (trams) must be overtaken on the right unless tracks are far right or it is a one-way street. Watch closely for alighting passengers at stops!",
            "de": "Nach StVO § 5 Abs. 7 sind Schienenfahrzeuge rechts zu überholen (links nur in Einbahnstraßen oder bei ganz rechts liegenden Gleisen). An Haltestellen besonders auf Fahrgäste achten!",
            "ru": "По StVO § 5 Abs. 7 рельсовый транспорт (трамвай) обгоняют справа (слева — лишь на односторонней улице или если пути у правого края). На остановках уступайте выходящим пассажирам!",
            "es": "Según StVO § 5 Abs. 7, los tranvías se adelantan por la derecha (izquierda solo en sentido único o vías al borde derecho).",
            "fr": "Selon le StVO § 5 Abs. 7, les tramways se dépassent par la droite (à gauche uniquement en sens unique ou rails tout à droite).",
        },
    ),
    q(
        116, "INTERSECTIONS", "StVO § 9 Abs. 3", 5, "scene3d", "left_turn_bike", "baunatal_markt",
        {
            "en": "You are turning RIGHT at an intersection while a cyclist continues STRAIGHT on the red roadside cycleway (Radweg) next to you. Who goes first?",
            "de": "Sie möchten an einer Kreuzung RECHTS abbiegen, während neben Ihnen ein Radfahrer auf dem roten Radweg GERADEAUS fährt. Wer hat Vorrang?",
            "ru": "Вы поворачиваете НАПРАВО на перекрёстке, а рядом по красной велодорожке (Radweg) ПРЯМО едет велосипедист. У кого преимущество?",
            "es": "Va a girar a la DERECHA en un cruce mientras un ciclista sigue RECTO por el carril bici rojo contiguo. ¿Quién pasa primero?",
            "fr": "Vous tournez à DROITE à un carrefour tandis qu'un cycliste va TOUT DROIT sur la piste cyclable rouge à côté de vous. Qui passe en premier ?",
        },
        [
            (True, {
                "en": "The cyclist continuing straight—always perform a right shoulder check (Schulterblick) and wait!",
                "de": "Der geradeaus fahrende Radfahrer – unbedingt Schulterblick nach rechts machen und warten!",
                "ru": "Велосипедист, едущий прямо — обязательно посмотрите через правое плечо (Schulterblick) и пропустите его!",
                "es": "El ciclista que sigue recto: mire siempre por encima del hombro derecho (Schulterblick) y espere.",
                "fr": "Le cycliste qui va tout droit : faites toujours un contrôle d'angle mort à droite (Schulterblick) et attendez !",
            }),
            (False, {
                "en": "You, because motor vehicles have priority over bicycles on side cycleways.",
                "de": "Ich, weil Kraftfahrzeuge Vorrang vor Radfahrern auf Radwegen haben.",
                "ru": "Вы, так как автомобили имеют преимущество перед велосипедами на боковой дорожке.",
                "es": "Usted, porque los coches tienen prioridad sobre las bicicletas.",
                "fr": "Vous, car les véhicules motorisés ont priorité sur les vélos.",
            }),
            (False, {
                "en": "You, provided you activated your right blinker early enough.",
                "de": "Ich, sofern ich rechtzeitig rechts geblinkt habe.",
                "ru": "Вы, если заранее включили правый поворотник.",
                "es": "Usted, siempre que haya puesto el intermitente con antelación.",
                "fr": "Vous, à condition d'avoir mis le clignotant assez tôt.",
            }),
        ],
        {
            "en": "StVO § 9 Abs. 3: Turning drivers MUST yield to oncoming traffic, parallel cyclists continuing straight, and pedestrians crossing the target street. Missing the Schulterblick is one of the #1 TÜV exam failure reasons!",
            "de": "StVO § 9 Abs. 3: Beim Abbiegen haben geradeaus fahrende Radfahrer (auch auf Radwegen) und querende Fußgänger stets Vorrang. Der vergessene Schulterblick führt in der Prüfung sofort zum Nichtbestehen!",
            "ru": "StVO § 9 Abs. 3: при повороте водитель обязан уступить попутным велосипедистам, едущим прямо, и пешеходам. Пропущенный взгляд через плечо (Schulterblick) — частая причина провала экзамена!",
            "es": "StVO § 9 Abs. 3: al girar debe ceder siempre el paso a ciclistas que siguen recto y peatones. Olvidar el Schulterblick suspende el examen.",
            "fr": "StVO § 9 Abs. 3 : en tournant, les cyclistes allant tout droit et les piétons sont prioritaires. L'oubli du Schulterblick est éliminatoire à l'examen.",
        },
    ),
    q(
        117, "INTERSECTIONS", "StVO § 37 Abs. 2 (Grünpfeil)", 4, "scene3d", "gruenpfeil", "baunatal_markt",
        {
            "en": "A traffic light is RED, and there is a fixed green arrow metal plate (Grünpfeil) mounted next to the red light. How may you turn right?",
            "de": "Die Ampel zeigt ROT, daneben hängt ein festes Blechschild mit grünem Pfeil (Grünpfeil). Wie dürfen Sie rechts abbiegen?",
            "ru": "Светофор горит КРАСНЫМ, а рядом висит металлическая табличка с зелёной стрелкой (Grünpfeil). Как разрешено повернуть направо?",
            "es": "El semáforo está en ROJO y junto a él hay una placa fija con flecha verde (Grünpfeil). ¿Cómo puede girar a la derecha?",
            "fr": "Le feu est ROUGE avec une plaque fixe à flèche verte (Grünpfeil) à côté. Comment pouvez-vous tourner à droite ?",
        },
        [
            (True, {
                "en": "You MUST first come to a complete stop at the stop line, ensure zero danger to cross traffic/pedestrians, and only then turn right.",
                "de": "Sie MÜSSEN zuerst an der Haltlinie vollständig anhalten, jede Gefährdung von Querverkehr/Fußgängern ausschließen und dürfen erst dann abbiegen.",
                "ru": "Сначала ОБЯЗАТЕЛЬНО полностью остановиться у стоп-линии, убедиться в отсутствии помех транспорту и пешеходам, и только затем повернуть направо.",
                "es": "DEBE detenerse primero por completo en la línea de detención, comprobar que no hay peligro y luego girar a la derecha.",
                "fr": "Vous DEVEZ d'abord marquer un arrêt complet à la ligne d'arrêt, vérifier l'absence de danger, puis tourner à droite.",
            }),
            (False, {
                "en": "Turn right immediately without stopping because the arrow is green.",
                "de": "Sofort ohne anzuhalten rechts abbiegen, weil der Pfeil grün ist.",
                "ru": "Повернуть направо сразу без остановки, так как стрелка зелёная.",
                "es": "Girar a la derecha sin detenerse porque la flecha es verde.",
                "fr": "Tourner à droite sans s'arrêter puisque la flèche est verte.",
            }),
            (False, {
                "en": "You have priority over crossing pedestrians when using the Grünpfeil.",
                "de": "Bei Nutzung des Grünpfeils haben Sie Vorrang vor querenden Fußgängern.",
                "ru": "При повороте по табличке Grünpfeil у вас преимущество перед пешеходами.",
                "es": "Tiene prioridad sobre los peatones al usar la flecha verde fija.",
                "fr": "Vous avez priorité sur les piétons avec le Grünpfeil.",
            }),
        ],
        {
            "en": "Unlike an illuminated green arrow lamp, the metal Grünpfeil sign (StVO § 37 Abs. 2) works like a STOP sign: a complete stop at the stop line is strictly mandatory before turning right.",
            "de": "Anders als eine leuchtende grüne Pfeilampel wirkt das Blechschild Grünpfeil (§ 37 Abs. 2 StVO) wie ein STOP-Schild: Erst an der Haltlinie komplett anhalten, dann ohne Gefährdung abbiegen.",
            "ru": "В отличие от горящей зелёной секции светофора, табличка Grünpfeil (§ 37 Abs. 2 StVO) работает как знак STOP: сначала полная остановка у стоп-линии, затем поворот, уступив всем.",
            "es": "A diferencia de una flecha luminosa, la placa Grünpfeil funciona como un STOP: detención total obligatoria antes de girar.",
            "fr": "Contrairement à un feu fléché lumineux, la plaque Grünpfeil impose un arrêt complet avant de tourner à droite.",
        },
    ),
    q(
        118, "INTERSECTIONS", "StVO § 11 Abs. 2 (Rettungsgasse)", 5, "scene3d", "rettungsgasse", "autobahn_ramp",
        {
            "en": "Traffic slows to walking pace / comes to a halt on a 3-lane Autobahn. Where MUST you form the emergency corridor (Rettungsgasse)?",
            "de": "Auf einer dreispurigen Autobahn stockt der Verkehr auf Schrittgeschwindigkeit / Stillstand. Wo MUSS die Rettungsgasse gebildet werden?",
            "ru": "На 3-полосном автобане движение замедляется до шаговой скорости / образуется пробка. Где ОБЯЗАТЕЛЬНО формируется коридор спасения (Rettungsgasse)?",
            "es": "El tráfico se detiene en una autopista de 3 carriles. ¿Dónde DEBE formarse el pasillo de emergencia (Rettungsgasse)?",
            "fr": "La circulation s'arrête sur une autoroute à 3 voies. Où DEVEZ-VOUS former le couloir de secours (Rettungsgasse) ?",
        },
        [
            (True, {
                "en": "Between the FAR-LEFT lane and the lane immediately to its right (left lane moves left; middle & right lanes move right).",
                "de": "Zwischen dem ÄUSSERSTEN LINKEN Fahrstreifen und dem unmittelbar rechts daneben liegenden (links nach links, Mitte & rechts nach rechts).",
                "ru": "Между КРАЙНЕЙ ЛЕВОЙ полосой и соседней справа (левый ряд — влево, средний и правый ряды — вправо).",
                "es": "Entre el carril EXTREMO IZQUIERDO y el contiguo a su derecha (izquierdo a la izquierda; central y derecho a la derecha).",
                "fr": "Entre la voie LA PLUS À GAUCHE et celle juste à sa droite (voie gauche à gauche ; voies centrale et droite à droite).",
            }),
            (False, {
                "en": "Only once you hear sirens or see blue flashing lights in your mirror.",
                "de": "Erst sobald Sie Martinshorn hören oder Blaulicht im Spiegel sehen.",
                "ru": "Только когда услышите сирену или увидите мигалки в зеркале.",
                "es": "Solo cuando escuche sirenas o vea luces azules por el espejo.",
                "fr": "Uniquement lorsque vous entendez les sirènes ou voyez les gyrophares.",
            }),
            (False, {
                "en": "On the hard shoulder (Standstreifen) exclusively.",
                "de": "Ausschließlich auf dem Seitenstreifen (Standstreifen).",
                "ru": "Исключительно на правой технической обочине (Standstreifen).",
                "es": "Exclusivamente en el arcén derecho.",
                "fr": "Exclusivement sur la bande d'arrêt d'urgence.",
            }),
        ],
        {
            "en": "StVO § 11 Abs. 2: Form the Rettungsgasse IMMEDIATELY when traffic slows to walking pace on multi-lane roads—always between the leftmost lane and all lanes to its right!",
            "de": "StVO § 11 Abs. 2: Die Rettungsgasse muss SOFORT bei Schrittgeschwindigkeit/Stillstand gebildet werden – immer zwischen dem ganz linken Fahrstreifen und allen rechts daneben!",
            "ru": "StVO § 11 Abs. 2: коридор спасения формируется СРАЗУ при замедлении до шаговой скорости — всегда между крайней левой полосой и всеми полосами правее неё!",
            "es": "StVO § 11 Abs. 2: la Rettungsgasse se forma DE INMEDIATO al ralentizarse a paso de peatón, siempre entre el carril izquierdo y los demás.",
            "fr": "StVO § 11 Abs. 2 : le couloir de secours se forme DÈS le ralentissement au pas, toujours entre la voie la plus à gauche et toutes les autres.",
        },
    ),
    q(
        119, "WEATHER_NIGHT", "StVO § 17 Abs. 3 & § 3 Abs. 1", 4, "scene3d", "fog_50m", "bridge",
        {
            "en": "Dense fog reduces visibility to under 50 m (less than one Leitpfosten spacing). Which rules apply?",
            "de": "Dichter Nebel senkt die Sichtweite auf unter 50 m (weniger als ein Leitpfosten-Abstand). Welche Regeln gelten?",
            "ru": "Густой туман снизил видимость ниже 50 м (меньше шага между столбиками Leitpfosten). Какие правила действуют?",
            "es": "La niebla densa reduce la visibilidad a menos de 50 m. ¿Qué normas se aplican?",
            "fr": "Un brouillard dense réduit la visibilité à moins de 50 m. Quelles règles s'appliquent ?",
        },
        [
            (True, {
                "en": "You may drive at a MAXIMUM of 50 km/h (StVO § 3 Abs. 1).",
                "de": "Sie dürfen MAXIMAL 50 km/h fahren (StVO § 3 Abs. 1).",
                "ru": "Максимально допустимая скорость — НЕ ВЫШЕ 50 км/ч (StVO § 3 Abs. 1).",
                "es": "Puede circular como MÁXIMO a 50 km/h (StVO § 3 Abs. 1).",
                "fr": "Vous ne pouvez pas dépasser 50 km/h (StVO § 3 Abs. 1).",
            }),
            (True, {
                "en": "You are now permitted to switch on the rear fog light (Nebelschlussleuchte), and switch it off again once visibility exceeds 50 m.",
                "de": "Die Nebelschlussleuchte darf jetzt eingeschaltet werden – und muss bei Sicht über 50 m wieder ausgeschaltet werden.",
                "ru": "Теперь разрешено включить задний противотуманный фонарь (Nebelschlussleuchte) и нужно выключить его, когда видимость снова превысит 50 м.",
                "es": "Ahora puede encender la luz antiniebla trasera y apagarla en cuanto la visibilidad supere los 50 m.",
                "fr": "Vous pouvez allumer le feu de brouillard arrière et devez l'éteindre dès que la visibilité dépasse 50 m.",
            }),
            (False, {
                "en": "Switch on high beams (Fernlicht) to illuminate further into the fog.",
                "de": "Fernlicht einschalten, um weiter in den Nebel zu leuchten.",
                "ru": "Включить дальний свет (Fernlicht), чтобы видеть дальше в тумане.",
                "es": "Encender las luces largas para ver más lejos en la niebla.",
                "fr": "Allumer les feux de route pour mieux voir dans le brouillard.",
            }),
        ],
        {
            "en": "German '50-50 rule': under 50 m fog visibility -> max 50 km/h and rear fog light allowed (StVO § 17 Abs. 3). Never use high beams in fog due to self-blinding glare!",
            "de": "Merksatz „50–50“: Bei Nebel-Sichtweite unter 50 m gilt max. 50 km/h und die Nebelschlussleuchte darf an (§ 17 Abs. 3 StVO). Fernlicht blendet im Nebel selbst!",
            "ru": "Немецкое правило «50–50»: в тумане с видимостью < 50 м скорость не более 50 км/ч и разрешён задний противотуманный фонарь (§ 17 Abs. 3 StVO). Дальний свет в тумане слепит самого водителя!",
            "es": "Regla '50-50': con niebla y menos de 50 m de visibilidad, máximo 50 km/h y se permite la luz antiniebla trasera. Nunca luces largas.",
            "fr": "Règle « 50-50 » : sous 50 m de visibilité dans le brouillard, 50 km/h max et feu de brouillard arrière autorisé. Jamais de feux de route.",
        },
    ),
    q(
        120, "ECO_SAFETY", "StVO § 23 Abs. 1a & § 24c StVG", 4, "none", "", "",
        {
            "en": "Which rules regarding alcohol and mobile phones apply to novice drivers in the German probationary period (Probezeit) or under age 21?",
            "de": "Welche Vorschriften zu Alkohol und Mobiltelefon gelten für Fahranfänger in der Probezeit oder unter 21 Jahren?",
            "ru": "Какие правила по алкоголю и смартфону действуют для начинающих водителей в Германии на испытательном сроке (Probezeit) или младше 21 года?",
            "es": "¿Qué normas sobre alcohol y teléfono móvil rigen para conductores noveles en periodo de prueba (Probezeit) o menores de 21 años?",
            "fr": "Quelles règles sur l'alcool et le téléphone s'appliquent aux jeunes conducteurs en période probatoire (Probezeit) ou de moins de 21 ans ?",
        },
        [
            (True, {
                "en": "Strict 0.0‰ absolute alcohol ban (§ 24c StVG).",
                "de": "Striktes absolutes Alkoholverbot: 0,0 Promille (§ 24c StVG).",
                "ru": "Строгий абсолютный запрет алкоголя — 0,0 промилле (§ 24c StVG).",
                "es": "Prohibición absoluta de alcohol: 0,0‰ (§ 24c StVG).",
                "fr": "Interdiction absolue d'alcool : 0,0 g/l (§ 24c StVG).",
            }),
            (True, {
                "en": "Picking up or holding a mobile phone while the engine is running is prohibited (even at a red light unless the engine is completely switched off).",
                "de": "Aufnehmen oder Halten eines Handys bei laufendem Motor ist verboten (auch an roten Ampeln, solange der Motor nicht vollständig aus ist).",
                "ru": "Брать в руки или держать телефон при работающем двигателе запрещено (даже на красном светофоре, если двигатель не заглушён полностью).",
                "es": "Está prohibido sujetar el teléfono con el motor en marcha (incluso en un semáforo en rojo si el motor no está completamente apagado).",
                "fr": "Tenir un téléphone moteur allumé est interdit (même au feu rouge tant que le moteur n'est pas totalement coupé).",
            }),
            (False, {
                "en": "Up to 0.5‰ is permitted during the probationary period as long as you drive carefully.",
                "de": "Bis zu 0,5 Promille sind in der Probezeit erlaubt, solange man vorsichtig fährt.",
                "ru": "На испытательном сроке допускается до 0,5 промилле при аккуратной езде.",
                "es": "Se permite hasta 0,5‰ en periodo de prueba si conduce con cuidado.",
                "fr": "Jusqu'à 0,5‰ est toléré en période probatoire si l'on conduit prudemment.",
            }),
        ],
        {
            "en": "Under § 24c StVG, novice drivers (<21 or in 2-year Probezeit) face a strict 0.0‰ limit. Under StVO § 23 Abs. 1a, holding a phone is forbidden unless the vehicle is parked and the engine is fully off.",
            "de": "Nach § 24c StVG gilt in der Probezeit und unter 21 Jahren strikt 0,0‰. Nach § 23 Abs. 1a StVO darf das Handy nur bei stehendem Fahrzeug mit vollständig ausgeschaltetem Motor gehalten werden.",
            "ru": "По § 24c StVG в Probezeit и до 21 года действует строгий лимит 0,0‰. По § 23 Abs. 1a StVO держать телефон можно только при остановке с полностью выключенным двигателем.",
            "es": "Según § 24c StVG rige 0,0‰ en Probezeit y menores de 21 años; § 23 Abs. 1a prohíbe sujetar el móvil salvo con el motor apagado.",
            "fr": "Selon § 24c StVG, la limite est 0,0‰ en Probezeit et sous 21 ans ; § 23 Abs. 1a interdit le téléphone en main sauf moteur coupé.",
        },
    ),
]

# ---------------- 16 Additional Category B Questions (bringing DE/B pack to 36 -> 30-Q TÜV Exam!) ----------------

ZUSATZ_B: list[dict] = [
    q(
        201, "RIGHT_OF_WAY", "StVO § 10", 5, "scene3d", "lowered_curb", "baunatal_markt",
        {
            "en": "You exit a driveway across a lowered granite curb (abgesenkter Bordstein) onto a street. A car approaches from your left. Who has right of way?",
            "de": "Sie fahren über einen abgesenkten Bordstein auf die Fahrbahn ein. Von links nähert sich ein PKW. Wer hat Vorfahrt?",
            "ru": "Вы выезжаете со двора через заниженный бордюр (abgesenkter Bordstein) на улицу. Слева приближается автомобиль. У кого преимущество?",
            "es": "Sale de un garaje cruzando un bordillo rebajado (abgesenkter Bordstein). Viene un coche por la izquierda. ¿Quién tiene prioridad?",
            "fr": "Vous sortez d'une propriété en franchissant un trottoir abaissé (abgesenkter Bordstein). Une voiture arrive de gauche. Qui a la priorité ?",
        },
        [
            (True, {
                "en": "The car on the street—crossing a lowered curb NEVER grants right-before-left priority!",
                "de": "Der PKW auf der Straße – über einen abgesenkten Bordstein gilt NIEMALS „Rechts vor Links“!",
                "ru": "Автомобиль на улице — при выезде через заниженный бордюр правило правой руки НИКОГДА не действует!",
                "es": "El coche de la calle: cruzar un bordillo rebajado NUNCA otorga prioridad a la derecha.",
                "fr": "La voiture sur la rue : franchir un trottoir abaissé ne donne JAMAIS la priorité à droite !",
            }),
            (False, {
                "en": "You, because you are coming from the other driver's right.",
                "de": "Ich, weil ich für den anderen von rechts komme.",
                "ru": "Вы, потому что находитесь справа от него.",
                "es": "Usted, porque aparece por su derecha.",
                "fr": "Vous, car vous venez de sa droite.",
            }),
        ],
        {
            "en": "StVO § 10: Anyone entering the road from a property, pedestrian zone, living street, or over a lowered curb must yield to ALL traffic without exception.",
            "de": "StVO § 10: Wer aus einem Grundstück, einem verkehrsberuhigten Bereich oder über einen abgesenkten Bordstein einfährt, muss jegliche Gefährdung ausschließen und hat immer Wartepflicht.",
            "ru": "StVO § 10: выезжающий с прилегающей территории, из жилой зоны или через заниженный бордюр обязан уступить дорогу ВСЕМ участникам движения.",
            "es": "StVO § 10: al incorporarse desde una propiedad o sobre un bordillo rebajado siempre debe ceder el paso a todo el tráfico.",
            "fr": "StVO § 10 : en sortant d'une propriété ou par un trottoir abaissé, vous devez céder le passage à toute la circulation.",
        },
    ),
    q(
        202, "RIGHT_OF_WAY", "StVO § 8 & Zusatzzeichen 1002", 5, "scene3d", "bending_priority", "baunatal_markt",
        {
            "en": "You follow a BENDING priority road (abknickende Vorfahrtstraße) curving to the RIGHT. What must you do?",
            "de": "Sie folgen einer nach RECHTS abknickenden Vorfahrtstraße. Was müssen Sie beachten?",
            "ru": "Вы продолжаете движение по главной дороге, которая МЕНЯЕТ НАПРАВЛЕНИЕ НАПРАВО (abknickende Vorfahrtstraße). Ваши обязанности?",
            "es": "Sigue una vía prioritaria que gira hacia la DERECHA (abknickende Vorfahrtstraße). ¿Qué debe hacer?",
            "fr": "Vous suivez une route prioritaire qui tourne vers la DROITE (abknickende Vorfahrtstraße). Que devez-vous faire ?",
        },
        [
            (True, {
                "en": "Signal RIGHT before following the bending priority road.",
                "de": "Rechts blinken, um dem Verlauf der abknickenden Vorfahrtstraße zu folgen.",
                "ru": "Включить ПРАВЫЙ поворотник, следуя по изгибу главной дороги.",
                "es": "Activar el intermitente derecho al seguir el giro de la vía prioritaria.",
                "fr": "Mettre votre clignotant droit pour suivre la route prioritaire.",
            }),
            (True, {
                "en": "Yield to pedestrians crossing the street you are turning into.",
                "de": "Auf Fußgänger achten und sie queren lassen, die die Straße überqueren, in die Sie einbiegen.",
                "ru": "Пропустить пешеходов, переходящих улицу, на которую вы поворачиваете.",
                "es": "Ceder el paso a los peatones que cruzan la calle hacia la que gira.",
                "fr": "Laisser passer les piétons qui traversent la rue dans laquelle vous tournez.",
            }),
            (False, {
                "en": "Do not blink because you are staying on the priority road.",
                "de": "Nicht blinken, weil man auf der Vorfahrtstraße bleibt.",
                "ru": "Не включать поворотник, так как вы остаётесь на главной дороге.",
                "es": "No usar intermitente porque continúa por la vía prioritaria.",
                "fr": "Ne pas clignoter puisque vous restez sur la route prioritaire.",
            }),
        ],
        {
            "en": "When following a bending priority road (Zusatzzeichen 1002), German law ALWAYS requires signaling in the bend direction AND yielding to pedestrians crossing that arm!",
            "de": "Wer einer abknickenden Vorfahrtstraße folgt, MUSS blinken und auf querende Fußgänger Rücksicht nehmen! Wer geradeaus die Vorfahrtstraße verlässt, blinkt nicht.",
            "ru": "При движении по направлению изгибающейся главной дороги в Германии ОБЯЗАТЕЛЬНО включать поворотник и пропускать пешеходов на пересекаемом выезде.",
            "es": "Al seguir una vía prioritaria curva en Alemania SIEMPRE debe usar el intermitente y respetar a los peatones que cruzan.",
            "fr": "Sur une route prioritaire qui tourne, le clignotant est OBLIGATOIRE ainsi que la priorité aux piétons traversant la rue.",
        },
    ),
    q(
        203, "SIGNS", "Anlage 2 StVO (Z. 220)", 3, "sign", "DE:220", "baunatal_markt",
        {
            "en": "You enter a one-way street (Zeichen 220 — Einbahnstraße). Which actions are ALLOWED?",
            "de": "Sie fahren in eine Einbahnstraße (Zeichen 220) ein. Was ist hier ERLAUBT?",
            "ru": "Вы въезжаете на улицу с односторонним движением (Zeichen 220 — Einbahnstraße). Что здесь РАЗРЕШЕНО?",
            "es": "Entra en una calle de sentido único (Zeichen 220). ¿Qué acciones están PERMITIDAS?",
            "fr": "Vous entrez dans une rue à sens unique (Zeichen 220). Quelles manœuvres sont AUTORISÉES ?",
        },
        [
            (True, {
                "en": "Parking on the LEFT side of the street as well as the right (unless otherwise banned).",
                "de": "Auch am LINKEN Fahrbahnrand parken (sofern kein Halt-/Parkverbot gilt).",
                "ru": "Парковаться также у ЛЕВОГО края проезжей части (если нет запрещающих знаков).",
                "es": "Estacionar también en el lado IZQUIERDO si no está prohibido.",
                "fr": "Stationner également du côté GAUCHE (sauf interdiction).",
            }),
            (True, {
                "en": "Positioning on the far left of the road when preparing to turn left at the end.",
                "de": "Zum Linksabbiegen ganz links einordnen.",
                "ru": "Занимать крайнее левое положение для поворота налево.",
                "es": "Situarse en el extremo izquierdo para girar a la izquierda.",
                "fr": "Se placer tout à gauche pour tourner à gauche.",
            }),
            (False, {
                "en": "Making a U-turn if you missed a parking space.",
                "de": "Wenden, wenn man eine Parklücke verpasst hat.",
                "ru": "Развернуться, если пропустили парковочное место.",
                "es": "Dar media vuelta si se pasó una plaza de aparcamiento.",
                "fr": "Faire demi-tour si vous avez raté une place.",
            }),
        ],
        {
            "en": "In a one-way street (StVO § 12 Abs. 4 & § 9 Abs. 1), parking on the left and positioning far left to turn left are allowed. U-turns and reversing against the direction (except straight into a parking spot) are forbidden.",
            "de": "In Einbahnstraßen ist das Parken auch links und das ganz linke Einordnen zum Linksabbiegen erlaubt. Wenden ist verboten!",
            "ru": "На односторонней улице разрешена парковка слева и крайнее левое положение для левого поворота. Разворот запрещён!",
            "es": "En calles de sentido único se permite aparcar a la izquierda y colocarse a la izquierda para girar; está prohibido dar la vuelta.",
            "fr": "Dans un sens unique, on peut stationner à gauche et se serrer à gauche pour tourner ; le demi-tour est interdit.",
        },
    ),
    q(
        204, "SIGNS", "Anlage 2 StVO (Z. 274-70)", 3, "sign", "DE:274-70", "bridge",
        {
            "en": "You see a 70 km/h speed limit sign (Zeichen 274-70) on a rural road (Landstraße). Until where does it apply?",
            "de": "Auf einer Landstraße steht Zeichen 274-70 (70 km/h). Bis wohin gilt diese Begrenzung?",
            "ru": "На загородной дороге установлен знак 70 км/ч (Zeichen 274-70). До какого места действует ограничение?",
            "es": "Ve una señal de límite de 70 km/h (Zeichen 274-70) en carretera. ¿Hasta dónde rige?",
            "fr": "Vous voyez un panneau 70 km/h (Zeichen 274-70) sur route. Jusqu'où s'applique-t-il ?",
        },
        [
            (True, {
                "en": "Until an end-of-limit sign, a different speed sign, or a town entry/exit sign (if posted without a danger sign).",
                "de": "Bis zu einem Aufhebungszeichen, einem anderen Tempolimit oder einer Ortstafel (ohne Gefahrzeichen).",
                "ru": "До знака отмены ограничения, другого знака скорости или знака населённого пункта (если нет таблички опасного участка).",
                "es": "Hasta una señal de fin de límite, otro límite o señal de poblado.",
                "fr": "Jusqu'au panneau de fin de limitation, une autre limite ou un panneau d'agglomération.",
            }),
            (False, {
                "en": "It ends automatically 200 m after the sign.",
                "de": "Sie endet automatisch 200 m nach dem Schild.",
                "ru": "Ограничение автоматически заканчивается через 200 м.",
                "es": "Termina automáticamente 200 m después de la señal.",
                "fr": "Elle se termine automatiquement 200 m après le panneau.",
            }),
            (False, {
                "en": "It applies only in wet weather.",
                "de": "Sie gilt nur bei Nässe.",
                "ru": "Оно действует только в мокрую погоду.",
                "es": "Solo rige con calzada mojada.",
                "fr": "Elle ne s'applique que par temps humide.",
            }),
        ],
        {
            "en": "A standalone speed limit sign applies until cancelled by an end-of-restriction sign, superseded by another limit, or ended by a town sign. (If combined with a danger sign, it ends right after the indicated hazard.)",
            "de": "Ein einzelnes Tempolimit gilt bis zur Aufhebung, einem neuen Tempolimit oder der Ortstafel. Nur in Kombination mit einem Gefahrzeichen endet es direkt nach der Gefahrenstelle.",
            "ru": "Отдельный знак скорости действует до знака отмены, нового лимита или въезда/выезда из города (в паре с предупреждающим знаком — до конца опасного участка).",
            "es": "Un límite de velocidad aislado rige hasta su anulación, nueva señal o entrada/salida de poblado.",
            "fr": "Une limitation isolée reste valable jusqu'à sa levée, une nouvelle limite ou un panneau d'agglomération.",
        },
    ),
    q(
        205, "SPEED_DISTANCE", "StVO § 3 Abs. 3 Nr. 2c", 3, "none", "", "bridge",
        {
            "en": "What is the general maximum speed limit for a passenger car (Class B, ≤ 3.5 t) outside built-up areas on a regular two-lane rural road?",
            "de": "Wie hoch ist die allgemeine Höchstgeschwindigkeit für einen PKW (Klasse B, bis 3,5 t) außerorts auf einer normalen Landstraße?",
            "ru": "Какова общая максимальная скорость для легкового автомобиля (категория B, ≤ 3,5 т) вне населённых пунктов на обычной загородной дороге?",
            "es": "¿Cuál es la velocidad máxima general para un turismo (clase B, ≤ 3,5 t) en carretera convencional fuera de poblado?",
            "fr": "Quelle est la vitesse maximale générale pour une voiture (catégorie B, ≤ 3,5 t) sur route hors agglomération ?",
        },
        [
            (True, {
                "en": "100 km/h.",
                "de": "100 km/h.",
                "ru": "100 км/ч.",
                "es": "100 km/h.",
                "fr": "100 km/h.",
            }),
            (False, {
                "en": "80 km/h.",
                "de": "80 km/h.",
                "ru": "80 км/ч.",
                "es": "80 km/h.",
                "fr": "80 km/h.",
            }),
            (False, {
                "en": "130 km/h.",
                "de": "130 km/h.",
                "ru": "130 км/ч.",
                "es": "130 km/h.",
                "fr": "130 km/h.",
            }),
        ],
        {
            "en": "Under StVO § 3 Abs. 3 Nr. 2c, passenger cars up to 3.5 t may travel at up to 100 km/h on normal rural roads outside towns unless signs specify lower limits.",
            "de": "Nach StVO § 3 Abs. 3 Nr. 2c gilt für PKW bis 3,5 t außerorts auf normalen Landstraßen maximal 100 km/h.",
            "ru": "По StVO § 3 Abs. 3 Nr. 2c для легковых автомобилей до 3,5 т на обычных загородных дорогах установлен общий предел 100 км/ч.",
            "es": "Según StVO § 3 Abs. 3 Nr. 2c, los turismos hasta 3,5 t pueden circular hasta 100 km/h en carreteras convencionales.",
            "fr": "Selon le StVO § 3 Abs. 3 Nr. 2c, les voitures jusqu'à 3,5 t sont limitées à 100 km/h sur route hors agglomération.",
        },
    ),
    q(
        206, "SPEED_DISTANCE", "Autobahn-Richtgeschwindigkeits-V", 3, "none", "", "autobahn_ramp",
        {
            "en": "What is the recommended advisory speed (Richtgeschwindigkeit) for cars on German Autobahnen without a posted speed limit?",
            "de": "Wie hoch ist die Richtgeschwindigkeit für PKW auf deutschen Autobahnen ohne ausgeschildertes Tempolimit?",
            "ru": "Какова рекомендованная скорость (Richtgeschwindigkeit) для легковых авто на немецких автобанах без знаков ограничения?",
            "es": "¿Cuál es la velocidad recomendada (Richtgeschwindigkeit) para turismos en autopistas alemanas sin límite señalizado?",
            "fr": "Quelle est la vitesse conseillée (Richtgeschwindigkeit) pour les voitures sur autoroute allemande sans limitation ?",
        },
        [
            (True, {
                "en": "130 km/h (exceeding it can lead to partial liability in an accident even if not at fault).",
                "de": "130 km/h (bei Überschreitung droht im Unfallfall eine Mithaftung aus Betriebsgefahr).",
                "ru": "130 км/ч (превышение может повлечь частичную вину при ДТП даже без нарушения других правил).",
                "es": "130 km/h (superarla puede implicar corresponsabilidad en caso de accidente).",
                "fr": "130 km/h (la dépasser peut entraîner une part de responsabilité en cas d'accident).",
            }),
            (False, {
                "en": "100 km/h.",
                "de": "100 km/h.",
                "ru": "100 км/ч.",
                "es": "100 km/h.",
                "fr": "100 km/h.",
            }),
            (False, {
                "en": "160 km/h.",
                "de": "160 km/h.",
                "ru": "160 км/ч.",
                "es": "160 km/h.",
                "fr": "160 km/h.",
            }),
        ],
        {
            "en": "Germany's Autobahn advisory speed for vehicles ≤ 3.5 t is 130 km/h. Driving faster significantly increases stopping distance and may create shared civil liability.",
            "de": "Die Autobahn-Richtgeschwindigkeit beträgt 130 km/h. Schnelleres Fahren verlängert den Anhalteweg drastisch und kann bei Unfällen zur Mithaftung führen.",
            "ru": "Рекомендованная скорость на автобанах Германии — 130 км/ч. Более быстрая езда резко увеличивает тормозной путь и риск солидарной ответственности при ДТП.",
            "es": "La velocidad recomendada en Autobahn es de 130 km/h; superarla eleva drásticamente la distancia de detención y el riesgo legal.",
            "fr": "La vitesse conseillée sur Autobahn est de 130 km/h ; rouler plus vite allonge fortement la distance d'arrêt.",
        },
    ),
    q(
        207, "SPEED_DISTANCE", "Faustformel Gefahrenbremsung", 4, "scene3d", "stopping_50", "baunatal_markt",
        {
            "en": "At 100 km/h on dry asphalt, how long is your EMERGENCY braking distance (Gefahrenbremsung, braking part only, without reaction distance)?",
            "de": "Wie lang ist bei 100 km/h auf trockenem Asphalt der reine Bremsweg bei einer GEFAHRENBREMSUNG (ohne Reaktionsweg)?",
            "ru": "Чему равен чистый тормозной путь (без пути реакции) при ЭКСТРЕННОМ торможении (Gefahrenbremsung) со 100 км/ч на сухом асфальте?",
            "es": "A 100 km/h en asfalto seco, ¿cuál es solo la distancia de FRENADO DE EMERGENCIA (sin reacción)?",
            "fr": "À 100 km/h sur asphalte sec, quelle est la distance de FREINAGE D'URGENCE seule (sans temps de réaction) ?",
        },
        [
            (True, {
                "en": "50 m: (100/10)² ÷ 2 = 100 ÷ 2 = 50 m (plus 30 m reaction -> 80 m total stopping distance).",
                "de": "50 m: (100/10)² ÷ 2 = 100 ÷ 2 = 50 m (zzgl. 30 m Reaktionsweg = 80 m Anhalteweg).",
                "ru": "50 м: (100/10)² ÷ 2 = 50 м (плюс 30 м реакции = 80 м полный остановочный путь).",
                "es": "50 m: (100/10)² ÷ 2 = 50 m (más 30 m de reacción = 80 m totales).",
                "fr": "50 m : (100/10)² ÷ 2 = 50 m (plus 30 m de réaction = 80 m au total).",
            }),
            (False, {
                "en": "25 m.",
                "de": "25 m.",
                "ru": "25 м.",
                "es": "25 m.",
                "fr": "25 m.",
            }),
            (False, {
                "en": "100 m.",
                "de": "100 m.",
                "ru": "100 м.",
                "es": "100 m.",
                "fr": "100 m.",
            }),
        ],
        {
            "en": "Normal braking at 100 km/h is (100/10)² = 100 m; during full emergency braking (Gefahrenbremsung) it halves to 50 m. Doubling speed quadruples braking distance!",
            "de": "Normaler Bremsweg bei 100 km/h: (100/10)² = 100 m; bei Gefahrenbremsung die Hälfte = 50 m. Doppelte Geschwindigkeit bedeutet vierfachen Bremsweg!",
            "ru": "Обычный тормозной путь со 100 км/ч: (100/10)² = 100 м; при экстренном торможении — вдвое короче (50 м). Удвоение скорости учетверяет тормозной путь!",
            "es": "Frenado normal a 100 km/h = 100 m; en frenada de emergencia se reduce a la mitad: 50 m.",
            "fr": "Freinage normal à 100 km/h = 100 m ; en freinage d'urgence, la moitié soit 50 m.",
        },
    ),
    q(
        208, "INTERSECTIONS", "StVO § 7 Abs. 4 (Reißverschluss)", 4, "scene3d", "zipper_merge", "autobahn_ramp",
        {
            "en": "On a two-lane urban arterial, the left lane ends due to roadworks (Baustelle). Where and how should merging happen?",
            "de": "Auf einer zweispurigen Straße endet der linke Fahrstreifen wegen einer Baustelle. Wo und wie soll eingefädelt werden?",
            "ru": "На двухполосной городской магистрали левая полоса заканчивается из-за ремонта дороги (Baustelle). Где и как нужно перестраиваться?",
            "es": "En una vía de dos carriles el carril izquierdo termina por obras. ¿Dónde y cómo debe incorporarse?",
            "fr": "Sur une voie à deux bandes, la voie de gauche se termine pour cause de travaux. Où et comment s'insérer ?",
        },
        [
            (True, {
                "en": "Drive all the way to the bottleneck and merge alternately one-by-one (Reißverschlussverfahren / zipper merge).",
                "de": "Bis unmittelbar vor die Engstelle vorfahren und dort abwechselnd einfädeln (Reißverschlussverfahren).",
                "ru": "Доехать вплоть до самого сужения и там поочерёдно перестраиваться по принципу «молнии» (Reißverschlussverfahren).",
                "es": "Avanzar hasta el estrechamiento e intercalarse de uno en uno (método cremallera).",
                "fr": "Avancer jusqu'au rétrécissement puis s'insérer en alternance un par un (fermeture éclair).",
            }),
            (False, {
                "en": "Merge 300 m early and leave the ending lane empty.",
                "de": "Schon 300 m vorher wechseln und die endende Spur leer lassen.",
                "ru": "Перестроиться за 300 м заранее, оставив левую полосу пустой.",
                "es": "Cambiarse 300 m antes dejando vacío el carril que termina.",
                "fr": "Se rabattre 300 m trop tôt en laissant la voie vide.",
            }),
            (False, {
                "en": "Vehicles in the continuing lane never have to let anyone merge.",
                "de": "Fahrzeuge auf der durchgehenden Spur müssen niemanden einfädeln lassen.",
                "ru": "Машины в продолжающейся полосе не обязаны никого пропускать.",
                "es": "Los coches del carril continuo nunca tienen que ceder paso.",
                "fr": "Les véhicules sur la voie continue ne sont pas tenus de laisser passer.",
            }),
        ],
        {
            "en": "StVO § 7 Abs. 4 mandates the zipper merge RIGHT AT the lane closure so both lanes stay fully utilized and queues don't block earlier intersections.",
            "de": "StVO § 7 Abs. 4 schreibt das Reißverschlussverfahren unmittelbar vor dem Hindernis vor – frühes Einscheren verschärft den Stau unnötig!",
            "ru": "StVO § 7 Abs. 4 предписывает перестроение «молнией» непосредственно перед сужением, чтобы обе полосы использовались полностью.",
            "es": "StVO § 7 Abs. 4 obliga al método cremallera justo antes del estrechamiento para evitar retenciones innecesarias.",
            "fr": "Le StVO § 7 Abs. 4 impose l'insertion en fermeture éclair juste devant le rétrécissement.",
        },
    ),
    q(
        209, "INTERSECTIONS", "StVO § 37 Abs. 2 (Gelb)", 4, "none", "", "baunatal_markt",
        {
            "en": "A green traffic light switches to YELLOW while you can still brake comfortably and safely before the stop line. What must you do?",
            "de": "Die Ampel springt von GRÜN auf GELB, und Sie können noch sicher und ohne Vollbremsung vor der Haltlinie anhalten. Wie müssen Sie handeln?",
            "ru": "Зелёный сигнал светофора переключился на ЖЁЛТЫЙ, и вы ещё можете спокойно и безопасно остановиться перед стоп-линией. Ваши действия?",
            "es": "El semáforo cambia de VERDE a ÁMBAR y aún puede frenar de forma segura antes de la línea. ¿Qué debe hacer?",
            "fr": "Le feu passe du VERT à l'ORANGE et vous pouvez encore vous arrêter sans danger avant la ligne. Que devez-vous faire ?",
        },
        [
            (True, {
                "en": "Wait before the intersection—yellow means 'Await the next signal' (stop if safely possible).",
                "de": "Vor der Kreuzung auf das nächste Zeichen warten (anhalten, wenn gefahrlos möglich).",
                "ru": "Остановиться перед перекрёстком — жёлтый сигнал предписывает ожидать следующего сигнала (остановиться, если это безопасно).",
                "es": "Detenerse antes del cruce: el ámbar ordena esperar la siguiente señal si puede frenar con seguridad.",
                "fr": "Vous arrêter avant le carrefour : l'orange ordonne d'attendre le signal suivant dès que l'arrêt est sûr.",
            }),
            (False, {
                "en": "Floor the accelerator to cross before red appears.",
                "de": "Kräftig Gas geben, um noch vor Rot durchzukommen.",
                "ru": "Резко нажать на газ, чтобы проскочить до красного.",
                "es": "Acelerar a fondo para pasar antes del rojo.",
                "fr": "Accélérer fort pour passer avant le rouge.",
            }),
        ],
        {
            "en": "StVO § 37 Abs. 2: Yellow orders 'Vor der Kreuzung auf das nächste Zeichen warten'. You may proceed on yellow ONLY if stopping safely is no longer possible.",
            "de": "StVO § 37 Abs. 2: Gelb ordnet an „Vor der Kreuzung auf das nächste Zeichen warten“. Weiterfahren darf nur, wer nicht mehr gefahrlos anhalten kann.",
            "ru": "StVO § 37 Abs. 2: жёлтый означает «ждать следующего сигнала перед перекрёстком». Проезд допустим, только если безопасная остановка уже невозможна.",
            "es": "StVO § 37 Abs. 2: el ámbar obliga a detenerse siempre que pueda hacerse sin peligro.",
            "fr": "StVO § 37 Abs. 2 : le feu orange impose l'arrêt sauf si freiner en sécurité n'est plus possible.",
        },
    ),
    q(
        210, "INTERSECTIONS", "StVO § 9 Abs. 3 (Linksabbiegen)", 5, "scene3d", "left_turn_oncoming", "baunatal_markt",
        {
            "en": "At a green light (without a green arrow), you want to turn LEFT. An oncoming car drives STRAIGHT ahead. Who has priority?",
            "de": "Bei grüner Vollampel (ohne Grünpfeil) wollen Sie LINKS abbiegen. Ein entgegenkommender PKW fährt GERADEAUS. Wer darf zuerst fahren?",
            "ru": "На обычный зелёный сигнал светофора (без стрелки) вы поворачиваете НАЛЕВО. Навстречу ПРЯМО едет автомобиль. Кто едет первым?",
            "es": "Con semáforo verde normal (sin flecha) quiere girar a la IZQUIERDA y un coche de frente sigue RECTO. ¿Quién pasa primero?",
            "fr": "Au feu vert plein (sans flèche), vous tournez à GAUCHE tandis qu'une voiture en face va TOUT DROIT. Qui passe en premier ?",
        },
        [
            (True, {
                "en": "The oncoming car driving straight ahead—wait in the intersection until oncoming traffic clears.",
                "de": "Der geradeaus fahrende Gegenverkehr – in die Kreuzung einfahren und den Gegenverkehr durchlassen.",
                "ru": "Встречный автомобиль, едущий прямо — выезжайте на перекрёсток и пропустите встречный поток.",
                "es": "El coche que viene de frente recto: espere en el cruce hasta que despeje el sentido contrario.",
                "fr": "La voiture venant d'en face tout droit : attendez au milieu du carrefour qu'elle soit passée.",
            }),
            (False, {
                "en": "You, because you entered the intersection first.",
                "de": "Ich, weil ich zuerst in die Kreuzung eingefahren bin.",
                "ru": "Вы, потому что первыми выехали на перекрёсток.",
                "es": "Usted, por haber entrado primero al cruce.",
                "fr": "Vous, car vous êtes entré le premier dans le carrefour.",
            }),
        ],
        {
            "en": "StVO § 9 Abs. 3: When turning left, you must ALWAYS let oncoming straight traffic (and oncoming right-turners) pass first!",
            "de": "StVO § 9 Abs. 3: Wer links abbiegen will, muss entgegenkommende Fahrzeuge durchfahren lassen!",
            "ru": "StVO § 9 Abs. 3: поворачивающий налево всегда обязан пропустить встречный транспорт, движущийся прямо или поворачивающий направо!",
            "es": "StVO § 9 Abs. 3: al girar a la izquierda siempre debe ceder el paso al tráfico que viene de frente.",
            "fr": "StVO § 9 Abs. 3 : en tournant à gauche, vous devez toujours laisser passer les véhicules venant en sens inverse.",
        },
    ),
    q(
        211, "TRANSIT_PEDESTRIANS", "StVO § 3 Abs. 2a (Kinder)", 5, "none", "", "zone30_rvl",
        {
            "en": "Small children are playing with a ball on the sidewalk right next to the road. How must you react?",
            "de": "Kleine Kinder spielen mit einem Ball auf dem Gehweg dicht neben der Fahrbahn. Wie müssen Sie reagieren?",
            "ru": "Маленькие дети играют с мячом на тротуаре вплотную к проезжей части. Как вы должны реагировать?",
            "es": "Unos niños pequeños juegan con una pelota en la acera junto a la calzada. ¿Cómo debe reaccionar?",
            "fr": "De jeunes enfants jouent au ballon sur le trottoir tout près de la chaussée. Comment réagir ?",
        },
        [
            (True, {
                "en": "Reduce speed significantly and be ready to brake immediately (Bremsbereitschaft)—children may suddenly run into the street.",
                "de": "Geschwindigkeit deutlich vermindern und bremsbereit sein – Kinder können plötzlich auf die Fahrbahn laufen.",
                "ru": "Заметно снизить скорость и держать ногу наготове у тормоза — дети могут внезапно выбежать за мячом на дорогу.",
                "es": "Reducir notablemente la velocidad y prepararse para frenar: los niños pueden cruzar de repente.",
                "fr": "Ralentir nettement et se tenir prêt à freiner : un enfant peut surgir brusquement sur la route.",
            }),
            (False, {
                "en": "Continue at 50 km/h because children are still on the sidewalk.",
                "de": "Mit 50 km/h weiterfahren, da die Kinder noch auf dem Gehweg sind.",
                "ru": "Продолжать ехать 50 км/ч, пока дети находятся на тротуаре.",
                "es": "Seguir a 50 km/h porque aún están en la acera.",
                "fr": "Continuer à 50 km/h tant qu'ils restent sur le trottoir.",
            }),
        ],
        {
            "en": "StVO § 3 Abs. 2a imposes an elevated duty of care toward children, elderly, and disabled pedestrians: slow down and stay ready to brake so any danger is ruled out.",
            "de": "StVO § 3 Abs. 2a verlangt gegenüber Kindern, Hilfsbedürftigen und älteren Menschen besondere Vorsicht durch Verminderung der Geschwindigkeit und Bremsbereitschaft.",
            "ru": "StVO § 3 Abs. 2a требует особой осторожности рядом с детьми, пожилыми и людьми с ограниченными возможностями — снизьте скорость и будьте готовы к торможению.",
            "es": "StVO § 3 Abs. 2a exige máxima precaución ante niños y mayores: reduzca la velocidad y esté listo para frenar.",
            "fr": "Le StVO § 3 Abs. 2a impose une prudence renforcée face aux enfants et personnes âgées : ralentissez et soyez prêt à freiner.",
        },
    ),
    q(
        212, "WEATHER_NIGHT", "StVO § 3 Abs. 1 (Aquaplaning)", 4, "none", "", "autobahn_ramp",
        {
            "en": "During heavy rain your steering suddenly feels light and the car begins to hydroplane (Aquaplaning). What is the RIGHT response?",
            "de": "Bei Starkregen wird die Lenkung plötzlich sehr leicht und das Fahrzeug schwimmt auf (Aquaplaning). Wie reagieren Sie RICHTIG?",
            "ru": "В сильный ливень руль внезапно стал лёгким, и машина поплыла (аквапланирование). Как действовать ПРАВИЛЬНО?",
            "es": "Bajo lluvia intensa la dirección se vuelve muy ligera y aparece aquaplaning. ¿Cuál es la reacción CORRECTA?",
            "fr": "Sous forte pluie, la direction devient soudain très légère (aquaplanage). Quelle est la BONNE réaction ?",
        },
        [
            (True, {
                "en": "Ease off the accelerator, hold the steering wheel straight, and avoid harsh braking or sudden steering.",
                "de": "Fuß vom Gas nehmen, Lenkrad ruhig gerade halten, nicht ruckartig lenken und nicht stark bremsen.",
                "ru": "Плавно отпустить газ, держать руль ровно, не крутить резко рулём и не бить по тормозам.",
                "es": "Soltar suavemente el acelerador, mantener el volante recto y evitar frenazos o giros bruscos.",
                "fr": "Relâcher l'accélérateur, tenir le volant bien droit et éviter tout freinage ou coup de volant brusque.",
            }),
            (False, {
                "en": "Slam the brakes hard and steer sharply toward the shoulder.",
                "de": "Sofort voll bremsen und kräftig zum Seitenstreifen lenken.",
                "ru": "Резко ударить по тормозам и крутить руль к обочине.",
                "es": "Frenar a fondo y girar bruscamente hacia el arcén.",
                "fr": "Freiner brutalement et braquer vers la bande d'arrêt d'urgence.",
            }),
        ],
        {
            "en": "During aquaplaning, tires lose road contact on a water film. Lifting off the throttle and keeping wheels straight lets tires regain grip cleanly without spinning out.",
            "de": "Bei Aquaplaning verlieren die Reifen auf einem Wasserfilm die Haftung. Gas wegnehmen, auskuppeln und geradeaus halten verhindert ein Schleudern, sobald die Räder wieder greifen.",
            "ru": "При аквапланировании шины теряют контакт с асфальтом. Плавный сброс газа и ровный руль позволят безопасно восстановить сцепление без заноса.",
            "es": "En aquaplaning los neumáticos pierden adherencia: soltar el acelerador y mantener el volante recto recupera el agarre sin derrapar.",
            "fr": "En aquaplanage, lâcher l'accélérateur et garder les roues droites permet de retrouver l'adhérence sans tête-à-queue.",
        },
    ),
    q(
        213, "WEATHER_NIGHT", "StVO § 17 Abs. 2 (Fernlicht)", 3, "none", "", "bridge",
        {
            "en": "You are driving at night outside town with high beams (Fernlicht) on. When MUST you dim to low beams (Abblendlicht)?",
            "de": "Sie fahren nachts außerorts mit Fernlicht. Wann MÜSSEN Sie rechtzeitig abblenden?",
            "ru": "Вы едете ночью за городом с дальним светом (Fernlicht). Когда ОБЯЗАТЕЛЬНО переключиться на ближний (Abblendlicht)?",
            "es": "Conduce de noche fuera de poblado con luces largas. ¿Cuándo DEBE cambiar a luces de cruce?",
            "fr": "Vous roulez de nuit hors agglomération en feux de route. Quand DEVEZ-VOUS passer en feux de croisement ?",
        },
        [
            (True, {
                "en": "When a vehicle approaches from ahead OR when driving closely behind another vehicle.",
                "de": "Wenn ein Fahrzeug entgegenkommt ODER wenn Sie mit geringem Abstand hinter einem Fahrzeug herfahren.",
                "ru": "При приближении встречного транспорта ИЛИ при движении за впереди идущим автомобилем.",
                "es": "Cuando viene un vehículo de frente O cuando circula detrás de otro a corta distancia.",
                "fr": "Lorsqu'un véhicule arrive en face OU lorsque vous suivez de près un autre véhicule.",
            }),
            (True, {
                "en": "When entering a street with continuous, sufficient street lighting.",
                "de": "Wenn die Straße durchgehend und ausreichend beleuchtet ist.",
                "ru": "На дорогах с непрерывным и достаточным уличным освещением.",
                "es": "Cuando la vía cuenta con alumbrado continuo y suficiente.",
                "fr": "Lorsque la chaussée dispose d'un éclairage continu et suffisant.",
            }),
            (False, {
                "en": "Only if the oncoming driver flashes their lights at you first.",
                "de": "Erst wenn der Gegenverkehr per Lichthupe warnt.",
                "ru": "Только после того, как встречный водитель мигнёт вам фарами.",
                "es": "Solo si el conductor que viene de frente hace ráfagas.",
                "fr": "Seulement si le conducteur en face fait des appels de phares.",
            }),
        ],
        {
            "en": "StVO § 17 Abs. 2 requires timely dimming whenever oncoming drivers, drivers ahead (via mirrors), or adequately lit urban roads are encountered.",
            "de": "StVO § 17 Abs. 2 schreibt rechtzeitiges Abblenden bei Gegenverkehr, vorausfahrenden Fahrzeugen und durchgehend beleuchteten Straßen vor.",
            "ru": "StVO § 17 Abs. 2 обязывает своевременно выключать дальний свет при встречном и попутном транспорте, а также на освещённых улицах.",
            "es": "StVO § 17 Abs. 2 obliga a bajar las luces ante tráfico de frente, vehículos precedentes y vías iluminadas.",
            "fr": "Le StVO § 17 Abs. 2 impose de passer en feux de croisement face aux autres véhicules et sur les routes éclairées.",
        },
    ),
    q(
        214, "WEATHER_NIGHT", "StVO § 3 Abs. 1 (Glätte)", 4, "none", "", "bridge",
        {
            "en": "Temperatures hover around 0°C on a crisp morning. Where is black ice (Glatteis / Reifglätte) especially likely to form first?",
            "de": "Die Temperaturen liegen morgens um 0 °C. Wo bildet sich Glatteis bzw. Reifglätte besonders früh?",
            "ru": "Утром температура около 0 °C. Где гололедица (Glatteis) образуется раньше всего?",
            "es": "La temperatura ronda los 0 °C por la mañana. ¿Dónde es más probable que se forme hielo negro primero?",
            "fr": "La température avoisine 0 °C le matin. Où le verglas se forme-t-il en premier ?",
        },
        [
            (True, {
                "en": "On bridges and overpasses (cooled from underneath by wind).",
                "de": "Auf Brücken und Überführungen (kühlen auch von unten aus).",
                "ru": "На мостах и путепроводах (продуваются холодным воздухом снизу).",
                "es": "En puentes y pasos elevados (enfriados también por debajo).",
                "fr": "Sur les ponts et viaducs (refroidis aussi par dessous).",
            }),
            (True, {
                "en": "In shaded forest corridors and near rivers/valleys.",
                "de": "In schattigen Waldschneisen sowie in Fluss- und Tallagen.",
                "ru": "На затенённых лесных участках и в низинах у рек.",
                "es": "En zonas sombrías de bosque y cerca de ríos o valles.",
                "fr": "Dans les zones boisées ombragées et près des rivières ou vallées.",
            }),
            (False, {
                "en": "Only after at least 5 cm of snow has fallen.",
                "de": "Erst ab mindestens 5 cm Neuschnee.",
                "ru": "Только если выпало не менее 5 см снега.",
                "es": "Solo tras caer al menos 5 cm de nieve.",
                "fr": "Uniquement après au moins 5 cm de neige.",
            }),
        ],
        {
            "en": "Bridges cool from both top and bottom, and damp valleys/shaded forest roads freeze well before sunlit town streets.",
            "de": "Brücken kühlen von oben und unten aus; Waldstücke und feuchte Täler frieren deutlich früher als besonnte Stadtstraßen.",
            "ru": "Мосты промерзают сверху и снизу, а лесные тени и низины обледеневают намного раньше прогретых городских улиц.",
            "es": "Los puentes se enfrían por arriba y por abajo, y los valles húmedos o bosques sombríos se hielan mucho antes.",
            "fr": "Les ponts se refroidissent dessus et dessous, et les vallées humides ou bois ombragés gèlent bien plus tôt.",
        },
    ),
    q(
        215, "ECO_SAFETY", "StVZO § 36 Abs. 3 (Reifen)", 3, "none", "", "",
        {
            "en": "What is the legal minimum tire tread depth (Mindestprofiltiefe) for passenger cars in Germany?",
            "de": "Wie groß ist die gesetzliche Mindestprofiltiefe für PKW-Reifen in Deutschland?",
            "ru": "Какова минимальная законная глубина протектора шин для легковых автомобилей в Германии?",
            "es": "¿Cuál es la profundidad mínima legal del dibujo de los neumáticos de turismo en Alemania?",
            "fr": "Quelle est la profondeur minimale légale des sculptures de pneus de voiture en Allemagne ?",
        },
        [
            (True, {
                "en": "1.6 mm across the main tread circumference (winter tires are recommended with ≥ 4 mm).",
                "de": "1,6 mm im Hauptprofil (für Winterreifen werden mindestens 4 mm empfohlen).",
                "ru": "1,6 мм по основному протектору (для зимних шин рекомендуется не менее 4 мм).",
                "es": "1,6 mm en las ranuras principales (para invierno se recomiendan ≥ 4 mm).",
                "fr": "1,6 mm sur les rainures principales (≥ 4 mm recommandés en hiver).",
            }),
            (False, {
                "en": "0.5 mm.",
                "de": "0,5 mm.",
                "ru": "0,5 мм.",
                "es": "0,5 mm.",
                "fr": "0,5 mm.",
            }),
            (False, {
                "en": "5.0 mm legally mandatory year-round.",
                "de": "5,0 mm gesetzlich ganzjährig vorgeschrieben.",
                "ru": "5,0 мм обязательно по закону круглый год.",
                "es": "5,0 mm obligatorios por ley todo el año.",
                "fr": "5,0 mm obligatoires toute l'année.",
            }),
        ],
        {
            "en": "StVZO § 36 Abs. 3 mandates at least 1.6 mm tread depth; worn tires dramatically increase aquaplaning risk and braking distance on wet asphalt.",
            "de": "§ 36 Abs. 3 StVZO schreibt mindestens 1,6 mm Hauptprofiltiefe vor. Abgefahrene Reifen erhöhen Aquaplaning-Gefahr und Bremsweg drastisch.",
            "ru": "§ 36 Abs. 3 StVZO устанавливает минимум 1,6 мм; изношенные шины резко повышают риск аквапланирования и удлиняют тормозной путь.",
            "es": "StVZO § 36 Abs. 3 exige al menos 1,6 mm de dibujo para evitar aquaplaning y frenadas largas.",
            "fr": "Le StVZO § 36 Abs. 3 impose au moins 1,6 mm de profondeur de sculpture.",
        },
    ),
    q(
        216, "ECO_SAFETY", "StVO § 30 (Umweltbewusstes Fahren)", 2, "none", "", "baunatal_markt",
        {
            "en": "How can you reduce fuel consumption, noise, and exhaust emissions while driving in the city?",
            "de": "Wie können Sie im Stadtverkehr Kraftstoffverbrauch, Lärm und Abgase wirksam senken?",
            "ru": "Как эффективно снизить расход топлива, шум и выбросы при езде по городу?",
            "es": "¿Cómo puede reducir eficazmente el consumo, el ruido y las emisiones en ciudad?",
            "fr": "Comment réduire efficacement la consommation, le bruit et les émissions en ville ?",
        },
        [
            (True, {
                "en": "Shift up early (around 2,000 RPM), drive with anticipation, and switch off the engine at longer stops (e.g., railway crossings).",
                "de": "Frühzeitig hochschalten (ca. 2.000 U/min), vorausschauend fahren und bei längeren Wartezeiten (z. B. Bahnübergang) den Motor abstellen.",
                "ru": "Рано переключаться вверх (около 2000 об/мин), ехать плавно и предусмотрительно, глушить мотор при долгих остановках (например, у переезда).",
                "es": "Cambiar pronto a marchas largas (~2000 rpm), conducir con anticipación y apagar el motor en esperas largas.",
                "fr": "Passer tôt les rapports supérieurs (~2 000 tr/min), anticiper et couper le moteur lors des arrêts prolongés.",
            }),
            (True, {
                "en": "Check tire pressure regularly and remove unused roof racks.",
                "de": "Reifendruck regelmäßig prüfen und nicht benötigte Dachgepäckträger abnehmen.",
                "ru": "Регулярно проверять давление в шинах и снимать неиспользуемый багажник с крыши.",
                "es": "Comprobar la presión de los neumáticos y retirar las bacas que no se usen.",
                "fr": "Vérifier régulièrement la pression des pneus et retirer les galeries inutilisées.",
            }),
            (False, {
                "en": "Warm up the engine while parked for 5 minutes before every winter drive.",
                "de": "Den Motor im Winter vor jeder Fahrt 5 Minuten im Stand warmlaufen lassen.",
                "ru": "Прогревать двигатель на месте по 5 минут перед каждой зимней поездкой.",
                "es": "Dejar el motor al ralentí 5 minutos antes de salir en invierno.",
                "fr": "Laisser chauffer le moteur à l'arrêt 5 minutes avant chaque trajet hivernal.",
            }),
        ],
        {
            "en": "Unnecessary idling to warm up the engine is even banned in Germany under StVO § 30 Abs. 1! Early upshifting, smooth anticipation, and proper tire pressure cut fuel use by up to 20%.",
            "de": "Unnötiges Laufenlassen des Motors im Stand ist in Deutschland nach § 30 Abs. 1 StVO sogar verboten! Früh hochschalten und vorausschauend fahren spart bis zu 20 % Kraftstoff.",
            "ru": "Лишний прогрев на холостом ходу в Германии прямо запрещён по § 30 Abs. 1 StVO! Раннее переключение передач и плавная езда экономят до 20% топлива.",
            "es": "Dejar el motor al ralentí innecesariamente está prohibido en Alemania (StVO § 30 Abs. 1). Conducir con anticipación ahorra hasta un 20%.",
            "fr": "Faire tourner le moteur inutilement à l'arrêt est interdit en Allemagne (StVO § 30 Abs. 1). L'éco-conduite économise jusqu'à 20 % de carburant.",
        },
    ),
]

# ---------------- Category-Specific Zusatzstoff Packs (AM/A, BE, C, D, L) ----------------

ZUSATZ_AM: list[dict] = [
    q(
        301, "CATEGORY_AM", "FeV § 6 (Klasse AM)", 3, "none", "", "baunatal_markt",
        {
            "en": "What is the maximum design-determined speed for a Class AM moped / scooter in Germany?",
            "de": "Wie hoch ist die bauartbedingte Höchstgeschwindigkeit eines Kleinkraftrads der Klasse AM in Deutschland?",
            "ru": "Какова максимальная конструктивная скорость мопеда/скутера категории AM в Германии?",
            "es": "¿Cuál es la velocidad máxima por construcción de un ciclomotor clase AM en Alemania?",
            "fr": "Quelle est la vitesse maximale par construction d'un cyclomoteur catégorie AM en Allemagne ?",
        },
        [
            (True, {"en": "45 km/h.", "de": "45 km/h.", "ru": "45 км/ч.", "es": "45 km/h.", "fr": "45 km/h."}),
            (False, {"en": "65 km/h.", "de": "65 km/h.", "ru": "65 км/ч.", "es": "65 km/h.", "fr": "65 km/h."}),
            (False, {"en": "80 km/h.", "de": "80 km/h.", "ru": "80 km/ч.", "es": "80 km/h.", "fr": "80 km/h."}),
        ],
        {
            "en": "Class AM mopeds are limited to 45 km/h (and ≤ 50 cc / ≤ 4 kW) and therefore may NOT enter German Autobahnen or Kraftfahrstraßen (which require > 60 km/h).",
            "de": "Kleinkrafträder der Klasse AM sind auf 45 km/h begrenzt und dürfen daher weder Autobahnen noch Kraftfahrstraßen (> 60 km/h) befahren.",
            "ru": "Мопеды категории AM ограничены 45 км/ч и не допускаются на автобаны и скоростные дороги Kraftfahrstraßen (где требуется > 60 км/ч).",
            "es": "Los ciclomotores clase AM están limitados a 45 km/h y no pueden entrar en autopistas (> 60 km/h).",
            "fr": "Les cyclomoteurs AM sont limités à 45 km/h et interdits sur autoroute (> 60 km/h).",
        },
    ),
    q(
        302, "CATEGORY_AM", "StVO § 18 Abs. 1", 4, "none", "", "autobahn_ramp",
        {
            "en": "What minimum design-determined top speed (bauartbedingte Höchstgeschwindigkeit) must a motorcycle have to legally use a German Autobahn?",
            "de": "Welche bauartbedingte Höchstgeschwindigkeit muss ein Motorrad mindestens haben, um die Autobahn benutzen zu dürfen?",
            "ru": "Какую минимальную конструктивную скорость должен иметь мотоцикл для выезда на немецкий автобан?",
            "es": "¿Qué velocidad máxima por construcción mínima necesita una moto para circular por Autobahn?",
            "fr": "Quelle vitesse maximale par construction minimale une moto doit-elle avoir pour emprunter l'Autobahn ?",
        },
        [
            (True, {"en": "More than 60 km/h (e.g., ≥ 61 km/h).", "de": "Mehr als 60 km/h (z. B. mindestens 61 km/h).", "ru": "Более 60 км/ч (минимум 61 км/ч).", "es": "Más de 60 km/h (al menos 61 km/h).", "fr": "Plus de 60 km/h (au moins 61 km/h)."}),
            (False, {"en": "At least 45 km/h.", "de": "Mindestens 45 km/h.", "ru": "Минимум 45 км/ч.", "es": "Al menos 45 km/h.", "fr": "Au moins 45 km/h."}),
            (False, {"en": "At least 100 km/h.", "de": "Mindestens 100 km/h.", "ru": "Минимум 100 км/ч.", "es": "Al menos 100 km/h.", "fr": "Au moins 100 km/h."}),
        ],
        {
            "en": "StVO § 18 Abs. 1 requires a registered top speed strictly greater than 60 km/h (> 60 km/h) for Autobahnen and Kraftfahrstraßen.",
            "de": "StVO § 18 Abs. 1 verlangt eine bauartbedingte Höchstgeschwindigkeit von mehr als 60 km/h für Autobahnen und Kraftfahrstraßen.",
            "ru": "StVO § 18 Abs. 1 требует конструктивную максимальную скорость строго выше 60 км/ч для автобанов и Kraftfahrstraßen.",
            "es": "StVO § 18 Abs. 1 exige una velocidad por construcción superior a 60 km/h.",
            "fr": "Le StVO § 18 Abs. 1 impose une vitesse par construction strictement supérieure à 60 km/h.",
        },
    ),
    q(
        303, "CATEGORY_AM", "StVO § 21a Abs. 2 & § 17 Abs. 2a", 4, "none", "", "baunatal_markt",
        {
            "en": "Which safety duties apply to motorcyclists and moped riders at ALL times on German public roads?",
            "de": "Welche Sicherheitspflichten gelten für Motorrad- und Rollerfahrer jederzeit auf öffentlichen Straßen?",
            "ru": "Какие требования безопасности действуют для мотоциклистов и скутеристов в Германии в любое время суток?",
            "es": "¿Qué obligaciones de seguridad rigen en todo momento para motoristas y ciclomotores?",
            "fr": "Quelles obligations de sécurité s'appliquent en permanence aux motards et conducteurs de scooter ?",
        },
        [
            (True, {"en": "Wear a suitable protective helmet (Schutzhelm) and ride with low-beam / daytime running light ON even during bright daylight.", "de": "Geeigneten Schutzhelm tragen und auch am Tag mit Abblendlicht bzw. Tagfahrlicht fahren.", "ru": "Ездить в защитном шлеме и даже днём включать ближний свет / ДХО.", "es": "Llevar casco homologado y circular con luz de cruce o diurna encendida también de día.", "fr": "Porter un casque homologué et rouler feux de croisement ou de jour allumés même en plein jour."}),
            (False, {"en": "Headlights are required only after sunset.", "de": "Licht ist erst nach Sonnenuntergang Pflicht.", "ru": "Фары обязательны только после заката.", "es": "Las luces solo son obligatorias de noche.", "fr": "Les phares ne sont obligatoires qu'après le coucher du soleil."}),
        ],
        {
            "en": "StVO § 21a Abs. 2 mandates wearing a helmet and § 17 Abs. 2a mandates daytime lights for motorcycles so cars detect their narrow silhouette earlier.",
            "de": "§ 21a Abs. 2 StVO schreibt den Schutzhelm vor, § 17 Abs. 2a das Fahren mit Licht am Tag für bessere Sichtbarkeit.",
            "ru": "§ 21a Abs. 2 StVO обязывает носить шлем, а § 17 Abs. 2a — ездить с включённым светом днём для заметности.",
            "es": "StVO § 21a y § 17 Abs. 2a exigen casco y luz diurna constante en motos.",
            "fr": "Les § 21a et § 17 Abs. 2a du StVO imposent le casque et l'éclairage de jour.",
        },
    ),
    q(
        304, "CATEGORY_AM", "StVO § 5 (Motorrad im Stau)", 4, "none", "", "autobahn_ramp",
        {
            "en": "Is lane-splitting (weaving between stopped cars in an Autobahn traffic jam) permitted for motorcycles in Germany?",
            "de": "Dürfen Motorradfahrer in Deutschland im Autobahnstau zwischen den stehenden Kolonnen hindurchfahren?",
            "ru": "Разрешено ли мотоциклистам в Германии объезжать стоящую пробку на автобане в междурядье (в том числе по Rettungsgasse)?",
            "es": "¿Está permitido a las motos circular entre filas de coches parados en un atasco en Alemania?",
            "fr": "La circulation inter-files entre des voitures à l'arrêt dans un bouchon est-elle autorisée en Allemagne ?",
        },
        [
            (True, {"en": "No—overtaking on the right or riding through the Rettungsgasse is prohibited.", "de": "Nein – weder Rechtsüberholen noch das Befahren der Rettungsgasse ist erlaubt.", "ru": "Нет — обгон справа и езда по коридору спасения Rettungsgasse строго запрещены.", "es": "No: está prohibido adelantar por la derecha o usar la Rettungsgasse.", "fr": "Non : dépasser par la droite ou emprunter le couloir de secours est interdit."}),
            (False, {"en": "Yes, motorcycles may always use the Rettungsgasse up to 40 km/h.", "de": "Ja, Motorräder dürfen die Rettungsgasse bis 40 km/h nutzen.", "ru": "Да, мотоциклы могут ехать по Rettungsgasse до 40 км/ч.", "es": "Sí, las motos pueden usar la Rettungsgasse hasta 40 km/h.", "fr": "Oui, les motos peuvent emprunter la Rettungsgasse jusqu'à 40 km/h."}),
        ],
        {
            "en": "Unlike some neighboring countries, Germany strictly prohibits lane-splitting in traffic jams and imposes heavy fines/bans for misusing the Rettungsgasse.",
            "de": "In Deutschland ist das Hindurchschlängeln im Stau verboten; das Befahren der Rettungsgasse zieht hohe Bußgelder, Punkte und Fahrverbot nach sich.",
            "ru": "В Германии междурядье в пробках запрещено, а за выезд в Rettungsgasse грозит крупный штраф, баллы и лишение прав.",
            "es": "En Alemania está prohibido circular entre filas y usar la Rettungsgasse conlleva graves sanciones.",
            "fr": "En Allemagne, l'inter-files est interdit et emprunter la Rettungsgasse est lourdement sanctionné.",
        },
    ),
]

ZUSATZ_BE: list[dict] = [
    q(
        401, "CATEGORY_BE", "StVO § 3 Abs. 3 & 9. AusnahmeVO", 4, "scene3d", "trailer_load", "autobahn_ramp",
        {
            "en": "What is the standard maximum speed for a passenger car towing a trailer (Class BE) outside towns and on German Autobahnen?",
            "de": "Wie hoch ist die reguläre Höchstgeschwindigkeit für ein PKW-Anhänger-Gespann (Klasse BE) außerorts und auf Autobahnen?",
            "ru": "Какова стандартная максимальная скорость легкового авто с прицепом (категория BE) за городом и на автобане?",
            "es": "¿Cuál es la velocidad máxima estándar de un turismo con remolque (clase BE) fuera de poblado y en autopista?",
            "fr": "Quelle est la vitesse maximale standard d'une voiture avec remorque (catégorie BE) hors agglomération et sur autoroute ?",
        },
        [
            (True, {"en": "80 km/h (100 km/h on Autobahnen/Kraftfahrstraßen ONLY with official Tempo-100 approval & sticker).", "de": "80 km/h (100 km/h auf Autobahnen/Kraftfahrstraßen NUR mit spezieller Tempo-100-Zulassung und Plakette).", "ru": "80 км/ч (100 км/ч на автобанах ТОЛЬКО при наличии официального допуска Tempo-100 и наклейки).", "es": "80 km/h (100 km/h en autopista SOLO con homologación oficial Tempo-100).", "fr": "80 km/h (100 km/h sur autoroute UNIQUEMENT avec homologation officielle Tempo-100)."}),
            (False, {"en": "100 km/h on all rural roads and 130 km/h on Autobahnen.", "de": "100 km/h auf Landstraßen und 130 km/h auf Autobahnen.", "ru": "100 км/ч за городом и 130 км/ч на автобанах.", "es": "100 km/h en carretera y 130 km/h en autopista.", "fr": "100 km/h sur route et 130 km/h sur autoroute."}),
        ],
        {
            "en": "StVO § 3 Abs. 3 & § 18 Abs. 5 set 80 km/h as the universal trailer speed limit unless the rig meets the 9th StVO Exemption Ordinance (Tempo-100).",
            "de": "Für PKW mit Anhänger gilt grundsätzlich 80 km/h (innerorts 50 km/h); 100 km/h auf Autobahnen nur mit amtlicher Tempo-100-Plakette.",
            "ru": "Для автопоезда с прицепом базовый предел — 80 км/ч (в городе 50 км/ч); 100 км/ч допустимы на автобане только с допуском Tempo-100.",
            "es": "El límite general con remolque es 80 km/h; 100 km/h solo en autopista con homologación Tempo-100.",
            "fr": "La limite standard avec remorque est de 80 km/h ; 100 km/h sur autoroute uniquement avec homologation Tempo-100.",
        },
    ),
    q(
        402, "CATEGORY_BE", "StVZO § 44 (Stützlast)", 4, "scene3d", "trailer_load", "baunatal_markt",
        {
            "en": "Why is negative nose load (too much weight at the very back of a tandem trailer) dangerous on the highway?",
            "de": "Warum ist eine zu geringe oder negative Stützlast (zu viel Gewicht ganz hinten im Anhänger) gefährlich?",
            "ru": "Почему слишком малая или отрицательная нагрузка на фаркоп (Stützlast — перегруз задней части прицепа) опасна на трассе?",
            "es": "¿Por qué es peligrosa una carga vertical negativa (demasiado peso en la parte trasera del remolque)?",
            "fr": "Pourquoi un poids en flèche négatif (trop de charge à l'arrière de la remorque) est-il dangereux ?",
        },
        [
            (True, {"en": "The trailer rapidly starts swaying/snaking (Schlingern) and lifts the tow vehicle's rear axle, risking loss of control.", "de": "Der Anhänger gerät schnell ins Schlingern und entlastet die Hinterachse des Zugfahrzeugs – akute Schleudergefahr!", "ru": "Прицеп начинает опасно раскачиваться («вилять»), разгружая заднюю ось тягача с риском потери управления!", "es": "El remolque empieza a serpentear rápidamente y descarga el eje trasero del coche tractor.", "fr": "La remorque se met vite à louvoyer et déleste l'essieu arrière du véhicule tracteur."}),
            (False, {"en": "It improves rear-wheel traction and makes braking shorter.", "de": "Es verbessert die Haftung und verkürzt den Bremsweg.", "ru": "Это улучшает сцепление и сокращает тормозной путь.", "es": "Mejora la tracción y acorta el frenado.", "fr": "Cela améliore la motricité et raccourcit le freinage."}),
        ],
        {
            "en": "Heavy cargo should sit low and directly over the trailer axle(s), aiming near the maximum permissible positive nose load (Stützlast) of tow bar and trailer.",
            "de": "Schwere Ladung gehört tief und mittig über die Achse, sodass die zulässige positive Stützlast (ca. 4 % der Anhängelast, mind. 25 kg) gut ausgenutzt wird.",
            "ru": "Тяжёлый груз размещают низко над осью прицепа с положительной нагрузкой на фаркоп (не ниже 4% массы прицепа, но не выше лимита фаркопа).",
            "es": "La carga pesada debe ir baja y sobre el eje manteniendo una carga positiva adecuada sobre la bola.",
            "fr": "La charge lourde doit être basse et centrée sur l'essieu avec un poids en flèche positif adapté.",
        },
    ),
    q(
        403, "CATEGORY_BE", "StVZO § 41 (Abreißseil)", 4, "none", "", "baunatal_markt",
        {
            "en": "Before starting with an overrun-braked trailer (Auflaufbremse), what must you check on the coupling?",
            "de": "Was müssen Sie vor Fahrtantritt an der Kupplung eines auflaufgebremsten Anhängers prüfen?",
            "ru": "Что необходимо проверить на сцепном устройстве прицепа с инерционным тормозом (Auflaufbremse) перед выездом?",
            "es": "¿Qué debe revisar en el enganche de un remolque con freno de inercia antes de salir?",
            "fr": "Que devez-vous vérifier sur l'attelage d'une remorque à freinage par inertie avant de partir ?",
        },
        [
            (True, {"en": "Coupling head locked securely, breakaway safety cable (Abreißseil) attached properly, jockey wheel raised, and all trailer lights working.", "de": "Kupplungsklaue sicher verriegelt, Abreißseil korrekt befestigt, Stützrad hochgekurbelt und Anhängerbeleuchtung funktionsfähig.", "ru": "Надёжную фиксацию замка фаркопа, крепление страховочного троса (Abreißseil), поднятое опорное колесо и исправность светотехники.", "es": "Cabezal bloqueado, cable de seguridad acoplado, rueda jockey subida y luces operativas.", "fr": "Tête d'attelage verrouillée, câble de rupture fixé, roue jockey relevée et éclairage fonctionnel."}),
            (False, {"en": "The breakaway cable is optional below 100 km/h.", "de": "Das Abreißseil ist unter 100 km/h freiwillig.", "ru": "Страховочный трос не обязателен на скорости до 100 км/ч.", "es": "El cable de seguridad es opcional por debajo de 100 km/h.", "fr": "Le câble de rupture est facultatif sous 100 km/h."}),
        ],
        {
            "en": "If the trailer uncouples, the Abreißseil pulls the trailer parking brake immediately before breaking cleanly.",
            "de": "Löst sich der Anhänger während der Fahrt, betätigt das Abreißseil sofort die Anhängerbremse und bringt ihn sicher zum Stillstand.",
            "ru": "Если прицеп отцепится на ходу, страховочный трос Abreißseil мгновенно активирует тормоз прицепа.",
            "es": "Si el remolque se suelta, el cable de seguridad acciona de inmediato el freno del remolque.",
            "fr": "En cas de décrochage, le câble de rupture actionne immédiatement le frein de la remorque.",
        },
    ),
    q(
        404, "CATEGORY_BE", "StVO § 9 Abs. 5 (Rückwärtsfahren)", 3, "none", "", "baunatal_markt",
        {
            "en": "You need to reverse a car-and-trailer combination into a narrow street with limited rear visibility. What does StVO § 9 Abs. 5 require?",
            "de": "Sie müssen mit einem PKW-Anhänger-Gespann rückwärts in eine unübersichtliche Straße einfahren. Was verlangt StVO § 9 Abs. 5?",
            "ru": "Вам нужно сдать задним ходом с прицепом на узкую улицу с ограниченным обзором. Что требует StVO § 9 Abs. 5?",
            "es": "Debe dar marcha atrás con remolque hacia una calle con poca visibilidad. ¿Qué exige StVO § 9 Abs. 5?",
            "fr": "Vous devez reculer avec une remorque dans une rue sans visibilité. Qu'exige le StVO § 9 Abs. 5 ?",
        },
        [
            (True, {"en": "Exclude any danger to other road users—use a spotter (Einweiser) if rear visibility is obstructed.", "de": "Jede Gefährdung anderer ausschließen – bei eingeschränkter Sicht unbedingt einen Einweiser hinzuziehen.", "ru": "Исключить любую опасность для окружающих — при ограниченном обзоре обязательно привлечь помощника (Einweiser).", "es": "Excluir cualquier peligro: usar un guía (Einweiser) si la visibilidad trasera está obstruida.", "fr": "Exclure tout danger : faire appel à un guide (Einweiser) si la visibilité arrière est réduite."}),
            (False, {"en": "Turn on hazard lights and reverse swiftly to clear the lane.", "de": "Warnblinker einschalten und zügig rückwärtsfahren.", "ru": "Включить аварийку и быстро сдать назад.", "es": "Poner luces de emergencia y retroceder deprisa.", "fr": "Mettre les warnings et reculer vite."}),
        ],
        {
            "en": "StVO § 9 Abs. 5 places full responsibility on reversing drivers—an Einweiser is mandatory whenever blind spots block your view.",
            "de": "Nach § 9 Abs. 5 StVO muss beim Rückwärtsfahren jede Gefährdung ausgeschlossen sein – notfalls durch einen Einweiser.",
            "ru": "§ 9 Abs. 5 StVO возлагает полную ответственность на водителя при движении задним ходом — при слепых зонах нужен регулировщик (Einweiser).",
            "es": "StVO § 9 Abs. 5 exige visibilidad total o ayuda de un guía al circular marcha atrás.",
            "fr": "Le StVO § 9 Abs. 5 impose de se faire guider dès que la visibilité arrière est insuffisante.",
        },
    ),
]

ZUSATZ_C: list[dict] = [
    q(
        501, "CATEGORY_C", "StVO § 3 Abs. 3 & § 18 Abs. 5", 4, "none", "", "autobahn_ramp",
        {
            "en": "What are the general maximum speed limits for a heavy truck over 7.5 t (Class C) on rural roads and Autobahnen in Germany?",
            "de": "Wie hoch sind die zulässigen Höchstgeschwindigkeiten für einen LKW über 7,5 t (Klasse C) auf Landstraßen und Autobahnen?",
            "ru": "Какие общие ограничения скорости действуют для грузовика массой свыше 7,5 т (категория C) за городом и на автобане в Германии?",
            "es": "¿Cuáles son los límites generales de velocidad para un camión > 7,5 t (clase C) en carretera y autopista?",
            "fr": "Quelles sont les limites de vitesse pour un camion > 7,5 t (catégorie C) sur route et autoroute ?",
        },
        [
            (True, {"en": "60 km/h on regular rural roads, 80 km/h on Autobahnen (and 50 km/h in towns).", "de": "60 km/h auf normalen Landstraßen, 80 km/h auf Autobahnen (und 50 km/h innerorts).", "ru": "60 км/ч на обычных загородных дорогах, 80 км/ч на автобанах (и 50 км/ч в городе).", "es": "60 km/h en carretera convencional, 80 km/h en autopista (y 50 km/h en ciudad).", "fr": "60 km/h sur route, 80 km/h sur autoroute (et 50 km/h en ville)."}),
            (False, {"en": "80 km/h on rural roads and 100 km/h on Autobahnen.", "de": "80 km/h auf Landstraßen und 100 km/h auf Autobahnen.", "ru": "80 км/ч за городом и 100 км/ч на автобане.", "es": "80 km/h en carretera y 100 km/h en autopista.", "fr": "80 km/h sur route et 100 km/h sur autoroute."}),
        ],
        {
            "en": "Heavy trucks > 7.5 t are capped at 60 km/h on standard rural roads (StVO § 3 Abs. 3) and 80 km/h on Autobahnen (§ 18 Abs. 5). Trucks 3.5–7.5 t (C1) may go 80 km/h on rural roads too.",
            "de": "Für LKW über 7,5 t gelten außerorts 60 km/h und auf Autobahnen 80 km/h (LKW 3,5–7,5 t dürfen außerorts 80 km/h fahren).",
            "ru": "Для грузовиков > 7,5 т действуют лимиты 60 км/ч на обычных загородных дорогах и 80 км/ч на автобанах (для 3,5–7,5 т — 80 км/ч за городом).",
            "es": "Los camiones > 7,5 t están limitados a 60 km/h en carretera y 80 km/h en autopista.",
            "fr": "Les poids lourds > 7,5 t sont limités à 60 km/h sur route et 80 km/h sur autoroute.",
        },
    ),
    q(
        502, "CATEGORY_C", "StVO § 9 Abs. 6 (Abbiegen LKW)", 5, "scene3d", "truck_blindspot", "baunatal_markt",
        {
            "en": "You drive a truck over 3.5 t inside town and turn RIGHT where cyclists or pedestrians may be expected. What speed MUST you observe?",
            "de": "Sie fahren innerorts mit einem LKW über 3,5 t und biegen RECHTS ab, wo mit Rad- oder Fußverkehr zu rechnen ist. Welche Geschwindigkeit ist PFLICHT?",
            "ru": "Вы едете в городе на грузовике > 3,5 т и поворачиваете НАПРАВО, где возможны велосипедисты или пешеходы. Какая скорость ОБЯЗАТЕЛЬНА?",
            "es": "Conduce un camión > 3,5 t en ciudad y gira a la DERECHA donde puede haber ciclistas o peatones. ¿Qué velocidad es OBLIGATORIA?",
            "fr": "Vous conduisez un camion > 3,5 t en ville et tournez à DROITE en présence possible de cyclistes ou piétons. Quelle vitesse est OBLIGATOIRE ?",
        },
        [
            (True, {"en": "Walking pace (Schrittgeschwindigkeit, 7–11 km/h max) under StVO § 9 Abs. 6, checking all wide-angle/curb mirrors!", "de": "Schrittgeschwindigkeit (max. 7–11 km/h) nach StVO § 9 Abs. 6 bei sorgfältiger Kontrolle aller Weitwinkel- und Rampenspiegel!", "ru": "Шаговая скорость (не выше 7–11 км/ч) по StVO § 9 Abs. 6 с проверкой всех широкоугольных и бордюрных зеркал!", "es": "Paso de peatón (7–11 km/h máx.) según StVO § 9 Abs. 6 vigilando todos los espejos de ángulo muerto.", "fr": "Allure du pas (7 à 11 km/h max) selon le StVO § 9 Abs. 6 en contrôlant tous les rétroviseurs grand angle !"}),
            (False, {"en": "Up to 25 km/h if you switch on your right indicator early.", "de": "Bis zu 25 km/h bei frühzeitigem Rechtsblinken.", "ru": "До 25 км/ч при раннем включении поворотника.", "es": "Hasta 25 km/h si señaliza pronto.", "fr": "Jusqu'à 25 km/h si vous clignotez tôt."}),
        ],
        {
            "en": "StVO § 9 Abs. 6 explicitly mandates walking pace for vehicles > 3.5 t turning right in urban areas to prevent fatal blind-spot collisions with cyclists and pedestrians.",
            "de": "§ 9 Abs. 6 StVO verpflichtet LKW über 3,5 t innerorts beim Rechtsabbiegen zwingend zu Schrittgeschwindigkeit zum Schutz von Radfahrern und Fußgängern im Toten Winkel.",
            "ru": "§ 9 Abs. 6 StVO ввёл для грузовиков > 3,5 т обязательную шаговую скорость при правом повороте в городе для защиты велосипедистов в слепой зоне.",
            "es": "StVO § 9 Abs. 6 obliga a los camiones > 3,5 t a girar a la derecha a paso de peatón en ciudad.",
            "fr": "Le StVO § 9 Abs. 6 impose aux poids lourds > 3,5 t de tourner à droite au pas en ville.",
        },
    ),
    q(
        503, "CATEGORY_C", "StVO § 4 Abs. 3 (50 m Abstand)", 4, "scene3d", "safety_gap", "autobahn_ramp",
        {
            "en": "On a German Autobahn, your truck (> 3.5 t) travels faster than 50 km/h. What statutory minimum following distance applies?",
            "de": "Ihr LKW (über 3,5 t) fährt auf einer Autobahn schneller als 50 km/h. Welcher gesetzliche Mindestabstand zum Vordermann gilt?",
            "ru": "Ваш грузовик (> 3,5 т) едет по автобану быстрее 50 км/ч. Какая минимальная дистанция до впереди идущего ТС установлена законом?",
            "es": "Su camión (> 3,5 t) circula por autopista a más de 50 km/h. ¿Qué distancia mínima legal debe guardar?",
            "fr": "Votre camion (> 3,5 t) roule sur autoroute à plus de 50 km/h. Quelle distance minimale légale s'applique ?",
        },
        [
            (True, {"en": "At least 50 m (StVO § 4 Abs. 3).", "de": "Mindestens 50 m (StVO § 4 Abs. 3).", "ru": "Не менее 50 м (StVO § 4 Abs. 3).", "es": "Al menos 50 m (StVO § 4 Abs. 3).", "fr": "Au moins 50 m (StVO § 4 Abs. 3)."}),
            (False, {"en": "25 m is sufficient at 80 km/h.", "de": "25 m genügen bei 80 km/h.", "ru": "25 м достаточно на 80 км/ч.", "es": "Bastan 25 m a 80 km/h.", "fr": "25 m suffisent à 80 km/h."}),
        ],
        {
            "en": "StVO § 4 Abs. 3 mandates at least 50 m minimum distance on Autobahnen for trucks > 3.5 t and buses whenever speed exceeds 50 km/h.",
            "de": "§ 4 Abs. 3 StVO schreibt für LKW über 3,5 t und Kraftomnibusse auf Autobahnen ab mehr als 50 km/h mindestens 50 m Abstand vor.",
            "ru": "§ 4 Abs. 3 StVO предписывает грузовикам > 3,5 т и автобусам на автобане при скорости свыше 50 км/ч держать дистанцию не менее 50 м.",
            "es": "StVO § 4 Abs. 3 exige al menos 50 m de distancia en autopista por encima de 50 km/h.",
            "fr": "Le StVO § 4 Abs. 3 impose au moins 50 m de distance sur autoroute au-dessus de 50 km/h.",
        },
    ),
    q(
        504, "CATEGORY_C", "StVO § 22 Abs. 1 (Ladungssicherung)", 4, "none", "", "baunatal_markt",
        {
            "en": "How securely must cargo in a box truck be stowed under StVO § 22 Abs. 1?",
            "de": "Wie muss die Ladung in einem Koffer-LKW nach StVO § 22 Abs. 1 gesichert sein?",
            "ru": "Насколько надёжно должен быть закреплён груз в фургоне по StVO § 22 Abs. 1?",
            "es": "¿Con qué seguridad debe ir sujeta la carga en un camión según StVO § 22 Abs. 1?",
            "fr": "Comment la cargaison d'un camion doit-elle être arrimée selon le StVO § 22 Abs. 1 ?",
        },
        [
            (True, {"en": "So it cannot slip, tip, roll, or fall even during full emergency braking or sudden evasive swerves.", "de": "So, dass sie selbst bei Vollbremsung oder plötzlicher Ausweichbewegung nicht verrutschen, umfallen, rollen oder herabfallen kann.", "ru": "Так, чтобы груз не мог сместиться, опрокинуться, покатиться или упасть даже при экстренном торможении или резком объезде.", "es": "De modo que no se deslice, vuelque ni caiga ni siquiera en una frenada de emergencia o esquiva brusca.", "fr": "De sorte qu'elle ne puisse ni glisser, ni basculer, ni tomber même lors d'un freinage d'urgence ou d'un évitement brutal."}),
            (False, {"en": "Closed box doors alone replace lashing straps.", "de": "Geschlossene Koffer-Türen ersetzen Zurrgurte vollständig.", "ru": "Закрытые двери фургона полностью заменяют крепёжные ремни.", "es": "Las puertas cerradas sustituyen las cinchas de amarre.", "fr": "Les portes fermées remplacent totalement les sangles."}),
        ],
        {
            "en": "StVO § 22 Abs. 1 explicitly requires load securing against full emergency braking and sudden evasive maneuvers (VDI 2700).",
            "de": "§ 22 Abs. 1 StVO verlangt Ladungssicherung selbst gegen Vollbremsung und plötzliche Ausweichmanöver – dünne Kofferwände halten schwere Paletten nicht allein!",
            "ru": "§ 22 Abs. 1 StVO требует фиксации груза с расчётом на экстренное торможение и резкий манёвр — стенки фургона сами по себе не удерживают тяжёлый груз.",
            "es": "StVO § 22 Abs. 1 exige sujeción eficaz incluso ante frenada de emergencia y maniobra evasiva.",
            "fr": "Le StVO § 22 Abs. 1 exige un arrimage résistant au freinage d'urgence et à l'évitement brusque.",
        },
    ),
]

ZUSATZ_D: list[dict] = [
    q(
        601, "CATEGORY_D", "StVO § 18 Abs. 5 Nr. 3 (KOM 80/100)", 4, "none", "", "autobahn_ramp",
        {
            "en": "When may a bus (Kraftomnibus, Class D) drive at 100 km/h instead of 80 km/h on a German Autobahn?",
            "de": "Wann darf ein Kraftomnibus (Klasse D) auf einer deutschen Autobahn 100 km/h statt 80 km/h fahren?",
            "ru": "Когда автобус (категория D) имеет право ехать по немецкому автобану 100 км/ч вместо 80 км/ч?",
            "es": "¿Cuándo puede un autobús (clase D) circular a 100 km/h en lugar de 80 km/h en una autopista alemana?",
            "fr": "Quand un autocar (catégorie D) peut-il rouler à 100 km/h au lieu de 80 km/h sur autoroute allemande ?",
        },
        [
            (True, {"en": "Only if the bus has official Tempo-100 approval, NO standing passengers, seat belts at every seat, and NO trailer.", "de": "Nur bei amtlicher Tempo-100-Zulassung, OHNE stehende Fahrgäste, mit Sicherheitsgurten an allen Sitzen und OHNE Anhänger.", "ru": "Только при допуске Tempo-100, БЕЗ стоячих пассажиров, с ремнями на всех местах и БЕЗ прицепа.", "es": "Solo con homologación Tempo-100, SIN pasajeros de pie, con cinturones en todos los asientos y SIN remolque.", "fr": "Uniquement avec homologation Tempo-100, SANS passagers debout, avec ceintures à chaque siège et SANS remorque."}),
            (False, {"en": "Whenever the Autobahn has no speed limit sign.", "de": "Immer wenn auf der Autobahn kein Tempolimit ausgeschildert ist.", "ru": "Всегда, когда на автобане нет знаков ограничения.", "es": "Siempre que no haya señal de límite.", "fr": "Dès qu'il n'y a pas de panneau de limitation."}),
        ],
        {
            "en": "City buses with standing passengers are capped at 60 km/h (with standing passengers) or 80 km/h; only certified intercity coaches without standing passengers or trailers may run at 100 km/h on Autobahnen.",
            "de": "Busse mit stehenden Fahrgästen dürfen maximal 60 km/h fahren; 100 km/h auf Autobahnen sind nur zugelassenen Reise-/Überlandbussen ohne Stehplätze und ohne Anhänger erlaubt.",
            "ru": "Со стоячими пассажирами автобусу разрешено не более 60 км/ч; 100 км/ч на автобане допустимы лишь для сертифицированных междугородних автобусов без стоячих мест и прицепа.",
            "es": "Con pasajeros de pie el máximo es 60 km/h; 100 km/h solo para autocares homologados sin pasajeros de pie ni remolque.",
            "fr": "Avec passagers debout, la limite est 60 km/h ; 100 km/h uniquement pour les autocars homologués sans passagers debout ni remorque.",
        },
    ),
    q(
        602, "CATEGORY_D", "StVO § 3 Abs. 3 (Stehplätze)", 4, "none", "", "baunatal_markt",
        {
            "en": "You drive a city bus carrying STANDING passengers outside a built-up area. What is your maximum legal speed?",
            "de": "Sie fahren einen Linienbus außerorts mit STEHENDEN Fahrgästen. Wie hoch ist Ihre zulässige Höchstgeschwindigkeit?",
            "ru": "Вы управляете городским автобусом со СТОЯЧИМИ пассажирами за городом. Какова ваша максимальная скорость?",
            "es": "Conduce un autobús con pasajeros DE PIE fuera de poblado. ¿Cuál es su velocidad máxima legal?",
            "fr": "Vous conduisez un bus transportant des passagers DEBOUT hors agglomération. Quelle est votre vitesse maximale ?",
        },
        [
            (True, {"en": "60 km/h (StVO § 3 Abs. 3 Nr. 2a).", "de": "60 km/h (StVO § 3 Abs. 3 Nr. 2a).", "ru": "60 км/ч (StVO § 3 Abs. 3 Nr. 2a).", "es": "60 km/h (StVO § 3 Abs. 3 Nr. 2a).", "fr": "60 km/h (StVO § 3 Abs. 3 Nr. 2a)."}),
            (False, {"en": "80 km/h.", "de": "80 km/h.", "ru": "80 км/ч.", "es": "80 km/h.", "fr": "80 km/h."}),
            (False, {"en": "100 km/h.", "de": "100 km/h.", "ru": "100 км/ч.", "es": "100 km/h.", "fr": "100 km/h."}),
        ],
        {
            "en": "Whenever even a single passenger is standing (no seat available), StVO § 3 Abs. 3 limits a bus strictly to 60 km/h outside built-up areas.",
            "de": "Sobald Fahrgäste stehen müssen, gilt für Kraftomnibusse außerorts maximal 60 km/h (§ 3 Abs. 3 StVO).",
            "ru": "Если в салоне есть стоячие пассажиры, за городом автобусу разрешено ехать не быстрее 60 км/ч (§ 3 Abs. 3 StVO).",
            "es": "Con pasajeros de pie, el autobús no puede superar los 60 km/h fuera de poblado.",
            "fr": "Dès qu'un passager voyage debout, la vitesse du bus est limitée à 60 km/h hors agglomération.",
        },
    ),
    q(
        603, "CATEGORY_D", "StVO § 16 Abs. 2 (Warnblinklicht Bus)", 4, "scene3d", "bus_hazard", "baunatal_markt",
        {
            "en": "When MUST a bus driver activate the hazard warning lights (Warnblinklicht) while approaching and waiting at a designated dangerous bus stop?",
            "de": "Wann MUSS ein Busfahrer an einer behördlich angeordneten Gefahren-Haltestelle das Warnblinklicht einschalten?",
            "ru": "Когда водитель автобуса ОБЯЗАН включать аварийную сигнализацию (Warnblinklicht) при подъезде и стоянке на обозначенной опасной остановке?",
            "es": "¿Cuándo DEBE el conductor de autobús activar las luces de emergencia en una parada peligrosa designada?",
            "fr": "Quand le conducteur de bus DOIT-IL allumer les feux de détresse à un arrêt dangereux désigné ?",
        },
        [
            (True, {"en": "Before approaching the stop (warning trailing traffic) and throughout boarding/alighting until doors close and the bus pulls out.", "de": "Schon beim Heranfahren an die Haltestelle und während des gesamten Ein- und Aussteigens bis zum Abfahren.", "ru": "Заранее при подъезде к остановке и на всё время посадки/высадки до закрытия дверей и отъезда.", "es": "Al aproximarse a la parada y durante toda la subida y bajada de pasajeros hasta reanudar la marcha.", "fr": "Dès l'approche de l'arrêt et pendant toute la montée/descente jusqu'au départ."}),
            (False, {"en": "Only if the bus has a mechanical breakdown.", "de": "Nur bei einer technischen Panne des Busses.", "ru": "Только при технической поломке автобуса.", "es": "Solo si el autobús sufre una avería.", "fr": "Uniquement en cas de panne mécanique."}),
        ],
        {
            "en": "Under StVO § 16 Abs. 2 & § 20, hazard lights at designated stops forbid overtaking during approach and force passing traffic to slow to walking pace while stopped.",
            "de": "Nach § 16 Abs. 2 und § 20 StVO gilt bei eingeschaltetem Warnblinklicht während des Heranfahrens Überholverbot und im Stand Schrittgeschwindigkeit für Vorbeifahrende.",
            "ru": "По § 16 Abs. 2 и § 20 StVO аварийка при подъезде запрещает обгон автобуса, а на остановке обязывает всех проезжать мимо шаговой скоростью.",
            "es": "Según StVO § 16 Abs. 2 y § 20, las luces de emergencia prohíben adelantar al acercarse y obligan a pasar al paso cuando está parado.",
            "fr": "Selon les § 16 Abs. 2 et § 20 du StVO, les feux de détresse interdisent le dépassement à l'approche et imposent le pas à l'arrêt.",
        },
    ),
    q(
        604, "CATEGORY_D", "StVO § 4 Abs. 3 (Bus Abstand)", 3, "scene3d", "safety_gap", "autobahn_ramp",
        {
            "en": "What minimum safety distance must a bus maintain on an Autobahn when driving faster than 50 km/h?",
            "de": "Welchen gesetzlichen Mindestabstand muss ein Kraftomnibus auf der Autobahn bei mehr als 50 km/h einhalten?",
            "ru": "Какую минимальную дистанцию по закону обязан соблюдать автобус на автобане при скорости свыше 50 км/ч?",
            "es": "¿Qué distancia mínima legal debe guardar un autobús en autopista a más de 50 km/h?",
            "fr": "Quelle distance minimale légale un autocar doit-il maintenir sur autoroute au-delà de 50 km/h ?",
        },
        [
            (True, {"en": "At least 50 m (StVO § 4 Abs. 3).", "de": "Mindestens 50 m (StVO § 4 Abs. 3).", "ru": "Не менее 50 м (StVO § 4 Abs. 3).", "es": "Al menos 50 m (StVO § 4 Abs. 3).", "fr": "Au moins 50 m (StVO § 4 Abs. 3)."}),
            (False, {"en": "20 m.", "de": "20 m.", "ru": "20 м.", "es": "20 m.", "fr": "20 m."}),
        ],
        {
            "en": "StVO § 4 Abs. 3 applies the 50 m Autobahn minimum gap equally to heavy trucks > 3.5 t and all buses (Kraftomnibusse).",
            "de": "Der gesetzliche 50-m-Mindestabstand auf Autobahnen ab > 50 km/h gilt sowohl für LKW > 3,5 t als auch für alle Kraftomnibusse.",
            "ru": "Законная дистанция 50 м на автобане при скорости выше 50 км/ч одинаково обязательна для грузовиков > 3,5 т и всех автобусов.",
            "es": "La distancia mínima legal de 50 m en autopista rige igual para camiones > 3,5 t y autobuses.",
            "fr": "La distance minimale légale de 50 m sur autoroute s'applique autant aux autocars qu'aux poids lourds > 3,5 t.",
        },
    ),
]

ZUSATZ_L: list[dict] = [
    q(
        701, "CATEGORY_L", "FeV § 6 (Klasse L / T)", 3, "none", "", "bridge",
        {
            "en": "What maximum speed limits apply to agricultural tractors under German license classes L and T?",
            "de": "Welche bauartbedingten Höchstgeschwindigkeiten gelten für land- oder forstwirtschaftliche Zugmaschinen der Klassen L und T?",
            "ru": "Какие конструктивные пределы скорости действуют для тракторов категорий L и T в Германии?",
            "es": "¿Qué velocidades máximas por construcción rigen para tractores agrícolas de clases L y T?",
            "fr": "Quelles vitesses maximales par construction s'appliquent aux tracteurs agricoles des catégories L et T ?",
        },
        [
            (True, {"en": "Class L: up to 40 km/h (25 km/h with trailers); Class T: up to 60 km/h (40 km/h under age 18).", "de": "Klasse L: bis 40 km/h (mit Anhängern max. 25 km/h); Klasse T: bis 60 km/h (unter 18 Jahren bis 40 km/h).", "ru": "Категория L: до 40 км/ч (с прицепами до 25 км/ч); категория T: до 60 км/ч (до 18 лет — до 40 км/ч).", "es": "Clase L: hasta 40 km/h (25 km/h con remolques); Clase T: hasta 60 km/h (40 km/h para menores de 18).", "fr": "Catégorie L : jusqu'à 40 km/h (25 km/h avec remorques) ; Catégorie T : jusqu'à 60 km/h (40 km/h avant 18 ans)."}),
            (False, {"en": "Class L allows up to 80 km/h on Autobahnen.", "de": "Klasse L erlaubt bis zu 80 km/h auf Autobahnen.", "ru": "Категория L разрешает до 80 км/ч на автобане.", "es": "La clase L permite hasta 80 km/h en autopista.", "fr": "La catégorie L autorise jusqu'à 80 km/h sur autoroute."}),
        ],
        {
            "en": "Under FeV § 6, Class L covers agricultural tractors up to 40 km/h (25 km/h with trailers) and Class T up to 60 km/h—neither is allowed on Autobahnen (requires > 60 km/h).",
            "de": "Nach FeV § 6 gilt Klasse L bis 40 km/h (mit Anhänger 25 km/h) und Klasse T bis 60 km/h – beide dürfen nicht auf Autobahnen (> 60 km/h).",
            "ru": "По FeV § 6 категория L допускает до 40 км/ч (с прицепом 25 км/ч), категория T — до 60 км/ч; выезд на автобаны (> 60 км/ч) запрещён.",
            "es": "Según FeV § 6, L llega a 40 km/h (25 con remolque) y T a 60 km/h; ninguno puede entrar en autopista.",
            "fr": "Selon FeV § 6, L va jusqu'à 40 km/h (25 avec remorque) et T jusqu'à 60 km/h ; interdits sur autoroute.",
        },
    ),
    q(
        702, "CATEGORY_L", "StVO § 32 Abs. 1 (Fahrbahnverschmutzung)", 4, "scene3d", "tractor_mud", "bridge",
        {
            "en": "When exiting a muddy field onto a paved road with your tractor, heavy clumps of soil soil the asphalt. What MUST you do?",
            "de": "Beim Ausfahren mit dem Traktor von einem matschigen Acker verschmutzen grobe Erdklumpen die Straße. Was MÜSSEN Sie tun?",
            "ru": "При выезде на тракторе с размокшего поля на асфальт на дороге остались крупные комья грязи. Что вы ОБЯЗАНЫ сделать?",
            "es": "Al salir de un campo embarrado con el tractor deja terrones de barro sobre el asfalto. ¿Qué DEBE hacer?",
            "fr": "En sortant d'un champ boueux en tracteur, de grosses mottes salissent la route. Que DEVEZ-VOUS faire ?",
        },
        [
            (True, {"en": "Clean the road immediately and mark/secure the hazard spot until cleared (StVO § 32 Abs. 1).", "de": "Die Verschmutzung unverzüglich beseitigen und bis dahin die Gefahrenstelle ausreichend kenntlich machen (StVO § 32 Abs. 1).", "ru": "Незамедлительно очистить проезжую часть, а до окончания уборки обозначить опасный участок (StVO § 32 Abs. 1).", "es": "Limpiar la calzada de inmediato y señalizar el peligro hasta retirarlo (StVO § 32 Abs. 1).", "fr": "Nettoyer la chaussée sans délai et signaler le danger jusqu'au nettoyage complet (StVO § 32 Abs. 1)."}),
            (False, {"en": "Wait until the next rain washes the mud away.", "de": "Warten, bis der nächste Regen den Schlamm wegspült.", "ru": "Подождать, пока следующий дождь смоет грязь.", "es": "Esperar a que la próxima lluvia limpie el barro.", "fr": "Attendre que la prochaine pluie nettoie la route."}),
        ],
        {
            "en": "Wet mud on asphalt is as slippery as ice—especially for motorcycles! StVO § 32 Abs. 1 strictly obligates the polluter to warn traffic and clear the road without delay.",
            "de": "Nasser Lehm auf Asphalt wirkt wie Schmierseife – besonders lebensgefährlich für Motorräder! § 32 Abs. 1 StVO verpflichtet zur sofortigen Sicherung und Reinigung.",
            "ru": "Мокрая глина на асфальте скользкая, как лёд, и смертельно опасна для мотоциклистов! § 32 Abs. 1 StVO обязывает немедленно обозначить и убрать грязь.",
            "es": "El barro mojado sobre asfalto es tan resbaladizo como el hielo; StVO § 32 obliga a señalizarlo y limpiarlo de inmediato.",
            "fr": "La boue humide sur l'asphalte est aussi glissante que du verglas ; le StVO § 32 impose de signaler et nettoyer sans délai.",
        },
    ),
    q(
        703, "CATEGORY_L", "StVO § 5 Abs. 6 (Langsame Fahrzeuge)", 3, "none", "", "bridge",
        {
            "en": "A long line of faster vehicles builds up behind your slow tractor on a winding rural road. What does StVO § 5 Abs. 6 require?",
            "de": "Hinter Ihrem langsamen Traktor bildet sich auf einer kurvigen Landstraße eine lange Fahrzeugschlange. Was verlangt StVO § 5 Abs. 6?",
            "ru": "За вашим медленным трактором на извилистой загородной дороге собралась длинная колонна машин. Что требует StVO § 5 Abs. 6?",
            "es": "Se forma una larga cola detrás de su tractor lento en una carretera con curvas. ¿Qué exige StVO § 5 Abs. 6?",
            "fr": "Une longue file se forme derrière votre tracteur lent sur une route sinueuse. Qu'exige le StVO § 5 Abs. 6 ?",
        },
        [
            (True, {"en": "Pull over at a suitable spot (even waiting briefly) to let faster traffic pass safely.", "de": "An geeigneter Stelle möglichst weit rechts fahren und ggf. kurz warten, um schnelleren Fahrzeugen das Überholen zu ermöglichen.", "ru": "При подходящей возможности прижаться правее (и при необходимости ненадолго остановиться), чтобы пропустить скопившийся транспорт.", "es": "Apartarse en un lugar adecuado (esperando brevemente si hace falta) para dejar adelantar con seguridad.", "fr": "Se ranger à un endroit approprié (voire s'arrêter brièvement) pour laisser passer les véhicules plus rapides."}),
            (False, {"en": "Drive near the center line so nobody attempts to overtake.", "de": "Nahe der Mittellinie fahren, damit niemand überholt.", "ru": "Ехать ближе к осевой, чтобы никто не обгонял.", "es": "Circular pegado al eje para impedir adelantamientos.", "fr": "Rouler près de la ligne médiane pour empêcher les dépassements."}),
        ],
        {
            "en": "StVO § 5 Abs. 6 obligates slower vehicles to facilitate safe overtaking at suitable lay-bys so impatient drivers do not take dangerous risks.",
            "de": "Nach § 5 Abs. 6 StVO müssen langsame Fahrzeuge an geeigneter Stelle das Überholen ermöglichen – notfalls durch kurzes Warten.",
            "ru": "§ 5 Abs. 6 StVO обязывает тихоходный транспорт пропускать скопившуюся колонну в безопасных местах.",
            "es": "StVO § 5 Abs. 6 obliga a los vehículos lentos a facilitar el adelantamiento en lugares adecuados.",
            "fr": "Le StVO § 5 Abs. 6 impose aux véhicules lents de faciliter le dépassement aux endroits appropriés.",
        },
    ),
    q(
        704, "CATEGORY_L", "StVO § 22 Abs. 4 (Überstehende Ladung)", 3, "none", "", "bridge",
        {
            "en": "From what rear overhang length must protruding cargo/equipment beyond the rear lights be marked with a bright red flag (30×30 cm) or red marker board?",
            "de": "Ab welchem Überstand nach hinten über die Schlussleuchten hinaus muss Ladung mit einer hellroten Fahne (mind. 30×30 cm) oder Tafel gesichert werden?",
            "ru": "Начиная с какого выступа груза назад за задние фонари обязательно обозначать его красным флажком (30×30 см) или щитком?",
            "es": "¿A partir de qué longitud de sobresaliente trasero debe señalizarse la carga con bandera roja (30×30 cm) o placa?",
            "fr": "À partir de quel dépassement arrière au-delà des feux faut-il signaler la charge par un fanion rouge (30×30 cm) ?",
        },
        [
            (True, {"en": "More than 1.0 m beyond the rear reflectors/lights (and at night with a red lamp + reflector).", "de": "Ab mehr als 1,0 m über die Rückstrahler/Schlussleuchten hinaus (bei Dunkelheit zusätzlich mit roter Leuchte + Rückstrahler).", "ru": "Более 1,0 м за задние фонари/катафоты (а в темноте — также красным фонарём и светоотражателем).", "es": "Más de 1,0 m por detrás de los pilotos traseros (de noche también con luz roja y catadióptrico).", "fr": "Plus de 1,0 m au-delà des feux arrière (la nuit avec feu rouge + catadioptre en plus)."}),
            (False, {"en": "Only beyond 3.0 m overhang.", "de": "Erst ab 3,0 m Überstand.", "ru": "Только при выступе свыше 3,0 м.", "es": "Solo a partir de 3,0 m.", "fr": "Uniquement au-delà de 3,0 m."}),
        ],
        {
            "en": "StVO § 22 Abs. 4 requires marking any rear overhang > 1 m with a red flag/board (and red light at night); max rear overhang is 1.5 m (3 m for trips ≤ 100 km).",
            "de": "Nach § 22 Abs. 4 StVO muss ein Überstand von mehr als 1 m nach hinten mit roter Fahne/Tafel (nachts rotes Licht) gekennzeichnet werden.",
            "ru": "По § 22 Abs. 4 StVO выступ груза назад свыше 1 м обозначается красным флажком/щитком, а в темноте — дополнительно красным фонарём.",
            "es": "StVO § 22 Abs. 4 exige señalizar todo saliente trasero superior a 1 m.",
            "fr": "Le StVO § 22 Abs. 4 impose de signaler tout dépassement arrière de plus d'1 m.",
        },
    ),
]


def build_pack(
    category: str,
    title: str,
    questions: list[dict],
    time_limit_min: int,
    max_fp: int,
    max_5fp: int,
    exam_q: int,
) -> dict:
    return {
        "schema_version": 1,
        "country_iso": "DE",
        "category": category,
        "law_code": "StVO / FeV",
        "title": title,
        "time_limit_minutes": time_limit_min,
        "max_penalty_points_to_pass": max_fp,
        "max_five_point_errors": max_5fp,
        "questions_per_exam": exam_q,
        "questions": questions,
    }


def validate_pack(pack: dict, path: Path) -> list[str]:
    errs: list[str] = []
    qs = pack.get("questions", [])
    if not qs:
        return [f"{path}: empty questions array"]
    seen_ids = set()
    for idx, item in enumerate(qs):
        qid = item.get("id")
        if qid in seen_ids:
            errs.append(f"{path}: duplicate question id {qid}")
        seen_ids.add(qid)
        fp = item.get("penalty_points", 0)
        if not (2 <= fp <= 5):
            errs.append(f"{path} Q{qid}: invalid Fehlerpunkte {fp}")
        if not item.get("law_ref"):
            errs.append(f"{path} Q{qid}: missing law_ref")
        mk = item.get("media_kind", "none")
        mr = item.get("media_ref", "")
        if mk not in VALID_MEDIA_KINDS:
            errs.append(f"{path} Q{qid}: invalid media_kind {mk}")
        if mk == "sign" and mr not in VALID_SIGNS:
            errs.append(f"{path} Q{qid}: unknown DE sign code {mr}")
        for field in ("prompt", "explanation"):
            mp = item.get(field, {})
            for lang in LANGS:
                if not mp.get(lang, "").strip():
                    errs.append(f"{path} Q{qid}: missing {field}.{lang}")
        choices = item.get("choices", [])
        if not (2 <= len(choices) <= 6):
            errs.append(f"{path} Q{qid}: choice count {len(choices)} out of range 2..6")
        if not any(c.get("correct") for c in choices):
            errs.append(f"{path} Q{qid}: no correct choice")
        for ci, c in enumerate(choices):
            for lang in LANGS:
                if not c.get("text", {}).get(lang, "").strip():
                    errs.append(f"{path} Q{qid} choice[{ci}]: missing text.{lang}")
    return errs


def main() -> int:
    ap = argparse.ArgumentParser(description="Build & validate DriveSim 2 v0.7.0 German StVO TheoryExamPacks")
    ap.add_argument("--verify", action="store_true", help="Only verify existing pack.json files without overwriting")
    args = ap.parse_args()

    repo_root = Path(__file__).resolve().parents[2]
    exams_root = repo_root / "assets" / "exams" / "DE"

    packs = {
        "B":  build_pack("B",  "Germany StVO — Class B (Passenger Car)", GRUNDSTOFF + ZUSATZ_B, 45, 10, 1, 30),
        "AM": build_pack("AM", "Germany StVO — Class AM / A (Moped & Motorcycle)", GRUNDSTOFF + ZUSATZ_AM, 35, 10, 1, 20),
        "BE": build_pack("BE", "Germany StVO — Class BE (Car + Trailer)", GRUNDSTOFF + ZUSATZ_BE, 35, 10, 1, 20),
        "C":  build_pack("C",  "Germany StVO — Class C1 / C (Truck)", GRUNDSTOFF + ZUSATZ_C, 35, 10, 1, 20),
        "D":  build_pack("D",  "Germany StVO — Class D1 / D (Bus)", GRUNDSTOFF + ZUSATZ_D, 35, 10, 1, 20),
        "L":  build_pack("L",  "Germany StVO — Class L / T (Agricultural Tractor)", GRUNDSTOFF + ZUSATZ_L, 35, 10, 1, 20),
    }

    all_errors: list[str] = []
    for cat, pack in packs.items():
        out_path = exams_root / cat / "pack.json"
        if args.verify:
            loaded = json.loads(out_path.read_text(encoding="utf-8"))
            all_errors.extend(validate_pack(loaded, out_path))
        else:
            errs = validate_pack(pack, out_path)
            all_errors.extend(errs)
            if not errs:
                out_path.parent.mkdir(parents=True, exist_ok=True)
                out_path.write_text(json.dumps(pack, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
                sz = out_path.stat().st_size
                print(f"[exam-gen] Wrote {out_path.relative_to(repo_root)}: {len(pack['questions'])} questions ({sz / 1024:.1f} KiB)")

    if all_errors:
        for e in all_errors:
            print("ERROR:", e, file=sys.stderr)
        return 1
    print(f"[exam-gen] PASS: all {len(packs)} German StVO packs verified (5 languages, official Fehlerpunkte & law refs).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
