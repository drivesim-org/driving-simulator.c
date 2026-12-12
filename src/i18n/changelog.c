/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Multilingual version history ("What's new") */

#include "i18n/changelog.h"

static const ds_changelog_entry_t DS_CHANGELOG[] = {
    {
        .version = "0.8.1",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.8.1 — Full Kassel & Baunatal High-Detail 3D Map + Complete Modern Vehicle Redesign",
            [DS_LANG_DE] = "v0.8.1 — Komplette hochdetaillierte 3D-Karte Kassel & Baunatal + Modernes Redesign aller 3D-Fahrzeuge",
            [DS_LANG_RU] = "v0.8.1 — Полная высокодетализированная 3D-карта всего Касселя и Баунаталя + Современный редизайн всех 3D-моделей",
            [DS_LANG_ES] = "v0.8.1 — Mapa 3D completo de alta precisión de Kassel y Baunatal + Rediseño moderno de todos los vehículos",
            [DS_LANG_FR] = "v0.8.1 — Carte 3D complète haute précision de Cassel & Baunatal + Refonte moderne de tous les véhicules 3D",
        },
        .body = {
            [DS_LANG_EN] =
                "- Complete Kassel & Baunatal High-Detail 3D Coverage: expanded the Open Data HVBG Map Builder seamlessly across all 23 Kassel districts (Mitte, Wilhelmshöhe/Herkules, Vorderer Westen, Wehlheiden, Südstadt, Bettenhausen, Waldau, Harleshausen, Kirchditmold, Jungfernkopf, Wolfsanger, Forstfeld, Nord-Holland & more) and all 7 Baunatal districts plus connecting Autobahns A49, A44 & A7 — built with 1 m DGM1 laser terrain, LoD2 3D roofs, DOP20 aerial textures, StVO signs, and KVG/NVV public transit.\n"
                "- Prioritized Tile Streaming & VRAM Eviction: center-outward tile loading with in-flight throttling and automatic GPU/RAM eviction keeps frame rates smooth on smartphones and desktops while driving anywhere across the full ~240 km² metro region.\n"
                "- Modern 3D Redesign of All Passenger Cars & AI Traffic (Class B): sculpted debadged silhouettes inspired by modern Volkswagen (Golf Mk8.5 / Tiguan) and Mercedes-Benz (C/E-Class Executive Sedan & GLC) featuring dual-lobe metallic clearcoat PBR, sky-reflecting tinted glass, continuous LED DRL & tail light bars, and multi-spoke alloy rims.\n"
                "- Modern Commercial, Transit, Two-Wheeler & Agricultural Fleet (AM/A, BE, C/CE, D, L/T): redesigned European aero cab-over truck (Actros/TGX style) and aerodynamic trailers with EU side underrun bars, modern low-floor city bus (Citaro/Lion's City style) and Kassel KVG/RegioTram articulated tram with glowing LED route displays, modern sculpted scooter & naked sport motorcycle with trellis frame and USD forks, and modern Fendt/Claas-style tractor with panoramic cab, roof LED worklights, and 3D deep-lug chevron tires.",
            [DS_LANG_DE] =
                "- Komplette 3D-Abdeckung von ganz Kassel & Baunatal: die Open-Data-HVBG-Pipeline deckt nun nahtlos alle 23 Kasseler Stadtteile (Mitte, Wilhelmshöhe/Herkules, Vorderer Westen, Wehlheiden, Südstadt, Bettenhausen, Waldau, Harleshausen, Kirchditmold, Jungfernkopf, Wolfsanger, Forstfeld, Nord-Holland u. v. m.) sowie alle 7 Baunataler Stadtteile samt A49, A44 & A7 ab – mit 1-m-DGM1-Gelände, LoD2-Dächern, DOP20-Luftbildern, StVO-Beschilderung und KVG/NVV-ÖPNV.\n"
                "- Priorisiertes Kachel-Streaming & VRAM-Freigabe: zentriertes Laden von .dsmt-Kacheln mit Request-Drosselung und automatischer GPU-/RAM-Entladung sorgt für stabile FPS auf Smartphones und Desktops im gesamten ~240-km²-Stadtgebiet.\n"
                "- Modernes 3D-Redesign aller Pkw & KI-Fahrzeuge (Klasse B): detaillierte, markenfreie Silhouetten im Stil moderner Volkswagen (Golf Mk8.5 / Tiguan) und Mercedes-Benz (C-/E-Klasse Limousine & GLC) mit Klarlack-Metallic-PBR, getönten Spiegelfenstern, durchgehenden LED-Tagfahr- und Rücklichtbändern sowie Mehrspeichen-Alufelgen.\n"
                "- Moderne Lkw, Anhänger, Busse, Trams, Zweiräder & Traktoren (AM/A, BE, C/CE, D, L/T): aerodynamischer Fernverkehrs-Lkw (Actros/TGX-Stil) mit modernen Anhängern inkl. Seitenanfahrschutz, moderner Niederflurbus (Citaro/Lion's-City-Stil) und Kasseler KVG-/RegioTram mit leuchtenden LED-Zielanzeigen, moderner Stadtroller & Sport-Motorrad mit Gitterrohrrahmen/USD-Gabel sowie moderner Traktor im Fendt-/Claas-Stil mit Panoramakabine und 3D-Stollenprofil.",
            [DS_LANG_RU] =
                "- Полная высокодетализированная 3D-карта всего Касселя и Баунаталя: пайплайн Open Data HVBG бесшовно охватывает все 23 района Касселя (Mitte, Wilhelmshöhe/Herkules, Vorderer Westen, Wehlheiden, Südstadt, Bettenhausen, Waldau, Harleshausen, Kirchditmold, Jungfernkopf, Wolfsanger, Forstfeld, Nord-Holland и др.) и все 7 районов Баунаталя вместе с автобанами A49, A44 и A7 — с лазерным рельефом DGM1, реальными 3D-крышами LoD2, аэроснимками DOP20, знаками StVO и маршрутами KVG/NVV.\n"
                "- Приоритетная потоковая подгрузка тайлов и очистка VRAM: загрузка тайлов от центра к краям с ограничением параллельных запросов и автоматической выгрузкой дальних чанков сохраняет стабильный FPS на смартфонах и ПК по всей площади ~240 км².\n"
                "- Современный 3D-редизайн всех легковых авто и AI-трафика (категория B): детальные модели без логотипов в стиле актуальных Volkswagen (Golf Mk8.5 / Tiguan) и Mercedes-Benz (седан C/E-Class и кроссовер GLC) с глянцевым металликом/лаком PBR, тонированными стёклами с отражением, светодиодными полосами ДХО/стоп-сигналов и многоспицевыми дисками.\n"
                "- Обновлён весь спецтранспорт (AM/A, BE, C/CE, D, L/T): аэродинамический европейский грузовик (в стиле Actros/TGX) и современные прицепы с боковой защитой и LED-оптикой, низкопольный городской автобус (в стиле Citaro/Lion's City) и трамвай Касселя KVG/RegioTram со светящимися LED-табло, обтекаемый скутер и спортбайк с трубчатой рамой и перевёрнутой вилкой, а также современный трактор (в стиле Fendt/Claas) с панорамной кабиной, светодиодными прожекторами и 3D-протектором шин.",
            [DS_LANG_ES] =
                "- Mapa 3D completo de alta precisión de Kassel y Baunatal: cobertura continua con Open Data HVBG (terreno DGM1 de 1 m, edificios LoD2, fotos aéreas DOP20, señales StVO y líneas KVG/NVV) para los 23 distritos de Kassel, todo Baunatal y las autopistas A49, A44 y A7.\n"
                "- Streaming priorizado de teselas y gestión de VRAM: carga desde el centro hacia fuera y liberación automática de memoria GPU/RAM para mantener FPS fluidos en móviles y PC en los ~240 km².\n"
                "- Rediseño 3D moderno de turismos y tráfico IA (Clase B): siluetas modernas sin logotipos inspiradas en Volkswagen (Golf Mk8.5 / Tiguan) y Mercedes-Benz (Clase C/E y GLC) con pintura metalizada PBR, cristales tintados reflectantes, barras LED y llantas multirradio.\n"
                "- Flota completa renovada (AM/A, BE, C/CE, D, L/T): camión europeo aerodinámico (estilo Actros/TGX) y remolques modernos, autobús urbano de piso bajo (Citaro/Lion's City) y tranvía KVG/RegioTram de Kassel con paneles LED, scooter/moto deportiva modernos y tractor agrícola estilo Fendt/Claas con cabina panorámica y neumáticos de tacos 3D.",
            [DS_LANG_FR] =
                "- Carte 3D complète haute précision de Cassel & Baunatal : couverture intégrale Open Data HVBG (relief DGM1 1 m, bâtiments LoD2, orthophotos DOP20, panneaux StVO et lignes KVG/NVV) sur les 23 quartiers de Cassel, tout Baunatal et les autoroutes A49, A44 et A7.\n"
                "- Streaming priorisé des tuiles & libération VRAM : chargement centré sur le véhicule avec limitation des requêtes et purge automatique GPU/RAM pour un FPS fluide sur mobile et PC sur ~240 km².\n"
                "- Refonte 3D moderne des voitures et du trafic IA (Catégorie B) : silhouettes modernes sans badges inspirées des Volkswagen (Golf Mk8.5 / Tiguan) et Mercedes-Benz (Classe C/E et GLC) avec peinture métallisée vernie PBR, vitres teintées, bandeaux LED et jantes multibranches.\n"
                "- Flotte utilitaire, transports, deux-roues & tracteur modernisés (AM/A, BE, C/CE, D, L/T) : camion européen aérodynamique (style Actros/TGX) et remorques profilées, bus urbain à plancher bas (Citaro/Lion's City) et tramway KVG/RegioTram de Cassel avec girouettes LED, scooter/moto sportive et tracteur style Fendt/Claas à cabine panoramique et pneus crantés 3D.",
        },
    },
    {
        .version = "0.8.0",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.8.0 — Autonomous StVO Demo Drive, Guided Street Tours & Custom Favorite Routes (All 8/8 Game Modes Unlocked)",
            [DS_LANG_DE] = "v0.8.0 — Autonome StVO-Demofahrt, Geführte Stadttouren & Eigene Favoritenrouten (Alle 8/8 Modi freigeschaltet)",
            [DS_LANG_RU] = "v0.8.0 — Автономная демо-езда по StVO, Обзорные туры по улицам и Избранные маршруты (все 8/8 режимов открыты)",
            [DS_LANG_ES] = "v0.8.0 — Conducción Demo autónoma StVO, Tours guiados por calles y Rutas favoritas (Todos los 8/8 modos activos)",
            [DS_LANG_FR] = "v0.8.0 — Conduite Démo autonome StVO, Circuits guidés en ville et Itinéraires favoris (Tous les 8/8 modes actifs)",
        },
        .body = {
            [DS_LANG_EN] =
                "- Autonomous StVO Demo Drive (Mode #2 Unlocked): new pure-C23 autonomous driving engine (src/drive/autopilot.c) smoothly follows real Baunatal-Kassel A* routes in the right-hand lane while obeying posted speed limits, slowing for corners, stopping at red StVO traffic lights, yielding to AI cars, flashing buses (§ 20), and crossing pedestrians (§ 26), signaling turns automatically, and handing control straight back the instant you touch steering or pedals (or press P).\n"
                "- Guided Street Tours (Mode #3 Unlocked): 4 curated 5-language multi-stop city tours across Baunatal & Kassel (Baunatal City & Marktplatz, Tram 5 & Volkswagen Werk Loop, Kassel UNESCO Wilhelmshöhe & Orangerie Grand Tour, and Fahrschule StVO Exam Prep Route) with live stop-by-stop guide cards, optional voice narration, and one-tap Auto-Drive Tour mode.\n"
                "- Custom Favorite Routes (Mode #7 Unlocked): build, name, save, and drive custom multi-waypoint routes persisted in localStorage, save your currently active A* route in one click, add stops directly from any 2D Fullscreen Map pin, and launch any saved route manually or with the StVO Autopilot.\n"
                "- All 8/8 Start Screen Game Modes Now Live: Free Drive, Demo Drive, Street Tour, Driving Lessons, Driving Exam, Theory Lessons, Favorite Routes, and Study are all unlocked and accessible from both the Start Screen and the compact HUD menu.",
            [DS_LANG_DE] =
                "- Autonome StVO-Demofahrt (Modus #2 freigeschaltet): neue C23-Autopilot-Engine (src/drive/autopilot.c) folgt realen A*-Routen durch Baunatal & Kassel auf der rechten Fahrspur, hält Tempolimits ein, bremst vor Kurven, stoppt an roten StVO-Ampeln, beachtet vorausfahrende Fahrzeuge, warnblinkende Busse (§ 20) und Zebrastreifen (§ 26), blinkt automatisch und übergibt bei Lenk-/Pedaleingabe (oder Taste P) sofort nahtlos an den Fahrer.\n"
                "- Geführte Stadttouren (Modus #3 freigeschaltet): 4 kuratierte 5-sprachige Mehrstopp-Touren durch Baunatal & Kassel (Innenstadt & Marktplatz, Tram 5 & VW-Werk, Kassel UNESCO Wilhelmshöhe & Orangerie, Fahrschul-Prüfungsroute) mit Live-Infokarten, optionaler Sprachansage und Auto-Drive-Modus.\n"
                "- Eigene Favoritenrouten (Modus #7 freigeschaltet): individuelle Mehrpunkt-Routen erstellen, benennen, in localStorage speichern, die aktive A*-Route per Klick sichern, Zwischenziele direkt auf der 2D-Vollbildkarte hinzufügen und jede Route selbst oder mit StVO-Autopilot fahren.\n"
                "- Alle 8/8 Spielmodi vollständig aktiv: Freie Fahrt, Demofahrt, Straßentour, Fahrstunden, Fahrprüfung, Theorieunterricht, Favoritenrouten und Lernen sind jetzt ohne Einschränkung spielbar.",
            [DS_LANG_RU] =
                "- Автономная демо-езда по StVO (режим № 2 открыт): новый C23-автопилот (src/drive/autopilot.c) плавно ведёт автомобиль в правой полосе по реальным A*-маршрутам Баунаталя и Касселя, соблюдая лимиты скорости, притормаживая перед поворотами, останавливаясь на красный свет StVO, пропуская попутный транспорт, автобусы с аварийкой (§ 20) и пешеходов на «зебрах» (§ 26), автоматически включая поворотники и мгновенно передавая управление водителю при касании руля/педалей или нажатии клавиши P.\n"
                "- Обзорные туры по улицам (режим № 3 открыт): 4 продуманных 5-язычных тура с несколькими остановками по Баунаталю и Касселю («Центр Баунаталя и Marktplatz», «Коридор трамвая № 5 и завод Volkswagen», «Большой тур в Кассель: Wilhelmshöhe и Orangerie» и «Экзаменационный маршрут автошколы StVO») с путевыми карточками, голосовой озвучкой и режимом авто-тура.\n"
                "- Избранные маршруты (режим № 7 открыт): создавайте, называйте и сохраняйте собственные маршруты с несколькими точками в localStorage, сохраняйте активный A*-маршрут в один клик, добавляйте промежуточные точки прямо с 2D-карты и проезжайте любой сохранённый маршрут вручную или с StVO-автопилотом.\n"
                "- Открыты все 8 из 8 режимов стартового экрана: Свободная езда, Демо-езда, Тур по улицам, Уроки вождения, Экзамен, Уроки теории, Избранные маршруты и Учёба полностью доступны.",
            [DS_LANG_ES] =
                "- Conducción Demo autónoma StVO (Modo #2 desbloqueado): nuevo piloto automático en C23 puro (src/drive/autopilot.c) que sigue rutas reales A* en el carril derecho respetando límites, curvas, semáforos en rojo, tráfico, autobuses (§ 20) y pasos de cebra (§ 26), con intermitentes automáticos y toma de control manual instantánea (o tecla P).\n"
                "- Tours guiados por calles (Modo #3 desbloqueado): 4 recorridos temáticos en 5 idiomas por Baunatal y Kassel con paradas narradas, tarjetas informativas y modo Auto-Drive.\n"
                "- Rutas favoritas personalizadas (Modo #7 desbloqueado): guarde rutas multipunto en localStorage, añada paradas desde el mapa 2D o guarde la ruta activa en un clic y condúzcala manualmente o con piloto automático.\n"
                "- Los 8/8 modos de juego de la pantalla inicial ya están completamente activos.",
            [DS_LANG_FR] =
                "- Conduite Démo autonome StVO (Mode #2 débloqué) : nouveau pilote automatique en C23 pur (src/drive/autopilot.c) suivant des itinéraires A* réels sur la voie de droite en respectant les limites, virages, feux rouges StVO, trafic, bus (§ 20) et passages piétons (§ 26), avec clignotants automatiques et reprise de contrôle instantanée (ou touche P).\n"
                "- Circuits guidés en ville (Mode #3 débloqué) : 4 circuits thématiques en 5 langues à Baunatal et Cassel avec étapes commentées, narration vocale et option Auto-Drive.\n"
                "- Itinéraires favoris personnalisés (Mode #7 débloqué) : créez et enregistrez vos parcours multi-étapes dans localStorage, ajoutez des étapes depuis la carte 2D et lancez-les en conduite manuelle ou autonome.\n"
                "- Les 8/8 modes de jeu de l'écran d'accueil sont désormais tous débloqués.",
        },
    },
    {
        .version = "0.7.0",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.7.0 — Modular Theoretical Exam Engine (TheoryExamPack), Official German StVO Lessons, Smart Study & TÜV Mock Exam",
            [DS_LANG_DE] = "v0.7.0 — Modulares Theorieprüfungs-System (TheoryExamPack), StVO-Lektionen, Smart-Lernen & TÜV-Prüfungssimulation",
            [DS_LANG_RU] = "v0.7.0 — Модульный движок теоретического экзамена (TheoryExamPack), Уроки теории StVO, Учёба и симуляция экзамена TÜV",
            [DS_LANG_ES] = "v0.7.0 — Motor modular de examen teórico (TheoryExamPack), Clases de teoría StVO, Estudio inteligente y simulacro TÜV",
            [DS_LANG_FR] = "v0.7.0 — Moteur modulaire d'examen théorique (TheoryExamPack), Cours de code StVO, Étude intelligente et examen blanc TÜV",
        },
        .body = {
            [DS_LANG_EN] =
                "- Pure C23 Modular TheoryExamPack Engine: implemented a zero-dependency JSON loader and grading engine (src/exam/exam_pack.c) loading external country & category packs (assets/exams/<ISO>/<category>/pack.json) without recompiling the simulator — ready for community packs across any country.\n"
                "- Complete 5-Language German StVO / FeV Question Packs for All License Categories: authored authentic, legally cited packs for Class B (36 questions / 30-question exam) plus AM/A, BE, C1/C, D1/D, and L/T (24 questions each) covering Right of Way, StVO Signs, Speed & Stopping Distance Formulas, Public Transit & Pedestrians (§ 20/§ 26), Intersections & Rettungsgasse, Weather & Night, Safety/Eco, and class-specific Zusatzstoff in EN, DE, RU, ES & FR.\n"
                "- Unlocked 'Theory Lessons' & 'Study' Game Modes + Official TÜV/DEKRA Mock Exam: learn topic-by-topic with instant StVO explanations, train weak & missed questions in Smart Study with persistent localStorage mastery tracking, or take a timed 45-minute mock exam graded by exact German FeV Fehlerpunkte rules (≤ 10 FP to pass, automatic fail on two 5-point questions wrong).\n"
                "- Visual StVO Signs, Interactive Traffic Diagrams & 'Practice in 3D →': questions display official StVO sign graphics from the DE atlas or top-down vector intersection diagrams, and link straight to matching real 3D locations in Baunatal (Zone 30, roundabout, Marktplatz, tram corridor, bridges & ramps) — all cached offline via PWA.",
            [DS_LANG_DE] =
                "- Modulares C23-TheoryExamPack-System: neuer JSON-Loader und Bewertungs-Engine in reinem C23 (src/exam/exam_pack.c) lädt externe Länder- und Klassenpakete (assets/exams/<ISO>/<Klasse>/pack.json) ohne Neukompilierung des Simulators.\n"
                "- Vollständige 5-sprachige deutsche StVO-/FeV-Fragenpakete für alle Führerscheinklassen: juristisch fundierte Pakete für Klasse B (36 Fragen / 30-Fragen-Prüfung) sowie AM/A, BE, C1/C, D1/D und L/T (je 24 Fragen) zu Vorfahrt, Verkehrszeichen, Faustformel/Abstand, ÖPNV (§ 20), Kreuzungen & Rettungsgasse, Wetter/Nacht, Technik/Umwelt und Klassenspezifischem Zusatzstoff in EN, DE, RU, ES & FR.\n"
                "- Freigeschaltete Spielmodi „Theorieunterricht“ & „Lernen“ + offizielle TÜV-/DEKRA-Prüfungssimulation: Themen-Lektionen mit sofortiger StVO-Erklärung, adaptives Smart-Lernen mit dauerhaftem Lernstand und Fehlerfragen-Drill (localStorage) sowie 45-Minuten-Prüfungssimulation nach exakter deutscher FeV-Regel (max. 10 Fehlerpunkte, zwei 5-Punkte-Fragen falsch = nicht bestanden).\n"
                "- StVO-Verkehrszeichen, interaktive Verkehrssituationen & „In 3D üben →“: Fragen zeigen offizielle StVO-Schilder oder übersichtliche Vektor-Kreuzungsdiagramme und springen per Klick direkt an passende reale 3D-Übungsorte in Baunatal – vollständig offlinefähig per PWA.",
            [DS_LANG_RU] =
                "- Модульный C23-движок TheoryExamPack: реализован парсер внешних JSON-пакетов (src/exam/exam_pack.c) по схеме assets/exams/<ISO>/<категория>/pack.json без перекомпиляции движка — позволяет добавлять билеты для любых стран и категорий.\n"
                "- Полные 5-язычные немецкие пакеты StVO / FeV для всех категорий прав: подготовлены юридически точные билеты с ссылками на параграфы StVO для категории B (36 вопросов / экзамен из 30 вопросов), а также AM/A, BE, C1/C, D1/D и L/T (по 24 вопроса) по приоритету, знакам, формулам тормозного пути, автобусам/трамваям (§ 20), перекрёсткам, Rettungsgasse, погоде и спецвопросам категорий на EN, DE, RU, ES и FR.\n"
                "- Разблокированы режимы «Уроки теории» и «Учёба» + симуляция экзамена TÜV/DEKRA: пошаговые уроки по темам с мгновенными пояснениями StVO, умная тренировка слабых и ошибочных вопросов с сохранением прогресса в localStorage и официальный экзамен на 45 минут по точным немецким правилам Fehlerpunkte (до 10 штрафных баллов, но 2 ошибки по 5 баллов = автоматический незачёт).\n"
                "- Знаки StVO, схемы перекрёстков и «Отработать в 3D →»: вопросы показывают официальные знаки из атласа DE или наглядные векторные схемы ситуаций и позволяют одним нажатием перейти на реальный 3D-участок Баунаталя (Зона 30, кольцо, Marktplatz, трамвай, мост) — с полной офлайн-поддержкой PWA.",
            [DS_LANG_ES] =
                "- Motor modular TheoryExamPack en C23 puro: nuevo cargador JSON y evaluador (src/exam/exam_pack.c) para paquetes externos (assets/exams/<ISO>/<categoría>/pack.json) sin recompilar el simulador.\n"
                "- Paquetes oficiales StVO / FeV en 5 idiomas para todas las clases: Clase B (36 preguntas / simulacro de 30) más AM/A, BE, C1/C, D1/D y L/T (24 preguntas cada uno) con citas legales StVO, puntos de penalización (Fehlerpunkte) y explicaciones completas en EN, DE, RU, ES y FR.\n"
                "- Modos «Clases de teoría» y «Estudio» desbloqueados + Simulacro TÜV/DEKRA: lecciones por temas con corrección inmediata, Estudio inteligente que prioriza errores con progreso guardado en localStorage, y examen cronometrado de 45 min con la regla alemana exacta (≤ 10 PF; 2 fallos de 5 PF = suspenso automático).\n"
                "- Señales StVO, diagramas vectoriales y «Practicar en 3D →»: cada pregunta incluye su señal oficial o diagrama de cruce y enlace directo a ubicaciones reales en 3D en Baunatal, disponible 100 % sin conexión vía PWA.",
            [DS_LANG_FR] =
                "- Moteur modulaire TheoryExamPack en C23 pur : chargeur JSON et moteur d'évaluation (src/exam/exam_pack.c) lisant des packs externes (assets/exams/<ISO>/<catégorie>/pack.json) sans recompiler le simulateur.\n"
                "- Packs allemands StVO / FeV complets en 5 langues pour toutes les catégories : Classe B (36 questions / examen blanc de 30) plus AM/A, BE, C1/C, D1/D et L/T (24 questions chacun) avec articles StVO, points de pénalité (Fehlerpunkte) et explications en EN, DE, RU, ES et FR.\n"
                "- Modes « Cours de code » et « Étude » débloqués + Examen blanc TÜV/DEKRA : leçons thématiques avec correction instantanée, révision intelligente ciblant vos erreurs (progression sauvée dans localStorage) et examen chronométré de 45 min appliquant la règle allemande exacte (≤ 10 PF ; 2 erreurs à 5 PF = échec automatique).\n"
                "- Panneaux StVO, schémas vectoriels et « Pratiquer en 3D → » : illustrations officielles et téléportation directe vers les situations 3D réelles à Baunatal, avec prise en charge hors ligne complète PWA.",
        },
    },
    {
        .version = "0.6.7",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.6.7 — Reference Realistic Baunatal Pilot Area & Reusable 'German City Style' Preset",
            [DS_LANG_DE] = "v0.6.7 — Referenz-Realismus für Baunatal (Pilotgebiet) & wiederverwendbares Preset „German City Style“",
            [DS_LANG_RU] = "v0.6.7 — Эталонный реалистичный Баунаталь (пилотный участок) и пресет «German City Style»",
            [DS_LANG_ES] = "v0.6.7 — Zona piloto realista de Baunatal y preajuste reutilizable «German City Style»",
            [DS_LANG_FR] = "v0.6.7 — Secteur pilote réaliste de Baunatal et préréglage réutilisable « German City Style »",
        },
        .body = {
            [DS_LANG_EN] =
                "- Open-Photo Visual Audit of Central Baunatal (Marktplatz / Friedrich-Ebert-Allee / Altenbauna): calibrated real North Hessian building materials, street cross-sections, transit shelters, and palettes from open Wikimedia Commons & DVR photography (documented in docs/baunatal_visual_style.md) paired with unmodified HVBG DGM1 terrain, HVBG LoD2 3D roofs, and HVBG DOP20 aerial orthophotos.\n"
                "- Driver Eye-Level WebGL2 Architecture & Road Realism: upgraded facades to PBR-like procedural materials (Hessian Putz plaster, NF Klinker brickwork, commercial ground-floor Schaufenster shopfronts vs upper residential stories, civic pilasters, Fresnel sky-reflecting windows with deep sill/reveal shading, pitched Ziegel clay/anthracite tiles, flat gravel roofs with raised Attika parapets, and baked ground & under-eave ambient occlusion). Roads now feature weathered German asphalt with aggregate grain and dual tire tracks, Baunatal's signature cobblestone Mittelstreifen median, terracotta-red Radwege cycleways, flush cobbled Bordrinne gutters, granite Bordsteine, Gehwegplatten slabs, zebra crossings, stop lines, and StVO Z. 297 lane directional arrows.\n"
                "- Rich Street Environment & Natural Daylight: added slender modern LED streetlamps, non-uniform multi-lobe organic trees across varied species/sizes/summer hues, white-and-red pedestrian railings (Absperrgeländer), plaza bollards, KVG Tram 5 overhead catenary masts/wires, and cantilevered glazed NVV/KVG Haltestelle shelters with raised Kassel boarding curbs under soft 9-tap PCF shadows, natural European sky fill, and height-aware horizon aerial perspective mist.\n"
                "- Reusable 'German City Style' Preset: packaged all palettes, shaders, and Map Builder generation rules into assets/styles/german_city_style.json (--style german-city / --pilot-baunatal) so the exact same realism scales in one command to all of Baunatal, Kassel, Frankfurt, and other German cities.",
            [DS_LANG_DE] =
                "- Visuelles Audit der Baunataler Innenstadt (Marktplatz / Friedrich-Ebert-Allee / Altenbauna): echte nordhessische Fassaden, Straßenquerschnitte, NVV-Haltestellen und Farbtöne anhand offener Fotos (Wikimedia Commons & DVR, dokumentiert in docs/baunatal_visual_style.md) kombiniert mit ungekürzten HVBG-Geodaten (DGM1-Gelände, LoD2-3D-Dächer, DOP20-Luftbilder).\n"
                "- Realistische WebGL2-Architektur & Straßen auf Fahrer-Augenhöhe: prozedurale PBR-ähnliche Fassaden mit hessischem Putz, NF-Klinker-Mauerwerk, Erdgeschoss-Schaufenstern in der Stadtmitte, Fenster-Fresnel-Himmelsspiegelung, Ziegel- und Flachdächern mit Attika sowie Boden- und Trauf-Ambient-Occlusion. Straßen zeigen verwitterten Asphalt mit Fahrspuren, den Baunataler Pflaster-Mittelstreifen, rote Radwege, Pflaster-Bordrinnen, Granit-Bordsteine, Gehwegplatten, Zebrastreifen, Haltelinien und StVO-Z.-297-Richtungspfeile.\n"
                "- Authentisches Straßenbild & natürliches Tageslicht: schlanke LED-Straßenlaternen, vielfältige mehrlappige Laubbäume und Nadelbäume in unterschiedlichen Größen und Grüntönen, rot-weiße Absperrgeländer, Poller, Oberleitungsmasten für Tram 5 sowie verglaste NVV-/KVG-Wartehäuschen mit erhöhtem Kasseler Sonderbord unter weichen 9-Tap-PCF-Schatten und sanfter Luftperspektive am Horizont.\n"
                "- Wiederverwendbares Preset „German City Style“: alle Paletten, Shader-Regeln und Map-Builder-Parameter sind in assets/styles/german_city_style.json (--style german-city / --pilot-baunatal) gekapselt und per einem Befehl auf ganz Baunatal, Kassel, Frankfurt und weitere Städte anwendbar.",
            [DS_LANG_RU] =
                "- Визуальный аудит центра Баунаталя по открытым фото (Marktplatz / Friedrich-Ebert-Allee / Altenbauna): по открытым уличным снимкам Wikimedia Commons и DVR составлена палитра реальных материалов и улиц (docs/baunatal_visual_style.md) в связке с точными данными HVBG Open Data (рельеф DGM1, 3D-здания и крыши LoD2, аэроснимки DOP20).\n"
                "- Реализм зданий и дорог в WebGL2 на уровне глаз водителя: процедурные PBR-подобные фасады (немецкая штукатурка Putz, клинкерный кирпич Klinker, разделение коммерческого первого этажа с витринами и жилых этажей, окна с отражением неба по Френелю, черепица на скатных крышах, плоские крыши с парапетом Attika и затенение Ambient Occlusion у цоколя и карнизов). Дороги получили фактурный асфальт со следами шин, фирменную брусчатую разделительную полосу Баунаталя, красные велодорожки (Radweg), водосточный лоток (Bordrinne), гранитные бордюры, тротуарную плитку, «зебры», стоп-линии и стрелки по полосам StVO Z. 297.\n"
                "- Живая уличная среда и естественное освещение: тонкие современные LED-фонари, разнообразные нешаблонные деревья разных размеров и оттенков листвы, бело-красные пешеходные ограждения (Absperrgeländer), уличные столбики, опоры и провода трамвая № 5 и стеклянные павильоны остановок NVV/KVG с приподнятым бордюром Касселя, плюс мягкие тени (9-tap PCF) и лёгкая воздушная дымка на горизонте.\n"
                "- Переиспользуемый пресет «German City Style»: все текстуры, шейдеры и правила генерации оформлены в assets/styles/german_city_style.json (--style german-city / --pilot-baunatal) для применения одной командой ко всему Баунаталю, Касселю, Франкфурту и другим городам Германии.",
            [DS_LANG_ES] =
                "- Auditoría visual con fotos abiertas del centro de Baunatal (Marktplatz / Friedrich-Ebert-Allee / Altenbauna): paletas y materiales reales calibrados a partir de fotografía abierta de Wikimedia Commons y DVR (docs/baunatal_visual_style.md), combinados con datos oficiales HVBG DGM1, edificios 3D LoD2 y ortofotos aéreas DOP20.\n"
                "- Realismo WebGL2 a altura del conductor en edificios y calles: fachadas procedimentales estilo PBR con revoque Putz, ladrillo Klinker, escaparates comerciales en planta baja, ventanas con reflejo Fresnel del cielo, tejados de teja y cubiertas planas con peto Attika y oclusión ambiental. Calzadas con asfalto texturizado y roderas, mediana adoquinada típica de Baunatal, carriles bici rojos (Radweg), cunetas adoquinadas, bordillos de granito, aceras de losas, pasos de cebra, líneas de detención y flechas de carril StVO Z. 297.\n"
                "- Entorno urbano e iluminación diurna natural: farolas LED esbeltas, árboles orgánicos de formas, tamaños y tonos variados, barandillas peatonales blanco-rojo, bolardos, catenaria del tranvía 5 y marquesinas acristaladas NVV/KVG bajo sombras suaves PCF 9-tap y neblina atmosférica en el horizonte.\n"
                "- Preajuste reutilizable «German City Style»: todas las paletas, shaders y reglas del Map Builder están empaquetados en assets/styles/german_city_style.json (--style german-city / --pilot-baunatal) para aplicarlo con un solo comando a todo Baunatal, Kassel, Fráncfort y otras ciudades alemanas.",
            [DS_LANG_FR] =
                "- Audit visuel sur photos libres du centre de Baunatal (Marktplatz / Friedrich-Ebert-Allee / Altenbauna) : matériaux, façades et coupes de rues calibrés d'après des photographies ouvertes Wikimedia Commons et DVR (docs/baunatal_visual_style.md), associés aux géodonnées HVBG DGM1, bâtiments 3D LoD2 et orthophotos DOP20.\n"
                "- Réalisme WebGL2 à hauteur de conducteur pour bâtiments et voirie : façades procédurales façon PBR (enduit Putz, brique Klinker, vitrines commerciales en rez-de-chaussée, fenêtres avec reflet Fresnel du ciel, toits en tuiles et toits plats à acrotère avec occlusion ambiante). Chaussées à asphalte texturé, terre-plein pavé typique de Baunatal, pistes cyclables rouges (Radweg), caniveaux pavés, bordures en granit, dalles de trottoir, passages piétons, lignes d'arrêt et flèches de voie StVO Z. 297.\n"
                "- Mobilier urbain et lumière naturelle : lampadaires LED élancés, arbres organiques variés en taille et teinte, garde-corps piétons blanc/rouge, bornes, caténaire du tram 5 et abris vitrés NVV/KVG sous ombres douces PCF 9-tap et légère brume atmosphérique à l'horizon.\n"
                "- Préréglage réutilisable « German City Style » : palettes, shaders et règles Map Builder regroupés dans assets/styles/german_city_style.json (--style german-city / --pilot-baunatal) pour l'appliquer en une commande à Baunatal, Cassel, Francfort et d'autres villes allemandes.",
        },
    },
    {
        .version = "0.6.6",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.6.6 — Vehicle Parameters Menu, Gearbox Modes (Auto / Clutch Assist / Full Manual / CVT), Engine Power (PS) & Per-Category Physics",
            [DS_LANG_DE] = "v0.6.6 — Fahrzeugparameter-Menü, Getriebearten (Automatik / Kupplungsassistent / Vollmanuell / CVT), Motorleistung (PS) & Klassen-Physik",
            [DS_LANG_RU] = "v0.6.6 — Меню параметров транспорта, режимы КПП (Автомат / Механика с помощником / Полная механика / CVT), мощность (PS) и физика категорий",
            [DS_LANG_ES] = "v0.6.6 — Menú de parámetros del vehículo, cajas de cambios (Automática / Asistente / Manual / CVT), potencia (PS) y física por categoría",
            [DS_LANG_FR] = "v0.6.6 — Menu des paramètres du véhicule, boîtes de vitesses (Auto / Aide embrayage / Manuelle / CVT), puissance (PS) et physique par catégorie",
        },
        .body = {
            [DS_LANG_EN] =
                "- Category B Vehicle Parameters Popover: tapping the parameters icon next to B / BE opens a matching black-and-white dropdown with 3 gearbox modes — Automatic (default), Manual (with clutch assist: manual shifts, auto-clutch, never stalls), and Manual (full manual clutch with bite-point, stalling, hill rollback, dedicated proportional HUD clutch slider, analog touch clutch pedal, and Left/Right Shift key) — plus selectable Engine Power (60, 75, 95, 115, 150, 200 PS) wired directly into C23 acceleration and top-speed physics.\n"
                "- Dedicated Settings for Every License Category: AM (moped/motorcycle: Variator CVT / Manual; 3, 15, 48, 100 PS), C (trucks: Automatic / Manual; 180, 280, 420, 540 PS; Cargo Load Empty / Loaded affecting weight, acceleration, braking & hills), D (buses: Automatic; 250, 320, 400 PS; City vs Intercity coach affecting gearing, top speed & StVO Autobahn 80/100 km/h cap), and L (tractors: Manual / Stepless CVT; 60, 120, 200, 300 PS).\n"
                "- Independent Per-Category Persistence: chosen gearbox, horsepower (PS), cargo load, and bus type are saved separately for each category (AM, B, C, D, L) in localStorage and applied instantly on switch or reload.",
            [DS_LANG_DE] =
                "- Fahrzeugparameter-Menü für Klasse B: ein Klick auf das Parameter-Symbol neben B / BE öffnet das schwarz-weiße Menü mit 3 Getriebearten — Automatikgetriebe (Standard), Schaltgetriebe mit Kupplungsassistent (manuelles Schalten ohne Abwürgen) und Schaltgetriebe mit eigener Kupplung (realistischer Schleifpunkt, Abwürgen, Rückrollen, proportionaler Kupplungsregler im HUD, analoges Touch-Kupplungspedal & Shift-Taste) — sowie Motorleistung (60, 75, 95, 115, 150, 200 PS), die Beschleunigung und Höchstgeschwindigkeit in der C23-Physik direkt bestimmt.\n"
                "- Individuelle Optionen für alle weiteren Klassen: AM (Variomatik / Schaltgetriebe; 3, 15, 48, 100 PS), C (Automatik / Schaltgetriebe; 180, 280, 420, 540 PS; Beladung Leer / Beladen mit spürbarer Wirkung auf Masse, Bremsweg und Steigungen), D (Automatik; 250, 320, 400 PS; Stadtbus vs. Überlandbus inkl. Tempo-80/100-Autobahnlimit) und L (Schaltgetriebe / Stufenlos CVT; 60, 120, 200, 300 PS).\n"
                "- Getrennte Speicherung je Klasse: alle gewählten Fahrzeugparameter werden für AM, B, C, D und L separat in localStorage gespeichert.",
            [DS_LANG_RU] =
                "- Выпадающее меню параметров транспорта для категории B (B / BE): выполнено в едином чёрно-белом стиле интерфейса и предлагает 3 режима КПП — Автоматическая коробка (по умолчанию), Механика с помощником сцепления (ручное переключение передач с автосцеплением без заглохания) и Механика со сцеплением самостоятельно (полный ручной контроль сцепления, пропорциональный ползунок сцепления в HUD, аналоговая сенсорная педаль сцепления и клавиша Shift) — а также выбор мощности двигателя (60, 75, 95, 115, 150, 200 PS), напрямую влияющей на разгон и максимальную скорость в C23-физике.\n"
                "- Индивидуальные настройки для всех остальных категорий: AM (вариатор / механика; 3, 15, 48, 100 PS), C (автомат / механика; 180, 280, 420, 540 PS; загрузка Пустой / Гружёный с реальным влиянием на разгон, торможение и подъёмы), D (автомат; 250, 320, 400 PS; тип Городской / Междугородний с разными передаточными числами, максимальной скоростью и лимитом на автобане 80/100 км/ч) и L (механика / бесступенчатая CVT; 60, 120, 200, 300 PS).\n"
                "- Раздельное сохранение по категориям: все выбранные параметры сохраняются отдельно для каждой категории (AM, B, C, D, L) в localStorage.",
            [DS_LANG_ES] =
                "- Menú de parámetros para categoría B: al pulsar el icono de ajustes junto a B / BE se abre un menú en blanco y negro con 3 modos de transmisión — Caja automática (predeterminada), Manual con asistente de embrague (cambio manual sin calar el motor) y Manual con embrague propio (control total del embrague con deslizador proporcional en el HUD, pedal táctil analógico y tecla Shift) — más potencia del motor seleccionable (60, 75, 95, 115, 150, 200 PS) aplicada directamente a la aceleración y velocidad máxima en la física C23.\n"
                "- Ajustes propios para cada categoría: AM (Variador / Manual; 3, 15, 48, 100 PS), C (Automático / Manual; 180, 280, 420, 540 PS; Carga Vacío / Cargado con efecto real en aceleración, frenado y pendientes), D (Automático; 250, 320, 400 PS; Urbano / Interurbano con límite de autopista 80/100 km/h) y L (Manual / Continua CVT; 60, 120, 200, 300 PS).\n"
                "- Guardado independiente por categoría: todos los parámetros se guardan por separado para AM, B, C, D y L en localStorage.",
            [DS_LANG_FR] =
                "- Menu de paramètres pour la catégorie B : l'icône de réglages près de B / BE ouvre un menu noir et blanc avec 3 boîtes — Boîte automatique (par défaut), Manuelle avec aide à l'embrayage (passages manuels sans caler) et Manuelle avec embrayage manuel (point de patinage réaliste, calage, curseur d'embrayage proportionnel dans le HUD, pédale tactile analogique et touche Shift) — ainsi que la puissance moteur (60, 75, 95, 115, 150, 200 PS) reliée directement à l'accélération et à la vitesse maximale dans la physique C23.\n"
                "- Paramètres propres à chaque catégorie : AM (Variateur / Manuelle ; 3, 15, 48, 100 PS), C (Automatique / Manuelle ; 180, 280, 420, 540 PS ; Chargement À vide / Chargé affectant masse, accélération et freinage), D (Automatique ; 250, 320, 400 PS ; Urbain / Interurbain avec limite autoroute 80/100 km/h) et L (Manuelle / Continue CVT ; 60, 120, 200, 300 PS).\n"
                "- Sauvegarde par catégorie : chaque réglage est mémorisé séparément pour AM, B, C, D et L dans localStorage.",
        },
    },
    {
        .version = "0.6.5",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.6.5 — Full Start Screen Overhaul, 360° 3D Vehicle Showcase, Subcategories, Address Picker & Game Modes",
            [DS_LANG_DE] = "v0.6.5 — Neues Startmenü, 360°-3D-Fahrzeugvorschau, Unterklassen, Adresswahl & Spielmodi",
            [DS_LANG_RU] = "v0.6.5 — Полная переработка стартового экрана, 3D-превью с вращением 360°, подкатегории, выбор адреса и режимы игры",
            [DS_LANG_ES] = "v0.6.5 — Nuevo menú de inicio, vista previa 3D en 360°, subcategorías, selector de dirección y modos de juego",
            [DS_LANG_FR] = "v0.6.5 — Refonte complète de l'écran d'accueil, aperçu 3D 360°, sous-catégories, choix d'adresse et modes de jeu",
        },
        .body = {
            [DS_LANG_EN] =
                "- Minimalist Start Screen & Top Bar: completely redesigned the main menu with an unobstructed full-screen 3D viewport, top-left Settings gear button (Version History / What's New moved inside Settings), and top-right Fullscreen toggle (Fullscreen API).\n"
                "- 360° Rotating 3D Vehicle Showcase for All Categories: the selected 3D vehicle now sits cleanly centered in the live scene with a smooth, slow circular orbit camera across desktop, mobile portrait, and mobile landscape — now with full 3D models for AM (scooter), A1/A2/A (motorcycle), B (hatchback/sedan/SUV), BE (SUV + trailer), C1/C/C1E/CE (12t truck + trailer), D1/D/D1E/DE (city bus + trailer), and L/T (agricultural tractor + trailer).\n"
                "- 3-Row Floating Controls (No Background Box): Row 1 features 5 circular black-and-white category icons in strict AM — B — C — D — L order selectable by click, horizontal touch swipe, or Left/Right arrow keys; Row 2 shows the localized category description, circular subcategory icons (AM/A1/A2/A, B/BE, C1/C/C1E/CE, D1/D/D1E/DE, L/T), and a Vehicle Parameters quick button (full customization coming in v0.6.6).\n"
                "- Address Picker, Yellow Play Button & Game Modes Menu: Row 3 centers a larger yellow circular Play button (black ▶ triangle, no START text), flanked on the left by an oval current-address button with a dropdown (address search, GPS geolocation, and Pick on map) and on the right by a Game Modes menu (Free Drive active by default, Driving Lessons, Driving Exam, plus Demo Drive, Street Tour, Theory Lessons, Favorite Routes, and Study marked Coming soon).",
            [DS_LANG_DE] =
                "- Minimalistischer Startbildschirm & obere Leiste: komplett überarbeitetes Hauptmenü mit freier 3D-Vollbildansicht, Einstellungs-Zahnrad oben links („Was ist neu“ / Versionsverlauf in die Einstellungen verschoben) und Vollbild-Umschalter oben rechts (Fullscreen API).\n"
                "- 360°-3D-Fahrzeugvorschau für alle Klassen: das gewählte 3D-Fahrzeug steht zentriert in der realen Umgebung mit ruhiger, gleichmäßiger Kreisbewegung der Kamera auf Desktop sowie Mobilgeräten im Hoch- und Querformat — jetzt inkl. 3D-Modellen für AM (Roller), A1/A2/A (Motorrad), B (PKW), BE (SUV + Anhänger), C1/C/C1E/CE (LKW + Anhänger), D1/D/D1E/DE (Stadtbus + Anhänger) und L/T (Traktor + Anhänger).\n"
                "- 3 schwebende Bedienreihen ohne Hintergrundbox: Reihe 1 mit 5 runden Schwarz-Weiß-Kategorie-Icons in exakter Reihenfolge AM — B — C — D — L per Klick, Wischgeste (Swipe) oder Pfeiltasten; Reihe 2 mit lokalisierter Kurzbeschreibung, runden Unterklassen-Icons (AM/A1/A2/A, B/BE, C1/C/C1E/CE, D1/D/D1E/DE, L/T) und Fahrzeugparameter-Button (volles Tuning folgt in v0.6.6).\n"
                "- Adresswahl, gelber Play-Button & Spielmodi: Reihe 3 mit großem gelbem Play-Button in der Mitte (schwarzes ▶-Dreieck ohne START-Text), links ovaler Adress-Button mit Suche, GPS-Ortung und „Auf Karte wählen“, rechts Spielmodi-Menü (Freie Fahrt als Standard, Fahrstunden, Fahrprüfung sowie Demonstrationsfahrt, Straßentour, Theorieunterricht, Favoriten-Routen und Lernen als „Demnächst“).",
            [DS_LANG_RU] =
                "- Обновлённый стартовый экран и верхняя панель: главное меню полностью переработано без фоновых подложек; слева вверху — кнопка настроек (шестерёнка), внутрь которой перенесена «История версий / Что нового», справа вверху — кнопка полноэкранного режима (Fullscreen API).\n"
                "- 3D-превью транспорта с плавным круговым вращением камеры: выбранный 3D-транспорт отображается в центре живого 3D-мира с медленным плавным облётом камеры по кругу на десктопе и смартфонах (портрет и ландшафт) — добавлены 3D-модели для всех категорий AM (скутер), A1/A2/A (мотоцикл), B (легковые), BE (прицеп), C1/C/C1E/CE (грузовик и автопоезд), D1/D/D1E/DE (автобус и прицеп) и L/T (трактор и прицеп).\n"
                "- 3 ряда минималистичного управления внизу (чёрные кнопки с белыми символами): Ряд 1 — 5 отдельных круглых иконок строго в порядке AM — B — C — D — L с выбором кликом, горизонтальным свайпом и стрелками клавиатуры; Ряд 2 — краткое описание выбранной категории на текущем языке, маленькие круглые иконки подкатегорий (AM/A1/A2/A, B/BE, C1/C/C1E/CE, D1/D/D1E/DE, L/T) и кнопка «Настройки транспорта» (расширенное меню параметров появится в v0.6.6).\n"
                "- Адрес, жёлтая кнопка Play и Режимы игры: Ряд 3 — по центру крупная круглая жёлтая кнопка Play с чёрным треугольником ▶ (без надписи START); слева — овальная чёрная кнопка текущего адреса с выпадающей панелью (поиск адреса, геолокация и «Выбрать на карте»); справа — кнопка «Режимы игры» со списком из 8 режимов (Свободная езда активна по умолчанию, Уроки вождения, Экзамен по вождению, а также Показательная поездка, Тур по улицам, Уроки теории, Маршруты из избранного и Учёба с пометкой «Скоро»).",
            [DS_LANG_ES] =
                "- Nuevo menú de inicio y barra superior: rediseño minimalista con vista 3D limpia a pantalla completa, botón de Ajustes arriba a la izquierda (el historial de versiones / Novedades pasa dentro de Ajustes) y botón de Pantalla completa arriba a la derecha (Fullscreen API).\n"
                "- Vista previa 3D giratoria 360° para todas las categorías: el vehículo seleccionado se muestra centrado con una órbita lenta y fluida en escritorio y móvil (vertical y horizontal), ahora con modelos 3D para AM, A1/A2/A, B, BE, C1/C/C1E/CE, D1/D/D1E/DE y L/T.\n"
                "- 3 filas flotantes sin fondo: Fila 1 con 5 iconos circulares negros/blancos en orden AM — B — C — D — L seleccionables por clic, gesto táctil lateral o flechas; Fila 2 con descripción localizada, subcategorías circulares y botón de parámetros del vehículo (personalización completa en v0.6.6).\n"
                "- Selector de dirección, botón Play amarillo y Modos de juego: Fila 3 con botón Play circular amarillo más grande (triángulo negro ▶ sin texto START), a la izquierda botón ovalado con la dirección actual (búsqueda, geolocalización GPS y «Elegir en el mapa») y a la derecha menú con los 8 modos de juego (Conducción libre activa por defecto, Clases, Examen y modos próximos marcados «Próximamente»).",
            [DS_LANG_FR] =
                "- Écran d'accueil repensé et barre supérieure : menu principal épuré sur vue 3D plein écran, bouton Paramètres en haut à gauche (l'historique des versions / Nouveautés est déplacé dans Paramètres) et bouton Plein écran en haut à droite (Fullscreen API).\n"
                "- Aperçu 3D rotatif à 360° pour toutes les catégories : le véhicule choisi reste centré avec une rotation lente et continue de la caméra sur ordinateur et mobile (portrait et paysage), avec modèles 3D pour AM, A1/A2/A, B, BE, C1/C/C1E/CE, D1/D/D1E/DE et L/T.\n"
                "- 3 rangées flottantes sans fond : Rangée 1 avec 5 icônes rondes noires/blanches dans l'ordre AM — B — C — D — L (clic, glissement tactile ou flèches) ; Rangée 2 avec description traduite, sous-catégories circulaires et bouton Paramètres du véhicule (personnalisation complète prévue en v0.6.6).\n"
                "- Adresse, bouton Play jaune et Modes de jeu : Rangée 3 centrée autour d'un bouton Play rond jaune plus grand (triangle noir ▶ sans texte START), à gauche bouton ovale d'adresse (recherche, géolocalisation GPS et « Choisir sur la carte ») et à droite menu des 8 modes de jeu (Conduite libre par défaut, Leçons, Examen et modes à venir marqués « Bientôt »).",
        },
    },
    {
        .version = "0.6.4",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.6.4 — Compact Mobile HUD, Analog Pressure Pedals, Circular Draggable Minimap & Auto-Language",
            [DS_LANG_DE] = "v0.6.4 — Kompaktes Mobil-HUD, analoge Pedale, runde verschiebbare Minimap & Auto-Sprache",
            [DS_LANG_RU] = "v0.6.4 — Компактный мобильный HUD, аналоговые педали, круглая перетаскиваемая мини-карта и автоязык",
            [DS_LANG_ES] = "v0.6.4 — HUD móvil compacto, pedales analógicos, minimapa circular arrastrable e idioma automático",
            [DS_LANG_FR] = "v0.6.4 — HUD mobile compact, pédales analogiques, minicarte circulaire déplaçable et langue auto",
        },
        .body = {
            [DS_LANG_EN] =
                "- Compact Semi-Transparent Touch Controls & Analog Pedals: reduced all on-screen touch controls and made them semi-transparent by default (55%), added a 'Control buttons opacity' slider (20%–100%, saved in localStorage), redesigned steering into a compact semi-transparent vertical yellow strip with smooth centering, and upgraded Gas & Brake pedals to proportional analog input supporting real PointerEvent.pressure / Touch.force plus smooth vertical finger-slide fallback with live fill indicator.\n"
                "- Automatic Browser Language Detection: detects the user's preferred language from navigator.languages / navigator.language (EN, DE, RU, ES, FR; fallback EN) on first launch, while preserving any manual language choice in localStorage.\n"
                "- Clean POI Menu Defaults: all ordinary POI categories are now OFF by default; added a dedicated 'Public transit stops' (bus & tram Haltestellen) category that is the sole POI category enabled by default across 2D map, minimap, and 3D markers.\n"
                "- Decluttered Top HUD (Three-Dots ⋮ Menu): moved all secondary buttons and badges into a compact top-corner '⋮' dropdown menu, keeping only StVO traffic signs and street names permanently visible at the top.\n"
                "- Circular Draggable Minimap with Overlap Protection: redesigned the minimap into a crisp circular display draggable via touch or mouse (persisted in localStorage) with automatic clamping/collision avoidance against road signs, street names, '⋮' menu, and touch controls on drag and resize.\n"
                "- Compact Top Notifications (2× Faster): moved violation & system notifications to the top of the screen in a much smaller pill style and halved their display duration so your road view stays unobstructed.",
            [DS_LANG_DE] =
                "- Kompakte halbtransparente Touch-Steuerung & analoge Pedale: alle Bildschirm-Bedienelemente verkleinert und standardmäßig halbtransparent (55 %), neuer Regler „Transparenz der Bedienelemente“ (20–100 %, in localStorage gespeichert), Lenkung als schmaler halbtransparenter vertikaler gelber Streifen mit sanfter Rückstellung sowie proportionale Gas-/Bremspedale mit PointerEvent.pressure / Touch.force und vertikalem Finger-Slide-Fallback samt Füllstandsanzeige.\n"
                "- Automatische Browser-Spracherkennung: erkennt beim ersten Start automatisch navigator.languages / navigator.language (EN, DE, RU, ES, FR; Fallback EN) und merkt sich manuelle Sprachwechsel dauerhaft in localStorage.\n"
                "- Aufgeräumtes POI-Menü: alle regulären POI-Kategorien sind standardmäßig deaktiviert; neue Kategorie „ÖPNV-Haltestellen“ (Bus & Tram) als einzige standardmäßig aktive POI-Kategorie auf Karte, Minimap und in 3D.\n"
                "- Freie Sicht im oberen HUD (Drei-Punkte-Menü ⋮): alle Zusatzschaltflächen wandern in ein kompaktes Dropdown-Menü (⋮) in der oberen Ecke — oben bleiben dauerhaft nur StVO-Verkehrszeichen und Straßennamen sichtbar.\n"
                "- Runde verschiebbare Minimap mit Kollisionsschutz: kreisrunde Minimap per Touch und Maus frei verschiebbar (Position in localStorage gespeichert) mit automatischem Schutz vor Überlappung mit Verkehrszeichen, Straßennamen, Menü ⋮ und Touch-Steuerung.\n"
                "- Kompakte Benachrichtigungen oben (2× kürzer): Hinweise und StVO-Meldungen erscheinen kompakt am oberen Rand mit halbierter Anzeigedauer für freie Sicht auf die Fahrbahn.",
            [DS_LANG_RU] =
                "- Компактное полупрозрачное сенсорное управление и аналоговые педали: все экранные кнопки уменьшены и по умолчанию полупрозрачны (55%), добавлен ползунок «Прозрачность кнопок управления» (20–100%, сохраняется в localStorage), руль выполнен в виде компактной полупрозрачной вертикальной жёлтой полоски с плавным возвратом в центр, а педали газа и тормоза работают пропорционально по силе нажатия (PointerEvent.pressure / Touch.force) с плавным вертикальным сдвигом пальца и визуальным индикатором усилия.\n"
                "- Автоопределение языка браузера: при первом запуске автоматически выбирается язык из navigator.languages / navigator.language (EN, DE, RU, ES, FR; fallback EN), а ручной выбор пользователя сохраняется в localStorage.\n"
                "- Новые настройки POI: все обычные категории POI по умолчанию выключены; добавлена отдельная категория «Остановки общественного транспорта» (автобусы и трамваи), которая единственная включена по умолчанию на карте, мини-карте и в 3D.\n"
                "- Очищенная верхняя панель HUD (меню «три точки» ⋮): все вспомогательные кнопки и значки перенесены в компактное выпадающее меню «⋮» в верхнем углу; вверху постоянно видны только дорожные знаки StVO и названия улиц.\n"
                "- Круглая перетаскиваемая мини-карта с защитой от наложения: мини-карта стала круглой, перетаскивается пальцем и мышью с сохранением позиции в localStorage и автоматически обходит область знаков, названий улиц, меню «⋮» и органов управления.\n"
                "- Компактные верхние уведомления (в 2 раза быстрее): уведомления и сообщения об ошибках перенесены в верхнюю часть экрана, стали значительно компактнее, а время их показа сокращено вдвое.",
            [DS_LANG_ES] =
                "- Controles táctiles compactos y pedales analógicos: controles reducidos y semitransparentes por defecto (55 %), nuevo control deslizante de opacidad (20–100 %, guardado en localStorage), volante como franja vertical amarilla compacta y semitransparente con centrado suave, y pedales proporcionales de gas y freno con PointerEvent.pressure / Touch.force más deslizamiento vertical con indicador de nivel.\n"
                "- Detección automática del idioma del navegador: detecta navigator.languages / navigator.language en el primer inicio (EN, DE, RU, ES, FR; por defecto EN) y conserva el cambio manual en localStorage.\n"
                "- Menú POI limpio: todas las categorías POI normales vienen desactivadas por defecto; nueva categoría «Paradas de transporte público» como única categoría activada por defecto.\n"
                "- Barra superior limpia (menú ⋮): todos los botones secundarios se agrupan en el menú desplegable «⋮» en la esquina superior; arriba solo permanecen visibles las señales StVO y los nombres de calles.\n"
                "- Minimapa circular arrastrable con protección anti-solapamiento: minimapa redondo movible con tacto o ratón (guardado en localStorage) evitando solaparse con señales, calles, menú ⋮ y controles táctiles.\n"
                "- Notificaciones superiores compactas (2× más rápidas): avisos y errores compactos en la parte superior con la mitad de duración en pantalla.",
            [DS_LANG_FR] =
                "- Commandes tactiles compactes et pédales analogiques : boutons réduits et semi-transparents par défaut (55 %), curseur d'opacité (20–100 %, enregistré dans localStorage), direction en bande verticale jaune compacte et semi-transparente à recentrage fluide, et pédales d'accélérateur/frein proportionnelles via PointerEvent.pressure / Touch.force avec glissement vertical et jauge visuelle.\n"
                "- Détection automatique de la langue du navigateur : détecte navigator.languages / navigator.language au premier lancement (EN, DE, RU, ES, FR ; EN par défaut) tout en conservant le choix manuel dans localStorage.\n"
                "- Menu POI épuré : toutes les catégories POI classiques sont désactivées par défaut ; ajout de « Arrêts de transport public » comme unique catégorie activée par défaut.\n"
                "- Bandeau supérieur allégé (menu ⋮) : tous les boutons secondaires sont regroupés dans le menu déroulant « ⋮ » en haut ; seuls les panneaux StVO et les noms de rues restent visibles en permanence en haut.\n"
                "- Minicarte circulaire déplaçable avec anti-chevauchement : minicarte ronde déplaçable au toucher ou à la souris (sauvegardée dans localStorage) sans jamais recouvrir panneaux, noms de rues, menu ⋮ ni commandes.\n"
                "- Notifications compactes en haut (2× plus courtes) : alertes réduites en haut de l'écran avec une durée d'affichage divisée par deux.",
        },
    },
    {
        .version = "0.6.3",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.6.3 — Realistic German City Overhaul, Zero-Bounce Smooth Vehicles, Calm Town Traffic & Electronic Stop Departure Boards (DFI)",
            [DS_LANG_DE] = "v0.6.3 — Realistisches deutsches Stadtbild, ruhiges Fahrwerk ohne Hüpfen, realistischer Verkehr & elektronische DFI-Abfahrtstafeln",
            [DS_LANG_RU] = "v0.6.3 — Реалистичный облик города, плавный транспорт без «прыжков», естественный трафик и электронные табло расписаний (DFI) на остановках",
            [DS_LANG_ES] = "v0.6.3 — Ciudad alemana realista, vehículos suaves sin rebotes, tráfico tranquilo y paneles electrónicos DFI en paradas",
            [DS_LANG_FR] = "v0.6.3 — Ville allemande réaliste, véhicules fluides sans rebonds, trafic apaisé et panneaux DFI électroniques aux arrêts",
        },
        .body = {
            [DS_LANG_EN] =
                "- Realistic German City Overhaul: calibrated RASt 06 road widths with smooth rounded bend/intersection caps and 4-lane double centerlines, dedicated concrete sidewalk pavers (Gehwegplatten) & granite kerbs, interlocking paving stones on living streets, ground-aligned buildings with dark stone plinths (Kellersockel, zero half-buried ground windows), commercial shopfronts, house doors, roof eaves overhangs, oriented LoD2 pitched roofs, and soft daytime sky clouds.\n"
                "- Eliminated Vehicle Bouncing & Hopping: player suspension, camera, AI cars, NVV buses, and KVG trams now sample multi-segment front/rear axle wheelbases (2.8–10.4 m) with critically damped vertical, pitch, roll, and yaw transitions across curves, junctions, and tile borders.\n"
                "- Realistic Calm German Town Traffic & Pedestrians (~3.5× Lighter): AI cars reduced from 8/16/24 to 3/5/9 with arterial-weighted spawning (main roads primary/secondary/tertiary, quiet residential side streets, wide >=38 m spacing); pedestrians reduced from 10/18/28 to 3/5/9 and naturally clustered near transit stops, POIs, crosswalks, and urban blocks; public transit capped to 1–2 vehicles per line (<=6 total visible, zero bus parades).\n"
                "- Timetable-Driven Public Transit (PTSH) & Electronic Haltestelle DFI Departure Boards: buses and trams follow real NVV/KVG schedules (daytime 10–15 min / evening 20–30 min intervals) synchronized with live or in-game time of day offline from .dsmt tiles; every transit stop now features a double-sided emissive NVV/KVG electronic DFI display showing stop name, live clock, line number, destination, and real-time countdown (MIN / SOFORT) synchronized directly with approaching vehicles.",
            [DS_LANG_DE] =
                "- Realistisches deutsches Stadtbild: RASt-06-Fahrbahnbreiten mit abgerundeten Kurven-/Kreuzungskappen und doppelter Mittellinie auf 4-spurigen Straßen, Gehwegplatten und Granitbordsteine, Verbundpflaster in Spielstraßen, bodenausgerichtete Fassaden mit Kellersockel (keine halb versunkenen Erdgeschossfenster), Schaufenstern, Haustüren, Dachüberständen, ausgerichteten LoD2-Walmdächern und weichen Tageswolken.\n"
                "- Kein Hüpfen mehr bei Pkw, Bus & Tram: Spielerfahrwerk, Kamera, KI-Autos, NVV-Busse und KVG-Straßenbahnen tasten mehrsegmentige Radstände (2,8–10,4 m) ab und dämpfen Höhe, Nick-, Wank- und Gierwinkel kritisch über Kurven, Kreuzungen und Kachelgrenzen hinweg.\n"
                "- Ruhige, realistische Verkehrs- & Fußgängerdichte (~3,5× leichter): KI-Pkw auf 3/5/9 reduziert mit Hauptstraßen-Gewichtung und >=38 m Abstand; Fußgänger auf 3/5/9 reduziert und natürlich an Haltestellen, POIs und Innenstadtblöcken verteilt; ÖPNV strikt auf 1–2 Fahrzeuge je Linie (<=6 sichtbar, keine Buskolonnen).\n"
                "- Fahrplan-ÖPNV (PTSH) & elektronische DFI-Abfahrtstafeln an Haltestellen: Busse und Bahnen fahren streng nach hinterlegten NVV/KVG-Taktfahrplänen (Tag 10–15 Min., Abend 20–30 Min., 100 % offline) passend zur Tageszeit; jede Haltestelle besitzt eine leuchtende beidseitige DFI-Anzeige mit Haltestellenname, Uhrzeit, Linie, Ziel und Live-Countdown (MIN / SOFORT), synchron zum ankommenden Fahrzeug.",
            [DS_LANG_RU] =
                "- Полная переработка 3D-города (Баунаталь / Кассель): немецкие ширины дорог по RASt 06, скруглённые стыки поворотов и перекрёстков, двойная сплошная на 4-полосных магистралях, тротуарная плитка (Gehwegplatten) и гранитные бордюры, брусчатка в жилых зонах, здания с каменным цоколем (Kellersockel — никаких «утопленных» окон первого этажа), витринами магазинов, входными дверями, свесами крыш и ориентированными скатными крышами LoD2.\n"
                "- Исправление «прыгающего» транспорта: автомобиль игрока, камера, ИИ-машины, автобусы NVV и трамваи KVG теперь сглаживают высоту по многосегментной колёсной базе (2,8–10,4 м) с критическим демпфированием высоты, тангажа, крена и поворота — без рывков на стыках и перекрёстках.\n"
                "- Реалистичная спокойная плотность трафика и пешеходов (в ~3,5 раза ниже): ИИ-трафик снижен до 3/5/9 машин с приоритетом главных дорог и широкой дистанцией (>=38 м); пешеходы снижены до 3/5/9 и группируются у остановок, магазинов и переходов; общественный транспорт ограничен до 1–2 машин на маршрут (<=6 в кадре, без «паровозиков»).\n"
                "- Общественный транспорт строго по расписанию (PTSH) и электронные табло DFI на остановках: автобусы и трамваи ходят по расписанию NVV/KVG (интервал 10–15 мин днём, 20–30 мин вечером, полностью офлайн из .dsmt) с привязкой ко времени суток; на каждой остановке установлена двусторонняя светящаяся стойка DFI с номером линии, направлением и живым обратным отсчётом (MIN / SOFORT), синхронизированным с реальным приближением автобуса или трамвая.",
            [DS_LANG_ES] =
                "- Ciudad alemana realista: anchos RASt 06 con curvas redondeadas y doble línea central, aceras con losetas (Gehwegplatten) y bordillos de granito, adoquines en calles residenciales, edificios con zócalo de piedra (sin ventanas enterradas), escaparates, puertas, aleros y tejados LoD2 orientados.\n"
                "- Vehículos suaves sin rebotes: suspensión y cámara del jugador, tráfico IA, autobuses NVV y tranvías KVG con muestreo multisegmento de ejes y amortiguación crítica en curvas y bordes de teselas.\n"
                "- Densidad realista de ciudad alemana (~3,5× menor): 3/5/9 coches IA concentrados en arterias (>=38 m), 3/5/9 peatones cerca de paradas y comercios, y máximo 1–2 vehículos por línea de transporte (<=6 visibles).\n"
                "- Transporte según horarios (PTSH) y paneles electrónicos DFI en paradas: recorridos sincronizados con la hora del día 100 % offline y paneles LED luminosos en cada parada con línea, destino y cuenta atrás en tiempo real (MIN / SOFORT).",
            [DS_LANG_FR] =
                "- Refonte réaliste de la ville allemande : largeurs RASt 06 avec courbes arrondies et double ligne centrale, dalles de trottoir (Gehwegplatten) et bordures en granit, pavés en zone résidentielle, façades à soubassement pierre (zéro fenêtre enterrée), vitrines, portes, débords de toit et toitures LoD2 orientées.\n"
                "- Suppression des rebonds : suspension du joueur, caméra, trafic IA, bus NVV et trams KVG avec échantillonnage d'essieux multi-segments et amortissement critique aux jonctions et limites de tuiles.\n"
                "- Densité urbaine apaisée (~3,5× plus légère) : 3/5/9 voitures IA privilégiant les grands axes (>=38 m), 3/5/9 piétons autour des arrêts et commerces, et 1–2 véhicules par ligne (<=6 visibles).\n"
                "- Transports sur horaires (PTSH) et panneaux électroniques DFI aux arrêts : horaires NVV/KVG synchronisés à l'heure du jour 100 % hors ligne et bornes LED lumineuses affichant ligne, destination et compte à rebours synchronisé (MIN / SOFORT).",
        },
    },
    {
        .version = "0.6.2",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.6.2 — HVBG Open Data Overhaul: 1m LiDAR DGM1 Terrain, Real LoD2 3D Buildings, Ground-Bound Roads & DOP20 Aerial Ground",
            [DS_LANG_DE] = "v0.6.2 — HVBG Open-Data-Umbau: DGM1-Lasergelände, echte LoD2-3D-Gebäude, bodengebundene Straßen & DOP20-Luftbilder",
            [DS_LANG_RU] = "v0.6.2 — Капитальный ремонт 3D-карты на Open Data HVBG: рельеф DGM1, реальные здания LoD2, жёсткая привязка дорог и аэроснимки DOP20",
            [DS_LANG_ES] = "v0.6.2 — Renovación Open Data HVBG: terreno láser DGM1, edificios 3D LoD2 reales, carreteras pegadas al suelo y ortofotos DOP20",
            [DS_LANG_FR] = "v0.6.2 — Refonte Open Data HVBG : relief LiDAR DGM1, bâtiments 3D LoD2 réels, routes ancrées au sol et orthophotos DOP20",
        },
        .body = {
            [DS_LANG_EN] =
                "- Official Hesse HVBG DGM1 Bare-Earth Terrain (dl-de/zero-2-0): replaced coarse 30 m satellite elevation with official 1 m LiDAR DGM1 bare-earth topography downsampled cleanly to ~4 m indexed DEMH grids with 0.000 m tile seams — completely eliminating roof/tree radar bumps and stair-stepping hills.\n"
                "- Strict Road-to-Ground Binding (Zero Sinking & Zero Floating/Stacked Streets): every road is subdivided into 5–8 m segments and bound strictly to rendered DEMH triangles at +0.08 m; bare OSM layer tags no longer lift ordinary roads into floating stacks (only explicit bridge=* ways elevate with smooth 20–30 m approach ramps).\n"
                "- Realistic City Look (HVBG LoD2 + DOP20 WebP + Procedural Shaders): official HVBG LoD2 3D cadastral buildings with true heights and gabled/hipped/shed roofs, crisp procedural GLSL plaster/window facades and German clay roof tiles (Ziegel), and real HVBG DOP20 aerial orthophotos compressed to compact WebP enabled by default on terrain.\n"
                "- Stricter Automated Map Quality Validation: Map Builder verifies every regular road vertex sits strictly within [0.00 m, +0.15 m] above DEMH with <= 15% slope, <= 0.30 m step, and seamless tile boundaries; HVBG dl-de/zero-2-0 attribution added to LICENSES.md.",
            [DS_LANG_DE] =
                "- Amtliches HVBG-DGM1-Lasergelände (dl-de/zero-2-0): Das grobe 30-m-Satelliten-DEM wurde durch das amtliche hessische 1-m-LiDAR-DGM1 ersetzt, sauber auf ~4 m indexierte DEMH-Gitter ausgedünnt mit 0,000-m-Kachelnähten — Schluss mit Dach-/Baum-Störhügeln.\n"
                "- Harte Straßen-Boden-Bindung (kein Einsinken, keine schwebenden Ebenen): Alle Straßen werden in 5–8-m-Segmente unterteilt und exakt auf DEMH +0,08 m gelegt; bloße OSM-layer-Tags erzeugen keine gestapelten Schwebestraßen mehr (nur explizite bridge=*-Brücken mit weichen 20–30-m-Rampen).\n"
                "- Realistisches Stadtbild (HVBG LoD2 + DOP20 WebP + Prozedurale Shader): Amtliche HVBG-LoD2-3D-Gebäude mit echten Höhen und Sattel-/Walm-/Pultdächern, scharfe prozedurale Putz-/Fenster-Fassaden und Ziegeldächer sowie echte HVBG-DOP20-Luftbilder als kompaktes WebP standardmäßig auf dem Gelände aktiv.\n"
                "- Verschärfte automatische Kartenprüfung: validate_tiles.py prüft für jeden regulären Straßenknoten strikt 0,00 m <= Höhe über DEMH <= 0,15 m, Steigung <= 15 % und nahtlose Kachelgrenzen; Lizenzhinweis dl-de/zero-2-0 in LICENSES.md dokumentiert.",
            [DS_LANG_RU] =
                "- Точный лазерный рельеф HVBG DGM1 (dl-de/zero-2-0): грубый 30-метровый спутниковый DEM заменён официальным лазерным рельефом земли Гессен DGM1 (без шума крыш и деревьев), аккуратно прореженным до ~4 м в индексную сетку DEMH с бесшовным совпадением стыков тайлов (0,000 м).\n"
                "- Жёсткая привязка дорог к земле (без провалов и «летающих» улиц): длинные дороги разбиты на короткие сегменты по 5–8 м, высота каждого узла обычной дороги вычисляется строго по DEMH с фиксированным смещением +0,08 м; тег layer без явного bridge=* или tunnel=* больше не создаёт «этажерки» из улиц, а настоящие мосты имеют плавные заезды 20–30 м.\n"
                "- Реалистичный облик города (HVBG LoD2 + DOP20 WebP + процедурные шейдеры): реальные 3D-здания HVBG LoD2 с настоящими высотами и двускатными/вальмовыми/односкатными крышами, чёткие процедурные фасады с окнами и черепица (Ziegel), а также настоящие аэроснимки HVBG DOP20 в компактном WebP, включённые по умолчанию.\n"
                "- Усиленная автовалидация карт и лицензии: перед сборкой проверяется, что ни одна вершина обычной дороги не уходит под DEMH и не висит выше +0,15 м, без ступенек > 0,30 м и уклонов > 15%; лицензия HVBG dl-de/zero-2-0 зафиксирована в LICENSES.md.",
            [DS_LANG_ES] =
                "- Terreno láser oficial HVBG DGM1 (dl-de/zero-2-0): reemplaza el DEM satelital de 30 m por topografía LiDAR DGM1 de 1 m remuestreada a ~4 m sin costuras (0,000 m).\n"
                "- Anclaje estricto de carreteras al suelo (+0,08 m): teselación de 5–8 m, anulación de calles apiladas por layer sin bridge=*, y rampas suaves de 20–30 m en puentes reales.\n"
                "- Aspecto urbano realista (HVBG LoD2 + DOP20 WebP + shaders): edificios 3D catastrales LoD2 con tejados inclinados, fachadas y tejas procedurales nítidas, y ortofotos aéreas DOP20 en WebP activas por defecto.\n"
                "- Validación estricta en validate_tiles.py (0,00–0,15 m sobre DEMH, pendiente <= 15%) y licencia dl-de/zero-2-0 documentada en LICENSES.md.",
            [DS_LANG_FR] =
                "- Relief LiDAR officiel HVBG DGM1 (dl-de/zero-2-0) : remplace le MNT satellitaire de 30 m par le modèle nu DGM1 de 1 m rééchantillonné à ~4 m sans raccord (0,000 m).\n"
                "- Ancrage strict des routes au sol (+0,08 m) : segments de 5–8 m, suppression des rues empilées issues du tag layer seul, et rampes douces de 20–30 m pour les vrais ponts.\n"
                "- Rendu urbain réaliste (HVBG LoD2 + DOP20 WebP + shaders) : bâtiments cadastraux 3D LoD2 à toitures inclinées, façades/fenêtres et tuiles procédurales nettes, et orthophotos DOP20 WebP activées par défaut.\n"
                "- Validation stricte validate_tiles.py (0,00–0,15 m au-dessus du DEMH, pente <= 15 %) et licence dl-de/zero-2-0 ajoutée dans LICENSES.md.",
        },
    },
    {
        .version = "0.6.1",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.6.1 — Smooth Road Elevations, Conformed Seamless Terrain, Zero Car Sinking & Automated Map Validation",
            [DS_LANG_DE] = "v0.6.1 — Geglättete Straßenprofile, nahtloses Gelände, kein Einsinken mehr & automatische Kartenprüfung",
            [DS_LANG_RU] = "v0.6.1 — Сглаженные высоты дорог, выровненный бесшовный рельеф, исправление проваливания авто и автовалидация карт",
            [DS_LANG_ES] = "v0.6.1 — Perfiles viales suavizados, terreno continuo sin costuras, cero hundimiento y validación automática de mapas",
            [DS_LANG_FR] = "v0.6.1 — Profils routiers lissés, terrain continu sans raccords, zéro enfoncement et validation automatique des cartes",
        },
        .body = {
            [DS_LANG_EN] =
                "- Smooth Longitudinal Road Profiles & Unified Bridges: Map Builder now denoises Terrarium DEM across tiles, assigns uniform clearance per connected bridge component, and runs a global per-node road/tram elevation solver (weighted smoothing + exact grade projection <= 6.5–11.5%) — eliminating rollercoaster bumps, vertical bridge cliffs, and intersection height steps.\n"
                "- Seamless Tile Clipping & Road-Conformed Terrain (DEMH): every road and PTST transit corridor is clipped cleanly to exact Slippy tile borders (eliminating cross-tile ghost roads), and a single unified global DEMH grid conforms terrain smoothly below all ground roads with 0.000 m seam error and zero grass poking through asphalt.\n"
                "- Single Exact Planar Surface Height for Graphics & Physics (Zero Car Sinking): player vehicles, AI traffic, buses, and trams now sample the exact same planar road/rail geometry rendered in WebGL2, with zero 1-frame pitch/height lag, exact GLB wheel axle sampling, and KVG trams riding cleanly on 1.435 m steel bogies atop the steel rail heads.\n"
                "- Mandatory Automated Map Quality Gate (validate_tiles.py): Map Builder CI now validates every compiled .dsmt tile for DEMH seams, road slopes (<= 15% / <= 12% bridges), height steps (<= 0.30 m), junction alignment, and terrain clearance before publishing.",
            [DS_LANG_DE] =
                "- Geglättete Straßenlängsprofile & einheitliche Brücken: Der Map Builder entrauscht Terrarium-DEM kachelübergreifend, vergibt einheitliche Durchfahrtshöhen je Brückenverbund und löst alle Straßen-/Tram-Knoten global (Glättung + exakte Steigungsbegrenzung <= 6,5–11,5 %) — Schluss mit Achterbahn-Wellen, Brückensprüngen und Kreuzungsstufen.\n"
                "- Exakter Kachelschnitt & straßenkonformes Gelände (DEMH): Alle Straßen und ÖPNV-Linien werden exakt an Kachelgrenzen geschnitten (keine Geisterstraßen mehr), und ein einheitliches globales DEMH-Raster senkt das Gelände nahtlos (0,000 m Kachelnaht) unter jede Fahrbahn — kein Gras durch Asphalt.\n"
                "- Einheitliche exakte Höhenquelle für Grafik & Physik (kein Einsinken mehr): Spielerfahrzeug, KI-Verkehr, Busse und Bahnen nutzen dieselbe planare Fahrbahn-/Gleisgeometrie wie WebGL2 ohne 1-Frame-Verzug; KVG-Bahnen fahren mit Stahldrehgestellen exakt auf den Schienenköpfen.\n"
                "- Automatische Karten-Qualitätsprüfung (validate_tiles.py): Die Map-Builder-CI prüft jede .dsmt-Kachel automatisch auf Steigungen, Höhenstufen, Kreuzungen, Kachelnähte und Geländefreiheit vor der Veröffentlichung.",
            [DS_LANG_RU] =
                "- Сглаженный продольный профиль дорог и единые мосты: Map Builder предварительно очищает DEM от шумов между тайлами, задаёт единый клиренс для связных мостовых пролётов и запускает глобальный решатель высот по всем узлам дорог и трамвайных путей (сглаживание + строгое ограничение уклонов <= 6,5–11,5%), полностью убирая «американские горки», вертикальные обрывы мостов и ступеньки на перекрёстках.\n"
                "- Точная обрезка по границам тайлов и выровненный рельеф (DEMH): все дороги и маршруты PTST обрезаются точно по границам тайлов без «призрачных» дублей на стыках, а единая глобальная сетка DEMH плавно врезает рельеф под дорожным полотном с нулевой погрешностью на стыках тайлов (0,000 м) и без травы на асфальте.\n"
                "- Единый точный источник высоты для рендера и физики (машины больше не проваливаются): авто игрока, AI-трафик, автобусы и трамваи берут высоту строго с той же планарной геометрии дороги/рельсов, что рисует WebGL2 — без задержки на 1 кадр, с точным опросом всех 4 колёс и стальными тележками трамваев ровно поверх рельсов.\n"
                "- Обязательная автовалидация карт в CI (validate_tiles.py): перед публикацией тайлов скрипт проверяет каждый .dsmt на уклоны (<= 15% / <= 12% на мостах), ступеньки (<= 0,30 м), совпадение высот на перекрёстках, стыки тайлов и отсутствие вылезающей земли.",
            [DS_LANG_ES] =
                "- Perfiles longitudinales suavizados y puentes unificados: Map Builder filtra el DEM y aplica un solucionador global de elevación por nodo con límite de pendiente (<= 6,5–11,5%), eliminando montañas rusas, saltos en puentes y escalones en cruces.\n"
                "- Recorte exacto de teselas y terreno conformado (DEMH): carreteras y rutas PTST recortadas exactamente en bordes de tesela y rejilla global DEMH sin costuras (0,000 m) siempre bajo el asfalto.\n"
                "- Fuente única de altura para gráficos y física: jugador, tráfico IA, autobuses y tranvías muestrean exactamente la misma geometría planar renderizada en WebGL2 sin retardo ni hundimiento en el asfalto.\n"
                "- Validación automática obligatoria (validate_tiles.py) integrada en CI antes de publicar teselas .dsmt.",
            [DS_LANG_FR] =
                "- Profils routiers lissés et ponts unifiés : le Map Builder filtre le MNT et résout globalement l'altitude de chaque nœud routier/tram avec limitation de pente (<= 6,5–11,5 %), éliminant montagnes russes, marches aux carrefours et falaises de ponts.\n"
                "- Découpage exact aux bords de tuiles et terrain conformé (DEMH) : routes et lignes PTST découpées sans fantômes inter-tuiles, et grille DEMH globale sans raccord (0,000 m) toujours sous l'asphalte.\n"
                "- Source unique d'altitude pour rendu et physique : véhicule joueur, trafic IA, bus et tramways utilisent la même géométrie planaire que WebGL2 sans décalage ni enfoncement dans la chaussée.\n"
                "- Validation automatique obligatoire (validate_tiles.py) exécutée en CI avant toute publication de tuiles .dsmt.",
        },
    },
    {
        .version = "0.6.0",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.6.0 — Real OSM/GTFS Public Transit Routes, Glowing Front & Rear LED Matrix Displays & Offline PWA Resilience",
            [DS_LANG_DE] = "v0.6.0 — Echte OSM/GTFS-ÖPNV-Linien, leuchtende Front-/Heck-LED-Anzeigen & vollständige Offline-PWA-Fähigkeit",
            [DS_LANG_RU] = "v0.6.0 — Живой общественный транспорт по реальным маршрутам OSM/GTFS, светящиеся LED-табло спереди и сзади и офлайн-режим PWA",
            [DS_LANG_ES] = "v0.6.0 — Rutas reales OSM/GTFS de transporte público, paneles LED luminosos delanteros/traseros y modo sin conexión PWA",
            [DS_LANG_FR] = "v0.6.0 — Lignes réelles OSM/GTFS de transports publics, girouettes LED lumineuses avant/arrière et mode hors ligne PWA",
        },
        .body = {
            [DS_LANG_EN] =
                "- Real Regional Transit Corridors (OSM + GTFS -> .dsmt PTST): Map Builder now extracts real OpenStreetMap transit relations (type=route, route=bus/tram/light_rail with ref, to, interval, and colour) plus optional GTFS headsign enrichment into the binary PTST tile chunk. KVG trams (e.g. Line 5) ride strictly on real 3D standard-gauge 1.435 m steel tram rails (railway=tram), while NVV buses (e.g. Lines 51, 61, 62) follow authentic street routes and stop at real OSM Haltestellen with German Zeichen 224 H poles, glass passenger shelters, and StVO § 20 flashing Warnblinker.\n"
                "- Glowing Front & Rear Emissive LED Matrix Boards: pure-C23 procedural 5×7 dot-matrix bitmap font with full German UTF-8 support (ÄÖÜäöüß) renders crisp self-illuminating amber Mobitec/Lawo LED destination displays on every bus and tram — large route number + real destination above the windshield (e.g. '5 BAUNATAL', '61 GROßENRITTE') and a high-visibility rear route-number board clearly legible from behind both day and night.\n"
                "- Full Offline Resilience (PWA Service Worker + Local Simulation): added web/sw.js and Web App Manifest caching the app shell, WASM engine, vehicle assets, and loaded .dsmt tiles so driving, real PTST routes, stops, and glowing LED boards keep working seamlessly without internet connectivity.\n"
                "- Upgraded Minimap & 2D Interactive Map: displays real tram rail corridors, Haltestellen (H) stop markers, and live route + destination badges (e.g. '5 → Baunatal', '61 → Großenritte').",
            [DS_LANG_DE] =
                "- Echte regionale ÖPNV-Linien (OSM + GTFS -> .dsmt PTST): Der Map Builder extrahiert jetzt reale OpenStreetMap-Linienrelationen (type=route, route=bus/tram/light_rail inkl. ref, to, interval und colour) sowie optionale GTFS-Daten in den binären PTST-Kachel-Chunk. KVG-Straßenbahnen (z. B. Linie 5) fahren exakt auf echten 3D-Normalspurgleisen (1,435 m, railway=tram), während NVV-Busse (z. B. Linien 51, 61, 62) ihren realen Linienwegen folgen und an echten OSM-Haltestellen (Zeichen 224 H-Schild, Wartehäuschen) mit StVO-§-20-Warnblinker halten.\n"
                "- Leuchtende Front- und Heck-LED-Matrixanzeigen: Eine reine C23-5×7-Punktmatrix-Schriftart mit voller deutscher UTF-8-Unterstützung (ÄÖÜäöüß) erzeugt selbstleuchtende bernsteinfarbene LED-Zielanzeigen an jedem Bus und jeder Tram — große Liniennummer + reales Fahrziel über der Frontscheibe (z. B. '5 BAUNATAL', '61 GROßENRITTE') sowie eine gut lesbare Liniennummer am Heck bei Tag und Nacht.\n"
                "- Volle Offline-Fähigkeit (PWA Service Worker & lokale Simulation): Neuer Service Worker (web/sw.js) und Web-App-Manifest cachen App-Shell, WASM-Engine, Fahrzeuge und geladene .dsmt-Kacheln — Fahren, echte ÖPNV-Linien und leuchtende LED-Anzeigen laufen auch komplett ohne Internetverbindung flüssig weiter.\n"
                "- Verbesserte Minikarte & 2D-Vollbildkarte: Zeigt reale Straßenbahngleise, grüngelbe H-Haltestellen sowie Live-Liniennummern samt Fahrziel (z. B. '5 → Baunatal', '61 → Großenritte').",
            [DS_LANG_RU] =
                "- Реальные маршруты общественного транспорта (OSM + GTFS -> чанк PTST в .dsmt): Map Builder извлекает настоящие маршрутные отношения OpenStreetMap (type=route, route=bus/tram/light_rail с тегами ref, to, interval, colour) и поддерживает обогащение из GTFS. Трамваи KVG (например, линия 5) движутся строго по реальным 3D-трамвайным путям колеи 1,435 м (railway=tram), а автобусы NVV (51, 61, 62 и др.) — по своим маршрутным улицам с остановками на реальных пунктах Haltestellen (знаки 224 H, стеклянные павильоны) и включённой аварийкой по StVO § 20.\n"
                "- Светящиеся светодиодные LED-табло спереди и сзади: процедурный пиксельный шрифт 5×7 на чистом C23 с полной поддержкой немецкого UTF-8 (ÄÖÜäöüß) формирует самосветящиеся янтарные матричные табло на каждом автобусе и трамвае — крупный номер маршрута и конечная остановка спереди над лобовым стеклом (например, '5 BAUNATAL', '61 GROßENRITTE') и крупный чёткий номер маршрута сзади, отлично читаемый днём и ночью.\n"
                "- Полная офлайн-устойчивость (PWA Service Worker + автономная локальная симуляция): добавлены web/sw.js и PWA-манифест с кешированием оболочки, WASM-ядра, 3D-моделей и загруженных тайлов .dsmt; при потере сети транспорт с маршрутами и светящимися табло продолжает работать без сбоев.\n"
                "- Обновлённая мини-карта и большая 2D-карта: отображаются реальные трамвайные пути, остановки H (Haltestellen) и подписи маршрутов с конечной остановкой ('5 → Baunatal', '61 → Großenritte').",
            [DS_LANG_ES] =
                "- Rutas reales de transporte público (OSM + GTFS -> .dsmt PTST): Map Builder extrae las relaciones reales de OpenStreetMap (route=bus/tram/light_rail con ref, to, interval y colour) y paradas Haltestellen. Los tranvías circulan estrictamente sobre vías 3D reales (railway=tram) y los autobuses recorren sus calles reales deteniéndose en paradas con luces de emergencia StVO § 20.\n"
                "- Paneles LED matriciales luminosos delante y detrás: fuente matricial 5×7 en C23 puro con soporte UTF-8 alemán (ÄÖÜäöüß) que renderiza letreros ámbar autoiluminados con número de línea + destino delante y número grande detrás, legibles de día y de noche.\n"
                "- Modo sin conexión completo (PWA Service Worker): web/sw.js y manifiesto almacenan en caché la aplicación y las teselas .dsmt cargadas para mantener la simulación y los paneles LED activos sin Internet.\n"
                "- Minimapa y mapa 2D mejorados con vías de tranvía, paradas H y etiquetas de línea + destino.",
            [DS_LANG_FR] =
                "- Lignes réelles de transports publics (OSM + GTFS -> .dsmt PTST) : Map Builder extrait les relations réelles OpenStreetMap (route=bus/tram/light_rail avec ref, to, interval, colour) et les arrêts Haltestellen. Les tramways roulent strictement sur des rails 3D réels (railway=tram) et les bus suivent leurs itinéraires avec arrêts et feux de détresse StVO § 20.\n"
                "- Girouettes LED matricielles lumineuses avant et arrière : police matricielle 5×7 en C23 pur (avec UTF-8 allemand ÄÖÜäöüß) affichant en ambre auto-éclairé le numéro de ligne et la destination à l'avant ainsi que le numéro de ligne en grand à l'arrière, lisible jour et nuit.\n"
                "- Mode hors ligne complet (PWA Service Worker) : web/sw.js et le manifeste mettent en cache l'application et les tuiles .dsmt chargées pour une simulation autonome sans connexion.\n"
                "- Minicarte et carte 2D enrichies avec les voies de tramway, arrêts H et étiquettes ligne + destination.",
        },
    },
    {
        .version = "0.5.0",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.5.0 — Categories BE (Articulated Trailer) & C1/C (12t Box Truck) + Driving School Maneuvers (Grundfahraufgaben)",
            [DS_LANG_DE] = "v0.5.0 — Klassen BE (Anhänger-Physik) & C1/C (12t Koffer-LKW) + Grundfahraufgaben (Einparken & Gefahrenbremsung)",
            [DS_LANG_RU] = "v0.5.0 — Категории BE (прицеп с физикой сцепки) и C1/C (грузовик 12 т) + Экзаменационные манёвры (Grundfahraufgaben)",
            [DS_LANG_ES] = "v0.5.0 — Categorías BE (Remolque articulado) y C1/C (Camión 12 t) + Maniobras de autoescuela (Grundfahraufgaben)",
            [DS_LANG_FR] = "v0.5.0 — Catégories BE (Remorque articulée) & C1/C (Camion 12 t) + Manœuvres d'auto-école (Grundfahraufgaben)",
        },
        .body = {
            [DS_LANG_EN] =
                "- Category BE Unlocked (Stuttgart Crossover + 4.2 m Tandem Box Trailer): real pure-C23 non-holonomic articulated hitch dynamics — trailer straightens forward and amplifies angle when reversing, complete with live HUD hitch angle gauge, jackknife warning (> 58°), independent axle terrain pitch, synchronized brake/blinker lamps, StVO 80 km/h trailer speed cap, and full visibility in F2 virtual mirrors.\n"
                "- Category C1/C Unlocked (Munich Euro-6 12t Box Truck): sculpted 7.6 m cab-over commercial distribution truck with elevated cab cockpit (2.24 m eye height), wide 4.30 m wheelbase turning radius, heavy air-brake inertia, dual rear tires, ECE R104 yellow contour stripes, and automatic German StVO LKW speed caps (60 km/h rural / 80 km/h Autobahn).\n"
                "- Interactive Driving School Maneuvers (Grundfahraufgaben): launch Parallel Parking (Längseinparken), 90° Reverse Bay Parking (Quereinparken), Emergency Braking from 40 km/h (Gefahrenbremsung with grip-adjusted stopping targets & reaction timer), and 3-Point U-Turn (Umkehren) directly on any street — rendered with glowing 3D target bays, knockable orange-white pylons, minimap markers, and live coaching card.",
            [DS_LANG_DE] =
                "- Klasse BE freigeschaltet (Stuttgart SUV + 4,2 m Tandem-Kofferanhänger): echte C23-Knickphysik am Kugelkopf — der Anhänger zieht vorwärts gerade und knickt rückwärts realistisch ein, inklusive Live-Knickwinkel-Anzeige im HUD, Knickwarnung (> 58°), eigenem Achsnickwinkel, synchronisierten Brems-/Blinkleuchten, 80-km/h-StVO-Tempolimit und voller Sicht in den F2-Rückspiegeln.\n"
                "- Klasse C1/C freigeschaltet (München Euro-6 12t Koffer-LKW): neu modellierter 7,6 m Verteiler-LKW mit hoher Kabinenperspektive (2,24 m), 4,30 m Radstand, schwerer LKW-Trägheit, Zwillingsbereifung hinten, gelben ECE-R104-Konturstreifen und automatischen StVO-LKW-Limits (60 km/h Landstraße / 80 km/h Autobahn).\n"
                "- Interaktive Grundfahraufgaben (TÜV-Training): starte Längseinparken rückwärts, Quereinparken (90°), Gefahrenbremsung aus 40 km/h (mit wetterabhängigem Bremsweg & Reaktionszeit) und Umkehren direkt auf jeder Straße — mit leuchtenden 3D-Zielboxen, umfahrbaren Pylonen, Minikarten-Markierung und Live-Fortschritt.",
            [DS_LANG_RU] =
                "- Открыта категория BE (Штутгарт Кроссовер + двухосный прицеп 4,2 м): честная физика шарнирной сцепки на C23 — прицеп выравнивается при движении вперёд и реалистично складывается задним ходом, добавлен индикатор угла сцепки в HUD и предупреждение о складывании (> 58°), независимый наклон оси на мостах, синхронные стоп-сигналы/поворотники, лимит 80 км/ч по StVO и обзор прицепа в зеркалах F2.\n"
                "- Открыта категория C1/C (Мюнхен Фургон Euro-6, 12 т): детальный немецкий бескапотный грузовик 7,6 м с высокой кабиной (2,24 м), базой 4,30 м, большим радиусом разворота, инерцией тяжёлого LKW, двускатной задней осью, жёлтой контурной маркировкой ECE R104 и лимитами StVO (60 км/ч за городом / 80 км/ч на автобане).\n"
                "- Интерактивные экзаменационные манёвры (Grundfahraufgaben): параллельная парковка задним ходом, парковка в бокс 90°, экстренное торможение с 40 км/ч (Gefahrenbremsung с замером реакции и тормозного пути с учётом дождя/снега) и разворот в 3 приёма — с 3D-разметкой боксов, сбиваемыми конусами, меткой на миникарте и живой панелью прогресса.",
            [DS_LANG_ES] =
                "- Categoría BE desbloqueada (SUV Stuttgart + Remolque Tándem de 4,2 m): física real de enganche articulado en C23, indicador de ángulo en el HUD, aviso de tijera (> 58°), luces sincronizadas, límite StVO de 80 km/h y visibilidad en espejos F2.\n"
                "- Categoría C1/C desbloqueada (Camión Caja Euro-6 de 12 t): camión alemán de 7,6 m con cabina elevada, amplio radio de giro, ruedas traseras dobles, bandas reflectantes ECE R104 y límites StVO de 60/80 km/h.\n"
                "- Maniobras interactivas de autoescuela (Grundfahraufgaben): aparcamiento en paralelo, en batería 90°, frenado de emergencia desde 40 km/h y cambio de sentido con zonas 3D y conos físicos.",
            [DS_LANG_FR] =
                "- Catégorie BE débloquée (SUV Stuttgart + Remorque Tandem 4,2 m) : physique articulée d'attelage en C23, indicateur d'angle HUD, alerte mise en portefeuille (> 58°), feux synchronisés, limite StVO 80 km/h et vue dans les rétroviseurs F2.\n"
                "- Catégorie C1/C débloquée (Camion Porteur Euro-6 12 t) : camion allemand de 7,6 m à cabine avancée, grand rayon de braquage, roues jumelées, bandes ECE R104 et limites StVO 60/80 km/h.\n"
                "- Manœuvres interactives d'auto-école (Grundfahraufgaben) : créneau, bataille arrière 90°, freinage d'urgence à 40 km/h et demi-tour avec zones 3D et cônes physiques.",
        },
    },
    {
        .version = "0.4.0",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.4.0 — Real-Time Weather & Grip Physics, German RSA 21 Roadworks (Baustellen) & Public Transit (Bus/Tram)",
            [DS_LANG_DE] = "v0.4.0 — Echtzeit-Wetter & Straßenhaftung, Baustellen (RSA 21) & ÖPNV (NVV-Bus & KVG-Tram)",
            [DS_LANG_RU] = "v0.4.0 — Динамическая погода и сцепление, дорожные работы (RSA 21) и общественный транспорт (автобус/трамвай)",
            [DS_LANG_ES] = "v0.4.0 — Clima en tiempo real y adherencia, obras viales (RSA 21) y transporte público (Bus/Tranvía)",
            [DS_LANG_FR] = "v0.4.0 — Météo en temps réel et adhérence, chantiers (RSA 21) et transports publics (Bus/Tram)",
        },
        .body = {
            [DS_LANG_EN] =
                "- Dynamic Weather & Surface Grip Physics: switch smoothly between Clear, Dense Fog, Rain, Snow/Ice, or Live Real-Time Weather (keyless Open-Meteo WMO telemetry) via Settings, the HUD weather pill, or hotkey G. Wet and snowy surfaces physically increase braking distances and soften high-speed traction, paired with 3D WebGL2 rain/snow precipitation, glossy wet asphalt, snow-frosted terrain/roofs/trees, and sweeping Cockpit windshield wipers.\n"
                "- German RSA 21 Roadworks (Baustellen): deterministic workzones along Baunatal & Kassel streets featuring yellow temporary lane markings (Gelbmarkierung), red/white Leitbaken (Zeichen 605) with flashing amber beacons, barriers, cones, construction equipment, automatic 30 km/h speed-limit enforcement, and map markers.\n"
                "- Public Transit Layer (NVV City Bus & KVG Tram Line 5): 3D articulated city buses and yellow-slate trams cruising local corridors, stopping at Haltestellen with flashing Warnblinker (hazard lights) and visible on F2 mirrors, minimap, and 2D fullscreen map.\n"
                "- 3 New Official German StVO Rules (15 total): StVO § 17 (Headlights required in fog, rain, snow, or darkness), StVO § 3 / RSA 21 (Baustelle 30 km/h & barrier compliance), and StVO § 20 Abs. 3 & 4 (passing a stopped hazard-flashing public bus only at walking speed!).",
            [DS_LANG_DE] =
                "- Dynamisches Wetter & Haftungsphysik: wechsel nahtlos zwischen Sonnig, Nebel, Regen, Schnee/Glatteis oder Live-Wetter (Open-Meteo WMO-Daten) über Einstellungen, das Wetter-Symbol im HUD oder Taste G. Nasse und verschneite Fahrbahnen verlängern realistisch den Bremsweg, begleitet von 3D-Regen-/Schneepartikeln, glänzendem Nassasphalt, Schneehauben auf Dächern/Bäumen und beweglichen Cockpit-Scheibenwischern.\n"
                "- Deutsche Baustellen nach RSA 21: realitätsnahe Arbeitsstellen mit gelber Baustellenmarkierung, rot-weißen Leitbaken (Zeichen 605) samt blinkenden Warnleuchten, Absperrschranken, Leitkegeln, Baufahrzeug, automatischer 30-km/h-Begrenzung und Kartenmarkern.\n"
                "- Öffentlicher Nahverkehr (NVV-Stadtbus & KVG-Tram Linie 5): 3D-Linienbusse und Straßenbahnen im Stadtverkehr mit Haltestellen-Aufenthalten, Warnblinklicht sowie Darstellung in F2-Spiegeln, Minikarte und Vollbildkarte.\n"
                "- 3 neue StVO-Regeln (insgesamt 15): StVO § 17 (Abblendlichtpflicht bei Nebel, Regen, Schnee oder Dunkelheit), StVO § 3 / RSA 21 (Baustellen-Tempolimit 30 & Leitbaken) sowie StVO § 20 Abs. 3 & 4 (Vorbeifahrt am haltenden Bus mit Warnblinker nur in Schrittgeschwindigkeit!).",
            [DS_LANG_RU] =
                "- Динамическая погода и физика сцепления: плавное переключение между Ясно, Густой туман, Дождь, Снег/гололёд и Реальной погодой (Open-Meteo WMO) в настройках, кликом по виджету погоды в HUD или клавишей G. Мокрый асфальт и снег реально увеличивают тормозной путь и снижают сцепление, добавлены 3D-дождь и снег на WebGL2, мокрый блеск дороги, иней на крышах/деревьях и работающие дворники в салоне.\n"
                "- Немецкие дорожные работы (Baustellen по стандарту RSA 21): жёлтая временная разметка (Gelbmarkierung), красно-белые вехи Leitbaken (знак 605) с мигающими жёлтыми фонарями, ограждения, конусы, мини-экскаватор, автоматический лимит 30 км/ч и метки на карте.\n"
                "- Общественный транспорт (городские автобусы NVV и трамвай KVG Линия 5): 3D-автобусы и трамваи, остановки на Haltestelle с включённой аварийкой (Warnblinker) и отображение в зеркалах F2, на мини-карте и на большой карте.\n"
                "- 3 новых официальных правила StVO (всего 15): StVO § 17 (обязательный ближний свет в туман/дождь/снег/ночью), StVO § 3 / RSA 21 (скорость 30 км/ч и ограждения в Baustelle) и StVO § 20 Abs. 3–4 (объезд стоящего автобуса с аварийкой строго со скоростью шага!).",
            [DS_LANG_ES] =
                "- Clima dinámico y física de agarre: alterna entre Despejado, Niebla densa, Lluvia, Nieve/Hielo o Clima en vivo (Open-Meteo WMO) desde Ajustes, el HUD o la tecla G, con lluvia/nieve 3D en WebGL2, asfalto mojado reflectante, nieve en tejados/árboles y limpiaparabrisas en cabina.\n"
                "- Obras viales alemanas (RSA 21 Baustellen): marcas viales amarillas temporales, balizas Leitbaken con luces ámbar parpadeantes, vallas, conos, maquinaria y límite automático de 30 km/h.\n"
                "- Transporte público (Autobús NVV y Tranvía KVG Línea 5): autobuses urbanos y tranvías 3D con paradas, luces de emergencia (Warnblinker) y visibilidad en espejos F2 y mapas.\n"
                "- 3 nuevas reglas oficiales StVO (15 en total): StVO § 17 (luces obligatorias), StVO § 3 / RSA 21 (velocidad en obra) y StVO § 20 Abs. 3–4 (paso a velocidad de peatón junto a bus con intermitentes de emergencia).",
            [DS_LANG_FR] =
                "- Météo dynamique et physique d'adhérence : basculez entre Dégagé, Brouillard dense, Pluie, Neige/Verglas ou Météo en direct (Open-Meteo WMO) via les Paramètres, le HUD ou la touche G, avec pluie/neige 3D WebGL2, chaussée mouillée réfléchissante, neige sur les toits/arbres et essuie-glaces en vue cockpit.\n"
                "- Chantiers allemands (RSA 21 Baustellen) : marquage jaune temporaire, balises Leitbaken à feux ambre clignotants, barrières, cônes, engin de chantier et limitation automatique à 30 km/h.\n"
                "- Transports publics (Bus NVV et Tram KVG Ligne 5) : bus urbains et tramways 3D avec arrêts sous feux de détresse (Warnblinker), visibles dans les rétroviseurs F2 et sur les cartes.\n"
                "- 3 nouvelles règles officielles StVO (15 au total) : StVO § 17 (feux obligatoires), StVO § 3 / RSA 21 (vitesse en chantier) et StVO § 20 Abs. 3–4 (dépassement au pas d'un bus arrêté avec feux de détresse).",
        },
    },
    {
        .version = "0.3.0",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.3.0 — Live German StVO Rules Engine, AI Road Traffic, Pedestrians & Cyclists, and TÜV Practical Exam",
            [DS_LANG_DE] = "v0.3.0 — Live-StVO-Regelengine, KI-Straßenverkehr, Fußgänger & Radfahrer sowie Praktische Prüfung (TÜV)",
            [DS_LANG_RU] = "v0.3.0 — Движок ПДД (StVO), живой ИИ-трафик, пешеходы и велосипедисты, и практический экзамен (TÜV)",
            [DS_LANG_ES] = "v0.3.0 — Motor de normas StVO en vivo, tráfico IA, peatones y ciclistas, y Examen Práctico (TÜV)",
            [DS_LANG_FR] = "v0.3.0 — Moteur de règles StVO en direct, trafic IA, piétons et cyclistes, et Examen Pratique (TÜV)",
        },
        .body = {
            [DS_LANG_EN] =
                "- Pure C23 Real-Time StVO Rules Engine & Live Driving Instructor: evaluates 12 German traffic rules in real time — Speed Limits (StVO § 3 Abs. 3), Red Lights (StVO § 37 Abs. 2), STOP Sign full-stop compliance (Anlage 2 Z. 206), One-Way streets (Z. 220/267), Turn Signals (StVO § 9 Abs. 1), Right-Hand Lane discipline (StVO § 2), Zebra Crossing yield (StVO § 26 Abs. 1), 1.5 m Cyclist passing clearance (StVO § 5 Abs. 4), Safe Following Distance (StVO § 4), Right-of-Way / Rechts vor Links (StVO § 8), and Collisions (StVO § 1).\n"
                "- Clickable official law citations: every violation banner and itemized log entry links directly to the exact German statute on gesetze-im-internet.de/stvo_2013/ with localized driving-school coaching tips.\n"
                "- TÜV-Style Practical Exam Mode: start a timed 5-minute / 1.2 km practical driving test right from the StVO panel with real-time distance/time/score tracking and an itemized Bestanden / Nicht bestanden report card.\n"
                "- Living C23 AI Road Traffic: up to 24 configurable European AI vehicles (Compact Hatch, Sport Sedan, Crossover SUV, High-Roof Van) cruising on real Baunatal & Kassel roads and bridges with IDM following distance, synchronized red-light stopping, zebra crossing yielding, working headlights/brake lights/blinkers, metallic clearcoat PBR, soft contact shadows, physical collision handling, and live markers on both the WebGL2 minimap and fullscreen map.\n"
                "- Animated Pedestrians & Urban Cyclists: sidewalk walkers, zebra-crossing pedestrians (whom both AI traffic and the player must yield to), and urban cyclists riding along right curbs.\n"
                "- Visual & Mobile HUD Polish: filtered stray roadside trees off road/bridge corridors and eliminated elevation-pill overlap with the mobile minimap.",
            [DS_LANG_DE] =
                "- Reine C23 Live-StVO-Regelengine & Fahrlehrer-Modus: überwacht 12 deutsche Verkehrsregeln in Echtzeit — Tempolimits (StVO § 3 Abs. 3), Rotlichtverstöße (StVO § 37 Abs. 2), vollständiger Halt am STOP-Schild (Anlage 2 Z. 206), Einbahnstraßen (Z. 220/267), Blinken beim Abbiegen (StVO § 9 Abs. 1), Rechtsfahrgebot (StVO § 2), Vorrang am Zebrastreifen (StVO § 26 Abs. 1), 1,5 m Seitenabstand zu Radfahrern (StVO § 5 Abs. 4), Sicherheitsabstand (StVO § 4), Vorfahrt / Rechts vor Links (StVO § 8) und Kollisionen (StVO § 1).\n"
                "- Direkt anklickbare Paragraphen: jeder Hinweis und jeder Protokolleintrag verlinkt direkt auf den passenden Paragraphen bei gesetze-im-internet.de/stvo_2013/ samt verständlichem Fahrschul-Tipp.\n"
                "- Praktische Prüfung (TÜV-Modus): starte eine zeitgesteuerte 5-Minuten- / 1,2-km-Prüfungsfahrt mit Live-Auswertung (Bestanden / Nicht bestanden) und detailliertem Fehlerprotokoll.\n"
                "- Lebendiger C23 KI-Straßenverkehr: bis zu 24 einstellbare europäische KI-Fahrzeuge (Kompakt, Sport-Limousine, SUV, Transporter) fahren auf den echten Straßen und Brücken von Baunatal & Kassel — inklusive IDM-Abstand, Halt an roten Ampeln, Anhalten am Zebrastreifen, funktionsfähigen Brems-/Blink-/Scheinwerferleuchten, Metallic-PBR-Shader, Kontaktschatten, Kollisionsphysik sowie Live-Markern auf Minikarte und Vollbildkarte.\n"
                "- Animierte Fußgänger & Radfahrer: Passanten auf Gehwegen, Fußgänger auf Zebrastreifen und Radfahrer am rechten Fahrbahnrand.\n"
                "- Feinschliff für Grafik & Smartphone-HUD: Bäume auf Fahrbahnen/Brückenrampen werden sauber herausgefiltert, und die Höhenanzeige überlappt auf schmalen Smartphones nicht mehr die Minikarte.",
            [DS_LANG_RU] =
                "- Движок ПДД (StVO) на чистом C23 и режим «Инструктор автошколы»: отслеживает 12 реальных правил StVO в реальном времени — скоростной режим (StVO § 3 Abs. 3), проезд на красный (StVO § 37 Abs. 2), полная остановка у знака STOP (Anlage 2 Z. 206), односторонние улицы (Z. 220/267), поворотники (StVO § 9 Abs. 1), правая полоса (StVO § 2), приоритет пешеходов на зебре (StVO § 26 Abs. 1), боковой интервал ≥ 1,5 м до велосипедистов (StVO § 5 Abs. 4), дистанция (StVO § 4), помеха справа / Rechts vor Links (StVO § 8) и столкновения (StVO § 1).\n"
                "- Кликабельные ссылки на закон: каждое уведомление и запись в журнале нарушений содержат точную ссылку на параграф StVO (gesetze-im-internet.de/stvo_2013/) и подсказку инструктора.\n"
                "- Режим практического экзамена (TÜV): заезд на 1,2 км за 5 минут с контролем проходного балла (≥ 75), мгновенным провалом за критические нарушения (красный свет, ДТП, встречка, пешеход) и итоговым отчётом «Экзамен сдан / не сдан».\n"
                "- Живой ИИ-трафик на C23: до 24 настраиваемых европейских ИИ-автомобилей (хэтчбек, седан, кроссовер, фургон) едут по реальным улицам и мостам Баунаталя и Касселя, останавливаются на красный и перед зебрами, соблюдают дистанцию (IDM), включают стоп-сигналы/поворотники/фары, рендерятся с металлик-шейдером и тенями и видны на мини-карте и большой карте.\n"
                "- Анимированные пешеходы и велосипедисты: прохожие на тротуарах, пешеходы на переходах-зебрах и велосипедисты у правого края проезжей части.\n"
                "- Улучшения графики и мобильного HUD: исключены деревья, попадавшие на полотно дорог/мостов, и устранено наложение индикатора высоты на мини-карту смартфона.",
            [DS_LANG_ES] =
                "- Motor de normas StVO en vivo en C23 e Instructor de autoescuela: evalúa 12 reglas alemanas en tiempo real — límites de velocidad (StVO § 3), semáforos en rojo (StVO § 37), detención completa en STOP (Z. 206), sentido único (Z. 220/267), intermitentes (StVO § 9), carril derecho (StVO § 2), pasos de cebra (StVO § 26), separación de 1,5 m con ciclistas (StVO § 5), distancia de seguridad (StVO § 4), prioridad a la derecha (StVO § 8) y colisiones (StVO § 1).\n"
                "- Citas legales clicables: cada aviso e historial enlaza directamente con el artículo oficial de la StVO en gesetze-im-internet.de/stvo_2013/.\n"
                "- Modo Examen Práctico (TÜV): prueba cronometrada de 5 min / 1,2 km con evaluación automática (Aprobado / Suspenso) e informe detallado.\n"
                "- Tráfico IA vivo en C23: hasta 24 vehículos europeos (compacto, berlina, SUV, furgoneta) con parada en semáforos y pasos de cebra, modelo IDM, luces funcionales, colisiones físicas y marcadores en el minimapa y mapa completo.\n"
                "- Peatones y ciclistas animados en aceras, pasos de peatones y arcenes.\n"
                "- Mejoras visuales y HUD móvil: eliminados los árboles sobre calzadas/puentes y corregido el solapamiento en móviles.",
            [DS_LANG_FR] =
                "- Moteur de règles StVO en direct en C23 et Moniteur d'auto-école : évalue 12 règles allemandes en temps réel — limitations (StVO § 3), feux rouges (StVO § 37), arrêt complet au STOP (Z. 206), sens uniques (Z. 220/267), clignotants (StVO § 9), voie de droite (StVO § 2), passages piétons (StVO § 26), distance latérale de 1,5 m avec cyclistes (StVO § 5), distance de sécurité (StVO § 4), priorité à droite (StVO § 8) et collisions (StVO § 1).\n"
                "- Références juridiques cliquables vers le texte officiel StVO (gesetze-im-internet.de/stvo_2013/).\n"
                "- Mode Examen Pratique (TÜV) : parcours chronométré de 5 min / 1,2 km avec verdict automatique (Réussi / Échoué) et bilan détaillé.\n"
                "- Trafic IA vivant en C23 : jusqu'à 24 véhicules européens (compacte, berline, SUV, fourgon) respectant feux rouges, passages piétons et distances IDM avec feux fonctionnels, shader métallisé, collisions et affichage sur la minicarte et la carte.\n"
                "- Piétons et cyclistes animés sur les trottoirs, passages zébrés et chaussées.\n"
                "- Finitions visuelles et HUD mobile : filtrage des arbres sur les routes/ponts et correction du chevauchement sur smartphone.",
        },
    },
    {
        .version = "0.2.2",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.2.2 — Sculpted German Category B 3D cars, glossy metallic PBR & glass shader, contact shadows & compact circular license picker",
            [DS_LANG_DE] = "v0.2.2 — Neue deutsche 3D-Fahrzeuge (Klasse B), Metallic-Lack & Glas-Shader, Kontaktschatten & kompakte runde Klassenwahl",
            [DS_LANG_RU] = "v0.2.2 — Новые немецкие 3D-модели категории B, металлик-шейдер с тонировкой и тенью под кузовом, компактный выбор категорий прав",
            [DS_LANG_ES] = "v0.2.2 — Nuevos coches alemanes 3D (Clase B), pintura metálica PBR y cristales, sombra de contacto y selector circular compacto",
            [DS_LANG_FR] = "v0.2.2 — Nouvelles voitures allemandes 3D (Catégorie B), peinture métallisée PBR & vitres, ombre de contact et sélecteur circulaire",
        },
        .body = {
            [DS_LANG_EN] =
                "- Sculpted German Category B 3D lineup (100% FOSS AGPLv3, debadged): Wolfsburg Compact (Golf-class hatchback in Atlantic Blue Metallic), Munich Sport Sedan (BMW 3-class with twin kidney grilles, Hofmeister kink & L-shaped LED taillights in Mineral Silver Metallic), and Stuttgart Luxury Crossover (Mercedes GLC-class with chrome twin-louvre grille & brushed aluminum roof rails in Hyacinth Red Metallic).\n"
                "- High-detail automotive geometry & real dimensions: lofted smooth bodywork, round wheel arches with inner wells, profiled tires on 3D multi-spoke alloy wheels with brake rotors & calipers, curved aerodynamic side mirrors, visible two-tone interior cabin with turning steering wheel, working LED headlights/taillights/blinkers, and crisp maureranton.com rear Euro plate.\n"
                "- Upgraded WebGL2 automotive shaders: metallic clearcoat paint with Fresnel sky/horizon reflections, two-pass semi-transparent tinted glazing revealing the interior cabin, and a soft ambient-occlusion ground contact shadow beneath the chassis and all four tires.\n"
                "- Compact circular license category picker: replaced bulky square cards with 9 crisp circular StVO-style SVG vehicle silhouettes (AM, A1/A2/A, B, BE, C1/C, C1E/CE, D1/D, D1E/DE, L/T) with compact labels and full localized hover descriptions.\n"
                "- Documented 3D asset provenance, FOSS evaluation, and debadging policy in assets/vehicles/LICENSES.md.",
            [DS_LANG_DE] =
                "- Neu modellierte deutsche 3D-Fahrzeuge der Klasse B (100% FOSS AGPLv3, ohne Markenembleme): Wolfsburg Kompakt (Golf-Klasse in Atlantikblau Metallic), München Sport-Limousine (3er-Klasse mit Doppelniere, Hofmeister-Knick & L-förmigen LED-Rückleuchten in Mineralsilber Metallic) und Stuttgart Premium-SUV (GLC-Klasse mit Chrom-Kühlergrill & Dachreling in Hyazinthrot Metallic).\n"
                "- Detailreiche Karosserie & reale Abmessungen: sanft geschwungene Formen, runde Radhäuser, profilierte Reifen auf 3D-Mehrspeichen-Alufelgen mit Bremsscheiben & Bremssätteln, aerodynamische Seitenspiegel, sichtbarer Innenraum mit drehendem Lenkrad, funktionierende LED-Beleuchtung und gut lesbares maureranton.com-Heckkennzeichen.\n"
                "- Verbesserter WebGL2-Fahrzeug-Shader: glänzender Metallic-Klarlack mit Fresnel-Himmel-/Horizont-Reflexion, halbtransparent getönte Scheiben mit Blick in den Innenraum und weicher Boden-Kontaktschatten unter Karosserie und Rädern.\n"
                "- Kompakte runde Führerscheinklassen-Auswahl: Die großen Kacheln wurden durch 9 kompakte runde SVG-Fahrzeugsilhouetten (AM, A1/A2/A, B, BE, C1/C, C1E/CE, D1/D, D1E/DE, L/T) mit Kurzcode und lokalisiertem Tooltip ersetzt.\n"
                "- Vollständige Lizenz- und Herkunftsdokumentation aller 3D-Modelle in assets/vehicles/LICENSES.md.",
            [DS_LANG_RU] =
                "- Новая линейка 3D-автомобилей категории B в стиле немецких марок (100% FOSS AGPLv3, без защищённых шильдиков): Вольфсбург Компакт (хэтчбек класса VW Golf в цвете Atlantic Blue Metallic), Мюнхен Спорт-Седан (класс BMW 3 Series с двойной решёткой, изгибом Хофмайстера и L-образными LED-фонарями в Mineral Silver Metallic) и Штутгарт Премиум-Кроссовер (класс Mercedes GLC с хромированной решёткой и рейлингами в Hyacinth Red Metallic).\n"
                "- Проработанная 3D-геометрия и реальные габариты: плавные обводы кузова, круглые колёсные арки с нишами, профилированные шины на 3D-дисках со спицами, тормозные диски с суппортами, боковые зеркала, видимый двухцветный салон с вращающимся рулём, рабочие LED-фары/стоп-сигналы/поворотники и чёткий номерной знак maureranton.com сзади.\n"
                "- Улучшенные WebGL2-материалы автомобилей: глянцевый металлик с лаковым блеском и отражением неба по Френелю, полупрозрачные тонированные стёкла с видом салона и мягкая контактная тень (AO) под днищем и колёсами.\n"
                "- Компактный выбор категорий водительских прав: громоздкие карточки заменены на 9 аккуратных круглых SVG-силуэтов транспорта (AM, A1/A2/A, B, BE, C1/C, C1E/CE, D1/D, D1E/DE, L/T) с подписями и всплывающими подсказками.\n"
                "- Зафиксированы источники, проверка FOSS-репозиториев и лицензии 3D-моделей в assets/vehicles/LICENSES.md.",
            [DS_LANG_ES] =
                "- Nueva gama 3D alemana de categoría B (100% FOSS AGPLv3, sin emblemas registrados): Wolfsburg Compacto (clase Golf en azul metálico), Múnich Berlina Sport (clase BMW 3 con parrilla doble, curva Hofmeister y pilotos LED en L en plata mineral) y Stuttgart SUV Premium (clase Mercedes GLC con parrilla cromada y barras de techo en rojo jacinto).\n"
                "- Geometría automotriz detallada y escala real: carrocería suave esculpida, pasos de rueda redondos, neumáticos perfilados con llantas multirradio 3D y pinzas de freno, retrovisores aerodinámicos, interior visible con volante giratorio, luces LED funcionales y matrícula trasera maureranton.com nítida.\n"
                "- Shaders WebGL2 mejorados para vehículos: pintura metálica con barniz brillante y reflejo Fresnel del cielo/horizonte, cristales tintados semitransparentes que muestran el habitáculo y sombra suave de contacto bajo el chasis y las ruedas.\n"
                "- Selector circular compacto de categorías de permiso: se sustituyeron las tarjetas grandes por 9 siluetas SVG circulares (AM, A1/A2/A, B, BE, C1/C, C1E/CE, D1/D, D1E/DE, L/T) con código corto y descripción emergente.\n"
                "- Procedencia y licencias 3D documentadas en assets/vehicles/LICENSES.md.",
            [DS_LANG_FR] =
                "- Nouvelle gamme allemande 3D catégorie B (100 % FOSS AGPLv3, sans logos déposés) : Wolfsburg Compacte (classe Golf bleu métallisé), Munich Berline Sport (classe BMW Série 3 avec double calandre, pli Hofmeister et feux LED en L argent minéral) et Stuttgart SUV Premium (classe Mercedes GLC à calandre chromée et barres de toit rouge jacinthe).\n"
                "- Géométrie détaillée à l'échelle réelle : carrosserie sculptée fluide, passages de roue arrondis, pneus profilés sur jantes alliage 3D multibranches avec disques et étriers, rétroviseurs profilés, habitacle visible avec volant mobile, éclairage LED complet et plaque arrière maureranton.com nette.\n"
                "- Shaders WebGL2 automobiles améliorés : peinture métallisée vernie avec reflets ciel/horizon Fresnel, vitrages teintés semi-transparents laissant voir l'intérieur et ombre de contact douce sous le châssis et les quatre pneus.\n"
                "- Sélecteur circulaire compact des catégories de permis : remplacement des grandes cartes par 9 silhouettes SVG circulaires (AM, A1/A2/A, B, BE, C1/C, C1E/CE, D1/D, D1E/DE, L/T) avec libellé court et infobulle traduite.\n"
                "- Licences et provenance des modèles 3D documentées dans assets/vehicles/LICENSES.md.",
        },
    },
    {
        .version = "0.2.1",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.2.1 — Road/bridge physics & 4-wheel tilt fix, grass-free asphalt, 3D bridges & mobile yellow steering slider",
            [DS_LANG_DE] = "v0.2.1 — Straßen-/Brückenphysik & 4-Rad-Neigung, grasfreier Asphalt, 3D-Brücken & gelber Lenkregler für Mobilgeräte",
            [DS_LANG_RU] = "v0.2.1 — Исправление проваливания под дорогу и наклона кузова, асфальт без травы, 3D-мосты и жёлтый ползунок руля",
            [DS_LANG_ES] = "v0.2.1 — Física en carreteras/puentes e inclinación en 4 ruedas, asfalto sin hierba, puentes 3D y deslizador amarillo",
            [DS_LANG_FR] = "v0.2.1 — Physique routes/ponts et inclinaison 4 roues, asphalte sans herbe, ponts 3D et curseur jaune mobile",
        },
        .body = {
            [DS_LANG_EN] =
                "- Unified C23 Ground Height Query: vehicle physics now samples the exact road and bridge deck surface geometry first (with seamless DEM fallback off-road), eliminating car sinking under asphalt and height drops at .dsmt tile borders.\n"
                "- Accurate 4-wheel pitch & roll: computes vehicle pitch and roll from all 4 wheel contact points on the actual road/bridge surface with smooth damping and corrected lateral roll orientation.\n"
                "- Zero grass on roads: 25x25 road-conforming terrain mesh, finer 8-10m road slope tessellation, seamless 33x33 DEM tiles, exact tile-seam scaling, and WebGL2 polygon depth offset eliminate terrain Z-fighting and grass poking through asphalt on hills and curves.\n"
                "- Real 3D bridges & multi-level interchanges: full OSM bridge=* and layer=* parsing with smooth cosine approach ramps, solid concrete decks, parapets, steel railings, underpass-aware piers, and multi-level physics height disambiguation.\n"
                "- New mobile touch steering control: replaced left/right arrow buttons with a single horizontal proportional steering slider with a bright yellow thumb, smooth auto-centering on release, and full multi-touch alongside Gas/Brake.",
            [DS_LANG_DE] =
                "- Einheitliche C23-Höhenabfrage (Ground Height Query): Die Fahrzeugphysik tastet nun direkt die reale Straßen- und Brückenfahrbahn ab (mit nahtlosem DEM-Fallback abseits der Straße) und verhindert Einsinken unter Asphalt sowie Sprünge an .dsmt-Kachelgrenzen.\n"
                "- Korrekte 4-Rad-Neigung (Pitch & Roll): Berechnung von Nick- und Rollwinkel aus allen 4 Radkontaktpunkten auf der echten Fahrbahn/Brücke mit sanfter Dämpfung und korrigierter Querneigung.\n"
                "- Kein Gras mehr auf der Straße: Straßenkonformes 25x25-Terrainnetz, feinere 8-10m-Straßentessellierung, nahtlose 33x33-DEM-Kacheln, exakte Kachelnaht-Skalierung und WebGL2-Polygon-Offset beseitigen Z-Fighting und durchbrechendes Gras an Hängen und Kurven.\n"
                "- Echte 3D-Brücken & mehrstöckige Kreuzungen: Vollständiges OSM-Parsing von bridge=* und layer=* mit sanften Zufahrtsrampen, massiver Betonbrücke, Geländern, unterführungsbewussten Pfeilern und mehrstufiger Fahrbahnhöhe für die Physik.\n"
                "- Neuer mobiler Touch-Lenkregler: Die getrennten Links-/Rechts-Pfeiltasten wurden durch einen horizontalen Proportional-Schieberegler mit auffälligem gelbem Knopf, sanfter Rückstellung zur Mitte und vollem Multitouch zusammen mit Gas/Bremse ersetzt.",
            [DS_LANG_RU] =
                "- Единый источник высоты (Ground Height Query) на C23: физика автомобиля теперь опирается на фактическую поверхность дороги и моста (с плавным fallback на DEM вне дорог), полностью устраняя проваливание машины под асфальт и разрывы на стыках тайлов .dsmt.\n"
                "- Корректный наклон кузова (pitch и roll): тангаж и крен рассчитываются по 4 точкам контакта колёс с реальной поверхностью дороги/моста с плавным демпфированием и исправленным знаком поперечного крена.\n"
                "- Устранена трава на асфальте: рельефная сетка 25×25 с выравниванием под дорожными коридорами, более мелкая тесселяция дорог (8–10 м), бесшовные DEM-тайлы 33×33, точная стыковка масштаба тайлов и WebGL2 glPolygonOffset полностью исключают Z-fighting и проступание травы на подъёмах и поворотах.\n"
                "- Полноценные 3D-мосты и многоуровневые развязки: полный парсинг OSM bridge=* и layer=*, плавные заезды (рампы), просвет над нижней дорогой, бетонное полотно, ограждения и опоры, а также многоуровневая физика проезда по мосту и под мостом.\n"
                "- Новое мобильное руление: раздельные стрелки «влево/вправо» заменены на один горизонтальный пропорциональный ползунок с ярким жёлтым бегунком, плавным автовозвратом в центр и полноценным мультитачем вместе с педалями «Газ/Тормоз».",
            [DS_LANG_ES] =
                "- Consulta unificada de altura (Ground Height Query) en C23: la física ahora consulta primero la geometría real de la calzada y puentes (con respaldo DEM continuo fuera de pista), evitando hundimientos bajo el asfalto y saltos en bordes de teselas .dsmt.\n"
                "- Inclinación precisa (pitch y roll) en 4 ruedas: calcula cabeceo y balanceo desde los 4 puntos de contacto reales sobre la carretera/puente con amortiguación suave y orientación lateral corregida.\n"
                "- Cero hierba sobre el asfalto: malla de terreno 25x25 adaptada a los corredores viales, teselación fina cada 8-10 m, teselas DEM 33x33 sin costuras y glPolygonOffset en WebGL2 eliminan el Z-fighting en cuestas y curvas.\n"
                "- Puentes 3D e intersecciones multinivel: análisis completo de OSM bridge=* y layer=* con rampas suaves, tableros de hormigón, barandillas, pilares que respetan pasos inferiores y física multinivel.\n"
                "- Nuevo control táctil de dirección móvil: se reemplazaron las flechas izquierda/derecha por un único deslizador horizontal proporcional con mando amarillo, retorno suave al centro y multitáctil completo junto a Gas/Freno.",
            [DS_LANG_FR] =
                "- Requête d'altitude unifiée (Ground Height Query) en C23 : la physique échantillonne d'abord la géométrie réelle de la chaussée et des ponts (avec repli DEM continu hors route), supprimant tout enfoncement sous l'asphalte et tout décrochage aux bordures des tuiles .dsmt.\n"
                "- Inclinaison précise (tangage et roulis) sur 4 roues : calculée aux 4 points de contact réels sur la route/pont avec amortissement fluide et sens de roulis corrigé.\n"
                "- Zéro herbe sur la route : maillage terrain 25x25 conformé sous les chaussées, tessellation routière fine tous les 8-10 m, tuiles DEM 33x33 sans couture et glPolygonOffset WebGL2 suppriment le Z-fighting dans les pentes et virages.\n"
                "- Ponts 3D et échangeurs multi-niveaux : prise en charge complète des tags OSM bridge=* et layer=* avec rampes d'accès progressives, tabliers béton, garde-corps, piles évitant les passages inférieurs et physique multi-niveaux.\n"
                "- Nouveau curseur de direction tactile mobile : remplacement des flèches gauche/droite par un curseur horizontal proportionnel à bouton jaune vif, retour fluide au centre et multi-touch complet avec Accélérateur/Frein.",
        },
    },
    {
        .version = "0.2.0",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.2.0 — Kassel corridor, real DEM hills, ETS2 visuals, DOP20 satellite, POI, Favorites, Route Advisor & Manual Transmission",
            [DS_LANG_DE] = "v0.2.0 — Kassel-Korridor, echtes Höhenmodell (DEM), ETS2-Details, DOP20-Luftbilder, POI, Favoriten, Navi & Schaltgetriebe",
            [DS_LANG_RU] = "v0.2.0 — Карта Баунаталь↔Кассель, рельеф DEM, детализация ETS2, спутник DOP20, POI, Избранное, Навигатор и МКПП",
            [DS_LANG_ES] = "v0.2.0 — Corredor Kassel, relieve DEM, detalles ETS2, satélite DOP20, POI, Favoritos, Navegador y Cambio Manual",
            [DS_LANG_FR] = "v0.2.0 — Corridor Kassel, relief DEM, détails ETS2, satellite DOP20, POI, Favoris, Navigateur et Boîte Manuelle",
        },
        .body = {
            [DS_LANG_EN] =
                "- Expanded real 3D OSM map across Baunatal <-> Kassel with real terrain elevation (DEMH heightmaps) and hill slopes.\n"
                "- ETS2-level street & city visuals: pitched German roofs (Satteldach/Walmdach), architectural window facades, PBR asphalt with lane arrows, rounded intersection curbs, street lamps, Leitpfosten, guardrails, GPU-instanced trees/forests (glDrawElementsInstanced), and directional sun shadows.\n"
                "- Open Hesse DOP20 aerial orthophoto satellite ground layer toggle.\n"
                "- Categorized OSM POIs (9 filterable categories on map & optional 3D markers) and Favorites with custom naming saved in localStorage.\n"
                "- Fullscreen interactive map (M) with driven route trail, click-to-teleport (in map & 3D), Quick Training smart teleports (roundabouts, autobahn ramps, steep hills, rail crossings, Zone 30), Google-Maps-style address/POI autocomplete with keyboard arrows, and C23 A* Route Advisor with optional voice turn guidance.\n"
                "- Photo Mode (F) with free camera, live GPS coordinates, and direct Google Maps / Google Earth links.\n"
                "- Virtual mirrors (F2), smart cockpit look, shoulder check (Z/B), free look, upgraded 3D cockpit with opacity/seat/FOV adjustment (F4), Web Gamepad/Wheel support, adjustable engine power, real graphics settings, and optional Manual Transmission (MT) with clutch, engine stall (Abwürgen), and hill rollback.\n"
                "- Click/tap HUD minimap to open the fullscreen map (close with ×, M, Esc, or smartphone Back button) and switch between archived release builds directly from What's new / Version history.\n"
                "- Full 5-language UI and changelog localization (EN, DE, RU, ES, FR).",
            [DS_LANG_DE] =
                "- Erweiterte echte 3D-OSM-Karte für Baunatal <-> Kassel mit realem Höhenprofil (DEMH) und echten Steigungen.\n"
                "- ETS2-Stadt- und Straßendetails: Satteldächer/Walmdächer, Fassadenatlas mit Fenstern, PBR-Asphalt mit Richtungspfeilen, abgerundete Bordsteinecken, Straßenlaternen, Leitpfosten, Leitplanken, GPU-instanzierte Bäume/Wälder (glDrawElementsInstanced) und dynamische Schatten.\n"
                "- Zuschaltbare Luftbild-Ebene (offene Hessen-Orthophotos DOP20).\n"
                "- Kategorisierte OSM-POIs (9 filterbare Kategorien auf der Karte & optionale 3D-Marker) sowie Favoriten mit eigener Benennung in localStorage.\n"
                "- Vollbildkarte (M) mit gefahrener Spur, Klick-Teleport (Karte & 3D), Schnelltraining-Teleports (Kreisverkehr, Autobahnauffahrt, Anfahren am Berg, Bahnübergang, Zone 30), intelligenter Adress-/POI-Suche mit Pfeiltasten-Navigation und C23-A*-Navi mit optionaler Sprachansage.\n"
                "- Fotomodus (F) mit freier Kamera, aktuellen GPS-Koordinaten sowie direkten Google-Maps- und Google-Earth-Links.\n"
                "- Virtuelle Spiegel (F2), Smart-Cockpit-Blick, Schulterblick (Z/B), freie Kamera, überarbeitetes 3D-Cockpit mit Transparenz-/Sitz-/FOV-Einstellung (F4), Lenkrad-/Gamepad-Unterstützung, einstellbare Motorleistung, echte Grafikoptionen und optionales Schaltgetriebe (MT) mit Kupplung, Abwürgen und Rückrollen am Berg.\n"
                "- Klick/Tippen auf die HUD-Minikarte öffnet die Vollbildkarte (Schließen per ×, M, Esc oder Zurück-Taste) sowie direkter Wechsel zu archivierten Versionen unter Was ist neu / Versionsverlauf.\n"
                "- Vollständige Lokalisierung von UI und Versionshistorie in allen 5 Sprachen (EN, DE, RU, ES, FR).",
            [DS_LANG_RU] =
                "- Расширение 3D-карты на Баунаталь ↔ Кассель и окрестности Гессена с реальным рельефом высот (DEMH) и подъёмами/спусками.\n"
                "- Детализация улиц и города (уровень ETS2): немецкие скатные крыши (Satteldach / Walmdach) с черепицей, текстурный атлас фасадов с окнами, PBR-асфальт со стрелками по полосам, скруглённые бордюры на перекрёстках, уличные фонари, столбики Leitpfosten, отбойники Leitplanken, массовые деревья и парки через GPU Instancing (glDrawElementsInstanced) и динамические тени.\n"
                "- Подключаемый спутниковый слой открытых аэрофотоснимков Гессена (DOP20).\n"
                "- 9 фильтруемых категорий POI из OpenStreetMap (на карте и опционально 3D-маркеры) и «Избранное» с вводом собственного названия и сохранением в localStorage.\n"
                "- Полноэкранная карта (M) с отрисовкой пройденного маршрута, телепортацией по клику на карте и в 3D, «Быстрой тренировкой» (кольцо, выезд на автобан, крутой подъём, ж/д переезд, зона 30), умным поиском адресов/POI со стрелками клавиатуры и навигатором А→Б (A* на C23) с визуальными и голосовыми подсказками.\n"
                "- Фоторежим (F): свободная пауза-камера, текущие GPS-координаты и прямые ссылки на Google Maps / Google Earth.\n"
                "- Виртуальные зеркала (F2), умный поворот камеры в кабине, взгляд через плечо (Z/B), свободный обзор, улучшенный 3D-салон с полупрозрачностью, настройкой сиденья и FOV (F4), поддержка рулей и геймпадов (Web Gamepad API), настройка мощности двигателя и графики, а также опциональная МКПП со сцеплением, возможностью заглохнуть (Abwürgen) и откатом на подъёме.\n"
                "- Нажатие на мини-карту в HUD раскрывает полноэкранную карту (закрытие по ×, M, Esc или кнопке «Назад» на смартфоне), а в окне «Что нового / История версий» доступен переход на архивные релизные сборки.\n"
                "- Полная локализация всего интерфейса и раздела «Что нового» на все 5 языков (EN, DE, RU, ES, FR).",
            [DS_LANG_ES] =
                "- Mapa 3D OSM ampliado a Baunatal <-> Kassel con relieve real (DEMH) y pendientes.\n"
                "- Detalles urbanos estilo ETS2: tejados alemanes a dos aguas, fachadas texturizadas con ventanas, asfalto PBR con flechas de carril, bordillos redondeados, farolas, postes Leitpfosten, quitamiedos, árboles/bosques con GPU Instancing (glDrawElementsInstanced) y sombras dinámicas.\n"
                "- Capa aérea satelital activable (ortofotos abiertas de Hesse DOP20).\n"
                "- POI de OSM en 9 categorías filtrables (mapa y marcadores 3D opcionales) y Favoritos con nombre propio guardados en localStorage.\n"
                "- Mapa interactivo a pantalla completa (M) con ruta recorrida, teletransporte con clic (mapa y 3D), Práctica rápida (rotonda, autopista, cuesta, paso a nivel, Zona 30), búsqueda inteligente de direcciones/POI con flechas de teclado y navegador A* en C23 con guía por voz opcional.\n"
                "- Modo Foto (F) con cámara libre, coordenadas GPS y enlaces directos a Google Maps y Google Earth.\n"
                "- Espejos virtuales (F2), mirada inteligente en cabina, vistazo por encima del hombro (Z/B), cámara libre, cabina 3D mejorada con opacidad/asiento/FOV (F4), soporte de volante/gamepad, potencia ajustable, ajustes gráficos reales y cambio manual opcional (MT) con embrague, calado del motor y retroceso en pendiente.\n"
                "- Clic/toque en el minimapa del HUD para abrir el mapa completo (cerrar con ×, M, Esc o botón Atrás) y cambio directo a versiones archivadas desde Novedades / Historial.\n"
                "- Localización completa de toda la interfaz e historial en los 5 idiomas (EN, DE, RU, ES, FR).",
            [DS_LANG_FR] =
                "- Carte 3D OSM étendue sur Baunatal <-> Kassel avec relief réel (DEMH) et pentes.\n"
                "- Détails urbains niveau ETS2 : toits allemands en pente, façades texturées avec fenêtres, asphalte PBR avec flèches de voies, bordures arrondies, lampadaires, balises Leitpfosten, glissières, arbres/forêts via GPU Instancing (glDrawElementsInstanced) et ombres dynamiques.\n"
                "- Couche d'orthophotos aériennes ouvertes de Hesse (DOP20) activable.\n"
                "- POI OSM en 9 catégories filtrables (carte et marqueurs 3D optionnels) et Favoris nommés sauvegardés dans localStorage.\n"
                "- Carte plein écran interactive (M) avec trace parcourue, téléportation au clic (carte & 3D), Entraînement rapide (rond-point, autoroute, côte, passage à niveau, Zone 30), recherche d'adresses/POI style Google Maps au clavier et navigateur A* en C23 avec guidage vocal optionnel.\n"
                "- Mode Photo (F) avec caméra libre, coordonnées GPS et liens directs vers Google Maps et Google Earth.\n"
                "- Rétroviseurs virtuels (F2), regard intelligent dans l'habitacle, contrôle d'angle mort (Z/B), caméra libre, cockpit 3D amélioré avec opacité/siège/FOV (F4), support volant/manette, puissance réglable, paramètres graphiques réels et boîte manuelle optionnelle (MT) avec embrayage, calage moteur et recul en côte.\n"
                "- Clic/appui sur la minicarte du HUD pour ouvrir la carte plein écran (fermeture via ×, M, Échap ou bouton Retour) et accès direct aux versions archivées dans Nouveautés / Historique.\n"
                "- Traduction complète de l'interface et des nouveautés dans les 5 langues (EN, DE, RU, ES, FR).",
        },
    },
    {
        .version = "0.1.0",
        .date = "2026-12",
        .title = {
            [DS_LANG_EN] = "v0.1.0 — First playable MVP on real Baunatal streets",
            [DS_LANG_DE] = "v0.1.0 — Erster spielbarer MVP auf echten Straßen von Baunatal",
            [DS_LANG_RU] = "v0.1.0 — Первый рабочий MVP на реальных улицах Баунаталя",
            [DS_LANG_ES] = "v0.1.0 — Primer MVP jugable en las calles reales de Baunatal",
            [DS_LANG_FR] = "v0.1.0 — Premier MVP jouable dans les vraies rues de Baunatal",
        },
        .body = {
            [DS_LANG_EN] =
                "- Pure C23 + WebAssembly + WebGL2 engine under GNU AGPLv3-only.\n"
                "- Real OpenStreetMap 3D map of central Baunatal (binary .dsmt tiles loaded over CORS) with raised curbs, sidewalks, textured asphalt, German StVO road markings, buildings, traffic signs, and synchronized traffic lights.\n"
                "- License category selection (Category B active; full EU category architecture ready) and 3 modular .glb vehicles with maureranton.com rear bumper plate.\n"
                "- GPS Snap-to-Road with automatic fallback to Friedrich-Ebert-Allee, 34225 Baunatal.\n"
                "- Daytime default lighting plus real astronomical sun angle and manual time-of-day slider.\n"
                "- Comfort driving physics: automatic transmission, Tempomat (cruise control), speed-sensitive steering, full vehicle lights with auto-cancel blinkers, Web Audio engine & blinker sounds, 3rd-person/hood/cockpit cameras, building collisions, and HUD with speedometer, minimap, and prominent handbrake indicator.\n"
                "- Light UI theme, localStorage settings persistence, desktop + mobile touch controls, and smartphone Back button confirmation.",
            [DS_LANG_DE] =
                "- Reine C23- + WebAssembly- + WebGL2-Engine unter GNU AGPLv3-only.\n"
                "- Echte 3D-OpenStreetMap-Karte von Baunatal-Mitte (binäre .dsmt-Kacheln per CORS) mit Bordsteinen, Gehwegen, texturiertem Asphalt, deutscher StVO-Markierung, Gebäuden, Verkehrszeichen und synchronisierten Ampeln.\n"
                "- Auswahl der Führerscheinklasse (Klasse B aktiv; Architektur für alle Klassen vorbereitet) und 3 modulare .glb-Fahrzeuge mit maureranton.com-Schriftzug am Heckstoßfänger.\n"
                "- GPS Snap-to-Road mit automatischem Fallback auf die Friedrich-Ebert-Allee, 34225 Baunatal.\n"
                "- Tageslicht als Standard sowie reale astronomische Sonnenberechnung und manueller Tageszeitregler.\n"
                "- Komfortable Fahrphysik: Automatikgetriebe, Tempomat, geschwindigkeitsabhängige Lenkung, komplette Lichtanlage mit automatischer Blinkerrückstellung, Web-Audio-Sounds, 3rd-Person-/Hauben-/Cockpit-Kamera, Gebäudekollisionen und HUD mit Tacho, Minikarte und gut sichtbarer Handbremsanzeige.\n"
                "- Helles UI-Design, Speicherung der Einstellungen in localStorage, Tastatur- und Touch-Steuerung sowie Bestätigungsdialog für die Smartphone-Zurück-Taste.",
            [DS_LANG_RU] =
                "- Движок на чистом C23 + WebAssembly + WebGL2 под лицензией GNU AGPLv3-only.\n"
                "- Реальная 3D-карта центра Баунаталя из OpenStreetMap (бинарные тайлы .dsmt по CORS): приподнятые бордюры, тротуары, текстурированный асфальт, немецкая разметка StVO, здания, дорожные знаки и рабочие синхронизированные светофоры.\n"
                "- Экран выбора категории прав (активна B, остальные категории заложены в архитектуре) и 3 модульных автомобиля (.glb) с крупной надписью maureranton.com на заднем бампере.\n"
                "- GPS и Snap to Road с автоматическим спавном на Friedrich-Ebert-Allee, 34225 Baunatal при отсутствии доступа или вне карты.\n"
                "- Дневное освещение по умолчанию, а также реальное астрономическое положение солнца и ручной ползунок времени суток.\n"
                "- Комфортная физика: АКПП, круиз-контроль (Tempomat), скорость-зависимое руление, полная светотехника с автоотключением поворотников, звук двигателя и поворотников (Web Audio), камеры (3-е лицо, капот, кабина), коллизии со зданиями и HUD (спидометр, мини-карта, постоянный индикатор ручника).\n"
                "- Светлая тема UI, сохранение настроек в localStorage, управление с клавиатуры и на смартфонах, перехват кнопки «Назад».",
            [DS_LANG_ES] =
                "- Motor puro en C23 + WebAssembly + WebGL2 bajo licencia GNU AGPLv3-only.\n"
                "- Mapa 3D real de OpenStreetMap del centro de Baunatal (teselas binarias .dsmt por CORS) con bordillos elevados, aceras, asfalto texturizado, marcas viales alemanas StVO, edificios, señales y semáforos sincronizados.\n"
                "- Selección de categoría de permiso (categoría B activa; arquitectura preparada para todas las categorías) y 3 vehículos modulares .glb con matrícula trasera maureranton.com.\n"
                "- GPS Snap-to-Road con respaldo automático en Friedrich-Ebert-Allee, 34225 Baunatal.\n"
                "- Iluminación diurna por defecto, posición astronómica real del sol y control manual de la hora.\n"
                "- Física confortable: cambio automático, Tempomat (control de crucero), dirección sensible a la velocidad, luces completas con intermitentes de retorno automático, audio Web Audio, cámaras (tercera persona, capó, cabina), colisiones con edificios y HUD con velocímetro, minimapa e indicador visible de freno de mano.\n"
                "- Interfaz clara, ajustes guardados en localStorage, controles de teclado y táctiles y confirmación del botón Atrás en móviles.",
            [DS_LANG_FR] =
                "- Moteur pur C23 + WebAssembly + WebGL2 sous licence GNU AGPLv3-only.\n"
                "- Carte 3D réelle OpenStreetMap du centre de Baunatal (tuiles binaires .dsmt via CORS) avec trottoirs, bordures surélevées, asphalte texturé, marquages allemands StVO, bâtiments, panneaux et feux synchronisés.\n"
                "- Sélection de catégorie de permis (catégorie B active ; architecture prête pour toutes les catégories) et 3 véhicules modulaires .glb avec inscription maureranton.com sur le pare-chocs arrière.\n"
                "- GPS Snap-to-Road avec repli automatique sur Friedrich-Ebert-Allee, 34225 Baunatal.\n"
                "- Éclairage de jour par défaut, calcul astronomique réel du soleil et curseur horaire manuel.\n"
                "- Physique confortable : boîte automatique, régulateur Tempomat, direction assistée selon la vitesse, éclairage complet avec rappel automatique des clignotants, sons Web Audio, caméras (3e personne, capot, habitacle), collisions avec les bâtiments et HUD avec compteur, minicarte et témoin permanent de frein à main.\n"
                "- Thème clair, sauvegarde des paramètres dans localStorage, commandes clavier et tactiles et confirmation du bouton Retour sur smartphone.",
        },
    },
};

size_t ds_changelog_count(void) {
    return DS_ARRAY_LEN(DS_CHANGELOG);
}

const ds_changelog_entry_t *ds_changelog_get(size_t index) {
    if (index >= DS_ARRAY_LEN(DS_CHANGELOG)) return nullptr;
    return &DS_CHANGELOG[index];
}
