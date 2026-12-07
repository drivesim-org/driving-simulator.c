/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Procedural C23 Emissive LED Matrix Font & Transit Sign Rasterizer */

#ifndef DRIVESIM_RENDER_LED_FONT_H
#define DRIVESIM_RENDER_LED_FONT_H

#include "core/types.h"

#define DS_LED_ATLAS_W    512
#define DS_LED_ATLAS_H    256
#define DS_LED_SLOT_H     24
#define DS_LED_FRONT_W    384
#define DS_LED_REAR_W     128

#define DS_DFI_SLOT_W     384
#define DS_DFI_SLOT_H     96
#define DS_DFI_MAX_SLOTS  12
#define DS_DFI_ATLAS_H    (DS_DFI_SLOT_H * DS_DFI_MAX_SLOTS)

typedef struct {
    const char *line_ref;
    const char *destination;
    uint16_t eta_min;   /* 0 => "SOFORT", >0 => "<N> MIN" */
    bool is_tram;
    bool live_tracked;
} ds_led_dfi_row_t;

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

/* Rasterize an authentic German NVV/KVG electronic Haltestelle departure display (DFI)
 * showing the stop name, live HH:MM clock, and up to 3 synchronized departure rows
 * (line number, destination, countdown in minutes / SOFORT) into an RGBA8 buffer (384x96).
 */
void ds_led_rasterize_dfi(
    const char *stop_name,
    uint8_t hour,
    uint8_t min,
    const ds_led_dfi_row_t *rows,
    int row_count,
    uint8_t *out_rgba,
    int w,
    int h
);

#endif /* DRIVESIM_RENDER_LED_FONT_H */
