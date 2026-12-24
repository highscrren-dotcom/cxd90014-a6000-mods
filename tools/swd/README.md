# SWD Recovery Configs (Sony ILCE-6000 / CXD90014)

OpenOCD configs used to recover a bootlooped Sony ILCE-6000 (a6000, CXD90014) into the factory USB updater (`BootMode 3`, USB `054c:03e2`) **without manually writing to NAND**.

> **Warning:** Opening the camera and soldering SWD wires carries real risk of permanent hardware damage (short circuits, torn flex cables, high-voltage flash capacitor!). Perform all work disconnected from battery and USB, and verify continuity before powering on.

## Verified Recovery Method (Flipper Zero `dap_link.fap` + OpenOCD)

Tested on hardware at `500 kHz` SWD speed:

1. Flash/run `dap_link.fap` (CMSIS-DAP, VID/PID `0x0483:0x5740`) on Flipper Zero and wire `SWDIO`, `SWCLK`, and `GND` to the camera's SWD test pads.
2. Start OpenOCD with the camera powered **OFF**:
   ```bash
   openocd -f tools/swd/swd_force_updater_flipper.cfg
   ```
   Optional environment overrides:
   - `SWD_SPEED=500` (kHz, default `500` for Flipper, `1000` for generic CMSIS-DAP)
   - `LOGF=./swd_updater_flipper.log`
3. When OpenOCD prints `camera off; turn power switch ON now...`, turn the camera power switch **ON**.
4. The script halts Cortex-A5 (`dbgbase 0x80110000`, AP 1), sets breakpoints inside `Loader3`:
   - `0xc01f15c0`: forces `r0 = 0` on the updater-mode check
   - `0xc01f1e16`: confirms `BootMode 3` is selected
   - `0xc01f1378`: confirms factory updater entry reached, then resumes cleanly
5. The camera enumerates as **`054c:03e2`**. Flash a stock recovery `.dat` built above your current version via `pmca-console.py firmware -f <recovery.dat>`.

## Files

- `swd_force_updater_flipper.cfg` — hardware-verified recovery script for Flipper Zero (`0x0483:0x5740`, default `500 kHz`).
- `swd_catch_flipper_ro.cfg` — strictly read-only SWD probe script (dumps `DPIDR`, AP IDR, registers, `Loader3` memory, and RAM log at `0xc006001c`).
- `swd_force_updater.cfg` — generic CMSIS-DAP variant (`1000 kHz`).

---

## Краткая инструкция (RU)

Конфиги OpenOCD для вывода Sony ILCE-6000 (CXD90014) из bootloop в штатный USB-апдейтер (`BootMode 3`, `054c:03e2`) **без ручной записи в NAND**.

1. Запустите `dap_link.fap` (`0x0483:0x5740`) на Flipper Zero, подключите `SWDIO`, `SWCLK`, `GND`.
2. При **выключенной** камере запустите:
   ```bash
   openocd -f tools/swd/swd_force_updater_flipper.cfg
   ```
3. По сообщению `camera off; turn power switch ON now...` включите питание тушки.
4. Скрипт перехватит `0xc01f15c0` (`r0 = 0`), переведёт камеру в `BootMode 3` (`0xc01f1e16` → `0xc01f1378`) и поднимет `054c:03e2`.
5. Прошейте стоковый recovery `.dat` версией выше текущей через `pmca-console.py firmware`.

> **Внимание:** разборка корпуса и пайка SWD несут риск КЗ и повреждения шлейфов; помните о конденсаторе вспышки.
