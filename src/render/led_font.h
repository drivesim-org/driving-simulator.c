/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Procedural C23 Emissive LED Matrix Font & Transit Sign Rasterizer */

#ifndef DRIVESIM_RENDER_LED_FONT_H
#define DRIVESIM_RENDER_LED_FONT_H

#include "core/types.h"

#define DS_LED_ATLAS_W   512
#define DS_LED_ATLAS_H   256
#define DS_LED_SLOT_H    24
#define DS_LED_FRONT_W   384
#define DS_LED_REAR_W    128

/* Rasterize a transit vehicle's front LED destination display (large route ref + destination)
 * into an RGBA8 pixel buffer of dimensions (w x h) — typically 384x24.
 */
void ds_led_rasterize_front(
    const char *line_ref,
    const char *destination,
    bool is_tram,
    uint8_t *out_rgba,
    int w,
    int h
);

/* Rasterize a transit vehicle's rear LED route-number display (large centered route ref)
 * into an RGBA8 pixel buffer of dimensions (w x h) — typically 128x24.
 */
void ds_led_rasterize_rear(
    const char *line_ref,
    bool is_tram,
    uint8_t *out_rgba,
    int w,
    int h
);

#endif /* DRIVESIM_RENDER_LED_FONT_H */
