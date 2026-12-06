// SPDX-License-Identifier: AGPL-3.0-only
// DriveSim 2: Your Streets — Thin browser API glue for C23/WASM

window.Module = {
  canvas: document.getElementById('canvas'),
  onRuntimeInitialized() {
    const title = Module.ccall('ds_get_i18n', 'string', ['number', 'number'], [0, 0]);
    const version = Module.ccall('ds_get_version', 'string', [], []);
    document.title = title;
    const h1 = document.getElementById('app-title');
    const st = document.getElementById('app-status');
    if (h1) h1.textContent = title;
    if (st) st.textContent = `v${version} · C23 + WebGL2 initialized`;
  },
};
