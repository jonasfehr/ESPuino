# CLAUDE.md

Guidance for AI-assisted development in this ESPuino fork (RFID-controlled ESP32 audio player).

## Repository layout / branches

- `master`: upstream-stable state of the fork.
- `dev`: active development branch (tracks upstream dev). Contains the **button-matrix feature**
  (second PCA9555 triggering virtual RFID cards).
- `feature/neotrellis`: based on `dev`. Adds **Adafruit NeoTrellis** support as alternative
  matrix backend with LED feedback.
- See `HANDOFF.md` for the full state, design decisions and open points of these features.

## Target hardware

The fork owner's board is an **ESPuino "Complete"** derivative (rev 5.1 schematic, ESP32-WROVER-E,
HAL 6, `settings-complete.h`) with an on-board PCA9555 port expander at i2c `0x20`
(channels 100-115, `PE_INTERRUPT_PIN`/wakeup on GPIO 36).

## Building

- `pio run -e complete` — build for HAL 6 (the relevant env here). Other envs: `lolin_d32_pro`,
  `lolin_d32_pro_sdmmc_pe` (default), `ttgo_t8` (exists, but disabled in CI by upstream).
- Feature flags live in `src/settings.h` (or a user-local `src/settings-override.h`, gitignored;
  sample: `src/settings-override.h.sample`). **Every settings.h change must be mirrored in the
  sample file.**
- Per-board pin configs: `src/settings-<board>.h`, selected via `HAL` define.
- The web UI (`html/`) is baked into the firmware at build time by `processHtml.py` — no manual
  step, but UI changes need a full `pio run` to reach the device.

## Host syntax-check (no ESP32 toolchain needed)

`./test/host/check.sh` compiles the button-matrix/NeoTrellis-related sources with g++ against
minimal stubs (`test/host/stubs/`) in all feature combinations, including negative tests for the
compile-time `#error` guards. Use it after every firmware change to these modules; it catches
syntax/#ifdef/declaration errors and warnings, but does **not** replace a real `pio run`
(no linking, no real libraries). Extend the stubs when new Arduino/library APIs are used.

## Conventions

- Formatting: tabs, `.clang-format` (WebKit-based) — match surrounding code style.
- Log messages: declared in `src/logmessages.h`, defined in **all three** language files
  (`LogMessages_DE.cpp`, `LogMessages_EN.cpp`, `LogMessages_FR.cpp`).
- Web UI strings: add keys to **all three** locale files (`html/locales/{de,en,fr}.json`).
- Optional features follow the pattern: `#ifdef FEATURE_X` in the module, plus empty no-op stubs
  in the `#else` branch so call sites in `main.cpp`/`System.cpp` need no `#ifdef`s.
- Web settings flow: GET = `settingsToJSON()` in `src/Web.cpp`; POST = the `doc[...]`-handler
  blocks in the same file; UI apply/submit logic in `html/management.html` (inline JS).
- Virtual RFID cards are plain 12-digit ids sent to `gRfidCardQueue`; assignments live in NVS
  namespace `rfidTags` (`gPrefsRfid`). Existing schemes: `9000000000XX` (classic virtual cards),
  `90010000XXYY` (button-matrix/NeoTrellis, x/y = 1-based coordinates).

## Session environment notes (Claude Code remote)

Real builds work in remote sessions, but PlatformIO's own Python environments ignore
`REQUESTS_CA_BUNDLE`; append the proxy CA (`/root/.ccr/ca-bundle.crt`) to the `certifi/cacert.pem`
files under `~/.platformio` and `~/.local` once, then `pio run -e complete` (first run ~8 min for
toolchain download). Feature builds: `PLATFORMIO_BUILD_FLAGS="-DNEOTRELLIS_ENABLE" pio run -e complete`.
Still run `./test/host/check.sh` - it covers all flag combinations and negative tests in seconds.
Upstream (`biologist79/ESPuino`) is readable as remote `upstream` for merges.
