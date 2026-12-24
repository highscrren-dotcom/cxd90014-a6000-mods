#ifndef SOVIET_API_H
#define SOVIET_API_H

#include <stddef.h>
#include <stdint.h>

#define SOVIET_API_VERSION 0x00033001u

/*
 * ABI-stable host API passed from viewUnified2.so trampolines into
 * /usr/lib/libsoviet.so during lazy initialization.
 *
 * ARM32 PLT stubs MUST have bit 0 == 0.
 * Thumb-2 internal functions inside viewUnified2.so MUST have bit 0 == 1.
 * Total size on ARM32: 27 * 4 = 108 bytes (0x6C).
 */
typedef struct SovietHostApi {
    uint32_t api_version;                                                      /* +0x00 */
    void *(*dlopen_fn)(const char *path, int flags);                           /* +0x04 PLT 0x0E8D20 (ARM) */
    void *(*dlsym_fn)(void *handle, const char *sym);                          /* +0x08 PLT 0x0E72E4 (ARM) */
    int (*snprintf_fn)(char *buf, uint32_t sz, const char *fmt, ...);          /* +0x0C PLT 0x0EA2E8 (ARM) */
    void *(*get_widget_fn)(void *view, uint32_t wid);                          /* +0x10 PLT 0x0E6F14 (ARM) */
    void *(*check_panel_fn)(void *w);                                          /* +0x14 PLT 0x0E8268 (ARM) Check_PAS_Panel */
    void *(*create_footer_fn)(void);                                           /* +0x18 0x1EBFB4 | 1 (Thumb) PAS_FooterGuide factory */
    void (*destroy_footer_fn)(void *footer);                                   /* +0x1C 0x2F51C0 | 1 (Thumb) ~PAS_FooterGuide D1 */
    void *(*get_parent_fn)(const void *w);                                     /* +0x20 PLT 0x0E7090 (ARM) Widget::getParent */
    void (*set_parent_fn)(void *w, void *parent_widget_base);                  /* +0x24 PLT 0x0E8F1C (ARM) Widget::setParent(WidgetBase&) */
    void (*set_disp_state_fn)(void *w, int visible);                           /* +0x28 PLT 0x0E6900 (ARM) */
    void (*set_text_direct_fn)(void *gen_label, const char *utf8_bom_str);     /* +0x2C PLT 0x0E7664 (ARM) */
    void (*set_auto_line_fn)(void *gen_label, int enable);                     /* +0x30 PLT 0x0EA7C4 (ARM) */
    void (*set_line_gap_fn)(void *gen_label, uint8_t px);                      /* +0x34 PLT 0x0E8ECC (ARM) GEN_Label::setLineGap */
    void (*set_font_size_fn)(void *gen_label, uint32_t font_size_id);          /* +0x38 PLT 0x0E77B8 (ARM) GEN_Label::setFontSize */
    void (*set_label_size_fn)(void *gen_label, uint32_t w_f32, uint32_t h_f32);/* +0x3C PLT 0x0EA418 (ARM) */
    void (*set_icon_size_fn)(void *gen_icon, uint32_t w_f32, uint32_t h_f32);  /* +0x40 PLT 0x0EAC08 (ARM) */
    void (*set_widget_size_fn)(void *w, uint32_t w_f32, uint32_t h_f32);       /* +0x44 PLT 0x0E80C0 (ARM) */
    void (*set_widget_pos_fn)(void *w, const void *vec2_f32);                  /* +0x48 PLT 0x0E9668 (ARM) */
    const void *(*get_widget_pos_fn)(const void *w);                           /* +0x4C PLT 0x0E821C (ARM) */
    void (*fval_style_fn)(void *act_fval);                                     /* +0x50 0x2D6654 | 1 (Thumb) ACT_IconIris style */
    void (*fval_update_fn)(void *act_fval);                                    /* +0x54 0x2D66EC | 1 (Thumb) ACT_IconIris::update */
    void (*pdm_ctor_fn)(void *pdm, void *view);                                /* +0x58 PLT 0x0E9D28 (ARM) */
    void (*pdm_dtor_fn)(void *pdm);                                            /* +0x5C PLT 0x0E7EA8 (ARM) */
    int (*get_exp_mode_fn)(void);                                              /* +0x60 0x1C0EB4 | 1 (Thumb) */
    const uint32_t *icon_table;                                                /* +0x64 0x4ABF14 (18 uint32 entries) */
    volatile uint32_t *active_flag_ptr;                                        /* +0x68 0x4CAFE8 */
} SovietHostApi;

_Static_assert(
    sizeof(SovietHostApi) == (sizeof(void *) == 4u ? 0x6Cu : 216u),
    "SovietHostApi size mismatch"
);

/*
 * Callback table returned by soviet_init(). Field order and offsets MUST
 * match tools/viewunified2_hooks.S (13 pointers = 0x34 bytes on ARM32).
 */
typedef struct SovietVtbl {
    int  (*on_dial)(int raw_dial);                                             /* +0x00 */
    void (*on_stlrec_entry)(void *stlrec);                                     /* +0x04 */
    void (*on_stlrec_sync)(void *stlrec);                                      /* +0x08 */
    void (*on_stlrec_exit)(void *stlrec);                                      /* +0x0C */
    void (*on_stlrec_destroy)(void *stlrec);                                   /* +0x10 */
    int  (*on_fval)(void *act_fval);                                           /* +0x14 */
    void (*on_fval_destroy)(void *act_fval);                                   /* +0x18 */
    int  (*on_func_event)(uint32_t raw_event, uint32_t mode);                  /* +0x1C */
    int  (*on_aperture_shift)(int step);                                       /* +0x20 */
    int  (*on_step)(int orig_ret);                                             /* +0x24 */
    int  (*on_get_aperture)(uint32_t *cur, uint32_t *open_f, uint32_t *close_f);/* +0x28 */
    int  (*on_scale)(uint8_t *valid, uint32_t *cur, uint32_t *open_f, uint32_t *close_f); /* +0x2C */
    int  (*on_icon)(void);                                                     /* +0x30 */
} SovietVtbl;

_Static_assert(
    sizeof(SovietVtbl) == 13u * sizeof(void *),
    "SovietVtbl size mismatch"
);

/* Single exported entrypoint resolved via dlsym(handle, "soviet_init"). */
__attribute__((visibility("default")))
const SovietVtbl *soviet_init(const SovietHostApi *host);

/* Test/diagnostic hooks only on host builds; absent from freestanding ABI contract. */
#ifdef SOVIET_HOST_TEST
void soviet_test_reset(void);
void soviet_test_set_pdm_funcs(
    int (*get_fn)(void *pdm, int pid, int *out),
    int (*set_fn)(void *pdm, int pid, int val),
    int (*gray_fn)(void *pdm, int pid)
);
void soviet_test_set_free_func(void (*free_fn)(void *ptr));
void soviet_test_set_io_funcs(
    int (*open_fn)(const char *path, int flags, ...),
    int (*read_fn)(int fd, void *buf, uint32_t len),
    int (*write_fn)(int fd, const void *buf, uint32_t len),
    int (*close_fn)(int fd),
    int (*fsync_fn)(int fd),
    int (*rename_fn)(const char *oldp, const char *newp)
);
#endif

#endif /* SOVIET_API_H */
