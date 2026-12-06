/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Multilingual version history ("What's new") */

#include "i18n/changelog.h"

static const ds_changelog_entry_t DS_CHANGELOG[] = {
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
