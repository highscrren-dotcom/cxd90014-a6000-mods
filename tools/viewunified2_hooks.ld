dlopen_plt = 0xE8D20;
dlsym_plt = 0xE72E4;
cont_stlrec_entry = 0x12E734;
cont_stlrec_dial = 0x139748;
cont_stlrec_exit = 0x12E894;
cont_stlrec_dtor = 0x147BC0;
cont_fval = 0x2D66F0;
cont_fval_dtor = 0x2BBE22;
cont_func_event = 0x182404;
cont_ap_shift = 0x244E64;
cont_step = 0x1B2DCC;
cont_ap = 0x1B2B64;
cont_scale = 0x2D3804;
cont_icon = 0x19B3EC;
SECTIONS {
  .text 0x39634C : {
    *(.text)
  }
}
