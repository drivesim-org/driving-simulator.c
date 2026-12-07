/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Procedural C23 Emissive LED Matrix Font & Transit Sign Rasterizer */

#include "render/led_font.h"

#include <string.h>

/* Compact 5x7 LED dot-matrix font (each uint8_t is 1 row, bits 4..0 = left..right). */
typedef struct {
    uint32_t codepoint;
    uint8_t rows[7];
} ds_led_glyph_t;

static const ds_led_glyph_t DS_LED_GLYPHS[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
    {'/', {0x01, 0x02, 0x04, 0x04, 0x08, 0x10, 0x10}},
    {'+', {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}},
    {':', {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}},
    {'(', {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}},
    {')', {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}},
    {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'D', {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
    {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'J', {0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
    /* German Umlauts & Eszett (Unicode codepoints) */
    {0x00C4U, {0x0A, 0x00, 0x0E, 0x11, 0x1F, 0x11, 0x11}}, /* Ä */
    {0x00D6U, {0x0A, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E}}, /* Ö */
    {0x00DCU, {0x0A, 0x00, 0x11, 0x11, 0x11, 0x11, 0x0E}}, /* Ü */
    {0x00DFU, {0x0E, 0x11, 0x12, 0x1C, 0x12, 0x11, 0x1E}}, /* ß */
};

static uint32_t next_utf8_upper(const char **p) {
    const unsigned char *s = (const unsigned char *)(*p);
    if (s == nullptr || *s == 0U) return 0U;
    uint32_t cp = 0U;
    if ((s[0] & 0x80U) == 0U) {
        cp = s[0];
        *p += 1;
    } else if ((s[0] & 0xE0U) == 0xC0U && (s[1] & 0xC0U) == 0x80U) {
        cp = ((uint32_t)(s[0] & 0x1FU) << 6) | (uint32_t)(s[1] & 0x3FU);
        *p += 2;
    } else if ((s[0] & 0xF0U) == 0xE0U && s[1] != 0U && s[2] != 0U) {
        cp = ((uint32_t)(s[0] & 0x0FU) << 12) | ((uint32_t)(s[1] & 0x3FU) << 6) | (uint32_t)(s[2] & 0x3FU);
        *p += 3;
    } else {
        cp = ' ';
        *p += 1;
    }

    if (cp >= 'a' && cp <= 'z') cp = cp - 'a' + 'A';
    else if (cp == 0x00E4U) cp = 0x00C4U; /* ä -> Ä */
    else if (cp == 0x00F6U) cp = 0x00D6U; /* ö -> Ö */
    else if (cp == 0x00FCU) cp = 0x00DCU; /* ü -> Ü */
    else if (cp == 0x2013U || cp == 0x2014U) cp = '-';
    return cp;
}

static const uint8_t *find_glyph(uint32_t cp) {
    size_t n = sizeof(DS_LED_GLYPHS) / sizeof(DS_LED_GLYPHS[0]);
    for (size_t i = 0; i < n; ++i) {
        if (DS_LED_GLYPHS[i].codepoint == cp) return DS_LED_GLYPHS[i].rows;
    }
    return DS_LED_GLYPHS[0].rows;
}

static void fill_led_backdrop(uint8_t *rgba, int w, int h) {
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t off = ((size_t)y * (size_t)w + (size_t)x) * 4U;
            bool border = (x == 0 || y == 0 || x == w - 1 || y == h - 1);
            bool unlit_dot = !border && ((x % 2) == 1) && ((y % 2) == 1);
            rgba[off + 0] = border ? 18U : (unlit_dot ? 24U : 10U);
            rgba[off + 1] = border ? 20U : (unlit_dot ? 24U : 12U);
            rgba[off + 2] = border ? 26U : (unlit_dot ? 28U : 16U);
            rgba[off + 3] = 255U;
        }
    }
}

static void put_led_dot(
    uint8_t *rgba,
    int w,
    int h,
    int px,
    int py,
    int sx,
    int sy,
    bool is_tram
) {
    /* Warm German amber-orange LED diode palette (Mobitec/Lawo style) */
    uint8_t core_r = 255U;
    uint8_t core_g = is_tram ? 236U : 224U;
    uint8_t core_b = is_tram ? 112U : 82U;
    uint8_t halo_r = 255U;
    uint8_t halo_g = is_tram ? 172U : 154U;
    uint8_t halo_b = 18U;

    for (int dy = 0; dy < sy; ++dy) {
        int yy = py + dy;
        if (yy < 1 || yy >= h - 1) continue;
        for (int dx = 0; dx < sx; ++dx) {
            int xx = px + dx;
            if (xx < 1 || xx >= w - 1) continue;
            bool is_core = (sx <= 2 && sy <= 2) ||
                (dx > 0 && dx < sx - 1 && dy > 0 && dy < sy - 1) ||
                (dx == sx / 2 && dy == sy / 2);
            size_t off = ((size_t)yy * (size_t)w + (size_t)xx) * 4U;
            rgba[off + 0] = is_core ? core_r : halo_r;
            rgba[off + 1] = is_core ? core_g : halo_g;
            rgba[off + 2] = is_core ? core_b : halo_b;
            rgba[off + 3] = 255U;
        }
    }
}

static int count_utf8_chars(const char *text) {
    if (text == nullptr) return 0;
    int cnt = 0;
    const char *p = text;
    while (*p != '\0') {
        (void)next_utf8_upper(&p);
        cnt++;
    }
    return cnt;
}

static void draw_led_text(
    uint8_t *rgba,
    int w,
    int h,
    int start_x,
    int start_y,
    int max_x,
    int sx,
    int sy,
    int gap_px,
    const char *text,
    bool is_tram
) {
    if (text == nullptr) return;
    int cx = start_x;
    int adv = 5 * sx + gap_px;
    const char *p = text;
    while (*p != '\0' && cx + 5 * sx <= max_x) {
        uint32_t cp = next_utf8_upper(&p);
        const uint8_t *rows = find_glyph(cp);
        for (int r = 0; r < 7; ++r) {
            uint8_t bits = rows[r];
            for (int c = 0; c < 5; ++c) {
                if ((bits & (1U << (4 - c))) != 0U) {
                    put_led_dot(rgba, w, h, cx + c * sx, start_y + r * sy, sx, sy, is_tram);
                }
            }
        }
        cx += adv;
    }
}

void ds_led_rasterize_front(
    const char *line_ref,
    const char *destination,
    bool is_tram,
    uint8_t *out_rgba,
    int w,
    int h
) {
    if (out_rgba == nullptr || w < 32 || h < 12) return;
    fill_led_backdrop(out_rgba, w, h);

    const char *ref = (line_ref != nullptr && line_ref[0] != '\0') ? line_ref : (is_tram ? "5" : "51");
    const char *dst = (destination != nullptr && destination[0] != '\0') ? destination : "BAUNATAL";

    int ref_len = count_utf8_chars(ref);
    int ref_zone_w = (w >= 256) ? (w * 27 / 100) : (w * 34 / 100);
    int ref_sx = (ref_len <= 3) ? 3 : 2;
    int ref_sy = (h >= 23) ? 3 : 2;
    int ref_gap = (ref_sx >= 3) ? 3 : 2;
    int ref_px_w = ref_len * (5 * ref_sx + ref_gap) - ref_gap;
    while (ref_sx > 1 && ref_px_w > ref_zone_w - 8) {
        ref_sx--;
        ref_gap = 2;
        ref_px_w = ref_len * (5 * ref_sx + ref_gap) - ref_gap;
    }
    int ref_x = (ref_zone_w - ref_px_w) / 2;
    if (ref_x < 4) ref_x = 4;
    int ref_y = (h - 7 * ref_sy) / 2;
    if (ref_y < 1) ref_y = 1;

    draw_led_text(out_rgba, w, h, ref_x, ref_y, ref_zone_w - 2, ref_sx, ref_sy, ref_gap, ref, is_tram);

    /* Subtle dark separator bar between route number and destination headsign */
    int div_x = ref_zone_w + 2;
    if (div_x > 2 && div_x < w - 8) {
        for (int y = 2; y < h - 2; ++y) {
            size_t off = ((size_t)y * (size_t)w + (size_t)div_x) * 4U;
            out_rgba[off + 0] = 52U;
            out_rgba[off + 1] = 36U;
            out_rgba[off + 2] = 14U;
            out_rgba[off + 3] = 255U;
        }
    }

    int dst_x = div_x + 7;
    int dst_avail = w - dst_x - 4;
    int dst_len = count_utf8_chars(dst);
    int dst_sx = 2;
    int dst_sy = (h >= 18) ? 2 : 1;
    int dst_gap = 2;
    if (dst_len * (5 * dst_sx + dst_gap) > dst_avail) {
        dst_sx = 1;
        dst_gap = 2;
    }
    int dst_y = (h - 7 * dst_sy) / 2;
    if (dst_y < 1) dst_y = 1;
    draw_led_text(out_rgba, w, h, dst_x, dst_y, w - 4, dst_sx, dst_sy, dst_gap, dst, is_tram);
}

void ds_led_rasterize_rear(
    const char *line_ref,
    bool is_tram,
    uint8_t *out_rgba,
    int w,
    int h
) {
    if (out_rgba == nullptr || w < 16 || h < 12) return;
    fill_led_backdrop(out_rgba, w, h);

    const char *ref = (line_ref != nullptr && line_ref[0] != '\0') ? line_ref : (is_tram ? "5" : "51");
    int ref_len = count_utf8_chars(ref);
    int sx = (ref_len <= 3) ? 3 : 2;
    int sy = (h >= 23) ? 3 : 2;
    int gap = (sx >= 3) ? 4 : 2;
    int px_w = ref_len * (5 * sx + gap) - gap;
    while (sx > 1 && px_w > w - 8) {
        sx--;
        gap = 2;
        px_w = ref_len * (5 * sx + gap) - gap;
    }
    int x0 = (w - px_w) / 2;
    if (x0 < 3) x0 = 3;
    int y0 = (h - 7 * sy) / 2;
    if (y0 < 1) y0 = 1;

    draw_led_text(out_rgba, w, h, x0, y0, w - 3, sx, sy, gap, ref, is_tram);
}

static void put_led_dot_rgb(
    uint8_t *rgba,
    int w,
    int h,
    int px,
    int py,
    int sx,
    int sy,
    uint8_t core_r, uint8_t core_g, uint8_t core_b,
    uint8_t halo_r, uint8_t halo_g, uint8_t halo_b
) {
    for (int dy = 0; dy < sy; ++dy) {
        int yy = py + dy;
        if (yy < 1 || yy >= h - 1) continue;
        for (int dx = 0; dx < sx; ++dx) {
            int xx = px + dx;
            if (xx < 1 || xx >= w - 1) continue;
            bool is_core = (sx <= 2 && sy <= 2) ||
                (dx > 0 && dx < sx - 1 && dy > 0 && dy < sy - 1) ||
                (dx == sx / 2 && dy == sy / 2);
            size_t off = ((size_t)yy * (size_t)w + (size_t)xx) * 4U;
            rgba[off + 0] = is_core ? core_r : halo_r;
            rgba[off + 1] = is_core ? core_g : halo_g;
            rgba[off + 2] = is_core ? core_b : halo_b;
            rgba[off + 3] = 255U;
        }
    }
}

static void draw_led_text_rgb(
    uint8_t *rgba,
    int w,
    int h,
    int start_x,
    int start_y,
    int max_x,
    int sx,
    int sy,
    int gap_px,
    const char *text,
    uint8_t cr, uint8_t cg, uint8_t cb,
    uint8_t hr, uint8_t hg, uint8_t hb
) {
    if (text == nullptr) return;
    int cx = start_x;
    int adv = 5 * sx + gap_px;
    const char *p = text;
    while (*p != '\0' && cx + 5 * sx <= max_x) {
        uint32_t cp = next_utf8_upper(&p);
        const uint8_t *rows = find_glyph(cp);
        for (int r = 0; r < 7; ++r) {
            uint8_t bits = rows[r];
            for (int c = 0; c < 5; ++c) {
                if ((bits & (1U << (4 - c))) != 0U) {
                    put_led_dot_rgb(rgba, w, h, cx + c * sx, start_y + r * sy, sx, sy, cr, cg, cb, hr, hg, hb);
                }
            }
        }
        cx += adv;
    }
}

void ds_led_rasterize_dfi(
    const char *stop_name,
    uint8_t hour,
    uint8_t min,
    const ds_led_dfi_row_t *rows,
    int row_count,
    uint8_t *out_rgba,
    int w,
    int h
) {
    if (out_rgba == nullptr || w < 128 || h < 48) return;
    fill_led_backdrop(out_rgba, w, h);

    /* Authentic NVV/KVG DFI blue-slate top header bar (stop name + HH:MM live clock) */
    int hdr_h = (h >= 88) ? 22 : (h / 4);
    for (int y = 1; y < hdr_h; ++y) {
        for (int x = 1; x < w - 1; ++x) {
            size_t off = ((size_t)y * (size_t)w + (size_t)x) * 4U;
            out_rgba[off + 0] = 12U;
            out_rgba[off + 1] = 48U;
            out_rgba[off + 2] = 92U;
            out_rgba[off + 3] = 255U;
        }
    }
    /* Thin warm amber divider line below header */
    for (int x = 2; x < w - 2; ++x) {
        size_t off = ((size_t)hdr_h * (size_t)w + (size_t)x) * 4U;
        out_rgba[off + 0] = 210U;
        out_rgba[off + 1] = 140U;
        out_rgba[off + 2] = 28U;
        out_rgba[off + 3] = 255U;
    }

    const char *sname = (stop_name != nullptr && stop_name[0] != '\0') ? stop_name : "HALTESTELLE";
    int hdr_y = (hdr_h - 14) / 2;
    if (hdr_y < 2) hdr_y = 2;
    draw_led_text_rgb(
        out_rgba, w, h, 8, hdr_y, w - 82, 2, 2, 2, sname,
        245U, 250U, 255U, 180U, 224U, 255U
    );

    char clk[8];
    clk[0] = (char)('0' + ((hour / 10U) % 10U));
    clk[1] = (char)('0' + (hour % 10U));
    clk[2] = ':';
    clk[3] = (char)('0' + ((min / 10U) % 10U));
    clk[4] = (char)('0' + (min % 10U));
    clk[5] = '\0';
    draw_led_text_rgb(
        out_rgba, w, h, w - 68, hdr_y, w - 6, 2, 2, 2, clk,
        255U, 238U, 150U, 255U, 195U, 64U
    );

    int body_y0 = hdr_h + 4;
    int row_h = (h - body_y0 - 2) / 3;
    if (row_h < 14) row_h = 14;

    if (rows == nullptr || row_count <= 0) {
        draw_led_text(out_rgba, w, h, 10, body_y0 + 3, w - 10, 2, 2, 2, "KEINE ABFAHRTEN", false);
        return;
    }

    int max_rows = (row_count > 3) ? 3 : row_count;
    for (int i = 0; i < max_rows; ++i) {
        const ds_led_dfi_row_t *rw = &rows[i];
        int ry = body_y0 + i * row_h + (row_h - 14) / 2;
        if (ry < hdr_h + 2) ry = hdr_h + 2;

        /* Subtle horizontal LED scanline separator between rows */
        if (i > 0) {
            int sep_y = body_y0 + i * row_h - 1;
            for (int x = 4; x < w - 4; ++x) {
                size_t off = ((size_t)sep_y * (size_t)w + (size_t)x) * 4U;
                out_rgba[off + 0] = 28U;
                out_rgba[off + 1] = 24U;
                out_rgba[off + 2] = 20U;
                out_rgba[off + 3] = 255U;
            }
        }

        const char *ref = (rw->line_ref != nullptr && rw->line_ref[0] != '\0') ? rw->line_ref : "-";
        const char *dst = (rw->destination != nullptr && rw->destination[0] != '\0') ? rw->destination : "BAUNATAL";

        /* Line number column (gold for KVG Tram, bright amber for NVV Bus) */
        draw_led_text(out_rgba, w, h, 8, ry, 68, 2, 2, 2, ref, rw->is_tram);

        /* Destination headsign column */
        int dst_len = count_utf8_chars(dst);
        int dst_sx = (dst_len > 15) ? 1 : 2;
        int dst_gap = (dst_sx == 2) ? 2 : 2;
        draw_led_text(out_rgba, w, h, 72, ry, w - 92, dst_sx, 2, dst_gap, dst, rw->is_tram);

        /* Right-aligned ETA countdown: "SOFORT" or "<N> MIN" */
        char eta_buf[12];
        if (rw->eta_min == 0U) {
            memcpy(eta_buf, "SOFORT", 7U);
        } else {
            uint16_t m = rw->eta_min > 99U ? 99U : rw->eta_min;
            int pos = 0;
            if (m >= 10U) eta_buf[pos++] = (char)('0' + (m / 10U));
            eta_buf[pos++] = (char)('0' + (m % 10U));
            eta_buf[pos++] = ' ';
            eta_buf[pos++] = 'M';
            eta_buf[pos++] = 'I';
            eta_buf[pos++] = 'N';
            eta_buf[pos] = '\0';
        }
        int eta_chars = count_utf8_chars(eta_buf);
        int eta_px = eta_chars * 12 - 2;
        int eta_x = w - 10 - eta_px;
        if (eta_x < w - 88) eta_x = w - 88;
        if (rw->eta_min == 0U) {
            /* Bright luminous green-amber glow when bus/tram is arriving right now ("SOFORT") */
            draw_led_text_rgb(
                out_rgba, w, h, eta_x, ry, w - 4, 2, 2, 2, eta_buf,
                255U, 250U, 155U, 255U, 210U, 45U
            );
        } else {
            draw_led_text(out_rgba, w, h, eta_x, ry, w - 4, 2, 2, 2, eta_buf, rw->is_tram);
        }
    }
}
