/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Multilingual version history ("What's new") */

#include "i18n/changelog.h"

static const ds_changelog_entry_t DS_CHANGELOG[] = {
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
