// SPDX-License-Identifier: AGPL-3.0-only
// DriveSim 2: Your Streets — Offline-First PWA Service Worker (v0.8.0)
// Caches the C23/WASM app shell, vehicle assets, TheoryExamPacks, .dsmt map tiles (HVBG DGM1/LoD2/PTST/PTSH),
// and HVBG DOP20 .webp aerial ground textures so driving, tours, and theory exams work seamlessly offline.

const SHELL_CACHE = 'drivesim-shell-v0.8.0-2';
const DATA_CACHE = 'drivesim-tiles-v0.6.7';
const ASSET_VER = '0.8.0-2';

const PRECACHE_URLS = [
  './',
  './index.html',
  `./style.css?v=${ASSET_VER}`,
  `./glue.js?v=${ASSET_VER}`,
  `./drivesim.js?v=${ASSET_VER}`,
  `./drivesim.wasm?v=${ASSET_VER}`,
  './manifest.webmanifest',
  `./assets/vehicles/catalog.json?v=${ASSET_VER}`,
  `./assets/rules/DE/profile.json?v=${ASSET_VER}`,
  `./assets/signs/DE/atlas.png?v=${ASSET_VER}`,
  `./assets/signs/DE/signs.json?v=${ASSET_VER}`,
  `./assets/exams/DE/B/pack.json?v=${ASSET_VER}`,
  `./assets/textures/facade_de.png?v=${ASSET_VER}`,
  `./assets/textures/roof_tiles_de.png?v=${ASSET_VER}`,
];

self.addEventListener('install', (event) => {
  event.waitUntil(
    caches.open(SHELL_CACHE)
      .then((cache) => Promise.allSettled(
        PRECACHE_URLS.map((url) => cache.add(new Request(url, { cache: 'reload' })))
      ))
      .then(() => self.skipWaiting())
  );
});

self.addEventListener('activate', (event) => {
  const keep = new Set([SHELL_CACHE, DATA_CACHE]);
  event.waitUntil(
    caches.keys()
      .then((names) => Promise.all(
        names.filter((n) => n.startsWith('drivesim-') && !keep.has(n)).map((n) => caches.delete(n))
      ))
      .then(() => self.clients.claim())
  );
});

function isMapStoreRequest(url) {
  return url.pathname.endsWith('.dsmt') ||
    url.pathname.endsWith('.webp') ||
    url.pathname.endsWith('.dsrg') ||
    url.pathname.endsWith('/search_index.json') ||
    url.pathname.endsWith('/manifest.json');
}

function isSlippyTileRequest(url) {
  return url.hostname === 'tile.openstreetmap.org' ||
    url.hostname === 'server.arcgisonline.com';
}

self.addEventListener('fetch', (event) => {
  const req = event.request;
  if (req.method !== 'GET') return;

  const url = new URL(req.url);
  if (url.protocol !== 'http:' && url.protocol !== 'https:') return;

  // Live weather telemetry is network-only; C23 weather stays resilient offline.
  if (url.hostname === 'api.open-meteo.com') return;

  // Navigation requests: network-first, fallback to cached app shell when offline.
  if (req.mode === 'navigate') {
    event.respondWith(
      fetch(req)
        .then((res) => {
          if (res && res.ok) {
            const copy = res.clone();
            caches.open(SHELL_CACHE).then((c) => c.put('./index.html', copy)).catch(() => {});
          }
          return res;
        })
        .catch(() => caches.match('./index.html').then((r) => r || caches.match('./')))
    );
    return;
  }

  // .dsmt map tiles (with PTST real transit data), routing graph, search index & slippy map tiles:
  // Cache-first for instant offline playback and low bandwidth.
  if (isMapStoreRequest(url) || isSlippyTileRequest(url)) {
    event.respondWith(
      caches.open(DATA_CACHE).then((cache) =>
        cache.match(req).then((cached) => {
          if (cached) return cached;
          return fetch(req).then((res) => {
            if (res && (res.ok || res.type === 'opaque')) {
              cache.put(req, res.clone()).catch(() => {});
            }
            return res;
          });
        })
      )
    );
    return;
  }

  // Same-origin app shell, WASM, GLB vehicle meshes & textures: cache-first with network fallback.
  if (url.origin === self.location.origin) {
    const targetCache = url.pathname.includes('/assets/') ? DATA_CACHE : SHELL_CACHE;
    event.respondWith(
      caches.match(req).then((cached) => {
        if (cached) return cached;
        return fetch(req).then((res) => {
          if (res && res.ok) {
            const copy = res.clone();
            caches.open(targetCache).then((c) => c.put(req, copy)).catch(() => {});
          }
          return res;
        });
      })
    );
  }
});
