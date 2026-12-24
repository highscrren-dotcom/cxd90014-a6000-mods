# cxd90014-a6000-mods

[Русская версия](README.ru.md)

Custom firmware tooling, native C/Thumb-2 patches, hardware-accurate `TPZL` repacker, SWD unbrick configs, and vintage manual lens utilities for **Sony ILCE-6000 (a6000 / CXD90014 / BIONZ X, model `0x41030035`, firmware `3.21`)**.

> **No Sony firmware binaries are included.** You must supply your own official `FirmwareData_ILCE6000V321.dat` image. Flashing custom firmware can brick your camera — proceed at your own risk and keep a verified stock recovery image ready.

## Key Engineering Highlights

1. **Two-Layer Custom Firmware (`viewUnified2.so` + `/usr/lib/libsoviet.so`)**
   - Tiny Cortex-A5 Thumb-2 trampoline cave (`866` bytes, `0x39634C..0x3966AE`) inside `viewUnified2.so` (`.rodata` `R-X` segment, `0` `udiv`/`sdiv` instructions, `dmb sy` barriers, `la_state` at `0x4CAFE0..0x4CAFEB < 0x4CB000`).
   - Full UI, preset, and profile logic lives in a standalone pure-C shared library `/usr/lib/libsoviet.so` (`18,084` bytes, sole Thumb export `soviet_init`, zero undefined symbols, zero VFP/NEON, zero `udiv`/`sdiv`, `R_ARM_RELATIVE` only).
   - **Dedicated `PANORAMA` Mode Isolation:** intercepting `CmnViewBigModelUtil::getRecViewFromDial()` (`0x19F004`) maps physical `PANORAMA` (`dial == 8`) to true Aperture Priority (`A`, `RAW + Auto-ISO`) with custom vintage-lens HUD, `Fn` menu, and aperture dial control, while **`P / A / S / M / Movie / MR` remain 100% stock** (safe for native AF lenses like `SELP1650` and Clean HDMI streaming).

2. **Hardware-Accurate CXD90014 LDEC `16×4096 B` `TPZL` Splicer (`tools/repack_lzpt.py`)**
   - The CXD90014 hardware decoder (`nand.ko` `muminlzp_request` + `ldec.ko` `boss_hw_ldec_set`) requires **16 independent `4,096 B` LZ77 subblocks per `64 KiB` page** with `0x0F` literal fallback (`4,100 B`), capped at `129` sectors (`66,048 B`).
   - Unchanged factory streams in `nflasha15` are copied verbatim; only modified ext2 pages (`17` pages in `3.32`, max `118/129` sectors) are recompressed.

3. **Safe Cold Boot via `WBI1` Header Drop (`tools/build_patched_firmware.py`)**
   - Clears `nflasha5[0:512]` (matching stock `ud_wbi_drop.elf`) so the camera skips stale hibernation snapshots and boots cleanly into `LDR_BOOT_MODE_COLD`.

4. **Hardware-Verified Flipper Zero SWD Unbrick (`tools/swd/`)**
   - OpenOCD configs for `dap_link.fap` (`500 kHz`) that force `Loader3` (`0xc01f15c0`, `r0 = 0`) into `BootMode 3` (`054c:03e2` factory updater) with zero manual NAND writes.

5. **Companion Tools**
   - `SovietLensApp/`: legacy Android 2.3.7 (API 10) OpenMemories applet built in Docker.
   - `tools/apply_soviet_exif.py` & `tools/import-soviet.sh`: desktop `exiftool` batch tagger for `SOVIET_LENS.csv`.

## Hardware Status

| Version | Status | Notes |
| --- | --- | --- |
| `3.22` | Bricked → Recovered | Monolithic `1×64K` TPZL + intact `WBI1`; recovered cleanly via Flipper Zero SWD |
| `3.23` | Stock verified | Recovery image confirmed booting to Mass Storage (`054c:07c4`) |
| `3.26` | Hardware-tested | Proved LDEC `16×4K`, Cortex-A5 no-`IDIV`, and `WBI1` cold boot on real camera |
| `3.28` | Hardware-tested | `PANORAMA → A` and HUD pill worked; diagnosed `getFuncEvent` & `0x244E60` wheel |
| `3.30` | Hardware-tested | `PANORAMA → A`, compact pill, and top wheel `F2.0 → F16` worked; photos revealed `filterEventFunc` (`0x150701A0`) closing `Fn` menu on release, `GEN_Icon` unscaled `640×60` backdrop, and `Graphic Display` overlap |
| `3.32` | Built & audited (`GO`) | Fixes `Fn` menu hold/release (`0x150701A0`), enables `GEN_Icon::setScalingFlag(1)` full backdrop at `(0, 100) 640×196`, and uses 4-bucket dynamic HUD pill `(4, 392)` max `276×36` (`0 px` clip on `64/64` states across all 5 camera fonts). Pending physical re-test (`3.33` = stock rollback) |

## Physical Button Map (`PANORAMA` Mode)

| ILCE-6000 Body Button | Location | Normal `PANORAMA` Mode | Inside `Fn` Menu |
| --- | --- | --- | --- |
| **`Fn`** (Wi-Fi/phone icon) | Right side, above rear wheel | Open vintage-lens menu | Close menu (discard draft) |
| **`AEL`** (lock / `?`) | Right of EVF | Toggle **`.71`** focal reducer | Cycle peaking (`Off/Low/Mid/High`) |
| **`C2` / Trash** | Bottom-right rear | Toggle **`BW`** monochrome | Toggle **`BW`** in draft |
| **`C1`** | Top plate near shutter | Stock Focus Magnifier (always) | Discard draft & open magnifier |
| **Top dial** | Top plate | Adjust `F`-number (`F2.0 → F2.8…`) | Scroll lens profiles |
| **Rear wheel / D-pad** | Right of LCD | Stock | Up/Down/Spin: lens; Left/Right: `.71` |
| **Center button** | Inside rear wheel | Stock | **Save** profile & close menu |
| **`MENU` / shutter half-press / `Play`** | Body | Stock | Discard draft & pass through |

## Quick Start (Build from Your Own Stock `3.21` `.dat`)

Prerequisites: Linux host, `clang`/`llvm` (`lld`, `llvm-objdump`, `llvm-readelf`) targeting `thumbv7a-linux-gnueabi`, `gcc`, `e2fsprogs` (`debugfs`, `e2fsck`), Python 3.14 (`pyusb`, `pyyaml`, `axmlparserpy` in `pmca-re/venv` or `.pydeps`), and official Sony `FirmwareData_ILCE6000V321.dat` (SHA-256 `29aef21ab9b5c2e98388974ac9749c2cbfb1815273b444e62f2e41398aa8892f`).

```bash
git clone --recursive https://github.com/highscrren-dotcom/cxd90014-a6000-mods.git
cd cxd90014-a6000-mods

# 1. Host unit tests (no camera or Sony binaries needed)
cc -O2 -Wall -Wextra -DSOVIET_HOST_TEST \
  src/soviet/test_soviet.c src/soviet/libsoviet.c src/soviet/soviet_profiles.c \
  -o build/test_soviet && ./build/test_soviet
python3 tools/test_apply_soviet_exif.py

# 2. Unpack your own official 3.21 image into firmware/unpacked-3.21/
python3 vendor/fwtool.py/fwtool.py unpack \
  -f firmware/FirmwareData_ILCE6000V321.dat -o firmware/unpacked-3.21

# 3. Build libsoviet.so, patch viewUnified2.so, assemble release .dat images
python3 tools/build_libsoviet.py
python3 tools/patch_viewunified2.py
python3 tools/build_patched_firmware.py
```

`tools/build_patched_firmware.py` never flashes the camera automatically and verifies that all 15 protected stock files remain untouched (`nflasha3`, `partconf`, `darwin`, `updater.img`, etc.).

To flash manually (battery 100%, reliable USB cable, Mass Storage mode):
```bash
sudo pmca-re/venv/bin/python pmca-re/pmca-console.py firmware \
  -f release/Firmware_ILCE6000_patched_3.32.dat
```
Always keep the matching stock recovery image (`release/Firmware_ILCE6000_stock_recovery_3.33.dat` after `3.32`) for rollback.

## Documentation

- [docs/firmware-patch-spec.md](docs/firmware-patch-spec.md) — complete binary address registry, disassembly proofs, `TPZL`/`LDEC`/`WBI1` analysis, build passports (RU)
- [docs/session-notes.md](docs/session-notes.md) — chronological findings, field tests, and hardware recovery logs (RU)
- [docs/a6000-analysis-and-soviet-mode-design.md](docs/a6000-analysis-and-soviet-mode-design.md) — `PANORAMA` mode isolation & preset design (RU)
- [docs/osd-ux-roadmap.md](docs/osd-ux-roadmap.md) — OSD & streaming roadmap (RU)
- [tools/swd/README.md](tools/swd/README.md) — Flipper Zero SWD unbrick guide (EN/RU)
- [CREDITS.md](CREDITS.md) — upstream projects and licenses

## Critical Safety Rules

- CXD90014 is **ARM Cortex-A5 without hardware `IDIV`** (`elf_hwcap 0x8097`). Never emit `udiv`/`sdiv` — `im.elf` will crash with `SIGILL`.
- Always compress `nflasha15` `TPZL` pages as **`16 × 4,096 B`** subblocks with `0x0F` literal fallback (`<= 129` sectors).
- Always zero `nflasha5[0:512]` in patched builds to force cold boot.
- Never modify `nflasha3`, `partconf`, `darwin_core.bin`, `pformat_*.elf`, `loader_writer.sh`, or your original `FirmwareData_ILCE6000V321.dat`.

## License & Credits

Original code, scripts, and documentation in this repository are released under the [MIT License](LICENSE) — matching the upstream `@ma1co` projects (`fwtool.py`, `Sony-PMCA-RE`, `OpenMemories-Framework`). See [CREDITS.md](CREDITS.md).
