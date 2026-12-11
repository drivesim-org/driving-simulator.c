/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Guided Street Tours & Multi-Waypoint Favorite Routes Engine (v0.8.0) */

#include "drive/tours.h"

#define JSMN_STATIC
#include "jsmn/jsmn.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const ds_builtin_tour_t DS_BUILTIN_TOURS[DS_TOUR_BUILTIN_COUNT] = {
    {
        .id = "baunatal_center",
        .est_km_x10 = 34,
        .stop_count = 5,
        .title = {
            [DS_LANG_EN] = "Baunatal City & Marktplatz Tour",
            [DS_LANG_DE] = "Baunatal Innenstadt & Marktplatz-Tour",
            [DS_LANG_RU] = "Тур по центру Баунаталя и Marktplatz",
            [DS_LANG_ES] = "Tour por el centro de Baunatal y Marktplatz",
            [DS_LANG_FR] = "Circuit du centre de Baunatal et Marktplatz",
        },
        .summary = {
            [DS_LANG_EN] = "Scenic loop through Friedrich-Ebert-Allee, AquaPark, Großenritte roundabout, Zone 30 residential streets, and Am Goldacker hill.",
            [DS_LANG_DE] = "Abwechslungsreiche Stadtrunde über Friedrich-Ebert-Allee, AquaPark, Kreisverkehr Großenritte, Tempo-30-Zone und Am Goldacker.",
            [DS_LANG_RU] = "Живописный маршрут через Friedrich-Ebert-Allee, AquaPark, кольцо Großenritte, Зону 30 и подъём Am Goldacker.",
            [DS_LANG_ES] = "Recorrido panorámico por Friedrich-Ebert-Allee, AquaPark, rotonda de Großenritte, Zona 30 y la colina Am Goldacker.",
            [DS_LANG_FR] = "Boucle panoramique par Friedrich-Ebert-Allee, AquaPark, le rond-point de Großenritte, la Zone 30 et la côte Am Goldacker.",
        },
        .stops = {
            {
                .lat = 51.255815, .lon = 9.413452,
                .name = {
                    [DS_LANG_EN] = "Marktplatz & Friedrich-Ebert-Allee",
                    [DS_LANG_DE] = "Marktplatz & Friedrich-Ebert-Allee",
                    [DS_LANG_RU] = "Marktplatz и Friedrich-Ebert-Allee",
                    [DS_LANG_ES] = "Marktplatz y Friedrich-Ebert-Allee",
                    [DS_LANG_FR] = "Marktplatz et Friedrich-Ebert-Allee",
                },
                .guide = {
                    [DS_LANG_EN] = "Start in central Baunatal by the Town Hall and cobblestone median boulevard. Watch for KVG Tram 5 and zebra crossings.",
                    [DS_LANG_DE] = "Start im Zentrum Baunatals am Rathaus und Pflaster-Mittelstreifen. Achte auf Tram 5 und Fußgängerüberwege.",
                    [DS_LANG_RU] = "Старт в центре Баунаталя у Ратуши и бульвара с брусчатой разделительной полосой. Следите за трамваем № 5 и «зебрами».",
                    [DS_LANG_ES] = "Inicio en el centro de Baunatal junto al ayuntamiento. Atención al tranvía 5 y los pasos de cebra.",
                    [DS_LANG_FR] = "Départ au centre de Baunatal près de la mairie. Surveillez le tramway 5 et les passages piétons.",
                },
            },
            {
                .lat = 51.258751, .lon = 9.406349,
                .name = {
                    [DS_LANG_EN] = "AquaPark Baunatal",
                    [DS_LANG_DE] = "AquaPark Baunatal",
                    [DS_LANG_RU] = "Аквапарк Baunatal",
                    [DS_LANG_ES] = "AquaPark Baunatal",
                    [DS_LANG_FR] = "AquaPark Baunatal",
                },
                .guide = {
                    [DS_LANG_EN] = "Passing Baunatal's popular sports and swimming complex along tree-lined urban avenues.",
                    [DS_LANG_DE] = "Vorbei am beliebten Sport- und Freizeitbad Baunatals entlang grüner Alleen.",
                    [DS_LANG_RU] = "Проезжаем мимо популярного спортивного и водного комплекса Баунаталя вдоль зелёных аллей.",
                    [DS_LANG_ES] = "Pasando por el complejo deportivo y acuático de Baunatal por avenidas arboladas.",
                    [DS_LANG_FR] = "Passage devant le complexe aquatique et sportif de Baunatal le long d'avenues arborées.",
                },
            },
            {
                .lat = 51.260815, .lon = 9.399217,
                .name = {
                    [DS_LANG_EN] = "Großenritte Roundabout",
                    [DS_LANG_DE] = "Kreisverkehr Großenritte",
                    [DS_LANG_RU] = "Кольцо Großenritte",
                    [DS_LANG_ES] = "Rotonda de Großenritte",
                    [DS_LANG_FR] = "Rond-point de Großenritte",
                },
                .guide = {
                    [DS_LANG_EN] = "German roundabout rule (StVO § 8a): yield to traffic inside the circle and signal right only when exiting.",
                    [DS_LANG_DE] = "Kreisverkehr-Regel (StVO § 8a): Vorfahrt im Kreis beachten und erst beim Ausfahren rechts blinken.",
                    [DS_LANG_RU] = "Правило немецкого кольца (StVO § 8a): уступите транспорту на круге, правый поворотник — только при выезде.",
                    [DS_LANG_ES] = "Regla alemana de rotonda (StVO § 8a): ceda el paso al interior y señalice a la derecha solo al salir.",
                    [DS_LANG_FR] = "Règle allemande du rond-point (StVO § 8a) : cédez le passage et clignotez à droite uniquement en sortant.",
                },
            },
            {
                .lat = 51.258021, .lon = 9.391986,
                .name = {
                    [DS_LANG_EN] = "Zone 30 · Kieler Straße",
                    [DS_LANG_DE] = "Tempo-30-Zone · Kieler Straße",
                    [DS_LANG_RU] = "Зона 30 · Kieler Straße",
                    [DS_LANG_ES] = "Zona 30 · Kieler Straße",
                    [DS_LANG_FR] = "Zone 30 · Kieler Straße",
                },
                .guide = {
                    [DS_LANG_EN] = "Quiet North Hessian residential neighborhood: strict 30 km/h limit and Rechts vor Links at every unsigned corner.",
                    [DS_LANG_DE] = "Ruhiges nordhessisches Wohngebiet: strikt 30 km/h und Rechts vor Links an jeder unbeschilderten Kreuzung.",
                    [DS_LANG_RU] = "Тихий жилой квартал Северного Гессена: строгий лимит 30 км/ч и правило правой руки на каждом перекрёстке.",
                    [DS_LANG_ES] = "Barrio residencial tranquilo: límite estricto de 30 km/h y prioridad a la derecha en cada esquina.",
                    [DS_LANG_FR] = "Quartier résidentiel calme : limite stricte à 30 km/h et priorité à droite à chaque carrefour.",
                },
            },
            {
                .lat = 51.259390, .lon = 9.411746,
                .name = {
                    [DS_LANG_EN] = "Am Goldacker Scenic Hill",
                    [DS_LANG_DE] = "Aussichtsberg Am Goldacker",
                    [DS_LANG_RU] = "Холм Am Goldacker (8% уклон)",
                    [DS_LANG_ES] = "Colina panorámica Am Goldacker",
                    [DS_LANG_FR] = "Côte panoramique Am Goldacker",
                },
                .guide = {
                    [DS_LANG_EN] = "8% real HVBG LiDAR hill crest overlooking Altenbauna. Tour complete — well driven!",
                    [DS_LANG_DE] = "8 % echte DGM1-Steigung mit Blick über Altenbauna. Stadtrunde abgeschlossen – gut gefahren!",
                    [DS_LANG_RU] = "Реальный подъём 8% по лазерным данным HVBG DGM1 с видом на Альтенбауну. Тур завершён!",
                    [DS_LANG_ES] = "Pendiente real del 8 % con vistas a Altenbauna. ¡Tour completado con éxito!",
                    [DS_LANG_FR] = "Pente réelle de 8 % surplombant Altenbauna. Circuit terminé avec succès !",
                },
            },
        },
    },
    {
        .id = "tram_vw_loop",
        .est_km_x10 = 48,
        .stop_count = 4,
        .title = {
            [DS_LANG_EN] = "Tram 5 & Volkswagen Werk Loop",
            [DS_LANG_DE] = "Tram-5-Korridor & VW-Werk-Runde",
            [DS_LANG_RU] = "Коридор трамвая № 5 и завод Volkswagen",
            [DS_LANG_ES] = "Corredor Tranvía 5 y Planta Volkswagen",
            [DS_LANG_FR] = "Corridor Tram 5 et Usine Volkswagen",
        },
        .summary = {
            [DS_LANG_EN] = "Follow Baunatal's KVG Tram 5 corridor down to the massive Volkswagen Kassel plant in Altenbauna and loop back to Marktplatz.",
            [DS_LANG_DE] = "Entlang der KVG-Tramlinie 5 zum großen Volkswagen-Werk Kassel in Baunatal und zurück zum Marktplatz.",
            [DS_LANG_RU] = "Прокатитесь вдоль линии трамвая KVG № 5 к крупнейшему заводу Volkswagen Werk в Баунатале и вернитесь на Marktplatz.",
            [DS_LANG_ES] = "Siga la línea 5 del tranvía hasta la planta Volkswagen de Baunatal y regrese a Marktplatz.",
            [DS_LANG_FR] = "Longez le corridor du tramway 5 jusqu'à l'usine Volkswagen de Baunatal puis revenez à Marktplatz.",
        },
        .stops = {
            {
                .lat = 51.255815, .lon = 9.413452,
                .name = {
                    [DS_LANG_EN] = "Baunatal City Center",
                    [DS_LANG_DE] = "Baunatal Stadtmitte",
                    [DS_LANG_RU] = "Центр Баунаталя",
                    [DS_LANG_ES] = "Centro de Baunatal",
                    [DS_LANG_FR] = "Centre-ville de Baunatal",
                },
                .guide = {
                    [DS_LANG_EN] = "Departing Stadtmitte along the NVV/KVG transit hub. Remember StVO § 20 near buses with flashing hazard lights.",
                    [DS_LANG_DE] = "Abfahrt Stadtmitte am NVV-/KVG-Knotenpunkt. Denke an StVO § 20 bei Bussen mit Warnblinker.",
                    [DS_LANG_RU] = "Выезд из центра мимо узла остановок NVV/KVG. Помните о StVO § 20 рядом с автобусом с аварийкой.",
                    [DS_LANG_ES] = "Saliendo del nodo de transporte NVV/KVG. Recuerde StVO § 20 junto a autobuses con intermitentes.",
                    [DS_LANG_FR] = "Départ du pôle de transport NVV/KVG. Respectez la règle StVO § 20 près des bus en feux de détresse.",
                },
            },
            {
                .lat = 51.257180, .lon = 9.414850,
                .name = {
                    [DS_LANG_EN] = "KVG Tram 5 Crossing",
                    [DS_LANG_DE] = "KVG Tram-5-Strecke",
                    [DS_LANG_RU] = "Пересечение с трамваем № 5",
                    [DS_LANG_ES] = "Cruce del Tranvía 5",
                    [DS_LANG_FR] = "Passage du Tramway 5",
                },
                .guide = {
                    [DS_LANG_EN] = "Share the street safely with Kassel's iconic yellow-slate Tram 5 connecting Baunatal directly to Kassel city center.",
                    [DS_LANG_DE] = "Gemeinsamer Straßenraum mit der gelb-grauen KVG Tram 5 auf der Verbindung nach Kassel.",
                    [DS_LANG_RU] = "Совместный участок с фирменным жёлтым трамваем KVG № 5, соединяющим Баунаталь с центром Касселя.",
                    [DS_LANG_ES] = "Comparta la vía con el emblemático tranvía 5 de Kassel que conecta Baunatal con la ciudad.",
                    [DS_LANG_FR] = "Partagez la chaussée avec l'emblématique tramway 5 reliant Baunatal au centre de Cassel.",
                },
            },
            {
                .lat = 51.244234, .lon = 9.439164,
                .name = {
                    [DS_LANG_EN] = "Volkswagen Werk Baunatal",
                    [DS_LANG_DE] = "Volkswagen Werk Baunatal",
                    [DS_LANG_RU] = "Завод Volkswagen Baunatal",
                    [DS_LANG_ES] = "Planta Volkswagen Baunatal",
                    [DS_LANG_FR] = "Usine Volkswagen Baunatal",
                },
                .guide = {
                    [DS_LANG_EN] = "Approaching Volkswagen's second-largest plant in Germany — watch for heavy logistics truck traffic!",
                    [DS_LANG_DE] = "Am zweitgrößten VW-Werk Deutschlands – hier ist besonders viel Lkw-Werksverkehr unterwegs.",
                    [DS_LANG_RU] = "Второй по величине завод Volkswagen в Германии — будьте внимательны к грузовому трафику!",
                    [DS_LANG_ES] = "Segunda mayor planta de Volkswagen en Alemania: mucha circulación de camiones logísticos.",
                    [DS_LANG_FR] = "Deuxième plus grande usine Volkswagen d'Allemagne : attention au trafic poids lourds.",
                },
            },
            {
                .lat = 51.255815, .lon = 9.413452,
                .name = {
                    [DS_LANG_EN] = "Return to Marktplatz",
                    [DS_LANG_DE] = "Zurück am Marktplatz",
                    [DS_LANG_RU] = "Возвращение на Marktplatz",
                    [DS_LANG_ES] = "Regreso a Marktplatz",
                    [DS_LANG_FR] = "Retour à Marktplatz",
                },
                .guide = {
                    [DS_LANG_EN] = "Back at Baunatal Marktplatz! Industrial & transit loop complete.",
                    [DS_LANG_DE] = "Zurück am Baunataler Marktplatz! Industrie- und ÖPNV-Runde erfolgreich beendet.",
                    [DS_LANG_RU] = "Снова на площади Marktplatz! Маршрут по промышленному и трамвайному кольцу завершён.",
                    [DS_LANG_ES] = "De vuelta en Marktplatz. ¡Circuito industrial y de tranvía completado!",
                    [DS_LANG_FR] = "De retour à Marktplatz ! Boucle industrielle et tramway terminée.",
                },
            },
        },
    },
    {
        .id = "kassel_royal",
        .est_km_x10 = 124,
        .stop_count = 4,
        .title = {
            [DS_LANG_EN] = "Kassel Wilhelmshöhe & Orangerie Grand Tour",
            [DS_LANG_DE] = "Kassel Wilhelmshöhe & Orangerie Große Tour",
            [DS_LANG_RU] = "Большой тур в Кассель: Wilhelmshöhe и Orangerie",
            [DS_LANG_ES] = "Gran Tour Kassel: Wilhelmshöhe y Orangerie",
            [DS_LANG_FR] = "Grand Tour de Cassel : Wilhelmshöhe et Orangerie",
        },
        .summary = {
            [DS_LANG_EN] = "Grand cross-city drive from Baunatal via the A49 motorway corridor up to UNESCO Schloss Wilhelmshöhe, Stadthalle, and baroque Orangerie.",
            [DS_LANG_DE] = "Überland- und Stadttour von Baunatal über die A49 zum UNESCO-Schloss Wilhelmshöhe, zur Stadthalle und zur barocken Orangerie.",
            [DS_LANG_RU] = "Большой междугородний тур из Баунаталя через развязку A49 к дворцу UNESCO Wilhelmshöhe, Stadthalle и парку Orangerie.",
            [DS_LANG_ES] = "Gran ruta de Baunatal por la autopista A49 hasta el Palacio Wilhelmshöhe (UNESCO), Stadthalle y la Orangerie.",
            [DS_LANG_FR] = "Grand parcours de Baunatal via l'autoroute A49 jusqu'au château UNESCO Wilhelmshöhe, Stadthalle et l'Orangerie.",
        },
        .stops = {
            {
                .lat = 51.279208, .lon = 9.405293,
                .name = {
                    [DS_LANG_EN] = "A49 Motorway Approach",
                    [DS_LANG_DE] = "A49 Autobahnauffahrt",
                    [DS_LANG_RU] = "Развязка автобана A49",
                    [DS_LANG_ES] = "Acceso Autopista A49",
                    [DS_LANG_FR] = "Accès Autoroute A49",
                },
                .guide = {
                    [DS_LANG_EN] = "Heading north from Baunatal toward Kassel along the A49 corridor. Keep right and maintain safe half-speedometer distance.",
                    [DS_LANG_DE] = "Richtung Norden nach Kassel entlang der A49. Rechtsfahrgebot und halben Tacho Abstand einhalten.",
                    [DS_LANG_RU] = "Движемся на север к Касселю вдоль коридора A49. Держитесь правого ряда и соблюдайте дистанцию «полспидометра».",
                    [DS_LANG_ES] = "Rumbo norte hacia Kassel por el corredor A49. Mantenga la derecha y la distancia de seguridad.",
                    [DS_LANG_FR] = "Cap au nord vers Cassel le long de l'A49. Restez à droite et gardez la distance de sécurité.",
                },
            },
            {
                .lat = 51.314938, .lon = 9.416319,
                .name = {
                    [DS_LANG_EN] = "Museum Schloss Wilhelmshöhe",
                    [DS_LANG_DE] = "Schloss Wilhelmshöhe (UNESCO)",
                    [DS_LANG_RU] = "Дворец Schloss Wilhelmshöhe (ЮНЕСКО)",
                    [DS_LANG_ES] = "Palacio Wilhelmshöhe (UNESCO)",
                    [DS_LANG_FR] = "Château Wilhelmshöhe (UNESCO)",
                },
                .guide = {
                    [DS_LANG_EN] = "Foot of the UNESCO World Heritage Bergpark Wilhelmshöhe with classicist palace vistas and famous Rembrandt gallery.",
                    [DS_LANG_DE] = "Am UNESCO-Welterbe Bergpark Wilhelmshöhe mit dem klassizistischen Schloss und berühmter Gemäldegalerie.",
                    [DS_LANG_RU] = "У подножия парка Бергпарк Вильгельмсхёэ (объект ЮНЕСКО) с классицистическим дворцом и картинной галереей.",
                    [DS_LANG_ES] = "A los pies del Bergpark Wilhelmshöhe, Patrimonio de la Humanidad por la UNESCO.",
                    [DS_LANG_FR] = "Au pied du Bergpark Wilhelmshöhe, classé au patrimoine mondial de l'UNESCO.",
                },
            },
            {
                .lat = 51.316220, .lon = 9.459700,
                .name = {
                    [DS_LANG_EN] = "Kongress Palais · Stadthalle Kassel",
                    [DS_LANG_DE] = "Kongress Palais · Stadthalle Kassel",
                    [DS_LANG_RU] = "Kongress Palais · Stadthalle Кассель",
                    [DS_LANG_ES] = "Kongress Palais · Stadthalle Kassel",
                    [DS_LANG_FR] = "Kongress Palais · Stadthalle Cassel",
                },
                .guide = {
                    [DS_LANG_EN] = "Cruising down Wilhelmshöher Allee past Kassel's historic 1914 Stadthalle and tree-lined urban boulevards.",
                    [DS_LANG_DE] = "Über die Wilhelmshöher Allee vorbei an der historischen Stadthalle von 1914 Richtung Innenstadt.",
                    [DS_LANG_RU] = "Спускаемся по аллее Wilhelmshöher Allee мимо исторического здания Stadthalle 1914 года.",
                    [DS_LANG_ES] = "Descendiendo por Wilhelmshöher Allee junto a la histórica Stadthalle de 1914.",
                    [DS_LANG_FR] = "Descente de la Wilhelmshöher Allee devant l'historique Stadthalle de 1914.",
                },
            },
            {
                .lat = 51.309977, .lon = 9.501560,
                .name = {
                    [DS_LANG_EN] = "Orangerie & Karlsaue Park",
                    [DS_LANG_DE] = "Orangerie & Staatspark Karlsaue",
                    [DS_LANG_RU] = "Оранжерея и парк Karlsaue",
                    [DS_LANG_ES] = "Orangerie y Parque Karlsaue",
                    [DS_LANG_FR] = "Orangerie et Parc Karlsaue",
                },
                .guide = {
                    [DS_LANG_EN] = "Arrived at Kassel's baroque Orangerie along the Fulda riverbanks. Grand Tour complete!",
                    [DS_LANG_DE] = "Ankunft an der barocken Kasseler Orangerie an der Fulda. Große Tour abgeschlossen!",
                    [DS_LANG_RU] = "Финиш у барочной Оранжереи на берегу Фульды в Касселе. Большой тур завершён!",
                    [DS_LANG_ES] = "Llegada a la Orangerie barroca junto al río Fulda. ¡Gran Tour completado!",
                    [DS_LANG_FR] = "Arrivée à l'Orangerie baroque au bord de la Fulda. Grand Tour terminé !",
                },
            },
        },
    },
    {
        .id = "driving_school_check",
        .est_km_x10 = 56,
        .stop_count = 5,
        .title = {
            [DS_LANG_EN] = "Fahrschule Exam Prep Route (StVO)",
            [DS_LANG_DE] = "Fahrschul-Prüfungsroute Baunatal (StVO)",
            [DS_LANG_RU] = "Экзаменационный маршрут автошколы (StVO)",
            [DS_LANG_ES] = "Ruta de examen de autoescuela (StVO)",
            [DS_LANG_FR] = "Parcours d'examen auto-école (StVO)",
        },
        .summary = {
            [DS_LANG_EN] = "Covers every classic TÜV practical test checkpoint: Zone 30 Rechts vor Links, roundabout, 8% hill start, A49 ramp, and Marktplatz.",
            [DS_LANG_DE] = "Alle klassischen TÜV-Prüfungspunkte auf einer Runde: Tempo-30-Zone, Kreisverkehr, 8-%-Steigung, A49-Auffahrt und Marktplatz.",
            [DS_LANG_RU] = "Все ключевые точки практического экзамена TÜV на одном маршруте: Зона 30, кольцо, подъём 8%, выезд на A49 и Marktplatz.",
            [DS_LANG_ES] = "Todos los puntos clásicos del examen práctico TÜV: Zona 30, rotonda, rampa del 8 %, acceso A49 y Marktplatz.",
            [DS_LANG_FR] = "Tous les points clés de l'examen pratique TÜV : Zone 30, rond-point, côte à 8 %, bretelle A49 et Marktplatz.",
        },
        .stops = {
            {
                .lat = 51.258021, .lon = 9.391986,
                .name = {
                    [DS_LANG_EN] = "Checkpoint 1 · Zone 30 RvL",
                    [DS_LANG_DE] = "Station 1 · Tempo-30-Zone RvL",
                    [DS_LANG_RU] = "Точка 1 · Зона 30 (правая рука)",
                    [DS_LANG_ES] = "Punto 1 · Zona 30",
                    [DS_LANG_FR] = "Étape 1 · Zone 30",
                },
                .guide = {
                    [DS_LANG_EN] = "Demonstrate calm 30 km/h speed discipline and slow down before every unsigned right-hand street.",
                    [DS_LANG_DE] = "Zeige ruhige 30-km/h-Disziplin und werde vor jeder unbeschilderten Straße von rechts bremsbereit.",
                    [DS_LANG_RU] = "Держите ровно до 30 км/ч и притормаживайте перед каждым нерегулируемым примыканием справа.",
                    [DS_LANG_ES] = "Mantenga disciplina a 30 km/h y reduzca antes de cada calle sin señal por la derecha.",
                    [DS_LANG_FR] = "Respectez 30 km/h et ralentissez avant chaque rue non signalée venant de droite.",
                },
            },
            {
                .lat = 51.260815, .lon = 9.399217,
                .name = {
                    [DS_LANG_EN] = "Checkpoint 2 · Roundabout",
                    [DS_LANG_DE] = "Station 2 · Kreisverkehr",
                    [DS_LANG_RU] = "Точка 2 · Круговое движение",
                    [DS_LANG_ES] = "Punto 2 · Rotonda",
                    [DS_LANG_FR] = "Étape 2 · Rond-point",
                },
                .guide = {
                    [DS_LANG_EN] = "Check left shoulder and cyclists before entering, signal right cleanly before your exit.",
                    [DS_LANG_DE] = "Schulterblick und Radfahrer beim Einfahren beachten, vor der Ausfahrt rechtzeitig rechts blinken.",
                    [DS_LANG_RU] = "Проверьте велосипедистов при въезде и чётко включите правый поворотник перед съездом.",
                    [DS_LANG_ES] = "Revise ciclistas al entrar y señalice a la derecha antes de salir.",
                    [DS_LANG_FR] = "Contrôlez les cyclistes à l'entrée et clignotez à droite avant votre sortie.",
                },
            },
            {
                .lat = 51.259390, .lon = 9.411746,
                .name = {
                    [DS_LANG_EN] = "Checkpoint 3 · 8% Hill Control",
                    [DS_LANG_DE] = "Station 3 · 8-%-Steigung",
                    [DS_LANG_RU] = "Точка 3 · Подъём 8%",
                    [DS_LANG_ES] = "Punto 3 · Pendiente del 8 %",
                    [DS_LANG_FR] = "Étape 3 · Côte à 8 %",
                },
                .guide = {
                    [DS_LANG_EN] = "Smooth hill climb and controlled downhill braking without exceeding the posted urban speed limit.",
                    [DS_LANG_DE] = "Sauberes Bergauffahren und kontrolliertes Bremsen bergab ohne Geschwindigkeitsüberschreitung.",
                    [DS_LANG_RU] = "Уверенный подъём и контролируемый спуск без превышения городского лимита скорости.",
                    [DS_LANG_ES] = "Ascenso suave y frenado controlado en descenso sin superar el límite urbano.",
                    [DS_LANG_FR] = "Montée fluide et freinage maîtrisé en descente sans dépasser la limite urbaine.",
                },
            },
            {
                .lat = 51.279208, .lon = 9.405293,
                .name = {
                    [DS_LANG_EN] = "Checkpoint 4 · A49 Ramp",
                    [DS_LANG_DE] = "Station 4 · A49-Auffahrt",
                    [DS_LANG_RU] = "Точка 4 · Въезд на A49",
                    [DS_LANG_ES] = "Punto 4 · Acceso A49",
                    [DS_LANG_FR] = "Étape 4 · Bretelle A49",
                },
                .guide = {
                    [DS_LANG_EN] = "Accelerate decisively on the merging lane, check mirrors + shoulder (Schulterblick), and signal left.",
                    [DS_LANG_DE] = "Auf dem Beschleunigungsstreifen zügig beschleunigen, Spiegel + Schulterblick und links blinken.",
                    [DS_LANG_RU] = "Энергичный разгон по полосе разгона, зеркала + взгляд через плечо (Schulterblick) и левый поворотник.",
                    [DS_LANG_ES] = "Acelere en el carril de incorporación, revise espejos + ángulo muerto y señalice a la izquierda.",
                    [DS_LANG_FR] = "Accélérez sur la voie d'insertion, contrôlez rétroviseurs + angle mort et clignotez à gauche.",
                },
            },
            {
                .lat = 51.255815, .lon = 9.413452,
                .name = {
                    [DS_LANG_EN] = "Finish · Marktplatz Baunatal",
                    [DS_LANG_DE] = "Ziel · Marktplatz Baunatal",
                    [DS_LANG_RU] = "Финиш · Marktplatz Baunatal",
                    [DS_LANG_ES] = "Meta · Marktplatz Baunatal",
                    [DS_LANG_FR] = "Arrivée · Marktplatz Baunatal",
                },
                .guide = {
                    [DS_LANG_EN] = "All 5 German driving-school exam checkpoints completed!",
                    [DS_LANG_DE] = "Alle 5 Fahrschul-Prüfungspunkte erfolgreich absolviert!",
                    [DS_LANG_RU] = "Все 5 контрольных точек экзаменационного маршрута успешно пройдены!",
                    [DS_LANG_ES] = "¡Los 5 puntos del recorrido de examen completados!",
                    [DS_LANG_FR] = "Les 5 étapes du parcours d'examen auto-école sont terminées !",
                },
            },
        },
    },
};

const ds_builtin_tour_t *ds_tour_builtin_get(size_t index) {
    if (index >= DS_TOUR_BUILTIN_COUNT) return nullptr;
    return &DS_BUILTIN_TOURS[index];
}

size_t ds_tour_builtin_count(void) {
    return DS_TOUR_BUILTIN_COUNT;
}

int ds_tour_builtin_find_by_id(const char *id) {
    if (id == nullptr) return -1;
    for (size_t i = 0U; i < DS_TOUR_BUILTIN_COUNT; ++i) {
        if (strcmp(DS_BUILTIN_TOURS[i].id, id) == 0) return (int)i;
    }
    return -1;
}

void ds_tour_runner_init(ds_tour_runner_t *tr) {
    if (tr == nullptr) return;
    *tr = (ds_tour_runner_t){};
}

void ds_tour_runner_stop(ds_tour_runner_t *tr) {
    if (tr == nullptr) return;
    *tr = (ds_tour_runner_t){};
}

static void copy_str_safe(char *dst, size_t cap, const char *src) {
    if (dst == nullptr || cap == 0U) return;
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1U;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

ds_result_t ds_tour_runner_start_builtin(
    ds_tour_runner_t *tr,
    size_t tour_idx,
    ds_lang_t lang,
    bool auto_drive
) {
    if (tr == nullptr || tour_idx >= DS_TOUR_BUILTIN_COUNT) return DS_ERR_INVALID_ARG;
    if ((uint8_t)lang >= DS_LANG_COUNT) lang = DS_LANG_EN;

    const ds_builtin_tour_t *bt = &DS_BUILTIN_TOURS[tour_idx];
    *tr = (ds_tour_runner_t){};
    tr->kind = DS_TOUR_KIND_STREET_TOUR;
    tr->state = DS_TOUR_RUNNING;
    copy_str_safe(tr->tour_id, sizeof(tr->tour_id), bt->id);
    copy_str_safe(tr->title, sizeof(tr->title), bt->title[lang]);
    tr->stop_count = bt->stop_count;
    for (uint8_t i = 0U; i < bt->stop_count && i < DS_TOUR_MAX_STOPS; ++i) {
        tr->stops[i].lat = bt->stops[i].lat;
        tr->stops[i].lon = bt->stops[i].lon;
        copy_str_safe(tr->stops[i].name, sizeof(tr->stops[i].name), bt->stops[i].name[lang]);
        copy_str_safe(tr->stops[i].guide, sizeof(tr->stops[i].guide), bt->stops[i].guide[lang]);
    }
    tr->current_stop = (tr->stop_count > 1U) ? 1U : 0U;
    tr->auto_drive_requested = auto_drive;
    tr->need_teleport_start = true;
    tr->need_compute_leg = true;
    tr->stop_arrived_pulse = true; /* Announce starting landmark immediately */
    copy_str_safe(tr->arrived_stop_name, sizeof(tr->arrived_stop_name), tr->stops[0].name);
    copy_str_safe(tr->arrived_stop_guide, sizeof(tr->arrived_stop_guide), tr->stops[0].guide);
    return DS_OK;
}

static bool jsmn_eq(const char *js, const jsmntok_t *tok, const char *s) {
    size_t sl = strlen(s);
    return tok->type == JSMN_STRING &&
           (size_t)(tok->end - tok->start) == sl &&
           memcmp(js + tok->start, s, sl) == 0;
}

static void jsmn_copy_str(const char *js, const jsmntok_t *tok, char *dst, size_t cap) {
    if (dst == nullptr || cap == 0U) return;
    if (tok == nullptr || tok->end <= tok->start) {
        dst[0] = '\0';
        return;
    }
    size_t out = 0U;
    for (int i = tok->start; i < tok->end && out + 1U < cap; ++i) {
        char c = js[i];
        if (c == '\\' && i + 1 < tok->end) {
            char nx = js[++i];
            if (nx == 'n') dst[out++] = ' ';
            else if (nx == '"' || nx == '\\' || nx == '/') dst[out++] = nx;
            else dst[out++] = nx;
        } else {
            dst[out++] = c;
        }
    }
    dst[out] = '\0';
}

static int jsmn_skip(const jsmntok_t *toks, int n, int idx) {
    if (idx >= n) return n;
    int end = toks[idx].end;
    int cur = idx + 1;
    while (cur < n && toks[cur].start < end) cur++;
    return cur;
}

ds_result_t ds_tour_runner_start_custom_json(
    ds_tour_runner_t *tr,
    const char *json,
    size_t len,
    bool teleport_start
) {
    if (tr == nullptr || json == nullptr || len < 4U) return DS_ERR_INVALID_ARG;

    jsmn_parser p;
    jsmn_init(&p);
    jsmntok_t toks[256];
    int n = jsmn_parse(&p, json, len, toks, (unsigned int)DS_ARRAY_LEN(toks));
    if (n < 1 || toks[0].type != JSMN_OBJECT) return DS_ERR_FORMAT;

    ds_tour_runner_t tmp = {};
    tmp.kind = DS_TOUR_KIND_FAV_ROUTE;
    copy_str_safe(tmp.tour_id, sizeof(tmp.tour_id), "custom");
    copy_str_safe(tmp.title, sizeof(tmp.title), "Favorite Route");

    int i = 1;
    while (i < n && toks[i].start < toks[0].end) {
        int val = i + 1;
        if (val >= n) break;
        if (jsmn_eq(json, &toks[i], "id")) {
            jsmn_copy_str(json, &toks[val], tmp.tour_id, sizeof(tmp.tour_id));
        } else if (jsmn_eq(json, &toks[i], "name")) {
            jsmn_copy_str(json, &toks[val], tmp.title, sizeof(tmp.title));
        } else if (jsmn_eq(json, &toks[i], "auto")) {
            tmp.auto_drive_requested = (toks[val].type == JSMN_PRIMITIVE && json[toks[val].start] == 't');
        } else if (jsmn_eq(json, &toks[i], "stops") && toks[val].type == JSMN_ARRAY) {
            int si = val + 1;
            while (si < n && toks[si].start < toks[val].end && tmp.stop_count < DS_TOUR_MAX_STOPS) {
                if (toks[si].type == JSMN_OBJECT) {
                    ds_tour_stop_t st = {};
                    bool has_lat = false, has_lon = false;
                    int ki = si + 1;
                    while (ki < n && toks[ki].start < toks[si].end) {
                        int kv = ki + 1;
                        if (kv >= n) break;
                        if (jsmn_eq(json, &toks[ki], "lat")) {
                            st.lat = strtod(json + toks[kv].start, nullptr);
                            has_lat = true;
                        } else if (jsmn_eq(json, &toks[ki], "lon")) {
                            st.lon = strtod(json + toks[kv].start, nullptr);
                            has_lon = true;
                        } else if (jsmn_eq(json, &toks[ki], "name")) {
                            jsmn_copy_str(json, &toks[kv], st.name, sizeof(st.name));
                        } else if (jsmn_eq(json, &toks[ki], "guide")) {
                            jsmn_copy_str(json, &toks[kv], st.guide, sizeof(st.guide));
                        }
                        ki = jsmn_skip(toks, n, kv);
                    }
                    if (has_lat && has_lon && st.lat >= -90.0 && st.lat <= 90.0 && st.lon >= -180.0 && st.lon <= 180.0) {
                        if (st.name[0] == '\0') {
                            snprintf(st.name, sizeof(st.name), "Stop %u", (unsigned)(tmp.stop_count + 1U));
                        }
                        tmp.stops[tmp.stop_count++] = st;
                    }
                }
                si = jsmn_skip(toks, n, si);
            }
        }
        i = jsmn_skip(toks, n, val);
    }

    if (tmp.stop_count < 2U) return DS_ERR_INVALID_ARG;

    tmp.state = DS_TOUR_RUNNING;
    tmp.current_stop = 1U;
    tmp.need_teleport_start = teleport_start;
    tmp.need_compute_leg = true;
    tmp.stop_arrived_pulse = false;
    *tr = tmp;
    return DS_OK;
}

void ds_tour_runner_step(ds_tour_runner_t *tr, ds_latlon_t car_pos, float dt) {
    if (tr == nullptr || tr->state != DS_TOUR_RUNNING || tr->stop_count == 0U) return;

    tr->elapsed_s += dt;
    if (tr->has_last_pos) {
        double step_m = ds_geo_distance_m(tr->last_pos, car_pos);
        if (step_m > 0.05 && step_m < 80.0) {
            tr->total_driven_m += (float)step_m;
        }
    }
    tr->last_pos = car_pos;
    tr->has_last_pos = true;

    if (tr->current_stop >= tr->stop_count) {
        tr->state = DS_TOUR_COMPLETED;
        return;
    }

    const ds_tour_stop_t *dst = &tr->stops[tr->current_stop];
    double d_m = ds_geo_distance_m(car_pos, (ds_latlon_t){ dst->lat, dst->lon });
    tr->dist_to_stop_m = (float)d_m;

    if (d_m <= 28.0) {
        tr->stop_arrived_pulse = true;
        copy_str_safe(tr->arrived_stop_name, sizeof(tr->arrived_stop_name), dst->name);
        copy_str_safe(tr->arrived_stop_guide, sizeof(tr->arrived_stop_guide), dst->guide);

        if ((uint8_t)(tr->current_stop + 1U) < tr->stop_count) {
            tr->current_stop++;
            tr->need_compute_leg = true;
            const ds_tour_stop_t *next_dst = &tr->stops[tr->current_stop];
            tr->dist_to_stop_m = (float)ds_geo_distance_m(car_pos, (ds_latlon_t){ next_dst->lat, next_dst->lon });
        } else {
            tr->state = DS_TOUR_COMPLETED;
            tr->dist_to_stop_m = 0.0f;
            tr->need_compute_leg = false;
        }
    }
}

bool ds_tour_runner_skip_stop(ds_tour_runner_t *tr) {
    if (tr == nullptr || tr->state != DS_TOUR_RUNNING) return false;
    if ((uint8_t)(tr->current_stop + 1U) < tr->stop_count) {
        const ds_tour_stop_t *cur = &tr->stops[tr->current_stop];
        tr->stop_arrived_pulse = true;
        copy_str_safe(tr->arrived_stop_name, sizeof(tr->arrived_stop_name), cur->name);
        copy_str_safe(tr->arrived_stop_guide, sizeof(tr->arrived_stop_guide), cur->guide);
        tr->current_stop++;
        tr->need_compute_leg = true;
        return true;
    }
    tr->state = DS_TOUR_COMPLETED;
    tr->dist_to_stop_m = 0.0f;
    tr->need_compute_leg = false;
    return true;
}

static void append_raw(char *out, size_t cap, size_t *pos, const char *s) {
    if (s == nullptr) return;
    while (*s != '\0' && *pos + 1U < cap) {
        out[(*pos)++] = *s++;
    }
    out[*pos] = '\0';
}

static void append_json_str(char *out, size_t cap, size_t *pos, const char *s) {
    append_raw(out, cap, pos, "\"");
    if (s != nullptr) {
        while (*s != '\0' && *pos + 3U < cap) {
            unsigned char c = (unsigned char)*s++;
            if (c == '"' || c == '\\') {
                out[(*pos)++] = '\\';
                out[(*pos)++] = (char)c;
            } else if (c == '\n') {
                out[(*pos)++] = '\\';
                out[(*pos)++] = 'n';
            } else if (c >= 0x20U) {
                out[(*pos)++] = (char)c;
            }
        }
    }
    append_raw(out, cap, pos, "\"");
}

size_t ds_tour_write_catalog_json(ds_lang_t lang, char *out, size_t cap) {
    if (out == nullptr || cap < 8U) return 0U;
    if ((uint8_t)lang >= DS_LANG_COUNT) lang = DS_LANG_EN;
    size_t pos = 0U;
    out[0] = '\0';

    append_raw(out, cap, &pos, "{\"tours\":[");
    for (size_t i = 0U; i < DS_TOUR_BUILTIN_COUNT; ++i) {
        const ds_builtin_tour_t *bt = &DS_BUILTIN_TOURS[i];
        if (i > 0U) append_raw(out, cap, &pos, ",");
        append_raw(out, cap, &pos, "{\"index\":");
        char num[96];
        snprintf(num, sizeof(num), "%zu", i);
        append_raw(out, cap, &pos, num);
        append_raw(out, cap, &pos, ",\"id\":");
        append_json_str(out, cap, &pos, bt->id);
        append_raw(out, cap, &pos, ",\"km\":");
        snprintf(num, sizeof(num), "%.1f", (double)bt->est_km_x10 * 0.1);
        append_raw(out, cap, &pos, num);
        append_raw(out, cap, &pos, ",\"title\":");
        append_json_str(out, cap, &pos, bt->title[lang]);
        append_raw(out, cap, &pos, ",\"summary\":");
        append_json_str(out, cap, &pos, bt->summary[lang]);
        append_raw(out, cap, &pos, ",\"stops\":[");
        for (uint8_t s = 0U; s < bt->stop_count; ++s) {
            if (s > 0U) append_raw(out, cap, &pos, ",");
            append_raw(out, cap, &pos, "{\"name\":");
            append_json_str(out, cap, &pos, bt->stops[s].name[lang]);
            snprintf(num, sizeof(num), ",\"lat\":%.6f,\"lon\":%.6f}", bt->stops[s].lat, bt->stops[s].lon);
            append_raw(out, cap, &pos, num);
        }
        append_raw(out, cap, &pos, "]}");
    }
    append_raw(out, cap, &pos, "]}");
    return pos;
}

size_t ds_tour_write_state_json(const ds_tour_runner_t *tr, char *out, size_t cap) {
    if (out == nullptr || cap < 16U) return 0U;
    size_t pos = 0U;
    out[0] = '\0';

    if (tr == nullptr || tr->state == DS_TOUR_IDLE) {
        append_raw(out, cap, &pos, "{\"active\":false,\"state\":0}");
        return pos;
    }

    char buf[256];
    snprintf(buf, sizeof(buf),
             "{\"active\":%s,\"kind\":%u,\"state\":%u,\"stop_idx\":%u,\"stop_count\":%u,"
             "\"dist_m\":%.0f,\"elapsed_s\":%.0f,\"driven_m\":%.0f,\"arrived_pulse\":%s",
             tr->state == DS_TOUR_RUNNING ? "true" : "false",
             (unsigned)tr->kind,
             (unsigned)tr->state,
             (unsigned)tr->current_stop,
             (unsigned)tr->stop_count,
             (double)tr->dist_to_stop_m,
             (double)tr->elapsed_s,
             (double)tr->total_driven_m,
             tr->stop_arrived_pulse ? "true" : "false");
    append_raw(out, cap, &pos, buf);
    append_raw(out, cap, &pos, ",\"id\":");
    append_json_str(out, cap, &pos, tr->tour_id);
    append_raw(out, cap, &pos, ",\"title\":");
    append_json_str(out, cap, &pos, tr->title);
    if (tr->current_stop < tr->stop_count) {
        append_raw(out, cap, &pos, ",\"next_name\":");
        append_json_str(out, cap, &pos, tr->stops[tr->current_stop].name);
        append_raw(out, cap, &pos, ",\"next_guide\":");
        append_json_str(out, cap, &pos, tr->stops[tr->current_stop].guide);
    }
    append_raw(out, cap, &pos, ",\"arrived_name\":");
    append_json_str(out, cap, &pos, tr->arrived_stop_name);
    append_raw(out, cap, &pos, ",\"arrived_guide\":");
    append_json_str(out, cap, &pos, tr->arrived_stop_guide);
    append_raw(out, cap, &pos, "}");
    return pos;
}
