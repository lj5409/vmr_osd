/*--------------------------------------------------------------------------------*/
/* vmr_osd_core.c : Pure, OS-independent logic for layout, config & change state  */
/*--------------------------------------------------------------------------------*/

#include "vmr_osd_core.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void VmrConfig_InitDefaults(VmrConfig *cfg)
{
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    for (int i = 0; i < VMR_MAX_STRIP; i++) {
        cfg->strip_osd_enabled[i] = 1;
    }
    for (int i = 0; i < VMR_MAX_BUS; i++) {
        cfg->bus_osd_enabled[i] = 1;
    }
    cfg->auto_hide_ms = 5000;
    cfg->size_preset = VMR_SIZE_STANDARD;
    cfg->position_preset = VMR_POS_BOTTOM_RIGHT;
    cfg->opacity_percent = 90;
    cfg->show_db_value = 1;
    cfg->hide_when_vm_foreground = 1;
}

void VmrConfig_Sanitize(VmrConfig *cfg)
{
    if (!cfg) return;
    for (int i = 0; i < VMR_MAX_STRIP; i++) {
        cfg->strip_osd_enabled[i] = cfg->strip_osd_enabled[i] ? 1 : 0;
    }
    for (int i = 0; i < VMR_MAX_BUS; i++) {
        cfg->bus_osd_enabled[i] = cfg->bus_osd_enabled[i] ? 1 : 0;
    }
    if (cfg->auto_hide_ms != 0 && cfg->auto_hide_ms < 500) {
        cfg->auto_hide_ms = 500;
    }
    if (cfg->auto_hide_ms > 60000) {
        cfg->auto_hide_ms = 60000;
    }
    if (cfg->size_preset < VMR_SIZE_COMPACT || cfg->size_preset > VMR_SIZE_LARGE) {
        cfg->size_preset = VMR_SIZE_STANDARD;
    }
    if (cfg->position_preset < VMR_POS_BOTTOM_RIGHT || cfg->position_preset > VMR_POS_TOP_LEFT) {
        cfg->position_preset = VMR_POS_BOTTOM_RIGHT;
    }
    if (cfg->opacity_percent < 40) {
        cfg->opacity_percent = 40;
    }
    if (cfg->opacity_percent > 100) {
        cfg->opacity_percent = 100;
    }
    cfg->show_db_value = cfg->show_db_value ? 1 : 0;
    cfg->hide_when_vm_foreground = cfg->hide_when_vm_foreground ? 1 : 0;
}

int VmrScaleDpi(int logical_px, int dpi)
{
    if (dpi <= 0) dpi = 96;
    return (logical_px * dpi + 48) / 96;
}

void VmrGetLogicalWindowSize(int size_preset, int *out_w, int *out_h)
{
    int w = 108;
    int h = 300;
    switch (size_preset) {
        case VMR_SIZE_COMPACT:
            w = 88;
            h = 240;
            break;
        case VMR_SIZE_LARGE:
            w = 132;
            h = 360;
            break;
        case VMR_SIZE_STANDARD:
        default:
            w = 108;
            h = 300;
            break;
    }
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
}

void VmrGetScaledWindowSize(int size_preset, int dpi, int *out_w, int *out_h)
{
    int lw = 108, lh = 300;
    VmrGetLogicalWindowSize(size_preset, &lw, &lh);
    if (out_w) *out_w = VmrScaleDpi(lw, dpi);
    if (out_h) *out_h = VmrScaleDpi(lh, dpi);
}

void VmrComputeWindowPos(const VmrRect *work_area, int win_w, int win_h,
                         int margin_px, int pos_preset,
                         int *out_x, int *out_y)
{
    int x = 0, y = 0;
    if (!work_area) {
        if (out_x) *out_x = 0;
        if (out_y) *out_y = 0;
        return;
    }
    if (margin_px < 0) margin_px = 0;

    switch (pos_preset) {
        case VMR_POS_BOTTOM_LEFT:
            x = work_area->left + margin_px;
            y = work_area->bottom - win_h - margin_px;
            break;
        case VMR_POS_TOP_RIGHT:
            x = work_area->right - win_w - margin_px;
            y = work_area->top + margin_px;
            break;
        case VMR_POS_TOP_LEFT:
            x = work_area->left + margin_px;
            y = work_area->top + margin_px;
            break;
        case VMR_POS_BOTTOM_RIGHT:
        default:
            x = work_area->right - win_w - margin_px;
            y = work_area->bottom - win_h - margin_px;
            break;
    }

    if (x < work_area->left) x = work_area->left;
    if (y < work_area->top) y = work_area->top;
    if (x + win_w > work_area->right) x = work_area->right - win_w;
    if (y + win_h > work_area->bottom) y = work_area->bottom - win_h;

    if (out_x) *out_x = x;
    if (out_y) *out_y = y;
}

void VmrComputeLayout(int client_w, int client_h, float db_value,
                      int show_db_value, VmrLayout *out_layout)
{
    if (!out_layout) return;
    memset(out_layout, 0, sizeof(*out_layout));
    if (client_w < 20) client_w = 20;
    if (client_h < 80) client_h = 80;

    int pad_y = client_h / 40;
    if (pad_y < 4) pad_y = 4;

    int header_h = (client_h * 13) / 100;
    if (header_h < 24) header_h = 24;
    out_layout->header_rect.left   = 4;
    out_layout->header_rect.top    = 0;
    out_layout->header_rect.right  = client_w - 4;
    out_layout->header_rect.bottom = header_h;

    int mute_h = (client_h * 9) / 100;
    if (mute_h < 18) mute_h = 18;
    out_layout->mute_rect.left   = 4;
    out_layout->mute_rect.right  = client_w - 4;
    out_layout->mute_rect.bottom = client_h - pad_y;
    out_layout->mute_rect.top    = out_layout->mute_rect.bottom - mute_h;

    int slider_bottom_limit = out_layout->mute_rect.top - pad_y;
    if (show_db_value) {
        int db_h = (client_h * 9) / 100;
        if (db_h < 18) db_h = 18;
        out_layout->db_rect.left   = 4;
        out_layout->db_rect.right  = client_w - 4;
        out_layout->db_rect.bottom = out_layout->mute_rect.top - 2;
        out_layout->db_rect.top    = out_layout->db_rect.bottom - db_h;
        slider_bottom_limit = out_layout->db_rect.top - pad_y;
    } else {
        out_layout->db_rect.left = out_layout->db_rect.right = 0;
        out_layout->db_rect.top  = out_layout->db_rect.bottom = 0;
    }

    int cursor_half_h = client_h / 55;
    if (cursor_half_h < 4) cursor_half_h = 4;

    int track_w = (client_w * 20) / 100;
    if (track_w < 14) track_w = 14;
    int track_left = (client_w - track_w) / 2;

    int track_top = header_h + pad_y;
    int track_bottom = slider_bottom_limit;
    if (track_bottom < track_top + cursor_half_h * 2 + 4) {
        track_bottom = track_top + cursor_half_h * 2 + 4;
    }

    out_layout->track_rect.left   = track_left;
    out_layout->track_rect.top    = track_top;
    out_layout->track_rect.right  = track_left + track_w;
    out_layout->track_rect.bottom = track_bottom;

    int travel_top    = track_top + cursor_half_h;
    int travel_bottom = track_bottom - cursor_half_h;
    int travel_dy     = travel_bottom - travel_top;
    if (travel_dy < 1) travel_dy = 1;

    float clamped_db = db_value;
    if (clamped_db < VMR_DB_MIN) clamped_db = VMR_DB_MIN;
    if (clamped_db > VMR_DB_MAX) clamped_db = VMR_DB_MAX;

    float ratio = (clamped_db - VMR_DB_MIN) / (VMR_DB_MAX - VMR_DB_MIN);
    int cursor_center_y = travel_bottom - (int)lroundf(ratio * (float)travel_dy);

    out_layout->cursor_rect.left   = track_left;
    out_layout->cursor_rect.right  = track_left + track_w;
    out_layout->cursor_rect.top    = cursor_center_y - cursor_half_h;
    out_layout->cursor_rect.bottom = cursor_center_y + cursor_half_h;

    float zero_ratio = (0.0f - VMR_DB_MIN) / (VMR_DB_MAX - VMR_DB_MIN);
    out_layout->zero_db_y = travel_bottom - (int)lroundf(zero_ratio * (float)travel_dy);

    out_layout->header_font_px = (client_h * 62) / 1000;
    if (out_layout->header_font_px < 13) out_layout->header_font_px = 13;

    out_layout->value_font_px = (client_h * 52) / 1000;
    if (out_layout->value_font_px < 12) out_layout->value_font_px = 12;

    out_layout->mute_font_px = (client_h * 46) / 1000;
    if (out_layout->mute_font_px < 11) out_layout->mute_font_px = 11;
}

void VmrFormatDb(float db_value, char *buf, size_t buf_size)
{
    if (!buf || buf_size == 0) return;
    if (fabsf(db_value) < 0.05f) {
        db_value = 0.0f;
    }
    if (db_value > 0.0f) {
        snprintf(buf, buf_size, "+%.1f dB", db_value);
    } else {
        snprintf(buf, buf_size, "%.1f dB", db_value);
    }
}

uint8_t VmrOpacityToAlpha(int opacity_percent)
{
    if (opacity_percent < 40) opacity_percent = 40;
    if (opacity_percent > 100) opacity_percent = 100;
    return (uint8_t)((opacity_percent * 255 + 50) / 100);
}

int VmrIsMuted(float mute_val)
{
    return mute_val >= VMR_MUTE_THRESHOLD ? 1 : 0;
}

long VmrDetectParamChange(const VmrChannelState *prev,
                          const VmrChannelState *curr,
                          const VmrConfig *cfg,
                          int nb_strip,
                          int nb_bus)
{
    if (!prev || !curr || !cfg) return 0;

    if (nb_strip < 0) nb_strip = 0;
    if (nb_strip > VMR_MAX_STRIP) nb_strip = VMR_MAX_STRIP;
    if (nb_bus < 0) nb_bus = 0;
    if (nb_bus > VMR_MAX_BUS) nb_bus = VMR_MAX_BUS;

    long n_change = 0;

    for (int i = 0; i < nb_bus; i++) {
        if (fabsf(curr->bus_gain[i] - prev->bus_gain[i]) > VMR_GAIN_EPSILON) {
            if (n_change == 0 && cfg->bus_osd_enabled[i]) {
                n_change = VMR_FLAG_BUS | (long)i;
            }
        }
    }

    for (int i = 0; i < nb_strip; i++) {
        if (fabsf(curr->strip_gain[i] - prev->strip_gain[i]) > VMR_GAIN_EPSILON) {
            if (n_change == 0 && cfg->strip_osd_enabled[i]) {
                n_change = VMR_FLAG_STRIP | (long)i;
            }
        }
    }

    for (int i = 0; i < nb_bus; i++) {
        if (VmrIsMuted(curr->bus_mute[i]) != VmrIsMuted(prev->bus_mute[i])) {
            if (cfg->bus_osd_enabled[i]) {
                long code = VMR_FLAG_BUS | (long)i;
                if (n_change == 0) {
                    n_change = VMR_FLAG_MUTE | code;
                } else if ((n_change & ~VMR_FLAG_MUTE) == code) {
                    n_change |= VMR_FLAG_MUTE;
                }
            }
        }
    }

    for (int i = 0; i < nb_strip; i++) {
        if (VmrIsMuted(curr->strip_mute[i]) != VmrIsMuted(prev->strip_mute[i])) {
            if (cfg->strip_osd_enabled[i]) {
                long code = VMR_FLAG_STRIP | (long)i;
                if (n_change == 0) {
                    n_change = VMR_FLAG_MUTE | code;
                } else if ((n_change & ~VMR_FLAG_MUTE) == code) {
                    n_change |= VMR_FLAG_MUTE;
                }
            }
        }
    }

    return n_change;
}

int VmrDecodeChange(long n_change, int nb_strip, int nb_bus,
                    int *out_is_bus, int *out_index)
{
    if (nb_strip < 0) nb_strip = 0;
    if (nb_strip > VMR_MAX_STRIP) nb_strip = VMR_MAX_STRIP;
    if (nb_bus < 0) nb_bus = 0;
    if (nb_bus > VMR_MAX_BUS) nb_bus = VMR_MAX_BUS;

    if (n_change == 0) {
        if (nb_bus > 0) {
            if (out_is_bus) *out_is_bus = 1;
            if (out_index) *out_index = 0;
            return 1;
        }
        if (nb_strip > 0) {
            if (out_is_bus) *out_is_bus = 0;
            if (out_index) *out_index = 0;
            return 1;
        }
        return 0;
    }

    int is_bus = ((n_change & VMR_FLAG_BUS) != 0) ? 1 : 0;
    int idx = (int)(n_change & VMR_INDEX_MASK);

    if (is_bus) {
        if (idx < 0 || idx >= nb_bus) return 0;
    } else {
        if (idx < 0 || idx >= nb_strip) return 0;
    }

    if (out_is_bus) *out_is_bus = is_bus;
    if (out_index) *out_index = idx;
    return 1;
}

int VmrShouldAutoHide(uint32_t now_ms, uint32_t last_activity_ms, uint32_t auto_hide_ms)
{
    if (auto_hide_ms == 0) return 0;
    return ((uint32_t)(now_ms - last_activity_ms) >= auto_hide_ms) ? 1 : 0;
}
