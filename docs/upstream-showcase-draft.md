# Draft Technical Post for `ma1co/fwtool.py` / `ma1co/Sony-PMCA-RE`

> Review before posting manually as an Issue/Discussion in [ma1co/fwtool.py](https://github.com/ma1co/fwtool.py) or [ma1co/Sony-PMCA-RE](https://github.com/ma1co/Sony-PMCA-RE). Do not spam multiple repos with identical copy-paste — pick one primary thread (or open a focused PR for `TPZL` packing in `fwtool.py`).

---

**Title:** `ILCE-6000 (CXD90014) findings: 16x4K LDEC TPZL packing, WBI1 cold boot, two-layer viewUnified2 mods, and Flipper Zero SWD unbrick`

Hi @ma1co — thanks again for `fwtool.py`, `Sony-PMCA-RE`, and `OpenMemories-Framework`! While building a custom vintage/manual-lens mode for **Sony ILCE-6000 (a6000, CXD90014, fw 3.21)**, I documented four hardware-verified findings that might be useful for the community:

1. **CXD90014 `TPZL` (`nflasha15`) requires `16 × 4,096 B` LDEC subblocks + `0x0F` literal fallback (max `129` sectors):**
   - `nand.ko` (`muminlzp_request` `.text+0x1EA4..0x1F34`) computes `records = (1 << shift) >> 12 = 16`, and `ldec.ko` (`boss_hw_ldec_set` `.text+0x0E40`) writes `16` directly to MMIO `base+0x10`.
   - Each `4 KiB` subblock falls back to literal tag `0x0F` (`4,100 B`) when compressed length exceeds `4,096 B` (`ceil(16 * 4100 / 512) = 129` sectors). Repacking a `64 KiB` page as one monolithic `0xF0` stream causes `-EIO` and bootloop on hardware; splicing only changed pages using `16 × 4 KiB` subblocks boots reliably.
   - Reference implementation: [`tools/repack_lzpt.py`](https://github.com/highscrren-dotcom/cxd90014-a6000-mods/blob/main/tools/repack_lzpt.py)

2. **`WBI1` (`nflasha5[0:512] = 0`) prevents stale hibernation boots after patching `/usr`:**
   - Because `0700_part_image` runs *after* `us_mkfs.sh` (`ud_wbi_drop.elf`), keeping the stock `nflasha5` header in `firmware.tar` overwrites the cleared snapshot. Zeroing the first 512 bytes of `nflasha5` (matching `ud_wbi_drop.elf`) forces a clean `LDR_BOOT_MODE_COLD`.

3. **Two-layer native UI modding (`viewUnified2.so` trampoline + standalone `/usr/lib/*.so`) & Cortex-A5 traps:**
   - CXD90014 is **Cortex-A5 without hardware `IDIV`** (`elf_hwcap 0x8097`, no `udiv` emulation in `do_undefinstr` → `SIGILL`).
   - Intercepting `getRecViewFromDial()` (`0x19F004`) lets `PANORAMA` (`dial == 8`) run full Aperture Priority (`A`, RAW + Auto-ISO) with a dedicated pure-C UI library in `/usr/lib/` while keeping `P/A/S/M/Movie/MR` 100% stock.
   - Bonus input finding: `filterEventFunc` (`0x181FB8`) prepends synthetic `0x150701A0` before every event (except `0x150700C0`), and `0x15070010` before 15 IDs — critical if filtering raw events inside `getFuncEvent` (`0x182400`).

4. **Flipper Zero SWD unbrick (no NAND writes):**
   - With `dap_link.fap` (`500 kHz`) and OpenOCD (`dbgbase 0x80110000`, AP 1), forcing `r0 = 0` at `0xc01f15c0` inside `Loader3` selects `BootMode 3` (`0xc01f1e16` → `0xc01f1378`) and reliably enumerates the factory USB updater (`054c:03e2`).
   - Config & notes: [`tools/swd/`](https://github.com/highscrren-dotcom/cxd90014-a6000-mods/tree/main/tools/swd)

Full source, disassembly registry, and notes (MIT, zero Sony binaries):
https://github.com/highscrren-dotcom/cxd90014-a6000-mods
