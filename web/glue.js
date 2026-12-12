// SPDX-License-Identifier: AGPL-3.0-only
// DriveSim 2: Your Streets — Thin browser API glue for C23/WASM (v0.8.1)
// Strictly restricted to browser APIs unavailable directly from WASM:
// Geolocation, localStorage (settings, favorites & theory mastery), history.pushState/popstate,
// Fullscreen API, multi-touch, Web Audio API, Web Speech API, Web Gamepad API,
// Open-Meteo Live Weather, offline PWA Service Worker registration, and reflecting
// C23 simulation & TheoryExamPack state onto the minimalist HTML shell & 2D map.

(() => {
  const ASSET_VER = '0.8.1-1';
  const STORAGE_KEY = 'drivesim2_settings_v1';
  const VEH_PARAMS_KEY = 'drivesim2_veh_params_v1';
  const FAVS_KEY = 'drivesim2_favorites_v1';
  const FAV_ROUTES_KEY = 'drivesim2_fav_routes_v1';
  const THEORY_MASTERY_KEY = 'drivesim2_theory_mastery_v1';
  const LANG_MANUAL_KEY = 'drivesim2_lang_manual_v1';
  const MINIMAP_POS_KEY = 'drivesim2_minimap_pos_v1';
  const CONTROLS_OP_KEY = 'drivesim2_controls_op_v1';
  const POI_MASK_TRANSIT = 0x200;
  const TILES_BASE = 'https://drivesim-org.github.io/driving-simulator.c';
  const LIVE_URL = 'https://c.drivesim.org';
  const LANG_CODES = ['en', 'de', 'ru', 'es', 'fr'];
  const SPEECH_LANGS = ['en-US', 'de-DE', 'ru-RU', 'es-ES', 'fr-FR'];

  // String IDs matching src/i18n/i18n.h verbatim
  const STR = {
    APP_TITLE: 0, SUBTITLE: 1, SELECT_CATEGORY: 2, SELECT_VEHICLE: 3,
    COMING_SOON: 4, START_DRIVING: 5, BACK: 6, SETTINGS: 7, WHATS_NEW: 8,
    CLOSE: 9, LANGUAGE: 10, TIME_MODE: 11, TIME_DAYTIME: 12, TIME_REAL: 13,
    TIME_MANUAL: 14, TIME_HOUR: 15, AUDIO_ENABLED: 16, CAMERA_MODE: 17,
    CAM_CHASE: 18, CAM_HOOD: 19, CAM_COCKPIT: 20, GPS_LOCATING: 21,
    GPS_FALLBACK_NOTICE: 22, GPS_SNAPPED_NOTICE: 23, EXIT_CONFIRM_TITLE: 24,
    EXIT_CONFIRM_BODY: 25, CONTINUE: 26, EXIT: 27, HANDBRAKE: 28,
    CRUISE_CONTROL: 29, SPEED_UNIT_KMH: 30, COUNTRY_ACTIVE: 31,
    TRANSMISSION_AUTO: 32, CONTROLS_HINT: 33, LICENSE_NOTICE: 34,
    TRANSMISSION: 35, TRANSMISSION_MANUAL: 36, ENGINE_POWER: 37,
    GFX_QUALITY: 38, GFX_LOW: 39, GFX_MEDIUM: 40, GFX_HIGH: 41,
    SHADOWS: 42, ANTIALIAS: 43, SATELLITE_LAYER: 44, VIRTUAL_MIRRORS: 45,
    SMART_LOOK: 46, COCKPIT_OPACITY: 47, SEAT_FOV: 48, VOICE_GUIDANCE: 49,
    POI_3D_MARKERS: 50, MAP_TITLE: 51, SEARCH_PLACEHOLDER: 52,
    FAVORITES: 53, ADD_FAVORITE: 54, FAVORITE_PROMPT: 55, TELEPORT_HERE: 56,
    ROUTE_HERE: 57, CANCEL_ROUTE: 58, RENAME: 59, DELETE: 60,
    QUICK_TRAINING: 61, TRAIN_ROUNDABOUT: 62, TRAIN_AUTOBAHN: 63,
    TRAIN_HILL: 64, TRAIN_RAIL: 65, TRAIN_ZONE30: 66, POI_FILTERS: 67,
    POI_FUEL: 68, POI_SHOP: 69, POI_SCHOOL: 70, POI_SPORTS: 71,
    POI_PARKING: 72, POI_HEALTH: 73, POI_FOOD: 74, POI_GOV: 75,
    POI_LANDMARK: 76, PHOTO_MODE: 77, OPEN_GMAPS: 78, OPEN_GEARTH: 79,
    ENGINE_STALLED: 80, RESTART_ENGINE: 81, NAV_STRAIGHT: 82, NAV_LEFT: 83,
    NAV_RIGHT: 84, NAV_SLIGHT_LEFT: 85, NAV_SLIGHT_RIGHT: 86, NAV_UTURN: 87,
    NAV_ROUNDABOUT: 88, NAV_ARRIVE: 89, GAMEPAD_CONNECTED: 90,
    CURRENT_VERSION: 91, OPEN_VERSION: 92, OPEN_LATEST: 93,
    ARCHIVE_BANNER: 94, VERSION_HISTORY: 95,
    TRAFFIC_DENSITY: 96, TRAFFIC_OFF: 97, TRAFFIC_LOW: 98, TRAFFIC_NORMAL: 99,
    TRAFFIC_HEAVY: 100, STVO_INSTRUCTOR: 101, STVO_TITLE: 102,
    SAFETY_SCORE: 103, VIOLATIONS: 104, GOOD_HABITS: 105, NO_VIOLATIONS: 106,
    RESET_SCORE: 107, START_EXAM: 108, STOP_EXAM: 109, EXAM_RUNNING: 110,
    EXAM_PASSED: 111, EXAM_FAILED: 112, EXAM_HINT: 113, OPEN_LAW: 114,
    WEATHER: 115, WEATHER_CLEAR: 116, WEATHER_FOG: 117, WEATHER_RAIN: 118,
    WEATHER_SNOW: 119, WEATHER_LIVE: 120, ROADWORKS: 121, PUBLIC_TRANSIT: 122,
    WORKZONE_BADGE: 123, HEADLIGHTS_HINT: 124,
    MANEUVERS_TITLE: 125, MAN_PARALLEL: 126, MAN_BAY: 127, MAN_EBRAKE: 128,
    MAN_UTURN: 129, MAN_HINT_PARALLEL: 130, MAN_HINT_BAY: 131,
    MAN_HINT_EBRAKE: 132, MAN_HINT_UTURN: 133, MAN_STOP_NOW: 134,
    MAN_PASSED: 135, MAN_FAILED: 136, RETRY: 137, JACKKNIFE_WARN: 138,
    OFFLINE_CACHED: 139, PT_REAL_ROUTES: 140,
    CONTROLS_OPACITY: 141, POI_TRANSIT: 142, HUD_MENU_MORE: 143,
    MAIN_MENU: 144, CLICK_TELEPORT: 145,
    FULLSCREEN: 146, EXIT_FULLSCREEN: 147, VEHICLE_SETTINGS: 148,
    VEHICLE_SETTINGS_SOON: 149, VEHICLE_MODEL: 150, MY_LOCATION: 151,
    PICK_ON_MAP: 152, LOCATION_SELECTED: 153, GAME_MODES: 154,
    MODE_FREE_DRIVE: 155, MODE_DEMO_DRIVE: 156, MODE_STREET_TOUR: 157,
    MODE_DRIVING_LESSONS: 158, MODE_DRIVING_EXAM: 159, MODE_THEORY_LESSONS: 160,
    MODE_FAV_ROUTES: 161, MODE_STUDY: 162,
    SUBDESC_AM: 163, SUBDESC_A1: 164, SUBDESC_A2: 165, SUBDESC_A: 166,
    SUBDESC_B: 167, SUBDESC_BE: 168, SUBDESC_C1: 169, SUBDESC_C: 170,
    SUBDESC_C1E: 171, SUBDESC_CE: 172, SUBDESC_D1: 173, SUBDESC_D: 174,
    SUBDESC_D1E: 175, SUBDESC_DE: 176, SUBDESC_L: 177, SUBDESC_T: 178,
    TRANS_AUTO_SHORT: 179, TRANS_MANUAL_SHORT: 180, TRANS_MANUAL_ASSIST: 181,
    TRANS_MANUAL_CLUTCH: 182, TRANS_CVT: 183, TRANS_CVT_STEPLESS: 184,
    ENGINE_POWER_PS: 185, CARGO_LOAD: 186, LOAD_EMPTY: 187, LOAD_LOADED: 188,
    BUS_TYPE: 189, BUS_CITY: 190, BUS_INTERCITY: 191, CLUTCH: 192,
    TRANS_AUTO_FULL: 193,
    THEORY_TITLE: 194, THEORY_TAB_LESSONS: 195, THEORY_TAB_STUDY: 196, THEORY_TAB_EXAM: 197,
    THEORY_CHECK: 198, THEORY_NEXT: 199, THEORY_PREV: 200, THEORY_FLAG: 201,
    THEORY_SUBMIT: 202, THEORY_RETRY: 203, THEORY_PRACTICE_3D: 204, THEORY_MULTI_HINT: 205,
    THEORY_CORRECT: 206, THEORY_WRONG: 207, THEORY_PASSED: 208, THEORY_FAILED: 209,
    THEORY_FIVE_PT_FAIL: 210, THEORY_FP_SHORT: 211, THEORY_MASTERY: 212,
    THEORY_ALL_TOPICS: 213, THEORY_MISTAKES: 214, THEORY_LOADING: 215,
    TOPIC_RIGHT_OF_WAY: 216, TOPIC_SIGNS: 217, TOPIC_SPEED: 218, TOPIC_TRANSIT: 219,
    TOPIC_INTERSECTIONS: 220, TOPIC_WEATHER: 221, TOPIC_SAFETY: 222, TOPIC_CATEGORY: 223,
    AP_DEMO_TITLE: 224, AP_AUTOPILOT: 225, AP_TAKE_OVER: 226, AP_ENGAGE: 227,
    AP_DISENGAGED: 228, AP_CRUISING: 229, AP_CURVE: 230, AP_RED_LIGHT: 231,
    AP_TRAFFIC: 232, AP_PEDESTRIAN: 233, AP_TRANSIT: 234, AP_TURN_LEFT: 235,
    AP_TURN_RIGHT: 236, AP_ARRIVED: 237,
    TOUR_TITLE: 238, TOUR_DRIVE: 239, TOUR_AUTODRIVE: 240, TOUR_STOP_N: 241,
    TOUR_SKIP: 242, TOUR_COMPLETED: 243, TOUR_STOPS_WORD: 244,
    FAVRT_TITLE: 245, FAVRT_SAVE_ACTIVE: 246, FAVRT_NEW: 247, FAVRT_DRIVE: 248,
    FAVRT_AUTO: 249, FAVRT_NAME_PH: 250, FAVRT_ADD_STOP: 251, FAVRT_CREATE: 252,
    FAVRT_NO_ACTIVE: 253, FAVRT_SAVED: 254, FAVRT_ADD_CUR: 255, FAVRT_EMPTY: 256,
    MAP_ADD_TO_ROUTE: 257,
  };

  // Start Screen 5 Main Categories (strict order AM — B — C — D — L) & Subcategories
  const START_CATEGORIES = [
    {
      code: 'AM',
      svgKey: 'AM',
      defaultSub: 'AM',
      subs: [
        { code: 'AM', licId: 0, catKey: 'AM', defaultVeh: 'city_scooter_am', descStr: STR.SUBDESC_AM },
        { code: 'A1', licId: 1, catKey: 'A',  defaultVeh: 'sport_moto_a',    descStr: STR.SUBDESC_A1 },
        { code: 'A2', licId: 1, catKey: 'A',  defaultVeh: 'sport_moto_a',    descStr: STR.SUBDESC_A2 },
        { code: 'A',  licId: 1, catKey: 'A',  defaultVeh: 'sport_moto_a',    descStr: STR.SUBDESC_A },
      ],
    },
    {
      code: 'B',
      svgKey: 'B',
      defaultSub: 'B',
      subs: [
        { code: 'B',  licId: 2, catKey: 'B',  defaultVeh: 'compact_hatch', descStr: STR.SUBDESC_B },
        { code: 'BE', licId: 3, catKey: 'BE', defaultVeh: 'suv_trailer',   descStr: STR.SUBDESC_BE },
      ],
    },
    {
      code: 'C',
      svgKey: 'C',
      defaultSub: 'C',
      subs: [
        { code: 'C1',  licId: 4, catKey: 'C',  defaultVeh: 'box_truck_c',  descStr: STR.SUBDESC_C1 },
        { code: 'C',   licId: 4, catKey: 'C',  defaultVeh: 'box_truck_c',  descStr: STR.SUBDESC_C },
        { code: 'C1E', licId: 5, catKey: 'CE', defaultVeh: 'box_truck_ce', descStr: STR.SUBDESC_C1E },
        { code: 'CE',  licId: 5, catKey: 'CE', defaultVeh: 'box_truck_ce', descStr: STR.SUBDESC_CE },
      ],
    },
    {
      code: 'D',
      svgKey: 'D',
      defaultSub: 'D',
      subs: [
        { code: 'D1',  licId: 6, catKey: 'D',  defaultVeh: 'city_bus_d',  descStr: STR.SUBDESC_D1 },
        { code: 'D',   licId: 6, catKey: 'D',  defaultVeh: 'city_bus_d',  descStr: STR.SUBDESC_D },
        { code: 'D1E', licId: 7, catKey: 'DE', defaultVeh: 'city_bus_de', descStr: STR.SUBDESC_D1E },
        { code: 'DE',  licId: 7, catKey: 'DE', defaultVeh: 'city_bus_de', descStr: STR.SUBDESC_DE },
      ],
    },
    {
      code: 'L',
      svgKey: 'LT',
      defaultSub: 'L',
      subs: [
        { code: 'L', licId: 8, catKey: 'LT', defaultVeh: 'farm_tractor_l', descStr: STR.SUBDESC_L },
        { code: 'T', licId: 8, catKey: 'LT', defaultVeh: 'farm_tractor_t', descStr: STR.SUBDESC_T },
      ],
    },
  ];

  // v0.6.6 Per-Category Vehicle Parameters & Defaults (persisted separately per category in localStorage)
  const CATEGORY_TUNING = {
    AM: {
      transStyle: 'seg',
      transOptions: [
        { value: 3, strId: STR.TRANS_CVT },
        { value: 2, strId: STR.TRANS_MANUAL_SHORT },
      ],
      psOptions: [3, 15, 48, 100],
      defaults: { trans: 3, ps: 3, loaded: false, busType: 0 },
    },
    B: {
      transStyle: 'list',
      transOptions: [
        { value: 0, strId: STR.TRANS_AUTO_FULL },
        { value: 2, strId: STR.TRANS_MANUAL_ASSIST },
        { value: 1, strId: STR.TRANS_MANUAL_CLUTCH },
      ],
      psOptions: [60, 75, 95, 115, 150, 200],
      defaults: { trans: 0, ps: 150, loaded: false, busType: 0 },
    },
    C: {
      transStyle: 'seg',
      transOptions: [
        { value: 0, strId: STR.TRANS_AUTO_SHORT },
        { value: 2, strId: STR.TRANS_MANUAL_SHORT },
      ],
      psOptions: [180, 280, 420, 540],
      hasLoad: true,
      defaults: { trans: 0, ps: 280, loaded: false, busType: 0 },
    },
    D: {
      transStyle: 'seg',
      transOptions: [
        { value: 0, strId: STR.TRANS_AUTO_SHORT },
      ],
      psOptions: [250, 320, 400],
      hasBusType: true,
      defaults: { trans: 0, ps: 320, loaded: false, busType: 0 },
    },
    L: {
      transStyle: 'seg',
      transOptions: [
        { value: 2, strId: STR.TRANS_MANUAL_SHORT },
        { value: 3, strId: STR.TRANS_CVT_STEPLESS },
      ],
      psOptions: [60, 120, 200, 300],
      defaults: { trans: 2, ps: 120, loaded: false, busType: 0 },
    },
  };

  // Start Screen Game Modes (strict order 1..8 — ALL 8/8 unlocked in v0.8.0!)
  const GAME_MODES = [
    { id: 'free_drive',      strId: STR.MODE_FREE_DRIVE,      available: true },
    { id: 'demo_drive',      strId: STR.MODE_DEMO_DRIVE,      available: true },
    { id: 'street_tour',     strId: STR.MODE_STREET_TOUR,     available: true },
    { id: 'driving_lessons', strId: STR.MODE_DRIVING_LESSONS, available: true },
    { id: 'driving_exam',    strId: STR.MODE_DRIVING_EXAM,    available: true },
    { id: 'theory_lessons',  strId: STR.MODE_THEORY_LESSONS,  available: true },
    { id: 'fav_routes',      strId: STR.MODE_FAV_ROUTES,      available: true },
    { id: 'study',           strId: STR.MODE_STUDY,           available: true },
  ];

  const POI_COLORS = [
    '#f57315', '#299ef5', '#f2c71a', '#29c75c', '#2461f0',
    '#eb2e3d', '#d6528f', '#7585a3', '#a357eb',
  ];
  const POI_ICONS = ['⛽', '🛒', '🏫', '⚽', '🅿', '🏥', '☕', '🏛', '🏰'];

  let ready = false;
  let currentScreen = 0;
  let vehicleCatalog = [];
  let selectedMainCat = 'B';
  let selectedSubCat = 'B';
  const lastSubByMain = { AM: 'AM', B: 'B', C: 'C', D: 'D', L: 'L' };
  let vehParamsByCat = {};
  let preferredBVehicleId = 'compact_hatch';
  let selectedVehicleId = 'compact_hatch';
  let selectedGameMode = 'free_drive';
  let pickedAddressLabel = '';
  let lastSyncedHudStreet = '';
  let mapPickFromStart = false;
  let startToastTimer = null;
  let audioEnabled = true;
  let voiceGuidance = true;
  let poiFilterMask = POI_MASK_TRANSIT;
  let controlsOpacity = 0.55;
  let satelliteEnabled = true;
  let clickTeleportMode = false;
  let latestHud = null;
  let searchIndex = null;
  let favorites = [];
  let favRoutes = [];
  let draftRouteStops = [];
  let trainCursor = {};
  let lastViolationId = 0;
  let lastExamState = 0;
  let lastManState = 0;
  let lastTourState = 0;
  let lastLiveWeatherFetchMs = 0;
  let liveWeatherInFlight = false;
  let deSignsCatalog = null;
  let theoryPollTimer = null;
  let theoryCurrentSpot = '';

  // Input state (merged keyboard + proportional analog touch steering/pedals + HUD clutch slider + Web Gamepad)
  const keys = new Set();
  let keyClutchVal = 0.0;
  const touch = {
    steerVal: 0.0, steerDragging: false,
    gasVal: 0.0, brakeVal: 0.0,
    clutchVal: 0.0, hudClutchVal: 0.0, hudClutchDragging: false,
    horn: false,
  };
  const prevGpBtns = new Set();

  function detectBrowserLangIdx() {
    const list = (Array.isArray(navigator.languages) && navigator.languages.length > 0)
      ? navigator.languages
      : [navigator.language || 'en'];
    for (const raw of list) {
      if (typeof raw !== 'string' || !raw) continue;
      const code = raw.trim().slice(0, 2).toLowerCase();
      const idx = LANG_CODES.indexOf(code);
      if (idx >= 0) return idx;
    }
    return 0; // Fallback to EN
  }

  function applyControlsOpacity(alpha, persist) {
    const clamped = Math.max(0.20, Math.min(1.0, Number.isFinite(alpha) ? alpha : 0.55));
    controlsOpacity = clamped;
    document.documentElement.style.setProperty('--touch-opacity', clamped.toFixed(2));
    const pct = Math.round(clamped * 100);
    const rng = document.getElementById('rng-controls-op');
    const val = document.getElementById('val-controls-op');
    if (rng) rng.value = String(pct);
    if (val) val.textContent = `${pct}%`;
    if (ready && Module._ds_set_controls_opacity) {
      Module._ds_set_controls_opacity(clamped);
    }
    if (persist) {
      try { localStorage.setItem(CONTROLS_OP_KEY, String(pct)); } catch (_) {}
    }
  }

  // Minimal Web Audio API synthesizer
  const audio = {
    ctx: null, engOsc1: null, engOsc2: null, engGain: null,
    hornOsc1: null, hornOsc2: null, hornGain: null,
    ensure() {
      if (!audioEnabled) return;
      if (!this.ctx) {
        const AC = window.AudioContext || window.webkitAudioContext;
        if (!AC) return;
        this.ctx = new AC();
        const filter = this.ctx.createBiquadFilter();
        filter.type = 'lowpass';
        filter.frequency.value = 320;
        this.engGain = this.ctx.createGain();
        this.engGain.gain.value = 0.0;
        this.engOsc1 = this.ctx.createOscillator();
        this.engOsc1.type = 'sawtooth';
        this.engOsc1.frequency.value = 55;
        this.engOsc2 = this.ctx.createOscillator();
        this.engOsc2.type = 'triangle';
        this.engOsc2.frequency.value = 110;
        this.engOsc1.connect(filter);
        this.engOsc2.connect(filter);
        filter.connect(this.engGain);
        this.engGain.connect(this.ctx.destination);
        this.engOsc1.start();
        this.engOsc2.start();

        this.hornGain = this.ctx.createGain();
        this.hornGain.gain.value = 0.0;
        this.hornOsc1 = this.ctx.createOscillator();
        this.hornOsc1.type = 'sawtooth';
        this.hornOsc1.frequency.value = 400;
        this.hornOsc2 = this.ctx.createOscillator();
        this.hornOsc2.type = 'sawtooth';
        this.hornOsc2.frequency.value = 500;
        const hFilter = this.ctx.createBiquadFilter();
        hFilter.type = 'lowpass';
        hFilter.frequency.value = 1400;
        this.hornOsc1.connect(hFilter);
        this.hornOsc2.connect(hFilter);
        hFilter.connect(this.hornGain);
        this.hornGain.connect(this.ctx.destination);
        this.hornOsc1.start();
        this.hornOsc2.start();
      }
      if (this.ctx && this.ctx.state === 'suspended') {
        this.ctx.resume().catch(() => {});
      }
    },
    playStvoAlert(severity) {
      if (!audioEnabled || !this.ctx || this.ctx.state !== 'running') return;
      const now = this.ctx.currentTime;
      const tones = severity >= 3 ? [680, 460] : [580, 440];
      tones.forEach((hz, idx) => {
        const osc = this.ctx.createOscillator();
        const g = this.ctx.createGain();
        osc.type = severity >= 3 ? 'triangle' : 'sine';
        const t0 = now + idx * 0.11;
        osc.frequency.setValueAtTime(hz, t0);
        g.gain.setValueAtTime(0.055, t0);
        g.gain.exponentialRampToValueAtTime(0.0001, t0 + 0.095);
        osc.connect(g);
        g.connect(this.ctx.destination);
        osc.start(t0);
        osc.stop(t0 + 0.10);
      });
    },
    update(rpm, driving, hornOn, clickPulse, stalled) {
      if (!this.ctx) return;
      const now = this.ctx.currentTime;
      const targetGain = (audioEnabled && driving && !stalled && rpm > 100) ? 0.045 : 0.0;
      this.engGain.gain.setTargetAtTime(targetGain, now, 0.06);
      const baseHz = Math.max(36, (rpm / 60) * 1.9);
      this.engOsc1.frequency.setTargetAtTime(baseHz, now, 0.05);
      this.engOsc2.frequency.setTargetAtTime(baseHz * 2.0, now, 0.05);

      const hGain = (audioEnabled && driving && hornOn) ? 0.075 : 0.0;
      this.hornGain.gain.setTargetAtTime(hGain, now, 0.015);

      if (audioEnabled && driving && clickPulse) {
        const osc = this.ctx.createOscillator();
        const g = this.ctx.createGain();
        osc.type = 'square';
        osc.frequency.setValueAtTime(1150, now);
        osc.frequency.exponentialRampToValueAtTime(320, now + 0.025);
        g.gain.setValueAtTime(0.06, now);
        g.gain.exponentialRampToValueAtTime(0.0001, now + 0.028);
        osc.connect(g);
        g.connect(this.ctx.destination);
        osc.start(now);
        osc.stop(now + 0.03);
      }
    },
  };

  const $ = (id) => document.getElementById(id);

  function t(strId) {
    if (!ready) return '';
    const lang = Module._ds_get_lang();
    return Module.ccall('ds_get_i18n', 'string', ['number', 'number'], [lang, strId]);
  }

  function speakNav(hud) {
    if (!audioEnabled || !voiceGuidance || !('speechSynthesis' in window)) return;
    const manMap = {
      1: STR.NAV_STRAIGHT, 2: STR.NAV_SLIGHT_LEFT, 3: STR.NAV_LEFT,
      4: STR.NAV_SLIGHT_RIGHT, 5: STR.NAV_RIGHT, 6: STR.NAV_UTURN,
      7: STR.NAV_ROUNDABOUT, 8: STR.NAV_ARRIVE,
    };
    const phrase = t(manMap[hud.nav_man] || STR.NAV_STRAIGHT);
    const dist = Math.round(hud.nav_dist / 10) * 10;
    let text = hud.nav_man === 8 ? phrase : `${dist > 25 ? `${dist} m, ` : ''}${phrase}`;
    if (hud.nav_street && hud.nav_man !== 8) text += `, ${hud.nav_street}`;
    try {
      window.speechSynthesis.cancel();
      const utt = new SpeechSynthesisUtterance(text);
      utt.lang = SPEECH_LANGS[Module._ds_get_lang()] || 'en-US';
      utt.rate = 1.04;
      window.speechSynthesis.speak(utt);
    } catch (_) {}
  }

  function saveSettings() {
    if (!ready) return;
    try {
      const json = Module.ccall('ds_get_settings_json', 'string', [], []);
      localStorage.setItem(STORAGE_KEY, json);
    } catch (_) {}
  }

  function loadFavorites() {
    try {
      const raw = localStorage.getItem(FAVS_KEY);
      favorites = raw ? JSON.parse(raw) : [];
      if (!Array.isArray(favorites)) favorites = [];
    } catch (_) {
      favorites = [];
    }
  }

  function saveFavorites() {
    try {
      localStorage.setItem(FAVS_KEY, JSON.stringify(favorites));
    } catch (_) {}
    renderFavoritesList();
  }

  function syncUtcClock() {
    if (!ready) return;
    const d = new Date();
    const hourUtc = d.getUTCHours() + d.getUTCMinutes() / 60 + d.getUTCSeconds() / 3600;
    Module._ds_set_utc_clock(d.getUTCFullYear(), d.getUTCMonth() + 1, d.getUTCDate(), hourUtc);
  }

  function weatherIcon(kind) {
    if (kind === 1) return '🌫';
    if (kind === 2) return '🌧';
    if (kind === 3) return '❄';
    return '☀';
  }

  function weatherClass(kind) {
    if (kind === 1) return 'weather-fog';
    if (kind === 2) return 'weather-rain';
    if (kind === 3) return 'weather-snow';
    return '';
  }

  function fetchLiveWeather(force = false) {
    if (!ready || liveWeatherInFlight) return;
    const now = Date.now();
    if (!force && now - lastLiveWeatherFetchMs < 300000) return;
    const lat = (latestHud && Number.isFinite(latestHud.lat)) ? latestHud.lat : 51.2558;
    const lon = (latestHud && Number.isFinite(latestHud.lon)) ? latestHud.lon : 9.4135;
    liveWeatherInFlight = true;
    const url = `https://api.open-meteo.com/v1/forecast?latitude=${lat.toFixed(4)}&longitude=${lon.toFixed(4)}&current=weather_code,temperature_2m,wind_speed_10m`;
    fetch(url)
      .then((r) => (r.ok ? r.json() : null))
      .then((data) => {
        if (data && data.current && ready) {
          const wmo = Number(data.current.weather_code) || 0;
          const temp = Number(data.current.temperature_2m);
          const wind = Number(data.current.wind_speed_10m) || 8;
          Module._ds_set_live_weather(wmo, Number.isFinite(temp) ? temp : 14.0, wind);
          lastLiveWeatherFetchMs = Date.now();
        }
      })
      .catch(() => {})
      .finally(() => { liveWeatherInFlight = false; });
  }

  function formatHour(h) {
    const wrapped = ((h % 24) + 24) % 24;
    const hh = Math.floor(wrapped);
    const mm = Math.round((wrapped - hh) * 60) % 60;
    return `${String(hh).padStart(2, '0')}:${String(mm).padStart(2, '0')}`;
  }

  function formatDist(m) {
    if (m >= 1000) return `${(m / 1000).toFixed(1)} km`;
    return `${Math.max(10, Math.round(m / 10) * 10)} m`;
  }

  function formatExamClock(secs) {
    const s = Math.max(0, Math.floor(secs || 0));
    const mm = Math.floor(s / 60);
    const ss = s % 60;
    return `${String(mm).padStart(2, '0')}:${String(ss).padStart(2, '0')}`;
  }

  function scoreClass(score) {
    if (score >= 85) return 'score-ok';
    if (score >= 70) return 'score-warn';
    return 'score-bad';
  }

  function maneuverIcon(code) {
    switch (code) {
      case 2: return '↖';
      case 3: return '←';
      case 4: return '↗';
      case 5: return '→';
      case 6: return '↶';
      case 7: return '⟳';
      case 8: return '🏁';
      default: return '↑';
    }
  }

  function renderStvoModal() {
    if (!ready) return;
    let d;
    try {
      d = JSON.parse(Module.ccall('ds_get_violations_json', 'string', [], []));
    } catch (_) {
      return;
    }
    const sc = typeof d.score === 'number' ? d.score : 100;
    const scEl = $('stvo-stat-score');
    scEl.textContent = String(sc);
    scEl.className = `stvo-stat-val ${scoreClass(sc)}`;
    $('stvo-stat-viols').textContent = String(d.violations || 0);
    $('stvo-stat-habits').textContent = String(d.good_habits || 0);

    const banner = $('stvo-exam-banner');
    const btnStart = $('btn-start-exam');
    const btnStop = $('btn-stop-exam');
    const es = d.exam_state || 0;
    if (es === 1) {
      const rem = Math.max(0, (d.exam_limit_s || 300) - (d.exam_elapsed_s || 0));
      banner.textContent = `${t(STR.EXAM_RUNNING)} · ${formatExamClock(rem)} · ${Math.round(d.exam_dist_m || 0)}/${Math.round(d.exam_target_m || 1200)} m`;
      banner.className = 'stvo-exam-banner exam-running';
      btnStart.classList.add('hidden');
      btnStop.classList.remove('hidden');
    } else if (es === 2) {
      banner.textContent = `✓ ${t(STR.EXAM_PASSED)} (${sc}/100)`;
      banner.className = 'stvo-exam-banner exam-passed';
      btnStart.classList.remove('hidden');
      btnStop.classList.add('hidden');
    } else if (es === 3) {
      banner.textContent = `✕ ${t(STR.EXAM_FAILED)} (${sc}/100)`;
      banner.className = 'stvo-exam-banner exam-failed';
      btnStart.classList.remove('hidden');
      btnStop.classList.add('hidden');
    } else {
      banner.className = 'stvo-exam-banner hidden';
      btnStart.classList.remove('hidden');
      btnStop.classList.add('hidden');
    }

    const doneMask = (latestHud && typeof latestHud.man_done === 'number') ? latestHud.man_done : 0;
    for (let k = 1; k <= 4; k++) {
      const done = (doneMask & (1 << k)) !== 0;
      const b = $(`btn-man-${k}`);
      const c = $(`chk-man-${k}`);
      if (b) b.classList.toggle('man-done', done);
      if (c) c.classList.toggle('hidden', !done);
    }

    const list = $('stvo-log-list');
    list.innerHTML = '';
    const items = Array.isArray(d.items) ? d.items : [];
    if (items.length === 0) {
      const empty = document.createElement('div');
      empty.className = 'stvo-log-empty';
      empty.textContent = `✓ ${t(STR.NO_VIOLATIONS)}`;
      list.appendChild(empty);
      return;
    }

    const openLawLabel = t(STR.OPEN_LAW);
    for (const it of items) {
      const row = document.createElement('div');
      row.className = `stvo-log-item sev-${it.sev || 1}`;

      const head = document.createElement('div');
      head.className = 'stvo-log-head';
      const ttl = document.createElement('strong');
      ttl.textContent = it.title || '';
      const pts = document.createElement('span');
      pts.className = 'stvo-pts-badge';
      pts.textContent = `-${it.pts || 0}`;
      head.append(ttl, pts);

      const tip = document.createElement('div');
      tip.className = 'stvo-log-tip';
      tip.textContent = it.tip || '';

      const foot = document.createElement('div');
      foot.className = 'stvo-log-foot';
      const st = document.createElement('span');
      st.textContent = it.street || 'Baunatal';
      const link = document.createElement('a');
      link.className = 'stvo-law-link';
      link.href = it.url || 'https://www.gesetze-im-internet.de/stvo_2013/';
      link.target = '_blank';
      link.rel = 'noopener noreferrer';
      link.title = openLawLabel;
      link.textContent = `${it.ref || 'StVO'} ↗`;
      foot.append(st, link);

      row.append(head, tip, foot);
      list.appendChild(row);
    }
  }

  function openStvoModal() {
    renderStvoModal();
    $('modal-stvo').classList.remove('hidden');
    syncRenderPaused();
  }

  function closeStvoModal() {
    $('modal-stvo').classList.add('hidden');
    syncRenderPaused();
  }

  // ---------------- v0.7.0 Modular Theory Lessons, Smart Study & TÜV Mock Exam ----------------

  function theoryTopicLabel(code) {
    switch (code) {
      case 'RIGHT_OF_WAY': return t(STR.TOPIC_RIGHT_OF_WAY);
      case 'SIGNS': return t(STR.TOPIC_SIGNS);
      case 'SPEED_DISTANCE': return t(STR.TOPIC_SPEED);
      case 'TRANSIT_PEDESTRIANS': return t(STR.TOPIC_TRANSIT);
      case 'INTERSECTIONS': return t(STR.TOPIC_INTERSECTIONS);
      case 'WEATHER_NIGHT': return t(STR.TOPIC_WEATHER);
      case 'ECO_SAFETY': return t(STR.TOPIC_SAFETY);
      default:
        if (code && code.startsWith('CATEGORY_')) return t(STR.TOPIC_CATEGORY);
        return code || t(STR.THEORY_ALL_TOPICS);
    }
  }

  function persistTheoryMastery() {
    if (!ready || !Module._ds_theory_get_mastery_json) return;
    try {
      const mjson = Module.UTF8ToString(Module._ds_theory_get_mastery_json());
      if (mjson && mjson.length >= 2) localStorage.setItem(THEORY_MASTERY_KEY, mjson);
    } catch (_) {}
  }

  function loadTheoryMastery() {
    if (!ready || !Module._ds_theory_load_mastery_json) return;
    try {
      const saved = localStorage.getItem(THEORY_MASTERY_KEY);
      if (saved && saved.startsWith('[')) {
        Module.ccall('ds_theory_load_mastery_json', null, ['string'], [saved]);
      }
    } catch (_) {}
  }

  function activeTheoryPackCategory() {
    if (selectedSubCat === 'BE') return 'BE';
    if (selectedMainCat === 'AM') return 'AM';
    if (selectedMainCat === 'C') return 'C';
    if (selectedMainCat === 'D') return 'D';
    if (selectedMainCat === 'L') return 'L';
    return 'B';
  }

  function formatTheoryClock(sec) {
    const s = Math.max(0, Math.ceil(sec || 0));
    const mm = String(Math.floor(s / 60)).padStart(2, '0');
    const ss = String(s % 60).padStart(2, '0');
    return `${mm}:${ss}`;
  }

  // Crisp top-down vector traffic-situation diagrams for scene3d theory questions (zero extra images!)
  function renderTheorySceneSvg(ref) {
    const baseRoad = '<rect width="380" height="156" fill="#5e7c4d"/>';
    const defMarkers = '<defs><marker id="arrY" markerWidth="6" markerHeight="6" refX="5" refY="3" orient="auto"><path d="M0,0 L6,3 L0,6 Z" fill="#f5c828"/></marker><marker id="arrB" markerWidth="6" markerHeight="6" refX="5" refY="3" orient="auto"><path d="M0,0 L6,3 L0,6 Z" fill="#38bdf8"/></marker><marker id="arrR" markerWidth="6" markerHeight="6" refX="5" refY="3" orient="auto"><path d="M0,0 L6,3 L0,6 Z" fill="#ef4444"/></marker></defs>';
    let body = '';
    if (ref === 'rvl_4way') {
      body = `
        <rect x="148" y="0" width="84" height="156" fill="#464b52"/>
        <rect x="0" y="38" width="380" height="80" fill="#464b52"/>
        <line x1="190" y1="0" x2="190" y2="38" stroke="#e5e7eb" stroke-width="2" stroke-dasharray="6,6"/>
        <line x1="190" y1="118" x2="190" y2="156" stroke="#e5e7eb" stroke-width="2" stroke-dasharray="6,6"/>
        <line x1="0" y1="78" x2="148" y2="78" stroke="#e5e7eb" stroke-width="2" stroke-dasharray="6,6"/>
        <line x1="232" y1="78" x2="380" y2="78" stroke="#e5e7eb" stroke-width="2" stroke-dasharray="6,6"/>
        <rect x="198" y="122" width="22" height="30" rx="5" fill="#f5c828" stroke="#111" stroke-width="1.5"/>
        <line x1="209" y1="120" x2="209" y2="62" stroke="#f5c828" stroke-width="3" marker-end="url(#arrY)"/>
        <rect x="255" y="47" width="32" height="22" rx="5" fill="#2563eb" stroke="#fff" stroke-width="1.5"/>
        <line x1="252" y1="58" x2="164" y2="58" stroke="#38bdf8" stroke-width="3" marker-end="url(#arrB)"/>
        <text x="14" y="24" fill="#fff" font-size="11" font-weight="700" font-family="system-ui">ZONE 30 · Rechts vor Links</text>`;
    } else if (ref === 'bus_hazard' || ref === 'bus_pullout') {
      const isPull = ref === 'bus_pullout';
      body = `
        <rect x="0" y="34" width="380" height="88" fill="#464b52"/>
        <line x1="0" y1="78" x2="380" y2="78" stroke="#e5e7eb" stroke-width="2" stroke-dasharray="8,7"/>
        <rect x="128" y="12" width="124" height="20" rx="3" fill="#cbd5e1"/>
        <circle cx="142" cy="22" r="8" fill="#0f7a38" stroke="#f5c828" stroke-width="2"/><text x="138" y="26" fill="#f5c828" font-size="11" font-weight="800">H</text>
        <rect x="132" y="84" width="96" height="28" rx="5" fill="#e2e8f0" stroke="#1e3a8a" stroke-width="2"/>
        <text x="155" y="102" fill="#1e3a8a" font-size="10" font-weight="800" font-family="system-ui">NVV BUS</text>
        ${isPull
          ? '<circle cx="136" cy="84" r="5" fill="#f59e0b"/><circle cx="224" cy="84" r="5" fill="#f59e0b"/><path d="M180,82 Q196,62 248,62" fill="none" stroke="#f59e0b" stroke-width="3" marker-end="url(#arrY)"/>'
          : '<circle cx="134" cy="85" r="5" fill="#f59e0b"/><circle cx="134" cy="111" r="5" fill="#f59e0b"/><circle cx="226" cy="85" r="5" fill="#f59e0b"/><circle cx="226" cy="111" r="5" fill="#f59e0b"/><text x="154" y="138" fill="#fef08a" font-size="10.5" font-weight="800">WARNBLINKLICHT!</text>'}
        <rect x="52" y="87" width="34" height="20" rx="4" fill="#f5c828" stroke="#111" stroke-width="1.5"/>
        <line x1="88" y1="97" x2="122" y2="97" stroke="#f5c828" stroke-width="2.5" marker-end="url(#arrY)"/>
        <rect x="292" y="46" width="34" height="20" rx="4" fill="#38bdf8" stroke="#111" stroke-width="1.5"/>
        <line x1="289" y1="56" x2="220" y2="56" stroke="#38bdf8" stroke-width="2.5" marker-end="url(#arrB)"/>`;
    } else if (ref === 'tram_right') {
      body = `
        <rect x="0" y="28" width="380" height="100" fill="#464b52"/>
        <line x1="0" y1="68" x2="380" y2="68" stroke="#94a3b8" stroke-width="2"/>
        <line x1="0" y1="88" x2="380" y2="88" stroke="#94a3b8" stroke-width="2"/>
        <rect x="134" y="64" width="112" height="28" rx="5" fill="#f5c828" stroke="#111" stroke-width="2"/>
        <text x="156" y="82" fill="#111" font-size="10" font-weight="800" font-family="system-ui">KVG TRAM 5</text>
        <rect x="64" y="96" width="36" height="20" rx="4" fill="#38bdf8" stroke="#111" stroke-width="1.5"/>
        <line x1="103" y1="106" x2="296" y2="106" stroke="#f5c828" stroke-width="3" marker-end="url(#arrY)"/>
        <text x="16" y="20" fill="#fff" font-size="11" font-weight="700">StVO § 5 Abs. 7 — Tram</text>`;
    } else if (ref === 'rettungsgasse') {
      body = `
        <rect x="0" y="20" width="380" height="116" fill="#464b52"/>
        <line x1="0" y1="58" x2="380" y2="58" stroke="#e5e7eb" stroke-width="2" stroke-dasharray="9,7"/>
        <line x1="0" y1="98" x2="380" y2="98" stroke="#e5e7eb" stroke-width="2" stroke-dasharray="9,7"/>
        <rect x="28" y="24" width="34" height="18" rx="4" fill="#94a3b8"/><rect x="120" y="24" width="34" height="18" rx="4" fill="#94a3b8"/><rect x="220" y="24" width="34" height="18" rx="4" fill="#94a3b8"/>
        <rect x="44" y="72" width="34" height="18" rx="4" fill="#f5c828" stroke="#111" stroke-width="1.5"/><rect x="148" y="72" width="34" height="18" rx="4" fill="#94a3b8"/><rect x="242" y="72" width="34" height="18" rx="4" fill="#94a3b8"/>
        <rect x="52" y="112" width="36" height="18" rx="4" fill="#94a3b8"/><rect x="168" y="112" width="36" height="18" rx="4" fill="#94a3b8"/>
        <rect x="292" y="44" width="46" height="22" rx="4" fill="#ef4444" stroke="#fff" stroke-width="1.5"/>
        <line x1="286" y1="55" x2="184" y2="55" stroke="#ef4444" stroke-width="3" stroke-dasharray="6,4" marker-end="url(#arrR)"/>
        <text x="12" y="14" fill="#fff" font-size="10.5" font-weight="800">AUTOBAHN · RETTUNGSGASSE (§ 11 Abs. 2)</text>`;
    } else if (ref === 'zipper_merge') {
      body = `
        <rect x="0" y="34" width="380" height="88" fill="#464b52"/>
        <line x1="0" y1="78" x2="215" y2="78" stroke="#e5e7eb" stroke-width="2" stroke-dasharray="8,7"/>
        <polygon points="215,34 380,34 380,78 255,78" fill="#dc2626" opacity="0.88"/>
        <text x="276" y="60" fill="#fff" font-size="11" font-weight="800">BAUSTELLE</text>
        <rect x="146" y="46" width="34" height="20" rx="4" fill="#f5c828" stroke="#111" stroke-width="1.5"/>
        <path d="M182,56 Q220,56 244,96 L310,96" fill="none" stroke="#f5c828" stroke-width="3" marker-end="url(#arrY)"/>
        <rect x="92" y="88" width="34" height="20" rx="4" fill="#38bdf8" stroke="#111" stroke-width="1.5"/>
        <rect x="196" y="88" width="34" height="20" rx="4" fill="#38bdf8" stroke="#111" stroke-width="1.5"/>
        <text x="14" y="24" fill="#fff" font-size="11" font-weight="700">Reißverschlussverfahren (StVO § 7 Abs. 4)</text>`;
    } else if (ref === 'left_turn_bike' || ref === 'truck_blindspot') {
      const isTruck = ref === 'truck_blindspot';
      body = `
        <rect x="136" y="0" width="96" height="156" fill="#464b52"/>
        <rect x="232" y="0" width="22" height="156" fill="#a84a42"/>
        <rect x="0" y="36" width="380" height="72" fill="#464b52"/>
        <rect x="232" y="108" width="22" height="48" fill="#a84a42"/>
        <rect x="232" y="0" width="22" height="36" fill="#a84a42"/>
        <rect x="${isTruck ? '186' : '192'}" y="96" width="${isTruck ? '34' : '24'}" height="${isTruck ? '52' : '38'}" rx="4" fill="#f5c828" stroke="#111" stroke-width="1.5"/>
        <path d="M204,95 Q204,72 288,72" fill="none" stroke="#f5c828" stroke-width="3" marker-end="url(#arrY)"/>
        <circle cx="243" cy="122" r="7" fill="#38bdf8" stroke="#fff" stroke-width="1.5"/>
        <line x1="243" y1="112" x2="243" y2="28" stroke="#38bdf8" stroke-width="3" marker-end="url(#arrB)"/>
        <text x="12" y="22" fill="#fff" font-size="10.5" font-weight="700">${isTruck ? 'LKW > 3,5t · Toter Winkel (§ 9 Abs. 6)' : 'Radweg · Schulterblick (§ 9 Abs. 3)'}</text>`;
    } else if (ref === 'left_turn_oncoming') {
      body = `
        <rect x="144" y="0" width="92" height="156" fill="#464b52"/>
        <rect x="0" y="38" width="380" height="80" fill="#464b52"/>
        <rect x="196" y="114" width="24" height="34" rx="5" fill="#f5c828" stroke="#111" stroke-width="1.5"/>
        <path d="M208,112 Q208,74 114,74" fill="none" stroke="#f5c828" stroke-width="3" marker-end="url(#arrY)"/>
        <rect x="158" y="8" width="24" height="34" rx="5" fill="#38bdf8" stroke="#fff" stroke-width="1.5"/>
        <line x1="170" y1="45" x2="170" y2="132" stroke="#38bdf8" stroke-width="3" marker-end="url(#arrB)"/>
        <text x="14" y="24" fill="#fff" font-size="11" font-weight="700">Linksabbiegen · Gegenverkehr (§ 9 Abs. 3)</text>`;
    } else if (ref === 'gruenpfeil') {
      body = `
        <rect x="140" y="0" width="100" height="156" fill="#464b52"/>
        <rect x="0" y="36" width="380" height="80" fill="#464b52"/>
        <line x1="190" y1="116" x2="240" y2="116" stroke="#fff" stroke-width="5"/>
        <rect x="252" y="76" width="22" height="52" rx="4" fill="#181c22"/>
        <circle cx="263" cy="88" r="6" fill="#ef4444"/><circle cx="263" cy="102" r="5" fill="#334155"/><circle cx="263" cy="116" r="5" fill="#334155"/>
        <rect x="278" y="78" width="22" height="22" rx="3" fill="#111" stroke="#fff" stroke-width="1.5"/>
        <path d="M282,89 L295,89 M290,84 L296,89 L290,94" fill="none" stroke="#22c55e" stroke-width="2.5" stroke-linecap="round"/>
        <rect x="202" y="122" width="24" height="30" rx="5" fill="#f5c828" stroke="#111" stroke-width="1.5"/>
        <path d="M214,120 Q214,88 276,88" fill="none" stroke="#f5c828" stroke-width="2.5" stroke-dasharray="5,4" marker-end="url(#arrY)"/>
        <text x="14" y="24" fill="#fff" font-size="11" font-weight="700">Grünpfeil-Blechschild (StVO § 37)</text>`;
    } else if (ref === 'fog_50m' || ref === 'safety_gap' || ref === 'stopping_50') {
      const label = ref === 'fog_50m'
        ? 'NEBEL < 50 m · Max. 50 km/h + Nebelschlussleuchte'
        : (ref === 'safety_gap' ? 'LEITPFOSTEN = 50 m · Regel: Halber Tacho' : 'FAUSTFORMEL: Reaktionsweg + Bremsweg');
      body = `
        <rect x="0" y="38" width="380" height="80" fill="#464b52"/>
        <line x1="0" y1="78" x2="380" y2="78" stroke="#e5e7eb" stroke-width="2" stroke-dasharray="8,7"/>
        <rect x="78" y="118" width="5" height="16" fill="#fff"/><rect x="78" y="121" width="5" height="4" fill="#111"/>
        <rect x="292" y="118" width="5" height="16" fill="#fff"/><rect x="292" y="121" width="5" height="4" fill="#111"/>
        <line x1="84" y1="128" x2="290" y2="128" stroke="#f5c828" stroke-width="2"/>
        <text x="166" y="144" fill="#fef08a" font-size="11" font-weight="800">← 50 m →</text>
        <rect x="52" y="88" width="38" height="20" rx="4" fill="#f5c828" stroke="#111" stroke-width="1.5"/>
        <rect x="278" y="88" width="38" height="20" rx="4" fill="#38bdf8" stroke="#111" stroke-width="1.5"/>
        ${ref === 'fog_50m' ? '<rect x="0" y="0" width="380" height="156" fill="#e2e8f0" opacity="0.46"/>' : ''}
        <text x="14" y="24" fill="#111827" font-size="10.5" font-weight="800" style="paint-order:stroke;stroke:#fff;stroke-width:3px">${label}</text>`;
    } else if (ref === 'bending_priority') {
      body = `
        <rect x="148" y="0" width="84" height="156" fill="#464b52"/>
        <rect x="0" y="38" width="380" height="80" fill="#464b52"/>
        <path d="M190,154 L190,78 L376,78" fill="none" stroke="#f5c828" stroke-width="6" opacity="0.7"/>
        <rect x="198" y="118" width="22" height="32" rx="4" fill="#f5c828" stroke="#111" stroke-width="1.5"/>
        <path d="M209,116 Q209,88 286,88" fill="none" stroke="#f5c828" stroke-width="3" marker-end="url(#arrY)"/>
        <rect x="252" y="118" width="30" height="30" rx="3" fill="#fff" stroke="#111" stroke-width="2"/>
        <path d="M267,144 L267,133 L278,133" fill="none" stroke="#111" stroke-width="4.5"/>
        <path d="M267,122 L267,133 M256,133 L267,133" fill="none" stroke="#111" stroke-width="1.6"/>
        <text x="12" y="24" fill="#fff" font-size="11" font-weight="700">Abknickende Vorfahrtstraße (Z. 1002)</text>`;
    } else {
      // lowered_curb, trailer_load, tractor_mud & any future custom scenario
      const titleMap = {
        lowered_curb: 'Abgesenkter Bordstein (StVO § 10)',
        trailer_load: 'Stützlast & Anhänger (Klasse BE)',
        tractor_mud: 'Fahrbahnverschmutzung (StVO § 32)',
      };
      body = `
        <rect x="0" y="36" width="380" height="80" fill="#464b52"/>
        <line x1="0" y1="76" x2="380" y2="76" stroke="#e5e7eb" stroke-width="2" stroke-dasharray="8,7"/>
        <rect x="152" y="116" width="76" height="40" fill="#9ca3af"/>
        <line x1="152" y1="116" x2="228" y2="116" stroke="#f5c828" stroke-width="4"/>
        <rect x="178" y="122" width="24" height="30" rx="4" fill="#f5c828" stroke="#111" stroke-width="1.5"/>
        <rect x="92" y="86" width="36" height="20" rx="4" fill="#38bdf8" stroke="#111" stroke-width="1.5"/>
        <line x1="130" y1="96" x2="256" y2="96" stroke="#38bdf8" stroke-width="3" marker-end="url(#arrB)"/>
        <text x="14" y="24" fill="#fff" font-size="11" font-weight="700">${titleMap[ref] || 'StVO Verkehrssituation'}</text>`;
    }
    return `<svg class="theory-scene-svg" viewBox="0 0 380 156" role="img" aria-label="${ref}">${defMarkers}${baseRoad}${body}</svg>`;
  }

  function renderTheoryModal() {
    if (!ready || !Module._ds_theory_get_state_json) return;
    let st = null;
    try {
      st = JSON.parse(Module.UTF8ToString(Module._ds_theory_get_state_json()));
    } catch (_) {
      return;
    }
    $('theory-title').textContent = t(STR.THEORY_TITLE);
    $('btn-theory-tab-0').textContent = t(STR.THEORY_TAB_LESSONS);
    $('btn-theory-tab-1').textContent = t(STR.THEORY_TAB_STUDY);
    $('btn-theory-tab-2').textContent = t(STR.THEORY_TAB_EXAM);
    $('btn-theory-prev').textContent = `← ${t(STR.THEORY_PREV)}`;
    $('btn-theory-next').textContent = `${t(STR.THEORY_NEXT)} →`;
    $('btn-theory-check').textContent = t(STR.THEORY_CHECK);
    $('btn-theory-submit').textContent = t(STR.THEORY_SUBMIT);
    $('btn-theory-retry').textContent = t(STR.THEORY_RETRY);
    $('btn-theory-practice-3d').textContent = t(STR.THEORY_PRACTICE_3D);
    $('theory-loading').textContent = t(STR.THEORY_LOADING);

    if (!st || !st.loaded) {
      $('theory-loading').classList.remove('hidden');
      $('theory-q-card').classList.add('hidden');
      $('theory-result-card').classList.add('hidden');
      return;
    }
    $('theory-loading').classList.add('hidden');
    $('theory-q-card').classList.remove('hidden');

    // Header badge & mode tabs
    $('theory-pack-pill').textContent = `${st.country} · ${st.law_code} · ${st.category}`;
    for (let m = 0; m <= 2; m++) {
      const tb = $(`btn-theory-tab-${m}`);
      if (tb) tb.classList.toggle('active', st.mode === m);
    }

    const masPct = st.total_pack_q > 0 ? Math.round((st.mastered_q * 100) / st.total_pack_q) : 0;
    $('theory-mastery-pill').textContent = `${t(STR.THEORY_MASTERY)}: ${masPct}% (${st.mastered_q}/${st.total_pack_q})`;
    $('theory-progress-pill').textContent = `${st.cur + 1} / ${st.q_count}`;

    const timerEl = $('theory-timer-pill');
    if (st.mode === 2) {
      timerEl.classList.remove('hidden');
      timerEl.textContent = `⏱ ${formatTheoryClock(st.rem_s)}`;
      timerEl.classList.toggle('timer-warn', st.rem_s <= 300);
    } else {
      timerEl.classList.add('hidden');
    }

    // Topic filter chips (hidden during active TÜV Mock Exam)
    const tbar = $('theory-topics-bar');
    tbar.innerHTML = '';
    tbar.classList.toggle('hidden', st.mode === 2);
    if (st.mode !== 2) {
      const addChip = (code, label, extraCls = '') => {
        const b = document.createElement('button');
        b.type = 'button';
        b.className = `theory-topic-chip${extraCls}${st.topic_filter === code ? ' active' : ''}`;
        b.textContent = label;
        b.addEventListener('click', () => {
          Module.ccall('ds_theory_start_session', 'number', ['number', 'string', 'number'],
            [st.mode, code === 'ALL' ? '' : code, (Date.now() & 0xFFFFFF) >>> 0]);
          renderTheoryModal();
        });
        tbar.appendChild(b);
      };
      addChip('ALL', `${t(STR.THEORY_ALL_TOPICS)} (${st.total_pack_q})`);
      if (st.open_mistakes > 0) {
        addChip('MISTAKES', `${t(STR.THEORY_MISTAKES)} (${st.open_mistakes})`, ' mistakes-chip');
      }
      (st.topics || []).forEach((tp) => {
        addChip(tp.code, `${theoryTopicLabel(tp.code)} (${tp.mastered}/${tp.total})`);
      });
    }

    // Compact question navigator strip
    const strip = $('theory-q-strip');
    strip.innerHTML = '';
    (st.items || []).forEach((it) => {
      const b = document.createElement('button');
      b.type = 'button';
      let cls = 'theory-q-dot';
      if (it.chk) cls += it.ok ? ' ok' : ' bad';
      else if (it.ans) cls += ' answered';
      if (it.flg) cls += ' flagged';
      if (it.i === st.cur) cls += ' current';
      b.className = cls;
      b.textContent = String(it.i + 1);
      b.addEventListener('click', () => {
        Module._ds_theory_goto(it.i);
        renderTheoryModal();
      });
      strip.appendChild(b);
    });

    // Result certificate card (when Exam or Study session is submitted)
    const resCard = $('theory-result-card');
    const finished = (st.state === 2 || st.state === 3 || st.state === 4);
    if (finished) {
      resCard.classList.remove('hidden', 'passed', 'failed');
      if (st.state === 2) {
        resCard.classList.add('passed');
        $('theory-result-verdict').textContent = `✓ ${t(STR.THEORY_PASSED)}`;
      } else if (st.state === 3) {
        resCard.classList.add('failed');
        $('theory-result-verdict').textContent = `✕ ${t(STR.THEORY_FAILED)}`;
      } else {
        resCard.classList.add('passed');
        $('theory-result-verdict').textContent = `${t(STR.THEORY_MASTERY)}: ${st.correct} / ${st.q_count}`;
      }
      const fpUnit = t(STR.THEORY_FP_SHORT);
      $('theory-result-stats').textContent =
        `${st.fp} / ${st.max_fp} ${fpUnit}  ·  ✓ ${st.correct}  ·  ✕ ${st.wrong}  ·  ⏱ ${formatTheoryClock(st.elapsed_s)}`;
      const warnEl = $('theory-result-warn');
      if (st.failed_5pt) {
        warnEl.textContent = t(STR.THEORY_FIVE_PT_FAIL);
        warnEl.classList.remove('hidden');
      } else {
        warnEl.classList.add('hidden');
      }
    } else {
      resCard.classList.add('hidden');
    }

    // Active question content
    const q = st.q;
    if (!q) return;
    $('theory-q-law').textContent = `${q.law_ref} · ${theoryTopicLabel(q.topic)}`;
    const fpEl = $('theory-q-fp');
    fpEl.textContent = `${q.fp} ${t(STR.THEORY_FP_SHORT)}`;
    fpEl.classList.toggle('fp-high', q.fp >= 5);

    // Visual media stage (official StVO sign from atlas OR crisp SVG traffic situation diagram)
    const mediaEl = $('theory-media-stage');
    mediaEl.innerHTML = '';
    if (q.media_kind === 1 && q.media_ref) {
      mediaEl.classList.remove('hidden');
      const signMeta = deSignsCatalog && Array.isArray(deSignsCatalog.signs)
        ? deSignsCatalog.signs.find((s) => s.code === q.media_ref)
        : null;
      const box = document.createElement('div');
      box.className = 'theory-sign-preview';
      if (signMeta) {
        const cols = deSignsCatalog.cols || 4;
        const rows = deSignsCatalog.rows || 3;
        box.style.backgroundImage = `url("assets/signs/DE/atlas.png?v=${ASSET_VER}")`;
        box.style.backgroundSize = `${cols * 100}% ${rows * 100}%`;
        const xp = cols > 1 ? (signMeta.col / (cols - 1)) * 100 : 0;
        const yp = rows > 1 ? (signMeta.row / (rows - 1)) * 100 : 0;
        box.style.backgroundPosition = `${xp}% ${yp}%`;
      }
      const cap = document.createElement('div');
      cap.className = 'theory-sign-caption';
      const langCode = LANG_CODES[Module._ds_get_lang()] || 'en';
      const signName = (signMeta && signMeta.name && (signMeta.name[langCode] || signMeta.name.en)) || q.media_ref;
      cap.innerHTML = `<strong>${q.media_ref}</strong><span>${signName}</span>`;
      mediaEl.append(box, cap);
    } else if (q.media_kind === 3 && q.media_ref) {
      mediaEl.classList.remove('hidden');
      mediaEl.innerHTML = renderTheorySceneSvg(q.media_ref);
    } else {
      mediaEl.classList.add('hidden');
    }

    $('theory-prompt').textContent = q.prompt;
    const hintEl = $('theory-multi-hint');
    hintEl.textContent = t(STR.THEORY_MULTI_HINT);
    hintEl.classList.toggle('hidden', !q.multi);

    // Choices list
    const chWrap = $('theory-choices');
    chWrap.innerHTML = '';
    const locked = finished || (st.mode !== 2 && q.checked);
    (q.choices || []).forEach((ch, idx) => {
      const btn = document.createElement('button');
      btn.type = 'button';
      let cls = 'theory-choice-btn';
      let boxMark = ch.sel ? '✓' : '';
      if (q.checked || finished) {
        if (ch.correct && ch.sel) { cls += ' res-correct'; boxMark = '✓'; }
        else if (!ch.correct && ch.sel) { cls += ' res-wrong'; boxMark = '✕'; }
        else if (ch.correct && !ch.sel) { cls += ' res-missed'; boxMark = '!'; }
      } else if (ch.sel) {
        cls += ' selected';
      }
      btn.className = cls;
      btn.disabled = locked;
      const box = document.createElement('span');
      box.className = 'theory-choice-box';
      box.textContent = boxMark;
      const txt = document.createElement('span');
      txt.textContent = ch.text;
      btn.append(box, txt);
      if (!locked) {
        btn.addEventListener('click', () => {
          Module._ds_theory_toggle_choice(idx);
          renderTheoryModal();
        });
      }
      chWrap.appendChild(btn);
    });

    // Legal explanation & 3D Practice jump
    const expEl = $('theory-explanation');
    theoryCurrentSpot = q.practice_spot || '';
    if ((q.checked || finished) && q.explanation) {
      expEl.classList.remove('hidden', 'ok', 'bad');
      expEl.classList.add(q.ok ? 'ok' : 'bad');
      $('theory-exp-status').textContent = q.ok
        ? `✓ ${t(STR.THEORY_CORRECT)}`
        : `✕ ${t(STR.THEORY_WRONG)} (+${q.fp} ${t(STR.THEORY_FP_SHORT)})`;
      $('theory-exp-text').textContent = q.explanation;
      $('btn-theory-practice-3d').classList.toggle('hidden', !theoryCurrentSpot);
    } else {
      expEl.classList.add('hidden');
    }

    // Footer buttons
    $('btn-theory-prev').disabled = (st.cur <= 0);
    $('btn-theory-next').disabled = (st.cur + 1 >= st.q_count);
    const flgBtn = $('btn-theory-flag');
    flgBtn.textContent = q.flagged ? `⚑ ${t(STR.THEORY_FLAG)} ✓` : `⚑ ${t(STR.THEORY_FLAG)}`;
    flgBtn.classList.toggle('hidden', finished);

    const chkBtn = $('btn-theory-check');
    const subBtn = $('btn-theory-submit');
    if (finished) {
      chkBtn.classList.add('hidden');
      subBtn.classList.add('hidden');
    } else if (st.mode === 2) {
      chkBtn.classList.add('hidden');
      subBtn.classList.remove('hidden');
    } else {
      chkBtn.classList.toggle('hidden', q.checked);
      subBtn.classList.add('hidden');
    }
  }

  function practiceTheoryIn3D(spot) {
    // Verified real Baunatal coordinates matched to theory scenarios
    const fallbackSpots = {
      baunatal_markt: { lat: 51.255815, lon: 9.413452 },
      zone30_rvl:     { lat: 51.258420, lon: 9.409210 },
      roundabout:     { lat: 51.255380, lon: 9.419820 },
      tram_corridor:  { lat: 51.257180, lon: 9.414850 },
      bridge:         { lat: 51.252840, lon: 9.420380 },
      autobahn_ramp:  { lat: 51.251200, lon: 9.423900 },
    };
    let pt = fallbackSpots[spot] || fallbackSpots.baunatal_markt;
    if (searchIndex && searchIndex.smart_teleports && Array.isArray(searchIndex.smart_teleports[spot]) &&
        searchIndex.smart_teleports[spot].length > 0) {
      const cand = searchIndex.smart_teleports[spot][0];
      if (typeof cand.lat === 'number' && typeof cand.lon === 'number') pt = cand;
    }
    closeTheoryModal();
    showScreen(2);
    Module._ds_teleport_geo(pt.lat, pt.lon);
  }

  function openTheoryModal(initialMode = 0) {
    if (!ready || !Module._ds_theory_load_pack) return;
    const cat = activeTheoryPackCategory();
    Module.ccall('ds_theory_load_pack', null, ['string'], [cat]);
    Module.ccall('ds_theory_start_session', 'number', ['number', 'string', 'number'],
      [initialMode, '', (Date.now() & 0xFFFFFF) >>> 0]);
    Module._ds_theory_set_modal_open(1);
    $('modal-theory').classList.remove('hidden');
    syncRenderPaused();
    renderTheoryModal();

    if (theoryPollTimer) clearInterval(theoryPollTimer);
    theoryPollTimer = setInterval(() => {
      if ($('modal-theory').classList.contains('hidden')) {
        clearInterval(theoryPollTimer);
        theoryPollTimer = null;
        return;
      }
      // Refresh countdown timer & auto-render once async pack finishes loading
      try {
        const st = JSON.parse(Module.UTF8ToString(Module._ds_theory_get_state_json()));
        if (st && st.loaded) {
          if (!$('theory-loading').classList.contains('hidden')) {
            renderTheoryModal();
          } else if (st.mode === 2) {
            $('theory-timer-pill').textContent = `⏱ ${formatTheoryClock(st.rem_s)}`;
            if ((st.state === 2 || st.state === 3) && $('theory-result').classList.contains('hidden')) {
              persistTheoryMastery();
              renderTheoryModal();
            }
          }
        }
      } catch (_) {}
    }, 450);
  }

  function closeTheoryModal() {
    $('modal-theory').classList.add('hidden');
    if (ready && Module._ds_theory_set_modal_open) {
      Module._ds_theory_set_modal_open(0);
    }
    if (theoryPollTimer) {
      clearInterval(theoryPollTimer);
      theoryPollTimer = null;
    }
    persistTheoryMastery();
    syncRenderPaused();
  }

  // ==================== v0.8.0 Demo Drive Autopilot, Guided Street Tours & Favorite Routes ====================

  const FAVRT_LANDMARKS = [
    { name: 'Marktplatz · Friedrich-Ebert-Allee', lat: 51.255815, lon: 9.413452 },
    { name: 'AquaPark Baunatal', lat: 51.258751, lon: 9.406349 },
    { name: 'Großenritte Roundabout', lat: 51.260815, lon: 9.399217 },
    { name: 'Zone 30 · Kieler Straße', lat: 51.258021, lon: 9.391986 },
    { name: 'Am Goldacker (8% Hill)', lat: 51.259390, lon: 9.411746 },
    { name: 'Volkswagen Werk Baunatal', lat: 51.244234, lon: 9.439164 },
    { name: 'Autobahn A49 · Baunatal Nord', lat: 51.279208, lon: 9.405293 },
    { name: 'Schloss Wilhelmshöhe (Kassel)', lat: 51.314938, lon: 9.416319 },
    { name: 'Stadthalle · Kongress Palais', lat: 51.316220, lon: 9.459700 },
    { name: 'Orangerie & Karlsaue (Kassel)', lat: 51.309977, lon: 9.501560 },
    { name: 'Herkules · Bergpark Wilhelmshöhe', lat: 51.316180, lon: 9.393500 },
    { name: 'Kassel-Bettenhausen · Leipziger Platz', lat: 51.312800, lon: 9.535600 },
    { name: 'Kassel-Harleshausen · Wolfhager Str.', lat: 51.335200, lon: 9.441800 },
    { name: 'Baunatal-Guntershausen · Bahnhof', lat: 51.229200, lon: 9.461000 },
  ];

  function apReasonLabel(code) {
    switch (code) {
      case 'curve':      return t(STR.AP_CURVE);
      case 'red_light':  return t(STR.AP_RED_LIGHT);
      case 'traffic':    return t(STR.AP_TRAFFIC);
      case 'pedestrian': return t(STR.AP_PEDESTRIAN);
      case 'transit':    return t(STR.AP_TRANSIT);
      case 'turn_left':  return t(STR.AP_TURN_LEFT);
      case 'turn_right': return t(STR.AP_TURN_RIGHT);
      case 'arrived':    return t(STR.AP_ARRIVED);
      default:           return t(STR.AP_CRUISING);
    }
  }

  function loadFavRoutes() {
    try {
      const raw = localStorage.getItem(FAV_ROUTES_KEY);
      if (raw) {
        const parsed = JSON.parse(raw);
        if (Array.isArray(parsed)) {
          favRoutes = parsed.filter((r) => r && typeof r.name === 'string' && Array.isArray(r.stops) && r.stops.length >= 2);
          return;
        }
      }
    } catch (_) {}
    // Seed 2 starter multi-waypoint Baunatal-Kassel routes on first launch
    favRoutes = [
      {
        id: 'starter_baunatal_commute',
        name: 'Marktplatz → AquaPark → Großenritte',
        stops: [
          { name: 'Marktplatz Baunatal', lat: 51.255815, lon: 9.413452 },
          { name: 'AquaPark Baunatal', lat: 51.258751, lon: 9.406349 },
          { name: 'Großenritte Roundabout', lat: 51.260815, lon: 9.399217 },
        ],
      },
      {
        id: 'starter_baunatal_kassel',
        name: 'Baunatal → A49 → Orangerie Kassel',
        stops: [
          { name: 'Friedrich-Ebert-Allee', lat: 51.255815, lon: 9.413452 },
          { name: 'A49 Baunatal Nord', lat: 51.279208, lon: 9.405293 },
          { name: 'Orangerie Kassel', lat: 51.309977, lon: 9.501560 },
        ],
      },
    ];
    saveFavRoutes();
  }

  function saveFavRoutes() {
    try { localStorage.setItem(FAV_ROUTES_KEY, JSON.stringify(favRoutes)); } catch (_) {}
  }

  function renderToursModal() {
    if (!ready || !Module._ds_tour_get_catalog_json) return;
    let cat = null;
    try {
      cat = JSON.parse(Module.UTF8ToString(Module._ds_tour_get_catalog_json()));
    } catch (_) {
      return;
    }
    const list = $('tours-list');
    list.innerHTML = '';
    const tours = (cat && Array.isArray(cat.tours)) ? cat.tours : [];
    const stopsWord = t(STR.TOUR_STOPS_WORD);
    const lblDrive = t(STR.TOUR_DRIVE);
    const lblAuto = t(STR.TOUR_AUTODRIVE);

    tours.forEach((tr) => {
      const card = document.createElement('div');
      card.className = 'tour-item-card';

      const head = document.createElement('div');
      head.className = 'tour-item-head';
      const title = document.createElement('div');
      title.className = 'tour-item-title';
      title.textContent = tr.title;
      const meta = document.createElement('span');
      meta.className = 'tour-item-meta';
      meta.textContent = `~${tr.km} km · ${tr.stops.length} ${stopsWord}`;
      head.append(title, meta);

      const summary = document.createElement('p');
      summary.className = 'tour-item-summary';
      summary.textContent = tr.summary;

      const chips = document.createElement('div');
      chips.className = 'tour-stops-chips';
      tr.stops.forEach((st, idx) => {
        const ch = document.createElement('span');
        ch.className = 'tour-stop-chip';
        ch.textContent = `${idx + 1}. ${st.name}`;
        chips.appendChild(ch);
      });

      const actions = document.createElement('div');
      actions.className = 'tour-item-actions';

      const btnDrive = document.createElement('button');
      btnDrive.type = 'button';
      btnDrive.className = 'btn btn-primary btn-sm';
      btnDrive.textContent = `▶ ${lblDrive}`;
      btnDrive.addEventListener('click', () => {
        audio.ensure();
        closeToursModal();
        showScreen(2);
        lastTourState = 1;
        Module._ds_tour_start_builtin(tr.index, 0);
      });

      const btnAuto = document.createElement('button');
      btnAuto.type = 'button';
      btnAuto.className = 'btn btn-theory-accent btn-sm';
      btnAuto.textContent = `🤖 ${lblAuto}`;
      btnAuto.addEventListener('click', () => {
        audio.ensure();
        closeToursModal();
        showScreen(2);
        lastTourState = 1;
        Module._ds_tour_start_builtin(tr.index, 1);
      });

      actions.append(btnDrive, btnAuto);
      card.append(head, summary, chips, actions);
      list.appendChild(card);
    });
  }

  function openToursModal() {
    if (!ready) return;
    renderToursModal();
    $('modal-tours').classList.remove('hidden');
    syncRenderPaused();
  }

  function closeToursModal() {
    $('modal-tours').classList.add('hidden');
    syncRenderPaused();
  }

  function populateFavRouteStopPicker() {
    const sel = $('sel-favrt-stop');
    if (!sel) return;
    sel.innerHTML = '';

    const curLat = latestHud && Number.isFinite(latestHud.lat) ? latestHud.lat : 51.255815;
    const curLon = latestHud && Number.isFinite(latestHud.lon) ? latestHud.lon : 9.413452;
    const curOpt = document.createElement('option');
    curOpt.value = JSON.stringify({
      name: (latestHud && latestHud.street) ? latestHud.street : t(STR.FAVRT_ADD_CUR),
      lat: curLat,
      lon: curLon,
    });
    curOpt.textContent = `📍 ${t(STR.FAVRT_ADD_CUR)}${latestHud && latestHud.street ? ` (${latestHud.street})` : ''}`;
    sel.appendChild(curOpt);

    favorites.forEach((f) => {
      const opt = document.createElement('option');
      opt.value = JSON.stringify({ name: f.name, lat: f.lat, lon: f.lon });
      opt.textContent = `★ ${f.name}`;
      sel.appendChild(opt);
    });

    FAVRT_LANDMARKS.forEach((lm) => {
      const opt = document.createElement('option');
      opt.value = JSON.stringify(lm);
      opt.textContent = `🗺 ${lm.name}`;
      sel.appendChild(opt);
    });
  }

  function renderDraftRouteStops() {
    const box = $('favrt-draft-stops');
    if (!box) return;
    box.innerHTML = '';
    draftRouteStops.forEach((st, idx) => {
      const ch = document.createElement('span');
      ch.className = 'favrt-draft-chip';
      const lbl = document.createElement('span');
      lbl.textContent = `${idx + 1}. ${st.name}`;
      const rm = document.createElement('button');
      rm.type = 'button';
      rm.textContent = '×';
      rm.addEventListener('click', () => {
        draftRouteStops.splice(idx, 1);
        renderDraftRouteStops();
      });
      ch.append(lbl, rm);
      box.appendChild(ch);
    });
  }

  function launchFavoriteRoute(routeObj, autoDrive) {
    if (!ready || !Module._ds_tour_start_custom_json || !routeObj || !Array.isArray(routeObj.stops) || routeObj.stops.length < 2) {
      return;
    }
    const payload = JSON.stringify({
      id: routeObj.id || 'fav',
      name: routeObj.name || 'Favorite Route',
      auto: !!autoDrive,
      stops: routeObj.stops.map((s) => ({ lat: s.lat, lon: s.lon, name: s.name || 'Stop' })),
    });
    closeFavRoutesModal();
    showScreen(2);
    lastTourState = 1;
    Module.ccall('ds_tour_start_custom_json', 'number', ['string', 'number'], [payload, 1]);
  }

  function renderFavRoutesModal() {
    const list = $('favrt-list');
    if (!list) return;
    populateFavRouteStopPicker();
    renderDraftRouteStops();
    list.innerHTML = '';

    if (!favRoutes.length) {
      const empty = document.createElement('div');
      empty.className = 'tour-item-summary';
      empty.textContent = t(STR.FAVRT_EMPTY);
      list.appendChild(empty);
      return;
    }

    const stopsWord = t(STR.TOUR_STOPS_WORD);
    const lblDrive = t(STR.FAVRT_DRIVE);
    const lblAuto = t(STR.FAVRT_AUTO);

    favRoutes.forEach((rt, idx) => {
      const card = document.createElement('div');
      card.className = 'tour-item-card';

      const head = document.createElement('div');
      head.className = 'tour-item-head';
      const title = document.createElement('div');
      title.className = 'tour-item-title';
      title.textContent = `★ ${rt.name}`;
      const meta = document.createElement('span');
      meta.className = 'tour-item-meta';
      meta.textContent = `${rt.stops.length} ${stopsWord}`;
      head.append(title, meta);

      const chips = document.createElement('div');
      chips.className = 'tour-stops-chips';
      rt.stops.forEach((st, sidx) => {
        const ch = document.createElement('span');
        ch.className = 'tour-stop-chip';
        ch.textContent = `${sidx + 1}. ${st.name}`;
        chips.appendChild(ch);
      });

      const actions = document.createElement('div');
      actions.className = 'tour-item-actions';

      const btnDrive = document.createElement('button');
      btnDrive.type = 'button';
      btnDrive.className = 'btn btn-primary btn-sm';
      btnDrive.textContent = `▶ ${lblDrive}`;
      btnDrive.addEventListener('click', () => {
        audio.ensure();
        launchFavoriteRoute(rt, false);
      });

      const btnAuto = document.createElement('button');
      btnAuto.type = 'button';
      btnAuto.className = 'btn btn-theory-accent btn-sm';
      btnAuto.textContent = `🤖 ${lblAuto}`;
      btnAuto.addEventListener('click', () => {
        audio.ensure();
        launchFavoriteRoute(rt, true);
      });

      const btnDel = document.createElement('button');
      btnDel.type = 'button';
      btnDel.className = 'btn btn-ghost btn-sm';
      btnDel.textContent = '✕';
      btnDel.title = t(STR.DELETE);
      btnDel.addEventListener('click', () => {
        favRoutes.splice(idx, 1);
        saveFavRoutes();
        renderFavRoutesModal();
      });

      actions.append(btnDrive, btnAuto, btnDel);
      card.append(head, chips, actions);
      list.appendChild(card);
    });
  }

  function openFavRoutesModal(openBuilder = false) {
    if (!ready) return;
    if (openBuilder) {
      $('favrt-builder').classList.remove('hidden');
    }
    renderFavRoutesModal();
    $('modal-fav-routes').classList.remove('hidden');
    syncRenderPaused();
  }

  function closeFavRoutesModal() {
    $('modal-fav-routes').classList.add('hidden');
    syncRenderPaused();
  }

  function addStopToFavoriteRouteDraft(lat, lon, name) {
    if (draftRouteStops.length >= 10) return;
    draftRouteStops.push({ name: name || 'Stop', lat, lon });
    renderDraftRouteStops();
  }

  function saveActiveRouteAsFavorite() {
    if (!ready || !Module._ds_get_route_json) return;
    try {
      const rj = JSON.parse(Module.UTF8ToString(Module._ds_get_route_json()));
      if (!rj || !rj.active || !Array.isArray(rj.pts) || rj.pts.length < 2) {
        showStartToast(t(STR.FAVRT_NO_ACTIVE), 2200);
        return;
      }
      const p0 = rj.pts[0];
      const p1 = rj.pts[rj.pts.length - 1];
      const startLbl = (latestHud && latestHud.street) ? latestHud.street : 'Start';
      const endLbl = rj.dest_label || 'Destination';
      favRoutes.unshift({
        id: `rt_${Date.now()}`,
        name: `${startLbl} → ${endLbl}`,
        stops: [
          { name: startLbl, lat: p0[0], lon: p0[1] },
          { name: endLbl, lat: p1[0], lon: p1[1] },
        ],
      });
      saveFavRoutes();
      renderFavRoutesModal();
    } catch (_) {}
  }

  function showStartToast(msg, ms = 2400) {
    const el = $('start-toast');
    if (!el) return;
    if (startToastTimer) {
      clearTimeout(startToastTimer);
      startToastTimer = null;
    }
    if (!msg) {
      el.classList.add('hidden');
      return;
    }
    el.textContent = msg;
    el.classList.remove('hidden');
    startToastTimer = setTimeout(() => {
      el.classList.add('hidden');
      startToastTimer = null;
    }, ms);
  }

  function isAnyStartPopoverOpen() {
    return ['popover-start-addr', 'popover-start-modes', 'popover-veh-params'].some((id) => {
      const el = $(id);
      return el && !el.classList.contains('hidden');
    });
  }

  function closeStartPopovers(exceptId = '') {
    const pairs = [
      ['popover-start-addr', 'btn-start-addr'],
      ['popover-start-modes', 'btn-start-modes'],
      ['popover-veh-params', 'btn-veh-params'],
    ];
    for (const [popId, btnId] of pairs) {
      if (popId === exceptId) continue;
      const pop = $(popId);
      const btn = $(btnId);
      if (pop) pop.classList.add('hidden');
      if (btn) {
        btn.classList.remove('active');
        btn.setAttribute('aria-expanded', 'false');
      }
    }
    if (exceptId !== 'popover-start-addr') {
      const dd = $('start-search-results');
      if (dd) dd.classList.add('hidden');
    }
  }

  function isFullscreenActive() {
    return !!(
      document.fullscreenElement ||
      document.webkitFullscreenElement ||
      document.mozFullScreenElement ||
      document.msFullscreenElement
    );
  }

  function syncFullscreenBtn() {
    const btn = $('btn-start-fullscreen');
    if (!btn) return;
    const active = isFullscreenActive();
    const label = ready ? t(active ? STR.EXIT_FULLSCREEN : STR.FULLSCREEN) : (active ? 'Exit fullscreen' : 'Fullscreen');
    btn.classList.toggle('active', active);
    btn.setAttribute('aria-pressed', active ? 'true' : 'false');
    btn.title = label;
    btn.setAttribute('aria-label', label);
    const icoEnter = $('ico-fs-enter');
    const icoExit = $('ico-fs-exit');
    if (icoEnter) icoEnter.classList.toggle('hidden', active);
    if (icoExit) icoExit.classList.toggle('hidden', !active);
  }

  function toggleFullscreen() {
    try {
      if (isFullscreenActive()) {
        const exit = document.exitFullscreen || document.webkitExitFullscreen ||
          document.mozCancelFullScreen || document.msExitFullscreen;
        if (exit) {
          const p = exit.call(document);
          if (p && typeof p.catch === 'function') p.catch(() => {});
        }
      } else {
        const root = document.documentElement;
        const req = root.requestFullscreen || root.webkitRequestFullscreen ||
          root.mozRequestFullScreen || root.msRequestFullscreen;
        if (req) {
          const p = req.call(root);
          if (p && typeof p.catch === 'function') p.catch(() => {});
        }
      }
    } catch (_) {}
  }

  function getMainCatObj(code) {
    return START_CATEGORIES.find((c) => c.code === code) || START_CATEGORIES[1];
  }

  function getSubCatObj(mainCode, subCode) {
    const main = getMainCatObj(mainCode);
    return main.subs.find((s) => s.code === subCode) || main.subs.find((s) => s.code === main.defaultSub) || main.subs[0];
  }

  function syncStartCategoryFromVehicle(vehId) {
    const map = {
      city_scooter_am: ['AM', 'AM'],
      sport_moto_a:    ['AM', 'A'],
      compact_hatch:   ['B',  'B'],
      city_sedan:      ['B',  'B'],
      family_suv:      ['B',  'B'],
      suv_trailer:     ['B',  'BE'],
      box_truck_c:     ['C',  'C'],
      box_truck_ce:    ['C',  'CE'],
      city_bus_d:      ['D',  'D'],
      city_bus_de:     ['D',  'DE'],
      farm_tractor_l:  ['L',  'L'],
      farm_tractor_t:  ['L',  'T'],
    };
    const found = map[vehId];
    if (found) {
      selectedMainCat = found[0];
      selectedSubCat = found[1];
      lastSubByMain[found[0]] = found[1];
      if (found[0] === 'B' && found[1] === 'B') {
        preferredBVehicleId = vehId;
      }
    } else {
      selectedMainCat = 'B';
      selectedSubCat = 'B';
      lastSubByMain.B = 'B';
    }
    if (ready && Module._ds_set_category) {
      const sub = getSubCatObj(selectedMainCat, selectedSubCat);
      Module._ds_set_category(sub.licId);
    }
  }

  function getCategoryTuningSpec(mainCode) {
    return CATEGORY_TUNING[mainCode] || CATEGORY_TUNING.B;
  }

  function sanitizeCatParams(mainCode, raw) {
    const spec = getCategoryTuningSpec(mainCode);
    const d = spec.defaults;
    const obj = (raw && typeof raw === 'object') ? raw : {};
    const tVal = Number(obj.trans);
    const psVal = Number(obj.ps);
    return {
      trans: spec.transOptions.some((o) => o.value === tVal) ? tVal : d.trans,
      ps: spec.psOptions.includes(psVal) ? psVal : d.ps,
      loaded: spec.hasLoad ? !!obj.loaded : false,
      busType: spec.hasBusType ? (Number(obj.busType) === 1 ? 1 : 0) : 0,
    };
  }

  function loadVehParams() {
    let parsed = {};
    try {
      const raw = localStorage.getItem(VEH_PARAMS_KEY);
      if (raw) parsed = JSON.parse(raw) || {};
    } catch (_) {}
    const next = {};
    for (const code of Object.keys(CATEGORY_TUNING)) {
      next[code] = sanitizeCatParams(code, parsed[code]);
    }
    vehParamsByCat = next;
  }

  function saveVehParams() {
    try {
      localStorage.setItem(VEH_PARAMS_KEY, JSON.stringify(vehParamsByCat));
    } catch (_) {}
  }

  function getCatParams(mainCode) {
    const code = CATEGORY_TUNING[mainCode] ? mainCode : 'B';
    if (!vehParamsByCat[code]) {
      vehParamsByCat[code] = sanitizeCatParams(code, null);
    }
    return vehParamsByCat[code];
  }

  function applyCategoryTuning(mainCode, persistSettings = true) {
    if (!ready) return;
    const p = getCatParams(mainCode);
    if (Module._ds_set_vehicle_tuning) {
      Module._ds_set_vehicle_tuning(p.trans, p.ps, p.loaded ? 1 : 0, p.busType);
    } else {
      Module._ds_set_transmission(p.trans);
    }
    if (persistSettings) saveSettings();
  }

  function renderVehParamsPopover() {
    const body = $('veh-params-body');
    if (!body || !ready) return;
    const mainCode = CATEGORY_TUNING[selectedMainCat] ? selectedMainCat : 'B';
    const spec = getCategoryTuningSpec(mainCode);
    const cur = getCatParams(mainCode);
    body.innerHTML = '';

    // 1. Transmission group
    const trGroup = document.createElement('div');
    trGroup.className = 'vp-group';
    const trLbl = document.createElement('div');
    trLbl.className = 'vp-group-label';
    trLbl.textContent = t(STR.TRANSMISSION);
    trGroup.appendChild(trLbl);

    if (spec.transStyle === 'list') {
      const list = document.createElement('div');
      list.className = 'vp-trans-list';
      list.setAttribute('role', 'radiogroup');
      for (const opt of spec.transOptions) {
        const isAct = cur.trans === opt.value;
        const btn = document.createElement('button');
        btn.type = 'button';
        btn.className = `vp-option-btn${isAct ? ' active' : ''}`;
        btn.dataset.vpTrans = String(opt.value);
        btn.setAttribute('role', 'radio');
        btn.setAttribute('aria-checked', isAct ? 'true' : 'false');
        const txt = document.createElement('span');
        txt.textContent = t(opt.strId);
        btn.appendChild(txt);
        if (isAct) {
          const chk = document.createElement('span');
          chk.className = 'vp-option-chk';
          chk.textContent = '✓';
          btn.appendChild(chk);
        }
        btn.addEventListener('click', () => {
          audio.ensure();
          cur.trans = opt.value;
          saveVehParams();
          applyCategoryTuning(mainCode, true);
          renderVehParamsPopover();
        });
        list.appendChild(btn);
      }
      trGroup.appendChild(list);
    } else {
      const row = document.createElement('div');
      row.className = `vp-seg-row${spec.transOptions.length === 1 ? ' vp-seg-single' : ''}`;
      row.setAttribute('role', 'radiogroup');
      for (const opt of spec.transOptions) {
        const isAct = cur.trans === opt.value;
        const btn = document.createElement('button');
        btn.type = 'button';
        btn.className = `vp-pill-btn${isAct ? ' active' : ''}`;
        btn.dataset.vpTrans = String(opt.value);
        btn.setAttribute('role', 'radio');
        btn.setAttribute('aria-checked', isAct ? 'true' : 'false');
        btn.textContent = t(opt.strId);
        btn.addEventListener('click', () => {
          audio.ensure();
          cur.trans = opt.value;
          saveVehParams();
          applyCategoryTuning(mainCode, true);
          renderVehParamsPopover();
        });
        row.appendChild(btn);
      }
      trGroup.appendChild(row);
    }
    body.appendChild(trGroup);

    // 2. Engine Power (PS) group
    const psGroup = document.createElement('div');
    psGroup.className = 'vp-group';
    const psLbl = document.createElement('div');
    psLbl.className = 'vp-group-label';
    psLbl.textContent = t(STR.ENGINE_POWER_PS);
    psGroup.appendChild(psLbl);

    const psGrid = document.createElement('div');
    psGrid.className = `vp-ps-grid${spec.psOptions.length === 4 ? ' vp-ps-4' : ''}`;
    psGrid.setAttribute('role', 'radiogroup');
    for (const psVal of spec.psOptions) {
      const isAct = cur.ps === psVal;
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = `vp-pill-btn${isAct ? ' active' : ''}`;
      btn.dataset.vpPs = String(psVal);
      btn.setAttribute('role', 'radio');
      btn.setAttribute('aria-checked', isAct ? 'true' : 'false');
      btn.textContent = `${psVal} PS`;
      btn.addEventListener('click', () => {
        audio.ensure();
        cur.ps = psVal;
        saveVehParams();
        applyCategoryTuning(mainCode, true);
        renderVehParamsPopover();
      });
      psGrid.appendChild(btn);
    }
    psGroup.appendChild(psGrid);
    body.appendChild(psGroup);

    // 3a. Category C Cargo Load (Empty / Loaded)
    if (spec.hasLoad) {
      const loadGroup = document.createElement('div');
      loadGroup.className = 'vp-group';
      const loadLbl = document.createElement('div');
      loadLbl.className = 'vp-group-label';
      loadLbl.textContent = t(STR.CARGO_LOAD);
      loadGroup.appendChild(loadLbl);

      const loadRow = document.createElement('div');
      loadRow.className = 'vp-seg-row';
      loadRow.setAttribute('role', 'radiogroup');
      [
        { val: false, strId: STR.LOAD_EMPTY },
        { val: true, strId: STR.LOAD_LOADED },
      ].forEach((opt) => {
        const isAct = !!cur.loaded === opt.val;
        const btn = document.createElement('button');
        btn.type = 'button';
        btn.className = `vp-pill-btn${isAct ? ' active' : ''}`;
        btn.dataset.vpLoad = opt.val ? '1' : '0';
        btn.setAttribute('role', 'radio');
        btn.setAttribute('aria-checked', isAct ? 'true' : 'false');
        btn.textContent = t(opt.strId);
        btn.addEventListener('click', () => {
          audio.ensure();
          cur.loaded = opt.val;
          saveVehParams();
          applyCategoryTuning(mainCode, true);
          renderVehParamsPopover();
        });
        loadRow.appendChild(btn);
      });
      loadGroup.appendChild(loadRow);
      body.appendChild(loadGroup);
    }

    // 3b. Category D Bus Type (City / Intercity)
    if (spec.hasBusType) {
      const busGroup = document.createElement('div');
      busGroup.className = 'vp-group';
      const busLbl = document.createElement('div');
      busLbl.className = 'vp-group-label';
      busLbl.textContent = t(STR.BUS_TYPE);
      busGroup.appendChild(busLbl);

      const busRow = document.createElement('div');
      busRow.className = 'vp-seg-row';
      busRow.setAttribute('role', 'radiogroup');
      [
        { val: 0, strId: STR.BUS_CITY },
        { val: 1, strId: STR.BUS_INTERCITY },
      ].forEach((opt) => {
        const isAct = cur.busType === opt.val;
        const btn = document.createElement('button');
        btn.type = 'button';
        btn.className = `vp-pill-btn${isAct ? ' active' : ''}`;
        btn.dataset.vpBus = String(opt.val);
        btn.setAttribute('role', 'radio');
        btn.setAttribute('aria-checked', isAct ? 'true' : 'false');
        btn.textContent = t(opt.strId);
        btn.addEventListener('click', () => {
          audio.ensure();
          cur.busType = opt.val;
          saveVehParams();
          applyCategoryTuning(mainCode, true);
          renderVehParamsPopover();
        });
        busRow.appendChild(btn);
      });
      busGroup.appendChild(busRow);
      body.appendChild(busGroup);
    }
  }

  function selectSubCategory(mainCode, subCode, withAudio = true) {
    if (!ready) return;
    if (withAudio) audio.ensure();
    const main = getMainCatObj(mainCode);
    const sub = getSubCatObj(main.code, subCode);
    selectedMainCat = main.code;
    selectedSubCat = sub.code;
    lastSubByMain[main.code] = sub.code;

    if (Module._ds_set_category) Module._ds_set_category(sub.licId);

    let nextVeh = sub.defaultVeh;
    if (sub.code === 'B') {
      const validB = vehicleCatalog.some((v) => v.id === preferredBVehicleId && (v.license_category || 'B') === 'B');
      nextVeh = validB ? preferredBVehicleId : sub.defaultVeh;
    }
    if (nextVeh && nextVeh !== selectedVehicleId) {
      selectedVehicleId = nextVeh;
      Module.ccall('ds_select_vehicle', null, ['string'], [selectedVehicleId]);
    }
    applyCategoryTuning(main.code, false);
    saveSettings();
    renderStartCategories();
    renderStartSubSection();
  }

  function stepMainCategory(delta) {
    const idx = START_CATEGORIES.findIndex((c) => c.code === selectedMainCat);
    const cur = idx >= 0 ? idx : 1;
    const n = START_CATEGORIES.length;
    const next = START_CATEGORIES[((cur + delta) % n + n) % n];
    selectSubCategory(next.code, lastSubByMain[next.code] || next.defaultSub, true);
  }

  function updateStartAddressLabel() {
    const txtEl = $('start-addr-text');
    const btnEl = $('btn-start-addr');
    if (!txtEl || !btnEl) return;
    const street = (latestHud && latestHud.street) ? latestHud.street : '';
    const label = pickedAddressLabel || street || 'Friedrich-Ebert-Allee';
    txtEl.textContent = label;
    btnEl.title = label;
    btnEl.setAttribute('aria-label', label);
  }

  function refreshI18nUI() {
    if (!ready) return;
    const langIdx = Module._ds_get_lang();
    document.documentElement.lang = LANG_CODES[langIdx] || 'en';
    document.title = t(STR.APP_TITLE);

    const verStr = Module.ccall('ds_get_version', 'string', [], []);
    const histTitle = t(STR.VERSION_HISTORY);

    // Start Screen Top Bar & Bottom Controls localization
    $('btn-start-settings').title = t(STR.SETTINGS);
    $('btn-start-settings').setAttribute('aria-label', t(STR.SETTINGS));
    syncFullscreenBtn();
    $('btn-start-play').title = t(STR.START_DRIVING);
    $('btn-start-play').setAttribute('aria-label', t(STR.START_DRIVING));
    $('btn-veh-params').title = t(STR.VEHICLE_SETTINGS);
    $('btn-veh-params').setAttribute('aria-label', t(STR.VEHICLE_SETTINGS));
    $('lbl-veh-params-title').textContent = t(STR.VEHICLE_SETTINGS);
    $('btn-close-veh-params').setAttribute('aria-label', t(STR.CLOSE));
    $('lbl-veh-model').textContent = t(STR.VEHICLE_MODEL);
    $('inp-start-search').placeholder = t(STR.SEARCH_PLACEHOLDER);
    $('btn-start-geo').title = t(STR.MY_LOCATION);
    $('btn-start-geo').setAttribute('aria-label', t(STR.MY_LOCATION));
    $('lbl-start-pick-map').textContent = t(STR.PICK_ON_MAP);
    $('btn-start-modes').title = t(STR.GAME_MODES);
    $('btn-start-modes').setAttribute('aria-label', t(STR.GAME_MODES));
    $('lbl-modes-title').textContent = t(STR.GAME_MODES);

    // Settings Version History & metadata badges
    $('set-version-badge').textContent = `v${verStr}`;
    $('set-version-badge').title = histTitle;
    $('btn-open-changelog-from-set').textContent = `★ ${histTitle}`;
    $('set-country-badge').textContent = t(STR.COUNTRY_ACTIVE);
    $('set-license-badge').textContent = t(STR.LICENSE_NOTICE);

    $('btn-minimap-hit').title = `${t(STR.MAP_TITLE)} (M)`;
    $('btn-hud-stvo').title = t(STR.STVO_TITLE);
    $('hud-exam-pill').title = t(STR.EXAM_RUNNING);

    $('hud-handbrake-label').textContent = t(STR.HANDBRAKE);
    $('hud-cruise-label').textContent = t(STR.CRUISE_CONTROL);
    $('hud-unit').textContent = t(STR.SPEED_UNIT_KMH);
    $('hud-controls-hint').textContent = t(STR.CONTROLS_HINT);
    $('hud-stall-label').textContent = t(STR.ENGINE_STALLED);
    $('btn-restart-engine').textContent = t(STR.RESTART_ENGINE);

    // HUD & Touch Manual Clutch localization
    const clutchWord = t(STR.CLUTCH);
    $('lbl-hud-clutch').textContent = clutchWord;
    $('hud-clutch-slider').setAttribute('aria-label', clutchWord);
    $('hud-clutch-slider').title = `${clutchWord} (Shift)`;
    $('touch-clutch').setAttribute('aria-label', clutchWord);
    $('touch-clutch').title = clutchWord;
    $('lbl-touch-clutch').textContent = clutchWord.length <= 7
      ? clutchWord.toUpperCase()
      : `${clutchWord.slice(0, 5).toUpperCase()}.`;

    $('photo-title').textContent = t(STR.PHOTO_MODE);
    $('link-gmaps').textContent = t(STR.OPEN_GMAPS);
    $('link-gearth').textContent = t(STR.OPEN_GEARTH);
    $('seat-panel-title').textContent = t(STR.SEAT_FOV);
    $('lbl-seat-op').textContent = t(STR.COCKPIT_OPACITY);

    // Settings labels
    $('set-title').textContent = t(STR.SETTINGS);
    $('lbl-lang').textContent = t(STR.LANGUAGE);
    $('lbl-trans').textContent = t(STR.TRANSMISSION);
    $('opt-trans-auto').textContent = t(STR.TRANS_AUTO_FULL);
    $('opt-trans-assist').textContent = t(STR.TRANS_MANUAL_ASSIST);
    $('opt-trans-manual').textContent = t(STR.TRANS_MANUAL_CLUTCH);
    $('opt-trans-cvt').textContent = t(STR.TRANS_CVT_STEPLESS);
    $('lbl-power').textContent = t(STR.ENGINE_POWER);
    $('lbl-time-mode').textContent = t(STR.TIME_MODE);
    $('opt-time-day').textContent = t(STR.TIME_DAYTIME);
    $('opt-time-real').textContent = t(STR.TIME_REAL);
    $('opt-time-manual').textContent = t(STR.TIME_MANUAL);
    $('lbl-time-hour').textContent = t(STR.TIME_HOUR);
    $('lbl-cam-mode').textContent = t(STR.CAMERA_MODE);
    $('opt-cam-chase').textContent = t(STR.CAM_CHASE);
    $('opt-cam-hood').textContent = t(STR.CAM_HOOD);
    $('opt-cam-cockpit').textContent = t(STR.CAM_COCKPIT);
    $('lbl-gfx').textContent = t(STR.GFX_QUALITY);
    $('opt-gfx-low').textContent = t(STR.GFX_LOW);
    $('opt-gfx-med').textContent = t(STR.GFX_MEDIUM);
    $('opt-gfx-high').textContent = t(STR.GFX_HIGH);
    $('lbl-cockpit-op').textContent = t(STR.COCKPIT_OPACITY);
    $('lbl-controls-op').textContent = t(STR.CONTROLS_OPACITY);
    $('btn-hud-more').title = t(STR.HUD_MENU_MORE);
    $('btn-hud-more').setAttribute('aria-label', t(STR.HUD_MENU_MORE));
    $('lbl-hm-menu').textContent = t(STR.MAIN_MENU);
    $('lbl-hm-map').textContent = t(STR.MAP_TITLE);
    $('lbl-hm-stvo').textContent = t(STR.STVO_TITLE);
    $('lbl-hm-maneuvers').textContent = t(STR.MANEUVERS_TITLE);
    if ($('lbl-hm-theory')) $('lbl-hm-theory').textContent = t(STR.THEORY_TITLE);
    $('lbl-hm-weather').textContent = t(STR.WEATHER);
    $('lbl-hm-mirrors').textContent = t(STR.VIRTUAL_MIRRORS);
    $('lbl-hm-seat').textContent = t(STR.SEAT_FOV);
    $('lbl-hm-tp').textContent = t(STR.CLICK_TELEPORT);
    $('lbl-hm-photo').textContent = t(STR.PHOTO_MODE).split(' · ')[0];
    $('lbl-hm-settings').textContent = t(STR.SETTINGS);
    $('lbl-hm-changelog').textContent = t(STR.WHATS_NEW);
    $('lbl-traffic').textContent = t(STR.TRAFFIC_DENSITY);
    $('opt-traffic-off').textContent = t(STR.TRAFFIC_OFF);
    $('opt-traffic-low').textContent = t(STR.TRAFFIC_LOW);
    $('opt-traffic-normal').textContent = t(STR.TRAFFIC_NORMAL);
    $('opt-traffic-heavy').textContent = t(STR.TRAFFIC_HEAVY);
    $('lbl-weather').textContent = t(STR.WEATHER);
    $('opt-weather-clear').textContent = t(STR.WEATHER_CLEAR);
    $('opt-weather-fog').textContent = t(STR.WEATHER_FOG);
    $('opt-weather-rain').textContent = t(STR.WEATHER_RAIN);
    $('opt-weather-snow').textContent = t(STR.WEATHER_SNOW);
    $('opt-weather-live').textContent = t(STR.WEATHER_LIVE);
    $('lbl-stvo-instructor').textContent = t(STR.STVO_INSTRUCTOR);
    $('lbl-roadworks').textContent = t(STR.ROADWORKS);
    $('lbl-transit').textContent = t(STR.PUBLIC_TRANSIT);
    $('btn-hud-weather').title = `${t(STR.WEATHER)} (G)`;
    $('hud-wz-pill').textContent = `🚧 ${t(STR.WORKZONE_BADGE)}`;
    $('hud-hl-pill').textContent = `💡 ${t(STR.HEADLIGHTS_HINT)}`;
    $('hud-hl-pill').title = t(STR.HEADLIGHTS_HINT);
    $('hud-offline-pill').textContent = `📡 ${t(STR.OFFLINE_CACHED)}`;
    $('hud-offline-pill').title = t(STR.OFFLINE_CACHED);
    $('lbl-shadows').textContent = t(STR.SHADOWS);
    $('lbl-aa').textContent = t(STR.ANTIALIAS);
    $('lbl-sat').textContent = t(STR.SATELLITE_LAYER);
    $('lbl-mirrors').textContent = t(STR.VIRTUAL_MIRRORS);
    $('lbl-smart-look').textContent = t(STR.SMART_LOOK);
    $('lbl-poi-3d').textContent = t(STR.POI_3D_MARKERS);
    $('lbl-voice').textContent = t(STR.VOICE_GUIDANCE);
    $('lbl-audio').textContent = t(STR.AUDIO_ENABLED);
    $('btn-open-seat-from-set').textContent = t(STR.SEAT_FOV);
    $('btn-done-settings').textContent = t(STR.CLOSE);

    // StVO & Practical Exam modal labels
    $('stvo-modal-title').textContent = t(STR.STVO_TITLE);
    $('lbl-stvo-score').textContent = t(STR.SAFETY_SCORE);
    $('lbl-stvo-viols').textContent = t(STR.VIOLATIONS);
    $('lbl-stvo-habits').textContent = t(STR.GOOD_HABITS);
    $('stvo-exam-hint').textContent = t(STR.EXAM_HINT);
    $('btn-start-exam').textContent = t(STR.START_EXAM);
    $('btn-stop-exam').textContent = t(STR.STOP_EXAM);
    $('btn-reset-stvo').textContent = t(STR.RESET_SCORE);
    $('btn-done-stvo').textContent = t(STR.CLOSE);

    // Grundfahraufgaben (Driving School Maneuvers) labels
    $('btn-hud-maneuvers').title = t(STR.MANEUVERS_TITLE);
    $('lbl-maneuvers-title').textContent = t(STR.MANEUVERS_TITLE);
    $('lbl-man-1').textContent = t(STR.MAN_PARALLEL);
    $('lbl-man-2').textContent = t(STR.MAN_BAY);
    $('lbl-man-3').textContent = t(STR.MAN_EBRAKE);
    $('lbl-man-4').textContent = t(STR.MAN_UTURN);
    $('btn-man-retry').title = t(STR.RETRY);
    $('btn-man-close').title = t(STR.CLOSE);

    // Map modal & favorites labels
    $('map-modal-title').textContent = t(STR.MAP_TITLE);
    $('inp-map-search').placeholder = t(STR.SEARCH_PLACEHOLDER);
    $('tab-train').textContent = t(STR.QUICK_TRAINING);
    $('tab-pois').textContent = t(STR.POI_FILTERS);
    $('tab-favs').textContent = `★ ${t(STR.FAVORITES)}`;
    $('btn-tp-roundabout').textContent = `⟳ ${t(STR.TRAIN_ROUNDABOUT)}`;
    $('btn-tp-autobahn').textContent = `🛣 ${t(STR.TRAIN_AUTOBAHN)}`;
    $('btn-tp-hill').textContent = `⛰ ${t(STR.TRAIN_HILL)}`;
    $('btn-tp-rail').textContent = `🚆 ${t(STR.TRAIN_RAIL)}`;
    $('btn-tp-zone30').textContent = `30 ${t(STR.TRAIN_ZONE30)}`;
    $('lbl-map-sat').textContent = t(STR.SATELLITE_LAYER);
    $('btn-fav-add-cur').textContent = `★ ${t(STR.ADD_FAVORITE)}`;
    $('btn-pin-tp').textContent = mapPickFromStart ? t(STR.LOCATION_SELECTED) : t(STR.TELEPORT_HERE);
    $('btn-pin-route').textContent = t(STR.ROUTE_HERE);
    if ($('btn-pin-add-stop')) $('btn-pin-add-stop').textContent = t(STR.MAP_ADD_TO_ROUTE);
    $('fav-modal-title').textContent = t(STR.ADD_FAVORITE);
    $('lbl-fav-prompt').textContent = t(STR.FAVORITE_PROMPT);

    // v0.8.0 Autopilot, Street Tours & Favorite Routes localization
    if ($('lbl-hm-autopilot')) $('lbl-hm-autopilot').textContent = t(STR.AP_DEMO_TITLE);
    if ($('lbl-hm-tours')) $('lbl-hm-tours').textContent = t(STR.TOUR_TITLE);
    if ($('lbl-hm-fav-routes')) $('lbl-hm-fav-routes').textContent = t(STR.FAVRT_TITLE);
    if ($('hud-ap-label')) $('hud-ap-label').textContent = t(STR.AP_AUTOPILOT);
    if ($('btn-hud-ap-stop')) $('btn-hud-ap-stop').textContent = t(STR.AP_TAKE_OVER);
    if ($('tours-modal-title')) $('tours-modal-title').textContent = t(STR.TOUR_TITLE);
    if ($('favrt-modal-title')) $('favrt-modal-title').textContent = t(STR.FAVRT_TITLE);
    if ($('btn-favrt-save-active')) $('btn-favrt-save-active').textContent = `★ ${t(STR.FAVRT_SAVE_ACTIVE)}`;
    if ($('btn-favrt-toggle-builder')) $('btn-favrt-toggle-builder').textContent = `+ ${t(STR.FAVRT_NEW)}`;
    if ($('inp-favrt-name')) $('inp-favrt-name').placeholder = t(STR.FAVRT_NAME_PH);
    if ($('btn-favrt-add-stop')) $('btn-favrt-add-stop').textContent = t(STR.FAVRT_ADD_STOP);
    if ($('btn-favrt-create')) $('btn-favrt-create').textContent = t(STR.FAVRT_CREATE);
    if ($('btn-tour-skip')) $('btn-tour-skip').title = t(STR.TOUR_SKIP);
    if ($('btn-tour-auto')) $('btn-tour-auto').title = t(STR.AP_ENGAGE);

    $('chg-title').textContent = histTitle;
    $('btn-done-changelog').textContent = t(STR.CLOSE);

    $('exit-title').textContent = t(STR.EXIT_CONFIRM_TITLE);
    $('exit-body').textContent = t(STR.EXIT_CONFIRM_BODY);
    $('btn-exit-continue').textContent = t(STR.CONTINUE);
    $('btn-exit-confirm').textContent = t(STR.EXIT);

    renderStartScreen();
    renderChangelog();
    renderPoiFilters();
    renderFavoritesList();
    if (!$('modal-stvo').classList.contains('hidden')) {
      renderStvoModal();
    }
    if (!$('modal-theory').classList.contains('hidden')) {
      renderTheoryModal();
    }
    if (!$('modal-tours').classList.contains('hidden')) {
      renderToursModal();
    }
    if (!$('modal-fav-routes').classList.contains('hidden')) {
      renderFavRoutesModal();
    }
  }

  const CAT_SVGS = {
    AM: `<svg viewBox="0 0 64 36" fill="currentColor" aria-hidden="true">
      <rect x="15" y="13.5" width="13.5" height="3.2" rx="1.6"/>
      <path d="M11 23.5 Q12 17 18.5 16.5 L28 16.5 Q31 16.5 31 19.5 L30.5 23 L40.5 23 L44.5 12 L41.5 11.2 L41.5 9 L47.5 9 L48.5 11.8 L51.5 12.2 L51.5 15 L48 15.8 L45.5 25 L26 25 L22.5 22.8 Z"/>
      <circle cx="17" cy="27" r="6.2" fill="var(--cat-cut)"/><circle cx="17" cy="27" r="5.0"/><circle cx="17" cy="27" r="2.1" fill="var(--cat-cut)"/>
      <circle cx="48" cy="27" r="6.2" fill="var(--cat-cut)"/><circle cx="48" cy="27" r="5.0"/><circle cx="48" cy="27" r="2.1" fill="var(--cat-cut)"/>
    </svg>`,
    A: `<svg viewBox="0 0 64 36" fill="currentColor" aria-hidden="true">
      <path d="M11 16.5 L22.5 17.5 L29.5 14.5 Q34 11.8 39 11.5 L42.5 9.5 L46 10.2 L44.2 12.5 L48.5 14.5 L47.5 17.2 L44.5 16.5 L48.5 26 L45.8 26.5 L42 17.8 L38.5 19.5 L37.5 25.5 L25 25.5 L21.5 19.8 L11 19.5 Z"/>
      <path d="M15 24.5 L26.5 24.5 L26.5 22.2 L15 22.8 Z"/>
      <circle cx="15" cy="26.5" r="7.0" fill="var(--cat-cut)"/><circle cx="15" cy="26.5" r="5.8"/><circle cx="15" cy="26.5" r="2.6" fill="var(--cat-cut)"/>
      <circle cx="49" cy="26.5" r="7.0" fill="var(--cat-cut)"/><circle cx="49" cy="26.5" r="5.8"/><circle cx="49" cy="26.5" r="2.6" fill="var(--cat-cut)"/>
    </svg>`,
    B: `<svg viewBox="0 0 64 36" fill="currentColor" aria-hidden="true">
      <path d="M7.5 25 L7.5 20 Q7.5 17 11.5 16 L18 10.5 Q20 9 23 9 L37.5 9 Q40.5 9 42.8 11 L48 16 L54 17.4 Q56.5 18 56.5 20.8 L56.5 25 Z"/>
      <path fill="var(--cat-cut)" d="M19.2 16 L22.4 11.2 L30.2 11.2 L30.2 16 Z M32.2 16 L32.2 11.2 L38.8 11.2 L44.2 16 Z"/>
      <circle cx="18.5" cy="26" r="5.6" fill="var(--cat-cut)"/><circle cx="18.5" cy="26" r="4.3"/><circle cx="18.5" cy="26" r="1.8" fill="var(--cat-cut)"/>
      <circle cx="45.5" cy="26" r="5.6" fill="var(--cat-cut)"/><circle cx="45.5" cy="26" r="4.3"/><circle cx="45.5" cy="26" r="1.8" fill="var(--cat-cut)"/>
    </svg>`,
    BE: `<svg viewBox="0 0 64 36" fill="currentColor" aria-hidden="true">
      <rect x="3" y="14.5" width="17" height="10" rx="1.6"/>
      <rect x="20" y="22.4" width="6.5" height="2"/>
      <path d="M26 24.5 L26 20 Q26 17.8 29 17.2 L33.5 12.2 Q35 11 37.5 11 L47.5 11 Q49.8 11 51.5 12.5 L55.2 17 L59.5 18 Q61.2 18.5 61.2 20.8 L61.2 24.5 Z"/>
      <path fill="var(--cat-cut)" d="M34.5 17 L36.8 13 L42.4 13 L42.4 17 Z M44.2 17 L44.2 13 L48.8 13 L52.5 17 Z"/>
      <circle cx="11.5" cy="26" r="4.5" fill="var(--cat-cut)"/><circle cx="11.5" cy="26" r="3.4"/><circle cx="11.5" cy="26" r="1.4" fill="var(--cat-cut)"/>
      <circle cx="34.5" cy="26" r="4.7" fill="var(--cat-cut)"/><circle cx="34.5" cy="26" r="3.6"/><circle cx="34.5" cy="26" r="1.5" fill="var(--cat-cut)"/>
      <circle cx="53.5" cy="26" r="4.7" fill="var(--cat-cut)"/><circle cx="53.5" cy="26" r="3.6"/><circle cx="53.5" cy="26" r="1.5" fill="var(--cat-cut)"/>
    </svg>`,
    C: `<svg viewBox="0 0 64 36" fill="currentColor" aria-hidden="true">
      <rect x="7" y="7.5" width="34" height="16.5" rx="1.6"/>
      <path d="M43 11 L52.5 11 Q54.5 11 55.5 13 L57.5 18 L57.5 25 L43 25 Z"/>
      <rect x="9" y="23.2" width="47" height="2.4"/>
      <path fill="var(--cat-cut)" d="M45.5 13 L52.5 13 L54.6 17.5 L45.5 17.5 Z"/>
      <circle cx="18" cy="26.2" r="5.5" fill="var(--cat-cut)"/><circle cx="18" cy="26.2" r="4.3"/><circle cx="18" cy="26.2" r="1.8" fill="var(--cat-cut)"/>
      <circle cx="49.5" cy="26.2" r="5.5" fill="var(--cat-cut)"/><circle cx="49.5" cy="26.2" r="4.3"/><circle cx="49.5" cy="26.2" r="1.8" fill="var(--cat-cut)"/>
    </svg>`,
    CE: `<svg viewBox="0 0 64 36" fill="currentColor" aria-hidden="true">
      <rect x="3" y="8" width="38.5" height="14.5" rx="1.4"/>
      <rect x="38" y="22" width="8" height="2.8"/>
      <path d="M45.5 11 L56 11 Q58 11 59 13 L61 18 L61 25 L45.5 25 Z"/>
      <path fill="var(--cat-cut)" d="M48 13 L55.5 13 L57.8 17.5 L48 17.5 Z"/>
      <circle cx="9.5" cy="26.2" r="4.3" fill="var(--cat-cut)"/><circle cx="9.5" cy="26.2" r="3.3"/><circle cx="9.5" cy="26.2" r="1.3" fill="var(--cat-cut)"/>
      <circle cx="18" cy="26.2" r="4.3" fill="var(--cat-cut)"/><circle cx="18" cy="26.2" r="3.3"/><circle cx="18" cy="26.2" r="1.3" fill="var(--cat-cut)"/>
      <circle cx="43.5" cy="26.2" r="4.5" fill="var(--cat-cut)"/><circle cx="43.5" cy="26.2" r="3.5"/><circle cx="43.5" cy="26.2" r="1.4" fill="var(--cat-cut)"/>
      <circle cx="55.5" cy="26.2" r="4.5" fill="var(--cat-cut)"/><circle cx="55.5" cy="26.2" r="3.5"/><circle cx="55.5" cy="26.2" r="1.4" fill="var(--cat-cut)"/>
    </svg>`,
    D: `<svg viewBox="0 0 64 36" fill="currentColor" aria-hidden="true">
      <path d="M8 9 L53.5 9 Q56.5 9 57.5 12 L58.5 18 L58.5 25 L6.5 25 L6.5 11.5 Q6.5 9 8 9 Z"/>
      <rect fill="var(--cat-cut)" x="9.5" y="11.5" width="9" height="6" rx="0.9"/>
      <rect fill="var(--cat-cut)" x="20.5" y="11.5" width="9" height="6" rx="0.9"/>
      <rect fill="var(--cat-cut)" x="31.5" y="11.5" width="9" height="6" rx="0.9"/>
      <rect fill="var(--cat-cut)" x="42.5" y="11.5" width="7" height="6" rx="0.9"/>
      <path fill="var(--cat-cut)" d="M51.5 11.5 L55.2 11.5 L56.4 17.5 L51.5 17.5 Z"/>
      <circle cx="18" cy="26.2" r="5.4" fill="var(--cat-cut)"/><circle cx="18" cy="26.2" r="4.2"/><circle cx="18" cy="26.2" r="1.7" fill="var(--cat-cut)"/>
      <circle cx="47.5" cy="26.2" r="5.4" fill="var(--cat-cut)"/><circle cx="47.5" cy="26.2" r="4.2"/><circle cx="47.5" cy="26.2" r="1.7" fill="var(--cat-cut)"/>
    </svg>`,
    DE: `<svg viewBox="0 0 64 36" fill="currentColor" aria-hidden="true">
      <rect x="3" y="14.5" width="14.5" height="10" rx="1.4"/>
      <rect x="17.5" y="22.4" width="5" height="2"/>
      <path d="M23.5 9.5 L57 9.5 Q59.5 9.5 60.4 12 L61.2 17.5 L61.2 24.5 L22 24.5 L22 11.5 Q22 9.5 23.5 9.5 Z"/>
      <rect fill="var(--cat-cut)" x="24.5" y="12" width="8.5" height="5.4" rx="0.8"/>
      <rect fill="var(--cat-cut)" x="35" y="12" width="8.5" height="5.4" rx="0.8"/>
      <rect fill="var(--cat-cut)" x="45.5" y="12" width="7.2" height="5.4" rx="0.8"/>
      <path fill="var(--cat-cut)" d="M54.5 12 L58 12 L59.1 17.4 L54.5 17.4 Z"/>
      <circle cx="10.2" cy="26.2" r="4.3" fill="var(--cat-cut)"/><circle cx="10.2" cy="26.2" r="3.3"/><circle cx="10.2" cy="26.2" r="1.3" fill="var(--cat-cut)"/>
      <circle cx="31.5" cy="26.2" r="4.6" fill="var(--cat-cut)"/><circle cx="31.5" cy="26.2" r="3.6"/><circle cx="31.5" cy="26.2" r="1.5" fill="var(--cat-cut)"/>
      <circle cx="53.5" cy="26.2" r="4.6" fill="var(--cat-cut)"/><circle cx="53.5" cy="26.2" r="3.6"/><circle cx="53.5" cy="26.2" r="1.5" fill="var(--cat-cut)"/>
    </svg>`,
    LT: `<svg viewBox="0 0 64 36" fill="currentColor" aria-hidden="true">
      <rect x="44.5" y="7.5" width="2.6" height="7.5" rx="1"/>
      <path d="M13 7 L30.5 7 L32.5 14.5 L49.5 14.5 Q51.5 14.5 51.5 17 L51.5 24 L13 24 Z"/>
      <path fill="var(--cat-cut)" d="M15.8 9.2 L28.4 9.2 L30 15.8 L15.8 15.8 Z"/>
      <circle cx="20.5" cy="24.2" r="8.8" fill="var(--cat-cut)"/><circle cx="20.5" cy="24.2" r="7.5"/><circle cx="20.5" cy="24.2" r="3.2" fill="var(--cat-cut)"/>
      <circle cx="48" cy="27.2" r="5.6" fill="var(--cat-cut)"/><circle cx="48" cy="27.2" r="4.4"/><circle cx="48" cy="27.2" r="1.8" fill="var(--cat-cut)"/>
    </svg>`,
  };

  function renderStartCategories() {
    const row = $('start-cat-row');
    if (!row) return;
    row.innerHTML = '';
    for (const cat of START_CATEGORIES) {
      const isAct = cat.code === selectedMainCat;
      const subForTip = getSubCatObj(cat.code, lastSubByMain[cat.code] || cat.defaultSub);
      const tip = `${cat.code} — ${t(subForTip.descStr)}`;
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = `start-cat-btn${isAct ? ' active' : ''}`;
      btn.dataset.cat = cat.code;
      btn.setAttribute('role', 'tab');
      btn.setAttribute('aria-selected', isAct ? 'true' : 'false');
      btn.title = tip;
      btn.setAttribute('aria-label', tip);
      btn.innerHTML = `${CAT_SVGS[cat.svgKey] || CAT_SVGS.B}<span class="start-cat-code">${cat.code}</span>`;
      btn.addEventListener('click', () => {
        selectSubCategory(cat.code, lastSubByMain[cat.code] || cat.defaultSub, true);
      });
      row.appendChild(btn);
    }
  }

  function renderStartSubSection() {
    const main = getMainCatObj(selectedMainCat);
    const sub = getSubCatObj(main.code, selectedSubCat);

    const descEl = $('start-cat-desc');
    if (descEl) descEl.textContent = t(sub.descStr);

    const subRow = $('start-sub-row');
    if (subRow) {
      subRow.innerHTML = '';
      for (const s of main.subs) {
        const isAct = s.code === sub.code;
        const btn = document.createElement('button');
        btn.type = 'button';
        btn.className = `start-sub-btn${isAct ? ' active' : ''}`;
        btn.dataset.sub = s.code;
        btn.setAttribute('role', 'radio');
        btn.setAttribute('aria-checked', isAct ? 'true' : 'false');
        const label = `${s.code} — ${t(s.descStr)}`;
        btn.title = label;
        btn.setAttribute('aria-label', label);
        btn.textContent = s.code;
        btn.addEventListener('click', () => {
          selectSubCategory(main.code, s.code, true);
        });
        subRow.appendChild(btn);
      }
    }

    // Populate quick vehicle model switcher inside Vehicle Parameters popover when category has >1 model (e.g. Category B)
    const modelsWrap = $('veh-params-models-wrap');
    const modelsEl = $('veh-params-models');
    if (modelsWrap && modelsEl) {
      const langCode = LANG_CODES[Module._ds_get_lang()] || 'en';
      const matching = vehicleCatalog.filter((v) => (v.license_category || 'B') === sub.catKey);
      modelsEl.innerHTML = '';
      if (matching.length > 1) {
        modelsWrap.classList.remove('hidden');
        for (const v of matching) {
          const btn = document.createElement('button');
          btn.type = 'button';
          btn.className = `vp-model-btn${v.id === selectedVehicleId ? ' selected' : ''}`;
          const rgb = v.body_rgb || [0.2, 0.45, 0.8];
          const sw = `rgb(${Math.round(rgb[0] * 255)}, ${Math.round(rgb[1] * 255)}, ${Math.round(rgb[2] * 255)})`;
          const name = (v.name && (v.name[langCode] || v.name.en)) || v.id;
          btn.innerHTML = `
            <span class="vp-swatch" style="background:${sw}"></span>
            <span>
              <span class="vp-model-name">${name}</span><br>
              <span class="vp-model-meta">${v.power_kw} kW · ${v.length_m} m · ${v.mass_kg} kg</span>
            </span>
          `;
          btn.addEventListener('click', () => {
            audio.ensure();
            selectedVehicleId = v.id;
            if (sub.code === 'B') preferredBVehicleId = v.id;
            Module.ccall('ds_select_vehicle', null, ['string'], [v.id]);
            saveSettings();
            renderStartSubSection();
          });
          modelsEl.appendChild(btn);
        }
      } else {
        modelsWrap.classList.add('hidden');
      }
    }

    renderVehParamsPopover();
  }

  function renderStartModes() {
    const list = $('start-modes-list');
    if (!list) return;
    list.innerHTML = '';
    const soonLabel = t(STR.COMING_SOON);
    let activeModeName = '';

    GAME_MODES.forEach((m, idx) => {
      const isAct = m.id === selectedGameMode;
      const modeName = t(m.strId);
      if (isAct) activeModeName = modeName;

      const btn = document.createElement('button');
      btn.type = 'button';
      btn.role = 'menuitemradio';
      btn.setAttribute('aria-checked', isAct ? 'true' : 'false');
      btn.className = `start-mode-item${isAct ? ' active' : ''}${m.available ? '' : ' soon'}`;
      btn.dataset.mode = m.id;
      if (!m.available) {
        btn.disabled = true;
        btn.setAttribute('aria-disabled', 'true');
      }

      const left = document.createElement('span');
      left.className = 'start-mode-left';
      const num = document.createElement('span');
      num.className = 'start-mode-num';
      num.textContent = String(idx + 1);
      const nameSpan = document.createElement('span');
      nameSpan.className = 'start-mode-name';
      nameSpan.textContent = modeName;
      left.append(num, nameSpan);
      btn.appendChild(left);

      if (m.available) {
        if (isAct) {
          const chk = document.createElement('span');
          chk.className = 'start-mode-check';
          chk.textContent = '✓';
          btn.appendChild(chk);
        }
        btn.addEventListener('click', () => {
          audio.ensure();
          selectedGameMode = m.id;
          renderStartModes();
          closeStartPopovers();
          showStartToast(modeName, 1900);
        });
      } else {
        const pill = document.createElement('span');
        pill.className = 'start-mode-soon-pill';
        pill.textContent = soonLabel;
        btn.appendChild(pill);
      }
      list.appendChild(btn);
    });

    const dot = $('start-modes-dot');
    if (dot) dot.classList.toggle('hidden', selectedGameMode === 'free_drive');
    const trigger = $('btn-start-modes');
    if (trigger && activeModeName) {
      trigger.title = `${t(STR.GAME_MODES)}: ${activeModeName}`;
    }
  }

  function renderStartScreen() {
    renderStartCategories();
    renderStartSubSection();
    renderStartModes();
    updateStartAddressLabel();
  }

  function isArchivedBuild() {
    return /\/v\d+\.\d+\.\d+(?:\/|$)/.test(window.location.pathname) ||
      window.location.hostname.endsWith('github.io');
  }

  function renderChangelog() {
    const lang = Module._ds_get_lang();
    const count = Module._ds_get_changelog_count();
    const runningVer = Module.ccall('ds_get_version', 'string', [], []);
    const container = $('changelog-list');
    container.innerHTML = '';

    if (isArchivedBuild()) {
      const banner = document.createElement('div');
      banner.className = 'archive-banner';
      const txt = document.createElement('span');
      txt.className = 'archive-banner-text';
      txt.textContent = t(STR.ARCHIVE_BANNER);
      const link = document.createElement('a');
      link.className = 'btn btn-primary btn-sm';
      link.href = LIVE_URL;
      link.textContent = t(STR.OPEN_LATEST);
      banner.append(txt, link);
      container.appendChild(banner);
    }

    const curLabel = t(STR.CURRENT_VERSION);
    const openTpl = t(STR.OPEN_VERSION);

    for (let i = 0; i < count; i++) {
      const ver = Module.ccall('ds_get_changelog_version', 'string', ['number'], [i]);
      const title = Module.ccall('ds_get_changelog_title', 'string', ['number', 'number'], [i, lang]);
      const body = Module.ccall('ds_get_changelog_body', 'string', ['number', 'number'], [i, lang]);
      const isCurrent = ver === runningVer;

      const el = document.createElement('div');
      el.className = `changelog-entry${isCurrent ? ' changelog-entry-current' : ''}`;

      const head = document.createElement('div');
      head.className = 'changelog-entry-head';
      const h3 = document.createElement('h3');

      if (isCurrent || !ver) {
        h3.textContent = title;
        head.appendChild(h3);
        if (isCurrent) {
          const badge = document.createElement('span');
          badge.className = 'ver-badge-current';
          badge.textContent = curLabel;
          head.appendChild(badge);
        }
      } else {
        const archiveUrl = `${TILES_BASE}/v${ver}/`;
        const titleLink = document.createElement('a');
        titleLink.className = 'changelog-ver-link';
        titleLink.href = archiveUrl;
        titleLink.textContent = title;
        h3.appendChild(titleLink);

        const openBtn = document.createElement('a');
        openBtn.className = 'btn btn-secondary btn-sm changelog-open-btn';
        openBtn.href = archiveUrl;
        openBtn.textContent = openTpl.replace('%s', `v${ver}`);
        head.append(h3, openBtn);
      }

      const pre = document.createElement('pre');
      pre.textContent = body;
      el.append(head, pre);
      container.appendChild(el);
    }
  }

  function renderPoiFilters() {
    const grid = $('poi-filter-grid');
    if (!grid) return;
    grid.innerHTML = '';

    const addChip = (bitMask, dotBg, dotBorder, icon, text) => {
      const label = document.createElement('label');
      label.className = 'poi-chip';
      const cb = document.createElement('input');
      cb.type = 'checkbox';
      cb.checked = (poiFilterMask & bitMask) !== 0;
      cb.addEventListener('change', () => {
        if (cb.checked) poiFilterMask |= bitMask;
        else poiFilterMask &= ~bitMask;
        Module._ds_set_poi_mask(poiFilterMask);
        saveSettings();
        map2d.draw();
      });
      const dot = document.createElement('span');
      dot.className = 'poi-dot';
      dot.style.background = dotBg;
      if (dotBorder) dot.style.border = `2px solid ${dotBorder}`;
      const txt = document.createElement('span');
      txt.textContent = `${icon} ${text}`;
      label.appendChild(cb);
      label.appendChild(dot);
      label.appendChild(txt);
      grid.appendChild(label);
    };

    // Dedicated Public Transit Stops category (only POI enabled by default in v0.6.4+)
    addChip(POI_MASK_TRANSIT, '#facc15', '#15803d', '🚏', t(STR.POI_TRANSIT));

    const ids = [
      STR.POI_FUEL, STR.POI_SHOP, STR.POI_SCHOOL, STR.POI_SPORTS,
      STR.POI_PARKING, STR.POI_HEALTH, STR.POI_FOOD, STR.POI_GOV, STR.POI_LANDMARK,
    ];
    for (let c = 0; c < 9; c++) {
      addChip(1 << c, POI_COLORS[c], '', POI_ICONS[c], t(ids[c]));
    }
  }

  function renderFavoritesList() {
    const list = $('fav-list');
    if (!list) return;
    list.innerHTML = '';
    if (favorites.length === 0) {
      const p = document.createElement('p');
      p.className = 'modal-text';
      p.textContent = '★';
      list.appendChild(p);
      return;
    }
    favorites.forEach((f, idx) => {
      const card = document.createElement('div');
      card.className = 'fav-card';
      const nameEl = document.createElement('div');
      nameEl.className = 'fav-name';
      nameEl.textContent = `★ ${f.name}`;
      const metaEl = document.createElement('div');
      metaEl.className = 'fav-meta';
      metaEl.textContent = `${f.sub || ''} (${f.lat.toFixed(4)}, ${f.lon.toFixed(4)})`;

      const acts = document.createElement('div');
      acts.className = 'fav-actions';

      const bTp = document.createElement('button');
      bTp.className = 'btn btn-primary btn-sm';
      bTp.textContent = t(STR.TELEPORT_HERE);
      bTp.addEventListener('click', () => {
        Module._ds_teleport_geo(f.lat, f.lon);
        if (currentScreen === 0 || mapPickFromStart) {
          pickedAddressLabel = f.name || '';
          updateStartAddressLabel();
          showStartToast(pickedAddressLabel || t(STR.LOCATION_SELECTED), 2000);
        }
        map2d.close();
      });

      const bRt = document.createElement('button');
      bRt.className = 'btn btn-secondary btn-sm';
      bRt.textContent = t(STR.ROUTE_HERE);
      bRt.addEventListener('click', () => {
        Module.ccall('ds_route_to', 'number', ['number', 'number', 'string'], [f.lat, f.lon, f.name]);
        map2d.focus(f.lat, f.lon, 15);
        map2d.draw();
      });

      const bRen = document.createElement('button');
      bRen.className = 'btn btn-ghost btn-sm';
      bRen.textContent = t(STR.RENAME);
      bRen.addEventListener('click', () => openFavPrompt(f.lat, f.lon, f.sub, f.name, idx));

      const bDel = document.createElement('button');
      bDel.className = 'btn btn-ghost btn-sm';
      bDel.textContent = t(STR.DELETE);
      bDel.addEventListener('click', () => {
        favorites.splice(idx, 1);
        saveFavorites();
        map2d.draw();
      });

      acts.append(bTp, bRt, bRen, bDel);
      card.append(nameEl, metaEl, acts);
      list.appendChild(card);
    });
  }

  // Favorite naming modal
  let pendingFavTarget = null;
  let favEnterArmed = false;
  function openFavPrompt(lat, lon, sub, defaultName = '', editIdx = -1) {
    pendingFavTarget = { lat, lon, sub: sub || '', editIdx };
    favEnterArmed = false;
    const inp = $('inp-fav-name');
    inp.value = defaultName;
    $('modal-fav-name').classList.remove('hidden');
    setTimeout(() => { inp.focus(); inp.select(); }, 35);
  }

  function showScreen(screenId) {
    if (!ready) return;
    const target = screenId === 2 ? 2 : 0;
    currentScreen = target;
    Module._ds_set_screen(target);
    $('screen-start').classList.toggle('hidden', target !== 0);
    $('hud-root').classList.toggle('hidden', target !== 2);
    if (target === 2) {
      closeStartPopovers();
      requestAnimationFrame(() => minimapCtrl.sync());
    } else {
      keys.clear();
      keyClutchVal = 0.0;
      touch.steerVal = 0.0;
      touch.steerDragging = false;
      touch.clutchVal = 0.0;
      touch.hudClutchVal = 0.0;
      touch.hudClutchDragging = false;
      touch.horn = false;
      resetAnalogPedalVisuals();
      renderHudClutchVisual(0.0);
      renderSteerSliderThumb();
      Module._ds_input_analog_v2(0, 0, 0, 0, 0);
      const m = $('hud-more-menu');
      if (m) m.classList.add('hidden');
      const b = $('btn-hud-more');
      if (b) b.setAttribute('aria-expanded', 'false');
      if (clickTeleportMode) {
        clickTeleportMode = false;
        const tpBtn = $('btn-hud-tp-mode');
        if (tpBtn) tpBtn.classList.remove('active');
        $('canvas').classList.remove('tp-cursor');
      }
      updateStartAddressLabel();
    }
  }

  function requestInitialGps() {
    const isMobile = window.matchMedia('(pointer: coarse)').matches ||
      /Android|iPhone|iPad|iPod|Mobile/i.test(navigator.userAgent);
    if (isMobile && navigator.geolocation) {
      navigator.geolocation.getCurrentPosition(
        (pos) => Module._ds_on_gps_position(pos.coords.latitude, pos.coords.longitude),
        () => Module._ds_on_gps_fallback(),
        { enableHighAccuracy: true, timeout: 7000, maximumAge: 15000 }
      );
    } else {
      Module._ds_on_gps_fallback();
    }
  }

  function syncRenderPaused() {
    if (!ready || !Module._ds_set_render_paused) return;
    const anyModal = map2d.openFlag ||
      !$('modal-settings').classList.contains('hidden') ||
      !$('modal-stvo').classList.contains('hidden') ||
      !$('modal-theory').classList.contains('hidden') ||
      !$('modal-tours').classList.contains('hidden') ||
      !$('modal-fav-routes').classList.contains('hidden') ||
      !$('modal-changelog').classList.contains('hidden');
    Module._ds_set_render_paused(anyModal ? 1 : 0);
  }

  function setupBackButtonGuard() {
    try {
      history.pushState({ dsGuard: true }, '', window.location.href);
      window.addEventListener('popstate', () => {
        history.pushState({ dsGuard: true }, '', window.location.href);
        if (isAnyStartPopoverOpen()) {
          closeStartPopovers();
        } else if (!$('modal-fav-name').classList.contains('hidden')) {
          $('modal-fav-name').classList.add('hidden');
        } else if (!$('modal-map').classList.contains('hidden')) {
          map2d.close();
        } else if (!$('modal-tours').classList.contains('hidden')) {
          closeToursModal();
        } else if (!$('modal-fav-routes').classList.contains('hidden')) {
          closeFavRoutesModal();
        } else if (!$('modal-theory').classList.contains('hidden')) {
          closeTheoryModal();
        } else if (!$('modal-stvo').classList.contains('hidden')) {
          closeStvoModal();
        } else if (!$('modal-changelog').classList.contains('hidden')) {
          $('modal-changelog').classList.add('hidden');
          syncRenderPaused();
        } else if (!$('modal-settings').classList.contains('hidden')) {
          $('modal-settings').classList.add('hidden');
          syncRenderPaused();
        } else {
          $('modal-exit').classList.remove('hidden');
        }
      });
    } catch (_) {}
  }

  // Interactive Fullscreen 2D Slippy Map (pan/zoom, OSM/DOP20 tiles, trail, A->B route, POIs, Favorites, click pin)
  const map2d = {
    openFlag: false,
    centerLat: 51.255815,
    centerLon: 9.413452,
    zoom: 14,
    dragging: false,
    moved: false,
    lastX: 0,
    lastY: 0,
    pin: null,
    tileCache: new Map(),

    llToWorldPx(lat, lon, z) {
      const scale = 256 * Math.pow(2, z);
      const x = ((lon + 180) / 360) * scale;
      const sinLat = Math.sin(lat * Math.PI / 180);
      const y = (0.5 - Math.log((1 + sinLat) / (1 - sinLat)) / (4 * Math.PI)) * scale;
      return { x, y };
    },
    worldPxToLl(wx, wy, z) {
      const scale = 256 * Math.pow(2, z);
      const lon = (wx / scale) * 360 - 180;
      const n = Math.PI - (2 * Math.PI * wy) / scale;
      const lat = (180 / Math.PI) * Math.atan(0.5 * (Math.exp(n) - Math.exp(-n)));
      return { lat, lon };
    },
    llToScreen(lat, lon, w, h) {
      const c = this.llToWorldPx(this.centerLat, this.centerLon, this.zoom);
      const p = this.llToWorldPx(lat, lon, this.zoom);
      return { x: w * 0.5 + (p.x - c.x), y: h * 0.5 + (p.y - c.y) };
    },
    screenToLl(sx, sy, w, h) {
      const c = this.llToWorldPx(this.centerLat, this.centerLon, this.zoom);
      return this.worldPxToLl(c.x + (sx - w * 0.5), c.y + (sy - h * 0.5), this.zoom);
    },
    tileUrl(z, tx, ty) {
      if (satelliteEnabled) {
        return `https://server.arcgisonline.com/ArcGIS/rest/services/World_Imagery/MapServer/tile/${z}/${ty}/${tx}`;
      }
      return `https://tile.openstreetmap.org/${z}/${tx}/${ty}.png`;
    },
    getTile(z, tx, ty) {
      const key = `${satelliteEnabled ? 'sat' : 'osm'}:${z}/${tx}/${ty}`;
      let img = this.tileCache.get(key);
      if (!img) {
        img = new Image();
        img.crossOrigin = 'anonymous';
        img.onload = () => { if (this.openFlag) this.draw(); };
        img.src = this.tileUrl(z, tx, ty);
        if (this.tileCache.size > 180) this.tileCache.clear();
        this.tileCache.set(key, img);
      }
      return img;
    },
    open() {
      this.openFlag = true;
      syncRenderPaused();
      if (latestHud) {
        this.centerLat = latestHud.lat;
        this.centerLon = latestHud.lon;
      }
      $('chk-map-sat').checked = satelliteEnabled;
      $('btn-pin-tp').textContent = mapPickFromStart ? t(STR.LOCATION_SELECTED) : t(STR.TELEPORT_HERE);
      $('btn-pin-route').classList.toggle('hidden', mapPickFromStart);
      $('modal-map').classList.remove('hidden');
      this.resizeAndDraw();
    },
    close() {
      this.openFlag = false;
      mapPickFromStart = false;
      $('btn-pin-tp').textContent = t(STR.TELEPORT_HERE);
      $('btn-pin-route').classList.remove('hidden');
      $('modal-map').classList.add('hidden');
      $('map-search-results').classList.add('hidden');
      syncRenderPaused();
    },
    focus(lat, lon, zoom) {
      this.centerLat = lat;
      this.centerLon = lon;
      if (zoom) this.zoom = zoom;
      this.draw();
    },
    setPin(lat, lon, title, sub) {
      this.pin = { lat, lon, title: title || `${lat.toFixed(5)}, ${lon.toFixed(5)}`, sub: sub || `${lat.toFixed(5)}, ${lon.toFixed(5)}` };
      $('pin-title').textContent = this.pin.title;
      $('pin-sub').textContent = this.pin.sub;
      $('map-pin-card').classList.remove('hidden');
      this.draw();
    },
    resizeAndDraw() {
      const cv = $('map-canvas');
      if (!cv) return;
      const rect = cv.getBoundingClientRect();
      const dpr = Math.min(window.devicePixelRatio || 1, 2);
      cv.width = Math.max(100, Math.floor(rect.width * dpr));
      cv.height = Math.max(100, Math.floor(rect.height * dpr));
      this.draw();
    },
    draw() {
      if (!this.openFlag) return;
      const cv = $('map-canvas');
      const ctx = cv.getContext('2d');
      const dpr = Math.min(window.devicePixelRatio || 1, 2);
      const w = cv.width / dpr;
      const h = cv.height / dpr;
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
      ctx.fillStyle = '#e8eef4';
      ctx.fillRect(0, 0, w, h);

      // 1. Base map tiles (OSM or Satellite)
      const zInt = Math.max(11, Math.min(18, Math.round(this.zoom)));
      const scaleRatio = Math.pow(2, this.zoom - zInt);
      const tilePx = 256 * scaleRatio;
      const cWorld = this.llToWorldPx(this.centerLat, this.centerLon, zInt);
      const minTx = Math.floor((cWorld.x - (w * 0.5) / scaleRatio) / 256);
      const maxTx = Math.floor((cWorld.x + (w * 0.5) / scaleRatio) / 256);
      const minTy = Math.floor((cWorld.y - (h * 0.5) / scaleRatio) / 256);
      const maxTy = Math.floor((cWorld.y + (h * 0.5) / scaleRatio) / 256);

      for (let ty = minTy; ty <= maxTy; ty++) {
        for (let tx = minTx; tx <= maxTx; tx++) {
          const sx = w * 0.5 + (tx * 256 - cWorld.x) * scaleRatio;
          const sy = h * 0.5 + (ty * 256 - cWorld.y) * scaleRatio;
          const img = this.getTile(zInt, tx, ty);
          if (img.complete && img.naturalWidth > 0) {
            ctx.drawImage(img, sx, sy, tilePx + 0.6, tilePx + 0.6);
          } else {
            ctx.strokeStyle = '#cbd5e1';
            ctx.strokeRect(sx, sy, tilePx, tilePx);
          }
        }
      }

      // 2. Driven route trail from C23 (emerald line)
      if (ready) {
        try {
          const trail = JSON.parse(Module.ccall('ds_get_trail_json', 'string', [], []));
          if (trail.length >= 2) {
            ctx.beginPath();
            trail.forEach((pt, idx) => {
              const s = this.llToScreen(pt[0], pt[1], w, h);
              if (idx === 0) ctx.moveTo(s.x, s.y);
              else ctx.lineTo(s.x, s.y);
            });
            ctx.strokeStyle = '#10b981';
            ctx.lineWidth = 4;
            ctx.lineCap = 'round';
            ctx.lineJoin = 'round';
            ctx.stroke();
          }
        } catch (_) {}

        // 3. Active A->B route polyline from C23 (bright blue)
        try {
          const route = JSON.parse(Module.ccall('ds_get_route_json', 'string', [], []));
          if (route.length >= 2) {
            ctx.beginPath();
            route.forEach((pt, idx) => {
              const s = this.llToScreen(pt[0], pt[1], w, h);
              if (idx === 0) ctx.moveTo(s.x, s.y);
              else ctx.lineTo(s.x, s.y);
            });
            ctx.strokeStyle = '#ffffff';
            ctx.lineWidth = 8;
            ctx.lineCap = 'round';
            ctx.lineJoin = 'round';
            ctx.stroke();
            ctx.strokeStyle = '#1463ff';
            ctx.lineWidth = 5;
            ctx.stroke();
          }
        } catch (_) {}
      }

      // 4. Filtered OSM POIs from search_index.json
      if (searchIndex && searchIndex.pois && this.zoom >= 13) {
        const showLabels = this.zoom >= 15.2;
        ctx.font = '600 11px -apple-system, BlinkMacSystemFont, sans-serif';
        for (const p of searchIndex.pois) {
          if ((poiFilterMask & (1 << p.cat)) === 0) continue;
          const s = this.llToScreen(p.lat, p.lon, w, h);
          if (s.x < -12 || s.x > w + 12 || s.y < -12 || s.y > h + 12) continue;
          ctx.beginPath();
          ctx.arc(s.x, s.y, 5.5, 0, Math.PI * 2);
          ctx.fillStyle = POI_COLORS[p.cat] || '#1463ff';
          ctx.fill();
          ctx.lineWidth = 1.8;
          ctx.strokeStyle = '#ffffff';
          ctx.stroke();
          if (showLabels && p.name) {
            ctx.fillStyle = satelliteEnabled ? '#ffffff' : '#141c28';
            ctx.fillText(p.name, s.x + 8, s.y + 4);
          }
        }
      }

      // 5. User Favorites (gold stars)
      ctx.font = '700 12px -apple-system, BlinkMacSystemFont, sans-serif';
      for (const f of favorites) {
        const s = this.llToScreen(f.lat, f.lon, w, h);
        if (s.x < -20 || s.x > w + 20 || s.y < -20 || s.y > h + 20) continue;
        ctx.beginPath();
        ctx.arc(s.x, s.y, 9, 0, Math.PI * 2);
        ctx.fillStyle = '#f59e0b';
        ctx.fill();
        ctx.lineWidth = 2;
        ctx.strokeStyle = '#ffffff';
        ctx.stroke();
        ctx.fillStyle = '#ffffff';
        ctx.fillText('★', s.x - 5, s.y + 4);
        ctx.fillStyle = satelliteEnabled ? '#ffffff' : '#141c28';
        ctx.fillText(f.name, s.x + 12, s.y + 4);
      }

      // 6. Selected target pin
      if (this.pin) {
        const s = this.llToScreen(this.pin.lat, this.pin.lon, w, h);
        ctx.beginPath();
        ctx.arc(s.x, s.y, 8, 0, Math.PI * 2);
        ctx.fillStyle = '#d92d20';
        ctx.fill();
        ctx.lineWidth = 2.5;
        ctx.strokeStyle = '#ffffff';
        ctx.stroke();
      }

      // 6b. Live AI traffic vehicles from C23 engine
      if (ready && this.zoom >= 12.5) {
        try {
          const cars = JSON.parse(Module.ccall('ds_get_traffic_json', 'string', [], []));
          for (const c of cars) {
            const s = this.llToScreen(c[0], c[1], w, h);
            if (s.x < -14 || s.x > w + 14 || s.y < -14 || s.y > h + 14) continue;
            ctx.save();
            ctx.translate(s.x, s.y);
            ctx.rotate(-(c[2] || 0));
            ctx.fillStyle = '#ea580c';
            ctx.strokeStyle = '#ffffff';
            ctx.lineWidth = 1.6;
            ctx.beginPath();
            ctx.rect(-3.5, -5.5, 7, 11);
            ctx.fill();
            ctx.stroke();
            ctx.restore();
          }
        } catch (_) {}

        // 6c. Live RSA 21 Roadworks (Baustellen) & Public Transit (NVV Bus / KVG Tram)
        try {
          const env = JSON.parse(Module.ccall('ds_get_env_json', 'string', [], []));
          if (Array.isArray(env.roadworks)) {
            for (const rw of env.roadworks) {
              const s = this.llToScreen(rw[0], rw[1], w, h);
              if (s.x < -16 || s.x > w + 16 || s.y < -16 || s.y > h + 16) continue;
              ctx.save();
              ctx.translate(s.x, s.y);
              ctx.beginPath();
              ctx.moveTo(0, -10);
              ctx.lineTo(10, 8);
              ctx.lineTo(-10, 8);
              ctx.closePath();
              ctx.fillStyle = '#fef08a';
              ctx.fill();
              ctx.lineWidth = 2.4;
              ctx.strokeStyle = '#dc2626';
              ctx.stroke();
              ctx.fillStyle = '#111827';
              ctx.font = '800 9px -apple-system, BlinkMacSystemFont, sans-serif';
              ctx.textAlign = 'center';
              ctx.fillText('30', 0, 5);
              ctx.restore();
            }
          }
          if ((poiFilterMask & POI_MASK_TRANSIT) !== 0 && Array.isArray(env.pt_stops) && this.zoom >= 13.5) {
            ctx.textAlign = 'center';
            for (const st of env.pt_stops) {
              const s = this.llToScreen(st[0], st[1], w, h);
              if (s.x < -16 || s.x > w + 16 || s.y < -16 || s.y > h + 16) continue;
              ctx.beginPath();
              ctx.arc(s.x, s.y, 7, 0, Math.PI * 2);
              ctx.fillStyle = '#facc15';
              ctx.fill();
              ctx.lineWidth = 2;
              ctx.strokeStyle = '#15803d';
              ctx.stroke();
              ctx.fillStyle = '#14532d';
              ctx.font = '900 8px -apple-system, BlinkMacSystemFont, sans-serif';
              ctx.fillText('H', s.x, s.y + 3);
              if (this.zoom >= 15.6 && st[3]) {
                ctx.textAlign = 'left';
                ctx.font = '600 10px -apple-system, BlinkMacSystemFont, sans-serif';
                ctx.fillStyle = satelliteEnabled ? '#fef08a' : '#14532d';
                ctx.fillText(st[3], s.x + 10, s.y + 3);
                ctx.textAlign = 'center';
              }
            }
          }
          if (Array.isArray(env.transit)) {
            ctx.font = '700 10px -apple-system, BlinkMacSystemFont, sans-serif';
            ctx.textAlign = 'left';
            for (const tr of env.transit) {
              const s = this.llToScreen(tr[0], tr[1], w, h);
              if (s.x < -20 || s.x > w + 20 || s.y < -20 || s.y > h + 20) continue;
              const isTram = tr[3] === 1;
              const atStop = !!tr[5];
              ctx.save();
              ctx.translate(s.x, s.y);
              if (atStop) {
                ctx.beginPath();
                ctx.arc(0, 0, 12, 0, Math.PI * 2);
                ctx.strokeStyle = '#f59e0b';
                ctx.lineWidth = 2.2;
                ctx.stroke();
              }
              ctx.rotate(-(tr[2] || 0));
              ctx.fillStyle = isTram ? '#eab308' : '#0284c7';
              ctx.strokeStyle = '#ffffff';
              ctx.lineWidth = 1.8;
              ctx.beginPath();
              ctx.rect(-4.5, isTram ? -10 : -8, 9, isTram ? 20 : 16);
              ctx.fill();
              ctx.stroke();
              ctx.restore();
              if (this.zoom >= 13.5) {
                const ref = tr[6] || '';
                const dest = tr[7] || '';
                const badge = ref ? (dest ? `${ref} → ${dest}` : (tr[4] || ref)) : (tr[4] || '');
                if (badge) {
                  ctx.fillStyle = satelliteEnabled ? '#fef08a' : '#0f172a';
                  ctx.fillText(badge, s.x + 11, s.y + 4);
                }
              }
            }
          }
        } catch (_) {}
      }

      // 7. Live Player vehicle arrow
      if (latestHud) {
        const s = this.llToScreen(latestHud.lat, latestHud.lon, w, h);
        ctx.save();
        ctx.translate(s.x, s.y);
        // yaw=0 is North (-Y on 2D map), +yaw turns left (CCW)
        ctx.rotate(-(latestHud.yaw || 0));
        ctx.beginPath();
        ctx.moveTo(0, -13);
        ctx.lineTo(-9, 10);
        ctx.lineTo(0, 5);
        ctx.lineTo(9, 10);
        ctx.closePath();
        ctx.fillStyle = '#1463ff';
        ctx.fill();
        ctx.lineWidth = 2.5;
        ctx.strokeStyle = '#ffffff';
        ctx.stroke();
        ctx.restore();
      }
    },
  };

  // Unified Google-Maps-style Search (Country -> PLZ -> City -> Street -> House # & POIs & Favorites)
  // shared by both the 2D Map Modal and the Start Screen Address Dropdown!
  let searchMatches = [];
  let searchActiveIdx = -1;
  let startSearchMatches = [];
  let startSearchActiveIdx = -1;

  function querySearchMatches(query, maxTotal = 30) {
    const q = (query || '').trim().toLowerCase();
    const out = [];
    if (!q || q.length < 2) return out;

    const tokens = q.split(/\s+/).filter(Boolean);
    const matchesAll = (hay) => tokens.every((tk) => hay.includes(tk));

    // 1. User Favorites first
    for (const f of favorites) {
      if (out.length >= maxTotal) break;
      const hay = `${f.name} ${f.sub || ''}`.toLowerCase();
      if (matchesAll(hay)) {
        out.push({ title: `★ ${f.name}`, sub: f.sub || t(STR.FAVORITES), lat: f.lat, lon: f.lon, zoom: 16 });
      }
    }

    if (searchIndex) {
      // 2. Categorized POIs
      for (const p of (searchIndex.pois || [])) {
        if (out.length >= Math.min(16, maxTotal)) break;
        const plz = p.postcode || p.p || '';
        const hay = `${p.name || ''} ${p.city || ''} ${plz}`.toLowerCase();
        if (matchesAll(hay)) {
          out.push({
            title: `${POI_ICONS[p.cat] || '📍'} ${p.name}`,
            sub: `${plz} ${p.city || 'Baunatal/Kassel'}`.trim(),
            lat: p.lat, lon: p.lon, zoom: 16,
          });
        }
      }
      // 3. Exact Addresses (Country -> PLZ -> City -> Street -> House Number)
      for (const a of (searchIndex.addresses || [])) {
        if (out.length >= Math.min(24, maxTotal)) break;
        const st = a.s || a.street || '';
        const nr = a.n || a.hnr || '';
        const plz = a.p || a.plz || '';
        const cc = a.c || 'DE';
        const hay = `${st} ${nr} ${plz} ${a.city || ''} ${cc}`.toLowerCase();
        if (matchesAll(hay)) {
          out.push({
            title: `${st} ${nr}`.trim(),
            sub: `${plz} ${a.city || ''}, ${cc}`.trim(),
            lat: a.lat, lon: a.lon, zoom: 17,
          });
        }
      }
      // 4. Streets
      for (const s of (searchIndex.streets || [])) {
        if (out.length >= maxTotal) break;
        const st = s.s || s.name || '';
        const plz = s.p || s.plz || '';
        const cc = s.c || 'DE';
        const hay = `${st} ${s.city || ''} ${plz} ${cc}`.toLowerCase();
        if (matchesAll(hay)) {
          out.push({
            title: st,
            sub: `${plz} ${s.city || 'Hesse'}, ${cc}`.trim(),
            lat: s.lat, lon: s.lon, zoom: 15.5,
          });
        }
      }
    }
    return out;
  }

  function runSearch(query) {
    const dd = $('map-search-results');
    searchMatches = querySearchMatches(query, 30);
    searchActiveIdx = -1;
    if (searchMatches.length === 0) {
      dd.classList.add('hidden');
      dd.innerHTML = '';
      return;
    }

    dd.innerHTML = '';
    searchMatches.forEach((m, idx) => {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'search-item';
      btn.setAttribute('role', 'option');
      const ttl = document.createElement('span');
      ttl.className = 'search-item-title';
      ttl.textContent = m.title;
      const sub = document.createElement('span');
      sub.className = 'search-item-sub';
      sub.textContent = m.sub;
      btn.append(ttl, sub);
      btn.addEventListener('mousedown', (e) => {
        e.preventDefault();
        selectSearchResult(idx);
      });
      dd.appendChild(btn);
    });
    dd.classList.remove('hidden');
  }

  function highlightSearchIdx(idx) {
    const dd = $('map-search-results');
    const items = dd.querySelectorAll('.search-item');
    if (items.length === 0) return;
    searchActiveIdx = ((idx % items.length) + items.length) % items.length;
    items.forEach((el, i) => {
      const act = i === searchActiveIdx;
      el.classList.toggle('active', act);
      el.setAttribute('aria-selected', act ? 'true' : 'false');
      if (act) el.scrollIntoView({ block: 'nearest' });
    });
  }

  function selectSearchResult(idx) {
    const m = searchMatches[idx];
    if (!m) return;
    $('inp-map-search').value = m.title.replace(/^[^\p{L}\p{N}]+/u, '');
    $('map-search-results').classList.add('hidden');
    map2d.focus(m.lat, m.lon, m.zoom || 16);
    map2d.setPin(m.lat, m.lon, m.title, m.sub);
  }

  function runStartSearch(query) {
    const dd = $('start-search-results');
    if (!dd) return;
    startSearchMatches = querySearchMatches(query, 18);
    startSearchActiveIdx = -1;
    if (startSearchMatches.length === 0) {
      dd.classList.add('hidden');
      dd.innerHTML = '';
      return;
    }
    dd.innerHTML = '';
    startSearchMatches.forEach((m, idx) => {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'start-search-item';
      btn.setAttribute('role', 'option');
      const ttl = document.createElement('span');
      ttl.className = 'start-search-item-title';
      ttl.textContent = m.title;
      const sub = document.createElement('span');
      sub.className = 'start-search-item-sub';
      sub.textContent = m.sub;
      btn.append(ttl, sub);
      btn.addEventListener('mousedown', (e) => {
        e.preventDefault();
      });
      btn.addEventListener('click', () => {
        selectStartSearchResult(idx);
      });
      dd.appendChild(btn);
    });
    dd.classList.remove('hidden');
  }

  function highlightStartSearchIdx(idx) {
    const dd = $('start-search-results');
    if (!dd) return;
    const items = dd.querySelectorAll('.start-search-item');
    if (items.length === 0) return;
    startSearchActiveIdx = ((idx % items.length) + items.length) % items.length;
    items.forEach((el, i) => {
      const act = i === startSearchActiveIdx;
      el.classList.toggle('active', act);
      el.setAttribute('aria-selected', act ? 'true' : 'false');
      if (act) el.scrollIntoView({ block: 'nearest' });
    });
  }

  function selectStartSearchResult(idx) {
    const m = startSearchMatches[idx];
    if (!m) return;
    const cleanTitle = m.title.replace(/^[^\p{L}\p{N}]+/u, '').trim();
    pickedAddressLabel = cleanTitle || m.title;
    Module._ds_teleport_geo(m.lat, m.lon);
    updateStartAddressLabel();
    const inp = $('inp-start-search');
    if (inp) inp.value = '';
    const dd = $('start-search-results');
    if (dd) { dd.classList.add('hidden'); dd.innerHTML = ''; }
    closeStartPopovers();
    showStartToast(pickedAddressLabel, 2100);
  }

  function teleportToSmartTraining(kind) {
    if (!searchIndex || !searchIndex.smart_teleports) return;
    const list = searchIndex.smart_teleports[kind];
    if (!list || list.length === 0) return;
    // Sort by distance to current player position, then cycle on repeated clicks!
    const curLat = latestHud ? latestHud.lat : 51.255815;
    const curLon = latestHud ? latestHud.lon : 9.413452;
    const sorted = list.slice().sort((a, b) => {
      const da = Math.hypot(a.lat - curLat, a.lon - curLon);
      const db = Math.hypot(b.lat - curLat, b.lon - curLon);
      return da - db;
    });
    const idx = (trainCursor[kind] || 0) % Math.min(sorted.length, 6);
    trainCursor[kind] = idx + 1;
    const target = sorted[idx];
    Module._ds_teleport_geo(target.lat, target.lon);
    if (currentScreen === 0 || mapPickFromStart) {
      pickedAddressLabel = target.name || '';
      updateStartAddressLabel();
    }
    map2d.close();
  }

  // Poll Web Gamepad API (steering wheels + standard controllers)
  let gamepadNotified = false;
  function pollGamepad() {
    if (!navigator.getGamepads) return null;
    const pads = navigator.getGamepads();
    for (const gp of pads) {
      if (!gp || !gp.connected) continue;
      if (!gamepadNotified) {
        gamepadNotified = true;
        const n = $('hud-notice');
        if (n) {
          n.textContent = `${t(STR.GAMEPAD_CONNECTED)}: ${gp.id.slice(0, 32)}`;
          n.classList.remove('hidden');
          setTimeout(() => n.classList.add('hidden'), 2000);
        }
      }
      const dz = (v) => (Math.abs(v) < 0.12 ? 0.0 : v);
      const steer = -dz(gp.axes[0] || 0);
      let throttle = gp.buttons[7] ? gp.buttons[7].value : 0;
      let brake = gp.buttons[6] ? gp.buttons[6].value : 0;
      const clutch = gp.buttons[4] && gp.buttons[4].pressed ? 1.0 : 0.0;
      const horn = gp.buttons[10] && gp.buttons[10].pressed ? 1 : 0;

      // Edge-triggered button actions
      const edge = (idx) => {
        const p = !!(gp.buttons[idx] && gp.buttons[idx].pressed);
        const key = `b${idx}`;
        const was = prevGpBtns.has(key);
        if (p) prevGpBtns.add(key); else prevGpBtns.delete(key);
        return p && !was;
      };
      if (edge(0)) Module._ds_action_handbrake();
      if (edge(3)) { Module._ds_action_cycle_camera(); saveSettings(); }
      if (edge(5)) Module._ds_action_shift_up();
      if (edge(2)) Module._ds_action_shift_down();
      if (edge(1)) Module._ds_action_restart_engine();
      if (edge(14)) Module._ds_action_blinker_left();
      if (edge(15)) Module._ds_action_blinker_right();

      return { throttle, brake, clutch, steer, horn };
    }
    return null;
  }

  function pushAnalogInput() {
    if (!ready || currentScreen !== 2) return;
    if (latestHud && latestHud.photo) {
      let fwd = 0, right = 0, up = 0;
      if (keys.has('KeyW') || keys.has('ArrowUp')) fwd += 1;
      if (keys.has('KeyS') || keys.has('ArrowDown')) fwd -= 1;
      if (keys.has('KeyD') || keys.has('ArrowRight')) right += 1;
      if (keys.has('KeyA') || keys.has('ArrowLeft')) right -= 1;
      if (keys.has('KeyE') || keys.has('Space')) up += 1;
      if (keys.has('KeyQ') || keys.has('ControlLeft')) up -= 1;
      const fast = keys.has('ShiftLeft') || keys.has('ShiftRight') ? 1 : 0;
      Module._ds_photo_move(fwd, right, up, fast);
      return;
    }

    const gp = pollGamepad();
    let throttle = (keys.has('KeyW') || keys.has('ArrowUp')) ? 1.0 : touch.gasVal;
    let brake = (keys.has('KeyS') || keys.has('ArrowDown')) ? 1.0 : touch.brakeVal;
    const kbClutch = (keys.has('ShiftLeft') || keys.has('ShiftRight')) ? Math.max(keyClutchVal, 0.35) : keyClutchVal;
    let clutch = Math.max(kbClutch, touch.clutchVal, touch.hudClutchVal);
    let keySteer = 0.0;
    if (keys.has('KeyA') || keys.has('ArrowLeft')) keySteer += 1.0;
    if (keys.has('KeyD') || keys.has('ArrowRight')) keySteer -= 1.0;
    let steer = Math.abs(keySteer) > 0.01 ? keySteer : touch.steerVal;
    let horn = (keys.has('KeyH') || touch.horn) ? 1 : 0;

    if (gp) {
      if (gp.throttle > throttle) throttle = gp.throttle;
      if (gp.brake > brake) brake = gp.brake;
      if (gp.clutch > clutch) clutch = gp.clutch;
      if (Math.abs(gp.steer) > Math.abs(steer)) steer = gp.steer;
      if (gp.horn) horn = 1;
    }
    Module._ds_input_analog_v2(throttle, brake, clutch, steer, horn);
  }

  function renderHudClutchVisual(val) {
    const slider = $('hud-clutch-slider');
    const fill = $('hud-clutch-fill');
    const pctEl = $('hud-clutch-pct');
    if (!slider || !fill || !pctEl) return;
    const clamped = Math.max(0.0, Math.min(1.0, Number.isFinite(val) ? val : 0.0));
    const pct = Math.round(clamped * 100);
    fill.style.width = `${pct}%`;
    pctEl.textContent = pct > 1 ? `${pct}%` : 'Shift';
    slider.classList.toggle('pressed', pct > 22);
    slider.setAttribute('aria-valuenow', String(pct));
  }

  function bindHudClutchSlider() {
    const slider = $('hud-clutch-slider');
    if (!slider) return;
    let activePid = null;

    const updateFromClientX = (clientX) => {
      const rect = slider.getBoundingClientRect();
      const frac = Math.max(0.0, Math.min(1.0, (clientX - rect.left) / Math.max(24, rect.width)));
      touch.hudClutchVal = frac;
      renderHudClutchVisual(frac);
      pushAnalogInput();
    };

    const release = (e) => {
      if (activePid === null || (e.pointerId !== undefined && e.pointerId !== activePid)) return;
      activePid = null;
      touch.hudClutchDragging = false;
    };

    slider.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      e.stopPropagation();
      audio.ensure();
      if (activePid !== null) return;
      activePid = e.pointerId;
      touch.hudClutchDragging = true;
      try { slider.setPointerCapture(e.pointerId); } catch (_) {}
      updateFromClientX(e.clientX);
    });
    slider.addEventListener('pointermove', (e) => {
      if (activePid === null || e.pointerId !== activePid) return;
      e.preventDefault();
      updateFromClientX(e.clientX);
    });
    slider.addEventListener('pointerup', release);
    slider.addEventListener('pointercancel', release);
    slider.addEventListener('lostpointercapture', release);
  }

  // Visual update helper for the compact vertical yellow steering bar.
  // Note: C23 steer > 0 turns LEFT, steer < 0 turns RIGHT, so visual offset = -steerVal.
  function renderSteerSliderThumb() {
    const track = $('touch-steer-track');
    const thumb = $('touch-steer-thumb');
    if (!track || !thumb) return;
    const trackW = track.clientWidth || 136;
    const thumbW = thumb.offsetWidth || 14;
    const maxTravel = Math.max(18, (trackW - thumbW) * 0.5 - 8);
    const normX = Math.max(-1, Math.min(1, -touch.steerVal));
    const px = normX * maxTravel;
    thumb.style.transform = `translateX(${px.toFixed(1)}px)`;
    track.setAttribute('aria-valuenow', String(Math.round(normX * 100)));
  }

  function bindTouchSteerSlider() {
    const track = $('touch-steer-track');
    const thumb = $('touch-steer-thumb');
    if (!track || !thumb) return;
    let activePid = null;

    const updateFromClientX = (clientX) => {
      const rect = track.getBoundingClientRect();
      const thumbW = thumb.offsetWidth || 14;
      const maxTravel = Math.max(18, (rect.width - thumbW) * 0.5 - 8);
      const centerX = rect.left + rect.width * 0.5;
      const normX = Math.max(-1, Math.min(1, (clientX - centerX) / maxTravel));
      // Drag left (normX < 0) -> steer left (+1); drag right (normX > 0) -> steer right (-1)
      touch.steerVal = -normX;
      renderSteerSliderThumb();
      pushAnalogInput();
    };

    const release = (e) => {
      if (activePid === null || e.pointerId !== activePid) return;
      activePid = null;
      touch.steerDragging = false;
      track.classList.remove('dragging');
    };

    track.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      e.stopPropagation();
      audio.ensure();
      if (activePid !== null) return;
      activePid = e.pointerId;
      touch.steerDragging = true;
      track.classList.add('dragging');
      try { track.setPointerCapture(e.pointerId); } catch (_) {}
      updateFromClientX(e.clientX);
    });
    track.addEventListener('pointermove', (e) => {
      if (activePid === null || e.pointerId !== activePid) return;
      e.preventDefault();
      updateFromClientX(e.clientX);
    });
    track.addEventListener('pointerup', release);
    track.addEventListener('pointercancel', release);
    track.addEventListener('lostpointercapture', release);
    window.addEventListener('resize', renderSteerSliderThumb);
    renderSteerSliderThumb();
  }

  // Proportional analog touch pedal (supports PointerEvent.pressure + Touch.force + vertical slide fallback)
  function bindTouchAnalogPedal(el, field) {
    if (!el) return;
    const fillEl = el.querySelector('.pedal-fill');
    const pctEl = el.querySelector('.pedal-pct');
    let activePid = null;
    let startY = 0;
    let startFrac = 0.5;
    let firstPressure = 0.5;
    let dynamicPressure = false;
    let latestTouchForce = 0.0;

    const applyVisual = (val) => {
      const clamped = Math.max(0.0, Math.min(1.0, val));
      touch[field] = clamped;
      el.classList.toggle('pressed', clamped > 0.01);
      const pct = Math.round(clamped * 100);
      if (fillEl) fillEl.style.height = `${pct}%`;
      if (pctEl) pctEl.textContent = clamped > 0.01 ? `${pct}%` : '';
      pushAnalogInput();
    };

    const computeLevel = (clientY, pressure, pointerType) => {
      const rect = el.getBoundingClientRect();
      const h = Math.max(36, rect.height);
      const dy = startY - clientY; // positive when sliding finger up/forward
      const slideVal = Math.max(0.14, Math.min(1.0, startFrac + (dy / (h * 0.85)) * 0.86));

      // Detect real analog pressure sensor vs dummy fixed values (0.0 / 0.5 / 1.0)
      let pRaw = 0.0;
      if (latestTouchForce > 0.02 && Math.abs(latestTouchForce - 1.0) > 0.02 && Math.abs(latestTouchForce - 0.5) > 0.03) {
        pRaw = latestTouchForce;
        dynamicPressure = true;
      } else if (pointerType !== 'mouse' && typeof pressure === 'number' && pressure > 0.01) {
        if (Math.abs(pressure - 0.5) > 0.04 && pressure < 0.995) {
          dynamicPressure = true;
        } else if (Math.abs(pressure - firstPressure) > 0.03) {
          dynamicPressure = true;
        }
        if (dynamicPressure) pRaw = pressure;
      }

      if (dynamicPressure && pRaw > 0.01) {
        const pVal = Math.max(0.14, Math.min(1.0, Math.pow(pRaw, 0.85)));
        return Math.abs(dy) > 10 ? Math.max(pVal, slideVal) : pVal;
      }
      return slideVal;
    };

    // Observe iOS/Safari Touch.force alongside PointerEvent
    const onTouchForce = (e) => {
      if (e.targetTouches && e.targetTouches.length > 0) {
        const f = e.targetTouches[0].force;
        if (typeof f === 'number' && f > 0) latestTouchForce = f;
      }
    };
    el.addEventListener('touchstart', onTouchForce, { passive: true });
    el.addEventListener('touchmove', onTouchForce, { passive: true });

    el.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      e.stopPropagation();
      audio.ensure();
      if (activePid !== null) return;
      activePid = e.pointerId;
      startY = e.clientY;
      firstPressure = typeof e.pressure === 'number' ? e.pressure : 0.5;
      dynamicPressure = false;
      latestTouchForce = 0.0;
      const rect = el.getBoundingClientRect();
      startFrac = Math.max(0.22, Math.min(0.95, (rect.bottom - e.clientY) / Math.max(36, rect.height)));
      try { el.setPointerCapture(e.pointerId); } catch (_) {}
      applyVisual(computeLevel(e.clientY, e.pressure, e.pointerType));
    });

    el.addEventListener('pointermove', (e) => {
      if (activePid === null || e.pointerId !== activePid) return;
      e.preventDefault();
      applyVisual(computeLevel(e.clientY, e.pressure, e.pointerType));
    });

    const release = (e) => {
      if (activePid === null || (e.pointerId !== undefined && e.pointerId !== activePid)) return;
      activePid = null;
      latestTouchForce = 0.0;
      dynamicPressure = false;
      applyVisual(0.0);
    };
    el.addEventListener('pointerup', release);
    el.addEventListener('pointercancel', release);
    el.addEventListener('lostpointercapture', release);
  }

  function resetAnalogPedalVisuals() {
    touch.gasVal = 0.0;
    touch.brakeVal = 0.0;
    touch.clutchVal = 0.0;
    ['touch-gas', 'touch-brake', 'touch-clutch'].forEach((id) => {
      const el = $(id);
      if (!el) return;
      el.classList.remove('pressed');
      const f = el.querySelector('.pedal-fill');
      const p = el.querySelector('.pedal-pct');
      if (f) f.style.height = '0%';
      if (p) p.textContent = '';
    });
  }

  function bindTouchHold(el, field) {
    if (!el) return;
    let activePid = null;
    const set = (on) => {
      audio.ensure();
      touch[field] = on;
      el.classList.toggle('pressed', on);
      pushAnalogInput();
    };
    el.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      e.stopPropagation();
      activePid = e.pointerId;
      try { el.setPointerCapture(e.pointerId); } catch (_) {}
      set(true);
    });
    const end = (e) => {
      if (activePid !== null && e.pointerId !== undefined && e.pointerId !== activePid) return;
      activePid = null;
      set(false);
    };
    el.addEventListener('pointerup', end);
    el.addEventListener('pointercancel', end);
    el.addEventListener('lostpointercapture', end);
  }

  // Circular draggable minimap controller with localStorage persistence & UI overlap protection
  const minimapCtrl = {
    x: 0,
    y: 56,
    size: 148,
    rx: null,
    ry: null,
    getSize() {
      const vw = window.innerWidth || 1280;
      const vh = window.innerHeight || 720;
      const isCoarse = window.matchMedia && window.matchMedia('(pointer: coarse)').matches;
      if (vh <= 500 && (vw <= 960 || isCoarse)) return 104;
      if (vw < 640) return 108;
      return 148;
    },
    getForbiddenRects() {
      const ids = [
        'hud-top-signs', 'btn-hud-more', 'touch-steer-track',
        'touch-clutch', 'touch-brake', 'touch-gas', 'hud-cluster',
        'hud-route-card', 'hud-maneuver-card',
      ];
      const pad = 6;
      const out = [];
      for (const id of ids) {
        const el = $(id);
        if (!el) continue;
        const st = window.getComputedStyle(el);
        if (st.display === 'none' || st.visibility === 'hidden') continue;
        const r = el.getBoundingClientRect();
        if (r.width < 2 || r.height < 2) continue;
        out.push({
          l: r.left - pad,
          t: r.top - pad,
          r: r.right + pad,
          b: r.bottom + pad,
        });
      }
      return out;
    },
    circleOverlapsRect(cx, cy, rad, rect) {
      const nx = Math.max(rect.l, Math.min(cx, rect.r));
      const ny = Math.max(rect.t, Math.min(cy, rect.b));
      const dx = cx - nx;
      const dy = cy - ny;
      return (dx * dx + dy * dy) < (rad * rad - 0.5);
    },
    clampPos(rawX, rawY, size) {
      const vw = window.innerWidth || 1280;
      const vh = window.innerHeight || 720;
      const edge = 8;
      const maxX = Math.max(edge, vw - size - edge);
      const maxY = Math.max(edge, vh - size - edge);
      let x = Math.max(edge, Math.min(maxX, rawX));
      let y = Math.max(edge, Math.min(maxY, rawY));
      const rad = size * 0.5;
      const rects = this.getForbiddenRects();

      // Iteratively push circular minimap outside any overlapping HUD or touch control region
      for (let iter = 0; iter < 8; iter++) {
        let hitAny = false;
        for (const rc of rects) {
          const cx = x + rad;
          const cy = y + rad;
          if (!this.circleOverlapsRect(cx, cy, rad, rc)) continue;
          hitAny = true;
          const candidates = [
            { x: rc.l - size, y },
            { x: rc.r, y },
            { x, y: rc.t - size },
            { x, y: rc.b },
          ].filter((c) => c.x >= edge && c.x <= maxX && c.y >= edge && c.y <= maxY);
          if (candidates.length > 0) {
            candidates.sort((a, b) => Math.hypot(a.x - x, a.y - y) - Math.hypot(b.x - x, b.y - y));
            x = candidates[0].x;
            y = candidates[0].y;
          }
        }
        if (!hitAny) break;
      }

      // If still overlapping after local pushes (tight landscape corner), find nearest completely clear spot
      const stillHits = (px, py) => rects.some((rc) => this.circleOverlapsRect(px + rad, py + rad, rad, rc));
      if (stillHits(x, y)) {
        let bestX = x;
        let bestY = y;
        let bestD = Infinity;
        const step = 16;
        for (let gy = edge; gy <= maxY; gy += step) {
          for (let gx = edge; gx <= maxX; gx += step) {
            if (stillHits(gx, gy)) continue;
            const d = Math.hypot(gx - rawX, gy - rawY);
            if (d < bestD) {
              bestD = d;
              bestX = gx;
              bestY = gy;
            }
          }
        }
        if (bestD < Infinity) {
          x = bestX;
          y = bestY;
        }
      }
      return { x: Math.round(x), y: Math.round(y) };
    },
    apply(rawX, rawY, persist) {
      const el = $('btn-minimap-hit');
      if (!el) return;
      const size = this.getSize();
      const clamped = this.clampPos(rawX, rawY, size);
      this.x = clamped.x;
      this.y = clamped.y;
      this.size = size;
      el.style.left = `${this.x}px`;
      el.style.top = `${this.y}px`;
      el.style.width = `${size}px`;
      el.style.height = `${size}px`;
      if (ready && Module._ds_set_minimap_rect) {
        Module._ds_set_minimap_rect(this.x, this.y, size);
      }
      if (persist) {
        const vw = window.innerWidth || 1280;
        const vh = window.innerHeight || 720;
        const spanX = Math.max(1, vw - size - 16);
        const spanY = Math.max(1, vh - size - 16);
        this.rx = Math.max(0, Math.min(1, (this.x - 8) / spanX));
        this.ry = Math.max(0, Math.min(1, (this.y - 8) / spanY));
        try {
          localStorage.setItem(MINIMAP_POS_KEY, JSON.stringify({ rx: this.rx, ry: this.ry }));
        } catch (_) {}
      }
    },
    sync() {
      const vw = window.innerWidth || 1280;
      const vh = window.innerHeight || 720;
      const size = this.getSize();
      if (this.rx === null || this.ry === null) {
        try {
          const raw = localStorage.getItem(MINIMAP_POS_KEY);
          if (raw) {
            const p = JSON.parse(raw);
            if (typeof p.rx === 'number' && typeof p.ry === 'number') {
              this.rx = Math.max(0, Math.min(1, p.rx));
              this.ry = Math.max(0, Math.min(1, p.ry));
            }
          }
        } catch (_) {}
      }
      let targetX = vw - size - 12;
      let targetY = 56;
      if (this.rx !== null && this.ry !== null) {
        targetX = 8 + this.rx * Math.max(1, vw - size - 16);
        targetY = 8 + this.ry * Math.max(1, vh - size - 16);
      }
      this.apply(targetX, targetY, false);
    },
    init() {
      const el = $('btn-minimap-hit');
      if (!el) return;
      let pid = null;
      let startX = 0, startY = 0, origX = 0, origY = 0;
      let dragged = false;

      el.addEventListener('pointerdown', (e) => {
        if (e.button !== undefined && e.button !== 0 && e.pointerType === 'mouse') return;
        e.preventDefault();
        e.stopPropagation();
        pid = e.pointerId;
        startX = e.clientX;
        startY = e.clientY;
        origX = this.x;
        origY = this.y;
        dragged = false;
        try { el.setPointerCapture(e.pointerId); } catch (_) {}
      });

      el.addEventListener('pointermove', (e) => {
        if (pid === null || e.pointerId !== pid) return;
        const dx = e.clientX - startX;
        const dy = e.clientY - startY;
        if (!dragged && Math.hypot(dx, dy) > 6) {
          dragged = true;
          el.classList.add('dragging');
        }
        if (dragged) {
          e.preventDefault();
          this.apply(origX + dx, origY + dy, false);
        }
      });

      const finish = (e) => {
        if (pid === null || (e.pointerId !== undefined && e.pointerId !== pid)) return;
        pid = null;
        el.classList.remove('dragging');
        if (dragged) {
          this.apply(this.x, this.y, true);
        } else if (e.type === 'pointerup') {
          map2d.open();
        }
      };
      el.addEventListener('pointerup', finish);
      el.addEventListener('pointercancel', finish);

      const onResize = () => requestAnimationFrame(() => this.sync());
      window.addEventListener('resize', onResize);
      window.addEventListener('orientationchange', onResize);
      this.sync();
    },
  };

  function wireControlsAndUI() {
    const closeMoreMenu = () => {
      const menu = $('hud-more-menu');
      const btn = $('btn-hud-more');
      if (menu) menu.classList.add('hidden');
      if (btn) btn.setAttribute('aria-expanded', 'false');
    };
    const toggleMoreMenu = (e) => {
      if (e) e.stopPropagation();
      const menu = $('hud-more-menu');
      const btn = $('btn-hud-more');
      if (!menu || !btn) return;
      const open = menu.classList.contains('hidden');
      menu.classList.toggle('hidden', !open);
      btn.setAttribute('aria-expanded', open ? 'true' : 'false');
    };
    $('btn-hud-more').addEventListener('click', toggleMoreMenu);
    document.addEventListener('pointerdown', (e) => {
      const wrap = $('hud-more-wrap');
      const menu = $('hud-more-menu');
      if (menu && !menu.classList.contains('hidden') && wrap && !wrap.contains(e.target)) {
        closeMoreMenu();
      }
      if (isAnyStartPopoverOpen()) {
        const insideStartPop = ['start-addr-wrap', 'start-modes-wrap', 'start-veh-params-wrap']
          .some((id) => {
            const w = $(id);
            return w && w.contains(e.target);
          });
        if (!insideStartPop) closeStartPopovers();
      }
    });

    // Helper: check whether any blocking modal is open
    const isAnyModalOpen = () => (
      map2d.openFlag ||
      !$('modal-settings').classList.contains('hidden') ||
      !$('modal-changelog').classList.contains('hidden') ||
      !$('modal-stvo').classList.contains('hidden') ||
      !$('modal-theory').classList.contains('hidden') ||
      !$('modal-tours').classList.contains('hidden') ||
      !$('modal-fav-routes').classList.contains('hidden') ||
      !$('modal-fav-name').classList.contains('hidden') ||
      !$('modal-exit').classList.contains('hidden')
    );

    // Start Screen horizontal swipe gesture (left/right switches main category AM-B-C-D-L)
    const startScreenEl = $('screen-start');
    if (startScreenEl) {
      let swipePid = null;
      let swipeX = 0;
      let swipeY = 0;
      let swipeT = 0;
      startScreenEl.addEventListener('pointerdown', (e) => {
        if (currentScreen !== 0 || isAnyModalOpen() || isAnyStartPopoverOpen()) return;
        if (e.pointerType === 'mouse' && e.button !== 0) return;
        if (e.target && e.target.closest('button, input, select, textarea, a, .start-popover')) return;
        swipePid = e.pointerId;
        swipeX = e.clientX;
        swipeY = e.clientY;
        swipeT = performance.now();
      });
      const finishSwipe = (e) => {
        if (swipePid === null || e.pointerId !== swipePid) return;
        swipePid = null;
        if (e.type !== 'pointerup' || currentScreen !== 0) return;
        const dx = e.clientX - swipeX;
        const dy = e.clientY - swipeY;
        const elapsed = performance.now() - swipeT;
        if (elapsed < 900 && Math.abs(dx) >= 48 && Math.abs(dx) > Math.abs(dy) * 1.35) {
          stepMainCategory(dx < 0 ? 1 : -1);
        }
      };
      startScreenEl.addEventListener('pointerup', finishSwipe);
      startScreenEl.addEventListener('pointercancel', finishSwipe);
    }

    // Keyboard controls (capture phase so Start Screen arrows, Esc, map M, and driving keys work reliably)
    document.addEventListener('keydown', (e) => {
      if (!ready) return;
      if (['INPUT', 'SELECT', 'TEXTAREA'].includes(document.activeElement?.tagName)) return;
      if (e.code === 'Escape' || e.key === 'Escape') {
        if (isAnyStartPopoverOpen()) { closeStartPopovers(); return; }
        if (!$('hud-more-menu').classList.contains('hidden')) { closeMoreMenu(); return; }
        if (!$('modal-fav-name').classList.contains('hidden')) { $('modal-fav-name').classList.add('hidden'); return; }
        if (map2d.openFlag) { map2d.close(); return; }
        if (!$('modal-tours').classList.contains('hidden')) { closeToursModal(); return; }
        if (!$('modal-fav-routes').classList.contains('hidden')) { closeFavRoutesModal(); return; }
        if (!$('modal-theory').classList.contains('hidden')) { closeTheoryModal(); return; }
        if (!$('modal-stvo').classList.contains('hidden')) { closeStvoModal(); return; }
        if (!$('modal-changelog').classList.contains('hidden')) { $('modal-changelog').classList.add('hidden'); syncRenderPaused(); return; }
        if (!$('modal-settings').classList.contains('hidden')) { $('modal-settings').classList.add('hidden'); syncRenderPaused(); return; }
        if (!$('panel-seat').classList.contains('hidden')) { $('panel-seat').classList.add('hidden'); return; }
        if (latestHud && latestHud.photo) { Module._ds_action_toggle_photo(); return; }
      }

      // Start Screen: ArrowLeft / ArrowRight cycle main vehicle categories AM — B — C — D — L
      if (currentScreen === 0) {
        if (!isAnyModalOpen() && !isAnyStartPopoverOpen()) {
          if (e.code === 'ArrowLeft' || e.key === 'ArrowLeft') {
            e.preventDefault();
            stepMainCategory(-1);
            return;
          }
          if (e.code === 'ArrowRight' || e.key === 'ArrowRight') {
            e.preventDefault();
            stepMainCategory(1);
            return;
          }
        }
        return;
      }

      const isMapKey = e.code === 'KeyM' || e.key === 'm' || e.key === 'M' || e.key === 'ь' || e.key === 'Ь';
      if (!e.repeat && isMapKey) {
        e.preventDefault();
        closeMoreMenu();
        if (map2d.openFlag) map2d.close();
        else if ((latestHud && latestHud.screen === 2) || !$('hud-root').classList.contains('hidden')) map2d.open();
        return;
      }
      try { audio.ensure(); } catch (_) {}
      if (!e.repeat) {
        if (map2d.openFlag) return;

        if (e.code === 'KeyF') { Module._ds_action_toggle_photo(); return; }
        if (e.code === 'KeyP' && Module._ds_autopilot_set_enabled) {
          const nextAp = !(latestHud && latestHud.ap_on);
          Module._ds_autopilot_set_enabled(nextAp ? 1 : 0);
          return;
        }
        if (e.code === 'F2') { e.preventDefault(); Module._ds_action_toggle_mirrors(); saveSettings(); return; }
        if (e.code === 'F4') { e.preventDefault(); toggleSeatPanel(); return; }

        if (latestHud && latestHud.photo) {
          keys.add(e.code);
          pushAnalogInput();
          return;
        }

        if (e.code === 'Space') { e.preventDefault(); Module._ds_action_handbrake(); }
        else if (e.code === 'KeyQ') Module._ds_action_blinker_left();
        else if (e.code === 'KeyE') Module._ds_action_blinker_right();
        else if (e.code === 'KeyX') Module._ds_action_hazard();
        else if (e.code === 'KeyL') Module._ds_action_low_beam();
        else if (e.code === 'KeyK') Module._ds_action_high_beam();
        else if (e.code === 'KeyT') Module._ds_action_cruise();
        else if (e.code === 'Equal' || e.code === 'BracketRight') Module._ds_action_cruise_adj(5.0);
        else if (e.code === 'Minus' || e.code === 'BracketLeft') Module._ds_action_cruise_adj(-5.0);
        else if (e.code === 'KeyC') { Module._ds_action_cycle_camera(); saveSettings(); }
        else if (e.code === 'KeyG') {
          Module._ds_action_cycle_weather();
          saveSettings();
          if (latestHud && latestHud.weather_mode === 3) fetchLiveWeather(true);
        }
        else if (e.code === 'KeyU' || e.code === 'KeyR' || e.code === 'PageUp') Module._ds_action_shift_up();
        else if (e.code === 'KeyJ' || e.code === 'KeyV' || e.code === 'PageDown') Module._ds_action_shift_down();
        else if (e.code === 'KeyI') Module._ds_action_restart_engine();
        else if (e.code === 'Digit0') Module._ds_action_set_gear(0);
        else if (e.code >= 'Digit1' && e.code <= 'Digit6') Module._ds_action_set_gear(parseInt(e.code.slice(5), 10));
        else if (e.code === 'Backquote') Module._ds_action_set_gear(-1);
        else if (e.code === 'KeyZ') Module._ds_cam_shoulder(-1);
        else if (e.code === 'KeyB') Module._ds_cam_shoulder(1);
      }
      if (['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Space'].includes(e.code)) {
        e.preventDefault();
      }
      keys.add(e.code);
      pushAnalogInput();
    }, true);

    window.addEventListener('keyup', (e) => {
      keys.delete(e.code);
      if (ready && currentScreen === 2 && (e.code === 'KeyZ' || e.code === 'KeyB')) {
        Module._ds_cam_shoulder(0);
      }
      pushAnalogInput();
    });

    window.addEventListener('blur', () => {
      keys.clear();
      keyClutchVal = 0.0;
      touch.steerVal = 0.0;
      touch.steerDragging = false;
      touch.clutchVal = 0.0;
      touch.hudClutchVal = 0.0;
      touch.hudClutchDragging = false;
      touch.horn = false;
      resetAnalogPedalVisuals();
      renderHudClutchVisual(0.0);
      renderSteerSliderThumb();
      if (ready) Module._ds_cam_shoulder(0);
      pushAnalogInput();
    });

    // 3D Canvas Free Look drag + Reset + 3D Click-to-Teleport (Shift+Click or TP pin mode)
    const cv3d = $('canvas');
    let lookDrag = false, lookMoved = false, lx = 0, ly = 0;
    cv3d.addEventListener('pointerdown', (e) => {
      if (!ready || !latestHud || latestHud.screen !== 2) return;
      if (e.button === 2) {
        Module._ds_cam_reset_look();
        return;
      }
      lookDrag = true;
      lookMoved = false;
      lx = e.clientX;
      ly = e.clientY;
    });
    window.addEventListener('pointermove', (e) => {
      if (!lookDrag || !ready) return;
      const dx = e.clientX - lx;
      const dy = e.clientY - ly;
      lx = e.clientX;
      ly = e.clientY;
      if (Math.abs(dx) > 2 || Math.abs(dy) > 2) lookMoved = true;
      Module._ds_cam_free_look(-dx * 0.0055, -dy * 0.0042);
    });
    window.addEventListener('pointerup', (e) => {
      if (!lookDrag) return;
      lookDrag = false;
      if (!lookMoved && ready && latestHud && latestHud.screen === 2 && (e.shiftKey || clickTeleportMode)) {
        const rect = cv3d.getBoundingClientRect();
        const ndcX = ((e.clientX - rect.left) / rect.width) * 2.0 - 1.0;
        const ndcY = 1.0 - ((e.clientY - rect.top) / rect.height) * 2.0;
        Module._ds_teleport_screen(ndcX, ndcY);
        if (clickTeleportMode) {
          clickTeleportMode = false;
          $('btn-hud-tp-mode').classList.remove('active');
          cv3d.classList.remove('tp-cursor');
        }
      }
    });
    cv3d.addEventListener('dblclick', () => { if (ready && currentScreen === 2) Module._ds_cam_reset_look(); });

    // Multi-touch compact yellow vertical steering strip, proportional analog pedals & manual clutch slider
    bindTouchSteerSlider();
    bindTouchAnalogPedal($('touch-gas'), 'gasVal');
    bindTouchAnalogPedal($('touch-brake'), 'brakeVal');
    bindTouchAnalogPedal($('touch-clutch'), 'clutchVal');
    bindHudClutchSlider();
    bindTouchHold($('act-horn'), 'horn');
    minimapCtrl.init();

    // Schulterblick hold chips
    const bindShoulder = (el, dir) => {
      if (!el) return;
      el.addEventListener('pointerdown', (e) => { e.preventDefault(); Module._ds_cam_shoulder(dir); });
      el.addEventListener('pointerup', () => Module._ds_cam_shoulder(0));
      el.addEventListener('pointercancel', () => Module._ds_cam_shoulder(0));
      el.addEventListener('pointerleave', () => Module._ds_cam_shoulder(0));
    };
    bindShoulder($('act-sh-l'), -1);
    bindShoulder($('act-sh-r'), 1);

    // Quick HUD action chips
    $('act-bl').addEventListener('click', () => { audio.ensure(); Module._ds_action_blinker_left(); });
    $('act-br').addEventListener('click', () => { audio.ensure(); Module._ds_action_blinker_right(); });
    $('act-haz').addEventListener('click', () => { audio.ensure(); Module._ds_action_hazard(); });
    $('act-low').addEventListener('click', () => { audio.ensure(); Module._ds_action_low_beam(); });
    $('act-high').addEventListener('click', () => { audio.ensure(); Module._ds_action_high_beam(); });
    $('act-cruise').addEventListener('click', () => { audio.ensure(); Module._ds_action_cruise(); });
    $('act-hb').addEventListener('click', () => { audio.ensure(); Module._ds_action_handbrake(); });
    $('act-cam').addEventListener('click', () => { audio.ensure(); Module._ds_action_cycle_camera(); saveSettings(); });
    $('act-gear-up').addEventListener('click', () => Module._ds_action_shift_up());
    $('act-gear-dn').addEventListener('click', () => Module._ds_action_shift_down());
    $('act-ignition').addEventListener('click', () => Module._ds_action_restart_engine());
    $('btn-restart-engine').addEventListener('click', () => Module._ds_action_restart_engine());

    // Start Screen controls: Fullscreen, Vehicle Parameters, Address dropdown, Game Modes & Yellow Play button
    $('btn-start-fullscreen').addEventListener('click', () => {
      toggleFullscreen();
    });
    document.addEventListener('fullscreenchange', syncFullscreenBtn);
    document.addEventListener('webkitfullscreenchange', syncFullscreenBtn);

    const toggleStartPopover = (popId, btnId, onOpen) => {
      const pop = $(popId);
      const btn = $(btnId);
      if (!pop || !btn) return;
      const willOpen = pop.classList.contains('hidden');
      closeStartPopovers(willOpen ? popId : '');
      pop.classList.toggle('hidden', !willOpen);
      btn.classList.toggle('active', willOpen);
      btn.setAttribute('aria-expanded', willOpen ? 'true' : 'false');
      if (willOpen && typeof onOpen === 'function') onOpen();
    };

    $('btn-veh-params').addEventListener('click', (e) => {
      e.stopPropagation();
      audio.ensure();
      toggleStartPopover('popover-veh-params', 'btn-veh-params', () => {
        renderStartSubSection();
      });
    });
    $('btn-close-veh-params').addEventListener('click', () => closeStartPopovers());

    $('btn-start-addr').addEventListener('click', (e) => {
      e.stopPropagation();
      audio.ensure();
      toggleStartPopover('popover-start-addr', 'btn-start-addr', () => {
        const inp = $('inp-start-search');
        if (inp) {
          runStartSearch(inp.value);
          if (window.matchMedia && window.matchMedia('(pointer: fine)').matches) {
            setTimeout(() => inp.focus(), 20);
          }
        }
      });
    });

    const startSearchInp = $('inp-start-search');
    startSearchInp.addEventListener('input', () => runStartSearch(startSearchInp.value));
    startSearchInp.addEventListener('keydown', (e) => {
      if (e.key === 'ArrowDown') {
        e.preventDefault();
        highlightStartSearchIdx(startSearchActiveIdx + 1);
      } else if (e.key === 'ArrowUp') {
        e.preventDefault();
        highlightStartSearchIdx(startSearchActiveIdx <= 0 ? startSearchMatches.length - 1 : startSearchActiveIdx - 1);
      } else if (e.key === 'Enter') {
        e.preventDefault();
        if (startSearchMatches.length > 0) {
          selectStartSearchResult(startSearchActiveIdx >= 0 ? startSearchActiveIdx : 0);
        }
      } else if (e.key === 'Escape') {
        e.preventDefault();
        closeStartPopovers();
      }
    });

    $('btn-start-geo').addEventListener('click', () => {
      audio.ensure();
      const geoBtn = $('btn-start-geo');
      if (!navigator.geolocation) {
        Module._ds_on_gps_fallback();
        showStartToast(t(STR.GPS_FALLBACK_NOTICE), 2800);
        closeStartPopovers();
        return;
      }
      geoBtn.classList.add('locating');
      showStartToast(t(STR.GPS_LOCATING), 4500);
      navigator.geolocation.getCurrentPosition(
        (pos) => {
          geoBtn.classList.remove('locating');
          pickedAddressLabel = '';
          Module._ds_on_gps_position(pos.coords.latitude, pos.coords.longitude);
          closeStartPopovers();
          showStartToast(t(STR.GPS_SNAPPED_NOTICE), 2400);
        },
        () => {
          geoBtn.classList.remove('locating');
          pickedAddressLabel = '';
          Module._ds_on_gps_fallback();
          closeStartPopovers();
          showStartToast(t(STR.GPS_FALLBACK_NOTICE), 2800);
        },
        { enableHighAccuracy: true, timeout: 7000, maximumAge: 10000 }
      );
    });

    $('btn-start-pick-map').addEventListener('click', () => {
      audio.ensure();
      mapPickFromStart = true;
      closeStartPopovers();
      map2d.open();
    });

    $('btn-start-modes').addEventListener('click', (e) => {
      e.stopPropagation();
      audio.ensure();
      toggleStartPopover('popover-start-modes', 'btn-start-modes', () => {
        renderStartModes();
      });
    });

    $('btn-start-play').addEventListener('click', () => {
      audio.ensure();
      closeStartPopovers();
      if (selectedGameMode === 'theory_lessons') {
        openTheoryModal(0);
        return;
      }
      if (selectedGameMode === 'study') {
        openTheoryModal(1);
        return;
      }
      if (selectedGameMode === 'street_tour') {
        openToursModal();
        return;
      }
      if (selectedGameMode === 'fav_routes') {
        openFavRoutesModal(false);
        return;
      }
      showScreen(2);
      if (selectedGameMode === 'demo_drive') {
        if (Module._ds_autopilot_start_demo) Module._ds_autopilot_start_demo();
      } else {
        if (Module._ds_autopilot_set_enabled) Module._ds_autopilot_set_enabled(0);
        if (selectedGameMode === 'driving_exam') {
          Module._ds_action_start_exam();
          lastViolationId = 0;
          lastExamState = 1;
        } else if (selectedGameMode === 'driving_lessons') {
          openStvoModal();
        } else if (latestHud && latestHud.exam_state === 1) {
          Module._ds_action_stop_exam();
          lastExamState = 0;
        }
      }
    });

    // Top ⋮ menu & Map buttons
    $('btn-hud-menu').addEventListener('click', () => { closeMoreMenu(); showScreen(0); });
    $('btn-hud-map').addEventListener('click', () => { closeMoreMenu(); map2d.open(); });
    $('btn-close-map').addEventListener('click', () => map2d.close());
    $('btn-hud-mirrors').addEventListener('click', () => { closeMoreMenu(); Module._ds_action_toggle_mirrors(); saveSettings(); });
    $('btn-hud-photo').addEventListener('click', () => { closeMoreMenu(); Module._ds_action_toggle_photo(); });
    $('btn-exit-photo').addEventListener('click', () => Module._ds_action_toggle_photo());
    $('btn-cancel-route').addEventListener('click', () => Module._ds_action_route_clear());
    $('btn-hud-tp-mode').addEventListener('click', () => {
      closeMoreMenu();
      clickTeleportMode = !clickTeleportMode;
      $('btn-hud-tp-mode').classList.toggle('active', clickTeleportMode);
      $('canvas').classList.toggle('tp-cursor', clickTeleportMode);
    });
    // Auto-close ⋮ menu when clicking StVO, Maneuvers, Settings, Changelog items
    ['btn-hud-stvo', 'btn-hud-maneuvers', 'btn-hud-settings', 'btn-hud-changelog', 'btn-hud-seat', 'hud-exam-pill', 'hud-hl-pill'].forEach((id) => {
      const el = $(id);
      if (el) el.addEventListener('click', closeMoreMenu);
    });

    // Seat & FOV Panel (F4)
    function syncSeatSliders() {
      const s = JSON.parse(Module.ccall('ds_get_settings_json', 'string', [], []));
      $('rng-seat-x').value = String(s.seat_x);
      $('rng-seat-y').value = String(s.seat_y);
      $('rng-seat-z').value = String(s.seat_z);
      $('rng-seat-fov').value = String(Math.round(s.cockpit_fov));
      $('val-seat-fov').textContent = `${Math.round(s.cockpit_fov)}°`;
      $('rng-seat-op').value = String(s.cockpit_opacity);
    }
    function toggleSeatPanel() {
      const el = $('panel-seat');
      const willOpen = el.classList.contains('hidden');
      if (willOpen) {
        Module._ds_set_camera_mode(2); // Switch to cockpit for immediate visual feedback
        syncSeatSliders();
      }
      el.classList.toggle('hidden', !willOpen);
    }
    $('btn-hud-seat').addEventListener('click', toggleSeatPanel);
    $('btn-close-seat').addEventListener('click', () => $('panel-seat').classList.add('hidden'));
    $('btn-open-seat-from-set').addEventListener('click', () => {
      $('modal-settings').classList.add('hidden');
      syncRenderPaused();
      if (latestHud && latestHud.screen === 2) {
        Module._ds_set_camera_mode(2);
        syncSeatSliders();
        $('panel-seat').classList.remove('hidden');
      }
    });
    const pushSeat = () => {
      const x = parseFloat($('rng-seat-x').value);
      const y = parseFloat($('rng-seat-y').value);
      const z = parseFloat($('rng-seat-z').value);
      const fov = parseFloat($('rng-seat-fov').value);
      $('val-seat-fov').textContent = `${Math.round(fov)}°`;
      Module._ds_set_seat_fov(x, y, z, fov);
      saveSettings();
    };
    ['rng-seat-x', 'rng-seat-y', 'rng-seat-z', 'rng-seat-fov'].forEach((id) => $(id).addEventListener('input', pushSeat));
    $('rng-seat-op').addEventListener('input', (e) => {
      const a = parseFloat(e.target.value);
      Module._ds_set_cockpit_opacity(a);
      saveSettings();
    });
    $('btn-reset-seat').addEventListener('click', () => {
      Module._ds_set_seat_fov(0, 0, 0, 68);
      Module._ds_set_cockpit_opacity(1.0);
      syncSeatSliders();
      saveSettings();
    });

    // Fullscreen Map tabs, pan/zoom, click-pin, search keyboard navigation & smart teleports
    document.querySelectorAll('.map-tab').forEach((tab) => {
      tab.addEventListener('click', () => {
        document.querySelectorAll('.map-tab').forEach((b) => b.classList.remove('active'));
        tab.classList.add('active');
        const k = tab.dataset.tab;
        $('map-pane-train').classList.toggle('hidden', k !== 'train');
        $('map-pane-pois').classList.toggle('hidden', k !== 'pois');
        $('map-pane-favs').classList.toggle('hidden', k !== 'favs');
      });
    });

    const mcv = $('map-canvas');
    mcv.addEventListener('pointerdown', (e) => {
      map2d.dragging = true;
      map2d.moved = false;
      map2d.lastX = e.clientX;
      map2d.lastY = e.clientY;
      mcv.setPointerCapture(e.pointerId);
    });
    mcv.addEventListener('pointermove', (e) => {
      if (!map2d.dragging) return;
      const dx = e.clientX - map2d.lastX;
      const dy = e.clientY - map2d.lastY;
      map2d.lastX = e.clientX;
      map2d.lastY = e.clientY;
      if (Math.abs(dx) > 3 || Math.abs(dy) > 3) map2d.moved = true;
      const c = map2d.llToWorldPx(map2d.centerLat, map2d.centerLon, map2d.zoom);
      const next = map2d.worldPxToLl(c.x - dx, c.y - dy, map2d.zoom);
      map2d.centerLat = next.lat;
      map2d.centerLon = next.lon;
      map2d.draw();
    });
    mcv.addEventListener('pointerup', (e) => {
      if (!map2d.dragging) return;
      map2d.dragging = false;
      if (!map2d.moved) {
        const rect = mcv.getBoundingClientRect();
        const sx = e.clientX - rect.left;
        const sy = e.clientY - rect.top;
        // Check if user clicked a visible POI marker first!
        let hitPoi = null;
        if (searchIndex && searchIndex.pois) {
          for (const p of searchIndex.pois) {
            if ((poiFilterMask & (1 << p.cat)) === 0) continue;
            const ps = map2d.llToScreen(p.lat, p.lon, rect.width, rect.height);
            if (Math.hypot(ps.x - sx, ps.y - sy) < 12) { hitPoi = p; break; }
          }
        }
        if (hitPoi) {
          map2d.setPin(hitPoi.lat, hitPoi.lon, `${POI_ICONS[hitPoi.cat]} ${hitPoi.name}`, `${hitPoi.postcode || ''} ${hitPoi.city || ''}`.trim());
        } else {
          const ll = map2d.screenToLl(sx, sy, rect.width, rect.height);
          map2d.setPin(ll.lat, ll.lon, `${ll.lat.toFixed(5)}, ${ll.lon.toFixed(5)}`, 'Baunatal / Kassel');
        }
      }
    });
    mcv.addEventListener('wheel', (e) => {
      e.preventDefault();
      map2d.zoom = Math.max(11, Math.min(18, map2d.zoom + (e.deltaY < 0 ? 0.65 : -0.65)));
      map2d.draw();
    }, { passive: false });

    $('btn-map-zin').addEventListener('click', () => { map2d.zoom = Math.min(18, map2d.zoom + 1); map2d.draw(); });
    $('btn-map-zout').addEventListener('click', () => { map2d.zoom = Math.max(11, map2d.zoom - 1); map2d.draw(); });
    $('btn-map-center').addEventListener('click', () => {
      if (latestHud) map2d.focus(latestHud.lat, latestHud.lon, 15);
    });
    $('chk-map-sat').addEventListener('change', (e) => {
      satelliteEnabled = e.target.checked;
      Module._ds_set_satellite(satelliteEnabled ? 1 : 0);
      saveSettings();
      map2d.draw();
    });

    // Pin card actions
    $('btn-pin-close').addEventListener('click', () => {
      map2d.pin = null;
      $('map-pin-card').classList.add('hidden');
      map2d.draw();
    });
    $('btn-pin-tp').addEventListener('click', () => {
      if (!map2d.pin) return;
      const fromStart = mapPickFromStart || currentScreen === 0;
      const pinTitle = (map2d.pin.title || '').replace(/^[^\p{L}\p{N}]+/u, '').trim();
      const isRawCoords = /^-?\d+\.\d+,\s*-?\d+\.\d+$/.test(pinTitle);
      Module._ds_teleport_geo(map2d.pin.lat, map2d.pin.lon);
      if (fromStart) {
        pickedAddressLabel = isRawCoords ? '' : pinTitle;
        updateStartAddressLabel();
        showStartToast(pickedAddressLabel || t(STR.LOCATION_SELECTED), 2100);
      }
      map2d.close();
    });
    $('btn-pin-route').addEventListener('click', () => {
      if (!map2d.pin) return;
      Module.ccall('ds_route_to', 'number', ['number', 'number', 'string'], [map2d.pin.lat, map2d.pin.lon, map2d.pin.title]);
      map2d.draw();
    });
    if ($('btn-pin-add-stop')) {
      $('btn-pin-add-stop').addEventListener('click', () => {
        if (!map2d.pin) return;
        addStopToFavoriteRouteDraft(map2d.pin.lat, map2d.pin.lon, map2d.pin.title);
        map2d.close();
        openFavRoutesModal(true);
      });
    }
    $('btn-pin-fav').addEventListener('click', () => {
      if (!map2d.pin) return;
      openFavPrompt(map2d.pin.lat, map2d.pin.lon, map2d.pin.sub, map2d.pin.title);
    });
    $('btn-fav-add-cur').addEventListener('click', () => {
      if (!latestHud) return;
      openFavPrompt(latestHud.lat, latestHud.lon, latestHud.street || 'Baunatal', latestHud.street || '');
    });

    // Favorite naming modal
    const closeFavModal = () => $('modal-fav-name').classList.add('hidden');
    $('btn-close-fav-modal').addEventListener('click', closeFavModal);
    $('btn-cancel-fav').addEventListener('click', closeFavModal);
    const saveFavAction = () => {
      if (!pendingFavTarget) return;
      const name = ($('inp-fav-name').value || '').trim() || pendingFavTarget.sub || 'Place';
      if (pendingFavTarget.editIdx >= 0 && pendingFavTarget.editIdx < favorites.length) {
        favorites[pendingFavTarget.editIdx].name = name;
      } else {
        favorites.unshift({ name, lat: pendingFavTarget.lat, lon: pendingFavTarget.lon, sub: pendingFavTarget.sub });
      }
      saveFavorites();
      closeFavModal();
      map2d.draw();
    };
    $('btn-save-fav').addEventListener('click', saveFavAction);
    $('inp-fav-name').addEventListener('input', () => { favEnterArmed = true; });
    $('inp-fav-name').addEventListener('keyup', () => { favEnterArmed = true; });
    $('inp-fav-name').addEventListener('keydown', (e) => {
      if (e.key === 'Enter') {
        e.preventDefault();
        if (!e.repeat && favEnterArmed) saveFavAction();
      } else if (e.key === 'Escape') {
        e.preventDefault();
        closeFavModal();
      }
    });

    // Unified Search input + cross-browser ArrowDown/ArrowUp/Enter/Escape
    const sInp = $('inp-map-search');
    sInp.addEventListener('input', () => runSearch(sInp.value));
    sInp.addEventListener('keydown', (e) => {
      if (e.key === 'ArrowDown') {
        e.preventDefault();
        highlightSearchIdx(searchActiveIdx + 1);
      } else if (e.key === 'ArrowUp') {
        e.preventDefault();
        highlightSearchIdx(searchActiveIdx <= 0 ? searchMatches.length - 1 : searchActiveIdx - 1);
      } else if (e.key === 'Enter') {
        e.preventDefault();
        if (searchMatches.length > 0) selectSearchResult(searchActiveIdx >= 0 ? searchActiveIdx : 0);
      } else if (e.key === 'Escape') {
        e.preventDefault();
        const dd = $('map-search-results');
        if (!dd.classList.contains('hidden')) {
          dd.classList.add('hidden');
        } else {
          map2d.close();
        }
      }
    });

    // Smart Training Teleports
    $('btn-tp-roundabout').addEventListener('click', () => teleportToSmartTraining('roundabout'));
    $('btn-tp-autobahn').addEventListener('click', () => teleportToSmartTraining('autobahn_ramp'));
    $('btn-tp-hill').addEventListener('click', () => teleportToSmartTraining('steep_hill'));
    $('btn-tp-rail').addEventListener('click', () => teleportToSmartTraining('railway_crossing'));
    $('btn-tp-zone30').addEventListener('click', () => teleportToSmartTraining('zone30_rvl'));

    window.addEventListener('resize', () => { if (map2d.openFlag) map2d.resizeAndDraw(); });

    // Settings modal
    const openSettings = () => {
      const s = JSON.parse(Module.ccall('ds_get_settings_json', 'string', [], []));
      $('sel-lang').value = String(Module._ds_get_lang());
      $('sel-trans').value = String(s.transmission);
      $('rng-power').value = String(s.engine_power_pct);
      $('val-power').textContent = `${s.engine_power_pct}%`;
      $('sel-time-mode').value = String(s.time_mode);
      $('rng-hour').value = String(s.manual_hour);
      $('val-hour').textContent = formatHour(s.manual_hour);
      $('manual-hour-row').classList.toggle('hidden', s.time_mode !== 2);
      $('sel-cam-mode').value = String(s.camera_mode);
      $('sel-gfx').value = String(s.gfx_quality);
      $('rng-cockpit-op').value = String(s.cockpit_opacity);
      $('val-cockpit-op').textContent = `${Math.round(s.cockpit_opacity * 100)}%`;
      const opVal = typeof s.controls_opacity === 'number' ? s.controls_opacity : controlsOpacity;
      $('rng-controls-op').value = String(Math.round(opVal * 100));
      $('val-controls-op').textContent = `${Math.round(opVal * 100)}%`;
      $('sel-traffic').value = String(typeof s.traffic_density === 'number' ? s.traffic_density : 2);
      $('sel-weather').value = String(typeof s.weather_mode === 'number' ? s.weather_mode : 0);
      $('chk-stvo-instructor').checked = s.stvo_instructor !== false;
      $('chk-roadworks').checked = s.roadworks_enabled !== false;
      $('chk-transit').checked = s.transit_enabled !== false;
      $('chk-shadows').checked = !!s.shadows_enabled;
      $('chk-aa').checked = !!s.antialias_enabled;
      $('chk-sat').checked = !!s.satellite_layer;
      $('chk-mirrors').checked = !!s.virtual_mirrors;
      $('chk-smart-look').checked = !!s.smart_cockpit_look;
      $('chk-poi-3d').checked = !!s.poi_3d_markers;
      $('chk-voice').checked = !!s.voice_guidance;
      $('chk-audio').checked = !!s.audio_enabled;
      $('modal-settings').classList.remove('hidden');
      syncRenderPaused();
    };
    const closeSettings = () => {
      $('modal-settings').classList.add('hidden');
      syncRenderPaused();
    };
    $('btn-start-settings').addEventListener('click', () => {
      closeStartPopovers();
      openSettings();
    });
    $('btn-hud-settings').addEventListener('click', openSettings);
    $('btn-close-settings').addEventListener('click', closeSettings);
    $('btn-done-settings').addEventListener('click', closeSettings);

    $('sel-lang').addEventListener('change', (e) => {
      const idx = parseInt(e.target.value, 10);
      Module._ds_set_lang(idx);
      try { localStorage.setItem(LANG_MANUAL_KEY, LANG_CODES[idx] || 'en'); } catch (_) {}
      saveSettings();
      refreshI18nUI();
    });
    $('sel-trans').addEventListener('change', (e) => {
      const tr = parseInt(e.target.value, 10);
      Module._ds_set_transmission(tr);
      const spec = getCategoryTuningSpec(selectedMainCat);
      if (spec.transOptions.some((o) => o.value === tr)) {
        getCatParams(selectedMainCat).trans = tr;
        saveVehParams();
      }
      saveSettings();
      renderVehParamsPopover();
    });
    $('rng-power').addEventListener('input', (e) => {
      const p = parseInt(e.target.value, 10);
      $('val-power').textContent = `${p}%`;
      Module._ds_set_engine_power(p);
      saveSettings();
    });
    $('sel-time-mode').addEventListener('change', (e) => {
      const m = parseInt(e.target.value, 10);
      Module._ds_set_time_mode(m);
      $('manual-hour-row').classList.toggle('hidden', m !== 2);
      syncUtcClock();
      saveSettings();
    });
    $('rng-hour').addEventListener('input', (e) => {
      const h = parseFloat(e.target.value);
      $('val-hour').textContent = formatHour(h);
      Module._ds_set_manual_hour(h);
      saveSettings();
    });
    $('sel-cam-mode').addEventListener('change', (e) => {
      Module._ds_set_camera_mode(parseInt(e.target.value, 10));
      saveSettings();
    });
    $('sel-gfx').addEventListener('change', (e) => {
      Module._ds_set_gfx_quality(parseInt(e.target.value, 10));
      saveSettings();
    });
    $('rng-cockpit-op').addEventListener('input', (e) => {
      const a = parseFloat(e.target.value);
      $('val-cockpit-op').textContent = `${Math.round(a * 100)}%`;
      Module._ds_set_cockpit_opacity(a);
      saveSettings();
    });
    $('rng-controls-op').addEventListener('input', (e) => {
      const pct = parseInt(e.target.value, 10);
      applyControlsOpacity(pct / 100, true);
      saveSettings();
    });
    $('sel-traffic').addEventListener('change', (e) => {
      Module._ds_set_traffic_density(parseInt(e.target.value, 10));
      saveSettings();
    });
    $('sel-weather').addEventListener('change', (e) => {
      const wm = parseInt(e.target.value, 10);
      Module._ds_set_weather_mode(wm);
      if (wm === 4) fetchLiveWeather(true);
      saveSettings();
    });
    $('chk-stvo-instructor').addEventListener('change', (e) => {
      Module._ds_set_stvo_instructor(e.target.checked ? 1 : 0);
      saveSettings();
    });
    $('chk-roadworks').addEventListener('change', (e) => {
      Module._ds_set_roadworks_enabled(e.target.checked ? 1 : 0);
      saveSettings();
    });
    $('chk-transit').addEventListener('change', (e) => {
      Module._ds_set_transit_enabled(e.target.checked ? 1 : 0);
      saveSettings();
    });
    $('btn-hud-weather').addEventListener('click', () => {
      audio.ensure();
      const prevMode = latestHud ? (latestHud.weather_mode || 0) : 0;
      Module._ds_action_cycle_weather();
      if (prevMode === 3) fetchLiveWeather(true);
      saveSettings();
    });
    $('hud-hl-pill').addEventListener('click', () => {
      audio.ensure();
      Module._ds_action_low_beam();
    });
    $('chk-shadows').addEventListener('change', (e) => { Module._ds_set_shadows(e.target.checked ? 1 : 0); saveSettings(); });
    $('chk-aa').addEventListener('change', (e) => { Module._ds_set_antialias(e.target.checked ? 1 : 0); saveSettings(); });
    $('chk-sat').addEventListener('change', (e) => {
      satelliteEnabled = e.target.checked;
      Module._ds_set_satellite(satelliteEnabled ? 1 : 0);
      saveSettings();
    });
    $('chk-mirrors').addEventListener('change', (e) => { Module._ds_set_virtual_mirrors(e.target.checked ? 1 : 0); saveSettings(); });
    $('chk-smart-look').addEventListener('change', (e) => { Module._ds_set_smart_look(e.target.checked ? 1 : 0); saveSettings(); });
    $('chk-poi-3d').addEventListener('change', (e) => { Module._ds_set_poi_3d(e.target.checked ? 1 : 0); saveSettings(); });
    $('chk-voice').addEventListener('change', (e) => {
      voiceGuidance = e.target.checked;
      Module._ds_set_voice_guidance(voiceGuidance ? 1 : 0);
      saveSettings();
    });
    $('chk-audio').addEventListener('change', (e) => {
      audioEnabled = e.target.checked;
      Module._ds_set_audio_enabled(audioEnabled ? 1 : 0);
      saveSettings();
    });

    // StVO Rules, Violation Log, Practical Exam (TÜV) & Grundfahraufgaben modal
    $('btn-hud-stvo').addEventListener('click', openStvoModal);
    $('btn-hud-maneuvers').addEventListener('click', openStvoModal);
    $('hud-exam-pill').addEventListener('click', openStvoModal);
    $('btn-close-stvo').addEventListener('click', closeStvoModal);
    $('btn-done-stvo').addEventListener('click', closeStvoModal);

    // v0.7.0 Modular Theory Lessons, Smart Study & German TÜV Mock Exam modal controls
    if ($('btn-hud-theory')) {
      $('btn-hud-theory').addEventListener('click', () => { closeMoreMenu(); openTheoryModal(0); });
    }
    $('btn-close-theory').addEventListener('click', closeTheoryModal);
    $('modal-theory').addEventListener('click', (e) => {
      if (e.target === $('modal-theory')) closeTheoryModal();
    });

    // v0.8.0 Autonomous StVO Demo Drive, Guided Street Tours & Custom Favorite Routes controls
    if ($('btn-hud-autopilot')) {
      $('btn-hud-autopilot').addEventListener('click', () => {
        closeMoreMenu();
        audio.ensure();
        if (latestHud && latestHud.ap_on) {
          Module._ds_autopilot_set_enabled(0);
        } else {
          Module._ds_autopilot_start_demo();
        }
      });
    }
    if ($('btn-hud-ap-stop')) {
      $('btn-hud-ap-stop').addEventListener('click', () => {
        if (Module._ds_autopilot_set_enabled) Module._ds_autopilot_set_enabled(0);
      });
    }
    if ($('btn-hud-tours')) {
      $('btn-hud-tours').addEventListener('click', () => { closeMoreMenu(); openToursModal(); });
    }
    if ($('btn-hud-fav-routes')) {
      $('btn-hud-fav-routes').addEventListener('click', () => { closeMoreMenu(); openFavRoutesModal(false); });
    }
    if ($('btn-close-tours')) $('btn-close-tours').addEventListener('click', closeToursModal);
    if ($('modal-tours')) {
      $('modal-tours').addEventListener('click', (e) => {
        if (e.target === $('modal-tours')) closeToursModal();
      });
    }
    if ($('btn-close-favrt')) $('btn-close-favrt').addEventListener('click', closeFavRoutesModal);
    if ($('modal-fav-routes')) {
      $('modal-fav-routes').addEventListener('click', (e) => {
        if (e.target === $('modal-fav-routes')) closeFavRoutesModal();
      });
    }
    if ($('btn-tour-auto')) {
      $('btn-tour-auto').addEventListener('click', () => {
        if (!Module._ds_autopilot_set_enabled) return;
        const nextAp = !(latestHud && latestHud.ap_on);
        Module._ds_autopilot_set_enabled(nextAp ? 1 : 0);
      });
    }
    if ($('btn-tour-skip')) {
      $('btn-tour-skip').addEventListener('click', () => {
        if (Module._ds_tour_skip_stop) Module._ds_tour_skip_stop();
      });
    }
    if ($('btn-tour-stop')) {
      $('btn-tour-stop').addEventListener('click', () => {
        if (Module._ds_tour_stop) Module._ds_tour_stop();
        lastTourState = 0;
      });
    }
    if ($('btn-favrt-save-active')) {
      $('btn-favrt-save-active').addEventListener('click', saveActiveRouteAsFavorite);
    }
    if ($('btn-favrt-toggle-builder')) {
      $('btn-favrt-toggle-builder').addEventListener('click', () => {
        $('favrt-builder').classList.toggle('hidden');
        populateFavRouteStopPicker();
      });
    }
    if ($('btn-favrt-add-stop')) {
      $('btn-favrt-add-stop').addEventListener('click', () => {
        const sel = $('sel-favrt-stop');
        if (!sel || !sel.value) return;
        try {
          const pt = JSON.parse(sel.value);
          addStopToFavoriteRouteDraft(pt.lat, pt.lon, pt.name);
        } catch (_) {}
      });
    }
    if ($('btn-favrt-create')) {
      $('btn-favrt-create').addEventListener('click', () => {
        if (draftRouteStops.length < 2) return;
        const rawName = ($('inp-favrt-name').value || '').trim();
        const name = rawName || `${draftRouteStops[0].name} → ${draftRouteStops[draftRouteStops.length - 1].name}`;
        favRoutes.unshift({
          id: `rt_${Date.now()}`,
          name,
          stops: draftRouteStops.slice(),
        });
        saveFavRoutes();
        draftRouteStops = [];
        $('inp-favrt-name').value = '';
        $('favrt-builder').classList.add('hidden');
        renderFavRoutesModal();
      });
    }
    $('modal-settings').addEventListener('click', (e) => {
      if (e.target === $('modal-settings')) {
        $('modal-settings').classList.add('hidden');
        syncRenderPaused();
      }
    });
    for (let tm = 0; tm <= 2; tm++) {
      const tb = $(`btn-theory-tab-${tm}`);
      if (tb) {
        tb.addEventListener('click', () => {
          Module.ccall('ds_theory_start_session', 'number', ['number', 'string', 'number'],
            [tm, '', (Date.now() & 0xFFFFFF) >>> 0]);
          renderTheoryModal();
        });
      }
    }
    $('btn-theory-prev').addEventListener('click', () => {
      try {
        const st = JSON.parse(Module.UTF8ToString(Module._ds_theory_get_state_json()));
        if (st && st.cur > 0) { Module._ds_theory_goto(st.cur - 1); renderTheoryModal(); }
      } catch (_) {}
    });
    $('btn-theory-next').addEventListener('click', () => {
      try {
        const st = JSON.parse(Module.UTF8ToString(Module._ds_theory_get_state_json()));
        if (st && st.cur + 1 < st.q_count) { Module._ds_theory_goto(st.cur + 1); renderTheoryModal(); }
      } catch (_) {}
    });
    $('btn-theory-flag').addEventListener('click', () => {
      Module._ds_theory_toggle_flag();
      renderTheoryModal();
    });
    $('btn-theory-check').addEventListener('click', () => {
      Module._ds_theory_check_current();
      persistTheoryMastery();
      renderTheoryModal();
    });
    $('btn-theory-submit').addEventListener('click', () => {
      Module._ds_theory_submit();
      persistTheoryMastery();
      renderTheoryModal();
    });
    $('btn-theory-retry').addEventListener('click', () => {
      try {
        const st = JSON.parse(Module.UTF8ToString(Module._ds_theory_get_state_json()));
        const m = st ? st.mode : 2;
        Module.ccall('ds_theory_start_session', 'number', ['number', 'string', 'number'],
          [m, '', (Date.now() & 0xFFFFFF) >>> 0]);
        renderTheoryModal();
      } catch (_) {}
    });
    $('btn-theory-practice-3d').addEventListener('click', () => {
      if (theoryCurrentSpot) practiceTheoryIn3D(theoryCurrentSpot);
    });
    for (let k = 1; k <= 4; k++) {
      const mb = $(`btn-man-${k}`);
      if (mb) {
        mb.addEventListener('click', () => {
          audio.ensure();
          lastManState = 1;
          Module._ds_action_start_maneuver(k);
          closeStvoModal();
        });
      }
    }
    $('btn-man-retry').addEventListener('click', () => {
      if (latestHud && latestHud.man_kind) {
        audio.ensure();
        lastManState = 1;
        Module._ds_action_start_maneuver(latestHud.man_kind);
      }
    });
    $('btn-man-close').addEventListener('click', () => {
      lastManState = 0;
      Module._ds_action_stop_maneuver();
    });
    $('btn-start-exam').addEventListener('click', () => {
      audio.ensure();
      Module._ds_action_start_exam();
      lastViolationId = 0;
      lastExamState = 1;
      closeStvoModal();
    });
    $('btn-stop-exam').addEventListener('click', () => {
      Module._ds_action_stop_exam();
      lastExamState = 0;
      renderStvoModal();
    });
    $('btn-reset-stvo').addEventListener('click', () => {
      Module._ds_action_reset_stvo();
      lastViolationId = 0;
      lastExamState = 0;
      renderStvoModal();
    });

    // What's new / Version history modal (inside Settings & HUD ⋮ menu; removed from main Start Screen in v0.6.5)
    const openChg = () => {
      $('modal-settings').classList.add('hidden');
      renderChangelog();
      $('modal-changelog').classList.remove('hidden');
      syncRenderPaused();
    };
    const closeChg = () => {
      $('modal-changelog').classList.add('hidden');
      syncRenderPaused();
    };
    $('btn-hud-changelog').addEventListener('click', openChg);
    $('set-version-badge').addEventListener('click', openChg);
    $('btn-open-changelog-from-set').addEventListener('click', openChg);
    $('btn-close-changelog').addEventListener('click', closeChg);
    $('btn-done-changelog').addEventListener('click', closeChg);

    // Back-button exit confirmation modal
    $('btn-exit-continue').addEventListener('click', () => $('modal-exit').classList.add('hidden'));
    $('btn-exit-confirm').addEventListener('click', () => {
      $('modal-exit').classList.add('hidden');
      showScreen(0);
    });
  }

  function startHudPollLoop() {
    let frame = 0;
    let lastTs = performance.now();
    function tick(now) {
      const nowTs = (typeof now === 'number' && Number.isFinite(now)) ? now : performance.now();
      const dt = Math.min(0.05, Math.max(0.001, (nowTs - lastTs) * 0.001));
      lastTs = nowTs;
      if (ready) {
        // Smoothly spring the mobile yellow steering slider back to center when released.
        if (!touch.steerDragging && Math.abs(touch.steerVal) > 0.0001) {
          touch.steerVal *= Math.exp(-15.0 * dt);
          if (Math.abs(touch.steerVal) < 0.012) touch.steerVal = 0.0;
          renderSteerSliderThumb();
        }
        // Smooth Shift keyboard clutch (fast press, realistic bite-point release) & HUD clutch slider spring-back.
        const shiftHeld = keys.has('ShiftLeft') || keys.has('ShiftRight');
        if (shiftHeld) {
          keyClutchVal = Math.min(1.0, keyClutchVal + dt * 9.0);
        } else if (keyClutchVal > 0.0) {
          keyClutchVal = Math.max(0.0, keyClutchVal - dt * 2.8);
        }
        if (!touch.hudClutchDragging && touch.hudClutchVal > 0.0) {
          touch.hudClutchVal = Math.max(0.0, touch.hudClutchVal - dt * 3.5);
        }
        pushAnalogInput();
        const hud = JSON.parse(Module.ccall('ds_get_hud_json', 'string', [], []));
        latestHud = hud;
        const driving = hud.screen === 2 && !hud.photo;
        audio.update(hud.rpm, driving, hud.horn, hud.click, hud.stalled);

        if (hud.screen === 2) {
          const isPhoto = !!hud.photo;
          $('hud-cluster').classList.toggle('hidden', isPhoto);
          $('touch-controls').classList.toggle('hidden', isPhoto);
          $('btn-minimap-hit').classList.toggle('hidden', isPhoto);
          $('hud-photo-bar').classList.toggle('hidden', !isPhoto);
          $('btn-hud-photo').classList.toggle('active', isPhoto);
          $('btn-hud-mirrors').classList.toggle('active', !!hud.mirrors);
          if (isPhoto) {
            $('hud-stvo-toast').classList.add('hidden');
            $('hud-maneuver-card').classList.add('hidden');
          }

          if (isPhoto) {
            const lat = hud.photo_lat.toFixed(6);
            const lon = hud.photo_lon.toFixed(6);
            $('photo-coords').textContent = `${lat}, ${lon}`;
            $('link-gmaps').href = `https://www.google.com/maps?q=${lat},${lon}`;
            $('link-gearth').href = `https://earth.google.com/web/@${lat},${lon},220a,250d,35y,0h,45t,0r`;
          } else {
            const spd = Math.round(hud.speed_kmh);
            $('hud-speed').textContent = spd;
            $('hud-gear').textContent = hud.gear;
            let gearSub = '';
            if (hud.trans === 0 && hud.gear === 'D') gearSub = String(hud.gear_num);
            else if (hud.trans === 1) gearSub = 'MT';
            else if (hud.trans === 2) gearSub = 'MT-A';
            else if (hud.trans === 3) gearSub = 'CVT';
            $('hud-gear-num').textContent = gearSub;

            const isManualAny = hud.trans === 1 || hud.trans === 2;
            const isFullManual = hud.trans === 1;
            const touchClutchEl = $('touch-clutch');
            const prevClutchVis = touchClutchEl ? !touchClutchEl.classList.contains('hidden') : false;
            $('mt-bar').classList.toggle('hidden', !isManualAny);
            $('hud-clutch-wrap').classList.toggle('hidden', !isFullManual);
            $('act-ignition').classList.toggle('hidden', !isFullManual);
            if (touchClutchEl) touchClutchEl.classList.toggle('hidden', !isFullManual);
            if (isFullManual) {
              renderHudClutchVisual(typeof hud.clutch === 'number' ? hud.clutch : 0);
            }
            if (prevClutchVis !== isFullManual) {
              requestAnimationFrame(() => minimapCtrl.sync());
            }
            $('hud-rpm-fill').style.width = `${Math.min(100, Math.max(0, (hud.rpm / 6200) * 100))}%`;
            $('hud-street').textContent = hud.street || 'Baunatal';
            const gSign = hud.grade_pct > 0.4 ? '+' : '';
            $('hud-elev').textContent = `${Math.round(hud.elev_m)} m · ${gSign}${hud.grade_pct.toFixed(1)}%`;

            // StVO Safety Score badge inside ⋮ menu
            const score = typeof hud.score === 'number' ? hud.score : 100;
            const scoreEl = $('hud-stvo-score');
            scoreEl.textContent = String(score);
            scoreEl.className = `hm-badge ${scoreClass(score)}`;

            // Dynamic Weather menu item, RSA 21 Baustelle sign & StVO § 17 Headlights hint
            const wKind = typeof hud.weather === 'number' ? hud.weather : 0;
            const wBtn = $('btn-hud-weather');
            const wCls = weatherClass(wKind);
            wBtn.className = `hud-more-item${wCls ? ` ${wCls}` : ''}`;
            $('hud-weather-icon').textContent = weatherIcon(wKind);
            const liveMark = hud.weather_mode === 4 ? ' LIVE' : '';
            $('hud-weather-temp').textContent = `${Math.round(typeof hud.temp_c === 'number' ? hud.temp_c : 18)}°C${liveMark}`;
            if (hud.weather_mode === 4) fetchLiveWeather(false);

            $('hud-wz-pill').classList.toggle('hidden', !hud.in_wz);
            const hlNeeded = !!(hud.hl_req && !hud.low_beam && !hud.high_beam);
            $('hud-hl-pill').classList.toggle('hidden', !hlNeeded);
            const moreDot = $('hud-more-dot');
            if (moreDot) {
              const alertActive = hlNeeded || !!hud.jackknife || (hud.exam_state === 1);
              moreDot.classList.toggle('hidden', !alertActive);
            }

            // Category BE Articulated Trailer Hitch Angle & Jackknife Warning Pill
            const trPill = $('hud-trailer-pill');
            if (hud.has_trailer) {
              const deg = Math.round(typeof hud.hitch_deg === 'number' ? hud.hitch_deg : 0);
              const sgn = deg > 0 ? '+' : '';
              trPill.classList.remove('hidden');
              trPill.classList.toggle('trailer-warn', !!hud.jackknife);
              trPill.textContent = hud.jackknife
                ? `⚠ ${t(STR.JACKKNIFE_WARN)} (${sgn}${deg}°)`
                : `🚛 ∠ ${sgn}${deg}°`;
            } else {
              trPill.classList.add('hidden');
              trPill.classList.remove('trailer-warn');
            }

            // Active German Driving School Maneuver (Grundfahraufgabe) HUD Card
            const mKind = hud.man_kind || 0;
            const mState = hud.man_state || 0;
            const manCard = $('hud-maneuver-card');
            const manActive = mKind >= 1 && mKind <= 4 && mState >= 1;
            $('btn-hud-maneuvers').classList.toggle('active', manActive);
            if (manActive) {
              const titleIds = [0, STR.MAN_PARALLEL, STR.MAN_BAY, STR.MAN_EBRAKE, STR.MAN_UTURN];
              const hintIds = [0, STR.MAN_HINT_PARALLEL, STR.MAN_HINT_BAY, STR.MAN_HINT_EBRAKE, STR.MAN_HINT_UTURN];
              $('hud-man-title').textContent = t(titleIds[mKind]);
              let cls = 'maneuver-card';
              let hintTxt = t(hintIds[mKind]);
              if (mState === 2) {
                cls += ' man-brake-cue';
                hintTxt = t(STR.MAN_STOP_NOW);
              } else if (mState === 3) {
                cls += ' man-passed';
                hintTxt = t(STR.MAN_PASSED);
              } else if (mState === 4) {
                cls += ' man-failed';
                hintTxt = t(STR.MAN_FAILED);
              }
              manCard.className = cls;
              $('hud-man-hint').textContent = hintTxt;
              $('hud-man-prog').style.width = `${Math.min(100, Math.max(0, hud.man_pct || 0))}%`;

              const metEl = $('hud-man-metrics');
              if (mKind === 3) {
                metEl.classList.remove('hidden');
                const targetSpd = Math.round(hud.man_spd || 40);
                if (mState === 1) {
                  metEl.textContent = `${spd} / ${targetSpd} ${t(STR.SPEED_UNIT_KMH)} · ≤ ${(hud.man_target || 20).toFixed(1)} m`;
                } else {
                  metEl.textContent = `${(hud.man_dist || 0).toFixed(1)} / ${(hud.man_target || 20).toFixed(1)} m · ${(hud.man_react || 0).toFixed(2)} s`;
                }
              } else {
                metEl.classList.add('hidden');
              }

              if (lastManState !== mState && (mState === 2 || mState === 4)) {
                audio.playStvoAlert(3);
              }
            } else {
              manCard.classList.add('hidden');
            }
            lastManState = mState;

            const exState = hud.exam_state || 0;
            const exPill = $('hud-exam-pill');
            if (exState === 1) {
              exPill.classList.remove('hidden');
              $('hud-exam-text').textContent = `${formatExamClock(hud.exam_rem_s)} · ${Math.round(hud.exam_dist_m || 0)}/${Math.round(hud.exam_target_m || 1200)} m`;
            } else {
              exPill.classList.add('hidden');
            }
            if (lastExamState === 1 && (exState === 2 || exState === 3)) {
              openStvoModal();
            }
            lastExamState = exState;

            // Live StVO Instructor Violation Toast
            const toastEl = $('hud-stvo-toast');
            if (hud.toast_on && hud.v_title) {
              toastEl.className = `stvo-toast sev-${hud.v_sev || 1}`;
              $('stvo-toast-title').textContent = hud.v_title;
              $('stvo-toast-pts').textContent = `-${hud.v_pts || 0}`;
              $('stvo-toast-tip').textContent = hud.v_tip || '';
              const lawA = $('stvo-toast-law');
              lawA.href = hud.v_url || 'https://www.gesetze-im-internet.de/stvo_2013/';
              lawA.textContent = `${hud.v_ref || 'StVO'} ↗`;
              if (hud.v_id && hud.v_id > lastViolationId) {
                lastViolationId = hud.v_id;
                audio.playStvoAlert(hud.v_sev || 1);
              }
            } else {
              toastEl.classList.add('hidden');
            }

            const limEl = $('hud-speed-sign');
            limEl.textContent = String(hud.limit_kmh || 50);
            limEl.classList.toggle('overspeed', spd > (hud.limit_kmh || 50) + 5);

            $('hud-handbrake-banner').classList.toggle('hidden', !hud.handbrake);
            $('act-hb').classList.toggle('active', hud.handbrake);
            $('hud-stall-banner').classList.toggle('hidden', !hud.stalled);

            $('hud-cruise-pill').classList.toggle('hidden', !hud.cruise_on);
            $('hud-cruise-val').textContent = `${Math.round(hud.cruise_kmh)} ${t(STR.SPEED_UNIT_KMH)}`;
            $('act-cruise').classList.toggle('active', hud.cruise_on);

            $('ind-left').classList.toggle('on', hud.blink_l);
            $('ind-right').classList.toggle('on', hud.blink_r);
            $('ind-hazard').classList.toggle('on', hud.hazard);
            $('ind-low').classList.toggle('on', hud.low_beam);
            $('ind-high').classList.toggle('on', hud.high_beam);

            $('act-bl').classList.toggle('active', hud.blink_l);
            $('act-br').classList.toggle('active', hud.blink_r);
            $('act-haz').classList.toggle('active', hud.hazard);
            $('act-low').classList.toggle('active', hud.low_beam);
            $('act-high').classList.toggle('active', hud.high_beam);

            // Route Advisor card + optional Web Speech API voice turn prompt
            const rc = $('hud-route-card');
            const prevNavVis = !rc.classList.contains('hidden');
            if (hud.nav_on) {
              rc.classList.remove('hidden');
              $('hud-route-icon').textContent = maneuverIcon(hud.nav_man);
              $('hud-route-dist').textContent = formatDist(hud.nav_dist);
              $('hud-route-street').textContent = hud.nav_street || hud.nav_dest || '';
              $('hud-route-dest').textContent = hud.nav_dest || '';
              $('hud-route-rem').textContent = formatDist(hud.nav_rem);
              if (hud.nav_voice) speakNav(hud);
            } else {
              rc.classList.add('hidden');
            }
            if (prevNavVis !== !!hud.nav_on) {
              requestAnimationFrame(() => minimapCtrl.sync());
            }

            // v0.8.0 Live Autonomous StVO Demo Drive / Autopilot banner
            const apEl = $('hud-ap-banner');
            if (apEl) {
              if (hud.ap_on) {
                apEl.classList.remove('hidden');
                $('hud-ap-label').textContent = hud.ap_demo ? t(STR.MODE_DEMO_DRIVE) : t(STR.AP_AUTOPILOT);
                $('hud-ap-reason').textContent = apReasonLabel(hud.ap_reason);
                $('hud-ap-spd').textContent = `${Math.round(hud.ap_tgt_kmh || 0)} ${t(STR.SPEED_UNIT_KMH)}`;
              } else {
                apEl.classList.add('hidden');
              }
            }
            if (hud.ap_takeover) {
              const nEl = $('hud-notice');
              if (nEl) {
                nEl.textContent = t(STR.AP_DISENGAGED);
                nEl.classList.remove('hidden');
                setTimeout(() => {
                  if (nEl.textContent === t(STR.AP_DISENGAGED)) nEl.classList.add('hidden');
                }, 1800);
              }
            }

            // v0.8.0 Live Guided Street Tour / Favorite Route card
            const tcEl = $('hud-tour-card');
            if (tcEl) {
              const tState = hud.tour_state || 0;
              if (tState === 1) {
                tcEl.classList.remove('hidden');
                $('hud-tour-badge').textContent = `${t(STR.TOUR_STOP_N)} ${hud.tour_stop || 1} / ${hud.tour_stops || 1}`;
                $('hud-tour-title').textContent = hud.tour_title || '';
                $('hud-tour-next-name').textContent = hud.tour_next || '';
                $('hud-tour-next-dist').textContent = formatDist(hud.tour_dist_m || 0);
                $('hud-tour-guide').textContent = hud.tour_aguide || hud.tour_guide || '';
                $('btn-tour-auto').classList.toggle('btn-tour-auto-on', !!hud.ap_on);
              } else if (tState === 2) {
                tcEl.classList.remove('hidden');
                $('hud-tour-badge').textContent = `✓ ${t(STR.TOUR_COMPLETED)}`;
                $('hud-tour-title').textContent = hud.tour_title || '';
                $('hud-tour-next-name').textContent = hud.tour_aname || t(STR.TOUR_COMPLETED);
                $('hud-tour-next-dist').textContent = '';
                $('hud-tour-guide').textContent = hud.tour_aguide || '';
                $('btn-tour-auto').classList.remove('btn-tour-auto-on');
              } else {
                tcEl.classList.add('hidden');
              }
              if (hud.tour_pulse && hud.tour_aname) {
                if (voiceGuidance && 'speechSynthesis' in window) {
                  try {
                    const ut = new SpeechSynthesisUtterance(
                      hud.tour_aguide ? `${hud.tour_aname}. ${hud.tour_aguide}` : hud.tour_aname
                    );
                    ut.lang = SPEECH_LANGS[Module._ds_get_lang()] || 'en-US';
                    ut.rate = 1.04;
                    window.speechSynthesis.cancel();
                    window.speechSynthesis.speak(ut);
                  } catch (_) {}
                }
              }
              lastTourState = tState;
            }

            if (hud.street && hud.street !== lastSyncedHudStreet) {
              lastSyncedHudStreet = hud.street;
              pickedAddressLabel = '';
            }

            const noticeEl = $('hud-notice');
            if (hud.notice) {
              noticeEl.textContent = hud.notice;
              noticeEl.classList.remove('hidden');
            } else if (!hud.ap_takeover && noticeEl.textContent !== t(STR.AP_DISENGAGED)) {
              noticeEl.classList.add('hidden');
            }
          }
          if (map2d.openFlag && (++frame % 20 === 0)) {
            map2d.draw();
          }
        } else {
          if (hud.street && hud.street !== lastSyncedHudStreet) {
            lastSyncedHudStreet = hud.street;
            updateStartAddressLabel();
          }
          if (map2d.openFlag && (++frame % 20 === 0)) {
            map2d.draw();
          }
        }
      }
      requestAnimationFrame(tick);
    }
    requestAnimationFrame(tick);
  }

  window.Module = {
    canvas: $('canvas'),
    locateFile(path) {
      return `${path}?v=${ASSET_VER}`;
    },
    async onRuntimeInitialized() {
      // Yield past Emscripten's synchronous callMain() -> ds_app_init() via the initial catalog fetch,
      // so restored localStorage settings and browser auto-language are never overwritten by defaults.
      try {
        const res = await fetch(`assets/vehicles/catalog.json?v=${ASSET_VER}`);
        if (res.ok) {
          const cat = await res.json();
          vehicleCatalog = cat.vehicles || [];
        }
      } catch (_) {}

      ready = true;
      syncUtcClock();
      setInterval(syncUtcClock, 30000);
      loadFavorites();
      loadFavRoutes();

      // Load saved player settings from localStorage + browser language auto-detection (v0.6.4+)
      let savedParsed = null;
      try {
        const saved = localStorage.getItem(STORAGE_KEY);
        if (saved) {
          Module.ccall('ds_load_settings_json', null, ['string'], [saved]);
          savedParsed = JSON.parse(saved);
          if (savedParsed.selected_vehicle) selectedVehicleId = savedParsed.selected_vehicle;
          if (typeof savedParsed.audio_enabled === 'boolean') audioEnabled = savedParsed.audio_enabled;
          if (typeof savedParsed.voice_guidance === 'boolean') voiceGuidance = savedParsed.voice_guidance;
          if (typeof savedParsed.poi_filter_mask === 'number') poiFilterMask = savedParsed.poi_filter_mask & 0x3FF;
          if (typeof savedParsed.satellite_layer === 'boolean') satelliteEnabled = savedParsed.satellite_layer;
          if (typeof savedParsed.controls_opacity === 'number') controlsOpacity = savedParsed.controls_opacity;
          if (savedParsed.weather_mode === 4) fetchLiveWeather(true);
        }

        // One-time v0.6.2 upgrade: turn on HVBG DOP20 aerial ground texture by default
        if (!localStorage.getItem('drivesim2_dop20_v062')) {
          localStorage.setItem('drivesim2_dop20_v062', '1');
          satelliteEnabled = true;
          Module._ds_set_satellite(1);
        }

        // One-time v0.6.4 upgrade: only Public Transit Stops POI ON by default & semi-transparent touch controls
        if (!localStorage.getItem('drivesim2_v064_defaults')) {
          localStorage.setItem('drivesim2_v064_defaults', '1');
          poiFilterMask = POI_MASK_TRANSIT;
          Module._ds_set_poi_mask(poiFilterMask);
          controlsOpacity = 0.55;
        }

        // Restore saved control button opacity (dedicated localStorage key takes priority if set)
        const savedOpPct = localStorage.getItem(CONTROLS_OP_KEY);
        if (savedOpPct !== null) {
          const parsedPct = parseInt(savedOpPct, 10);
          if (Number.isFinite(parsedPct)) controlsOpacity = parsedPct / 100;
        }
        applyControlsOpacity(controlsOpacity, false);

        // Browser language auto-detection on first launch (preserved once user manually picks a language)
        const manualLang = localStorage.getItem(LANG_MANUAL_KEY);
        if (manualLang && LANG_CODES.includes(manualLang)) {
          Module._ds_set_lang(LANG_CODES.indexOf(manualLang));
        } else if (savedParsed && typeof savedParsed.lang === 'string' && savedParsed.lang !== 'en' && LANG_CODES.includes(savedParsed.lang)) {
          // Respect returning user's previously chosen non-English language
          localStorage.setItem(LANG_MANUAL_KEY, savedParsed.lang);
          Module._ds_set_lang(LANG_CODES.indexOf(savedParsed.lang));
        } else {
          const autoIdx = detectBrowserLangIdx();
          Module._ds_set_lang(autoIdx);
        }

        if (saved) saveSettings();
      } catch (_) {
        applyControlsOpacity(0.55, false);
        Module._ds_set_lang(detectBrowserLangIdx());
      }

      syncStartCategoryFromVehicle(selectedVehicleId);
      loadVehParams();
      applyCategoryTuning(selectedMainCat, false);

      fetch(`${TILES_BASE}/search_index.json?v=0.8.1`)
        .then((r) => (r.ok ? r.json() : null))
        .then((idx) => {
          if (idx) {
            searchIndex = idx;
            if (map2d.openFlag) map2d.draw();
          }
        })
        .catch(() => {});

      loadTheoryMastery();
      fetch(`assets/signs/DE/signs.json?v=${ASSET_VER}`)
        .then((r) => (r.ok ? r.json() : null))
        .then((cat) => {
          if (cat) {
            deSignsCatalog = cat;
            if (!$('modal-theory').classList.contains('hidden')) renderTheoryModal();
          }
        })
        .catch(() => {});

      const syncOnlinePill = () => {
        const pill = $('hud-offline-pill');
        if (pill) pill.classList.toggle('hidden', navigator.onLine !== false);
      };
      window.addEventListener('online', syncOnlinePill);
      window.addEventListener('offline', syncOnlinePill);
      syncOnlinePill();

      wireControlsAndUI();
      setupBackButtonGuard();
      refreshI18nUI();
      requestInitialGps();

      $('boot-overlay').classList.add('hidden');
      showScreen(0);
      startHudPollLoop();
    },
  };

  // Register offline-first PWA Service Worker immediately so app shell & .dsmt tiles cache seamlessly
  if ('serviceWorker' in navigator && (window.location.protocol === 'https:' || window.location.hostname === 'localhost')) {
    window.addEventListener('load', () => {
      navigator.serviceWorker.register(`sw.js?v=${ASSET_VER}`).catch(() => {});
    });
  }
})();
