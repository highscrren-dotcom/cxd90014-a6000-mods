# SWD Recovery Configs & Wiring Guide (Sony ILCE-6000 / CXD90014)

OpenOCD configs and hardware wiring reference used to recover a bootlooped Sony ILCE-6000 (a6000, CXD90014) into the factory USB updater (`BootMode 3`, USB `054c:03e2`) **without manually writing to NAND**.

> **Warning:** Opening the camera and soldering SWD wires carries real risk of permanent hardware damage (short circuits, lifted 0402 pads, torn flex cables, and **high-voltage flash capacitor**!). Perform all disassembly and soldering with battery, SD card, and USB disconnected, wait for capacitors to discharge, and verify continuity/voltage with a multimeter before attaching the probe.

## 1. Mainboard Location & Unpopulated Pads (`SY-1028`, Side A)

Reference: Sony ILCE-6000 Level 3 Service Manual (p. 38 `CN4906` schematic, pp. 50–51 board layout) and `@nicolvus`'s hardware verification reports (see [Visual References & Credits](#5-visual-references--credits)).

| Signal | CXD90014 (`IC6000`) Ball | Series Footprint | `CN4906` Pad | Notes |
| :--- | :--- | :--- | :--- | :--- |
| `SWCLK` | `W25` | `R4911` (`XX`, unpopulated) | Pin `11` (`TCK(SWCLK)`) | Shared node with Darwin `TCK_DWN` on `CN4906` side |
| `SWDIO` | `W26` | `R4912` (`XX`, unpopulated) | Pin `12` (`TMS(SWDIO)`) | Shared node with Darwin `TMS_DWN` on `CN4906` side |
| `GND` | — | — | Pin `1`, `16`, `17`, `18` | Any board ground plane or micro-HDMI metal shell also works |

**Key hardware gotcha on retail boards:**
- `R4911`, `R4912`, and the `CN4906` connector are **not populated (`XX`)** — only bare footprints are present on `SY-1028` Side A.
- Soldering only to `CN4906` pins `11`/`12` will **not** connect to the BIONZ X CPU unless `0 Ω` (or `22 Ω`) jumpers/resistors are installed on `R4911`/`R4912`.
- **Recommended 3-wire hookup:** solder thin enamelled wire (`30–38 AWG`, length `<= 15 cm`, strain-relieved with Kapton tape) directly to the **BIONZ-side (lower) pad** of `R4911` (`SWCLK`) and `R4912` (`SWDIO`) — that is, the pad on each resistor footprint that does **not** show continuity to `CN4906` pin `11` / pin `12`.
- `nSRST` / `nTRST` are **not required** for the power-on-catch OpenOCD recovery scripts below.
- **Do NOT connect `VCC` / `3V3` / `5V`** from the Flipper Zero or probe. Power the camera from its own NP-FW50 battery or a current-limited `3.8–4.2 V` (`~1 A`) bench supply.

## 2. Pre-Connection Multimeter Checks & Logic Voltage

1. **Powered OFF (battery, card, and USB removed):**
   - Check resistance from `R4911` and `R4912` pads to `GND` and power rails (must be high impedance, no shorts).
   - Check continuity from `R4911` / `R4912` to `CN4906` pin `11` / pin `12` to confirm which pad of each footprint faces the BIONZ (`IC6000`) — solder to the opposite (BIONZ-side) pad.
   - Verify your chosen `GND` point has continuity to board ground.
2. **Powered ON (no probe connected yet!):**
   - Measure DC voltage from both BIONZ-side pads (`R4911`, `R4912`) to `GND`.
   - On ILCE-6000 (`SY-1028`), measured idle voltage is **`3.09 V`** (`D_3.15V_MSS` domain), which is compatible with `3.3 V` probes such as Flipper Zero and RP2040 `debugprobe`.
   - **Stop if you measure `1.8 V`** on another model or board revision — do **not** connect a `3.3 V` probe directly without a level shifter / VTref-aware debugger.

## 3. Flipper Zero (`dap_link.fap`) Wiring Table

Verified against [`flipperdevices/flipperzero-good-faps/dap_link`](https://github.com/flipperdevices/flipperzero-good-faps/tree/main/dap_link) (`dap_link.c`, `dap_scene_config.c`, `dap_scene_help.c`):

| SWD Signal | Flipper Zero (default: `Config → SWC SWD Pins = 2,3`) | Flipper Zero (alt: `10,12`) | Camera (`SY-1028`, Side A) |
| :--- | :--- | :--- | :--- |
| `SWCLK` | **Pin 2 (`A7` / `PA7`)** | Pin 10 (`SWC` / `PA14`) | `R4911` (BIONZ-side pad) |
| `SWDIO` | **Pin 3 (`A6` / `PA6`)** | Pin 12 (`SIO` / `PA13`) | `R4912` (BIONZ-side pad) |
| `GND` | **Pin 8, 11, or 18 (`GND`)** | Pin 8, 11, or 18 (`GND`) | `GND` (micro-HDMI shell, ground plane, or `CN4906` pin `1`/`16`) |
| `3V3` / `5V` | **DO NOT CONNECT** | **DO NOT CONNECT** | Do not power camera from Flipper |

Double-check your active pin selection on the Flipper Zero screen via `DAP Link → Help`.

## 4. Verified Recovery Procedure (`dap_link.fap` + OpenOCD)

Tested on hardware at `500 kHz` SWD speed (USB VID/PID `0x0483:0x5740`):

1. **Read-only probe check first** (confirm `SWD DPIDR 0x3ba02477` and `AP0`/`AP1`/`AP2` IDRs at `100 kHz` default):
   ```bash
   openocd -f tools/swd/swd_catch_flipper_ro.cfg
   ```
   While it prints `polling...`, power the camera **ON** and verify `SWD DPIDR 0x3ba02477` and `AP0`/`AP1` IDRs are reported cleanly before attempting recovery. Power the camera **OFF** afterward.
2. **Start the recovery script with the camera powered OFF:**
   ```bash
   openocd -f tools/swd/swd_force_updater_flipper.cfg
   ```
   Optional environment overrides:
   - `SWD_SPEED=500` (kHz, default `500` for Flipper, `1000` for generic CMSIS-DAP)
   - `LOGF=./swd_updater_flipper.log`
3. When OpenOCD prints `camera off; turn power switch ON now...`, turn the camera power switch **ON**.
4. The script halts Cortex-A5 (`dbgbase 0x80110000`, AP 1) and sets chained breakpoints inside `Loader3`:
   - `0xc01f15c0`: forces `r0 = 0` on the `\updater\mode` check
   - `0xc01f1e16`: confirms `BootMode 3` is selected
   - `0xc01f1378`: confirms factory updater entry reached, then resumes cleanly
5. The camera enumerates as **`054c:03e2`**. Flash a stock recovery `.dat` built above your current firmware version via `pmca-console.py firmware -f <recovery.dat>`.

## 5. Visual References & Credits

No close-up board photos from this recovery remained after reassembly. For annotated PCB photos, schematic excerpts, and sister-model comparisons, credit and thanks to the upstream researchers:

- **`@nicolvus` — English A6000 SWD recovery guide with annotated `SY-1028` board, schematic, and soldered `R4911`/`R4912` photos:**
  https://github.com/nicolvus/a6000-fw-decomp/blob/main/wiki/en-15-SWD-recovery-experimental.md
- **`@nicolvus` — Complete `CN4906` & `CN4001` pinout (`R4911`/`R4912` + Darwin bus mapping):**
  https://github.com/nicolvus/a6000-fw-decomp/blob/main/docs/capture/e26-r29-pinout-cn4001-cn4906-completo.md
- **`@nicolvus` — Physical SWD procedure and measured `3.09 V` readings (Spanish):**
  - https://github.com/nicolvus/a6000-fw-decomp/blob/main/docs/capture/e26-r46-procedimiento-fisico-swd.md
  - https://github.com/nicolvus/a6000-fw-decomp/blob/main/docs/capture/e26-r47-primer-contacto-swd-lectura-ram.md
- **`@PrintStructor` — CXD90014 SWD recovery notes and photos on sister bodies (`α7R II`, `a5000`, `α7 II`):**
  https://github.com/PrintStructor/sony-cxd90014-swd-recovery
- **Flipper Zero `dap_link` source (pin definitions & config menu):**
  https://github.com/flipperdevices/flipperzero-good-faps/tree/main/dap_link

## Files

- `swd_force_updater_flipper.cfg` — hardware-verified recovery script for Flipper Zero (`0x0483:0x5740`, default `500 kHz`).
- `swd_catch_flipper_ro.cfg` — strictly read-only SWD probe script (dumps `DPIDR`, AP IDR, registers, `Loader3` memory, and RAM log at `0xc006001c`).
- `swd_force_updater.cfg` — generic CMSIS-DAP variant (`1000 kHz`).

---

## Краткая инструкция (RU)

Конфиги OpenOCD и схема подключения Flipper Zero (`dap_link.fap`) для вывода Sony ILCE-6000 (CXD90014, плата `SY-1028`, Side A) из bootloop в штатный USB-апдейтер (`BootMode 3`, `054c:03e2`) **без ручной записи в NAND**.

- **Точки на плате (`SY-1028`, Side A):** `R4911`, `R4912` и разъём `CN4906` **не распаяны (`XX`)**. Паяйте тонкий эмалированный провод (`30–38 AWG`, `<= 15 см`) на **нижний пятак (сторона BIONZ)** у `R4911` (`SWCLK`, шар `W25`) и `R4912` (`SWDIO`, шар `W26`) — тот, который **не звонится** на `CN4906` pin `11`/`12` — либо сначала запаяйте перемычки `0 Ω` (`22 Ω`). `GND` — экран micro-HDMI, полигон массы или `CN4906` pin `1`/`16`. `nSRST`/`nTRST` не нужны. **`3V3`/`5V` от Flipper НЕ подключать!**
- **Проверка мультиметром:** без питания — нет КЗ; при включённой камере без программатора — на `R4911`/`R4912` должно быть **`~3.09 V`** (`D_3.15V_MSS`). Если `1.8 V` — `3.3 V` программатор напрямую не подключать.
- **Пины Flipper Zero (`dap_link.fap`, по умолчанию `Config → SWC SWD Pins = 2,3`; сверьте в `Help`):**
  - `SWCLK` → **Pin 2 (`A7` / `PA7`)** *(альтернатива `10,12`: Pin 10 `SWC`)*
  - `SWDIO` → **Pin 3 (`A6` / `PA6`)** *(альтернатива `10,12`: Pin 12 `SIO`)*
  - `GND` → **Pin 8, 11 или 18 (`GND`)**
- **Запуск:**
  1. Сначала read-only проверка `openocd -f tools/swd/swd_catch_flipper_ro.cfg` (убедиться в `DPIDR 0x3ba02477`).
  2. При выключенной камере: `openocd -f tools/swd/swd_force_updater_flipper.cfg` (`500 kHz`).
  3. По сообщению `camera off; turn power switch ON now...` включите питание тушки (`0xc01f15c0` → `r0 = 0` → `BootMode 3` → `054c:03e2`).
  4. Прошейте стоковый recovery `.dat` версией выше текущей через `pmca-console.py firmware`.
- **Фото платы и схемы:** подробный иллюстрированный гайд `@nicolvus` — https://github.com/nicolvus/a6000-fw-decomp/blob/main/wiki/en-15-SWD-recovery-experimental.md, родственные CXD90014 (`@PrintStructor`) — https://github.com/PrintStructor/sony-cxd90014-swd-recovery.

> **Внимание:** разборка корпуса и пайка на площадки 0402 несут риск КЗ, отрыва дорожек и повреждения шлейфов; помните о высоковольтном конденсаторе вспышки.
