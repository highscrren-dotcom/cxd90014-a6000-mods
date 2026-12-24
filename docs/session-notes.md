# Сессия: Soviet Lens → прошивка ILCE-6000

## CURRENT STATE & NEXT STEP

`Сборка 3.32 / откат 3.33 прошла двойной аудит Carbon — вердикт GO (2026-12-24; камера на 3.30, агентом НЕ прошивалась):`

- **Итоги полевого теста `3.30` + 4 фото с экрана камеры:**
  1. `PANORAMA → A` и компактный пилл **работают** (`Helios-44-2 - 1/160` на фото 3), но `300 px` в `(8, 392)` (`x=8..308`) слегка цепляет левый край шкалы `DISP = Graphic Display` (`x ≈ 280`).
  2. Верхнее колесо **работает** (`F16` на фото, оранжевая подсветка и обновление числа).
  3. **`Fn` открывал меню только пока кнопка зажата и сразу гас при отпускании:** доказано по `viewUnified2.so:0x181FB8` (`filterEventFunc`) — перед каждым входом (кроме `0x150700C0`) он вбрасывает служебное событие `0x150701A0` (а для 15 ID также `0x15070010`), которое в `libsoviet.c:928-947` попадало в `EV_PREFIX_DIAL` fallback → `close_menu_discard_draft`.
  4. **По 4 фото выявлены 2 дефекта вёрстки меню `Fn`:** (а) тёмная подложка `GEN_Icon` (`0x0205C36E`, `image_cmn_169.uxc @ 0x7F90`, родной размер `640×60`) закрывала только 1-ю строку, потому что `GEN_Icon::C1` (`libObj.so:0xEF0A6`) сбрасывает `[+0x201/+0x202] = 0`; (б) меню с `y = 180` строкой 5 наезжало на `Graphic Display` (`y ≈ 355..430`).
  5. **Тормоза в `Movie → M` (стрим):** патч там выключен (`g_soviet_active = 0`, 100% сток); в OBS (`конфиге сцены OBS`) у `Камера` (`/dev/video0`, `YUYV`) стоит `"framerate": -1` → `/dev/video0` висит на `30 fps` при сцене OBS `60 fps`, плюс проверить выдержку в `Movie → M` (`1/60` или `1/100` при 60p / `1/50` PAL, `ISO AUTO`, `Auto Slow Shut. = Off`, HDMI `1080p 60p/50p`).
- **Вердикт по `3.32`:** **`GO`** — независимый двойной бинарный аудит (Layer-1 ARM/ABI и Layer-2 ELF/TPZL/UXC) подтвердил **`0 CRITICAL / 0 HIGH / 0 MEDIUM`** (`LOW-1`: старый docstring `build_patched_firmware.py`; `LOW-1/2` по `ViewTriDial`/`fval_update_fn` перенесены из `3.30`).
- **Что исправлено в `3.32` (`SOVIET_API_VERSION = 0x00033001u`, `viewUnified2.so.patched` побайтово прежний):**
  1. **Fix A (`src/soviet/libsoviet.c`):** неизвестные `0x1507xxxx` (`0x150701A0`, `0x15070010`, кольцо `0x150701DA/DB`) возвращают `0` **без** `close_menu_discard_draft`. По `cullEventFunc` (`0x1810FC`) + `filterEventFunc` (`0x181FB8`) доказано `0` синтетических `0x1501xxxx`; пропуск `0x150701A0` в `ViewRootSelector` — лишь `ActionApoCancel`.
  2. **Fix B (`GEN_Icon::setScalingFlag(1)` + меню вверх):** вызов `_ZN8GEN_Icon14setScalingFlagEb` (`libObj.so:0xEED06`, одноразовый `dlsym` с фоллбэком `/usr/lib/libObj.so`, NULL-защита) включает однотайловое масштабирование `0x0205C36E` (`bit 27 == 0`, без 9-slice) на всю карточку **`(0, 100)` `640×196`** (label `(8, 10)` `624×180`, `lineGap = 32`, `y = 100..296`, запас `+30 px` сверху и `+59 px` до `Graphic Display`).
  3. **Fix C (динамический неперекрывающийся HUD-пилл):** `"%s 1/%u%s%s"` (`" .71"` / `" BW"`, `12..24` ASCII-символа, BOM `\xEF\xBB\xBF`) в **`(4, 392)`** (label `(6, 4)`, высота `36/28`), 4 статических float32-бакета (`<=15`: `192/180`, `<=18`: `224/212`, `<=21`: `252/240`, `>21`: `276/264`; правый край **`<= 280 px`**). `0 px` клипа на `64/64` состояниях во всех `5` `.ltt` шрифтах (включая `UniversOTS-SJ_wIcon.ltt` с `2px` обводкой, макс. `258 <= 264 px`).
- **Паспорт релизов `3.31` / `3.32` / `3.33`:**
  - `build/libsoviet.so` (`18 084` Б): `0b663e3f8e6da0af9ebfc3ea08aee7a466a389a885fb9ee7015b85b4cf2507db` (единственный экспорт `soviet_init` `0x1319`, `0` undef, `0` `udiv`/`sdiv`, `0` VFP/NEON, `./build/test_soviet` = `PASS`).
  - `viewUnified2.so.patched` (`4 953 524` Б): `763dbcec516dfd7e36aef47814632da548289c0cfbb17ccb28e38fd9209d7db8` (100% байт-в-байт идентичен `3.30`).
  - `build/nflasha15.repack` (`84 057 088` Б = `0x05029C00`, CRC32 `884eeebf`): `17` пересжатых страниц ext2 (`18` отличающихся данных вместе с хвостовой стр. `2372`, `1 379` TOC diff, `5` size diff), макс. `60 416` Б (`118/129` секторов; макс. по всем `2 373` стр. `129/129`), `e2fsck -fn` = `0`, `nflasha5[0:512] == 0` (`d4d66bdd`), `15/15` `PROTECTED` без изменений.
  - `release/Firmware_ILCE6000_stock_recovery_3.31.dat` (`212 988 056` Б): `420a7826296cc9ccdbbdc09efff487cd52d7a8c58749cc06067ab5af3d8d4a1d`
  - `release/Firmware_ILCE6000_patched_3.32.dat` (`213 002 392` Б): `e8cf2f8411f13355d7d3c55ef1655406052b3739b0f99cd3308c6ebceb92b19a`
  - `release/Firmware_ILCE6000_stock_recovery_3.33.dat` (`212 988 056` Б): `a23e6b8709007bffdd466d3ac8c690e6758461f89e57ae386e10f540575217c6`
- **Следующий шаг (вручную оператором):** с установленной `3.30` прошить **`release/Firmware_ILCE6000_patched_3.32.dat`** (запасной стоковый откат на будущее — `3.33.dat`). Проверить: короткое нажатие `Fn` держит меню открытым, тёмный фон на все 5 строк, нет пересечения со шкалой `Graphic Display`, навигация/сохранение (`CENTER`), `AEL` (`.71`), `C2 / корзина` (`BW`), `C1` (лупа), и частоту `60 fps` в OBS + выдержку в `Movie → M`.

`Предыдущая сборка 3.30 / откат 3.31 прошла двойной аудит Carbon — вердикт GO (2026-12-24; камера на 3.28, агентом НЕ прошивалась):`

- **Вердикт:** **`GO`** — независимый двойной бинарный аудит подтвердил **`0 CRITICAL / 0 HIGH / 0 MEDIUM`** (по `2 LOW` неблокирующих замечания).
- **Что исправлено в `3.30` (`SOVIET_API_VERSION = 0x00033001u`, `13` хуков):**
  1. **Кнопки и диски (`hook_func_event @ 0x182400` + `hook_stlrec_entry @ 0x12E730`, `0x147FD8` возвращён в 100% сток):** `0x147FD8` (`ViewStlrec::ProductAction`) получал внутренние HSM-действия `0..0x2AA`, а не `ScalarInput`. Новый хук `getFuncEvent(raw_event, mode)` (`0x182400`, возврат `0x11012004u = EVENT_NONE` без аллокаций в `libObj.so:0x7F247E`) работает строго при `g_soviet_active && g_active_stlrec != 0 && mode == 4` (`ViewMenu`/`ViewFnMenu` = `0x17`, `ViewSinglePb`/AutoReview = `0x15`, `ViewFocusMagnification` `C1` = `0x18`). Подавляет `press` (`+0x2`), `repeat` (`+0x4`), `long-press` (`+0xC`) и `release` (`+0x1`) поглощённых кнопок через `g_consumed_keys_mask`; `C1`, `S1_1`/`S1_2`/`S2`, `MENU`, `PLAY` всегда проходят в сток.
  2. **Верхнее колесо диафрагмы (`hook_aperture_shift @ 0x244E60`, `0x1AA9B6`/`0x1AA9F8` возвращены в 100% сток):** старые точки принадлежали `CmnViewRemoteUtil` (Remote PC). Реальное колесо в режиме `A` подсвечивает `ACT_IconIris` оранжевым (`0x14B3B8(layout, 1)`, автономный таймер `10 000 мс`) и вызывает `0x244E60(int step)` (`@M00B` cmd `0x2D` param `0x1A7`: `step > 0` закрывает `F2.0 -> F2.8...`, `step < 0` открывает). Хук обновляет `ACT_IconIris` и HUD без отправки `0x2D`, сохраняя оранжевую подсветку.
  3. **Компактный HUD-пилл (`300×36` в `(8, 392)`, `GEN_Label` `(8, 4)` `290×28`, шрифт `0x0207A00E` `28×21 px`):** не перекрывает постоянные иконки/гистограмму/нижнюю шкалу ни на LCD (`LEFTFN y<=390`, футер `y>=433`), ни в EVF (`EVF_LEFTFN y<=390`, футер `y>=455`). Формат `"\xEF\xBB\xBF%s - 1/%u%s%s"` (`<= 28` ASCII-символов во всех `64` комбинациях, условные `" 0.71x"` и `" BW"`, без дубля `F`, `STD` и `Fn:Lens`; `-` безопасен во всех шрифтах `fontlist.dat`, в отличие от отсутствующего в `HeiseiKakuGothW5-SJ` `U+00B7`).
- **Неблокирующие `LOW`-замечания аудита (фиксация на будущее):**
  - `asm LOW-1`: `ViewTriDial` (`@V08A`, `viewUnified7.so:0x1EF99`) — единственный другой класс с `mode == 4`, недостижим на ILCE-6000 (`BKID 0x01070C75 = 1`, `PID 0x179` скрыт при `cam_type=0`, плюс `ProductExit` сбрасывает `g_active_stlrec`).
  - `asm LOW-2`: неиспользуемое поле `SovietHostApi.fval_update_fn = 0x2D66ED` указывает на перехваченный `ACT_IconIris::update` (`0` вызовов в `src/soviet/*`, не вызывать внутри `on_fval`).
  - `lib LOW-1`: в `UniversOTS-SJ_wIcon.ltt` с `2px` обводкой `2/64` состояния (`Helios-44-2 - 1/100 0.71x BW` = `293 px`, `Jupiter-37A - 1/250 0.71x BW` = `294 px`) выходят за `290 px` на `3–4 px` (штатный клип справа в `libObj.so`, без переносов/падений; при желании позже расширить пилл до `308`/`296`).
  - `lib LOW-2`: временная шкала `EVF_MFDISTANCEGUIDE_LR` (`0x0209c0cc`, `(0,417) 104×32`) активна только на электронных объективах focus-by-wire (не на советских мануальных).
- **Паспорт релизов `3.29` / `3.30` / `3.31` (полные доказательства — в `docs/firmware-patch-spec.md`):**
  - `build/libsoviet.so` (`17 604` Б): `4f428fcd8655a2ec6881ce222d5d60c9ec31c9afa82edb9470cce0d74ff8765c` (единственный экспорт `soviet_init` `0x12bd`, `0` undef, `0` `udiv`/`sdiv`, `0` VFP/NEON).
  - `viewUnified2.so.patched` (`4 953 524` Б): `763dbcec516dfd7e36aef47814632da548289c0cfbb17ccb28e38fd9209d7db8` (пещера `866` Б `0x39634C..0x3966AE`, запас `353` Б до `0x39680F`, `13` хуков, `26` `host_offsets`, `27` `nop.w`, `3` `dmb sy`, `0` `udiv`/`sdiv`, сток на `0x147FD4`/`0x147FD8`/`0x1AA9B6`/`0x1AA9F8`/`0x2BE428`/`0x2C327A`).
  - `build/nflasha15.repack`: `84 057 088` Б (`0x05029C00`), CRC32 `8c380fc8`, `17` пересжатых страниц ext2 (`18` отличающихся записей TOC вместе с хвостовой стр. `2372`, добитой `287` нулями до `8 192` Б), макс. изменённый поток `60 416` Б (`118/129` секторов; макс. по всем `2 373` стр. `129/129`), `e2fsck -fn` = `0`, `nflasha5[0:512] == 0` (`d4d66bdd`), все `15` `PROTECTED` без изменений.
  - `release/Firmware_ILCE6000_stock_recovery_3.29.dat` (`212 988 056` Б): `91950e5c1c42fd94b56b9586b090a5ee8a1e6ea0cc5cadef8b90a9b30416b6d8`
  - `release/Firmware_ILCE6000_patched_3.30.dat` (`213 002 392` Б): `e44d0249169885184365f8fc8ddd8b4eef72fa4cd925fd4879214e970946cc16`
  - `release/Firmware_ILCE6000_stock_recovery_3.31.dat` (`212 988 056` Б): `420a7826296cc9ccdbbdc09efff487cd52d7a8c58749cc06067ab5af3d8d4a1d`
- **Следующий шаг (вручную оператором):** с установленной `3.28` сразу прошить **`release/Firmware_ILCE6000_patched_3.30.dat`** (запасной стоковый откат на будущее — `3.31.dat`). Проверить `Fn`-меню, верхнее колесо диафрагмы с оранжевой подсветкой и её автогашением (~`10 с`), `AEL` (`0.71x`), `Trash/C2` (`BW`), лупу `C1` + возврат в `PANORAMA`, компактный HUD на LCD и в EVF, а также 100% стоковый стрим `Movie → M` + `SELP1650`.

`Предыдущая сборка 3.28 (2026-12-24):`

- **Вердикт:** **`GO`** — независимый двойной бинарный аудит подтвердил `0 CRITICAL / 0 HIGH / 0 MEDIUM / 0 LOW` после 3 раундов исправлений.
- **На камере всё ещё установлена `3.26` (`21955c10...`), SWD-хвосты не отпаяны.** Автопрошивка запрещена — прошивает оператор вручную.
- **Паспорт релизов `3.27` / `3.28` / `3.29` (детали и адреса — в `docs/firmware-patch-spec.md`):**
  - `build/libsoviet.so` (`16 248` Б): `d3d68db3ce232fe0d7dd0e0e6fd186b15bab233816d68d89bc8f8cc3480c70d2` (единственный экспорт `soviet_init` `0x12c9`, `0` undef, `0` `udiv`/`sdiv`, `0` VFP/NEON).
  - `viewUnified2.so.patched` (`4 953 524` Б): `ad5ef7e6665e53eea5db002e78cac8de67b34d1daaff897dd9b800272b0771ee` (пещера `870` Б `0x39634C..0x3966B2`, запас `349` Б до `0x39680F`, `13` хуков, `26` `host_offsets`, `27` `nop.w`, `dmb sy`, `0` `udiv`/`sdiv`, `0x4CAFE0..0x4CAFEB`).
  - `build/nflasha15.repack`: `84 056 064` Б (`0x05029800`), CRC32 `4aa454a0`, `16` изменённых страниц `TPZL`, макс. `118/129` секторов (`60 416` Б), `e2fsck -fn` = `0`, `nflasha5[0:512] == 0` (`d4d66bdd`).
  - `release/Firmware_ILCE6000_stock_recovery_3.27.dat`: `881e56959bca8a855465492a652363e6dcbe9321355300ec6ffaf94673a9bca0`
  - `release/Firmware_ILCE6000_patched_3.28.dat`: `0c38138b1ef53358998f32b123c1c6f2d0751215f7c017d593fb89440cb5e0f1`
  - `release/Firmware_ILCE6000_stock_recovery_3.29.dat`: `91950e5c1c42fd94b56b9586b090a5ee8a1e6ea0cc5cadef8b90a9b30416b6d8`
- **Что именно поймал и вылечил независимый аудит (ключевые исправления):**
  1. `WID_PAS_FOOTER_GUIDE` (`0x7C45BD85`) отсутствует в Live View → заменён на собственный `PAS_FooterGuide` (`0x1EBFB4 | 1` / `0x2F51C0 | 1` + `free`), привязанный к `WID_ROOT_LAYER = 0x984516C0` (работает и на LCD, и на EVF, и в `INFO_OFF`).
  2. `ACT_LabelFVal` (`0x2BE428`/`0x2C327A`) оказался Playback-only → перенесён на **`ACT_IconIris`** (`0x2D66EC`/`0x2BBE1E`, `fval_style_fn = 0x2D6655`), проверка `+0x6BC` снята (там timer ID), Playback-EXIF не тронут.
  3. `hook_stlrec_dial` перенесён с EVF-only `0x139654` на общий диспетчер `0x139744`, добавлены `ViewStlrec::ProductExit` (`0x12E890`) и `ProductTerminate` (`0x147BBC`).
  4. `hook_dial` больше не перезаписывает кэш `[r4, #0x714]`; добавлены `dmb sy` и 27-й `nop.w` (`0x17036E`); выровнены имена `wheel_close`/`wheel_open`.
  5. `SovietSavedState` v2 (`120` Б) хранит `stock_snapshot` (переживает холодный старт в `PANORAMA`), отфильтровывает `isGrayedOut` (`0x4EF9A`) и sentinel-значения, изолирует `MR` при выходе; `g_menu_draft` применяет правки только по `KEY_CENTER`; шрифт `0x0207A00E` + `lineGap=32` вписывают 5 строк без обрезки; путь отката изменён на `/mnt/soviet_state.bin`.
- **Следующий шаг (вручную оператором):** прошить `3.27.dat` (подготовительный сток) → `3.28.dat`, откат `3.29.dat`. Сначала проверить стрим `Movie → M` + `SELP1650` + Clean HDMI (`MS2130`), затем `PANORAMA` на LCD и EVF (HUD, `Fn`-меню, отмена черновика, колесо диафрагмы, `C1`, `C2`, `AEL 0.71x`, `PANORAMA → Movie/MR`, холодный старт в `PANORAMA`).

`Полевой тест 3.26 и разбор причин (2026-12-23):`

- **Прошивка `3.26` успешно прошита и штатно загрузилась на камере:** `release/Firmware_ILCE6000_patched_3.26.dat` (SHA-256 `21955c10bbe1d6f7bac50a1de6f3eb09fc928c23a658e44bebf73cb7ebf629dd`), SWD-хвосты не отпаяны. Исправления LDEC `16×4K`, `WBI1` (`nflasha5[0:512] == 0`) и сборки под Cortex-A5 без `udiv` подтверждены на реальном железе.
- **Симптом оператора:** в режиме `A` камера вела себя как сток; при удержании затвора снимки шли серией с задержкой (вероятно `Drive Mode = Continuous Shooting` и длинная автовыдержка без сработавшего пола выдержки; требуется проверка настройки Drive Mode на тушке).
- **Три доказанные причины, почему `3.26` выглядела как сток:**
  1. **`getExposureModeActVal()` (`0x1C0EB4`, `@M00B` param `0x12C`) для режима `A` возвращает `2`, а `4` — это `M` (Manual):** доказано по таблице переходов `CmnViewBigModelUtil::setInitForRec` (`viewUnified2.so` `0x1A2860`): `dial=3(P) -> 1` (`0x1A2E5A`), `dial=5(A) -> 2` (`0x1A31EA`), `dial=4(S) -> 3` (`0x1A3024`), `dial=6(M) -> 4` (`0x1A33B4`), `dial=8(PANORAMA) -> 5` (`0x1A3E56`). В `3.26` все хуки проверяли `cmp r0, #4`, поэтому в режиме `A` (`2`) патч не активировался ни разу.
  2. **`ACT_LabelFVal` (`0x2BE428`) и «мёртвый замок» `overlay`:** на стандартном экране (`Display All Info`) `F--` рисует `ACT_LabelFVal` (`0x2BE428`), читающий `@M0E9` (`0xD21`/`0xD09`) в обход `WrapperAperture::getAperture` (`0x1B2B60`). Все 5 вызовов `0x1B2B60` (PLT `0xE5A3C`) — только `wheel_open`/`wheel_close` (`0x1AA9AE`/`0x1AA9F0`), `Fn` (`0x19B3FE`/`0x19B470`) и Remote PC (`0x1AF3A4`). Без вызова `hook_getAp` флаг `overlay` (`[0x4CAFE8]`) равен `0` и блокирует `hook_key`, а `ACT_LabelFVal` показывает `F--` всегда.
  3. **`setShutterSpeedLowLimit` через `dlopen("libScalarDaemon.so")` (`0xE4506`) — холостой вызов:** `SystemEventIssuerCommon::issueEvent` (`0xE5E9C`) проверяет глобальный указатель callback доставки (`0xE5F06: ldr r1, [r3]; cbz r1, 0xE5F40`), который инициализируется только в `libIMDB.so` (`ScalarDaemon_Init`), а не в `im.elf`/`libObj.so`/`viewUnified2.so`. В `libObj.so` `ModelCamera` есть нативный обработчик `0x4DE35C` (`pvt_SetParamShutterSpeedLowLimit`, param `0x39F` → `MWF::ObjMsg 0x9920`), но поддержка `0x9920` внутри `av-cam.bin` (`nflasha3`) — `UNVERIFIED` (строк `LowLimit` в `av-cam.bin` нет; проверить перед `3.28`).
- **Архитектура выделенного режима советских линз на колесе (`PANORAMA`, `dial == 8`):**
  - `CmnViewBigModelUtil::getRecViewFromDial()` (`0x19F004`) — единая точка чтения физического диска для `viewUnified2.so` (`46` вызовов) и ещё `8` библиотек (`viewUnified4.so`, `viewUnified6.so`, `viewUnified7.so`, `viewUnified8.so`, `cmn_view_processDataMgr.so`, `cmnviewMRUtil.so`, `recUtil.so`, `wrapperSettingUtil.so`).
  - `CmnViewBigModelUtil::setInitForRec` (`0x1A2504`) сама шлёт режим экспозиции `0x12A` в `model/CAMERA` (`@M00B` → `av-cam.bin`).
  - Перехват `getRecViewFromDial()` (`dial == 8 -> вернуть 5 (A)` и выставить флаг `soviet_mode = 1` в `0x4CAFE8`, на остальных позициях `soviet_mode = 0`) позволяет запускать на позиции `PANORAMA` настоящий режим `A` с **полноценным RAW и Auto-ISO** без правки `nflasha3`/`av-cam.bin`, при 100% стоковом поведении `P/A/S/M/Movie/MR` (изоляция для стримов и `SELP1650`).
  - Открытые `UNVERIFIED`-точки перед `3.28`: поведение `av-cam.bin` (`0x789E65` `getInitScnMode_Pj1`) при холодном старте сразу с диском в `PANORAMA`, реакция UI на прямой переход между режимами (`A ↔ PANORAMA`), реальная поддержка `0x9920` (`PARAMID_SHUT_LOW_LIMIT`) в `av-cam.bin`. Код патча и образы `.dat` до согласования дизайна `3.28` не меняются.
- **Дополнительно подтверждено при разборе возможностей `3.21` (2026-12-23):**
  - В `nflasha15_unpacked` (`dumpe2fs -h`) свободно **`7 164` блока** (`Block size: 1024`, ~`7.0 МБ`) и **`151 094` инодов**, ФС `clean` — достаточно для отдельной C-библиотеки `/usr/lib/libsoviet.so` вместо тесной ассемблерной пещеры (`6` Б остатка).
  - Нативные сеттеры преднастроек в `cmn_view_processDataMgr.so`: `PeakingLevel` (`0x6E3D8`), `PeakingColor` (`0x6E1A4`), `Zebra` (`0x74EE4`), `CreativeStyle` (`0x59A40`), `IsoSensitivity` (`0x68598`), `MeteringMode` (`0x69B48`), `DroHdr` (`0x5FF7C`), `DriveMode` (`0x5E7D8`); в `libObj.so` — `PARAMID_LENS_ASCII_NAME` (`0xE4E298`) и `MSGID_SET_MANUAL_LENS_CORRECTION_CMD (relay)` (`0xCED23F`), а для `MSGID_SET_SHUT_SPEED_LOW_LIMIT_CMD` строки `(relay)` нет. Полный разбор слабых мест a6000 и проект профилей-заготовок — `docs/a6000-analysis-and-soviet-mode-design.md`.

`Сборка 2026-12-23 (3.26 = ГОТОВО К ПОЛЕВОМУ ТЕСТУ / GO ПОСЛЕ АУДИТА; камера НЕ прошивалась):`

- **Оба критических блокера `3.24` устранены; `release/Firmware_ILCE6000_patched_3.24.dat` удалён:**
  1. `tools/repack_lzpt.py`: переход на аппаратный формат LDEC **`16 × 4 096` Б** с `0x0F`-fallback (`4 100` Б), лимит `129` секторов (`66 048` Б), строгая проверка всех `2 373 × 16` подпотоков и нулевого хвоста в `unpack_tpzl`.
  2. `tools/viewunified2_hooks.S` / `tools/viewunified2_hooks.ld` / `tools/patch_viewunified2.py`: удалён `.arch_extension idiv`, переключено на `-mcpu=cortex-a5`, `udiv` в `denom` заменён на `bl 0x38E7D0` (`__aeabi_uidiv`), `fval` переведён на таблицу округлённых значений `reduced_stops` (`110, 120, 140, 200, 250, 280, 400, 570, 780, 1100, 1600`) без деления (фикс `F1.9`/`F2.4`/`F3.9`/`F1.0`/`F15`). В `verify_image()` добавлен запрет `udiv`/`sdiv` (`--mattr=+hwdiv`).
  3. **Стримы и эргономика:** `hook_key` (`0x396728`) гейтирован по `overlay == 1 && mode_fn() == 4` с восстановлением `r0, r1, r3 = 0x2aa` перед `cont_disp`; `hook_getAp` (`0x39664c`) сбрасывает и `overlay` (`+8`), и `floor_sent` (`+9`) через `strh r1, [r0, #8]` при переходе на чипованный объектив или вне режима `A`; в `step_ap` (`0x396594`) исправлена инверсия направления колеса (`beq 1f`).
- **Подтверждённое стрим-оборудование (2026-12-23):** USB-захват `MACROSILICON USB3 .0 Video` (`345f:2130`, MS2130, `/dev/video0`, несжатый `YUYV 4:2:2 1080p60/50/30`), микрофон/микшер `fifine SC3` (`3142:0c33`), родной объектив `SELP1650`, оптимальный режим стрима — **`Movie` → `M`** (16:9 1080p Clean HDMI, `AF-C` + Face Detect, `SteadyShot Off`, OBS `Rec. 709` / `Partial`).
- **Паспорт сборки `3.26` (независимая сквозная распаковка в память прошла все проверки):**
  - `viewUnified2.so.patched`: `4 953 524` Б, SHA-256 `06fef18f6cafe1d9a070678106315c41bf4136dfae5acb9fa8b7b8e8e0af463b`, пещера `0x39637c..0x396809` (`1 165` Б, остаток `6` Б до `0x39680F`), `0` `udiv`/`sdiv`.
  - `build/nflasha15.repack`: `84 044 800` Б (`0x05026c00`), CRC32 `c173fac4`; пересжаты только `7` страниц (`1083: 79s`, `1085: 89s`, `1088: 92s`, `1089: 90s`, `1090: 87s`, `1108: 99s`, `1120: 39s` — все `16 × 0xF0`), скопированы `2 366` заводских потоков.
  - `nflasha5` внутри `3.26`: `0x02855780` Б, CRC32 `d4d66bdd`, `[0:512] == 0`.
  - `release/Firmware_ILCE6000_stock_recovery_3.23.dat` (сейчас на камере): `5f10890110bd9bf760a33288e5facfcee4b41a79fe35192c3f5ce83196c0ceaf`.
  - `release/Firmware_ILCE6000_stock_recovery_3.25.dat`: `efb7a989accfe641db25bb74946c3bc1b7a18d611198ec7a76d8a4d7874dc99b`.
  - `release/Firmware_ILCE6000_patched_3.26.dat`: `21955c10bbe1d6f7bac50a1de6f3eb09fc928c23a658e44bebf73cb7ebf629dd`.
  - `release/Firmware_ILCE6000_stock_recovery_3.27.dat`: `881e56959bca8a855465492a652363e6dcbe9321355300ec6ffaf94673a9bca0`.
  - Исходный `firmware/FirmwareData_ILCE6000V321.dat` и все защищённые файлы не изменились (`29aef21ab9b5c2e98388974ac9749c2cbfb1815273b444e62f2e41398aa8892f`).

`Аудит 2026-12-23 (3.24 = СТРОГИЙ NO-GO, НЕ ПРОШИВАТЬ — УДАЛЁН ПОСЛЕ СБОРКИ 3.26):`

- **Состояние тушки (подтверждено 2026-12-23):** после неудачной прошивки `3.22` камера восстановлена через SWD (Flipper Zero `dap_link.fap`, `500 kHz`, `.tmp/swd/swd_force_updater_flipper.cfg`, подмена `r0 = 0` на `0xc01f15c0` → `BootMode 3` → `054c:03e2`) без ручной записи в NAND. Прошита стоковая `3.23` (`release/Firmware_ILCE6000_stock_recovery_3.23.dat`, SHA-256 `5f10890110bd9bf760a33288e5facfcee4b41a79fe35192c3f5ce83196c0ceaf`), тушка штатно грузится в Mass Storage (`054c:07c4`).
- **Аудит `release/Firmware_ILCE6000_patched_3.24.dat` (SHA-256 `1c37caebce6298ffc56364eea01fb5d47c55c728608f930f754debf73a081af0`) — СТРОГИЙ `NO-GO`:**
  - **CRITICAL-1 (LDEC `1×64K` вместо `16×4K`):** `tools/repack_lzpt.py` (`splice_tpzl:310`) сжал 7 изменённых страниц `viewUnified2.so` (`1083, 1085, 1088, 1089, 1090, 1108, 1120`) как один монолитный 64 КБ поток `0xF0` без `0x0F`-fallback. Аппаратный декодер CXD90014 (`nand.ko` `muminlzp_request` `.text+0x1EA8: lsr r1, r0, #12` → `records = 16`, `ldec.ko` `boss_hw_ldec_set` `.text+0x0E40: str r6, [r4, #0x10]`) требует **ровно 16 независимых подпотоков по 4 096 байт** (как во всех `2 373` заводских записях `nflasha15`). Чтение любой из 7 страниц на железе даст `-EIO`.
  - **CRITICAL-2 (`SIGILL` на Cortex-A5 из-за `udiv`):** из-за `.arch_extension idiv` (`tools/viewunified2_hooks.S:4`) и `-mcpu=cortex-a15` (`tools/patch_viewunified2.py:250`) в пещере скомпилированы `0x3963E6: udiv r0, r0, r1` (`fval`) и `0x3964A0: udiv r0, r0, r2` (`denom`). CXD90014 — **ARM Cortex-A5** (`MIDR 0x410fc050`, `VFPv3-D16`, `Tag_DIV_use: Not Permitted`, `elf_hwcap 0x8097` без `IDIVA`/`IDIVT`), в `vmlinux.bin` (`do_undefinstr` `VMA 0x40038178`) нет эмуляции `udiv`. Первый вход в режим A без чипа или нажатие `0x210`/`0x211`/`0x214` мгновенно убьёт `im.elf` сигналом `SIGILL`.
  - **HIGH (стримы и чипованные линзы):** `hook_key` (`0x39674E`) перехватывает `0x210`/`0x211`, `0x214` (AEL) и `0x26E` (C1) **безусловно** (без проверки `overlay == 1 && mode_fn() == 4`), что на стриме и с родным AF-объективом ломает C1 (уводит поток в Ч/Б!), AEL и задирает `setShutterSpeedLowLimit` в `ScalarDaemon`.
  - **MEDIUM:** (1) `floor_sent` (`state[+9]`) не сбрасывается при смене мануального стекла на чипованный AF; (2) направление `wheel_open`/`wheel_close` (`0x1AA9B6`/`0x1AA9F8`) инвертировано (`WrapperAperture::setAperture` `0x1B2D52`: `dir=1` шлёт `+1` закрытие, `dir=0` шлёт `-1` открытие); (3) `ACT_LabelFVal` (`0x2C32C0` → `0x2BE428`) читает `@M0E9`, а не `WrapperAperture::getAperture`, поэтому F-число в `3.24` видно на `PAS_CtrlEvScale` и в `viewUnified4.so`, но не в нижней строке `ACT_LabelFVal`; (4) `fval` при `0.71x` усекается в `setApertureValue` (`0x2E6424`) в `F1.9`/`F2.4`/`F3.9`/`F1.0`/`F15`.
  - **Что подтверждено БЕЗОПАСНЫМ:** обнуление `[0:512]` `nflasha5` (`WBI1`) побайтово повторяет штатный `ud_wbi_drop.elf` (`0x8890..0x88A4`) и обязательно (т.к. `0700_part_image` идёт после `us_mkfs.sh`), корректно переводит на `LDR_BOOT_MODE_COLD`; `+287` нулей хвоста стр. 2372, `part_image.sum`, `ustar`-заголовки, неизменность защищённых файлов, `la_state` `0x4CAFE0..0x4CB000` (подтверждено по glibc `ld-2.11.2.so` `_dl_map_object_from_fd` — но `0x4CB000` жёсткая граница!), 26 `nop.w`, ABI/8-байтный стек, `RTLD_NOW = 2` в `libdl-2.11.2.so`, отсутствие утечек в многочасовом Live View, независимость Clean HDMI (`CmnViewNoHdmi::ActionOsdOff`), сохранность `/dev/nflasha17` (`OpenMemories: Tweak`, `SovietLensApp`) при `USER`-апдейте.
- **Новое требование оператора (2026-12-23):** камера используется как **основная камера для стримов** — режим стрима (Clean HDMI, прозрачность при AF/Movie/M, многочасовая стабильность, сохранность настроек и Tweak) обязателен к отладке; дорожная карта OSD и стриминга вынесена в `docs/osd-ux-roadmap.md`.

`Этап 4 (Сборка): CLOSED. Пайплайн сборки .dat завершён и верифицирован. fwtool.py pack штатных firmware.tar и updater.img совпал с оригиналом FirmwareData_ILCE6000V321.dat, SHA-256 29aef21ab9b5c2e98388974ac9749c2cbfb1815273b444e62f2e41398aa8892f. Модифицированный образ build/Firmware_ILCE6000_patched.dat, SHA-256 9033816349a61d9141d10e00df257ec6e3fd36461f8e27e431c0ee7eec8af016. Проект готов к прошивке.`

`Этап 5: Полевые испытания (Manual Hardware Test). OPEN. Первая заливка образа версии 3.21 отвергнута на `CMD_CHK_GUARD`: `Exception: Firmware update error: Invalid version`. Это `STAT_INVALID_VERSION` `0x142` в `vendor/sony-pmca-re/pmca/usb/sony.py`. До `CMD_WRITE_FIRM` выполнение не доходит. У `fwtool.py pack` нет флага версии. `pack -c` читает `fdat.version` из config.yaml. `vendor/fwtool.py/fwtool/sony/fdat.py`, `writeFdat`: строка должна совпасть с `^(\d)\.(\d{2})$`, затем `versionMajor = int(группа 1, 16)`, `versionMinor = int(группа 2, 16)`. `3.21` — байты `0x03` и `0x21`. Сторож камеры, которая уже на 3.21, этот файл не принимает.

Сборка пишет два локальных конфига и не трогает штатный `firmware/unpacked-3.21/config.yaml` (`version: '3.21'`). `build/pack-config-3.22.yaml` уходит в патченый tar. `build/pack-config-3.23.yaml` упаковывает штатные `firmware.tar` и `updater.img`. Обратный `unpack` отката совпал с этими штатными файлами целиком. Отдельно сверены члены `0700_part_image/dev/nflasha15` и `0701_part_image_sum/part_image.sum`: байты заводские. `3.22` — байты `0x03`/`0x22`, `3.23` — `0x03`/`0x23`. Защищённые файлы не изменились. На камеру эти два файла не отправлялись.

`release/Firmware_ILCE6000_patched_3.22.dat`, 209 559 704 байта, SHA-256 `f2f49af417bbb80e5aee4a115f2355e52833f9f8f3978b148981b53b8e22c7b8`, FDAT `3.22`. `release/Firmware_ILCE6000_stock_recovery_3.23.dat`, 212 988 056 байт, SHA-256 `5f10890110bd9bf760a33288e5facfcee4b41a79fe35192c3f5ce83196c0ceaf`, FDAT `3.23`. `release/Firmware_ILCE6000_ORIGINAL_321.dat` и `release/Firmware_ILCE6000_patched.dat` удалены. Исходный `firmware/FirmwareData_ILCE6000V321.dat` не перезаписывался. После установки 3.23 патч 3.22 для сторожа уже старее.

Разведка USB и старта, 2026-11-18. PID `0994` — это дескриптор устройства в `firmware/unpacked-3.21/firmware.tar_unpacked/0640_darwin/darwin_core.bin`, file offset `0x239E4`: `idVendor` `0x054C`, `idProduct` `0x0994` на `0x239EE`, строка продукта UTF-16 `USB Charger` на `0x23A26`. Интерфейс class `0x03` HID, `bMaxPower` `0xFA` (500 мА). В скриптах этой строки нет. Режим ядра называется `LDR_BOOT_MODE_USB_CHARGE` в `kmod/upm.ko`, file `0x13AFF`. Mass Storage переключает не скрипт: `libInfraMscServer.so` на `0x7AA0` держит `/usr/kmod/usbg_storage.ko`, `libusb.so` на `0x10A17` открывает `/dev/usb/massstorage`. Таблица `storage_desc_tbl` на file `0x11EB0` — `054C:047D`, не `0994` и не `07C3`. `usb_insmod.sh` и `sbin/init` грузят `usbg_sen.ko` и `usb_extcmd.ko`.

Старт оболочки: `initrd.img_unpacked/sbin/init` и копия в `nflasha7` — один файл, 26269 байт. На `0x25BD` строка `/usr/bin/bootin.elf`. `check_bootmode` на VMA `0x92AC` открывает `/proc/udm/upm_bootmode` и сравнивает текст: `ADJUST` ставит флаг `0x144CC`, `BIS` ставит `0x144C8`. Других имён эта функция не читает. Флаг `ADJUST` в `main` пропускает `run_bg_process("/usr/bin/s_start_android.sh")`. `bootin.elf` запускается в обоих случаях. Единственная запись в `0x144D8` — `check_mode_file`, VMA `0x9088`: файл `/setting/mode/dmode`, байт `g` или `G` ставит `1` (`str.w r4, [r8]` на VMA `0x914A`, пул `0x9180`). В `main` VMA `0x9A8C` ненулевой флаг делает `profile_entry("GDB")`, затем `system("/usr/bin/bootin.elf")`; ноль — `run_bg_process` той же строки. Это не `system("GDB")`. `bootin.elf` сам `/proc/udm/upm_bootmode` не открывает. Команды `0x00940031`…`0x00940037` делают `system("im.elf s &")` … `system("im.elf a &")`. Отдельного exec апдейтера по режиму нет.

`kmod/upm.ko`, `ldr_mode2str` VMA `0xBC34`: `1` COLD, `2` HOT, `3` UPDATER, `4` CIPA, `5` ADJUST, `6` USB_CHARGE, `10` WARM, `11` SS, `12` BIS. `bfkey2str` VMA `0xBCDC`: ключи `0`…`11` и `16`…`26`, как в списке строк `0x13B4E`…`0x13CC0`. Имени mass storage среди них нет. `k_upm_setup_boot_factor` VMA `0xC1D0` для режима `6` по байту Darwin: бит `3` даёт ключ `1` PLAY, бит `0` или `2` даёт ключ `2` POWER. Режим `1`: бит `4` ключ `6` EVF, бит `2` ключ `2` POWER, бит `1` ключ `5` LANC, бит `0` ключ `7` PANEL_OPEN. `k_upm_setup_hold_data` VMA `0xBE64` читает `Backup_read(0x00FA0018)` и для режимов `5`, `6`, `1`, `4` вытаскивает биты этого буфера. Строка `k_upm_setup_hold_data` на file `0x180A9` — имя символа, не код.

`im.elf` VMA `0x93B0`: `/setting/sen/smode` начинается с `UU` и `/proc/udm/upm_bootmode` с `BIS` — возврат `0`, и тогда VMA `0xA2F2` не вызывает `system("sen.elf &")`. `dlopen` `/usr/lib/libObj.so` на VMA `0xB26C` выбирается, если у записи IMDB полуслово `+0xE` не ноль; иначе открывается свой `.file` записи. Строк `libInfraMscServer` и `usbg_storage` в `im.elf` нет. В `libObj.so` `viewUnified2.so` на `0xBCB832` — элемент списка имён сразу после `getModelConfig` и перед `initializeViewConfig`; указатель на начало списка `libObj.so` (`0xBCB803`) лежит в данных file `0xFCBFCC`. Это не инструкция ветвления.

`usbg_sen.ko`: описание `USB ST function driver`, регистрирует gadget и ldisc, консоль `usbgcon`. Своего VID/PID в модуле нет. Дескриптор сенсора в `libusb.so` `sen_desc_tbl` file `0x11CE0`: `054C:0336`. `usb_extcmd.ko`: `USB Extension Command function driver`, ioctl `extcmd_ioctl`. `sbin/init` грузит `/usr/kmod/usb_extcmd.ko` (строка file `0x2976`) вместе с `usbg_sen.ko`. `darwin_core.bin` — Cortex-M, база `0`: слово `0` это SP `0x20002A00`, слово `4` это reset `0x000045C9` (код `0x45C8`). У HID один endpoint `0x81` IN. Строки `Upd main`, `power key: usb boot event` и разбор setup (`Rt`, `R`, `V`, `I`, `L`) в файле есть. Абсолютной ссылки на дескриптор `0x239E4` нет; код доходит до строк через `adr`.

Проверка четырёх входов, 2026-11-18. `0x144D8` читается ещё только в `main` (`ldr r3, [pc]` на `0x9A8C`, пул `0x9C28`). Других загруженных литералов этого адреса нет. `check_mode_file` вызывается из `main` на `0x98C2` через `check_oreore2` и на обычном пути тоже, не только при `qemu`. Файл не открылся — функция возвращает `-1` и флаг не пишет. `change_mode.sh` аргумент `a` пишет в этот файл `3g` и печатает `mode3(target gdb)`.

`im.elf` `main` на `0x9B7E` вызывает `0xB6E4` (`movs r3, #0xFF`, хвост в обход IMDB `0xB63C`) до обработчика сообщений. `system("sen.elf &")` есть только на `0xA2FA`. Туда попадает сообщение `0x00920152` в обработчике `0xA06C`, и только если слово по `[r1, #8]` равно `8`. `0x93B0` возвращает `0` (запуск пропускается), если `/setting/sen/smode` не открылся, чтение пустое, префикс не `UU`, либо префикс `UU` и `/proc/udm/upm_bootmode` начинается с `BIS`. Иначе возврат не ноль и `0x9698` делает `system`. `sen.elf` на `0xA648` открывает `libsencore.so` и вызывает `senser_usb_mode_start`. Вызов с `0x97CA`, если слово по глобалу, который читает `0xA5D0`, не ноль. `senser_normal_mode_start` (`0xA684`) прямого вызова нет. Строк `UPDATER`, `usbgcon`, `.ko` и `0336` в `sen.elf` нет.

В `libIMDB.so` у записи `appFw.so` (file `0x51EC`) полуслово `+0xE` равно `0x7FB`, `mask4` равен `1`. У `libInfraMscServer.so`, `libInfraExtCmdSvc.so`, `usbg_sen.ko`, `usbg_storage.ko` это полуслово `0`: открывается свой файл из `+0x10`. Имена целей — `IMDB:default`, `qemu`, `nfs`, `set`, `USBJ`, `RE-SUB`, не `ADJUST`/`CIPA`/`BIS`. В `libObj.so` строка `viewUnified2.so` (file `0xBCB832`) адресуется один раз, VMA `0x106CBC`, внутри `0x106C7C`. Этот код вызывает помощник `0x106B88` (`dlopen`/`dlsym`, строки `dlopen failed` и `dlsym failed`). `viewUnified2.so` / `initializeViewConfig` / `getViewConfig` передаются только если предыдущий вызов для `libObj.so` + `initializeModelConfig` + `getModelConfig` вернул не ноль (`cbz r0` на `0x106CBA` уходит на `0x106D06`). Единственный вызов `0x106C7C` — `initializeConfig` (`0x106DA8`, `bl` на `0x106DB4`). В `.init_array` и в остальных файлах `nflasha15` адреса `initializeConfig` нет. Безусловного вызова `viewUnified2.so` нет.

Ревизия сборки 3.22, 2026-11-18. `build/firmware.patched.tar` отличается от штатного `firmware.tar` только двумя членами: `0700_part_image/dev/nflasha15` (84 042 977 → 80 628 736) и `0701_part_image_sum/part_image.sum`. `0700_part_image/dev/nflasha5` тот же, 42 293 120 байт, заголовок `WBI1`. Скрипт его не обнуляет. Заводской `nflasha15` — `TPZL`, shift 16 (страница 65536 = 16×4096), 2373 потока. Размеры в TOC кратны 512, следующий поток начинается сразу за предыдущим. `tools/repack_lzpt.py` собирает новый `TPZL` из заново сжатых страниц ext2, паддинг `0x00` до 512 лежит вне поля size. Ни один из 2373 потоков не совпал с заводским. Потоков длиннее 126×512 у завода 180 (максимум 129 секторов, 66048), у пересборки 199 (максимум 144 сектора, 73607). Страницы `viewUnified2.so` (ext2-блоки 68019..72876, страницы 1062..1138) в пересборке все короче 126×512, самая большая 50231. Лимита 126 секторов в скрипте нет, постраничного splice заводских потоков тоже нет. Сырой ext2 в tar не кладётся.

`viewUnified2.so.patched` и исходник: оба 4 953 524, 41 участок, 1332 байта. `.dynsym`, `.dynstr`, `.gnu.hash`, `.rel.dyn`, `.rel.plt`, `.plt`, `.got`, `.init_array` побайтово те же. Релокаций внутрь изменённых байт нет. `initializeViewConfig` VMA `0x2435F1` (код `0x2435F0`, 40 байт, младший бит 1) и `getViewConfig` `0x21A72D` (код `0x21A72C`, 16 байт, младший бит 1) в патче те же, тела совпадают. Пещера `0x39634C..0x396803` лежит в LOAD 0, флаги `0x5` (чтение и исполнение). Семь `b.w` остаются Thumb и целятся на чётные адреса пещеры. `la_state` на `0x39637C` складывается в `0x4CAFE0`: формальный конец RW-сегмента `0x4CAFDC`, адрес внутри последней 4K-страницы. Запись хуков идёт в это состояние и в указатели аргументов, не в `.text` и не в пещеру. На запасном пути диска (`wheel_native`) пещера делает `cmp r2, r3`. Заводские байты `0x1AA9B6` и `0x1AA9F8` — `9a 42`, полуслово `0x429A`, это тоже `cmp r2, r3`. Сборка 2026-11-18: `splice_tpzl` пересжал страницы `1083`, `1085`, `1088`, `1089`, `1090`, `1108`, `1120`, остальные 2366 потоков скопированы из завода. `nflasha15` теперь `0x05023400`, CRC32 `bc5b44b7`. Первые 512 байт `nflasha5` в патченом tar нулевые, CRC32 `d4d66bdd`, длина `0x02855780`. `uc_crc32sum.elf` не даёт выкинуть строку суммы: нет файла — `error not found file`. `WBI1` проверяет `vmlinux.bin` (`0x2BFCF0`), не `sbin/init`. Релиз: 3.23 SHA-256 `5f10890110bd9bf760a33288e5facfcee4b41a79fe35192c3f5ce83196c0ceaf`, патч 3.24 SHA-256 `1c37caebce6298ffc56364eea01fb5d47c55c728608f930f754debf73a081af0`, откат 3.25 SHA-256 `efb7a989accfe641db25bb74946c3bc1b7a18d611198ec7a76d8a4d7874dc99b`. Файл 3.22 из `release/` удалён. Инструкция `0x106CBC` в `libObj.so` — `ldr` адреса строки `viewUnified2.so`; `bl` помощника `dlopen` стоит на `0x106CCC`. Сдвиг экспортов эту инструкцию не объясняет.

`0x00FA0018` в `upm.ko` грузится в `r0` на `0xBE7C` (`k_upm_setup_hold_data`), `0xC0C4` (`k_upm_is_misettei_noee_dsc`) и `0xC394` (`k_upm_setup_boot_factor`), дальше `bl` с буфером на стеке и сравнение возврата с нулём: это чтение. Девять `Backup_write` пишут другие id (`0x0092003A`, `0x00920024`, `0x00920023`, `0x0092001B`, `0x0092001A`, `0x0092001C`), `r0` там `0x92`. В `sen.elf`, `usb_extcmd.ko`, `libInfraMscServer.so` и `darwin_core.bin` этого id нет. Рядом по смыслу, но не эта запись: `bin/up.sh` `func_usermode` делает `touch /setting/updater/mode` и печатает `next boot... UFP mode`.

`darwin_core.bin`: база загрузки `0`, потому что reset-вектор `0x000045C9` указывает внутрь файла. `adr r0` на `0x4BB4` берёт `Upd main` (`0x4C08`); функция с `0x4BA8` печатает строку, если бит глобала установлен, затем пишет `4` и `0` и вызывает `0x3BC`. `adr` на `0x6A8A` и `0x6AD2` берёт `power key: usb boot event` (`0x6D18`); оба края делают `movs r0, #0x80` и `bl 0x6846`, который кладёт этот байт в структуру события. `adr` на `0xC4E2` берёт строку `Rt/R/V/I/L` (`0xC6C0`); функция `0xC4C0` её печатает и не сравнивает `bRequest`. Соседняя `0xC516` сравнивает аргумент с `3`, `4` и `5` и пишет в статус байт `1`, `2` или `0`; прямого `bl` на неё нет, поэтому это не доказанный разбор EP0. Строк `LANC`, `BIS`, `CIPA`, `UPDATER` в Darwin нет. Дескриптор `0x239E4` по-прежнему без абсолютного указателя.

Повторная сборка: `python3 tools/build_patched_firmware.py`. Прошивку выполняет человек из корня репозитория, после `tools/flash_camera.sh` без аргументов. Агенту `pmca-console firmware` и `updatershell` на запись не запускать, пока отдельная команда не попросит прошивку.

Патч сессии 3 вложен в копию ext2. В файловой системе путь `/lib/viewUnified2.so`: `mount.conf` монтирует `/dev/nflasha15` на `/usr`, на камере это `/usr/lib/viewUnified2.so`. Inode 63950, mode `0100555`, uid 57285, gid 1000, размер 4 953 524, ctime `0x5c490acd`, mtime `0x5c490a48`. Данные: 4838 блоков по 1024, с 68019 по 72876, плюс косвенные, всего 4858. `e2cp` в системе нет. Скрипт пишет байты патча в уже существующие блоки. Inode, каталог и суперблок те же. `debugfs` 1.47.4 только снял файл обратно: SHA-256 `e4ecf61b0a02f91d6215330e69d44d31af25b92a53d13e89a91a549c10f145fd`. Между исходной библиотекой и патчем 1332 разных байта, 41 участок: 7 `b.w` и 26 `nop.w` по 4 байта, остальное внутри `0x39634C..0x396803`. С `0x396803` библиотека совпадает с исходником. В ext2 другие байты не менялись. SHA-256 копии: `eaf0f309fc8dc8c2638d1aff8549ed641b28c49c87a2e4d02994e1f371008487`, 155 516 928 байт, `build/nflasha15.ext2.patched`.

`build/nflasha15.repack`: 80 628 736 байт (`0x4CE4C00`), остаток от деления на 512 равен 0, CRC32 `8883f428`, SHA-256 `793149a9cf5db38cd9d91096e3919ed3236795d9e6260c1fcfbc34dc608eb8e2`. Лимит `0x06400000`, запас 24 228 864. Распаковка TPZL совпала с этой ext2. Это уже не сухой прогон сессии 3 (`0x4CE4A00`, CRC32 `cb0efba4`): патч удлинил контейнер на 512 байт.

`build/firmware/0701_part_image_sum/part_image.sum`, 455 байт, SHA-256 `82e3964e003fd74aa8e017dadef8d7ab90226b8e37a4fb1d6fb24a20589db070`. Строка `nflasha15`: `0,8883f428,04ce4c00,000001a4,00000000,000003e8,root,root,-1,-1,dev/nflasha15,`. Размер в строке тоже новый. Заводской TPZL был `0x050264E1` / CRC32 `df198ecd`, пересобранный короче, и проверка на камере читает оба поля. Остальные строки те же. Штатный `part_image.sum` не менялся, SHA-256 `697380948f994c47f26728ac759185e1d22a19d65977622227f56540ea585ea1`.

`build/firmware.patched.tar`: 208 596 992 байта, SHA-256 `3ad1a3a8116188acf5cced929a4754b2d8bc0427b3b22318a9be2f9f292e10a3`. В архиве другие байты только у `0700_part_image/dev/nflasha15` и `0701_part_image_sum/part_image.sum`. `nflasha3`, `partinf.conf`, `partconf.sum`, `darwin_core.bin` и `darwin.sum` совпали со штатными файлами. `updater.img` в `.dat` вошёл как был.

`vendor/fwtool.py`, commit `cdba742b73eed5981480c326aeb30033aabf0223`. Сборка штатных `firmware.tar` и `updater.img` этой же командой `pack` дала файл, побайтно равный `FirmwareData_ILCE6000V321.dat`. Исходный `.dat` не перезаписывался. После сборки его SHA-256 прежний: `29aef21ab9b5c2e98388974ac9749c2cbfb1815273b444e62f2e41398aa8892f`, 212 988 056 байт.

Патченый образ: `build/Firmware_ILCE6000_patched.dat`, 209 559 704 байта, SHA-256 `9033816349a61d9141d10e00df257ec6e3fd36461f8e27e431c0ee7eec8af016`. `fwtool.py unpack` этого файла вернул тот же tar и штатный `updater.img`. `fwtool` для упаковки запускается как `/usr/bin/python3.14`: `sys.executable` в этой среде указывает на Cursor AppImage и без FUSE не перезапускается.

`loader_sum` и `us_darwin_firm.sh` в дереве 3.21 отдельными именами не лежат. Загрузчик этой распаковки сидит в `updater.img`: `loader_writer.sh` SHA-256 `2f38d367c14ac5a0755e05fc06011a256c5cd5f0e234a899cf54ee11fff1b885`, `pformat_normal.elf` `e623339090c05081a293c48b31b0f83512e8717a558d0f4a2abd7cfe91ea483d`, `pformat_safe.elf` `02ea5b18e0355827f36a2affafd8f1ae4cc89fbf5abe1930ea7b065f66074d48`. Питание: `darwin_core.bin` SHA-256 `5f2be06d9885d154e8e0df46a611d6830d29754b4353f6e82cecfe66dd6a0bf4`. `nflasha3` SHA-256 `93d4a1f089e306d14a9c48732a0be33427951966db88b30ec48af24a92963765`. `partinf.conf` SHA-256 `c622e17b5aa83282b013a0d7b571243e30d7b8e39e8d3792ae2b1143feb80d26`. После сборки все эти хеши те же.

`Session 3: CLOSED.` Патч `viewUnified2.so.patched` (4 953 524 байта, SHA-256 `e4ecf61b0a02f91d6215330e69d44d31af25b92a53d13e89a91a549c10f145fd`). Код пещеры `0x39637C..0x396803` (1159 байт), 26 `nop.w`. Клавиши: `0x210`/`0x211` профиль, `0x214` AEL редьюсер, `0x26E` C1 ч/б; `0x84`/`0x92` по-прежнему диафрагма. Исходный `.so` не перезаписывался.

Пещера: таблица `0x39634C..0x39637C`, код 1159 байт `0x39637C..0x396803`, 26 `nop.w`. С `0x396803` байты как в исходнике. Строка `0x39680F` (`[ViewRootPowerSw]getKeyEventStatus`) не занята. Входы те же: `0x1AA9B6 -> 0x3965DC`, `0x1AA9F8 -> 0x3965E0`, `0x1B2DC8 -> 0x396648`, `0x1B2B60 -> 0x39666C`, `0x2D3800 -> 0x3966D4`, `0x19B3E8 -> 0x39672A`, `0x147FD8 -> 0x39674E`.

Клавиши `hook_key`: `0x210` следующий профиль, `0x211` предыдущий, `0x214` AEL — редьюсер `0.71x`, `0x26E` C1 — ч/б. `0x67`, `0x69`, `0x6A`, `0x208`, `0x20D`, `0x20E`, `0x84`, `0x92`, `0x206` не сравниваются и уходят в `0x147FDC`. Delete `0x253` и C2 `0x26F` не использованы: в экране съёмки Delete почти сразу выходит, кнопки C2 на тушке нет.

Аудит: в затёртых 4 байтах PC-относительны только два `beq` `d004` (`0x1AA9B8`, `0x1AA9FA`). В пещере это новые `d001` на `0x396624` и `0x396636`, затем `b.w` на старые `0x1AA9BA`/`0x1AA9C4` и `0x1AA9FC`/`0x1AAA06`. Остальные перенесённые прологи — `push` / `sub sp` / `mov`. 27 строк `0x39634C..0x39680F` ссылаются только на `blx 0xE7E9C` (у `PROGRAM Open` — короткий `b` на тот же `blx`). `S2` хук не съедает: штатный thunk `0x14A4D8` открывает `@V059`. `SOVIET_LENS.csv` патч не пишет.

`Next Session Task`: Полевой тест `release/Firmware_ILCE6000_patched_3.26.dat` (SHA-256 `21955c10bbe1d6f7bac50a1de6f3eb09fc928c23a658e44bebf73cb7ebf629dd`) на собранной тушке (сейчас на стоке `3.23`). Прошивку запускает оператор вручную после чек-листа `tools/flash_camera.sh` (батарея 100%, Mass Storage, надёжный кабель); откат на сток — `release/Firmware_ILCE6000_stock_recovery_3.27.dat` (`881e56959bca8a855465492a652363e6dcbe9321355300ec6ffaf94673a9bca0`). Чек-лист после прошивки: (1) стрим с `SELP1650` в `Movie → M` через `MS2130` `/dev/video0` (`1080p60/50 YUYV`, Clean HDMI, `C1`/`AEL` штатные, `OpenMemories: Tweak` и `SovietLensApp` на месте, проверить не срабатывает ли 30-мин сон); (2) режим `A` без чипа (верхний диск крутит диафрагму в штатную сторону, `0.71x` без `F1.9`/`F3.9`/`F15`, профиль `0x210`/`0x211`, ч/б `0x26E`, возврат на `SELP1650` сбрасывает `floor_sent` и пол выдержки). После теста — Фаза A/B по `docs/osd-ux-roadmap.md` (`ACT_LabelFVal`, возврат `C1` под лупу в режиме `A`, 2-сек toast). Агенту `pmca-console firmware` и `updatershell` на запись без явной команды не запускать.

`Session 1 (Reconnaissance & Spec): CLOSED at commit 821a63fda488ecfdb376e2f89adb430ccf619fdb.`

Этот сброс байтов точек врезки в тот коммит не входит: он лежит в рабочем дереве поверх `821a63fd`. Новая сессия читает файлы с диска, а не делает `git checkout` этого коммита.

Дата слепка разведки: 2026-11-16. Дата патча: 2026-11-17.

Разведка контракта 1.2 закрыта и записана в `docs/firmware-patch-spec.md`. Повторно дизассемблировать эти узлы не нужно, пока файл библиотеки не изменится.

Уже доказано и лежит в спецификации:

- паспорт CRC32 пяти образов и SHA-256 исходного `.dat`;
- сегменты `viewUnified2.so`: LOAD 0 `R-X` до `0x43B964`, LOAD 1 `RW-` с VMA `+0x8000`. `.bss` — `SHT_NOBITS`, в файле её нет. Состояние только в RAM: `0x4CAFE0..0x4CB000`. Хвост `0x4CB000..0x4CB0DC` под константы не используется;
- пещера в файле: таблица `0x39634C..0x39637C` (48 байт). Разведка отвела под код `0x39637C..0x39650C` (400 байт). Сборка сессии 3 заняла `0x39637C..0x396803` (1159 байт) и заглушила 26 `blx 0xE7E9C`, не семь: хвост до `0x39680E` тоже только печать. С `0x39680F` не занимать;
- диспетчер клавиш `0x147FD8` и таблица `0x147FF0`;
- колесо стопа `0x84`/`0x92` (второй вход `0x1A1`/`0x1AD`) до `0x1AA9B6`/`0x1AA9F8`;
- цифры через `getStep` + `getAperture`, шкала через отдельный `0x2D3800`;
- иконка 18 кадров, выдержка `0x1B8/0x1B9`, пол `dlsym` с одним `int` в `r0`, ч/б `setCreativeStyle(12)` → `0x17F = 6`.

Сессия 2 оставила три блокера. Сессия 3 их закрыла: разработка патча и верификация закончены. Сессия 4 вложила патч в ext2, перепаковала `TPZL`, обновила `part_image.sum` и собрала `.dat`. Камера не прошивалась.

## REJECTED HYPOTHESES & TRAPS (Не повторять в новых сессиях)

- Не использовать режим `PANORAMA`. В `av-cam.bin` шов панорамы — JPEG: строка `still_seq_panoramaStitch.cpp` на `0x75D617`. RAW этот контур не сохраняет.
- Не включать режим A подменой `9 → 4` в `[r4, #0x11C]` на `0x1703CA` / `0x1704B8`. Это выбор иконки загрузки `CAMERA_IRIS` (читатель на `0x170A96`). Живой режим экспозиции — параметр `0x12C` модели `@M00B`.
- Не класть код в нулевой прогон `0x3BF05C` (5760 байт в `.rodata`). Это живая таблица координат с повторяющейся четвёркой `320, Δ, 214, Δ`, её читают по индексу от базы. То, что reloc на внутренние нули нет, дырку не освобождает.
- Не класть таблицу профилей и код хуков в `.bss` и в хвост `0x4CB000..0x4CB0DC`. Секция `SHT_NOBITS`: в файле этих байт нет, при старте RAM заполняется нулями. Константы — только `0x39634C..0x39637C`, код — только `0x39637C..0x39650C`.
- Не передавать `NULL` первым аргументом в `_ZN12SCALARDAEMON32SystemEventIssuerCameraParameter23setShutterSpeedLowLimitEi`. Метод не читает `this`. `r0` — сам знаменатель (`60`, `100`, `160`, `250`, `500`). `fn(NULL, denom)` записывает в `0x39F` ноль.
- Не считать `r0 = 2` в `issueEvent` моделью `@M00B`. Это селектор `model/CO` или `model/SC` внутри демона. `@M00B` регистрируется в `libObj.so` на `0xCBC97E` как `modelCamera.so` / `ModelCameraToInstance`. Этого `.so` в распакованных разделах нет.
- Не полагаться на один перехват `getAperture` (`0x1B2B60`). Цифры `setApertureValue` вызываются только если `getStep` (`0x1B2DC8`, команда `0x51`, параметр `0x286`) вернул 0 или 1. Полоса `0x304DC0` / `0x304CAC` питается отдельным чтением `0x2D3800`, которое `getAperture` не вызывает.
- Не путать `ISV_DIAL_1` (`525/526`) и `ISV_DIAL_2` (`528/529`) с колесом стопа. Стоп — индексы `0x84`/`0x92`. Диск 1 уходит в фокус и `openView`. Диск 2 в режиме 4 уходит в AEL, не в `0x1AC130`. Профиль висит на диске 2; `525/526` не занимать.
- Не считать заводской `nflasha15` файлом в 80 607 744 байта (`0x04CDF700`) и не считать его кратным 512. Фактический размер — `0x050264E1` (84 042 977), остаток 225. Кратна 512 граница TOC последнего слота (`offset+size = 0x5026600`), но 287 нулей до неё в файл не записаны: поток кончается на EOF.
- Не округлять диафрагму «на глаз» мимо таблицы `GetApertureValue`. Совпадение точное. `150`, `170`, `1600`, `2200` и большинство значений после ×0.71 в 18 ячейках отсутствуют. Зажим 1100 пишет слот `[r7+4]` (`0x1B7`). Цикл ищет другое слово, `[r7+0xc]` (`0x1B5`).
- Не задавать абсолютные адреса веток через `.equ` в `viewunified2_hooks.S`. Ассемблер оставляет их смещением секции, и `b.w` прыгает на `PC + абсолютный_адрес`. Адреса снаружи пещеры — символы `viewunified2_hooks.ld`.
- Не рассчитывать, что контракт 1.2 уместится в 400 байт `0x39637C..0x39650C`. Собранный код — 1157 байт, конец `0x396801`. Дальше `0x39680F` строку не занимать: её ссылки уже не только печать.
- Не сжимать 64 КБ страницу `TPZL` (`shift=16`) одним потоком `0xF0`. `nand.ko` (`muminlzp_request` `.text+0x1EA8: lsr r1, r0, #12` → `records = 16`) и `ldec.ko` (`boss_hw_ldec_set` `.text+0x0E40: str r6, [r4, #0x10]`) программируют аппаратный LDEC на `16` независимых подпотоков по `4 096` байт с `0x0F`-fallback (`4 100` Б). Истинный потолок записи — `129` секторов (`66 048` Б), лимита `126` секторов в драйвере нет.
- Не использовать `udiv`/`sdiv` (`.arch_extension idiv`, `-mcpu=cortex-a15`) в хуках. CXD90014 построен на ARM Cortex-A5 (`MIDR 0x410fc050`, `VFPv3-D16`, `Tag_DIV_use: Not Permitted`), эмуляции `udiv` в `vmlinux.bin` (`do_undefinstr` `VMA 0x40038178`) нет → мгновенный `SIGILL`. Собирать с `-mcpu=cortex-a5`, делить через `umull` (`0x51EB851F`, `lsrs #5`) или встроенный `__aeabi_uidiv` (`0x38E7D0`).
- Не считать концом `LOAD 1` адрес `0x4CB0DC` (`MemSize 0x87778`) и не путать направление колеса диафрагмы. Реальный `MemSize = 0x87678`, конец `.bss` и `LOAD 1` — `0x4CAFDC`, glibc `ld-2.11.2.so` мапит анонимную страницу ровно до `0x4CB000` (`>= 0x4CB000` → `SIGSEGV`). В `WrapperAperture::setAperture` (`0x1B2D52`) `dir=1` шлёт `+1` (закрытие, `0x1AA9B6`), `dir=0` шлёт `-1` (открытие, `0x1AA9F8`).
- Не хукать `ACT_LabelFVal` (`0x2BE428`/`0x2C327A`) для съёмки: это Playback-only виджет (`0` вхождений в `master_camera.uxc` / `viewStlrec.uxc`). В Live View, EVF и QuickNavi используется **`ACT_IconIris`** (`0x2D66EC`/`0x2BBE1E`, стиль `0x2D6655`, `+0x6BC` — timer ID, а не флаг режима).
- Не искать `WID_PAS_FOOTER_GUIDE` (`0x7C45BD85`, только post-shot review в аквабоксе) и не полагаться только на `WID_PAS_PANEL` (`0x17AA1727`, только LCD — отсутствует во всех 16 EVF-лейаутах): использовать собственный `PAS_FooterGuide` (`0x1EBFB4 | 1` / `0x2F51C0 | 1`) на универсальном корневом слое **`WID_ROOT_LAYER = 0x984516C0`** (LCD/EVF/`INFO_OFF`).
- Не ставить `hook_stlrec_dial` на `0x139654` (только EVF), не писать подменённую пятёрку в кэш `[r4, #0x714]` в `hook_dial`, не считать `0x17036E` безопасным (`27`-й `blx testmode_debugPrint@plt` на строку `0x3966E9` внутри пещеры) и не использовать `/mnt/sd/soviet_state.bin` (камера монтирует SD/MS в `/mnt`).

## Правила ведения разведки и документации для следующих сессий

1. File-First Memory. Любое найденное смещение, таблица, сигнатура функции или опровергнутая гипотеза записываются в `docs/firmware-patch-spec.md` и `docs/session-notes.md` в том же ходе, в котором они получены. Держать адреса только в контексте чата нельзя.
2. Доказательная база. В документацию заносятся только факты с точным путём к файлу, смещением (file offset и VMA), размером и дизассемблированной инструкцией. Предположение без проверенных xref помечается `UNVERIFIED`.
3. Инварианты безопасности. Не модифицировать `loader_sum`, `pformat_*.elf`, `us_darwin_firm.sh`, `partconf` и исходный `FirmwareData_ILCE6000V321.dat`. Не запускать `pmca-console firmware` и `updatershell` на запись без явной команды пользователя после полной проверки патча.
4. Чтение перед стартом. Новая сессия начинается с чтения `docs/session-notes.md` и `docs/firmware-patch-spec.md`. Поисковые агенты и дизассемблер — после этого.


## Исходные заметки сессии

Цель сессии была не отдельное приложение, а своя прошивка: профили советской оптики, нижняя граница выдержки, ч/б для пикинга и шкала ГРИП в обычном видоискателе. Апплет `Soviet Lens Assistant` — рабочий прототип поведения. В штатный экран съёмки он не встраивается.

## Намерение

Штатную шкалу рисует нативная программа BIONZ, не Android-активность. Она лежит в разделах прошивки `nflasha3` и `nflasha15`. PlayMemories-апплет забирает экран только пока открыт.

Дальше:

1. Распаковать уже скачанный `firmware/FirmwareData_ILCE6000V321.dat` через `fwtool.py` (криптер CXD90014).
2. Найти файл, который рисует OSD в обычном режиме P/A.
3. Менять только образ разделов `part_image`.
4. Не трогать загрузчик (`loader_sum` / `pformat_*.elf`), прошивку питания (`us_darwin_firm.sh`) и `partconf`. Ошибка там не восстанавливается с карты.
5. Не прошивать самодельный `.dat`, пока не назван конкретный файл и нет проверки контрольных сумм.

Процессор CXD90014 не проверяет криптоподпись. Целостность — CRC32, суммы можно пересчитать. Режим `pmca updatershell` только временно исполняет код и не заменяет эти разделы.

Официальный пакет 3.21 скачан и сверен, на камеру не отправлялся:

| Файл | SHA-256 |
| --- | --- |
| `Update_ILCE6000V321.dmg` | `844349ff7edddc294c0fddd90a454848eeda8987b6bf043c9757982b3a42ba3e` |
| `FirmwareData_ILCE6000V321.dat` | `29aef21ab9b5c2e98388974ac9749c2cbfb1815273b444e62f2e41398aa8892f` |

Камера уже на 3.21. В тушке стоят `com.custom.sovietlens` 1.1 и OpenMemories Tweak.

## Сборка апплета

Тушка — Android 2.3.7, API 10, Dalvik. Пакет, который она принимает:

- JDK 8, `-source 1.6 -target 1.6`, major version 50.
- `dex` версии `035`. Современный d8 без `--min-api 10` для этого не годится; в сборке используется `dx` из build-tools 30.0.2.
- Подпись только `SHA1withRSA` через jarsigner, затем zipalign. `SHA256withRSA` и схемы v2/v3 установщик Gingerbread отвергает.
- `compileSdk 16` нужен лишь машине сборки. В манифесте `minSdk` и `targetSdk` равны 10.
- Старый шаблон Gradle с jcenter не собирается. Сборка — `SovietLensApp/docker-build.sh`.
- Заглушки Sony генерируются из Jasmin-файлов OpenMemories (`SovietLensApp/jasmin_to_java.py`) и в APK не кладутся. Иначе они подменят системные классы камеры.
- Исходники фреймворка: `vendor/OpenMemories-Framework`, коммит `f8df350`. Утилита установки: `vendor/sony-pmca-re`.

## Камера и экран

- Клавиши читать через `KeyEvent.getScanCode()` и константы `ScalarInput`. Android `keyCode` здесь не те коды.
- Полный спуск — `ISV_KEY_S2` (518). Код 517 — вторая ступень полунажатия `S1_2`, не спуск.
- На API 2.4 нет `setShutterSpeed` и нет `setCreativeStyle`. Ч/б — `setColorMode(COLOR_MODE_MONO)`. JPEG становится ч/б, ARW остаётся сырым.
- `setIsoAutoMinShutterSpeed*` помечен как V12 и на a6000 его нет. Вызывать нельзя: Dalvik может не загрузить класс.
- Минимальная выдержка — пол, не замок. Фиксированная 1/100 на Гелиосе f/2 днём пересвечивает. Пороги от эквивалентного фокусного: 1/100, 1/160, 1/250. Кроп 1.53, редьюсер 0.71 умножает и фокус, и диафрагму.
- Диск режимов — A или P, ISO Auto. В S и M прошивка внутри чужого апплета может не дать спуск без родного объектива, даже если Release w/o Lens включён.
- Глубина цвета для предпросмотра — `LOW`. `HIGH` (`ABGR8888`) на этой тушке ломает обычную отрисовку View.
- `CameraEx.open` с `OpenOptions.setPreview(true)` в `onResume` блокировал главный поток примерно на 30 секунд. В журнале: `Could not load classes associated with CameraEx`, затем `Activity idle timeout`. На экране оставалось только имя пакета. Открытие перенесено в `surfaceCreated`, только `CameraEx.open(0, null)`. Полоса OSD лежит над `SurfaceView`, а не под ним: полноэкранная поверхность закрашивает соседей.
- Запуск через `am start` по ADB не равен запуску из списка приложений. Классы `CameraEx` при запуске с компьютера не поднялись. Журнал запуска из меню снять не удалось: Wi-Fi камеры погас.

## Время, карта, EXIF

- Не использовать `DateTime.getCurrentTime()` из OpenMemories. Он берёт `PlainCalendar` и ещё раз прибавляет `gmtDiff`. В UTC+5 лог уезжает на пять часов от `DateTimeOriginal`.
- В CSV писать сырые поля `PlainCalendar`: год, месяц, день, час, минута, секунда. Месяц в прошивке уже 1–12 (`DateTime.java` вычитает единицу, когда переводит в `Calendar`).
- Лог класть в каталог, где есть `DCIM`. Порядок: `/mnt/sd`, `/mnt/sdcard`, `/mnt/extsd`, затем `Environment.getExternalStorageDirectory()`. Класса `ScalarEnvironment` в API a6000 нет.
- После каждой строки — `flush` и `FileDescriptor.sync()`. Перед выключением тушки всё равно выждать около секунды: контроллер карты дописывает FAT после гибели процесса.
- Тяжёлые ARW на камере не патчить. На компьютере `exiftool` пишет эффективные `FocalLength`, `FocalLengthIn35mmFormat` и `FNumber`. `ApertureValue` — это APEX, `2·log2(N)`, а не само диафрагменное число.
- Сопоставление: последняя строка лога не позже кадра чем на 8 секунд и не позже чем на 2 секунды после него.
- `tools/import-soviet.sh` ищет карту в `/run/media/$USER`, `/media/$USER` и `/mnt`, затем переименовывает лог в `SOVIET_LENS_ГГГГММДД_ЧЧММСС.bak`. В fish это сокращение `soviet-exif` (прописано в `~/.config/fish/config.fish`, не в этом репозитории).

## USB, установка, отладка

- MTP — `054c:08b7`. Mass Storage — `054c:07c3`. Зарядка — `054c:0994`, с ней `pmca` ничего не сделает.
- Узел `/dev/bus/usb/...` изначально только для root. Сессия пользователя получает запись через ACL, когда камера в MTP. `sudo` из агента спрашивает пароль.
- Обычный `python3 -m venv` в этой среде указывает на Cursor AppImage и не ставит pip. Рабочий путь: `/usr/bin/python3.14` и каталог `.pydeps`.
- ADB по USB-кабелю нет. Tweak поднимает telnet на порту 23 и ADB на 5555 по Wi-Fi камеры. Пока экран Tweak открыт, Wi-Fi жив; камера засыпает — адрес пропадает.
- Не подключаться к первому попавшемуся порту 5555 в сети. Так ответил чужой Nexus 4, соединение сразу разорвано.
- `adb install -r` по Wi-Fi ADB на эту тушку проходит. `am force-stop` на API 10 нет.
- Локальный разбор APK Tweak печатал `Invalid apk file`, камера при этом дошла до Installing 100% и поставила пакет.

## Оптика в работе

Индустар-61 Л/З на зажатой прыгалке закрывается сразу. На f/8–f/16 в сумерках пикинг цепляется за шум. Наводка на f/2.8 с лупой, затем кольцо и колесо апплета на f/5.6–f/8.

Гелиос-44-2, Юпитер-37А и Индустар-50-2: упор кольца на f/4 или f/5.6, та же ступень в апплете, фокус на открытой, доворот до стопора перед спуском.
