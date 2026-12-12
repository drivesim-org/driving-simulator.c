// SPDX-License-Identifier: AGPL-3.0-only
// DriveSim 2: Your Streets — Thin browser API glue for C23/WASM
// Strictly restricted to browser APIs unavailable directly from WASM:
// Geolocation, localStorage, history.pushState/popstate, multi-touch,
// Web Audio API, and reflecting C23 state onto the light-theme HTML shell.

(() => {
  const STORAGE_KEY = 'drivesim2_settings_v1';
  const LIVE_URL = 'https://c.drivesim.org';
  const LANG_CODES = ['en', 'de', 'ru', 'es', 'fr'];

  // String IDs matching src/i18n/i18n.h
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
    CURRENT_VERSION: 35, OPEN_LATEST: 36, ARCHIVE_BANNER: 37,
    VERSION_HISTORY: 38, MAP_OVERVIEW: 39,
  };

  let minimapExpanded = false;
  let currentScreen = 0;

  let ready = false;
  let vehicleCatalog = [];
  let selectedVehicleId = 'compact_hatch';
  let audioEnabled = true;

  // Input state (merged keyboard + multi-touch)
  const keys = new Set();
  const touch = { left: false, right: false, gas: false, brake: false, horn: false };

  // Minimal Web Audio API synthesizer (engine hum, blinker relay click, European dual-tone horn)
  const audio = {
    ctx: null,
    engOsc1: null,
    engOsc2: null,
    engGain: null,
    hornOsc1: null,
    hornOsc2: null,
    hornGain: null,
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
    update(rpm, driving, hornOn, clickPulse) {
      if (!this.ctx) return;
      const now = this.ctx.currentTime;
      const targetGain = (audioEnabled && driving) ? 0.045 : 0.0;
      this.engGain.gain.setTargetAtTime(targetGain, now, 0.06);
      const baseHz = Math.max(38, (rpm / 60) * 1.9);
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

  function saveSettings() {
    if (!ready) return;
    try {
      const json = Module.ccall('ds_get_settings_json', 'string', [], []);
      localStorage.setItem(STORAGE_KEY, json);
    } catch (_) {}
  }

  function syncUtcClock() {
    if (!ready) return;
    const d = new Date();
    const hourUtc = d.getUTCHours() + d.getUTCMinutes() / 60 + d.getUTCSeconds() / 3600;
    Module._ds_set_utc_clock(d.getUTCFullYear(), d.getUTCMonth() + 1, d.getUTCDate(), hourUtc);
  }

  function formatHour(h) {
    const wrapped = ((h % 24) + 24) % 24;
    const hh = Math.floor(wrapped);
    const mm = Math.round((wrapped - hh) * 60) % 60;
    return `${String(hh).padStart(2, '0')}:${String(mm).padStart(2, '0')}`;
  }

  function refreshI18nUI() {
    if (!ready) return;
    const langIdx = Module._ds_get_lang();
    const langCode = LANG_CODES[langIdx] || 'en';
    document.documentElement.lang = langCode;
    document.title = t(STR.APP_TITLE);

    const verStr = Module.ccall('ds_get_version', 'string', [], []);
    const histTitle = t(STR.VERSION_HISTORY);
    const mapTitle = t(STR.MAP_OVERVIEW);
    $('cat-app-title').textContent = t(STR.APP_TITLE);
    $('cat-subtitle').textContent = t(STR.SUBTITLE);
    $('cat-heading').textContent = t(STR.SELECT_CATEGORY);
    $('cat-country-badge').textContent = t(STR.COUNTRY_ACTIVE);
    $('cat-license-badge').textContent = t(STR.LICENSE_NOTICE);
    $('cat-version-badge').textContent = `v${verStr}`;
    $('cat-version-badge').title = histTitle;
    $('set-version-badge').textContent = `v${verStr}`;
    $('set-version-badge').title = histTitle;
    $('btn-open-changelog-from-set').textContent = `★ ${histTitle}`;
    $('btn-hud-map').title = mapTitle;
    $('btn-minimap-hit').title = mapTitle;
    $('minimap-zoom-title').textContent = mapTitle;

    $('btn-whats-new-cat').textContent = t(STR.WHATS_NEW);
    $('btn-settings-cat').textContent = t(STR.SETTINGS);
    $('btn-whats-new-veh').textContent = t(STR.WHATS_NEW);
    $('btn-settings-veh').textContent = t(STR.SETTINGS);
    $('btn-back-cat').textContent = `← ${t(STR.BACK)}`;
    $('veh-heading').textContent = t(STR.SELECT_VEHICLE);
    $('btn-start-drive').textContent = t(STR.START_DRIVING);

    $('hud-handbrake-label').textContent = t(STR.HANDBRAKE);
    $('hud-cruise-label').textContent = t(STR.CRUISE_CONTROL);
    $('hud-unit').textContent = t(STR.SPEED_UNIT_KMH);
    $('hud-controls-hint').textContent = t(STR.CONTROLS_HINT);

    $('set-title').textContent = t(STR.SETTINGS);
    $('lbl-lang').textContent = t(STR.LANGUAGE);
    $('lbl-time-mode').textContent = t(STR.TIME_MODE);
    $('opt-time-day').textContent = t(STR.TIME_DAYTIME);
    $('opt-time-real').textContent = t(STR.TIME_REAL);
    $('opt-time-manual').textContent = t(STR.TIME_MANUAL);
    $('lbl-time-hour').textContent = t(STR.TIME_HOUR);
    $('lbl-cam-mode').textContent = t(STR.CAMERA_MODE);
    $('opt-cam-chase').textContent = t(STR.CAM_CHASE);
    $('opt-cam-hood').textContent = t(STR.CAM_HOOD);
    $('opt-cam-cockpit').textContent = t(STR.CAM_COCKPIT);
    $('lbl-audio').textContent = t(STR.AUDIO_ENABLED);
    $('btn-done-settings').textContent = t(STR.CLOSE);

    $('chg-title').textContent = histTitle;
    $('btn-done-changelog').textContent = t(STR.CLOSE);

    $('exit-title').textContent = t(STR.EXIT_CONFIRM_TITLE);
    $('exit-body').textContent = t(STR.EXIT_CONFIRM_BODY);
    $('btn-exit-continue').textContent = t(STR.CONTINUE);
    $('btn-exit-confirm').textContent = t(STR.EXIT);

    renderCategories();
    renderVehicles();
    renderChangelog();
  }

  function renderCategories() {
    const raw = Module.ccall('ds_get_categories_json', 'string', [], []);
    const cats = JSON.parse(raw);
    const grid = $('category-grid');
    grid.innerHTML = '';
    const soonText = t(STR.COMING_SOON);

    for (const c of cats) {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = `cat-card ${c.available ? 'active' : 'disabled'}`;
      btn.disabled = !c.available;
      btn.innerHTML = `
        <div class="cat-code">${c.label}</div>
        <div class="cat-desc">${c.desc}</div>
        <span class="cat-badge">${c.available ? 'v0.1.0' : soonText}</span>
      `;
      if (c.available) {
        btn.addEventListener('click', () => {
          audio.ensure();
          showScreen(1);
        });
      }
      grid.appendChild(btn);
    }
  }

  function renderVehicles() {
    const langCode = LANG_CODES[Module._ds_get_lang()] || 'en';
    const list = $('vehicle-list');
    list.innerHTML = '';

    for (const v of vehicleCatalog) {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = `veh-card ${v.id === selectedVehicleId ? 'selected' : ''}`;
      const rgb = v.body_rgb || [0.2, 0.45, 0.8];
      const sw = `rgb(${Math.round(rgb[0] * 255)}, ${Math.round(rgb[1] * 255)}, ${Math.round(rgb[2] * 255)})`;
      const name = (v.name && (v.name[langCode] || v.name.en)) || v.id;
      const desc = (v.description && (v.description[langCode] || v.description.en)) || '';
      btn.innerHTML = `
        <div class="veh-swatch" style="background:${sw}"></div>
        <div>
          <div class="veh-title">${name}</div>
          <div class="veh-meta">${v.power_kw} kW · ${v.length_m} m · ${v.mass_kg} kg</div>
          <div class="veh-meta">${desc}</div>
        </div>
      `;
      btn.addEventListener('click', () => {
        audio.ensure();
        selectedVehicleId = v.id;
        Module.ccall('ds_select_vehicle', null, ['string'], [v.id]);
        saveSettings();
        renderVehicles();
      });
      list.appendChild(btn);
    }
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
      h3.textContent = title;
      head.appendChild(h3);
      if (isCurrent) {
        const badge = document.createElement('span');
        badge.className = 'ver-badge-current';
        badge.textContent = curLabel;
        head.appendChild(badge);
      }
      const pre = document.createElement('pre');
      pre.textContent = body;
      el.append(head, pre);
      container.appendChild(el);
    }
  }

  function syncRenderPaused() {
    if (!ready || !Module._ds_set_render_paused) return;
    const modalOpen = !$('modal-settings').classList.contains('hidden') ||
      !$('modal-changelog').classList.contains('hidden');
    Module._ds_set_render_paused(modalOpen ? 1 : 0);
  }

  function setMinimapExpanded(on) {
    minimapExpanded = !!on;
    if (ready && Module._ds_set_minimap_expanded) {
      Module._ds_set_minimap_expanded(minimapExpanded ? 1 : 0);
    }
    $('minimap-zoom-bar').classList.toggle('hidden', !minimapExpanded);
    $('btn-minimap-hit').classList.toggle('hidden', minimapExpanded);
    $('hud-cluster').classList.toggle('hidden', minimapExpanded);
    $('btn-hud-map').classList.toggle('active', minimapExpanded);
  }

  function showScreen(screenId) {
    if (!ready) return;
    currentScreen = screenId;
    if (screenId !== 2 && minimapExpanded) setMinimapExpanded(false);
    Module._ds_set_screen(screenId);
    $('screen-category').classList.toggle('hidden', screenId !== 0);
    $('screen-vehicle').classList.toggle('hidden', screenId !== 1);
    $('hud-root').classList.toggle('hidden', screenId !== 2);
  }

  function requestInitialGps() {
    const isMobile = window.matchMedia('(pointer: coarse)').matches ||
      /Android|iPhone|iPad|iPod|Mobile/i.test(navigator.userAgent);
    if (isMobile && navigator.geolocation) {
      navigator.geolocation.getCurrentPosition(
        (pos) => {
          Module._ds_on_gps_position(pos.coords.latitude, pos.coords.longitude);
        },
        () => {
          Module._ds_on_gps_fallback();
        },
        { enableHighAccuracy: true, timeout: 7000, maximumAge: 15000 }
      );
    } else {
      Module._ds_on_gps_fallback();
    }
  }

  function setupBackButtonGuard() {
    try {
      history.pushState({ dsGuard: true }, '', window.location.href);
      window.addEventListener('popstate', () => {
        // Intercept smartphone Back button: close zoomed minimap or modals before exit confirmation
        history.pushState({ dsGuard: true }, '', window.location.href);
        if (minimapExpanded) {
          setMinimapExpanded(false);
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

  function pushAnalogInput() {
    if (!ready) return;
    const throttle = (keys.has('KeyW') || keys.has('ArrowUp') || touch.gas) ? 1.0 : 0.0;
    const brake = (keys.has('KeyS') || keys.has('ArrowDown') || touch.brake) ? 1.0 : 0.0;
    let steer = 0.0;
    if (keys.has('KeyA') || keys.has('ArrowLeft') || touch.left) steer += 1.0;
    if (keys.has('KeyD') || keys.has('ArrowRight') || touch.right) steer -= 1.0;
    const horn = (keys.has('KeyH') || touch.horn) ? 1 : 0;
    Module._ds_input_analog(throttle, brake, steer, horn);
  }

  function bindTouchHold(el, field) {
    if (!el) return;
    const set = (on) => {
      audio.ensure();
      touch[field] = on;
      el.classList.toggle('pressed', on);
      pushAnalogInput();
    };
    el.addEventListener('pointerdown', (e) => { e.preventDefault(); el.setPointerCapture(e.pointerId); set(true); });
    el.addEventListener('pointerup', (e) => { e.preventDefault(); set(false); });
    el.addEventListener('pointercancel', () => set(false));
  }

  function wireControlsAndUI() {
    // Keyboard controls (capture phase so map M/Esc and driving keys work reliably across layouts)
    document.addEventListener('keydown', (e) => {
      if (!ready) return;
      if (['INPUT', 'SELECT', 'TEXTAREA'].includes(document.activeElement?.tagName)) return;
      if (e.code === 'Escape' || e.key === 'Escape') {
        if (minimapExpanded) { setMinimapExpanded(false); return; }
        if (!$('modal-changelog').classList.contains('hidden')) { $('modal-changelog').classList.add('hidden'); syncRenderPaused(); return; }
        if (!$('modal-settings').classList.contains('hidden')) { $('modal-settings').classList.add('hidden'); syncRenderPaused(); return; }
      }
      const isMapKey = e.code === 'KeyM' || e.key === 'm' || e.key === 'M' || e.key === 'ь' || e.key === 'Ь';
      if (!e.repeat && isMapKey) {
        e.preventDefault();
        if (minimapExpanded) setMinimapExpanded(false);
        else if (currentScreen === 2 || !$('hud-root').classList.contains('hidden')) setMinimapExpanded(true);
        return;
      }
      try { audio.ensure(); } catch (_) {}
      if (!e.repeat) {
        if (e.code === 'Space' || e.key === ' ') { e.preventDefault(); Module._ds_action_handbrake(); }
        else if (e.code === 'KeyQ') Module._ds_action_blinker_left();
        else if (e.code === 'KeyE') Module._ds_action_blinker_right();
        else if (e.code === 'KeyX') Module._ds_action_hazard();
        else if (e.code === 'KeyL') Module._ds_action_low_beam();
        else if (e.code === 'KeyK') Module._ds_action_high_beam();
        else if (e.code === 'KeyT') Module._ds_action_cruise();
        else if (e.code === 'Equal' || e.code === 'BracketRight') Module._ds_action_cruise_adj(5.0);
        else if (e.code === 'Minus' || e.code === 'BracketLeft') Module._ds_action_cruise_adj(-5.0);
        else if (e.code === 'KeyC') { Module._ds_action_cycle_camera(); saveSettings(); }
      }
      if (['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Space'].includes(e.code)) {
        e.preventDefault();
      }
      keys.add(e.code);
      pushAnalogInput();
    }, true);

    window.addEventListener('keyup', (e) => {
      keys.delete(e.code);
      pushAnalogInput();
    });

    window.addEventListener('blur', () => {
      keys.clear();
      touch.left = touch.right = touch.gas = touch.brake = touch.horn = false;
      pushAnalogInput();
    });

    // Multi-touch steering & pedals
    bindTouchHold($('touch-steer-l'), 'left');
    bindTouchHold($('touch-steer-r'), 'right');
    bindTouchHold($('touch-gas'), 'gas');
    bindTouchHold($('touch-brake'), 'brake');
    bindTouchHold($('act-horn'), 'horn');

    // Quick HUD action chips
    $('act-bl').addEventListener('click', () => { audio.ensure(); Module._ds_action_blinker_left(); });
    $('act-br').addEventListener('click', () => { audio.ensure(); Module._ds_action_blinker_right(); });
    $('act-haz').addEventListener('click', () => { audio.ensure(); Module._ds_action_hazard(); });
    $('act-low').addEventListener('click', () => { audio.ensure(); Module._ds_action_low_beam(); });
    $('act-high').addEventListener('click', () => { audio.ensure(); Module._ds_action_high_beam(); });
    $('act-cruise').addEventListener('click', () => { audio.ensure(); Module._ds_action_cruise(); });
    $('act-hb').addEventListener('click', () => { audio.ensure(); Module._ds_action_handbrake(); });
    $('act-cam').addEventListener('click', () => { audio.ensure(); Module._ds_action_cycle_camera(); saveSettings(); });

    // Navigation & Minimap enlarge buttons
    $('btn-back-cat').addEventListener('click', () => showScreen(0));
    $('btn-start-drive').addEventListener('click', () => { audio.ensure(); showScreen(2); });
    $('btn-hud-menu').addEventListener('click', () => showScreen(0));
    $('btn-minimap-hit').addEventListener('click', () => setMinimapExpanded(true));
    $('btn-hud-map').addEventListener('click', () => setMinimapExpanded(!minimapExpanded));
    $('btn-close-minimap-zoom').addEventListener('click', () => setMinimapExpanded(false));
    $('canvas').addEventListener('click', () => { if (minimapExpanded) setMinimapExpanded(false); });

    // Settings modal
    const openSettings = () => {
      const s = JSON.parse(Module.ccall('ds_get_settings_json', 'string', [], []));
      $('sel-lang').value = String(Module._ds_get_lang());
      $('sel-time-mode').value = String(s.time_mode);
      $('rng-hour').value = String(s.manual_hour);
      $('val-hour').textContent = formatHour(s.manual_hour);
      $('manual-hour-row').classList.toggle('hidden', s.time_mode !== 2);
      $('sel-cam-mode').value = String(s.camera_mode);
      $('chk-audio').checked = !!s.audio_enabled;
      $('modal-settings').classList.remove('hidden');
      syncRenderPaused();
    };
    const closeSettings = () => {
      $('modal-settings').classList.add('hidden');
      syncRenderPaused();
    };

    $('btn-settings-cat').addEventListener('click', openSettings);
    $('btn-settings-veh').addEventListener('click', openSettings);
    $('btn-hud-settings').addEventListener('click', openSettings);
    $('btn-close-settings').addEventListener('click', closeSettings);
    $('btn-done-settings').addEventListener('click', closeSettings);

    $('sel-lang').addEventListener('change', (e) => {
      Module._ds_set_lang(parseInt(e.target.value, 10));
      saveSettings();
      refreshI18nUI();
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
    $('chk-audio').addEventListener('change', (e) => {
      audioEnabled = e.target.checked;
      Module._ds_set_audio_enabled(audioEnabled ? 1 : 0);
      saveSettings();
    });

    // What's new / Version history modal (also accessible from Settings & clicking version badges)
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
    $('btn-whats-new-cat').addEventListener('click', openChg);
    $('btn-whats-new-veh').addEventListener('click', openChg);
    $('btn-hud-changelog').addEventListener('click', openChg);
    $('cat-version-badge').addEventListener('click', openChg);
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
    function tick() {
      if (ready) {
        const hud = JSON.parse(Module.ccall('ds_get_hud_json', 'string', [], []));
        const driving = hud.screen === 2;
        audio.update(hud.rpm, driving, hud.horn, hud.click);

        if (driving) {
          $('hud-speed').textContent = Math.round(hud.speed_kmh);
          $('hud-gear').textContent = hud.gear;
          $('hud-gear-num').textContent = hud.gear === 'D' ? String(hud.gear_num) : '';
          $('hud-street').textContent = hud.street || 'Baunatal';

          // Permanent, unmistakably visible Handbrake indicator
          $('hud-handbrake-banner').classList.toggle('hidden', !hud.handbrake);
          $('act-hb').classList.toggle('active', hud.handbrake);

          // Tempomat pill
          $('hud-cruise-pill').classList.toggle('hidden', !hud.cruise_on);
          $('hud-cruise-val').textContent = `${Math.round(hud.cruise_kmh)} ${t(STR.SPEED_UNIT_KMH)}`;
          $('act-cruise').classList.toggle('active', hud.cruise_on);

          // Lighting indicators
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

          const noticeEl = $('hud-notice');
          if (hud.notice) {
            noticeEl.textContent = hud.notice;
            noticeEl.classList.remove('hidden');
          } else {
            noticeEl.classList.add('hidden');
          }
        }
      }
      requestAnimationFrame(tick);
    }
    requestAnimationFrame(tick);
  }

  const ASSET_VER = '0.1.0-5';

  window.Module = {
    canvas: $('canvas'),
    locateFile(path) {
      return `${path}?v=${ASSET_VER}`;
    },
    async onRuntimeInitialized() {
      ready = true;
      syncUtcClock();
      setInterval(syncUtcClock, 30000);

      // Load saved player settings from localStorage (or detect browser language on first visit)
      try {
        const saved = localStorage.getItem(STORAGE_KEY);
        if (saved) {
          Module.ccall('ds_load_settings_json', null, ['string'], [saved]);
          const parsed = JSON.parse(saved);
          if (parsed.selected_vehicle) selectedVehicleId = parsed.selected_vehicle;
          if (typeof parsed.audio_enabled === 'boolean') audioEnabled = parsed.audio_enabled;
        } else {
          const navLang = (navigator.language || 'en').slice(0, 2).toLowerCase();
          const idx = LANG_CODES.indexOf(navLang);
          if (idx >= 0) Module._ds_set_lang(idx);
        }
      } catch (_) {}

      // Load modular external vehicle catalog
      try {
        const res = await fetch('assets/vehicles/catalog.json');
        if (res.ok) {
          const cat = await res.json();
          vehicleCatalog = cat.vehicles || [];
        }
      } catch (_) {}

      wireControlsAndUI();
      setupBackButtonGuard();
      refreshI18nUI();
      requestInitialGps();

      $('boot-overlay').classList.add('hidden');
      showScreen(0);
      startHudPollLoop();
    },
  };
})();
