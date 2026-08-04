# Adafruit seesaw Library (trimmed vendored copy)

Source: https://github.com/adafruit/Adafruit_Seesaw (v1.7.9, BSD license - see file headers).

Only the files needed for the ESPuino NeoTrellis support (`NEOTRELLIS_ENABLE`) are included:
seesaw core, `Adafruit_NeoTrellis` and `seesaw_neopixel`.

## Why vendored instead of `lib_deps`?

The registry package declares `depends=Adafruit BusIO, Adafruit ST7735 and ST7789 Library`
(the display library is only needed for the seesaw TFT-wing examples). The ST7735 library in
turn depends on the plain Arduino `SD` library, which is AVR-only. PlatformIO installs that
`SD @ 1.x` into `.pio/libdeps/`, where it shadows the ESP32 core `SD` library and breaks the
whole build (`Sd2PinMap.h: #error Architecture or board not supported` + ambiguous `File` in
ESP32-audioI2S). This vendored copy depends on `Adafruit BusIO` only.

When updating: copy the six source files from a newer upstream release and keep this
`library.json` (with its trimmed dependency list).
