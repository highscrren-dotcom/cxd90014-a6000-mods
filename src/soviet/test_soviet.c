#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "soviet_api.h"
#include "soviet_profiles.h"

/* Mock scene-graph base & widgets matching viewUnified2.so / libObj.so */
typedef struct MockWidgetNode {
    uint32_t tag;
    void    *parent;
} MockWidgetNode;

typedef struct MockFooter {
    uint8_t  raw[0x72C]; /* Exact 0x72C size allocated by 0x1EBFB4 factory */
    int      allocated;
    int      constructed;
    int      destroyed;
    int      icon_scaling;
    void    *parent;
} MockFooter;

typedef struct MockIconIris {
    uint8_t  pad_fixed[0x1B0];
    uint8_t  fixed[0x1AC]; /* +0x1B0: PAS_LabelFixedFont */
    uint8_t  label[0x360]; /* +0x35C: GEN_Label */
    uint32_t timer_id;     /* +0x6BC: ux::core::ID timer handle (NOT a 0/1 mode flag!) */
    uint32_t prop_state;   /* +0x6C0..0x6C3 (exact 0x6C4 ACT_IconIris size) */
    void    *parent;
} MockIconIris;

_Static_assert(offsetof(MockIconIris, fixed) == 0x1B0u, "ACT_IconIris +0x1B0");
_Static_assert(offsetof(MockIconIris, label) == 0x35Cu, "ACT_IconIris +0x35C");
_Static_assert(offsetof(MockIconIris, timer_id) == 0x6BCu, "ACT_IconIris +0x6BC");
_Static_assert(offsetof(MockIconIris, prop_state) + sizeof(uint32_t) == 0x6C4u, "ACT_IconIris 0x6C4");

#define MAX_MOCK_FOOTERS 8

static MockWidgetNode   g_mock_root1;
static MockWidgetNode   g_mock_root2;
static MockWidgetNode   g_mock_sublayout1;
static MockWidgetNode   g_mock_sublayout2;
static MockWidgetNode   g_mock_panel;
static MockFooter       g_footer_pool[MAX_MOCK_FOOTERS];
static MockFooter      *g_cur_footer = 0;
static MockIconIris     g_mock_fval;

static int              g_root_layer_present = 1;
static int              g_panel_present = 1;
static int              g_live_footers = 0;
static int              g_footer_create_calls = 0;
static int              g_footer_dtor_calls = 0;
static int              g_footer_free_calls = 0;

static uint32_t         g_active_flag = 0u;
static uint32_t         g_last_pos[2] = { 0u, 0u };
static uint32_t         g_last_label_pos[2] = { 0u, 0u };
static uint32_t         g_last_w = 0u, g_last_h = 0u;
static uint32_t         g_last_icon_w = 0u, g_last_icon_h = 0u;
static int              g_last_icon_scaling = -1;
static int              g_icon_scaling_calls = 0;
static uint32_t         g_last_label_w = 0u, g_last_label_h = 0u;
static int              g_last_auto_line = -1;
static uint8_t          g_last_line_gap = 0u;
static uint32_t         g_last_font_size = 0u;
static int              g_footer_vis = -1;
static int              g_fval_vis = -1;
static int              g_fval_style_calls = 0;
static char             g_footer_text[512];
static char             g_fval_text[64];

static int              g_cam_settings[256];
static uint8_t          g_cam_grayed[256];
static uint8_t          g_cam_written[256];
static int              g_set_calls = 0;
static int              g_pdm_ctor_calls = 0;
static int              g_pdm_dtor_calls = 0;

static const SovietVtbl *g_cur_vtbl = 0;
static int              g_physical_dial = 5;
static int              g_dial_seen_during_set = -1;

static int              g_setting_fs_readonly = 0;
static int              g_bad_sd_path_seen = 0;
static uint8_t          g_fake_main_file[256];
static uint32_t         g_fake_main_len = 0u;
static int              g_fake_main_exists = 0;
static uint8_t          g_fake_sd_file[256];
static uint32_t         g_fake_sd_len = 0u;
static int              g_fake_sd_exists = 0;
static uint32_t         g_fake_rd_pos = 0u;
static uint8_t          g_fake_tmp[256];
static uint32_t         g_fake_tmp_len = 0u;

static const uint32_t MOCK_ICON_TABLE[SOVIET_ICON_COUNT] = {
    100u, 110u, 120u, 140u, 170u, 180u, 200u, 250u, 280u,
    350u, 400u, 450u, 560u, 630u, 800u, 1100u, 1600u, 2200u
};

static MockFooter *find_pool_footer(const void *w) {
    for (int i = 0; i < MAX_MOCK_FOOTERS; i++) {
        if ((const void *)&g_footer_pool[i] == w) {
            return &g_footer_pool[i];
        }
    }
    return 0;
}

static int mock_snprintf(char *buf, uint32_t sz, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, (size_t)sz, fmt, ap);
    va_end(ap);
    return r;
}

static void *mock_get_widget(void *view, uint32_t wid) {
    (void)view;
    /* Dead WID_PAS_FOOTER_GUIDE (0x7C45BD85) does NOT exist in ViewStlrec! */
    assert(wid != 0x7C45BD85u);
    if (wid == 0x984516C0u && g_root_layer_present) {
        return &g_mock_root1;
    }
    if (wid == 0x17AA1727u && g_panel_present) {
        return &g_mock_panel;
    }
    return 0;
}

static void *mock_check_panel(void *w) {
    return (w == &g_mock_panel) ? w : 0;
}

static void *mock_create_footer(void) {
    for (int i = 0; i < MAX_MOCK_FOOTERS; i++) {
        if (!g_footer_pool[i].allocated) {
            memset(&g_footer_pool[i], 0, sizeof(g_footer_pool[i]));
            g_footer_pool[i].allocated = 1;
            g_footer_pool[i].constructed = 1;
            g_footer_pool[i].destroyed = 0;
            g_footer_pool[i].icon_scaling = 0; /* GEN_Icon::C1 (libObj.so:0xEF0A6) default */
            g_footer_pool[i].parent = 0;
            g_cur_footer = &g_footer_pool[i];
            g_live_footers++;
            g_footer_create_calls++;
            /* PAS_FooterGuide ctor defaults (0x2F5150) */
            g_last_font_size = 0x0207A010u;
            g_last_line_gap = 46u;
            g_last_auto_line = 0;
            g_last_label_pos[0] = 0x41000000u; /* 8.0f */
            g_last_label_pos[1] = 0x41400000u; /* 12.0f */
            return &g_footer_pool[i];
        }
    }
    assert(!"exhausted MockFooter pool");
    return 0;
}

static void mock_destroy_footer(void *w) {
    MockFooter *f = find_pool_footer(w);
    assert(f != 0);
    assert(f->allocated == 1);
    assert(f->constructed == 1);
    assert(f->destroyed == 0);
    f->parent = 0;
    f->destroyed = 1;
    g_footer_dtor_calls++;
}

static void mock_free(void *ptr) {
    MockFooter *f = find_pool_footer(ptr);
    assert(f != 0);
    assert(f->allocated == 1);
    assert(f->destroyed == 1);
    f->allocated = 0;
    f->constructed = 0;
    if (g_cur_footer == f) {
        g_cur_footer = 0;
    }
    g_live_footers--;
    g_footer_free_calls++;
    assert(g_live_footers >= 0);
}

static void *mock_get_parent(const void *w) {
    const MockFooter *f = find_pool_footer(w);
    if (f != 0) {
        assert(f->allocated && !f->destroyed);
        return f->parent;
    }
    if (w == &g_mock_fval) {
        return g_mock_fval.parent;
    }
    if (w == &g_mock_panel) {
        return g_mock_panel.parent;
    }
    if (w == &g_mock_sublayout1) {
        return g_mock_sublayout1.parent;
    }
    if (w == &g_mock_sublayout2) {
        return g_mock_sublayout2.parent;
    }
    if (w == &g_mock_root1) {
        return g_mock_root1.parent;
    }
    if (w == &g_mock_root2) {
        return g_mock_root2.parent;
    }
    return 0;
}

static void mock_set_parent(void *w, void *parent) {
    /* Widget::setParent(WidgetBase&) at libObj.so:0x5B5DE6 dereferences [r1]! */
    assert(parent != 0);
    MockFooter *f = find_pool_footer(w);
    assert(f != 0 && f->allocated && !f->destroyed);
    f->parent = parent;
}

/* Simulate WidgetBase::~WidgetBase (libObj.so:0x7A15E4): unlinks children without freeing. */
static void simulate_parent_teardown(void *dead_parent) {
    for (int i = 0; i < MAX_MOCK_FOOTERS; i++) {
        if (g_footer_pool[i].allocated && !g_footer_pool[i].destroyed &&
            g_footer_pool[i].parent == dead_parent) {
            g_footer_pool[i].parent = 0;
        }
    }
    if (g_mock_fval.parent == dead_parent) {
        g_mock_fval.parent = 0;
    }
    if (g_mock_sublayout1.parent == dead_parent) {
        g_mock_sublayout1.parent = 0;
    }
    if (g_mock_sublayout2.parent == dead_parent) {
        g_mock_sublayout2.parent = 0;
    }
    if (g_mock_panel.parent == dead_parent) {
        g_mock_panel.parent = 0;
    }
}

static void mock_set_disp(void *w, int vis) {
    MockFooter *f = find_pool_footer(w);
    if (f != 0) {
        assert(f->allocated && !f->destroyed);
        g_footer_vis = vis;
    } else if (w == (g_mock_fval.pad_fixed + 0x1B0)) {
        g_fval_vis = vis;
    }
}

static void mock_set_text(void *lbl, const char *s) {
    if (g_cur_footer != 0 && lbl == (g_cur_footer->raw + 0x3CC)) {
        strncpy(g_footer_text, s, sizeof(g_footer_text) - 1u);
        g_footer_text[sizeof(g_footer_text) - 1u] = '\0';
    } else if (lbl == (g_mock_fval.pad_fixed + 0x35C)) {
        strncpy(g_fval_text, s, sizeof(g_fval_text) - 1u);
        g_fval_text[sizeof(g_fval_text) - 1u] = '\0';
    } else {
        assert(!"mock_set_text called with unknown label pointer");
    }
}

static void mock_set_auto_line(void *lbl, int en) {
    assert(g_cur_footer != 0 && lbl == (g_cur_footer->raw + 0x3CC));
    g_last_auto_line = en;
}

static void mock_set_line_gap(void *lbl, uint8_t px) {
    assert(g_cur_footer != 0 && lbl == (g_cur_footer->raw + 0x3CC));
    g_last_line_gap = px;
}

static void mock_set_font_size(void *lbl, uint32_t id) {
    assert(g_cur_footer != 0 && lbl == (g_cur_footer->raw + 0x3CC));
    g_last_font_size = id;
}

static void mock_set_label_size(void *lbl, uint32_t w, uint32_t h) {
    assert(g_cur_footer != 0 && lbl == (g_cur_footer->raw + 0x3CC));
    g_last_label_w = w;
    g_last_label_h = h;
}

static void mock_set_icon_scaling(void *ic, int en) {
    assert(g_cur_footer != 0 && ic == (g_cur_footer->raw + 0x1AC));
    assert(en == 1);
    g_cur_footer->icon_scaling = en;
    g_last_icon_scaling = en;
    g_icon_scaling_calls++;
}

static void *mock_dlsym(void *handle, const char *sym) {
    assert(sym != 0);
    if (handle == 0 && strcmp(sym, "_ZN8GEN_Icon14setScalingFlagEb") == 0) {
        union {
            void (*fn)(void *, int);
            void *ptr;
        } u;
        u.fn = mock_set_icon_scaling;
        return u.ptr;
    }
    return 0;
}

static void mock_set_icon_size(void *ic, uint32_t w, uint32_t h) {
    assert(g_cur_footer != 0 && ic == (g_cur_footer->raw + 0x1AC));
    assert(g_cur_footer->icon_scaling == 1);
    g_last_icon_w = w;
    g_last_icon_h = h;
}

static void mock_set_widget_size(void *w, uint32_t w_f, uint32_t h_f) {
    MockFooter *f = find_pool_footer(w);
    assert(f != 0 && f->allocated && !f->destroyed);
    g_last_w = w_f;
    g_last_h = h_f;
}

static void mock_set_widget_pos(void *w, const void *vec2) {
    const uint32_t *v = (const uint32_t *)vec2;
    MockFooter *f = find_pool_footer(w);
    if (f != 0) {
        assert(f->allocated && !f->destroyed);
        g_last_pos[0] = v[0];
        g_last_pos[1] = v[1];
    } else if (g_cur_footer != 0 && w == (g_cur_footer->raw + 0x3CC)) {
        g_last_label_pos[0] = v[0];
        g_last_label_pos[1] = v[1];
    } else {
        assert(!"mock_set_widget_pos called with unknown widget pointer");
    }
}

static const void *mock_get_widget_pos(const void *w) {
    (void)w;
    return g_last_pos;
}

static void mock_fval_style(void *w) {
    (void)w;
    g_fval_style_calls++;
}

static void mock_pdm_ctor(void *pdm, void *view) {
    (void)pdm;
    (void)view;
    g_pdm_ctor_calls++;
}

static void mock_pdm_dtor(void *pdm) {
    (void)pdm;
    g_pdm_dtor_calls++;
}

static int mock_pdm_get(void *pdm, int pid, int *out) {
    (void)pdm;
    if (pid < 0 || pid >= 256) {
        return 0;
    }
    *out = g_cam_settings[pid];
    return 1;
}

static int mock_pdm_gray(void *pdm, int pid) {
    (void)pdm;
    if (pid < 0 || pid >= 256) {
        return 0;
    }
    return g_cam_grayed[pid] ? 1 : 0;
}

static int mock_pdm_set(void *pdm, int pid, int val) {
    (void)pdm;
    if (pid < 0 || pid >= 256) {
        return 0;
    }
    /* Every value passed to ProcessDataMgr::setValue must be within valid bounds! */
    assert(soviet_is_valid_preset_value(pid, val) == 1);
    if (g_cur_vtbl != 0) {
        g_dial_seen_during_set = g_cur_vtbl->on_dial(g_physical_dial);
    }
    g_cam_settings[pid] = val;
    g_cam_written[pid] = 1u;
    g_set_calls++;
    return 1;
}

static int mock_open(const char *path, int flags, ...) {
    if (strstr(path, "/mnt/sd/") != 0) {
        g_bad_sd_path_seen = 1;
        return -1;
    }
    if (flags == 0) {
        if (!g_setting_fs_readonly &&
            strcmp(path, "/setting/soviet_state.bin") == 0 &&
            g_fake_main_exists) {
            g_fake_rd_pos = 0u;
            return 10;
        }
        if (strcmp(path, "/mnt/soviet_state.bin") == 0 && g_fake_sd_exists) {
            g_fake_rd_pos = 0u;
            return 20;
        }
        return -1;
    }
    if (!g_setting_fs_readonly && strcmp(path, "/setting/soviet_state.tmp") == 0) {
        g_fake_tmp_len = 0u;
        return 11;
    }
    if (strcmp(path, "/mnt/soviet_state.tmp") == 0) {
        g_fake_tmp_len = 0u;
        return 21;
    }
    return -1;
}

static int mock_read(int fd, void *buf, uint32_t len) {
    const uint8_t *src = 0;
    uint32_t total = 0u;
    if (fd == 10) {
        src = g_fake_main_file;
        total = g_fake_main_len;
    } else if (fd == 20) {
        src = g_fake_sd_file;
        total = g_fake_sd_len;
    } else {
        return -1;
    }
    if (g_fake_rd_pos >= total) {
        return 0;
    }
    uint32_t rem = total - g_fake_rd_pos;
    if (len > rem) {
        len = rem;
    }
    memcpy(buf, src + g_fake_rd_pos, len);
    g_fake_rd_pos += len;
    return (int)len;
}

static int mock_write(int fd, const void *buf, uint32_t len) {
    if ((fd != 11 && fd != 21) || g_fake_tmp_len + len > sizeof(g_fake_tmp)) {
        return -1;
    }
    memcpy(g_fake_tmp + g_fake_tmp_len, buf, len);
    g_fake_tmp_len += len;
    return (int)len;
}

static int mock_close(int fd) {
    (void)fd;
    return 0;
}

static int mock_fsync(int fd) {
    (void)fd;
    return 0;
}

static int mock_rename(const char *oldp, const char *newp) {
    if (strstr(oldp, "/mnt/sd/") != 0 || strstr(newp, "/mnt/sd/") != 0) {
        g_bad_sd_path_seen = 1;
        return -1;
    }
    if (!g_setting_fs_readonly &&
        strcmp(oldp, "/setting/soviet_state.tmp") == 0 &&
        strcmp(newp, "/setting/soviet_state.bin") == 0) {
        memcpy(g_fake_main_file, g_fake_tmp, g_fake_tmp_len);
        g_fake_main_len = g_fake_tmp_len;
        g_fake_main_exists = 1;
        return 0;
    }
    if (strcmp(oldp, "/mnt/soviet_state.tmp") == 0 &&
        strcmp(newp, "/mnt/soviet_state.bin") == 0) {
        memcpy(g_fake_sd_file, g_fake_tmp, g_fake_tmp_len);
        g_fake_sd_len = g_fake_tmp_len;
        g_fake_sd_exists = 1;
        return 0;
    }
    return -1;
}

static void assert_utf8_bom(const char *s) {
    assert((uint8_t)s[0] == 0xEFu);
    assert((uint8_t)s[1] == 0xBBu);
    assert((uint8_t)s[2] == 0xBFu);
}

static void assert_menu_5_lines_fit(const char *bom_str) {
    assert_utf8_bom(bom_str);
    const char *p = bom_str + 3;
    int lines = 1;
    size_t line_len = 0u;
    while (*p != '\0') {
        if (*p == '\n') {
            assert(line_len <= 40u);
            lines++;
            line_len = 0u;
        } else {
            line_len++;
        }
        p++;
    }
    assert(line_len <= 40u);
    assert(lines == 5);
}

static float bits_to_f32(uint32_t bits) {
    float f = 0.0f;
    memcpy(&f, &bits, sizeof(f));
    return f;
}

static void reset_fs_mocks(void) {
    g_setting_fs_readonly = 0;
    g_bad_sd_path_seen = 0;
    g_fake_main_exists = 0;
    g_fake_main_len = 0u;
    g_fake_sd_exists = 0;
    g_fake_sd_len = 0u;
}

static const SovietVtbl *init_mock(int preserve_cam_nvram) {
    soviet_test_reset();
    memset(g_footer_pool, 0, sizeof(g_footer_pool));
    g_cur_footer = 0;
    g_live_footers = 0;
    g_footer_create_calls = 0;
    g_footer_dtor_calls = 0;
    g_footer_free_calls = 0;

    g_mock_root1.tag = 0x984516C0u;
    g_mock_root1.parent = 0;
    g_mock_root2.tag = 0x984516C0u;
    g_mock_root2.parent = 0;
    g_mock_sublayout1.tag = 0xD10C3927u;
    g_mock_sublayout1.parent = &g_mock_root1;
    g_mock_sublayout2.tag = 0xD10C3927u;
    g_mock_sublayout2.parent = &g_mock_root2;
    g_mock_panel.tag = 0x17AA1727u;
    g_mock_panel.parent = &g_mock_root1;
    g_root_layer_present = 1;
    g_panel_present = 1;

    memset(&g_mock_fval, 0, sizeof(g_mock_fval));
    g_mock_fval.timer_id = 0x12345678u; /* Non-1 ux::core::ID timer handle at +0x6BC */
    g_mock_fval.parent = &g_mock_sublayout1;

    g_active_flag = 0u;
    g_last_pos[0] = 0u;
    g_last_pos[1] = 0u;
    g_last_label_pos[0] = 0u;
    g_last_label_pos[1] = 0u;
    g_last_w = 0u;
    g_last_h = 0u;
    g_last_icon_w = 0u;
    g_last_icon_h = 0u;
    g_last_icon_scaling = -1;
    g_icon_scaling_calls = 0;
    g_last_label_w = 0u;
    g_last_label_h = 0u;
    g_last_auto_line = -1;
    g_last_line_gap = 0u;
    g_last_font_size = 0u;
    g_footer_vis = -1;
    g_fval_vis = -1;
    g_fval_style_calls = 0;
    g_set_calls = 0;
    g_pdm_ctor_calls = 0;
    g_pdm_dtor_calls = 0;
    g_footer_text[0] = '\0';
    g_fval_text[0] = '\0';
    memset(g_cam_grayed, 0, sizeof(g_cam_grayed));
    memset(g_cam_written, 0, sizeof(g_cam_written));
    g_physical_dial = 5;
    g_dial_seen_during_set = -1;

    if (!preserve_cam_nvram) {
        memset(g_cam_settings, 0, sizeof(g_cam_settings));
        g_cam_settings[SOVIET_PID_DRIVE_MODE]     = 2; /* Continuous */
        g_cam_settings[SOVIET_PID_ISO]            = 3; /* Fixed ISO */
        g_cam_settings[SOVIET_PID_METERING]       = 1; /* Center */
        g_cam_settings[SOVIET_PID_DRO_HDR]        = 0; /* Off */
        g_cam_settings[SOVIET_PID_CREATIVE_STYLE] = 1; /* Vivid */
        g_cam_settings[SOVIET_PID_PEAKING_LEVEL]  = 3; /* Off */
        g_cam_settings[SOVIET_PID_PEAKING_COLOR]  = 2; /* White */
        g_cam_settings[SOVIET_PID_ZEBRA]          = 0; /* Off */
    }

    SovietHostApi api;
    memset(&api, 0, sizeof(api));
    api.api_version = SOVIET_API_VERSION;
    api.dlsym_fn = mock_dlsym;
    api.snprintf_fn = mock_snprintf;
    api.get_widget_fn = mock_get_widget;
    api.check_panel_fn = mock_check_panel;
    api.create_footer_fn = mock_create_footer;
    api.destroy_footer_fn = mock_destroy_footer;
    api.get_parent_fn = mock_get_parent;
    api.set_parent_fn = mock_set_parent;
    api.set_disp_state_fn = mock_set_disp;
    api.set_text_direct_fn = mock_set_text;
    api.set_auto_line_fn = mock_set_auto_line;
    api.set_line_gap_fn = mock_set_line_gap;
    api.set_font_size_fn = mock_set_font_size;
    api.set_label_size_fn = mock_set_label_size;
    api.set_icon_size_fn = mock_set_icon_size;
    api.set_widget_size_fn = mock_set_widget_size;
    api.set_widget_pos_fn = mock_set_widget_pos;
    api.get_widget_pos_fn = mock_get_widget_pos;
    api.fval_style_fn = mock_fval_style;
    api.pdm_ctor_fn = mock_pdm_ctor;
    api.pdm_dtor_fn = mock_pdm_dtor;
    api.icon_table = MOCK_ICON_TABLE;
    api.active_flag_ptr = &g_active_flag;

    soviet_test_set_pdm_funcs(mock_pdm_get, mock_pdm_set, mock_pdm_gray);
    soviet_test_set_free_func(mock_free);
    soviet_test_set_io_funcs(mock_open, mock_read, mock_write, mock_close, mock_fsync, mock_rename);

    const SovietVtbl *v = soviet_init(&api);
    assert(v != 0);
    g_cur_vtbl = v;
    return v;
}

static void test_profiles_math_and_state_v2(void) {
    SovietProfile p[SOVIET_NUM_PROFILES];
    soviet_profiles_init_defaults(p);

    static const uint16_t expected_stops[12][10] = {
        { 200, 280, 400, 560, 800, 1100, 1600, 0 },
        { 280, 400, 560, 800, 1100, 1600, 0 },
        { 350, 400, 560, 800, 1100, 1600, 0 },
        { 350, 400, 560, 800, 1100, 1600, 2200, 0 },
        { 400, 560, 800, 1100, 1600, 2200, 0 },
        { 280, 400, 560, 800, 1100, 1600, 0 },
        { 170, 200, 280, 400, 560, 800, 1100, 1600, 0 },
        { 280, 400, 560, 800, 1100, 1600, 0 },
        { 200, 280, 400, 560, 800, 1100, 1600, 0 },
        { 200, 280, 400, 560, 800, 1100, 1600, 0 },
        { 150, 200, 280, 400, 560, 800, 1100, 1600, 2200, 0 },
        { 280, 400, 560, 800, 1100, 1600, 2200, 0 },
    };

    for (uint32_t i = 0u; i < 12u; i++) {
        uint8_t cnt = soviet_profile_stop_count(&p[i]);
        for (uint8_t k = 0u; k < cnt; k++) {
            uint8_t g = soviet_profile_nth_global(&p[i], k);
            assert(soviet_stop_fval(g, 0u) == expected_stops[i][k]);
        }
        assert(expected_stops[i][cnt] == 0u);
    }

    for (uint32_t i = 0u; i < SOVIET_NUM_STOPS; i++) {
        uint32_t s = SOVIET_STOPS[i];
        uint32_t exp = (s * 71u < 100000u)
                       ? (((s * 71u + 500u) / 1000u) * 10u)
                       : (((s * 71u + 5000u) / 10000u) * 100u);
        assert(SOVIET_REDUCED_STOPS[i] == exp);
    }

    assert(soviet_min_shutter_denom(58u, 0u) == 160u);
    assert(soviet_min_shutter_denom(58u, 1u) == 100u);
    assert(soviet_min_shutter_denom(50u, 0u) == 100u);
    assert(soviet_min_shutter_denom(135u, 0u) == 250u);
    assert(soviet_min_shutter_denom(37u, 1u) == 60u);

    /* Validate sentinel rejection */
    assert(soviet_is_valid_preset_value(SOVIET_PID_CREATIVE_STYLE, 100) == 0);
    assert(soviet_is_valid_preset_value(SOVIET_PID_CREATIVE_STYLE, 0x1A) == 0);
    assert(soviet_is_valid_preset_value(SOVIET_PID_CREATIVE_STYLE, -1) == 0);
    assert(soviet_is_valid_preset_value(SOVIET_PID_CREATIVE_STYLE, 11) == 1);
    assert(soviet_is_valid_preset_value(SOVIET_PID_PEAKING_COLOR, 4) == 0);
    assert(soviet_is_valid_preset_value(SOVIET_PID_PEAKING_COLOR, 3) == 0);
    assert(soviet_is_valid_preset_value(SOVIET_PID_PEAKING_COLOR, 2) == 1);
    assert(soviet_is_valid_preset_value(SOVIET_PID_DRO_HDR, 0x0E) == 0);
    assert(soviet_is_valid_preset_value(SOVIET_PID_DRO_HDR, 0x0D) == 1);

    /* SavedState v2 (120 bytes) pack, apply, sentinel scrub, v1/CRC rejection */
    p[0].aperture_idx = 3u;
    p[0].reducer = 1u;
    p[10].creative_style = SOVIET_CS_BW;
    p[10].peaking_level = SOVIET_PEAK_LOW;

    uint8_t sv[SOVIET_PRESET_COUNT] = { 1, 1, 1, 1, 1, 1, 1, 1 };
    int32_t ss[SOVIET_PRESET_COUNT] = { 2, 5, 1, 0, 100 /* invalid! */, 3, 2, 0 };
    SovietSavedState st;
    soviet_state_pack(p, 10u, 0u, 1u, sv, ss, &st);
    assert(sizeof(st) == 120u);
    assert(st.version == 2u);
    assert(st.presets_active == 1u);
    assert(st.stock_valid[4] == 0u); /* CreativeStyle=100 scrubbed */

    SovietProfile p2[SOVIET_NUM_PROFILES];
    soviet_profiles_init_defaults(p2);
    uint8_t idx = 0u, hud = 1u, pa = 0u;
    uint8_t sv2[SOVIET_PRESET_COUNT] = { 0 };
    int32_t ss2[SOVIET_PRESET_COUNT] = { 0 };
    assert(soviet_state_apply(&st, p2, &idx, &hud, &pa, sv2, ss2) == 1);
    assert(idx == 10u && hud == 0u && pa == 1u);
    assert(sv2[0] == 1u && ss2[0] == 2);
    assert(sv2[4] == 0u && ss2[4] == 0);
    assert(p2[0].aperture_idx == 3u && p2[0].reducer == 1u);
    assert(p2[10].creative_style == SOVIET_CS_BW && p2[10].peaking_level == SOVIET_PEAK_LOW);

    /* Reject v1 version */
    SovietSavedState v1 = st;
    v1.version = 1u;
    v1.crc32 = soviet_crc32((const uint8_t *)&v1, (uint32_t)offsetof(SovietSavedState, crc32));
    assert(soviet_state_apply(&v1, p2, &idx, &hud, &pa, sv2, ss2) == 0);

    /* Reject bit-flip */
    st.stock_snapshot[0] ^= 1;
    assert(soviet_state_apply(&st, p2, &idx, &hud, &pa, sv2, ss2) == 0);
}

/* Raw getFuncEvent (0x182400) IDs & modes verified in viewUnified2.so:0x4A6EB8 */
#define MODE_STLREC_A       4u
#define MODE_PB_OR_AUTOREV  0x15u
#define MODE_MENU_OR_FN     0x17u
#define MODE_FOCUS_MAG      0x18u

#define EV_S1_1_PRESS       0x15010022u
#define EV_S1_2_PRESS       0x150102B2u
#define EV_S2_PRESS         0x15010032u
#define EV_CENTER_PRESS     0x15010062u
#define EV_CENTER_REL       0x15010061u
#define EV_UP_PRESS         0x15010072u
#define EV_UP_REL           0x15010071u
#define EV_DOWN_PRESS       0x15010082u
#define EV_DOWN_REL         0x15010081u
#define EV_RIGHT_PRESS      0x15010092u
#define EV_RIGHT_REL        0x15010091u
#define EV_LEFT_PRESS       0x150100A2u
#define EV_LEFT_REL         0x150100A1u
#define EV_PLAY_PRESS       0x150100F2u
#define EV_DEL_C2_PRESS     0x15010102u
#define EV_DEL_C2_REL       0x15010101u
#define EV_MENU_PRESS       0x15010112u
#define EV_FN_PRESS         0x15010122u
#define EV_FN_REPEAT        0x15010124u
#define EV_FN_LONG          0x1501012Cu
#define EV_FN_REL           0x15010121u
#define EV_AEL_PRESS        0x15010142u
#define EV_AEL_REPEAT       0x15010144u
#define EV_AEL_LONG         0x1501014Cu
#define EV_AEL_REL          0x15010141u
#define EV_MOVIE_PRESS      0x150101E2u
#define EV_C1_PRESS         0x150103A2u
#define EV_C1_REL           0x150103A1u
#define EV_C2_ALIAS_PRESS   0x150103B2u
#define EV_C2_ALIAS_REL     0x150103B1u

#define EV_DIAL1_L          0x1507003Au
#define EV_DIAL1_R          0x1507003Bu
#define EV_DIAL2_L          0x1507004Au
#define EV_DIAL2_R          0x1507004Bu
#define EV_SYNTH_CANCEL     0x15070010u /* filterEventFunc @ 0x18201A before S1/S2/MENU/PLAY */
#define EV_SYNTH_00C0       0x150700C0u /* filterEventFunc @ 0x182034 excluded event */
#define EV_SYNTH_WAKE       0x150701A0u /* filterEventFunc @ 0x182040 before every other event */
#define EV_LENS_RING_L      0x150701DAu
#define EV_LENS_RING_R      0x150701DBu
#define EV_SENSOR_EVF       0x150400A2u

static void assert_compact_hud_geometry(void) {
    assert_utf8_bom(g_footer_text);
    size_t len = strlen(g_footer_text + 3);
    assert(len >= 12u && len <= 24u);

    uint32_t exp_pw_bits = 0x438A0000u; /* 276.0f */
    uint32_t exp_lw_bits = 0x43840000u; /* 264.0f */
    float exp_pw = 276.0f;
    float exp_lw = 264.0f;
    if (len <= 15u) {
        exp_pw_bits = 0x43400000u;
        exp_lw_bits = 0x43340000u;
        exp_pw = 192.0f;
        exp_lw = 180.0f;
    } else if (len <= 18u) {
        exp_pw_bits = 0x43600000u;
        exp_lw_bits = 0x43540000u;
        exp_pw = 224.0f;
        exp_lw = 212.0f;
    } else if (len <= 21u) {
        exp_pw_bits = 0x437C0000u;
        exp_lw_bits = 0x43700000u;
        exp_pw = 252.0f;
        exp_lw = 240.0f;
    }

    assert(g_cur_footer != 0 && g_cur_footer->icon_scaling == 1);
    assert(g_last_icon_scaling == 1 && g_icon_scaling_calls > 0);
    assert(g_last_pos[0] == 0x40800000u && bits_to_f32(g_last_pos[0]) == 4.0f);
    assert(g_last_pos[1] == 0x43C40000u && bits_to_f32(g_last_pos[1]) == 392.0f);
    assert(g_last_w == exp_pw_bits && bits_to_f32(g_last_w) == exp_pw);
    assert(g_last_h == 0x42100000u && bits_to_f32(g_last_h) == 36.0f);
    assert(bits_to_f32(g_last_pos[0]) + bits_to_f32(g_last_w) <= 280.0f);
    assert(g_last_icon_w == exp_pw_bits && bits_to_f32(g_last_icon_w) == exp_pw);
    assert(g_last_icon_h == 0x42100000u && bits_to_f32(g_last_icon_h) == 36.0f);
    assert(g_last_label_pos[0] == 0x40C00000u && bits_to_f32(g_last_label_pos[0]) == 6.0f);
    assert(g_last_label_pos[1] == 0x40800000u && bits_to_f32(g_last_label_pos[1]) == 4.0f);
    assert(g_last_label_w == exp_lw_bits && bits_to_f32(g_last_label_w) == exp_lw);
    assert(g_last_label_h == 0x41E00000u && bits_to_f32(g_last_label_h) == 28.0f);
    assert(g_last_line_gap == 28u);
    assert(g_last_font_size == 0x0207A00Eu);
    assert(g_last_auto_line == 0);
}

static void assert_menu_geometry(void) {
    assert(g_cur_footer != 0 && g_cur_footer->icon_scaling == 1);
    assert(g_last_icon_scaling == 1 && g_icon_scaling_calls > 0);
    assert(g_last_auto_line == 1);
    assert(g_last_line_gap == 32u);
    assert(g_last_font_size == 0x0207A00Eu);
    assert(g_last_pos[0] == 0x00000000u && bits_to_f32(g_last_pos[0]) == 0.0f);
    assert(g_last_pos[1] == 0x42C80000u && bits_to_f32(g_last_pos[1]) == 100.0f);
    assert(g_last_w == 0x44200000u && bits_to_f32(g_last_w) == 640.0f);
    assert(g_last_h == 0x43440000u && bits_to_f32(g_last_h) == 196.0f);
    assert(g_last_icon_w == 0x44200000u && bits_to_f32(g_last_icon_w) == 640.0f);
    assert(g_last_icon_h == 0x43440000u && bits_to_f32(g_last_icon_h) == 196.0f);
    assert(g_last_label_pos[0] == 0x41000000u && bits_to_f32(g_last_label_pos[0]) == 8.0f);
    assert(g_last_label_pos[1] == 0x41200000u && bits_to_f32(g_last_label_pos[1]) == 10.0f);
    assert(g_last_label_w == 0x441C0000u && bits_to_f32(g_last_label_w) == 624.0f);
    assert(g_last_label_h == 0x43340000u && bits_to_f32(g_last_label_h) == 180.0f);
}

static void test_owned_widget_lifecycle_and_disp_reattach(void) {
    reset_fs_mocks();
    const SovietVtbl *v = init_mock(0);

    /* Stock mode isolation (Movie=10): 0 widgets allocated, 0 PDM writes */
    g_physical_dial = 10;
    assert(v->on_dial(10) == 10);
    assert(g_active_flag == 0u);
    v->on_stlrec_entry((void *)1);
    v->on_stlrec_sync((void *)1);
    assert(g_live_footers == 0);
    assert(g_footer_create_calls == 0);
    assert(g_set_calls == 0);

    /* ProductEntry / layout sync attaches owned compact PAS_FooterGuide pill */
    g_physical_dial = 8;
    assert(v->on_dial(8) == 5);
    assert(g_active_flag == 1u);
    v->on_stlrec_entry((void *)1);
    assert(g_live_footers == 1);
    assert(g_footer_create_calls == 1);
    assert(g_cur_footer != 0 && g_cur_footer->parent == &g_mock_root1);
    assert(g_footer_vis == 1);
    assert_utf8_bom(g_footer_text);
    assert(strcmp(g_footer_text + 3, "Helios-44-2 1/160") == 0);
    assert_compact_hud_geometry();

    /* ACT_IconIris (with non-1 timer_id=0x12345678 at +0x6BC and 2-hop parent
     * iris -> sublayout1 -> root1) reuses existing owned PAS_FooterGuide on root1 */
    assert(v->on_fval(&g_mock_fval) == 1);
    assert_utf8_bom(g_fval_text);
    assert(strcmp(g_fval_text + 3, "F2.0") == 0);
    assert(g_footer_create_calls == 1);
    assert(g_live_footers == 1);
    assert(g_cur_footer != 0 && g_cur_footer->parent == &g_mock_root1);

    /* DISP layout toggle: old ACT_IconIris destroyed -> destroys owned PAS_FooterGuide;
     * new ACT_IconIris (iris -> sublayout2 -> root2) re-attaches onto root2 (NOT sublayout2)! */
    v->on_fval_destroy(&g_mock_fval);
    assert(g_live_footers == 0);
    assert(g_footer_dtor_calls == 1 && g_footer_free_calls == 1);

    g_mock_fval.parent = &g_mock_sublayout2;
    g_mock_panel.parent = &g_mock_root2;
    assert(v->on_fval(&g_mock_fval) == 1);
    assert(g_live_footers == 1);
    assert(g_footer_create_calls == 2);
    assert(g_cur_footer != 0 && g_cur_footer->parent == &g_mock_root2);

    /* Direct parent teardown unlinking child + ABA reuse of root2 address */
    simulate_parent_teardown(&g_mock_root2);
    g_mock_sublayout2.parent = &g_mock_root2;
    g_mock_fval.parent = &g_mock_sublayout2;
    assert(v->on_fval(&g_mock_fval) == 1);
    assert(g_live_footers == 1);
    assert(g_footer_create_calls == 3);
    assert(g_footer_dtor_calls == 2 && g_footer_free_calls == 2);
    assert(g_cur_footer != 0 && g_cur_footer->parent == &g_mock_root2);

    /* Leaving ViewStlrec while STILL on PANORAMA (e.g. entering MENU / Playback / C1):
     * destroys g_osd_widget, flushes dirty wheel state, keeps Soviet presets! */
    assert(v->on_aperture_shift(1) == 1); /* F2.0 -> F2.8 (marks state dirty) */
    assert(strcmp(g_fval_text + 3, "F2.8") == 0);
    assert(strcmp(g_footer_text + 3, "Helios-44-2 1/160") == 0);
    g_set_calls = 0;
    v->on_stlrec_exit((void *)1);
    assert(g_live_footers == 0);
    assert(g_set_calls == 0); /* Presets NOT restored while dial still on PANORAMA */
    assert(g_cam_settings[SOVIET_PID_DRIVE_MODE] == 0);

    /* Re-entering ViewStlrec via ProductEntry (0x12E730) from MENU/PB/C1 re-attaches HUD cleanly */
    v->on_stlrec_entry((void *)1);
    assert(g_live_footers == 1);
    assert(strcmp(g_footer_text + 3, "Helios-44-2 1/160") == 0);

    /* Leaving ViewStlrec on PANORAMA -> MOVIE (10): exit + destroy restore once with 0 leaks */
    g_physical_dial = 10;
    assert(v->on_dial(10) == 10);
    v->on_stlrec_exit((void *)1);
    int sets_after_exit = g_set_calls;
    assert(sets_after_exit > 0);
    assert(g_live_footers == 0);
    assert(g_cam_settings[SOVIET_PID_DRIVE_MODE] == 2);
    assert(g_cam_settings[SOVIET_PID_CREATIVE_STYLE] == 1);
    v->on_stlrec_destroy((void *)1);
    assert(g_set_calls == sets_after_exit); /* Idempotent: no duplicate setValue storm */
    assert(g_live_footers == 0);
    assert(g_footer_create_calls == g_footer_dtor_calls);
    assert(g_footer_dtor_calls == g_footer_free_calls);
}

static void test_missing_parent_no_fn_key_trap(void) {
    reset_fs_mocks();
    const SovietVtbl *v = init_mock(0);
    g_root_layer_present = 0; /* Simulate unloaded layout: no 0x984516C0, no 0x17AA1727, no ACT_IconIris */
    g_panel_present = 0;

    g_physical_dial = 8;
    assert(v->on_dial(8) == 5);
    v->on_stlrec_entry((void *)1);

    /* Pressing Fn when draw_osd == 0 MUST NOT open blind menu, latch release, or trap keys! */
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_UP_PRESS, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_CENTER_PRESS, MODE_STLREC_A) == 0);
    assert(g_live_footers == 0);
}

static void test_menu_draft_staging_and_5_line_fit(void) {
    reset_fs_mocks();
    const SovietVtbl *v = init_mock(0);
    g_physical_dial = 8;
    assert(v->on_dial(8) == 5);
    v->on_stlrec_entry((void *)1);
    assert(v->on_fval(&g_mock_fval) == 1);

    /* 1) Open menu via Fn, edit draft (0.71x, B&W, Peaking), then CANCEL with Fn */
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);
    assert_menu_geometry();
    assert_menu_5_lines_fit(g_footer_text);

    assert(v->on_func_event(EV_RIGHT_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_RIGHT_REL, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_DEL_C2_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_DEL_C2_REL, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_AEL_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_AEL_REL, MODE_STLREC_A) == 1);
    assert(strstr(g_footer_text + 3, "0.71x:ON B&W:ON") != 0);
    /* Active profile & hardware MUST still be untouched before CENTER! */
    assert(strcmp(g_fval_text + 3, "F2.0") == 0);
    assert(g_cam_settings[SOVIET_PID_CREATIVE_STYLE] == 0);

    /* Cancel with Fn: draft discarded, compact HUD pill & label pos (6, 4) restored,
     * AND Fn release after closing menu is ALSO suppressed cleanly! */
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1);
    assert_compact_hud_geometry();
    assert(strcmp(g_footer_text + 3, "Helios-44-2 1/160") == 0);
    assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);

    /* 2) Edit slot 0 draft, move DOWN / DIAL1_R / DIAL2_R and back -> slot 0 draft discarded */
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_LEFT_PRESS, MODE_STLREC_A) == 1); /* draft 0.71x:ON on slot 0 */
    assert(v->on_func_event(EV_LEFT_REL, MODE_STLREC_A) == 1);
    assert(strstr(g_footer_text + 3, "0.71x:ON") != 0);
    assert(v->on_func_event(EV_DIAL1_R, MODE_STLREC_A) == 1);    /* slot 1 via top dial */
    assert(strstr(g_footer_text + 3, "> Industar-61 50/2.8") != 0);
    assert(v->on_func_event(EV_DIAL2_R, MODE_STLREC_A) == 1);    /* slot 2 via rear wheel */
    assert(v->on_func_event(EV_DIAL2_L, MODE_STLREC_A) == 1);    /* slot 1 via rear wheel */
    assert(v->on_func_event(EV_DIAL1_L, MODE_STLREC_A) == 1);    /* slot 0 via top dial */
    assert(strstr(g_footer_text + 3, "0.71x:OFF") != 0);

    /* 3) Verify EVERY single profile (all 16 slots, both 0.71x OFF and ON, B&W OFF and ON) fits <= 40 chars/line */
    for (int slot = 0; slot < 16; slot++) {
        assert_menu_5_lines_fit(g_footer_text);
        assert(v->on_func_event(EV_RIGHT_PRESS, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_RIGHT_REL, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_C2_ALIAS_PRESS, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_C2_ALIAS_REL, MODE_STLREC_A) == 1);
        assert_menu_5_lines_fit(g_footer_text);
        assert(v->on_func_event(EV_DOWN_PRESS, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_DOWN_REL, MODE_STLREC_A) == 1);
    }

    /* 4) Unmapped tact key (MOVIE 0x150101E2) closes menu, discards draft, restores HUD, returns 0 pass-through */
    assert(v->on_func_event(EV_RIGHT_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_RIGHT_REL, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_MOVIE_PRESS, MODE_STLREC_A) == 0);
    assert_compact_hud_geometry();
    assert(strcmp(g_footer_text + 3, "Helios-44-2 1/160") == 0);

    /* 5) Commit via EV_CENTER_PRESS on Jupiter-9 (slot 9) */
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);
    for (int i = 0; i < 9; i++) {
        assert(v->on_func_event(EV_DOWN_PRESS, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_DOWN_REL, MODE_STLREC_A) == 1);
    }
    assert(strstr(g_footer_text + 3, "> Jupiter-9 85/2") != 0);
    assert(v->on_func_event(EV_RIGHT_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_RIGHT_REL, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_DEL_C2_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_DEL_C2_REL, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_CENTER_PRESS, MODE_STLREC_A) == 1); /* CENTER commits! */
    assert(v->on_func_event(EV_CENTER_REL, MODE_STLREC_A) == 1);   /* CENTER release suppressed! */
    assert(g_cam_settings[SOVIET_PID_CREATIVE_STYLE] == 11);
    assert(strcmp(g_fval_text + 3, "F1.4") == 0);
    assert_compact_hud_geometry();
    assert(strcmp(g_footer_text + 3, "Jupiter-9 1/160 .71 BW") == 0);

    v->on_stlrec_destroy((void *)1);
    assert(g_live_footers == 0);
}

static void test_cold_boot_in_panorama_and_grayed_sentinels(void) {
    reset_fs_mocks();
    const SovietVtbl *v1 = init_mock(0);

    /* Gray out DRO/HDR (reason==1 returning 1), set CreativeStyle=100 & PeakingColor=4 sentinels */
    g_cam_grayed[SOVIET_PID_DRO_HDR]          = 1u;
    g_cam_settings[SOVIET_PID_DRO_HDR]        = 1;
    g_cam_settings[SOVIET_PID_CREATIVE_STYLE] = 100; /* RAW grayed-out sentinel */
    g_cam_settings[SOVIET_PID_PEAKING_COLOR]  = 4;   /* Peaking Off sentinel */
    g_cam_settings[SOVIET_PID_DRIVE_MODE]     = 2;   /* Continuous (valid!) */
    g_cam_settings[SOVIET_PID_ISO]            = 7;   /* Fixed ISO (valid!) */

    /* Enter PANORAMA in Session 1 */
    g_physical_dial = 8;
    assert(v1->on_dial(8) == 5);
    v1->on_stlrec_entry((void *)1);
    assert(g_fake_main_exists == 1);
    assert(g_cam_settings[SOVIET_PID_DRIVE_MODE] == 0); /* Soviet Single Shooting */
    assert(g_cam_settings[SOVIET_PID_ISO] == 0);        /* Soviet ISO AUTO */

    /* Simulate camera power-off while dial remains on PANORAMA, then cold-boot in PANORAMA!
     * Camera NVRAM (preserve_cam_nvram=1) still holds Soviet presets (Drive=0, ISO=0). */
    const SovietVtbl *v2 = init_mock(1);
    assert(g_cam_settings[SOVIET_PID_DRIVE_MODE] == 0);
    assert(g_cam_settings[SOVIET_PID_ISO] == 0);

    g_physical_dial = 8;
    assert(v2->on_dial(8) == 5);
    v2->on_stlrec_entry((void *)1);

    /* Now rotate dial PANORAMA -> MR (7)! */
    memset(g_cam_written, 0, sizeof(g_cam_written));
    g_physical_dial = 7; /* MR */
    assert(v2->on_dial(7) == 7);
    assert(g_active_flag == 0u);
    v2->on_stlrec_exit((void *)1);
    v2->on_stlrec_destroy((void *)1);

    assert(g_cam_settings[SOVIET_PID_DRIVE_MODE] == 2);
    assert(g_cam_settings[SOVIET_PID_ISO] == 7);
    assert(g_cam_written[SOVIET_PID_DRO_HDR] == 0u);
    assert(g_cam_written[SOVIET_PID_CREATIVE_STYLE] == 0u);
    assert(g_cam_written[SOVIET_PID_PEAKING_COLOR] == 0u);
    assert(g_dial_seen_during_set == 5); /* Spoofed A-mode strictly during restore loop! */
    assert(v2->on_dial(7) == 7);         /* Immediately back to raw 7 after restore loop! */
    assert(g_live_footers == 0);
}

static void test_sd_fallback_mnt_path(void) {
    reset_fs_mocks();
    g_setting_fs_readonly = 1; /* Force /setting/... to fail so /mnt/soviet_state.bin is used */

    const SovietVtbl *v1 = init_mock(0);
    g_physical_dial = 8;
    assert(v1->on_dial(8) == 5);
    v1->on_stlrec_entry((void *)1);
    assert(v1->on_aperture_shift(1) == 1); /* Helios F2.0 -> F2.8 */
    v1->on_stlrec_exit((void *)1);

    assert(g_bad_sd_path_seen == 0);
    assert(g_fake_main_exists == 0);
    assert(g_fake_sd_exists == 1);
    assert(g_fake_sd_len == 120u);

    /* Reload from /mnt/soviet_state.bin */
    const SovietVtbl *v2 = init_mock(1);
    g_setting_fs_readonly = 1;
    g_physical_dial = 8;
    assert(v2->on_dial(8) == 5);
    uint32_t cur = 0u, op = 0u, cl = 0u;
    assert(v2->on_get_aperture(&cur, &op, &cl) == 1);
    assert(cur == 280u && op == 200u && cl == 1600u);
    assert(g_bad_sd_path_seen == 0);
    v2->on_stlrec_destroy((void *)1);
}

static void test_evf_without_pas_panel_and_multihop_iris(void) {
    reset_fs_mocks();
    const SovietVtbl *v = init_mock(0);

    /* EVF layouts (LayoutST_NORMAL_EVF_*_LR) have WID_ROOT_LAYER (0x984516C0)
     * and do NOT have WID_PAS_PANEL (0x17AA1727)! */
    g_panel_present = 0;
    g_root_layer_present = 1;

    g_physical_dial = 8;
    assert(v->on_dial(8) == 5);

    /* 1) EVF_INFO_OFF (before any ACT_IconIris exists): HUD attaches to 0x984516C0 root1,
     *    and pressing Fn opens the 5-line Soviet Lens Menu in EVF! */
    v->on_stlrec_entry((void *)1);
    assert(g_live_footers == 1);
    assert(g_cur_footer != 0 && g_cur_footer->parent == &g_mock_root1);
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);
    assert_menu_5_lines_fit(g_footer_text);
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);

    /* 2) ACT_IconIris with non-1 timer handles (0x00000000 and 0xDEADBEEF) at +0x6BC
     *    updates exposure bar to "F2.0" (never "FF2.0") and walks 2 hops
     *    (ACT_IconIris -> 0xD10C3927 -> 0x984516C0 -> NULL) to root1! */
    g_mock_fval.timer_id = 0u;
    assert(v->on_fval(&g_mock_fval) == 1);
    assert_utf8_bom(g_fval_text);
    assert(strcmp(g_fval_text + 3, "F2.0") == 0);
    assert(g_fval_style_calls == 1);
    assert(g_fval_vis == 1);
    assert(g_footer_create_calls == 1); /* Reused root1 without reallocation */

    g_mock_fval.timer_id = 0xDEADBEEFu;
    assert(v->on_aperture_shift(1) == 1); /* Stop down to F2.8 */
    assert(strcmp(g_fval_text + 3, "F2.8") == 0);

    /* 3) EVF DISP layout change: on_fval_destroy tears down HUD, then new ACT_IconIris
     *    under sublayout2 -> root2 re-attaches HUD onto root2 via multi-hop getParent! */
    v->on_fval_destroy(&g_mock_fval);
    assert(g_live_footers == 0);
    g_mock_fval.parent = &g_mock_sublayout2;
    assert(v->on_fval(&g_mock_fval) == 1);
    assert(g_live_footers == 1);
    assert(g_cur_footer != 0 && g_cur_footer->parent == &g_mock_root2);

    v->on_stlrec_destroy((void *)1);
    assert(g_live_footers == 0);

    /* 4) LCD fallback: if 0x984516C0 were absent, 0x17AA1727 -> getParent still lands on root1 */
    const SovietVtbl *v_fb = init_mock(1);
    g_root_layer_present = 0;
    g_panel_present = 1;
    assert(v_fb->on_dial(8) == 5);
    v_fb->on_stlrec_entry((void *)1);
    assert(g_live_footers == 1);
    assert(g_cur_footer != 0 && g_cur_footer->parent == &g_mock_root1);
    v_fb->on_stlrec_destroy((void *)1);
    assert(g_live_footers == 0);
}

static void test_movie_streaming_fval_isolation_and_bad_api_version(void) {
    reset_fs_mocks();
    const SovietVtbl *v = init_mock(0);

    /* Movie streaming mode (dial=10, !g_soviet_active): ACT_IconIris untouched */
    g_physical_dial = 10;
    assert(v->on_dial(10) == 10);
    g_mock_fval.timer_id = 0x12345678u;
    assert(v->on_fval(&g_mock_fval) == 0);
    assert(g_fval_text[0] == '\0');
    assert(g_fval_style_calls == 0);
    assert(g_live_footers == 0);

    soviet_test_reset();
    SovietHostApi bad;
    memset(&bad, 0, sizeof(bad));
    bad.api_version = 0x00032802u; /* Old 3.28-v2 ABI rejected */
    assert(soviet_init(&bad) == 0);
    bad.api_version = 0x00032803u; /* Old 3.28-v3 ABI rejected */
    assert(soviet_init(&bad) == 0);
}

static void test_fix1_func_event_nibbles_modes_and_passthrough(void) {
    reset_fs_mocks();
    const SovietVtbl *v = init_mock(0);

    /* Case A: ProductEntry happens in stock Aperture Priority (5), then user rotates A -> PANORAMA (8) */
    g_physical_dial = 5;
    assert(v->on_dial(5) == 5);
    v->on_stlrec_entry((void *)1);
    /* In stock mode A (!g_soviet_active), all events pass through even with mode==4 */
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_AEL_PRESS, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DEL_C2_PRESS, MODE_STLREC_A) == 0);

    /* Rotate A -> PANORAMA: g_active_stlrec was already captured by ProductEntry! */
    g_physical_dial = 8;
    assert(v->on_dial(8) == 5);
    v->on_stlrec_sync((void *)1);
    assert(v->on_fval(&g_mock_fval) == 1);

    /* Case B: Pre-held button released AFTER entering PANORAMA passes through without side effects */
    assert(v->on_func_event(EV_AEL_REL, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DEL_C2_REL, MODE_STLREC_A) == 0);
    assert(strcmp(g_footer_text + 3, "Helios-44-2 1/160") == 0);

    /* Case C: Consumed press (0x2) triggers ONCE; repeat (0x4), long-press (0xC), and release (0x1)
     * are all suppressed (return 1 -> EVENT_NONE 0x11012004u) without double-toggling! */
    assert(v->on_func_event(EV_AEL_PRESS, MODE_STLREC_A) == 1);  /* 0.71x ON */
    assert(strcmp(g_footer_text + 3, "Helios-44-2 1/100 .71") == 0);
    assert(strcmp(g_fval_text + 3, "F1.4") == 0);
    assert(v->on_func_event(EV_AEL_REPEAT, MODE_STLREC_A) == 1); /* suppressed, still ON */
    assert(v->on_func_event(EV_AEL_LONG, MODE_STLREC_A) == 1);   /* suppressed, still ON */
    assert(strcmp(g_footer_text + 3, "Helios-44-2 1/100 .71") == 0);
    assert(v->on_func_event(EV_AEL_REL, MODE_STLREC_A) == 1);    /* suppressed & unlatched */
    assert(v->on_func_event(EV_AEL_REL, MODE_STLREC_A) == 0);    /* unlatched extra release passes */

    /* Menu closed hotkeys: both 0x15010100 (Trash/C2) and 0x150103B0 (C2 alias) toggle B&W */
    assert(v->on_func_event(EV_DEL_C2_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_DEL_C2_REL, MODE_STLREC_A) == 1);
    assert(strcmp(g_footer_text + 3, "Helios-44-2 1/100 .71 BW") == 0);
    assert(g_cam_settings[SOVIET_PID_CREATIVE_STYLE] == SOVIET_CS_BW);

    assert(v->on_func_event(EV_C2_ALIAS_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_C2_ALIAS_REL, MODE_STLREC_A) == 1);
    assert(strcmp(g_footer_text + 3, "Helios-44-2 1/100 .71") == 0);
    assert(g_cam_settings[SOVIET_PID_CREATIVE_STYLE] == SOVIET_CS_STANDARD);

    /* Menu closed: D-pad, CENTER, DIAL1, DIAL2 all pass through to stock ViewStlrec */
    assert(v->on_func_event(EV_UP_PRESS, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DOWN_PRESS, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_LEFT_PRESS, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_RIGHT_PRESS, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_CENTER_PRESS, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DIAL1_L, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DIAL1_R, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DIAL2_L, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DIAL2_R, MODE_STLREC_A) == 0);

    /* Case D: Mode table isolation (ViewMenu/ViewFnMenu 0x17, ViewSinglePb/AutoReview 0x15,
     * ViewFocusMagnification 0x18, P=3, S=5, M=6, Panorama=1, Root=0) -> 100% pass-through */
    static const uint32_t non_stlrec_a_modes[] = {
        0u, 1u, 3u, 5u, 6u, 0xEu, MODE_PB_OR_AUTOREV, 0x16u, MODE_MENU_OR_FN, MODE_FOCUS_MAG
    };
    for (size_t i = 0u; i < sizeof(non_stlrec_a_modes) / sizeof(non_stlrec_a_modes[0]); i++) {
        assert(v->on_func_event(EV_FN_PRESS, non_stlrec_a_modes[i]) == 0);
        assert(v->on_func_event(EV_AEL_PRESS, non_stlrec_a_modes[i]) == 0);
        assert(v->on_func_event(EV_DEL_C2_PRESS, non_stlrec_a_modes[i]) == 0);
    }

    /* Case E: Always-pass-through keys (C1 Focus Magnifier, S1_1, S1_2, S2, MENU, PLAY)
     * return 0 AND discard any open menu draft cleanly! */
    static const uint32_t passthrough_keys[] = {
        EV_C1_PRESS, EV_S1_1_PRESS, EV_S1_2_PRESS, EV_S2_PRESS, EV_MENU_PRESS, EV_PLAY_PRESS
    };
    for (size_t i = 0u; i < sizeof(passthrough_keys) / sizeof(passthrough_keys[0]); i++) {
        assert(v->on_func_event(passthrough_keys[i], MODE_STLREC_A) == 0);
        /* Open menu, stage draft B&W toggle, then press passthrough key -> draft discarded! */
        assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_FN_LONG, MODE_STLREC_A) == 1); /* Fn long-press suppressed */
        assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_DEL_C2_PRESS, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_DEL_C2_REL, MODE_STLREC_A) == 1);
        assert(strstr(g_footer_text + 3, "B&W:ON") != 0);

        /* Non-tact hardware sensor event (EVF eye sensor) passes through WITHOUT closing menu */
        assert(v->on_func_event(EV_SENSOR_EVF, MODE_STLREC_A) == 0);
        assert(g_last_auto_line == 1);

        /* Passthrough key closes menu, discards draft B&W:ON, restores compact HUD, returns 0 */
        assert(v->on_func_event(passthrough_keys[i], MODE_STLREC_A) == 0);
        assert_compact_hud_geometry();
        assert(strcmp(g_footer_text + 3, "Helios-44-2 1/100 .71") == 0);
        assert(g_cam_settings[SOVIET_PID_CREATIVE_STYLE] == SOVIET_CS_STANDARD);
    }

    /* Case F: C1 -> ViewFocusMagnification transition (ProductExit -> C1 view -> ProductEntry) */
    assert(v->on_func_event(EV_C1_PRESS, MODE_STLREC_A) == 0);
    v->on_stlrec_exit((void *)1);
    assert(v->on_func_event(EV_FN_PRESS, MODE_FOCUS_MAG) == 0);
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 0); /* g_active_stlrec == 0 */
    assert(v->on_func_event(EV_C1_REL, MODE_FOCUS_MAG) == 0);
    v->on_stlrec_entry((void *)1); /* Return from Focus Magnifier to ViewStlrec */
    assert(g_live_footers == 1);
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1); /* Immediately responsive! */
    assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);

    v->on_stlrec_destroy((void *)1);
}

static void test_fix2_aperture_shift_sign_clamp_and_menu_guard(void) {
    reset_fs_mocks();
    const SovietVtbl *v = init_mock(0);

    /* Outside PANORAMA (!g_soviet_active): 100% pass-through */
    g_physical_dial = 5;
    assert(v->on_dial(5) == 5);
    assert(v->on_aperture_shift(1) == 0);
    assert(v->on_aperture_shift(-1) == 0);
    assert(v->on_aperture_shift(0) == 0);

    /* Enter PANORAMA with Helios-44-2 (stops: F2.0, F2.8, F4.0, F5.6, F8.0, F11, F16) */
    g_physical_dial = 8;
    assert(v->on_dial(8) == 5);
    v->on_stlrec_entry((void *)1);
    assert(v->on_fval(&g_mock_fval) == 1);
    assert(strcmp(g_fval_text + 3, "F2.0") == 0);

    /* step == 0 (0x10D5DA caller) passes through even in Soviet Mode */
    assert(v->on_aperture_shift(0) == 0);
    assert(strcmp(g_fval_text + 3, "F2.0") == 0);

    /* Clockwise top dial (step > 0) stops down: F2.0 -> F2.8 -> F5.6 -> ... -> F16 clamp */
    assert(v->on_aperture_shift(1) == 1);
    assert(strcmp(g_fval_text + 3, "F2.8") == 0);
    assert(v->on_aperture_shift(2) == 1);
    assert(strcmp(g_fval_text + 3, "F5.6") == 0);
    assert(v->on_aperture_shift(50) == 1);
    assert(strcmp(g_fval_text + 3, "F16") == 0);

    /* Counter-clockwise top dial (step < 0) opens wider: F16 -> F11 -> F4.0 -> F2.0 clamp */
    assert(v->on_aperture_shift(-1) == 1);
    assert(strcmp(g_fval_text + 3, "F11") == 0);
    assert(v->on_aperture_shift(-3) == 1);
    assert(strcmp(g_fval_text + 3, "F4.0") == 0);
    assert(v->on_aperture_shift(-50) == 1);
    assert(strcmp(g_fval_text + 3, "F2.0") == 0);

    /* Menu-open guard: while Fn menu is open, on_aperture_shift returns 1 (suppressing @M00B 0x2D)
     * without changing aperture or clobbering the open 5-line menu! */
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);
    assert_menu_geometry();
    assert(v->on_aperture_shift(1) == 1);
    assert(v->on_aperture_shift(-1) == 1);
    assert(strcmp(g_fval_text + 3, "F2.0") == 0);
    assert_menu_5_lines_fit(g_footer_text);

    v->on_stlrec_destroy((void *)1);
}

/*
 * Exact UniversOTS-SJ_wIcon.ltt (upem = 2048, style_cmn.uxc 0x0207A00E = 28x21 px
 * with 2px left + 2px right outline) hmtx advance widths for ASCII 0x20..0x7E.
 */
static const uint16_t UNIVERS_ASCII_ADV[95] = {
     512u,  662u,  844u, 1366u, 1153u, 1667u, 1468u,  494u,  918u,  918u,  918u, 1366u,
     535u,  918u,  535u, 1151u, 1153u, 1153u, 1153u, 1153u, 1153u, 1153u, 1153u, 1153u,
    1153u, 1153u,  535u,  535u, 1366u, 1366u, 1366u,  918u, 1434u, 1452u, 1325u, 1366u,
    1458u, 1174u, 1114u, 1493u, 1450u,  571u, 1151u, 1239u, 1118u, 1827u, 1481u, 1516u,
    1239u, 1552u, 1307u, 1274u, 1190u, 1485u, 1288u, 1987u, 1276u, 1311u, 1180u,  918u,
    1151u,  918u, 1194u, 1024u,  682u, 1067u, 1210u, 1044u, 1210u, 1102u,  580u, 1192u,
    1180u,  545u,  545u, 1073u,  545u, 1751u, 1180u, 1178u, 1210u, 1219u,  750u,  985u,
     627u, 1178u, 1020u, 1634u,  961u, 1022u,  922u,  918u, 1024u,  918u, 1366u,
};

static uint32_t measure_univers_outlined_px(const char *ascii) {
    uint32_t total_units = 0u;
    for (const char *p = ascii; *p != '\0'; p++) {
        unsigned char ch = (unsigned char)*p;
        assert(ch >= 0x20u && ch <= 0x7Eu);
        total_units += (uint32_t)UNIVERS_ASCII_ADV[ch - 0x20u];
    }
    /* ceil(total_units * 21 / 2048) + 4px (2px left + 2px right outline) */
    uint32_t body_px = (total_units * 21u + 2047u) / 2048u;
    return body_px + 4u;
}

static void test_fix3_compact_hud_all_64_combinations(void) {
    reset_fs_mocks();
    const SovietVtbl *v = init_mock(0);

    g_physical_dial = 8;
    assert(v->on_dial(8) == 5);
    v->on_stlrec_entry((void *)1);
    assert(v->on_fval(&g_mock_fval) == 1);

    int seen_buckets[4] = { 0, 0, 0, 0 };

    for (int slot = 0; slot < 16; slot++) {
        /* Select slot via Fn menu */
        assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);
        if (slot > 0) {
            assert(v->on_func_event(EV_DIAL1_R, MODE_STLREC_A) == 1);
        }
        assert(v->on_func_event(EV_CENTER_PRESS, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_CENTER_REL, MODE_STLREC_A) == 1);

        for (int state = 0; state < 4; state++) {
            /* Cycle (reducer, bw): (0,0) -> (1,0) -> (1,1) -> (0,1) -> back to (0,0) */
            int exp_red = (state == 1 || state == 2) ? 1 : 0;
            int exp_bw  = (state == 2 || state == 3) ? 1 : 0;

            assert_utf8_bom(g_footer_text);
            assert_compact_hud_geometry();
            const char *txt = g_footer_text + 3;
            size_t len = strlen(txt);
            assert(len >= 12u && len <= 24u);

            if (g_last_w == 0x43400000u) seen_buckets[0]++;
            else if (g_last_w == 0x43600000u) seen_buckets[1]++;
            else if (g_last_w == 0x437C0000u) seen_buckets[2]++;
            else if (g_last_w == 0x438A0000u) seen_buckets[3]++;
            else assert(!"unexpected HUD pill bucket width");

            /* Exact 2px-outlined UniversOTS-SJ_wIcon.ltt glyph width MUST fit inside label_w! */
            uint32_t glyph_px = measure_univers_outlined_px(txt);
            uint32_t label_px = (uint32_t)bits_to_f32(g_last_label_w);
            assert(glyph_px <= label_px);

            /* Strict printable ASCII 0x20..0x7E (glyph-safe across all Sony UI fonts) */
            for (size_t k = 0u; k < len; k++) {
                unsigned char ch = (unsigned char)txt[k];
                assert(ch >= 0x20u && ch <= 0x7Eu);
            }

            assert(strstr(txt, " 1/") != 0);
            assert(strstr(txt, " - ") == 0);
            assert(strstr(txt, "0.71x") == 0);
            assert((strstr(txt, " .71") != 0) == exp_red);
            assert((strstr(txt, " BW") != 0) == exp_bw);
            /* Zero duplicate info or legacy bar clutter */
            assert(strstr(txt, "STD") == 0);
            assert(strstr(txt, "Fn:") == 0);
            assert(strchr(txt, '|') == 0);
            assert(strstr(txt, "eq") == 0);
            assert(strstr(txt, "F1.") == 0);
            assert(strstr(txt, "F2.") == 0);
            assert(strstr(txt, "F3.") == 0);
            assert(strstr(txt, "F4.") == 0);

            if (state == 0 || state == 2) {
                assert(v->on_func_event(EV_AEL_PRESS, MODE_STLREC_A) == 1);
                assert(v->on_func_event(EV_AEL_REL, MODE_STLREC_A) == 1);
            } else {
                assert(v->on_func_event(EV_DEL_C2_PRESS, MODE_STLREC_A) == 1);
                assert(v->on_func_event(EV_DEL_C2_REL, MODE_STLREC_A) == 1);
            }
        }
    }

    /* All 4 dynamic width buckets (192, 224, 252, 276) are exercised across the 64 states */
    for (int b = 0; b < 4; b++) {
        assert(seen_buckets[b] > 0);
    }

    v->on_stlrec_destroy((void *)1);
    assert(g_live_footers == 0);
}

/*
 * Regression test for 3.30 Field-Test Bug #3:
 * Sony's filterEventFunc (viewUnified2.so:0x181FB8) prepends synthetic
 * 0x150701A0 before every input event (except 0x150700C0) and prepends
 * 0x15070010 before S1/S2/MENU/PLAY/etc. Verify full real-hardware event streams.
 */
static void test_filter_event_func_synthetic_stream(void) {
    reset_fs_mocks();
    const SovietVtbl *v = init_mock(0);

    g_physical_dial = 8;
    assert(v->on_dial(8) == 5);
    v->on_stlrec_entry((void *)1);
    assert(v->on_fval(&g_mock_fval) == 1);
    assert_compact_hud_geometry();

    /* 1) 0x150701A0 before 0x15010122 (Fn press) -> menu opens;
     *    0x150701A0 before repeat/long/0x15010121 (Fn release) -> menu MUST stay open! */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1);
    assert_menu_geometry();
    assert_menu_5_lines_fit(g_footer_text);

    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_FN_REPEAT, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_FN_LONG, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);
    assert_menu_geometry();
    assert_menu_5_lines_fit(g_footer_text);
    assert(strstr(g_footer_text + 3, "> Helios-44-2 58/2") != 0);

    /* 2) Lens ring 0x150701DA/0x150701DB & 0x150700C0 while open return 0 without closing menu */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_LENS_RING_L, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_LENS_RING_R, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_SYNTH_00C0, MODE_STLREC_A) == 0);
    assert_menu_geometry();
    assert(strstr(g_footer_text + 3, "> Helios-44-2 58/2") != 0);

    /* 3) 0x150701A0 before UP, DOWN, DIAL1_L/R, DIAL2_L/R, LEFT, RIGHT, AEL,
     *    Trash/C2 (0x15010102 & 0x150103B2), and CENTER -> all navigate/edit/commit cleanly! */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DOWN_PRESS, MODE_STLREC_A) == 1); /* slot 1 */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DOWN_REL, MODE_STLREC_A) == 1);
    assert(strstr(g_footer_text + 3, "> Industar-61 50/2.8") != 0);

    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_UP_PRESS, MODE_STLREC_A) == 1); /* slot 0 */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_UP_REL, MODE_STLREC_A) == 1);
    assert(strstr(g_footer_text + 3, "> Helios-44-2 58/2") != 0);

    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DIAL1_R, MODE_STLREC_A) == 1); /* slot 1 */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DIAL2_R, MODE_STLREC_A) == 1); /* slot 2 */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DIAL2_L, MODE_STLREC_A) == 1); /* slot 1 */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DIAL1_L, MODE_STLREC_A) == 1); /* slot 0 */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DIAL1_R, MODE_STLREC_A) == 1); /* slot 1 */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DIAL1_R, MODE_STLREC_A) == 1); /* slot 2 */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DIAL1_R, MODE_STLREC_A) == 1); /* slot 3: Jupiter-37A */
    assert(strstr(g_footer_text + 3, "> Jupiter-37A 135/3.5") != 0);

    /* LEFT toggles reducer ON, RIGHT toggles OFF, RIGHT toggles ON again */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_LEFT_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_LEFT_REL, MODE_STLREC_A) == 1);
    assert(strstr(g_footer_text + 3, "0.71x:ON") != 0);

    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_RIGHT_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_RIGHT_REL, MODE_STLREC_A) == 1);
    assert(strstr(g_footer_text + 3, "0.71x:OFF") != 0);

    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_RIGHT_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_RIGHT_REL, MODE_STLREC_A) == 1);
    assert(strstr(g_footer_text + 3, "0.71x:ON") != 0);

    /* AEL cycles peaking level */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_AEL_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_AEL_REL, MODE_STLREC_A) == 1);

    /* Trash/C2 (0x15010102) toggles B&W ON, C2 alias (0x150103B2) toggles OFF, Trash/C2 ON */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DEL_C2_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DEL_C2_REL, MODE_STLREC_A) == 1);
    assert(strstr(g_footer_text + 3, "B&W:ON") != 0);

    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_C2_ALIAS_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_C2_ALIAS_REL, MODE_STLREC_A) == 1);
    assert(strstr(g_footer_text + 3, "B&W:OFF") != 0);

    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DEL_C2_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_DEL_C2_REL, MODE_STLREC_A) == 1);
    assert(strstr(g_footer_text + 3, "B&W:ON") != 0);

    /* CENTER commits draft & closes menu */
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_CENTER_PRESS, MODE_STLREC_A) == 1);
    assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
    assert(v->on_func_event(EV_CENTER_REL, MODE_STLREC_A) == 1);
    assert_compact_hud_geometry();
    assert(strcmp(g_footer_text + 3, "Jupiter-37A 1/250 .71 BW") == 0);
    assert(g_last_w == 0x438A0000u && bits_to_f32(g_last_w) == 276.0f);
    assert(g_cam_settings[SOVIET_PID_CREATIVE_STYLE] == SOVIET_CS_BW);

    /* 4) 0x15070010 + 0x150701A0 + MENU / S1_1 / S1_2 / S2 / PLAY / C1:
     *    synthetic 0x15070010 & 0x150701A0 pass through without prematurely closing,
     *    and the tact key itself closes & discards draft cleanly and passes through (0)! */
    static const uint32_t cancel_keys[] = {
        EV_MENU_PRESS, EV_S1_1_PRESS, EV_S1_2_PRESS, EV_S2_PRESS, EV_PLAY_PRESS, EV_C1_PRESS
    };
    for (size_t i = 0u; i < sizeof(cancel_keys) / sizeof(cancel_keys[0]); i++) {
        assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
        assert(v->on_func_event(EV_FN_PRESS, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
        assert(v->on_func_event(EV_FN_REL, MODE_STLREC_A) == 1);
        assert_menu_geometry();

        /* Stage draft edit (B&W:OFF on committed B&W:ON Jupiter-37A) */
        assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
        assert(v->on_func_event(EV_DEL_C2_PRESS, MODE_STLREC_A) == 1);
        assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
        assert(v->on_func_event(EV_DEL_C2_REL, MODE_STLREC_A) == 1);
        assert(strstr(g_footer_text + 3, "B&W:OFF") != 0);

        assert(v->on_func_event(EV_SYNTH_CANCEL, MODE_STLREC_A) == 0);
        assert(v->on_func_event(EV_SYNTH_WAKE, MODE_STLREC_A) == 0);
        assert_menu_geometry(); /* still open until actual tact key arrives */

        assert(v->on_func_event(cancel_keys[i], MODE_STLREC_A) == 0);
        assert_compact_hud_geometry();
        assert(strcmp(g_footer_text + 3, "Jupiter-37A 1/250 .71 BW") == 0);
        assert(g_cam_settings[SOVIET_PID_CREATIVE_STYLE] == SOVIET_CS_BW);
    }

    v->on_stlrec_destroy((void *)1);
    assert(g_live_footers == 0);
}

int main(void) {
    test_profiles_math_and_state_v2();
    test_owned_widget_lifecycle_and_disp_reattach();
    test_missing_parent_no_fn_key_trap();
    test_menu_draft_staging_and_5_line_fit();
    test_cold_boot_in_panorama_and_grayed_sentinels();
    test_sd_fallback_mnt_path();
    test_evf_without_pas_panel_and_multihop_iris();
    test_movie_streaming_fval_isolation_and_bad_api_version();
    test_fix1_func_event_nibbles_modes_and_passthrough();
    test_fix2_aperture_shift_sign_clamp_and_menu_guard();
    test_fix3_compact_hud_all_64_combinations();
    test_filter_event_func_synthetic_stream();
    puts("PASS: all libsoviet 3.32 host unit tests succeeded");
    return 0;
}
