#ifndef SOVIET_PROFILES_H
#define SOVIET_PROFILES_H

#include <stddef.h>
#include <stdint.h>

#define SOVIET_NUM_STOPS     11u
#define SOVIET_NUM_BUILTIN   12u
#define SOVIET_NUM_PROFILES  16u
#define SOVIET_ICON_COUNT    18u

#define SOVIET_STATE_MAGIC   0x534F5631u /* "SOV1" */
#define SOVIET_STATE_VERSION 2u

/* CmnViewProcessDataMgr processIds verified in cmn_view_processDataMgr.so */
#define SOVIET_PID_DRIVE_MODE     7
#define SOVIET_PID_ISO            21
#define SOVIET_PID_METERING       22
#define SOVIET_PID_DRO_HDR        24
#define SOVIET_PID_CREATIVE_STYLE 25
#define SOVIET_PID_PEAKING_LEVEL  54
#define SOVIET_PID_PEAKING_COLOR  55
#define SOVIET_PID_ZEBRA          194

#define SOVIET_PRESET_COUNT       8u

/* PeakingLevel valueIds (0x6E318): 0=High, 1=Mid, 2=Low, 3=Off */
#define SOVIET_PEAK_HIGH 0u
#define SOVIET_PEAK_MID  1u
#define SOVIET_PEAK_LOW  2u
#define SOVIET_PEAK_OFF  3u

/* PeakingColor valueIds (0x6E17C): 0=Red, 1=Yellow, 2=White */
#define SOVIET_PCOL_RED    0u
#define SOVIET_PCOL_YELLOW 1u
#define SOVIET_PCOL_WHITE  2u

/* CreativeStyle valueIds (0x1C0D64 / 0x59EEC): 0=Standard, 11=B&W */
#define SOVIET_CS_STANDARD 0u
#define SOVIET_CS_BW       11u

/* DriveMode valueId (0x5E8A8): 0=Single Shooting */
#define SOVIET_DRIVE_SINGLE 0u

/* MeteringMode valueIds (0x69B6E): verified opaque valueIds 0, 1, 4 */
#define SOVIET_METER_DEFAULT 0u
#define SOVIET_METER_CENTER  1u
#define SOVIET_METER_SPOT    4u

/* DroHdr valueIds (0x6000A): 0=Off, 1=DRO Auto, 2..6=Lv1..Lv5 */
#define SOVIET_DRO_OFF  0u
#define SOVIET_DRO_AUTO 1u

/* IsoSensitivity valueId (0x686B6): 0=ISO AUTO */
#define SOVIET_ISO_AUTO 0u

/* Zebra valueIds (0x74E9C): 0=Off, 1=70, 2=75, 3=80, 4=85, 5=90, 6=95, 7=100, 8=100+ */
#define SOVIET_ZEBRA_OFF  0u
#define SOVIET_ZEBRA_95   6u
#define SOVIET_ZEBRA_100  7u
#define SOVIET_ZEBRA_100P 8u

typedef struct SovietProfile {
    char     name[20];
    uint16_t focal_mm;
    uint8_t  min_idx;
    uint8_t  max_idx;
    uint8_t  has_3_5;
    uint8_t  reducer;        /* Individual per-lens 0.71x speedbooster flag */
    uint8_t  aperture_idx;   /* Remembered working stop index per lens */
    uint8_t  peaking_level;  /* 0=High, 1=Mid, 2=Low, 3=Off */
    uint8_t  peaking_color;  /* 0=Red, 1=Yellow, 2=White */
    uint8_t  zebra;          /* 0=Off, 1..8 */
    uint8_t  creative_style; /* 0=Standard, 11=B&W */
    uint8_t  metering;       /* 0, 1, 4 */
    uint8_t  dro;            /* 0=Off, 1=Auto, 2..6=Lv1..Lv5 */
    uint8_t  drive_mode;     /* 0=Single Shooting */
    uint8_t  iso_val;        /* 0=ISO AUTO */
    uint8_t  reserved;
} SovietProfile;

_Static_assert(sizeof(SovietProfile) == 36u, "SovietProfile size mismatch");

/*
 * Persistent state v2 (120 bytes, 0 implicit padding across ARM32 & x86_64).
 * Persists pre-PANORAMA stock_snapshot/stock_valid + presets_active so a
 * power-off and cold-boot while the physical dial sits on PANORAMA never
 * overwrites the user's normal shooting settings with Soviet presets.
 */
typedef struct SovietSavedState {
    uint32_t magic;                               /* +0x00 (4) */
    uint16_t version;                             /* +0x04 (2) */
    uint8_t  active_idx;                          /* +0x06 (1) */
    uint8_t  hud_visible;                         /* +0x07 (1) */
    uint8_t  per_lens_ap[SOVIET_NUM_PROFILES];    /* +0x08 (16) */
    uint8_t  per_lens_red[SOVIET_NUM_PROFILES];   /* +0x18 (16) */
    uint8_t  per_lens_bw[SOVIET_NUM_PROFILES];    /* +0x28 (16) */
    uint8_t  per_lens_peak[SOVIET_NUM_PROFILES];  /* +0x38 (16) */
    uint8_t  presets_active;                      /* +0x48 (1) */
    uint8_t  reserved_pad[3];                     /* +0x49 (3) explicit pad */
    uint8_t  stock_valid[SOVIET_PRESET_COUNT];    /* +0x4C (8) */
    int32_t  stock_snapshot[SOVIET_PRESET_COUNT]; /* +0x54 (32) */
    uint32_t crc32;                               /* +0x74 (4) -> 0x78 (120) */
} SovietSavedState;

_Static_assert(sizeof(SovietSavedState) == 120u, "SovietSavedState must be 120 bytes");
_Static_assert(offsetof(SovietSavedState, per_lens_ap) == 8u, "offset per_lens_ap");
_Static_assert(offsetof(SovietSavedState, presets_active) == 72u, "offset presets_active");
_Static_assert(offsetof(SovietSavedState, reserved_pad) == 73u, "offset reserved_pad");
_Static_assert(offsetof(SovietSavedState, stock_valid) == 76u, "offset stock_valid");
_Static_assert(offsetof(SovietSavedState, stock_snapshot) == 84u, "offset stock_snapshot");
_Static_assert(offsetof(SovietSavedState, crc32) == 116u, "offset crc32");

extern const uint16_t SOVIET_STOPS[SOVIET_NUM_STOPS];
extern const uint16_t SOVIET_REDUCED_STOPS[SOVIET_NUM_STOPS];

void     soviet_profiles_init_defaults(SovietProfile out[SOVIET_NUM_PROFILES]);
uint8_t  soviet_profile_stop_count(const SovietProfile *p);
uint8_t  soviet_profile_nth_global(const SovietProfile *p, uint8_t local_idx);
uint16_t soviet_stop_fval(uint8_t global_idx, uint8_t reducer);
void     soviet_profile_triplet(
    const SovietProfile *p,
    uint32_t *cur,
    uint32_t *open_f,
    uint32_t *close_f
);
uint16_t soviet_effective_focal_35mm(uint16_t focal_mm, uint8_t reducer);
uint16_t soviet_min_shutter_denom(uint16_t focal_mm, uint8_t reducer);
uint32_t soviet_format_fval_raw(uint32_t f_x100, char *out, uint32_t out_sz);
uint32_t soviet_format_fval(uint32_t f_x100, char *out, uint32_t out_sz);
uint32_t soviet_nearest_icon(uint32_t f_x100, const uint32_t *icon_table);

int      soviet_is_valid_preset_value(int pid, int val);
uint32_t soviet_crc32(const uint8_t *data, uint32_t len);
void     soviet_state_pack(
    const SovietProfile profiles[SOVIET_NUM_PROFILES],
    uint8_t active_idx,
    uint8_t hud_visible,
    uint8_t presets_active,
    const uint8_t stock_valid[SOVIET_PRESET_COUNT],
    const int32_t stock_snapshot[SOVIET_PRESET_COUNT],
    SovietSavedState *out
);
int      soviet_state_apply(
    const SovietSavedState *in,
    SovietProfile profiles[SOVIET_NUM_PROFILES],
    uint8_t *active_idx,
    uint8_t *hud_visible,
    uint8_t *presets_active,
    uint8_t stock_valid[SOVIET_PRESET_COUNT],
    int32_t stock_snapshot[SOVIET_PRESET_COUNT]
);

const char *soviet_peaking_level_name(uint8_t level);
const char *soviet_peaking_color_name(uint8_t color);
const char *soviet_zebra_name(uint8_t zebra);

#endif /* SOVIET_PROFILES_H */
