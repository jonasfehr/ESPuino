#include <Arduino.h>
#include "settings.h"

#include "Trellis.h"

#ifdef NEOTRELLIS_ENABLE

	#include "AudioPlayer.h"
	#include "ButtonMatrix.h" // BUTTON_MATRIX_RFID_PREFIX (NeoTrellis shares the virtual RFID-card id-scheme)
	#include "Cmd.h"
	#include "Log.h"
	#include "Queues.h"
	#include "Rfid.h"
	#include "System.h"

	#include <Adafruit_NeoTrellis.h>
	#include <FastLED.h> // Only used for CHSV -> CRGB conversion (same rainbow-hue as the Neopixel-ring)
	#include <Wire.h>

	#ifdef BUTTON_MATRIX_ENABLE
		#error "NEOTRELLIS_ENABLE and BUTTON_MATRIX_ENABLE are mutually exclusive - the NeoTrellis replaces the PCA9555-button-matrix"
	#endif

// Fallbacks if NEOPIXEL_ENABLE isn't compiled in (same values as the Neopixel-defaults)
	#ifndef PROGRESS_HUE_START
		#define PROGRESS_HUE_START 85
	#endif
	#ifndef PROGRESS_HUE_END
		#define PROGRESS_HUE_END -1
	#endif

extern TwoWire i2cBusTwo;

static Adafruit_NeoTrellis Trellis_Device(neoTrellisI2cAddress, &i2cBusTwo);
static bool Trellis_Available = false;
static int16_t Trellis_ActiveKey = -1; // Key (0..15) whose pixel is currently lit; -1 => all off
static uint8_t Trellis_ActiveHue = 0;
static int16_t Trellis_HueStart = PROGRESS_HUE_START; // Runtime-values (webinterface) win over defines,
static int16_t Trellis_HueEnd = PROGRESS_HUE_END; // exactly like the Neopixel-ring does it

// Short red blink of a pressed button that has no RFID-assignment yet ("something reacted"-feedback)
static int16_t Trellis_BlinkKey = -1; // -1 => no blink active
static uint32_t Trellis_BlinkStartTimestamp = 0;
constexpr uint32_t Trellis_BlinkDuration = 600; // ms; with 150ms interval => two red flashes
constexpr uint32_t Trellis_BlinkInterval = 150;

// Pressing the *active* (currently playing) button doesn't restart its playlist; instead a short
// press triggers BUTTON_MATRIX_ACTIVE_SHORT (on release) and a long press BUTTON_MATRIX_ACTIVE_LONG
// (after intervalToLongPress while still pressed) - see settings.h
static int16_t Trellis_PressedActiveKey = -1; // -1 => active button currently not pressed
static uint32_t Trellis_PressStartTimestamp = 0;
static bool Trellis_LongPressFired = false;

// White flash of a pressed *assigned* button: lights up immediately to bridge the latency until
// playback has started (SD-access, playlist-generation); replaced by the normal playback-color as
// soon as the button becomes the active one, or cleared after a timeout (e.g. content not found)
static int16_t Trellis_FlashKey = -1; // -1 => no flash active
static uint32_t Trellis_FlashStartTimestamp = 0;
constexpr uint32_t Trellis_FlashTimeout = 1500; // ms

static int16_t Trellis_GetActiveKey(void);

// Called by Trellis_Device.read() for every key-event
static TrellisCallback Trellis_KeyCallback(keyEvent evt) {
	if (System_AreControlsLocked()) {
		Trellis_PressedActiveKey = -1;
		return 0;
	}

	if (evt.bit.EDGE == SEESAW_KEYPAD_EDGE_FALLING) {
		// Release of the active button: short press => configured short-action
		if (evt.bit.NUM == Trellis_PressedActiveKey) {
			if (!Trellis_LongPressFired && (millis() - Trellis_PressStartTimestamp) < intervalToLongPress) {
				Cmd_Action(BUTTON_MATRIX_ACTIVE_SHORT);
			}
			Trellis_PressedActiveKey = -1;
		}
		return 0;
	}

	if (evt.bit.EDGE != SEESAW_KEYPAD_EDGE_RISING) {
		return 0;
	}

	// Press of the *active* button: don't restart its playlist - wait for release (short) or
	// intervalToLongPress (long, handled in Trellis_Cyclic()) instead
	if (evt.bit.NUM == Trellis_GetActiveKey()) {
		Trellis_PressedActiveKey = evt.bit.NUM;
		Trellis_PressStartTimestamp = millis();
		Trellis_LongPressFired = false;
		return 0;
	}

	uint8_t const x = evt.bit.NUM % BUTTON_MATRIX_SIZE_X;
	uint8_t const y = evt.bit.NUM / BUTTON_MATRIX_SIZE_X;

	char rfidId[cardIdStringSize];
	snprintf(rfidId, sizeof(rfidId), BUTTON_MATRIX_RFID_PREFIX "%02u%02u", (unsigned) (x + 1u), (unsigned) (y + 1u));
	Log_Printf(LOGLEVEL_NOTICE, buttonMatrixPressDetected, x + 1u, y + 1u, rfidId);

	// No RFID-assignment for this button yet: blink its pixel red shortly as feedback. The id is
	// still sent to the queue, so the webinterface's id-field gets auto-filled for easy assignment.
	if (!gPrefsRfid.isKey(rfidId)) {
		Trellis_BlinkKey = evt.bit.NUM;
		Trellis_BlinkStartTimestamp = millis();
	} else {
		// Assigned button: flash its pixel white right away as immediate feedback (playback-start
		// takes a moment); the normal playback-color takes over once the card is actually playing
		Trellis_FlashKey = evt.bit.NUM;
		Trellis_FlashStartTimestamp = millis();
		Trellis_Device.pixels.setPixelColor(evt.bit.NUM, seesaw_NeoPixel::Color(255, 255, 255));
		Trellis_Device.pixels.show();
	}

	xQueueSend(gRfidCardQueue, rfidId, 0);

	return 0;
}

void Trellis_Init(void) {
	if (!Trellis_Device.begin(neoTrellisI2cAddress)) {
		Log_Println(neoTrellisNotFound, LOGLEVEL_ERROR);
		return;
	}
	Trellis_Available = true;
	Log_Println(neoTrellisFound, LOGLEVEL_NOTICE);

	Trellis_HueStart = gPrefsSettings.getShort("hueStart", PROGRESS_HUE_START);
	Trellis_HueEnd = gPrefsSettings.getShort("hueEnd", PROGRESS_HUE_END);

	Trellis_Device.pixels.setBrightness(neoTrellisBrightness);
	for (uint8_t key = 0; key < NEO_TRELLIS_NUM_KEYS; key++) {
		Trellis_Device.activateKey(key, SEESAW_KEYPAD_EDGE_RISING);
		Trellis_Device.activateKey(key, SEESAW_KEYPAD_EDGE_FALLING);
		Trellis_Device.registerCallback(key, Trellis_KeyCallback);
		Trellis_Device.pixels.setPixelColor(key, 0);
	}
	Trellis_Device.pixels.show();
}

// Returns the key (0..15) of the virtual matrix-RFID-card that is currently playing, or -1
static int16_t Trellis_GetActiveKey(void) {
	if (gPlayProperties.playMode == NO_PLAYLIST || gPlayProperties.playlistFinished) {
		return -1;
	}
	if (strncmp(gPlayProperties.playRfidTag, BUTTON_MATRIX_RFID_PREFIX, strlen(BUTTON_MATRIX_RFID_PREFIX)) != 0) {
		return -1; // Playback was not started by a matrix-button
	}

	// Parse coordinate from id-scheme 90010000XXYY
	const char *coord = gPlayProperties.playRfidTag + strlen(BUTTON_MATRIX_RFID_PREFIX);
	uint8_t const x = (coord[0] - '0') * 10 + (coord[1] - '0');
	uint8_t const y = (coord[2] - '0') * 10 + (coord[3] - '0');
	if (x < 1 || x > BUTTON_MATRIX_SIZE_X || y < 1 || y > BUTTON_MATRIX_SIZE_Y) {
		return -1;
	}
	return (y - 1) * BUTTON_MATRIX_SIZE_X + (x - 1);
}

void Trellis_Cyclic(void) {
	if (!Trellis_Available) {
		return;
	}

	static uint32_t lastReadTimestamp = 0;
	static uint32_t lastLedTimestamp = 0;
	uint32_t const currentTimestamp = millis();

	// Process key-events (seesaw buffers them; ~20ms cadence as recommended by Adafruit)
	if (currentTimestamp - lastReadTimestamp >= 20) {
		lastReadTimestamp = currentTimestamp;
		Trellis_Device.read();
	}

	// Long press on the active button fires while still pressed (like the regular buttons do)
	if (Trellis_PressedActiveKey >= 0 && !Trellis_LongPressFired && (currentTimestamp - Trellis_PressStartTimestamp) >= intervalToLongPress) {
		Trellis_LongPressFired = true;
		Cmd_Action(BUTTON_MATRIX_ACTIVE_LONG);
	}

	// Red blink of an unassigned button takes precedence over the normal LED-update
	if (Trellis_BlinkKey >= 0) {
		static int8_t lastBlinkPhase = -1;
		uint32_t const elapsed = currentTimestamp - Trellis_BlinkStartTimestamp;
		if (elapsed >= Trellis_BlinkDuration) {
			Trellis_BlinkKey = -1;
			lastBlinkPhase = -1;
			Trellis_ActiveKey = -2; // force full redraw below (clears the blink-pixel again)
		} else {
			int8_t const blinkPhase = (elapsed / Trellis_BlinkInterval) % 2; // 0 => red, 1 => off
			if (blinkPhase != lastBlinkPhase) {
				lastBlinkPhase = blinkPhase;
				Trellis_Device.pixels.setPixelColor(Trellis_BlinkKey, (blinkPhase == 0) ? seesaw_NeoPixel::Color(255, 0, 0) : 0);
				Trellis_Device.pixels.show();
			}
			return;
		}
	}

	// White press-flash: keep the pixel lit until the pressed card is actually playing (then the
	// normal update below takes over) or until the timeout elapsed (e.g. content not found)
	if (Trellis_FlashKey >= 0) {
		if (Trellis_GetActiveKey() == Trellis_FlashKey || (currentTimestamp - Trellis_FlashStartTimestamp) >= Trellis_FlashTimeout) {
			Trellis_FlashKey = -1;
			Trellis_ActiveKey = -2; // force full redraw below (clears the flash-pixel or recolors it)
		} else {
			return;
		}
	}

	// Update LED: only the active button is lit; color follows playback-position (hueStart -> hueEnd)
	if (currentTimestamp - lastLedTimestamp < 250) {
		return;
	}
	lastLedTimestamp = currentTimestamp;

	int16_t const activeKey = Trellis_GetActiveKey();
	uint8_t const hue = (uint8_t) (Trellis_HueStart + (((float) Trellis_HueEnd - (float) Trellis_HueStart) / 100.0f) * gPlayProperties.currentRelPos);

	if (activeKey == Trellis_ActiveKey && (activeKey < 0 || hue == Trellis_ActiveHue)) {
		return; // nothing changed
	}

	if (activeKey != Trellis_ActiveKey) {
		// On change: clear all pixels first, then light only the active one
		for (uint8_t key = 0; key < NEO_TRELLIS_NUM_KEYS; key++) {
			Trellis_Device.pixels.setPixelColor(key, 0);
		}
	}
	if (activeKey >= 0) {
		CRGB const rgb = CHSV(hue, 255, 255); // same rainbow-conversion as setHue() on the Neopixel-ring
		Trellis_Device.pixels.setPixelColor(activeKey, seesaw_NeoPixel::Color(rgb.r, rgb.g, rgb.b));
	}
	Trellis_Device.pixels.show();

	Trellis_ActiveKey = activeKey;
	Trellis_ActiveHue = hue;
}

// Blank all pixels (called before deepsleep/restart)
void Trellis_Exit(void) {
	if (!Trellis_Available) {
		return;
	}
	for (uint8_t key = 0; key < NEO_TRELLIS_NUM_KEYS; key++) {
		Trellis_Device.pixels.setPixelColor(key, 0);
	}
	Trellis_Device.pixels.show();
}

#else

// Feature disabled: keep no-op stubs so callers don't need #ifdefs
void Trellis_Init(void) {
}

void Trellis_Cyclic(void) {
}

void Trellis_Exit(void) {
}

#endif
