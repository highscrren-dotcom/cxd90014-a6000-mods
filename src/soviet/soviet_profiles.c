#include "soviet_profiles.h"

/*
 * Global aperture tables (F * 100) matching Contract 1.2:
 *   0: f/1.5  1: f/1.7  2: f/2.0  3: f/2.8  4: f/3.5  5: f/4.0
 *   6: f/5.6  7: f/8.0  8: f/11   9: f/16  10: f/22
 * Reduced 0.71x table is rounded to 0.1 (<10.0) and 1.0 (>=10.0).
 */
const uint16_t SOVIET_STOPS[SOVIET_NUM_STOPS] = {
    150u, 170u, 200u, 280u, 350u, 400u, 560u, 800u, 1100u, 1600u, 2200u
};

const uint16_t SOVIET_REDUCED_STOPS[SOVIET_NUM_STOPS] = {
    110u, 120u, 140u, 200u, 250u, 280u, 400u, 570u, 780u, 1100u, 1600u
};

static const SovietProfile DEFAULT_PROFILES[SOVIET_NUM_PROFILES] = {
    /* 0..11: Built-in Soviet lenses (exact Contract 1.2 focal & stop bounds) */
    { "Helios-44-2 58/2",  58u,  2u,  9u, 0u, 0u, 0u, SOVIET_PEAK_MID,  SOVIET_PCOL_RED,    SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "Industar-61 50/2.8",50u,  3u,  9u, 0u, 0u, 0u, SOVIET_PEAK_MID,  SOVIET_PCOL_YELLOW, SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "Industar-50 50/3.5",50u,  4u,  9u, 1u, 0u, 0u, SOVIET_PEAK_LOW,  SOVIET_PCOL_YELLOW, SOVIET_ZEBRA_100, SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "Jupiter-37A 135/3.5",135u,4u, 10u, 1u, 0u, 0u, SOVIET_PEAK_HIGH, SOVIET_PCOL_RED,    SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "Jupiter-11 135/4",  135u, 5u, 10u, 0u, 0u, 0u, SOVIET_PEAK_HIGH, SOVIET_PCOL_RED,    SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "Mir-1B 37/2.8",     37u,  3u,  9u, 0u, 0u, 0u, SOVIET_PEAK_LOW,  SOVIET_PCOL_YELLOW, SOVIET_ZEBRA_100, SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "Zenitar-M 50/1.7",  50u,  1u,  9u, 0u, 0u, 0u, SOVIET_PEAK_MID,  SOVIET_PCOL_RED,    SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "Volna-9 50/2.8",    50u,  3u,  9u, 0u, 0u, 0u, SOVIET_PEAK_HIGH, SOVIET_PCOL_WHITE,  SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "Helios-44M 58/2",   58u,  2u,  9u, 0u, 0u, 0u, SOVIET_PEAK_MID,  SOVIET_PCOL_RED,    SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "Jupiter-9 85/2",    85u,  2u,  9u, 0u, 0u, 0u, SOVIET_PEAK_MID,  SOVIET_PCOL_RED,    SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "Helios-40 85/1.5",  85u,  0u, 10u, 0u, 0u, 0u, SOVIET_PEAK_HIGH, SOVIET_PCOL_RED,    SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "Tair-11A 135/2.8",  135u, 3u, 10u, 0u, 0u, 0u, SOVIET_PEAK_HIGH, SOVIET_PCOL_RED,    SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    /* 12..15: 4 User slots */
    { "User 28/2.8",       28u,  3u,  9u, 0u, 0u, 0u, SOVIET_PEAK_LOW,  SOVIET_PCOL_YELLOW, SOVIET_ZEBRA_100, SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "User 35/2.0",       35u,  2u,  9u, 0u, 0u, 0u, SOVIET_PEAK_MID,  SOVIET_PCOL_YELLOW, SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "User 50/1.5",       50u,  0u,  9u, 0u, 0u, 0u, SOVIET_PEAK_MID,  SOVIET_PCOL_RED,    SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
    { "User 100/2.8",      100u, 3u, 10u, 0u, 0u, 0u, SOVIET_PEAK_HIGH, SOVIET_PCOL_RED,    SOVIET_ZEBRA_95,  SOVIET_CS_STANDARD, SOVIET_METER_DEFAULT, SOVIET_DRO_AUTO, SOVIET_DRIVE_SINGLE, SOVIET_ISO_AUTO, 0u },
};

static void copy_bytes(void *dst, const void *src, uint32_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (uint32_t i = 0u; i < n; i++) {
        d[i] = s[i];
    }
}

void soviet_profiles_init_defaults(SovietProfile out[SOVIET_NUM_PROFILES]) {
    copy_bytes(out, DEFAULT_PROFILES, sizeof(DEFAULT_PROFILES));
}

static uint8_t filter_stops(const SovietProfile *p, uint8_t want_idx, uint8_t *out_count) {
    uint8_t min_i = p->min_idx;
    uint8_t max_i = p->max_idx;
    if (min_i >= SOVIET_NUM_STOPS) {
        min_i = 0u;
    }
    if (max_i >= SOVIET_NUM_STOPS) {
        max_i = (uint8_t)(SOVIET_NUM_STOPS - 1u);
    }
    if (max_i < min_i) {
        max_i = min_i;
    }

    uint8_t count = 0u;
    uint8_t last = min_i;
    uint8_t found = 0u;
    uint8_t hit = 0u;

    for (uint8_t i = min_i; i <= max_i; i++) {
        if (i == 4u && p->has_3_5 == 0u) {
            continue;
        }
        if (i == 1u && min_i == 0u) {
            continue;
        }
        last = i;
        if (count == want_idx) {
            found = i;
            hit = 1u;
        }
        count++;
    }

    if (out_count != 0) {
        *out_count = count;
    }
    return hit ? found : last;
}

uint8_t soviet_profile_stop_count(const SovietProfile *p) {
    uint8_t count = 0u;
    (void)filter_stops(p, 0u, &count);
    return count;
}

uint8_t soviet_profile_nth_global(const SovietProfile *p, uint8_t local_idx) {
    return filter_stops(p, local_idx, 0);
}

uint16_t soviet_stop_fval(uint8_t global_idx, uint8_t reducer) {
    if (global_idx >= SOVIET_NUM_STOPS) {
        global_idx = 0u;
    }
    return reducer ? SOVIET_REDUCED_STOPS[global_idx] : SOVIET_STOPS[global_idx];
}

void soviet_profile_triplet(
    const SovietProfile *p,
    uint32_t *cur,
    uint32_t *open_f,
    uint32_t *close_f
) {
    uint8_t count = 0u;
    uint8_t cur_g = filter_stops(p, p->aperture_idx, &count);
    uint8_t open_g = filter_stops(p, 0u, 0);
    uint8_t close_g = filter_stops(p, 255u, 0);
    (void)count;
    if (cur != 0) {
        *cur = (uint32_t)soviet_stop_fval(cur_g, p->reducer);
    }
    if (open_f != 0) {
        *open_f = (uint32_t)soviet_stop_fval(open_g, p->reducer);
    }
    if (close_f != 0) {
        *close_f = (uint32_t)soviet_stop_fval(close_g, p->reducer);
    }
}

uint16_t soviet_effective_focal_35mm(uint16_t focal_mm, uint8_t reducer) {
    uint32_t scale = reducer ? 71u : 100u;
    uint32_t num = (uint32_t)focal_mm * scale * 153u + 5000u;
    /* Constant divisor 10000: lowered to multiply-shift on Cortex-A5 (no udiv). */
    return (uint16_t)(num / 10000u);
}

uint16_t soviet_min_shutter_denom(uint16_t focal_mm, uint8_t reducer) {
    uint32_t scale = reducer ? 71u : 100u;
    /* Constant divisor 100: lowered to multiply-shift on Cortex-A5 (no udiv). */
    uint32_t equiv_x100 = ((uint32_t)focal_mm * scale * 153u) / 100u;
    if (equiv_x100 >= 22000u) {
        return 500u;
    }
    if (equiv_x100 >= 13000u) {
        return 250u;
    }
    if (equiv_x100 >= 8000u) {
        return 160u;
    }
    if (equiv_x100 < 5000u) {
        return 60u;
    }
    return 100u;
}

uint32_t soviet_format_fval_raw(uint32_t f_x100, char *out, uint32_t out_sz) {
    if (out_sz < 8u) {
        if (out_sz > 0u) {
            out[0] = '\0';
        }
        return 0u;
    }
    /* Match ACT_LabelFVal: tenths = f_x100 / 10; if > 99 -> "11", else "2.0" */
    uint32_t tenths = f_x100 / 10u;
    uint32_t pos = 0u;
    if (tenths > 99u) {
        uint32_t whole = tenths / 10u;
        if (whole >= 100u) {
            whole = 99u;
        }
        if (whole >= 10u) {
            uint32_t d1 = whole / 10u;
            uint32_t d0 = whole - d1 * 10u;
            out[pos++] = (char)('0' + d1);
            out[pos++] = (char)('0' + d0);
        } else {
            out[pos++] = (char)('0' + whole);
        }
    } else {
        uint32_t whole = tenths / 10u;
        uint32_t frac = tenths - whole * 10u;
        out[pos++] = (char)('0' + whole);
        out[pos++] = '.';
        out[pos++] = (char)('0' + frac);
    }
    out[pos] = '\0';
    return pos;
}

uint32_t soviet_format_fval(uint32_t f_x100, char *out, uint32_t out_sz) {
    if (out_sz < 10u) {
        if (out_sz > 0u) {
            out[0] = '\0';
        }
        return 0u;
    }
    /* Mandatory 3-byte UTF-8 BOM for GEN_Label::setTextDirect (PLT 0xE7664). */
    out[0] = (char)0xEF;
    out[1] = (char)0xBB;
    out[2] = (char)0xBF;
    out[3] = 'F';
    uint32_t n = soviet_format_fval_raw(f_x100, out + 4, out_sz - 4u);
    return 4u + n;
}

uint32_t soviet_nearest_icon(uint32_t f_x100, const uint32_t *icon_table) {
    if (icon_table == 0) {
        return 0u;
    }
    uint32_t best_idx = 0u;
    uint32_t best_diff = 0xFFFFFFFFu;
    for (uint32_t i = 0u; i < SOVIET_ICON_COUNT; i++) {
        uint32_t v = icon_table[i];
        uint32_t diff = (v >= f_x100) ? (v - f_x100) : (f_x100 - v);
        if (diff < best_diff) {
            best_diff = diff;
            best_idx = i;
        }
    }
    return best_idx;
}

static const int STATE_PRESET_PIDS[SOVIET_PRESET_COUNT] = {
    SOVIET_PID_DRIVE_MODE,
    SOVIET_PID_ISO,
    SOVIET_PID_METERING,
    SOVIET_PID_DRO_HDR,
    SOVIET_PID_CREATIVE_STYLE,
    SOVIET_PID_PEAKING_LEVEL,
    SOVIET_PID_PEAKING_COLOR,
    SOVIET_PID_ZEBRA,
};

int soviet_is_valid_preset_value(int pid, int val) {
    if (val < 0) {
        return 0;
    }
    switch (pid) {
    case SOVIET_PID_DRIVE_MODE:     return (val <= 0x25) ? 1 : 0;
    case SOVIET_PID_ISO:            return (val <= 0x2E) ? 1 : 0;
    case SOVIET_PID_METERING:       return (val <= 4) ? 1 : 0;
    case SOVIET_PID_DRO_HDR:        return (val <= 0x0D) ? 1 : 0;
    case SOVIET_PID_CREATIVE_STYLE: return (val < 0x1A) ? 1 : 0;
    case SOVIET_PID_PEAKING_LEVEL:  return (val <= 3) ? 1 : 0;
    case SOVIET_PID_PEAKING_COLOR:  return (val < 3) ? 1 : 0;
    case SOVIET_PID_ZEBRA:          return (val <= 8) ? 1 : 0;
    default:                        return 0;
    }
}

uint32_t soviet_crc32(const uint8_t *data, uint32_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (uint32_t i = 0u; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (uint32_t b = 0u; b < 8u; b++) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

void soviet_state_pack(
    const SovietProfile profiles[SOVIET_NUM_PROFILES],
    uint8_t active_idx,
    uint8_t hud_visible,
    uint8_t presets_active,
    const uint8_t stock_valid[SOVIET_PRESET_COUNT],
    const int32_t stock_snapshot[SOVIET_PRESET_COUNT],
    SovietSavedState *out
) {
    out->magic = SOVIET_STATE_MAGIC;
    out->version = (uint16_t)SOVIET_STATE_VERSION;
    out->active_idx = (active_idx < SOVIET_NUM_PROFILES) ? active_idx : 0u;
    out->hud_visible = hud_visible ? 1u : 0u;
    for (uint32_t i = 0u; i < SOVIET_NUM_PROFILES; i++) {
        out->per_lens_ap[i] = profiles[i].aperture_idx;
        out->per_lens_red[i] = profiles[i].reducer ? 1u : 0u;
        out->per_lens_bw[i] = (profiles[i].creative_style == SOVIET_CS_BW) ? 1u : 0u;
        out->per_lens_peak[i] = (profiles[i].peaking_level <= SOVIET_PEAK_OFF)
                                ? profiles[i].peaking_level
                                : SOVIET_PEAK_MID;
    }
    out->presets_active = presets_active ? 1u : 0u;
    out->reserved_pad[0] = 0u;
    out->reserved_pad[1] = 0u;
    out->reserved_pad[2] = 0u;
    for (uint32_t i = 0u; i < SOVIET_PRESET_COUNT; i++) {
        int32_t val = (stock_snapshot != 0) ? stock_snapshot[i] : 0;
        uint8_t ok = (stock_valid != 0 && stock_valid[i] != 0u &&
                      soviet_is_valid_preset_value(STATE_PRESET_PIDS[i], (int)val))
                     ? 1u
                     : 0u;
        out->stock_valid[i] = ok;
        out->stock_snapshot[i] = ok ? val : 0;
    }
    out->crc32 = soviet_crc32(
        (const uint8_t *)out,
        (uint32_t)offsetof(SovietSavedState, crc32)
    );
}

int soviet_state_apply(
    const SovietSavedState *in,
    SovietProfile profiles[SOVIET_NUM_PROFILES],
    uint8_t *active_idx,
    uint8_t *hud_visible,
    uint8_t *presets_active,
    uint8_t stock_valid[SOVIET_PRESET_COUNT],
    int32_t stock_snapshot[SOVIET_PRESET_COUNT]
) {
    if (in == 0 || in->magic != SOVIET_STATE_MAGIC || in->version != SOVIET_STATE_VERSION) {
        return 0;
    }
    uint32_t body_len = (uint32_t)offsetof(SovietSavedState, crc32);
    if (soviet_crc32((const uint8_t *)in, body_len) != in->crc32) {
        return 0;
    }
    if (in->active_idx >= SOVIET_NUM_PROFILES) {
        return 0;
    }
    *active_idx = in->active_idx;
    *hud_visible = in->hud_visible ? 1u : 0u;
    if (presets_active != 0) {
        *presets_active = in->presets_active ? 1u : 0u;
    }
    for (uint32_t i = 0u; i < SOVIET_PRESET_COUNT; i++) {
        int32_t val = in->stock_snapshot[i];
        uint8_t ok = (in->stock_valid[i] != 0u &&
                      soviet_is_valid_preset_value(STATE_PRESET_PIDS[i], (int)val))
                     ? 1u
                     : 0u;
        if (stock_valid != 0) {
            stock_valid[i] = ok;
        }
        if (stock_snapshot != 0) {
            stock_snapshot[i] = ok ? val : 0;
        }
    }
    for (uint32_t i = 0u; i < SOVIET_NUM_PROFILES; i++) {
        uint8_t cnt = soviet_profile_stop_count(&profiles[i]);
        uint8_t ap = in->per_lens_ap[i];
        if (cnt == 0u) {
            ap = 0u;
        } else if (ap >= cnt) {
            ap = (uint8_t)(cnt - 1u);
        }
        profiles[i].aperture_idx = ap;
        profiles[i].reducer = in->per_lens_red[i] ? 1u : 0u;
        profiles[i].creative_style = in->per_lens_bw[i] ? SOVIET_CS_BW : SOVIET_CS_STANDARD;
        profiles[i].peaking_level = (in->per_lens_peak[i] <= SOVIET_PEAK_OFF)
                                    ? in->per_lens_peak[i]
                                    : SOVIET_PEAK_MID;
    }
    return 1;
}

const char *soviet_peaking_level_name(uint8_t level) {
    switch (level) {
    case SOVIET_PEAK_HIGH: return "Hi";
    case SOVIET_PEAK_MID:  return "Mid";
    case SOVIET_PEAK_LOW:  return "Lo";
    default:               return "Off";
    }
}

const char *soviet_peaking_color_name(uint8_t color) {
    switch (color) {
    case SOVIET_PCOL_RED:    return "R";
    case SOVIET_PCOL_YELLOW: return "Y";
    default:                 return "W";
    }
}

const char *soviet_zebra_name(uint8_t zebra) {
    static const char *const names[9] = {
        "Off", "70", "75", "80", "85", "90", "95", "100", "100+"
    };
    return (zebra < 9u) ? names[zebra] : "Off";
}
