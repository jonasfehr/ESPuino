# HANDOFF: Button-Matrix & NeoTrellis

Working notes for continuing the button-matrix/NeoTrellis feature work. Read `CLAUDE.md` first.
This file can be deleted once the features are merged and stable.

## Goal (as defined by the fork owner)

Extend the ESPuino "Complete" (rev 5.1) with up to 16 additional buttons that trigger **virtual
RFID cards** (playback assigned via the normal RFID assignment in the web interface). Two
hardware backends:

1. A second PCA9555 port expander ("button matrix", direct-wired buttons, no scanning).
2. An Adafruit NeoTrellis (4x4 keys + NeoPixels via seesaw/i2c) — preferred hardware, adds LED
   feedback.

## Branch / commit map

- **`dev`** (pushed): button-matrix base
  - `44e6cbe` matrix base: 2nd PCA9555 (`0x21`, channels 200-215), virtual cards `90010000XXYY`,
    web UI grid picker in the RFID assignment form
  - `38b483e` + `5de5d53` interrupt options: chained `BM_INTERRUPT_CHANNEL` (default `104`,
    runtime-changeable via web UI, NVS key `matrixIntCh`) or GPIO `BM_INTERRUPT_PIN`
  - `d8dc324` README docs
  - `3501edf` deepsleep wake-press: after ext0/ext1 wakeup `ButtonMatrix_Init()` plays the still-
    pressed button; optional `BUTTON_MATRIX_PCAL9555A` (input-latch => short wake-press survives
    boot; firmware sets latch/int-mask/pull-ups, which default OFF on that chip)
- **`feature/neotrellis`** (pushed, based on dev):
  - `f53cdac` NeoTrellis backend (`NEOTRELLIS_ENABLE`, module `src/Trellis.cpp/.h`, seesaw lib in
    `platformio.ini`); LED = active button lit, color follows playback position (ring hue logic)
  - `e30c497` unassigned press => red double-blink
  - `8eb0115` active-button semantics for BOTH backends: short press => `BUTTON_MATRIX_ACTIVE_SHORT`
    (default next track, fires on release), long press (`intervalToLongPress`) =>
    `BUTTON_MATRIX_ACTIVE_LONG` (default first track, fires while held)
  - `f29db08` assigned press => immediate white flash until playback starts (1.5s timeout)
  - `1b6b8d7` build fix: seesaw vendored into `lib/` (see below)
  - *(latest)* NeoTrellis replaces the Neopixel ring: frame-renderer with layers, fixed rainbow hue
    per key, idle random-dip / playback pulse / static-brighter pause, ring overlay via spiral map,
    press highlight uses the key's own color at max brightness; transient animations hold priority
    while they run; NEOTRELLIS_RING_FALLBACK mirrors playback animations when the source is not a
    pad button (physical RFID card etc.), so the pad then behaves exactly like the old ring

- **Upstream-Merge** (`merge-upstream` -> `feature/neotrellis`): `biologist79/ESPuino` master
  (release 3.3 + hardware files, 216 commits) merged in. Only conflicts were additive ones in the
  web UI (locales + `management.html`, upstream added encoder-seek settings next to our matrix
  block). Semantic follow-ups the merge tool could not see:
  - upstream **replaced FastLED** with its own driver (`src/LedDriver.h/.cpp`, own `CRGB` incl. a
    port of `hsv2rgb_rainbow`). `Trellis.cpp` now uses `CRGB::setHSV()` from it; that driver only
    exists with `NEOPIXEL_ENABLE`, so the Trellis now `#error`s without it.
  - new `LedAnimationType::Download` (MediaHub sync) is mirrored as transient.
  - new rotary **seek preview** is drawn inside `Animation_Progress`; it is mirrored even while a
    pad button plays (`AudioPlayer_IsSeekPreviewActive()`), otherwise seeking would be blind.
  - hook in `Led_Task` still sits after the (renamed) `Led_Strip.show()`.
  - pad brightness levels are runtime-configurable via the ring's three web sliders (NVS
    `iLedBrightness` idle, `aLedBrightness` other buttons while playing/paused, `nLedBrightness`
    night-mode dim of the whole pad, read every 5 s in `Trellis_RefreshAssignedMask()`); the web UI
    shows hints below the sliders only if the settings JSON reports `led.neoTrellis`

## Key files

| File | Role |
|---|---|
| `src/ButtonMatrix.cpp/.h` | PCA9555 matrix: press->virtual card, wake-press, active-button logic; id prefix macro `BUTTON_MATRIX_RFID_PREFIX` lives in the header (shared with Trellis) |
| `src/Trellis.cpp/.h` | NeoTrellis: seesaw callbacks, active-button logic, frame-renderer (layers: ring-overlay > red blink > press highlight > scene), fixed hue per key, diff-based i2c writes |
| `src/Led.cpp` | one hook call after `Led_Strip.show()` (upstream's own LED driver since 3.3) mirrors transient animation frames to the Trellis (`Trellis_MirrorFromLedTask`); no behavior change for real Neopixels |
| `src/Port.cpp` | 2nd-PCA9555 driver (input-only, channels 200-215), chained/GPIO interrupt, PCAL9555A config, `Port_Exit` ordering (matrix read FIRST to clear chained INT before sleep) |
| `src/settings.h` (+ `.sample`) | All feature flags; `BUTTON_MATRIX_ACTIVE_SHORT/LONG` shared by both backends |
| `src/Web.cpp` | settings JSON `buttonMatrix{sizeX,sizeY[,intChannel]}` (GET ~line 1140, POST ~line 820) |
| `html/management.html` | grid picker `buildButtonMatrixPicker()`, `buttonMatrixConfig` fieldset (encoder tab), apply/submit blocks |
| `test/host/check.sh` | host-side compile matrix (run after every change) |

## Design decisions (why)

- **Virtual RFID cards instead of extending the 6-button framework**: reuses assignment UI,
  playback modes, NVS, websocket auto-fill; no growth of the button/multi-combo matrix.
- **No matrix scanning**: every button has its own channel; 16 channels are enough for 4x4.
- **Chained interrupt** (matrix INT -> free input channel of the on-board expander) is the default:
  no ESP32 GPIO needed and deepsleep wake works through GPIO 36. GPIO 5 (`BM_INTERRUPT_PIN`) can't
  wake (not an RTC GPIO). On stock "Complete", channel 104 = BUTTON_5 — owner's board frees it.
- **Unknown card press** = same path as an unknown physical card: error log + Neopixel error, id
  pushed to web UI form (assignment workflow), playback untouched.
- **LED priority** on Trellis: red unassigned-blink > white press-flash > playback color.
  Active-key detection = `gPlayProperties.playRfidTag` vs. cell id, `playMode != NO_PLAYLIST`,
  `!playlistFinished`.

## Open points / next steps

1. **First real build surfaced a dependency problem — fixed by vendoring**: the registry seesaw
   package drags in `Adafruit ST7735...` -> AVR-only `SD` lib, which shadows the ESP32 core SD
   library (`Sd2PinMap.h #error` + ambiguous `File` in ESP32-audioI2S). The seesaw library is now
   a **trimmed vendored copy in `lib/Adafruit_seesaw/`** (deps: only `Adafruit BusIO`, which moved
   to `lib_deps`) - see its README. After pulling this change, **delete `.pio/libdeps/complete`**
   once so the stale `SD`/`ST7735`/`GFX`/seesaw packages are gone, then rebuild. The seesaw API
   used in `Trellis.cpp` (TrellisCallback signature, constructor with `TwoWire*`, `begin/activateKey/
   read`, `seesaw_NeoPixel::Color`) was verified against the real 1.7.9 sources; the stubs in
   `test/host/stubs/` mirror them. The remaining risk is runtime-behavior only, not compilation.
2. **Hardware test checklist** (owner): boot log shows "NeoTrellis found" / "Button-Matrix-Expander
   gefunden"; unassigned press blinks red + fills web form; assigned press flashes white then plays
   colored; active short press = next track, long = first track; matrix deepsleep wake (hold button
   ~0.5s; with PCAL9555A also short presses); web UI interrupt-channel change applies immediately.
3. **Not merged**: `feature/neotrellis` -> `dev` (owner decides after hardware test). The
   active-button semantics commit (`8eb0115`) also improves the PCA9555 backend and could be
   cherry-picked to `dev` earlier if wanted.
4. **Ideas discussed but not implemented**: idle glow on assigned keys, red flash when controls are
   locked, boot rainbow sweep, long-press = second card bank (`90020000XXYY`), pause indication
   (dim/pulse) on the active key.
5. NeoTrellis deepsleep wake is unsupported (board powered from switched rail); documented.

## Verification workflow used so far

- `./test/host/check.sh` (all feature combos + negative `#error` tests, `-Werror`).
- Web UI: `node --check` on the inline JS of `management.html`; JSON-validate the three locale
  files; DOM-shim test of `buildButtonMatrixPicker()` (2x3 => 6 cells, ids `900100000101` etc.).
- Firmware/UI id-scheme parity tested for corners (1,1) and (4,4).
