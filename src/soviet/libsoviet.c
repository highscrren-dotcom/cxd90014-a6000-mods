#include "soviet_api.h"
#include "soviet_profiles.h"

/* Sony ILCE-6000 constants verified in viewUnified2.so (firmware 3.21) */
#define DIAL_PANORAMA           8
#define DIAL_APERTURE           5

/*
 * WID_ROOT_LAYER (0x984516C0, verified in libObj.so:0x1052D8 & all 30 LCD + EVF
 * LG_viewstlrec::LayoutST_NORMAL*_LR tables, including INFO_OFF) is the universal
 * (0, 0) 640x480 root Layer Widget. WID_PAS_PANEL (0x17AA1727) is kept as an LCD
 * fallback. We instantiate an owned PAS_FooterGuide (0x1EBFB4 | 1) and attach it
 * via Widget::setParent (PLT 0x0E8F1C) to the live 640x480 root Layer.
 */
#define WID_ROOT_LAYER          0x984516C0u
#define WID_PAS_PANEL           0x17AA1727u
#define OFF_FOOTER_ICON         0x1ACu
#define OFF_FOOTER_LABEL        0x3CCu

/* ACT_IconIris (size 0x6C4): PAS_LabelFixedFont at +0x1B0, GEN_Label at +0x35C */
#define OFF_FVAL_FIXED_LABEL    0x1B0u
#define OFF_FVAL_GEN_LABEL      0x35Cu

/*
 * Font & line-gap constants verified in style_cmn.uxc (@ 0x258: 0x0207A00E =
 * 28x21 px with 2px outline, vertically centered inside 36px pill at y_local=4:
 * 4 + 28 + 4 = 36 px) and 5-line menu (lineGap = 32 px inside 180px label /
 * 196px card at y=100..296).
 */
#define FONT_SIZE_HUD           0x0207A00Eu
#define FONT_SIZE_MENU          0x0207A00Eu
#define LINE_GAP_HUD            28u
#define LINE_GAP_MENU           32u

/*
 * getFuncEvent (viewUnified2.so:0x182400) mode & raw input events verified in
 * ViewStlrec::getFuncEventMode (vptr+0xC4 = 0x11C89C -> 4 in mode A, 0x15 in
 * AutoReview), libObj.so InputService (0x11039C..0x113056: +2=press, +1=release,
 * +4=repeat, +0xC=long-press), libScalarDaemon.so (0x1CB50C..0x1CB6EC), and
 * viewUnified2.so:0x4A6EB8.
 */
#define FUNC_MODE_STLREC_A      4u
#define EV_NIBBLE_RELEASE       0x1u
#define EV_NIBBLE_PRESS         0x2u
#define EV_PREFIX_TACT          0x15010000u
#define EV_PREFIX_DIAL          0x15070000u

#define EV_BASE_S1_1            0x15010020u
#define EV_BASE_S2              0x15010030u
#define EV_BASE_CENTER          0x15010060u
#define EV_BASE_UP              0x15010070u
#define EV_BASE_DOWN            0x15010080u
#define EV_BASE_RIGHT           0x15010090u
#define EV_BASE_LEFT            0x150100A0u
#define EV_BASE_PLAY            0x150100F0u
#define EV_BASE_DEL_C2          0x15010100u
#define EV_BASE_MENU            0x15010110u
#define EV_BASE_FN              0x15010120u
#define EV_BASE_AEL             0x15010140u
#define EV_BASE_S1_2            0x150102B0u
#define EV_BASE_C1              0x150103A0u
#define EV_BASE_C2_ALIAS        0x150103B0u

#define EV_DIAL1_L              0x1507003Au
#define EV_DIAL1_R              0x1507003Bu
#define EV_DIAL2_L              0x1507004Au
#define EV_DIAL2_R              0x1507004Bu

/* Per-button consumed-press bitmask bits */
#define KMASK_FN                (1u << 0)
#define KMASK_AEL               (1u << 1)
#define KMASK_DEL_C2            (1u << 2)
#define KMASK_C2_ALIAS          (1u << 3)
#define KMASK_CENTER            (1u << 4)
#define KMASK_UP                (1u << 5)
#define KMASK_DOWN              (1u << 6)
#define KMASK_RIGHT             (1u << 7)
#define KMASK_LEFT              (1u << 8)

/* IEEE-754 float32 bit patterns (no VFP instructions emitted!) */
#define F32_0                   0x00000000u
#define F32_4                   0x40800000u
#define F32_6                   0x40C00000u
#define F32_8                   0x41000000u
#define F32_10                  0x41200000u
#define F32_28                  0x41E00000u
#define F32_36                  0x42100000u
#define F32_100                 0x42C80000u
#define F32_180                 0x43340000u
#define F32_192                 0x43400000u
#define F32_196                 0x43440000u
#define F32_212                 0x43540000u
#define F32_224                 0x43600000u
#define F32_240                 0x43700000u
#define F32_252                 0x437C0000u
#define F32_264                 0x43840000u
#define F32_276                 0x438A0000u
#define F32_392                 0x43C40000u
#define F32_624                 0x441C0000u
#define F32_640                 0x44200000u

typedef struct HudWidthBucket {
    uint8_t  max_len;
    uint32_t pill_w_f32;
    uint32_t label_w_f32;
} HudWidthBucket;

/*
 * Dynamic 4-bucket compact HUD widths at x=4, y=392 (label local x=6, y=4).
 * Thresholds verified against exact 2px-outlined UniversOTS-SJ_wIcon.ltt
 * (28x21 px, 0x0207A00E) glyph widths across all 64/64 states with 0 px
 * clipping and max right edge x = 4 + 276 = 280 (clearing Graphic Display
 * meter at x >= 280):
 *   - len <= 15: pill 192x36 (x=4..196), label 180x28 (max glyph 177 px)
 *   - len <= 18: pill 224x36 (x=4..228), label 212x28 (max glyph 203 px)
 *   - len <= 21: pill 252x36 (x=4..256), label 240x28 (max glyph 227 px)
 *   - len >  21: pill 276x36 (x=4..280), label 264x28 (max glyph 258 px)
 */
static const HudWidthBucket HUD_BUCKETS[4] = {
    { 15u,  F32_192, F32_180 },
    { 18u,  F32_224, F32_212 },
    { 21u,  F32_252, F32_240 },
    { 255u, F32_276, F32_264 }
};

/* Linux ARM open(2) flags */
#define SOV_O_RDONLY            0
#define SOV_O_WRONLY_CREAT_TR   0x241 /* O_WRONLY | O_CREAT | O_TRUNC */

/* Camera mount.conf mounts SD card directly on /mnt (not /mnt/sd). */
#define STATE_PATH_MAIN         "/setting/soviet_state.bin"
#define STATE_TMP_MAIN          "/setting/soviet_state.tmp"
#define STATE_PATH_SD           "/mnt/soviet_state.bin"
#define STATE_TMP_SD            "/mnt/soviet_state.tmp"

#define OBJ_LIB_PATH            "/usr/lib/libObj.so"
#define SYM_ICON_SET_SCALING    "_ZN8GEN_Icon14setScalingFlagEb"
#define PDM_LIB_PATH            "/usr/lib/cmn_view_processDataMgr.so"
#define SYM_PDM_GET             "_ZN21CmnViewProcessDataMgr8getValueEiRi"
#define SYM_PDM_SET             "_ZN21CmnViewProcessDataMgr8setValueEii"
#define SYM_PDM_GRAY            "_ZN21CmnViewProcessDataMgr11isGrayedOutEi"

static const int PRESET_PIDS[SOVIET_PRESET_COUNT] = {
    SOVIET_PID_DRIVE_MODE,
    SOVIET_PID_ISO,
    SOVIET_PID_METERING,
    SOVIET_PID_DRO_HDR,
    SOVIET_PID_CREATIVE_STYLE,
    SOVIET_PID_PEAKING_LEVEL,
    SOVIET_PID_PEAKING_COLOR,
    SOVIET_PID_ZEBRA,
};

typedef int  (*pdm_get_fn_t)(void *pdm, int pid, int *out);
typedef int  (*pdm_set_fn_t)(void *pdm, int pid, int val);
typedef int  (*pdm_gray_fn_t)(void *pdm, int pid);
typedef void (*icon_scaling_fn_t)(void *icon, int enable);
typedef void (*free_fn_t)(void *ptr);
typedef int  (*open_fn_t)(const char *path, int flags, ...);
typedef int  (*read_fn_t)(int fd, void *buf, uint32_t len);
typedef int  (*write_fn_t)(int fd, const void *buf, uint32_t len);
typedef int  (*close_fn_t)(int fd);
typedef int  (*fsync_fn_t)(int fd);
typedef int  (*rename_fn_t)(const char *oldp, const char *newp);

static SovietHostApi g_host;
static SovietProfile g_profiles[SOVIET_NUM_PROFILES];
static SovietProfile g_menu_draft;

static uint8_t  g_initialized;
static uint8_t  g_syms_resolved;
static uint8_t  g_icon_sym_resolved;
static uint8_t  g_state_loaded;
static uint8_t  g_soviet_active;
static uint8_t  g_presets_applied;
static uint8_t  g_persisted_presets_active;
static uint8_t  g_restoring_presets;
static uint8_t  g_state_dirty;
static uint8_t  g_menu_open;
static uint8_t  g_menu_cursor;
static uint8_t  g_active_idx;
static uint8_t  g_hud_visible;
static uint16_t g_consumed_keys_mask;

static void    *g_active_stlrec;
static void    *g_fval_widget;
static void    *g_osd_widget;
static void    *g_osd_parent;

static int32_t  g_stock_snapshot[SOVIET_PRESET_COUNT];
static uint8_t  g_stock_valid[SOVIET_PRESET_COUNT];

static pdm_get_fn_t      g_pdm_get;
static pdm_set_fn_t      g_pdm_set;
static pdm_gray_fn_t     g_pdm_gray;
static icon_scaling_fn_t g_icon_set_scaling;
static free_fn_t         g_free;
static open_fn_t         g_open;
static read_fn_t         g_read;
static write_fn_t        g_write;
static close_fn_t        g_close;
static fsync_fn_t        g_fsync;
static rename_fn_t       g_rename;

static void zero_mem(void *ptr, uint32_t len) {
    uint8_t *p = (uint8_t *)ptr;
    for (uint32_t i = 0u; i < len; i++) {
        p[i] = 0u;
        __asm__ volatile ("" : : : "memory");
    }
}

static void copy_mem(void *dst, const void *src, uint32_t len) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (uint32_t i = 0u; i < len; i++) {
        d[i] = s[i];
        __asm__ volatile ("" : : : "memory");
    }
}

static void resolve_runtime_syms(void) {
    if (!g_icon_sym_resolved && g_host.dlsym_fn != 0) {
        g_icon_sym_resolved = 1u;
        void *icon_scale = g_host.dlsym_fn((void *)0, SYM_ICON_SET_SCALING);
        if (icon_scale == 0 && g_host.dlopen_fn != 0) {
            void *obj_h = g_host.dlopen_fn(OBJ_LIB_PATH, 1 /* RTLD_LAZY */);
            if (obj_h != 0) {
                icon_scale = g_host.dlsym_fn(obj_h, SYM_ICON_SET_SCALING);
            }
        }
        g_icon_set_scaling = (icon_scaling_fn_t)icon_scale;
    }
    if (g_syms_resolved || g_host.dlsym_fn == 0) {
        return;
    }
    g_syms_resolved = 1u;

#ifndef SOVIET_HOST_TEST
    g_free   = (free_fn_t)g_host.dlsym_fn((void *)0, "free");
    g_open   = (open_fn_t)g_host.dlsym_fn((void *)0, "open");
    g_read   = (read_fn_t)g_host.dlsym_fn((void *)0, "read");
    g_write  = (write_fn_t)g_host.dlsym_fn((void *)0, "write");
    g_close  = (close_fn_t)g_host.dlsym_fn((void *)0, "close");
    g_fsync  = (fsync_fn_t)g_host.dlsym_fn((void *)0, "fsync");
    g_rename = (rename_fn_t)g_host.dlsym_fn((void *)0, "rename");

    void *pdm_get  = g_host.dlsym_fn((void *)0, SYM_PDM_GET);
    void *pdm_set  = g_host.dlsym_fn((void *)0, SYM_PDM_SET);
    void *pdm_gray = g_host.dlsym_fn((void *)0, SYM_PDM_GRAY);
    if ((pdm_get == 0 || pdm_set == 0 || pdm_gray == 0) && g_host.dlopen_fn != 0) {
        void *h = g_host.dlopen_fn(PDM_LIB_PATH, 1 /* RTLD_LAZY */);
        if (h != 0) {
            if (pdm_get == 0) {
                pdm_get = g_host.dlsym_fn(h, SYM_PDM_GET);
            }
            if (pdm_set == 0) {
                pdm_set = g_host.dlsym_fn(h, SYM_PDM_SET);
            }
            if (pdm_gray == 0) {
                pdm_gray = g_host.dlsym_fn(h, SYM_PDM_GRAY);
            }
        }
    }
    g_pdm_get  = (pdm_get_fn_t)pdm_get;
    g_pdm_set  = (pdm_set_fn_t)pdm_set;
    g_pdm_gray = (pdm_gray_fn_t)pdm_gray;
#endif
}

static int read_state_file(const char *path, SovietSavedState *out) {
    if (g_open == 0 || g_read == 0 || g_close == 0) {
        return 0;
    }
    int fd = g_open(path, SOV_O_RDONLY);
    if (fd < 0) {
        return 0;
    }
    uint8_t *dst = (uint8_t *)out;
    uint32_t got = 0u;
    while (got < (uint32_t)sizeof(*out)) {
        int n = g_read(fd, dst + got, (uint32_t)sizeof(*out) - got);
        if (n <= 0) {
            break;
        }
        got += (uint32_t)n;
    }
    g_close(fd);
    return (got == (uint32_t)sizeof(*out)) ? 1 : 0;
}

static void load_persistent_state(void) {
    if (g_state_loaded) {
        return;
    }
    g_state_loaded = 1u;
    resolve_runtime_syms();

    SovietSavedState st;
    zero_mem(&st, sizeof(st));
    if (read_state_file(STATE_PATH_MAIN, &st) &&
        soviet_state_apply(
            &st,
            g_profiles,
            &g_active_idx,
            &g_hud_visible,
            &g_persisted_presets_active,
            g_stock_valid,
            g_stock_snapshot
        )) {
        return;
    }
    zero_mem(&st, sizeof(st));
    if (read_state_file(STATE_PATH_SD, &st)) {
        (void)soviet_state_apply(
            &st,
            g_profiles,
            &g_active_idx,
            &g_hud_visible,
            &g_persisted_presets_active,
            g_stock_valid,
            g_stock_snapshot
        );
    }
}

static int write_state_file(const char *tmp_path, const char *final_path, const SovietSavedState *st) {
    if (g_open == 0 || g_write == 0 || g_close == 0 || g_rename == 0) {
        return 0;
    }
    int fd = g_open(tmp_path, SOV_O_WRONLY_CREAT_TR, 0644);
    if (fd < 0) {
        return 0;
    }
    const uint8_t *src = (const uint8_t *)st;
    uint32_t sent = 0u;
    int ok = 1;
    while (sent < (uint32_t)sizeof(*st)) {
        int n = g_write(fd, src + sent, (uint32_t)sizeof(*st) - sent);
        if (n <= 0) {
            ok = 0;
            break;
        }
        sent += (uint32_t)n;
    }
    if (ok && g_fsync != 0) {
        (void)g_fsync(fd);
    }
    if (g_close(fd) != 0) {
        ok = 0;
    }
    if (!ok) {
        return 0;
    }
    return (g_rename(tmp_path, final_path) == 0) ? 1 : 0;
}

static void save_persistent_state(void) {
    if (!g_state_dirty) {
        return;
    }
    resolve_runtime_syms();
    SovietSavedState st;
    zero_mem(&st, sizeof(st));
    uint8_t active_presets = (g_presets_applied || g_persisted_presets_active) ? 1u : 0u;
    soviet_state_pack(
        g_profiles,
        g_active_idx,
        g_hud_visible,
        active_presets,
        g_stock_valid,
        g_stock_snapshot,
        &st
    );
    if (write_state_file(STATE_TMP_MAIN, STATE_PATH_MAIN, &st) ||
        write_state_file(STATE_TMP_SD, STATE_PATH_SD, &st)) {
        g_state_dirty = 0u;
    }
}

/*
 * Destroy owned PAS_FooterGuide (~PAS_FooterGuide D1 at 0x2F51C0 | 1 unlinks
 * from any live parent without calling free; WidgetBase::~WidgetBase at
 * libObj.so:0x7A15E4 unlinks children without freeing them if the parent died
 * first). Always zero pointers before invoking dtor/free for reentrancy safety.
 */
static void destroy_osd_widget(void) {
    void *w = g_osd_widget;
    g_osd_widget = 0;
    g_osd_parent = 0;
    if (w != 0) {
        resolve_runtime_syms();
        if (g_host.destroy_footer_fn != 0) {
            g_host.destroy_footer_fn(w);
        }
        if (g_free != 0) {
            g_free(w);
        }
    }
}

/*
 * Walk Widget::getParent up to 8 hops so nested sub-layout children (e.g.
 * ACT_IconIris -> 0xD10C3927 LayoutMaster -> 0x984516C0 root Layer -> NULL)
 * deterministically resolve to the (0, 0) 640x480 root Layer Widget.
 */
static void *walk_to_root_parent(const void *w) {
    if (w == 0 || g_host.get_parent_fn == 0) {
        return 0;
    }
    void *p = g_host.get_parent_fn(w);
    if (p == 0) {
        return 0;
    }
    for (int hop = 0; hop < 8; hop++) {
        void *up = g_host.get_parent_fn(p);
        if (up == 0) {
            break;
        }
        p = up;
    }
    return p;
}

/*
 * Resolve live WidgetBase* root Layer parent for our owned PAS_FooterGuide:
 * 1) When stlrec != NULL: query universal root Layer WID_ROOT_LAYER (0x984516C0),
 *    present on all 30 LCD & EVF ViewStlrec layouts (including INFO_OFF).
 * 2) When g_fval_widget (ACT_IconIris) is live: walk getParent up to 8 hops to
 *    land on the (0, 0) 640x480 root Layer rather than the 0xD10C3927 container.
 * 3) Fallback when stlrec != NULL: look up PAS_Panel (0x17AA1727) and walk to
 *    its top-level root parent (or panel itself if unparented).
 * 4) If stlrec == NULL and g_fval_widget == NULL (e.g. rear wheel turn in an
 *    INFO_OFF layout), keep existing g_osd_parent while still linked.
 */
static void *resolve_live_parent(void *stlrec) {
    if (stlrec != 0 && g_host.get_widget_fn != 0) {
        void *root = g_host.get_widget_fn(stlrec, WID_ROOT_LAYER);
        if (root != 0) {
            return root;
        }
    }
    if (g_fval_widget != 0) {
        void *p = walk_to_root_parent(g_fval_widget);
        if (p != 0) {
            return p;
        }
    }
    if (stlrec != 0 && g_host.get_widget_fn != 0 && g_host.check_panel_fn != 0) {
        void *raw = g_host.get_widget_fn(stlrec, WID_PAS_PANEL);
        void *panel = (raw != 0) ? g_host.check_panel_fn(raw) : 0;
        if (panel != 0) {
            void *root = walk_to_root_parent(panel);
            return (root != 0) ? root : panel;
        }
    }
    if (stlrec == 0 && g_fval_widget == 0 &&
        g_osd_widget != 0 && g_osd_parent != 0 && g_host.get_parent_fn != 0) {
        if (g_host.get_parent_fn(g_osd_widget) == g_osd_parent) {
            return g_osd_parent;
        }
    }
    return 0;
}

static void *ensure_osd_widget(void *stlrec) {
    void *parent = resolve_live_parent(stlrec);
    if (parent == 0) {
        if (g_osd_widget != 0) {
            destroy_osd_widget();
        }
        return 0;
    }
    if (g_osd_widget != 0) {
        void *actual_parent = (g_host.get_parent_fn != 0)
                              ? g_host.get_parent_fn(g_osd_widget)
                              : g_osd_parent;
        if (g_osd_parent == parent && actual_parent == parent) {
            return g_osd_widget;
        }
        destroy_osd_widget();
    }

    resolve_runtime_syms();
    if (g_host.create_footer_fn == 0 || g_host.destroy_footer_fn == 0 ||
        g_host.set_parent_fn == 0 || g_free == 0) {
        return 0;
    }
    void *w = g_host.create_footer_fn();
    if (w == 0) {
        return 0;
    }
    if (g_icon_set_scaling != 0) {
        g_icon_set_scaling((uint8_t *)w + OFF_FOOTER_ICON, 1);
    }
    g_host.set_parent_fn(w, parent);
    g_osd_widget = w;
    g_osd_parent = parent;
    return w;
}

static int preset_value_for_index(const SovietProfile *p, uint32_t idx) {
    switch (idx) {
    case 0u: return (int)p->drive_mode;
    case 1u: return (int)p->iso_val;
    case 2u: return (int)p->metering;
    case 3u: return (int)p->dro;
    case 4u: return (int)p->creative_style;
    case 5u: return (int)p->peaking_level;
    case 6u: return (int)p->peaking_color;
    case 7u: return (int)p->zebra;
    default: return 0;
    }
}

static void apply_presets(void *stlrec) {
    if (stlrec == 0 || g_host.pdm_ctor_fn == 0 || g_host.pdm_dtor_fn == 0) {
        return;
    }
    if (!g_state_loaded) {
        load_persistent_state();
    }
    resolve_runtime_syms();
    if (g_pdm_set == 0) {
        return;
    }

    uint32_t pdm[16];
    zero_mem(pdm, sizeof(pdm));
    g_host.pdm_ctor_fn(pdm, stlrec);

    uint8_t took_snapshot = 0u;
    if (!g_presets_applied && !g_persisted_presets_active) {
        zero_mem(g_stock_valid, sizeof(g_stock_valid));
        zero_mem(g_stock_snapshot, sizeof(g_stock_snapshot));
        if (g_pdm_get != 0) {
            for (uint32_t i = 0u; i < SOVIET_PRESET_COUNT; i++) {
                int pid = PRESET_PIDS[i];
                if (g_pdm_gray != 0 && g_pdm_gray(pdm, pid) != 0) {
                    continue;
                }
                int val = 0;
                if (g_pdm_get(pdm, pid, &val) &&
                    soviet_is_valid_preset_value(pid, val)) {
                    g_stock_valid[i] = 1u;
                    g_stock_snapshot[i] = (int32_t)val;
                }
            }
        }
        took_snapshot = 1u;
    }

    const SovietProfile *p = &g_profiles[g_active_idx];
    for (uint32_t i = 0u; i < SOVIET_PRESET_COUNT; i++) {
        (void)g_pdm_set(pdm, PRESET_PIDS[i], preset_value_for_index(p, i));
    }

    g_host.pdm_dtor_fn(pdm);
    g_presets_applied = 1u;
    if (!g_persisted_presets_active || took_snapshot) {
        g_persisted_presets_active = 1u;
        g_state_dirty = 1u;
        save_persistent_state();
    }
}

static void apply_single_preset(void *stlrec, int pid, int value) {
    if (stlrec == 0 || g_host.pdm_ctor_fn == 0 || g_host.pdm_dtor_fn == 0) {
        return;
    }
    resolve_runtime_syms();
    if (g_pdm_set == 0) {
        return;
    }
    uint32_t pdm[16];
    zero_mem(pdm, sizeof(pdm));
    g_host.pdm_ctor_fn(pdm, stlrec);
    (void)g_pdm_set(pdm, pid, value);
    g_host.pdm_dtor_fn(pdm);
}

static void restore_stock_presets(void *stlrec) {
    destroy_osd_widget();
    g_menu_open = 0u;
    zero_mem(&g_menu_draft, sizeof(g_menu_draft));

    if ((g_presets_applied || g_persisted_presets_active) &&
        stlrec != 0 && g_host.pdm_ctor_fn != 0 && g_host.pdm_dtor_fn != 0) {
        resolve_runtime_syms();
        if (g_pdm_set != 0) {
            uint32_t pdm[16];
            zero_mem(pdm, sizeof(pdm));
            g_host.pdm_ctor_fn(pdm, stlrec);
            /*
             * During PANORAMA -> MR / MOVIE transitions, DroHdr::setValue
             * (0x5FFC2) and MeteringMode::setValue (0x69B9E) call
             * WrapperSettingUtil::isMR / isMovieState -> getRecViewFromDial().
             * Spoofing DIAL_APERTURE strictly for the duration of this loop
             * ensures restored values write to normal still-shooting NVRAM and
             * never pollute Memory Recall or Movie slots.
             */
            g_restoring_presets = 1u;
            for (uint32_t i = 0u; i < SOVIET_PRESET_COUNT; i++) {
                int pid = PRESET_PIDS[i];
                int val = (int)g_stock_snapshot[i];
                if (g_stock_valid[i] && soviet_is_valid_preset_value(pid, val)) {
                    (void)g_pdm_set(pdm, pid, val);
                }
            }
            g_restoring_presets = 0u;
            g_host.pdm_dtor_fn(pdm);
        }
        g_presets_applied = 0u;
        g_persisted_presets_active = 0u;
        g_state_dirty = 1u;
    }

    if (g_state_dirty) {
        save_persistent_state();
    }
}

/*
 * Extract concise lens label (<= 11 chars) for the compact HUD pill so that
 * "%s 1/%u%s%s" with optional " .71" and " BW" is strictly 12..24 chars:
 *   - "Helios-44-2 58/2"   -> "Helios-44-2" (11)
 *   - "Jupiter-37A 135/3.5"-> "Jupiter-37A" (11)
 *   - "User 100/2.8"       -> "User 100"    (8)
 */
static void format_hud_short_name(const char *full_name, char *out) {
    uint8_t is_user = (
        full_name[0] == 'U' &&
        full_name[1] == 's' &&
        full_name[2] == 'e' &&
        full_name[3] == 'r' &&
        full_name[4] == ' '
    ) ? 1u : 0u;
    char stop_ch = is_user ? '/' : ' ';
    uint32_t i = 0u;
    while (i < 11u && full_name[i] != '\0' && full_name[i] != stop_ch) {
        out[i] = full_name[i];
        i++;
    }
    out[i] = '\0';
}

static int draw_osd(void *stlrec) {
    if (g_host.set_text_direct_fn == 0 ||
        g_host.set_disp_state_fn == 0 ||
        g_host.snprintf_fn == 0) {
        return 0;
    }
    void *footer = ensure_osd_widget(stlrec);
    if (footer == 0) {
        return 0;
    }

    uint8_t *fb = (uint8_t *)footer;
    void *icon = fb + OFF_FOOTER_ICON;
    void *label = fb + OFF_FOOTER_LABEL;

    char buf[288];
    char fbuf[12];
    /* Always begin GEN_Label::setTextDirect strings with UTF-8 BOM (0xEF 0xBB 0xBF). */
    buf[0] = (char)0xEF;
    buf[1] = (char)0xBB;
    buf[2] = (char)0xBF;
    buf[3] = '\0';

    if (g_menu_open) {
        uint8_t cur_i = g_menu_cursor;
        uint8_t prev_i = (uint8_t)((cur_i + SOVIET_NUM_PROFILES - 1u) & (SOVIET_NUM_PROFILES - 1u));
        uint8_t next_i = (uint8_t)((cur_i + 1u) & (SOVIET_NUM_PROFILES - 1u));
        const SovietProfile *p = &g_menu_draft;
        uint32_t cur_f = 0u;
        soviet_profile_triplet(p, &cur_f, 0, 0);
        soviet_format_fval_raw(cur_f, fbuf, sizeof(fbuf));
        uint16_t eq_mm = soviet_effective_focal_35mm(p->focal_mm, p->reducer);
        uint16_t ss_den = soviet_min_shutter_denom(p->focal_mm, p->reducer);
        uint32_t slot_num = (uint32_t)cur_i + 1u;

        (void)g_host.snprintf_fn(
            buf + 3,
            (uint32_t)(sizeof(buf) - 3u),
            "[SOVIET LENS %02u/16] 0.71x:%s B&W:%s\n"
            "  %s\n"
            "> %s F%s (eq%u 1/%u)\n"
            "  %s\n"
            "Pk:%s/%s Z:%s ^/v </>:0.71 C2:BW OK",
            slot_num,
            p->reducer ? "ON" : "OFF",
            (p->creative_style == SOVIET_CS_BW) ? "ON" : "OFF",
            g_profiles[prev_i].name,
            p->name,
            fbuf,
            (uint32_t)eq_mm,
            (uint32_t)ss_den,
            g_profiles[next_i].name,
            soviet_peaking_level_name(p->peaking_level),
            soviet_peaking_color_name(p->peaking_color),
            soviet_zebra_name(p->zebra)
        );

        /*
         * Full dark card backdrop at (0, 100) 640x196 (y = 100..296) with
         * GEN_Icon::setScalingFlag(true) so 0x0205C36E scales over all 5 lines,
         * clearing top status icons (y <= 70) and bottom Graphic Display meter
         * (y >= 355). Label local pos (8, 10) size 624x180 (5 * 32 = 160 px).
         */
        uint32_t menu_pos[2] = { F32_0, F32_100 };
        uint32_t menu_lbl_pos[2] = { F32_8, F32_10 };
        if (g_host.set_widget_pos_fn != 0) {
            g_host.set_widget_pos_fn(footer, menu_pos);
            g_host.set_widget_pos_fn(label, menu_lbl_pos);
        }
        if (g_host.set_widget_size_fn != 0) {
            g_host.set_widget_size_fn(footer, F32_640, F32_196);
        }
        if (g_icon_set_scaling != 0) {
            g_icon_set_scaling(icon, 1);
        }
        if (g_host.set_icon_size_fn != 0) {
            g_host.set_icon_size_fn(icon, F32_640, F32_196);
        }
        if (g_host.set_label_size_fn != 0) {
            g_host.set_label_size_fn(label, F32_624, F32_180);
        }
        if (g_host.set_font_size_fn != 0) {
            g_host.set_font_size_fn(label, FONT_SIZE_MENU);
        }
        if (g_host.set_line_gap_fn != 0) {
            g_host.set_line_gap_fn(label, LINE_GAP_MENU);
        }
        if (g_host.set_auto_line_fn != 0) {
            g_host.set_auto_line_fn(label, 1);
        }
        g_host.set_text_direct_fn(label, buf);
        g_host.set_disp_state_fn(footer, 1);
        return 1;
    }

    const SovietProfile *p = &g_profiles[g_active_idx];
    uint16_t ss_den = soviet_min_shutter_denom(p->focal_mm, p->reducer);
    char short_name[12];
    format_hud_short_name(p->name, short_name);

    /*
     * Concise ASCII HUD format ("%s 1/%u%s%s", 12..24 chars across all 64 states)
     * with conditional " .71" and " BW" badges; no duplicate F, no STD, no Fn:Lens.
     */
    (void)g_host.snprintf_fn(
        buf + 3,
        (uint32_t)(sizeof(buf) - 3u),
        "%s 1/%u%s%s",
        short_name,
        (uint32_t)ss_den,
        p->reducer ? " .71" : "",
        (p->creative_style == SOVIET_CS_BW) ? " BW" : ""
    );

    uint32_t text_len = 0u;
    while (buf[3u + text_len] != '\0') {
        text_len++;
    }
    uint32_t pill_w_f32 = HUD_BUCKETS[3].pill_w_f32;
    uint32_t label_w_f32 = HUD_BUCKETS[3].label_w_f32;
    for (uint32_t b = 0u; b < 3u; b++) {
        if (text_len <= (uint32_t)HUD_BUCKETS[b].max_len) {
            pill_w_f32 = HUD_BUCKETS[b].pill_w_f32;
            label_w_f32 = HUD_BUCKETS[b].label_w_f32;
            break;
        }
    }

    /*
     * Dynamic non-overlapping HUD pill at (4, 392) height 36 (y=392..428),
     * label local pos (6, 4) height 28, right edge x <= 280 clearing Sony's
     * DISP=Graphic Display meter (x >= 280) as well as LEFTFN (y <= 390),
     * LCD bottom bar (y >= 430), EVF footer (y >= 455), and right icons.
     */
    uint32_t hud_pos[2] = { F32_4, F32_392 };
    uint32_t hud_lbl_pos[2] = { F32_6, F32_4 };
    if (g_host.set_widget_pos_fn != 0) {
        g_host.set_widget_pos_fn(footer, hud_pos);
        g_host.set_widget_pos_fn(label, hud_lbl_pos);
    }
    if (g_host.set_widget_size_fn != 0) {
        g_host.set_widget_size_fn(footer, pill_w_f32, F32_36);
    }
    if (g_icon_set_scaling != 0) {
        g_icon_set_scaling(icon, 1);
    }
    if (g_host.set_icon_size_fn != 0) {
        g_host.set_icon_size_fn(icon, pill_w_f32, F32_36);
    }
    if (g_host.set_label_size_fn != 0) {
        g_host.set_label_size_fn(label, label_w_f32, F32_28);
    }
    if (g_host.set_font_size_fn != 0) {
        g_host.set_font_size_fn(label, FONT_SIZE_HUD);
    }
    if (g_host.set_line_gap_fn != 0) {
        g_host.set_line_gap_fn(label, LINE_GAP_HUD);
    }
    if (g_host.set_auto_line_fn != 0) {
        g_host.set_auto_line_fn(label, 0);
    }

    if (!g_hud_visible) {
        g_host.set_disp_state_fn(footer, 0);
        return 1;
    }

    g_host.set_text_direct_fn(label, buf);
    g_host.set_disp_state_fn(footer, 1);
    return 1;
}

static int soviet_on_fval(void *act_fval) {
    if (!g_soviet_active || act_fval == 0) {
        return 0;
    }
    if (!g_state_loaded) {
        load_persistent_state();
    }
    g_fval_widget = act_fval;

    if (g_host.set_text_direct_fn == 0 || g_host.set_disp_state_fn == 0) {
        return 0;
    }
    uint32_t cur_f = 0u;
    soviet_profile_triplet(&g_profiles[g_active_idx], &cur_f, 0, 0);
    char buf[16];
    soviet_format_fval(cur_f, buf, sizeof(buf));
    g_host.set_text_direct_fn((uint8_t *)act_fval + OFF_FVAL_GEN_LABEL, buf);
    if (g_host.fval_style_fn != 0) {
        g_host.fval_style_fn(act_fval);
    }
    g_host.set_disp_state_fn((uint8_t *)act_fval + OFF_FVAL_FIXED_LABEL, 1);

    /* Re-attach HUD on initial Live View/EVF entry or after DISP layout toggles. */
    void *fval_root = walk_to_root_parent(act_fval);
    void *osd_actual_parent = (g_osd_widget != 0 && g_host.get_parent_fn != 0)
                              ? g_host.get_parent_fn(g_osd_widget)
                              : g_osd_parent;
    if (g_osd_widget == 0 ||
        (fval_root != 0 && (fval_root != g_osd_parent || osd_actual_parent != fval_root))) {
        (void)draw_osd(0);
    }
    return 1;
}

static void refresh_fval_if_live(void) {
    if (g_soviet_active && g_fval_widget != 0) {
        (void)soviet_on_fval(g_fval_widget);
    }
}

static void soviet_on_fval_destroy(void *act_fval) {
    if (g_fval_widget == act_fval) {
        g_fval_widget = 0;
    }
    destroy_osd_widget();
}

static int soviet_on_dial(int raw_dial) {
    if (g_restoring_presets) {
        return DIAL_APERTURE;
    }
    if (raw_dial == DIAL_PANORAMA) {
        g_soviet_active = 1u;
        if (g_host.active_flag_ptr != 0) {
            *g_host.active_flag_ptr = 1u;
        }
        return DIAL_APERTURE;
    }
    g_soviet_active = 0u;
    g_consumed_keys_mask = 0u;
    if (g_host.active_flag_ptr != 0) {
        *g_host.active_flag_ptr = 0u;
    }
    return raw_dial;
}

static void soviet_on_stlrec_entry(void *stlrec) {
    if (stlrec != 0) {
        g_active_stlrec = stlrec;
    }
    g_consumed_keys_mask = 0u;
    if (g_soviet_active) {
        load_persistent_state();
        if (!g_presets_applied) {
            apply_presets(stlrec);
        }
        (void)draw_osd(stlrec);
    }
}

static void soviet_on_stlrec_sync(void *stlrec) {
    if (stlrec != 0) {
        g_active_stlrec = stlrec;
    }
    if (g_soviet_active) {
        load_persistent_state();
        if (!g_presets_applied) {
            apply_presets(stlrec);
        }
        (void)draw_osd(stlrec);
    } else {
        g_consumed_keys_mask = 0u;
        if (!g_state_loaded) {
            load_persistent_state();
        }
        if (g_presets_applied || g_persisted_presets_active ||
            g_menu_open || g_osd_widget != 0) {
            restore_stock_presets(stlrec);
        }
    }
}

static void leave_stlrec_view(void *stlrec, int clear_fval) {
    destroy_osd_widget();
    g_active_stlrec = 0;
    g_consumed_keys_mask = 0u;
    if (clear_fval) {
        g_fval_widget = 0;
    }
    g_menu_open = 0u;
    zero_mem(&g_menu_draft, sizeof(g_menu_draft));

    if (g_soviet_active) {
        /*
         * Dial is still on PANORAMA (e.g. entering MENU, Playback, or sub-state):
         * discard any uncommitted menu draft, flush dirty state, keep Soviet
         * presets active.
         */
        if (g_state_dirty) {
            save_persistent_state();
        }
    } else {
        /*
         * Dial rotated out of PANORAMA (e.g. PANORAMA -> MOVIE / MR / SCN):
         * restore stock presets, flush clean state, clear active flags.
         */
        if (g_presets_applied || g_persisted_presets_active) {
            restore_stock_presets(stlrec);
        } else if (g_state_dirty) {
            save_persistent_state();
        }
        if (g_host.active_flag_ptr != 0) {
            *g_host.active_flag_ptr = 0u;
        }
    }
}

static void soviet_on_stlrec_exit(void *stlrec) {
    leave_stlrec_view(stlrec, 0);
}

static void soviet_on_stlrec_destroy(void *stlrec) {
    leave_stlrec_view(stlrec, 1);
}

static void close_menu_discard_draft(void *stlrec) {
    g_menu_open = 0u;
    zero_mem(&g_menu_draft, sizeof(g_menu_draft));
    (void)draw_osd(stlrec);
}

static uint16_t consumed_bit_for_base(uint32_t base) {
    switch (base) {
    case EV_BASE_FN:       return (uint16_t)KMASK_FN;
    case EV_BASE_AEL:      return (uint16_t)KMASK_AEL;
    case EV_BASE_DEL_C2:   return (uint16_t)KMASK_DEL_C2;
    case EV_BASE_C2_ALIAS: return (uint16_t)KMASK_C2_ALIAS;
    case EV_BASE_CENTER:   return (uint16_t)KMASK_CENTER;
    case EV_BASE_UP:       return (uint16_t)KMASK_UP;
    case EV_BASE_DOWN:     return (uint16_t)KMASK_DOWN;
    case EV_BASE_RIGHT:    return (uint16_t)KMASK_RIGHT;
    case EV_BASE_LEFT:     return (uint16_t)KMASK_LEFT;
    default:               return 0u;
    }
}

static int soviet_on_func_event(uint32_t raw_event, uint32_t mode) {
    /*
     * Strict view & mode isolation:
     *   - g_soviet_active == 1 only on physical PANORAMA dial (8).
     *   - g_active_stlrec != NULL only between ViewStlrec::ProductEntry (0x12E730)
     *     / layout sync (0x139744) and ViewStlrec::ProductExit (0x12E890).
     *   - mode == 4 only in ViewStlrec Aperture Priority Live View (never in
     *     AutoReview 0x15, ViewSinglePb 0x15, ViewMenu/ViewFnMenu 0x17,
     *     ViewFocusMagnification 0x18, or ViewMovieRec 0xE..0x1A).
     */
    if (!g_soviet_active || g_active_stlrec == 0 || mode != FUNC_MODE_STLREC_A) {
        return 0;
    }
    void *stlrec = g_active_stlrec;

    /*
     * Discrete wheel & synthetic 0x1507xxxx events (no release nibble):
     *   - filterEventFunc (viewUnified2.so:0x181FB8) prepends synthetic
     *     0x150701A0 before every input event (except 0x150700C0) and
     *     0x15070010 before S1/S2/MENU/PLAY/etc.
     *   - Only DIAL1/DIAL2 step the open menu cursor; all other 0x1507xxxx
     *     events (0x150701A0, 0x15070010, lens ring 0x150701DA/DB, etc.) MUST
     *     pass through (return 0) without closing the menu.
     */
    if ((raw_event & 0xFFFF0000u) == EV_PREFIX_DIAL) {
        if (!g_menu_open) {
            return 0;
        }
        if (raw_event == EV_DIAL1_L || raw_event == EV_DIAL2_L) {
            g_menu_cursor = (uint8_t)((g_menu_cursor + SOVIET_NUM_PROFILES - 1u) & (SOVIET_NUM_PROFILES - 1u));
            copy_mem(&g_menu_draft, &g_profiles[g_menu_cursor], sizeof(g_menu_draft));
            (void)draw_osd(stlrec);
            return 1;
        }
        if (raw_event == EV_DIAL1_R || raw_event == EV_DIAL2_R) {
            g_menu_cursor = (uint8_t)((g_menu_cursor + 1u) & (SOVIET_NUM_PROFILES - 1u));
            copy_mem(&g_menu_draft, &g_profiles[g_menu_cursor], sizeof(g_menu_draft));
            (void)draw_osd(stlrec);
            return 1;
        }
        return 0;
    }

    /* Non-tact hardware switch/sensor events (EVF eye sensor, LCD hinge, etc.): pass through. */
    if ((raw_event & 0xFFFF0000u) != EV_PREFIX_TACT) {
        return 0;
    }

    uint32_t base = raw_event & 0xFFFFFFF0u;
    uint32_t nibble = raw_event & 0x0000000Fu;

    /* Always pass through C1 (Focus Magnifier), S1_1/S1_2/S2, MENU, PLAY. */
    if (base == EV_BASE_C1 ||
        base == EV_BASE_S1_1 ||
        base == EV_BASE_S1_2 ||
        base == EV_BASE_S2 ||
        base == EV_BASE_MENU ||
        base == EV_BASE_PLAY) {
        if (g_menu_open && nibble != EV_NIBBLE_RELEASE) {
            close_menu_discard_draft(stlrec);
        }
        return 0;
    }

    uint16_t kmask = consumed_bit_for_base(base);

    /*
     * Per-button press/repeat/long-press/release tracking:
     *   - If a button press (nibble == 0x2) was consumed by Soviet Mode, its bit
     *     is latched in g_consumed_keys_mask so subsequent repeat (0x4),
     *     long-press (0xC), and release (0x1) nibbles are also suppressed with
     *     EVENT_NONE (0x11012004u) — even if that press just closed the menu.
     *   - If a button was held BEFORE entering PANORAMA (or passed through while
     *     menu was closed), its bit is 0, so its release passes cleanly to stock.
     */
    if (nibble == EV_NIBBLE_RELEASE) {
        if (kmask != 0u && (g_consumed_keys_mask & kmask) != 0u) {
            g_consumed_keys_mask = (uint16_t)(g_consumed_keys_mask & (uint16_t)~kmask);
            return 1;
        }
        return 0;
    }
    if (nibble != EV_NIBBLE_PRESS) {
        if (kmask != 0u && (g_consumed_keys_mask & kmask) != 0u) {
            return 1;
        }
        return 0;
    }

    if (!g_presets_applied) {
        load_persistent_state();
        apply_presets(stlrec);
    }

    if (!g_menu_open) {
        if (base == EV_BASE_FN) {
            g_menu_cursor = g_active_idx;
            copy_mem(&g_menu_draft, &g_profiles[g_menu_cursor], sizeof(g_menu_draft));
            g_menu_open = 1u;
            if (!draw_osd(stlrec)) {
                g_menu_open = 0u;
                zero_mem(&g_menu_draft, sizeof(g_menu_draft));
                return 0;
            }
            g_consumed_keys_mask = (uint16_t)(g_consumed_keys_mask | kmask);
            return 1;
        }
        if (base == EV_BASE_AEL) {
            SovietProfile *p = &g_profiles[g_active_idx];
            p->reducer = p->reducer ? 0u : 1u;
            g_state_dirty = 1u;
            save_persistent_state();
            refresh_fval_if_live();
            (void)draw_osd(stlrec);
            g_consumed_keys_mask = (uint16_t)(g_consumed_keys_mask | kmask);
            return 1;
        }
        if (base == EV_BASE_DEL_C2 || base == EV_BASE_C2_ALIAS) {
            SovietProfile *p = &g_profiles[g_active_idx];
            p->creative_style = (p->creative_style == SOVIET_CS_BW)
                                ? SOVIET_CS_STANDARD
                                : SOVIET_CS_BW;
            apply_single_preset(stlrec, SOVIET_PID_CREATIVE_STYLE, (int)p->creative_style);
            g_state_dirty = 1u;
            save_persistent_state();
            (void)draw_osd(stlrec);
            g_consumed_keys_mask = (uint16_t)(g_consumed_keys_mask | kmask);
            return 1;
        }
        return 0;
    }

    /*
     * Menu open navigation: all edits are staged exclusively in g_menu_draft.
     * Moving the cursor (UP/DOWN/DIAL1/DIAL2) discards uncommitted draft edits
     * on the previous slot and loads the newly selected slot into g_menu_draft.
     * Only EV_BASE_CENTER commits g_menu_draft to g_profiles[g_menu_cursor].
     */
    switch (base) {
    case EV_BASE_UP:
        g_menu_cursor = (uint8_t)((g_menu_cursor + SOVIET_NUM_PROFILES - 1u) & (SOVIET_NUM_PROFILES - 1u));
        copy_mem(&g_menu_draft, &g_profiles[g_menu_cursor], sizeof(g_menu_draft));
        (void)draw_osd(stlrec);
        g_consumed_keys_mask = (uint16_t)(g_consumed_keys_mask | kmask);
        return 1;
    case EV_BASE_DOWN:
        g_menu_cursor = (uint8_t)((g_menu_cursor + 1u) & (SOVIET_NUM_PROFILES - 1u));
        copy_mem(&g_menu_draft, &g_profiles[g_menu_cursor], sizeof(g_menu_draft));
        (void)draw_osd(stlrec);
        g_consumed_keys_mask = (uint16_t)(g_consumed_keys_mask | kmask);
        return 1;
    case EV_BASE_LEFT:
    case EV_BASE_RIGHT:
        g_menu_draft.reducer = g_menu_draft.reducer ? 0u : 1u;
        (void)draw_osd(stlrec);
        g_consumed_keys_mask = (uint16_t)(g_consumed_keys_mask | kmask);
        return 1;
    case EV_BASE_DEL_C2:
    case EV_BASE_C2_ALIAS:
        g_menu_draft.creative_style = (g_menu_draft.creative_style == SOVIET_CS_BW)
                                      ? SOVIET_CS_STANDARD
                                      : SOVIET_CS_BW;
        (void)draw_osd(stlrec);
        g_consumed_keys_mask = (uint16_t)(g_consumed_keys_mask | kmask);
        return 1;
    case EV_BASE_AEL:
        g_menu_draft.peaking_level = (uint8_t)((g_menu_draft.peaking_level + 1u) & 3u);
        (void)draw_osd(stlrec);
        g_consumed_keys_mask = (uint16_t)(g_consumed_keys_mask | kmask);
        return 1;
    case EV_BASE_CENTER:
        copy_mem(&g_profiles[g_menu_cursor], &g_menu_draft, sizeof(g_menu_draft));
        g_active_idx = g_menu_cursor;
        g_menu_open = 0u;
        zero_mem(&g_menu_draft, sizeof(g_menu_draft));
        g_state_dirty = 1u;
        apply_presets(stlrec);
        save_persistent_state();
        refresh_fval_if_live();
        (void)draw_osd(stlrec);
        g_consumed_keys_mask = (uint16_t)(g_consumed_keys_mask | kmask);
        return 1;
    case EV_BASE_FN:
        close_menu_discard_draft(stlrec);
        g_consumed_keys_mask = (uint16_t)(g_consumed_keys_mask | kmask);
        return 1;
    default:
        /* Other key (MOVIE, ZOOM, etc.): discard draft, close menu, pass through. */
        close_menu_discard_draft(stlrec);
        return 0;
    }
}

/*
 * Hook target for viewUnified2.so:0x244E60(int step) (@M00B cmd 0x2D param 0x1A7).
 * Sign convention verified against WrapperAperture::setAperture (0x1B2D40):
 *   step > 0 -> close / stop down toward max f-number (F2.0 -> F2.8 -> F4.0...)
 *   step < 0 -> open wider toward min f-number (F4.0 -> F2.8 -> F2.0...)
 *   step == 0 -> pass through to stock 0x244E60.
 * While g_menu_open, returns 1 to suppress cmd 0x2D without stepping aperture.
 */
static int soviet_on_aperture_shift(int step) {
    if (!g_soviet_active || step == 0) {
        return 0;
    }
    if (g_menu_open) {
        return 1;
    }
    if (!g_state_loaded) {
        load_persistent_state();
    }
    SovietProfile *p = &g_profiles[g_active_idx];
    uint8_t count = soviet_profile_stop_count(p);
    if (count == 0u) {
        return 1;
    }
    if (step > 0) {
        uint32_t delta = (step > 16) ? 16u : (uint32_t)step;
        uint32_t target = (uint32_t)p->aperture_idx + delta;
        if (target >= (uint32_t)count) {
            target = (uint32_t)count - 1u;
        }
        if (p->aperture_idx != (uint8_t)target) {
            p->aperture_idx = (uint8_t)target;
            g_state_dirty = 1u;
        }
    } else {
        uint32_t delta = (step < -16) ? 16u : (uint32_t)(-step);
        uint32_t cur = (uint32_t)p->aperture_idx;
        uint8_t target = (cur > delta) ? (uint8_t)(cur - delta) : 0u;
        if (p->aperture_idx != target) {
            p->aperture_idx = target;
            g_state_dirty = 1u;
        }
    }
    refresh_fval_if_live();
    void *osd_ctx = (g_fval_widget != 0 || g_osd_widget != 0) ? (void *)0 : g_active_stlrec;
    if (osd_ctx != 0 || g_fval_widget != 0 || g_osd_widget != 0) {
        (void)draw_osd(osd_ctx);
    }
    return 1;
}

static int soviet_on_step(int orig_ret) {
    if (!g_soviet_active) {
        return orig_ret;
    }
    return (orig_ret == 2) ? 0 : orig_ret;
}

static int soviet_on_get_aperture(uint32_t *cur, uint32_t *open_f, uint32_t *close_f) {
    if (!g_soviet_active) {
        return 0;
    }
    if (!g_state_loaded) {
        load_persistent_state();
    }
    soviet_profile_triplet(&g_profiles[g_active_idx], cur, open_f, close_f);
    return 1;
}

static int soviet_on_scale(uint8_t *valid, uint32_t *cur, uint32_t *open_f, uint32_t *close_f) {
    if (!g_soviet_active) {
        return 0;
    }
    if (!g_state_loaded) {
        load_persistent_state();
    }
    uint32_t c = 0u, o = 0u, cl = 0u;
    soviet_profile_triplet(&g_profiles[g_active_idx], &c, &o, &cl);
    if (cur != 0) {
        *cur = c;
    }
    if (open_f != 0) {
        *open_f = o;
    }
    if (close_f != 0) {
        *close_f = cl;
    }
    if (valid != 0) {
        *valid = 1u;
    }
    return 1;
}

static int soviet_on_icon(void) {
    if (!g_soviet_active) {
        return -1;
    }
    if (!g_state_loaded) {
        load_persistent_state();
    }
    uint32_t cur_f = 0u;
    soviet_profile_triplet(&g_profiles[g_active_idx], &cur_f, 0, 0);
    return (int)soviet_nearest_icon(cur_f, g_host.icon_table);
}

static const SovietVtbl g_vtbl = {
    soviet_on_dial,
    soviet_on_stlrec_entry,
    soviet_on_stlrec_sync,
    soviet_on_stlrec_exit,
    soviet_on_stlrec_destroy,
    soviet_on_fval,
    soviet_on_fval_destroy,
    soviet_on_func_event,
    soviet_on_aperture_shift,
    soviet_on_step,
    soviet_on_get_aperture,
    soviet_on_scale,
    soviet_on_icon,
};

__attribute__((visibility("default")))
const SovietVtbl *soviet_init(const SovietHostApi *host) {
    if (host == 0 || host->api_version != SOVIET_API_VERSION) {
        return 0;
    }
    copy_mem(&g_host, host, sizeof(g_host));

    if (!g_initialized) {
        soviet_profiles_init_defaults(g_profiles);
        zero_mem(&g_menu_draft, sizeof(g_menu_draft));
        g_active_idx = 0u;
        g_menu_cursor = 0u;
        g_hud_visible = 1u;
        g_consumed_keys_mask = 0u;
        g_soviet_active = 0u;
        g_presets_applied = 0u;
        g_persisted_presets_active = 0u;
        g_restoring_presets = 0u;
        g_state_dirty = 0u;
        g_menu_open = 0u;
        g_active_stlrec = 0;
        g_fval_widget = 0;
        g_osd_widget = 0;
        g_osd_parent = 0;
        g_initialized = 1u;
        zero_mem(g_stock_valid, sizeof(g_stock_valid));
        zero_mem(g_stock_snapshot, sizeof(g_stock_snapshot));
    }
    if (g_host.active_flag_ptr != 0) {
        *g_host.active_flag_ptr = g_soviet_active ? 1u : 0u;
    }
    return &g_vtbl;
}

#ifdef SOVIET_HOST_TEST
void soviet_test_reset(void) {
    zero_mem(&g_host, sizeof(g_host));
    zero_mem(g_profiles, sizeof(g_profiles));
    zero_mem(&g_menu_draft, sizeof(g_menu_draft));
    g_initialized = 0u;
    g_syms_resolved = 0u;
    g_icon_sym_resolved = 0u;
    g_state_loaded = 0u;
    g_soviet_active = 0u;
    g_presets_applied = 0u;
    g_persisted_presets_active = 0u;
    g_restoring_presets = 0u;
    g_state_dirty = 0u;
    g_menu_open = 0u;
    g_menu_cursor = 0u;
    g_active_idx = 0u;
    g_hud_visible = 1u;
    g_consumed_keys_mask = 0u;
    g_active_stlrec = 0;
    g_fval_widget = 0;
    g_osd_widget = 0;
    g_osd_parent = 0;
    zero_mem(g_stock_valid, sizeof(g_stock_valid));
    zero_mem(g_stock_snapshot, sizeof(g_stock_snapshot));
    g_pdm_get = 0;
    g_pdm_set = 0;
    g_pdm_gray = 0;
    g_icon_set_scaling = 0;
    g_free = 0;
    g_open = 0;
    g_read = 0;
    g_write = 0;
    g_close = 0;
    g_fsync = 0;
    g_rename = 0;
}

void soviet_test_set_pdm_funcs(
    int (*get_fn)(void *pdm, int pid, int *out),
    int (*set_fn)(void *pdm, int pid, int val),
    int (*gray_fn)(void *pdm, int pid)
) {
    g_pdm_get = get_fn;
    g_pdm_set = set_fn;
    g_pdm_gray = gray_fn;
    g_syms_resolved = 1u;
}

void soviet_test_set_free_func(void (*free_fn)(void *ptr)) {
    g_free = free_fn;
    g_syms_resolved = 1u;
}

void soviet_test_set_io_funcs(
    int (*open_fn)(const char *path, int flags, ...),
    int (*read_fn)(int fd, void *buf, uint32_t len),
    int (*write_fn)(int fd, const void *buf, uint32_t len),
    int (*close_fn)(int fd),
    int (*fsync_fn)(int fd),
    int (*rename_fn)(const char *oldp, const char *newp)
) {
    g_open = open_fn;
    g_read = read_fn;
    g_write = write_fn;
    g_close = close_fn;
    g_fsync = fsync_fn;
    g_rename = rename_fn;
}
#endif
