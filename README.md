# DriveSim 2: Your Streets

A 100% FOSS 3D web driving simulator written in pure **C23** compiled to **WebAssembly (WASM)** and **WebGL2**, designed for learning real-world traffic rules (starting with Germany's **StVO**) and preparing for theoretical and practical driving exams on real OpenStreetMap streets.

- **Localized Titles:**
  - EN: *DriveSim 2: Your Streets*
  - DE: *DriveSim 2: Deine Straßen*
  - RU: *DriveSim 2: Твои Улицы*
  - ES: *DriveSim 2: Tus Calles*
  - FR: *DriveSim 2: Tes Rues*
- **License:** Strictly **AGPL-3.0-only** (`GNU Affero General Public License v3.0 only`). Third-party single-header libraries under `third_party/` use compatible permissive open-source licenses (see `third_party/THIRD_PARTY_LICENSES.md`).
- **Live Demo (C23/WASM):** `https://c.drivesim.org`

## Architecture Overview

- **Language & Graphics:** ISO C23 (`-std=c23`), Emscripten → WebAssembly, raw WebGL2 (`<GLES3/gl3.h>` + `<emscripten/html5.h>`).
- **Thin JS Glue (`web/glue.js`):** Restricted strictly to browser APIs unavailable directly from WASM (Geolocation, `localStorage`, `history.pushState`/`popstate`, multi-touch/on-screen controls, Web Audio, Web Speech, Gamepad) and reflecting C23 state onto the light-theme UI shell.
- **Two-Layer Map Architecture:**
  1. **Static 3D Map Tiles (`.dsmt` v1):** Built in GitHub Actions by `tools/map-builder` from OpenStreetMap data using global WGS84 / Slippy Map addressing (`z = 15`) and local ENU metric coordinates. Hosted on GitHub Pages with CORS.
  2. **Live Real-Time Layer (v0.4.0+):** Dynamic weather (Clear, Fog, Rain, Snow/Ice & Open-Meteo live telemetry with surface grip physics), German RSA 21 roadworks (*Baustellen*), and public transit (NVV City Buses & KVG Kassel Trams) with StVO § 17 & § 20 enforcement.
- **Extensibility from Day 1:**
  - Global Slippy Map tiling (`Baunatal → Hesse → Germany → World`).
  - Modular country rule profiles (`assets/rules/<ISO>/profile.json`, `assets/signs/<ISO>/`).
  - Full license category registry (`AM/A1/A2/A`, `B`, `BE`, `C1/C`, `C1E/CE`, `D1/D`, `D1E/DE`, `L/T`), with `B` (passenger cars), `BE` (articulated tandem trailer), and `C1/C` (12t cab-over box truck) plus interactive German *Grundfahraufgaben* (parallel & 90° bay parking, emergency braking, 3-point U-turn) playable in `v0.5.0`.
  - Replaceable external 3D vehicle packages (`assets/vehicles/<id>/model.glb` + `vehicle.json`) loaded via `cgltf` without recompiling the engine.
  - Modular theory exam pack interface (`src/exam/exam_pack.h`, `assets/exams/<ISO>/<category>/`).

## Building (CI-First)

All production builds, native unit tests, map tile builds, and deployments run in **GitHub Actions**:

- **Native C23 unit tests (Clang + ASan/UBSan):**
  ```bash
  cmake -B build -DCMAKE_C_COMPILER=clang -DDRIVESIM_SANITIZERS=ON
  cmake --build build
  ctest --test-dir build --output-on-failure
  ```
- **WebAssembly (Emscripten):**
  ```bash
  emcmake cmake -B build-wasm -DCMAKE_BUILD_TYPE=Release
  cmake --build build-wasm
  ```

## License

Copyright (C) 2026 DriveSim Contributors.

This program is free software: you can redistribute it and/or modify it under the terms of the **GNU Affero General Public License, version 3 only**, as published by the Free Software Foundation. See [LICENSE](LICENSE) for full terms.
