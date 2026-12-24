.syntax unified
.thumb
.arch armv7-a
.section .text, "ax"

@ Thin Thumb-2 trampoline cave for viewUnified2.so at VMA 0x39634C..0x39680E.
@ All Soviet Mode logic, profiles, OSD menu, presets, and persistence live in
@ /usr/lib/libsoviet.so, loaded lazily on first getRecViewFromDial call.
@
@ RAM slot 0x4CAFE0..0x4CAFFF (hard wall at 0x4CB000):
@   [state + 0x00] = dlopen handle (0=uninit, 0xFFFFFFFF=failed sentinel)
@   [state + 0x04] = const SovietVtbl* (NULL if not loaded)
@   [state + 0x08] = soviet_active flag (0 or 1, fast check for hot paths)
@
@ la_state (0x4CAFE0) and la_base (0x00000000) are patched by
@ tools/patch_viewunified2.py.

.balign 4
.thumb_func
.global state_ptr
state_ptr:
.global la_state
la_state:
    movw r0, #0
    movt r0, #0
    add r0, pc
    bx lr

.balign 4
.thumb_func
get_base:
.global la_base
la_base:
    movw r0, #0
    movt r0, #0
    add r0, pc
    bx lr

@ Lazy loader: returns SovietVtbl* in r0, or 0 on failure (stock fallback).
@ Caller MUST enter with sp 8-byte aligned.
.thumb_func
ensure_vtbl:
    push {r4, r5, r6, lr}
    bl state_ptr
    mov r5, r0
    ldr r0, [r5, #0]
    cmp r0, #0
    beq 1f
    dmb sy
    ldr r0, [r5, #4]
    pop {r4, r5, r6, pc}
1:
    adr r0, lib_name
    movs r1, #2                @ RTLD_NOW
    blx dlopen_plt
    cmp r0, #0
    beq fail_load
    mov r4, r0
    adr r1, sym_name
    blx dlsym_plt
    cmp r0, #0
    beq fail_load
    mov r6, r0
    sub sp, #112               @ 0x6C SovietHostApi + 4B pad (sp % 8 == 0)
    movw r0, #0x3001
    movt r0, #0x0003           @ SOVIET_API_VERSION = 0x00033001
    str r0, [sp, #0]
    bl get_base                @ r0 = runtime load address of VMA 0x00000000
    adr r1, host_offsets
    movs r2, #0
2:
    ldr r3, [r1, r2, lsl #2]
    add r3, r3, r0
    adds r2, #1
    str r3, [sp, r2, lsl #2]
    cmp r2, #26
    bne 2b
    mov r0, sp
    blx r6                     @ soviet_init(&host_api)
    add sp, #112
    cmp r0, #0
    beq fail_load
    str r0, [r5, #4]           @ publish vtbl before handle guard
    dmb sy
    str r4, [r5, #0]
    pop {r4, r5, r6, pc}
fail_load:
    movs r0, #0
    str r0, [r5, #4]           @ clear vtbl before publishing sentinel
    dmb sy
    mvn r0, #0                 @ 0xFFFFFFFF failed sentinel
    str r0, [r5, #0]
    pop {r4, r5, r6, pc}

@ 1) CmnViewBigModelUtil::getRecViewFromDial epilogue (0x19F0E6)
@ Displaced: ldr.w r0, [r4, #0x714]
@ Do NOT write spoofed r0 back to [r4, #0x714]; preserve raw physical dial 8!
.thumb_func
.global hook_dial
hook_dial:
    push {r4, r5, r6, lr}
    ldr.w r6, [r4, #0x714]
    bl ensure_vtbl
    cmp r0, #0
    beq 1f
    ldr r3, [r0, #0x00]        @ vtbl->on_dial(raw_dial)
    mov r0, r6
    blx r3
    b 2f
1:
    mov r0, r6
2:
    pop {r4, r5, r6, lr}
    add.w r7, r7, #0x24
    mov sp, r7
    pop {r4, r5, r6, r7, pc}

@ 2) ViewStlrec::ProductEntry (0x12E730)
@ Displaced: push {r3, r4, r7, lr}; add r7, sp, #0
.thumb_func
stub_stlrec_entry:
    push {r3, r4, r7, lr}
    add r7, sp, #0
    b.w cont_stlrec_entry

.thumb_func
.global hook_stlrec_entry
hook_stlrec_entry:
    push {r4, lr}
    mov r4, r0
    bl stub_stlrec_entry
    bl ensure_vtbl
    cmp r0, #0
    beq 1f
    ldr r3, [r0, #0x04]        @ vtbl->on_stlrec_entry(stlrec)
    mov r0, r4
    blx r3
1:
    pop {r4, pc}

@ 3) ViewStlrec device-independent layout/dial sync (0x139744: LCD/EVF/HDMI)
@ Displaced: push {r4, r5, r7, lr}; sub sp, #8
.thumb_func
stub_stlrec_dial:
    push {r4, r5, r7, lr}
    sub sp, #8
    b.w cont_stlrec_dial

.thumb_func
.global hook_stlrec_dial
hook_stlrec_dial:
    push {r4, lr}
    mov r4, r0
    bl stub_stlrec_dial
    bl state_ptr
    ldr r1, [r0, #0x04]
    cmp r1, #0
    beq 1f
    ldr r3, [r1, #0x08]        @ vtbl->on_stlrec_sync(stlrec)
    mov r0, r4
    blx r3
1:
    pop {r4, pc}

@ 4) ViewStlrec::ProductExit (0x12E890)
@ Displaced: push {r3, r4, r7, lr}; add r7, sp, #0
.thumb_func
.global hook_stlrec_exit
hook_stlrec_exit:
    push {r0, r4, r5, lr}
    bl state_ptr
    ldr r1, [r0, #0x04]
    cmp r1, #0
    beq 1f
    ldr r3, [r1, #0x0c]        @ vtbl->on_stlrec_exit(stlrec)
    ldr r0, [sp, #0]
    blx r3
1:
    pop {r0, r4, r5, lr}
    push {r3, r4, r7, lr}
    add r7, sp, #0
    b.w cont_stlrec_exit

@ 5) ViewStlrec::ProductTerminate / ViewBase::Destructor (0x147BBC)
@ Displaced: push {r4, r5, r7, lr}; mov r5, r0
.thumb_func
.global hook_stlrec_dtor
hook_stlrec_dtor:
    push {r0, r4, r5, lr}
    bl state_ptr
    ldr r1, [r0, #0x04]
    cmp r1, #0
    beq 1f
    ldr r3, [r1, #0x10]        @ vtbl->on_stlrec_destroy(stlrec)
    ldr r0, [sp, #0]
    blx r3
1:
    pop {r0, r4, r5, lr}
    push {r4, r5, r7, lr}
    mov r5, r0
    b.w cont_stlrec_dtor

@ 6) ACT_IconIris::update (0x2D66EC, 1-arg void (*)(ACT_IconIris *this))
@ Displaced: push.w {r4, r5, r6, r7, r8, r9, lr}
.thumb_func
stub_fval:
    push.w {r4, r5, r6, r7, r8, r9, lr}
    b.w cont_fval

.thumb_func
.global hook_fval
hook_fval:
    push {r4, lr}
    mov r4, r0
    bl stub_fval
    bl state_ptr
    ldr r1, [r0, #0x08]
    cmp r1, #0
    beq fval_ret
    ldr r1, [r0, #0x04]
    cmp r1, #0
    beq fval_ret
    ldr r3, [r1, #0x14]        @ vtbl->on_fval(act_iris)
    mov r0, r4
    blx r3
fval_ret:
    pop {r4, pc}

@ 7) ACT_IconIris destructor (0x2BBE1E inside D1 0x2BBE08)
@ Displaced: bl 0x2D6408 (verified empty push/add/pop stub; r5 = this)
.thumb_func
.global hook_fval_dtor
hook_fval_dtor:
    push {r0, r1, r2, r3, r4, lr}
    bl state_ptr
    ldr r1, [r0, #0x04]
    cmp r1, #0
    beq 1f
    ldr r3, [r1, #0x18]        @ vtbl->on_fval_destroy(act_iris)
    mov r0, r5
    blx r3
1:
    pop {r0, r1, r2, r3, r4, lr}
    b.w cont_fval_dtor

@ 8) getFuncEvent(uint32_t raw_event, uint32_t mode) (0x182400)
@ Displaced: push.w {r3, r4, r5, r6, r7, r8, r9, lr}
.thumb_func
.global hook_func_event
hook_func_event:
    push {r0, r1, r4, lr}
    bl state_ptr
    ldr r2, [r0, #0x08]
    cmp r2, #0
    beq func_ev_pass
    ldr r2, [r0, #0x04]
    cmp r2, #0
    beq func_ev_pass
    ldr r3, [r2, #0x1c]        @ vtbl->on_func_event(raw_event, mode)
    ldm sp, {r0, r1}
    blx r3
    cmp r0, #0
    beq func_ev_pass
    movw r0, #0x2004
    movt r0, #0x1101           @ EVENT_NONE = 0x11012004u
    add sp, #8
    pop {r4, pc}
func_ev_pass:
    pop {r0, r1, r4, lr}
    push.w {r3, r4, r5, r6, r7, r8, r9, lr}
    b.w cont_func_event

@ 9) Aperture wheel shift helper (0x244E60: @M00B cmd 0x2D param 0x1A7 = step)
@ Displaced: push.w {r4, r5, r6, r7, r8, lr}
.thumb_func
.global hook_aperture_shift
hook_aperture_shift:
    cmp r0, #0
    beq ap_shift_pass_direct
    push {r0, r1, r4, lr}
    bl state_ptr
    ldr r2, [r0, #0x08]
    cmp r2, #0
    beq ap_shift_pass
    ldr r2, [r0, #0x04]
    cmp r2, #0
    beq ap_shift_pass
    ldr r3, [r2, #0x20]        @ vtbl->on_aperture_shift(step)
    ldr r0, [sp, #0]
    blx r3
    cmp r0, #0
    beq ap_shift_pass
    movs r0, #0
    add sp, #8
    pop {r4, pc}
ap_shift_pass:
    pop {r0, r1, r4, lr}
ap_shift_pass_direct:
    push.w {r4, r5, r6, r7, r8, lr}
    b.w cont_ap_shift

@ 10) Aperture step check (0x1B2DC8)
@ Displaced: push {r4, r7, lr}; sub sp, #0x14
.thumb_func
stub_step:
    push {r4, r7, lr}
    sub sp, #0x14
    b.w cont_step

.thumb_func
.global hook_step
hook_step:
    push {r4, lr}
    bl stub_step
    cmp r0, #2
    bne step_ret
    mov r4, r0
    bl state_ptr
    ldr r1, [r0, #0x08]
    cmp r1, #0
    beq step_orig
    ldr r1, [r0, #0x04]
    cmp r1, #0
    beq step_orig
    ldr r3, [r1, #0x24]        @ vtbl->on_step(orig_ret)
    mov r0, r4
    blx r3
    pop {r4, pc}
step_orig:
    mov r0, r4
step_ret:
    pop {r4, pc}

@ 11) WrapperAperture::getAperture (0x1B2B60)
@ Displaced: push.w {r4..r11, lr}
.thumb_func
stub_ap:
    push.w {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b.w cont_ap

.thumb_func
.global hook_getAp
hook_getAp:
    ldr r12, [sp]
    push {r4, r5, r6, lr}
    mov r4, r2
    mov r5, r3
    mov r6, r12
    sub sp, #8
    str r6, [sp]
    bl stub_ap
    add sp, #8
    cmp r0, #0
    beq ap_ret
    bl state_ptr
    ldr r1, [r0, #0x08]
    cmp r1, #0
    beq ap_fail
    ldr r1, [r0, #0x04]
    cmp r1, #0
    beq ap_fail
    ldr r3, [r1, #0x28]        @ vtbl->on_get_aperture(cur, open, close)
    mov r0, r4
    mov r1, r5
    mov r2, r6
    blx r3
    cmp r0, #0
    beq ap_fail
    movs r0, #0
    pop {r4, r5, r6, pc}
ap_fail:
    mvn r0, #0
ap_ret:
    pop {r4, r5, r6, pc}

@ 12) Aperture scale (0x2D3800)
@ Displaced: push.w {r4..r11, lr}
.thumb_func
stub_scale:
    push.w {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b.w cont_scale

.thumb_func
.global hook_scale
hook_scale:
    ldr r12, [sp]
    push {r4, r5, r6, r7, lr}
    sub sp, #4
    mov r4, r1
    mov r5, r2
    mov r6, r3
    mov r7, r12
    sub sp, #8
    str r7, [sp]
    bl stub_scale
    add sp, #8
    cmp r0, #0
    bne scale_ret
    bl state_ptr
    ldr r1, [r0, #0x08]
    cmp r1, #0
    beq scale_z
    ldr r1, [r0, #0x04]
    cmp r1, #0
    beq scale_z
    ldr r12, [r1, #0x2c]       @ vtbl->on_scale(valid, cur, open, close)
    mov r0, r4
    mov r1, r5
    mov r2, r6
    mov r3, r7
    blx r12
    b scale_ret
scale_z:
    movs r0, #0
scale_ret:
    add sp, #4
    pop {r4, r5, r6, r7, pc}

@ 13) Aperture icon lookup (0x19B3E8)
@ Displaced: push {r4, r5, r7, lr}; sub sp, #0x18
.thumb_func
stub_icon:
    push {r4, r5, r7, lr}
    sub sp, #0x18
    b.w cont_icon

.thumb_func
.global hook_icon
hook_icon:
    push {r4, lr}
    bl stub_icon
    cmp r0, #0
    bge icon_ret
    mov r4, r0
    bl state_ptr
    ldr r1, [r0, #0x08]
    cmp r1, #0
    beq icon_orig
    ldr r1, [r0, #0x04]
    cmp r1, #0
    beq icon_orig
    ldr r3, [r1, #0x30]        @ vtbl->on_icon()
    blx r3
    cmp r0, #0
    bge icon_ret
icon_orig:
    mov r0, r4
icon_ret:
    pop {r4, pc}

.balign 4
.global host_offsets
host_offsets:
    .word 0x000E8D20           @ +0x04 dlopen@plt (ARM)
    .word 0x000E72E4           @ +0x08 dlsym@plt (ARM)
    .word 0x000EA2E8           @ +0x0C snprintf@plt (ARM)
    .word 0x000E6F14           @ +0x10 ViewBase::getWidget@plt (ARM)
    .word 0x000E8268           @ +0x14 Check_PAS_Panel@plt (ARM)
    .word 0x001EBFB5           @ +0x18 PAS_FooterGuide zero-arg factory (Thumb)
    .word 0x002F51C1           @ +0x1C PAS_FooterGuide::~PAS_FooterGuide D1 (Thumb)
    .word 0x000E7090           @ +0x20 Widget::getParent@plt (ARM)
    .word 0x000E8F1C           @ +0x24 Widget::setParent@plt (ARM)
    .word 0x000E6900           @ +0x28 LayoutableWidgetBase::setDispState@plt (ARM)
    .word 0x000E7664           @ +0x2C GEN_Label::setTextDirect@plt (ARM)
    .word 0x000EA7C4           @ +0x30 GEN_Label::setAutoLine@plt (ARM)
    .word 0x000E8ECC           @ +0x34 GEN_Label::setLineGap@plt (ARM)
    .word 0x000E77B8           @ +0x38 GEN_Label::setFontSize@plt (ARM)
    .word 0x000EA418           @ +0x3C GEN_Label::setSize@plt (ARM)
    .word 0x000EAC08           @ +0x40 GEN_Icon::setSize@plt (ARM)
    .word 0x000E80C0           @ +0x44 Widget::setSize@plt (ARM)
    .word 0x000E9668           @ +0x48 Widget::setLocalPos@plt (ARM)
    .word 0x000E821C           @ +0x4C Widget::getLocalPos@plt (ARM)
    .word 0x002D6655           @ +0x50 ACT_IconIris style update (Thumb)
    .word 0x002D66ED           @ +0x54 ACT_IconIris::update (Thumb)
    .word 0x000E9D28           @ +0x58 CmnViewProcessDataMgr::C1@plt (ARM)
    .word 0x000E7EA8           @ +0x5C CmnViewProcessDataMgr::D1@plt (ARM)
    .word 0x001C0EB5           @ +0x60 getExposureModeActVal (Thumb)
    .word 0x004ABF14           @ +0x64 icon_table (18 uint32 entries)
    .word 0x004CAFE8           @ +0x68 active_flag_ptr (RAM < 0x4CB000)

.balign 2
lib_name:
    .asciz "/usr/lib/libsoviet.so"
.balign 2
sym_name:
    .asciz "soviet_init"
