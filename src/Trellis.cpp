#include <Arduino.h>
#include "settings.h"

#include "Trellis.h"

#ifdef NEOTRELLIS_ENABLE

	#include "AudioPlayer.h"
	#include "ButtonMatrix.h" // BUTTON_MATRIX_RFID_PREFIX (NeoTrellis shares the virtual RFID-card id-scheme)
	#include "Cmd.h"
	#include "Led.h"
	#include "Log.h"
	#include "Queues.h"
	#include "Rfid.h"
	#include "System.h"

	#include <Adafruit_NeoTrellis.h>
	#include <Wire.h>

	// CRGB and its HSV-conversion come from ESPuino's own LED-driver (LedDriver.h, a port of FastLED's
	// hsv2rgb_rainbow(), so the hues match the Neopixel-ring exactly). That driver is only built with
	// NEOPIXEL_ENABLE - which the NeoTrellis needs anyway as its animation-engine for the ring-overlay.
	#ifndef NEOPIXEL_ENABLE
		#error "NEOTRELLIS_ENABLE requires NEOPIXEL_ENABLE (LED-driver and animation-engine); LED_PIN may stay unconnected"
	#endif

	#ifdef BUTTON_MATRIX_ENABLE
		#error "NEOTRELLIS_ENABLE and BUTTON_MATRIX_ENABLE are mutually exclusive - the NeoTrellis replaces the PCA9555-button-matrix"
	#endif

extern TwoWire i2cBusTwo;

static Adafruit_NeoTrellis Trellis_Device(neoTrellisI2cAddress, &i2cBusTwo);
static bool Trellis_Available = false;

// Which key holds which content is learned by color, so every key keeps a *fixed* hue
constexpr uint8_t Trellis_HueStep = 256 / NEO_TRELLIS_NUM_KEYS;

// Cached "this key has an RFID-assignment"-bitmask; refreshed cyclically so assignments made in the
// webinterface become visible without a reboot
static uint16_t Trellis_AssignedMask = 0;

// The NeoTrellis replaces the Neopixel-ring, so the ring's three brightness-sliders in the
// webinterface ("Neopixel (Helligkeit)") are reused for the pad and read cyclically from NVS, so a
// change applies within a few seconds without a reboot:
//   "after power-on"  (iLedBrightness) => idle-brightness of assigned buttons
//   "atmolight-mode"  (aLedBrightness) => the other assigned buttons while playing / paused
//   "night-mode"      (nLedBrightness) => dims the whole pad while night-mode is on
static uint8_t Trellis_IdleBright = 128;
static uint8_t Trellis_OthersBright = 51;
static uint8_t Trellis_NightBright = 64;
static uint32_t Trellis_AssignedRefreshTimestamp = 0;
constexpr uint32_t Trellis_AssignedRefreshInterval = 5000; // ms

// Short red blink of a pressed button that has no RFID-assignment yet ("something reacted"-feedback)
static int16_t Trellis_BlinkKey = -1; // -1 => no blink active
static uint32_t Trellis_BlinkStartTimestamp = 0;
constexpr uint32_t Trellis_BlinkDuration = 800; // ms; with 200ms interval => two red flashes
constexpr uint32_t Trellis_BlinkInterval = 200;

// Press-highlight: a pressed *assigned* button is shown in its own color at full brightness right
// away, bridging the latency until playback has started (SD-access, playlist-generation)
static int16_t Trellis_HighlightKey = -1; // -1 => no highlight active
static uint32_t Trellis_HighlightStartTimestamp = 0;
constexpr uint32_t Trellis_HighlightTimeout = 1500; // ms (e.g. content not found => give up)

	#ifdef NEOTRELLIS_IDLE_DIP
// Idle-pattern: instead of breathing all buttons in sync (which rewrites every pixel on every
// refresh), single random buttons briefly dip in brightness. Only one pixel changes at a time and
// between two dips nothing is written at all.
static int16_t Trellis_DipKey = -1; // -1 => currently no dip
static uint32_t Trellis_DipStartTimestamp = 0;
static uint32_t Trellis_NextDipTimestamp = 0;
	#endif

// Pressing the *active* (currently playing) button doesn't restart its playlist; instead a short
// press triggers BUTTON_MATRIX_ACTIVE_SHORT (on release) and a long press BUTTON_MATRIX_ACTIVE_LONG
// (after intervalToLongPress while still pressed) - see settings.h
static int16_t Trellis_PressedActiveKey = -1; // -1 => active button currently not pressed
static uint32_t Trellis_PressStartTimestamp = 0;
static bool Trellis_LongPressFired = false;

	#ifdef NEOTRELLIS_RING_OVERLAY
// Frame mirrored from Led_Task (transient animations: volume, shutdown, error/ok, battery, ...).
// Written in Led-task-context, consumed in Trellis_Cyclic() (loop-task) - hence the critical section.
static portMUX_TYPE Trellis_MirrorMux = portMUX_INITIALIZER_UNLOCKED;
static CRGB Trellis_MirrorFrame[NEO_TRELLIS_NUM_KEYS];
static uint16_t Trellis_MirrorCount = 0;
static uint32_t Trellis_MirrorTimestamp = 0;
static bool Trellis_MirrorValid = false;
// True while Led_Task is still rendering a transient animation. As long as that holds, the overlay
// must not expire - a slow animation (e.g. the volume-bar resting between two encoder-detents) can
// easily go longer than the hold-time without pushing a new frame, which would otherwise let the
// pad-scene reappear in between and flicker back and forth.
static bool Trellis_MirrorAnimationActive = false;
// The last transient frame is held for this long before it cross-fades back to the pad-scene, so a
// short animation (e.g. one volume-step) doesn't vanish immediately
constexpr uint32_t Trellis_OverlayHold = (neoTrellisOverlayHoldMs < 500) ? 500 : neoTrellisOverlayHoldMs;

// The 12 outer pixels replace the Neopixel-ring (clockwise, starting top-left); the 4 inner ones
// continue that spiral, so ring-animations with more than 12 LEDs still look right:
//   0  1  2  3
//   4  5  6  7      outer ring: 0,1,2,3 -> 7,11,15 -> 14,13,12 -> 8,4
//   8  9 10 11      inner square (continuing clockwise): 5,6,10,9
//  12 13 14 15
static constexpr uint8_t Trellis_SpiralMap[NEO_TRELLIS_NUM_KEYS] = {
	0, 1, 2, 3, // top row (left -> right)
	7, 11, 15, // right column (top -> bottom)
	14, 13, 12, // bottom row (right -> left)
	8, 4, // left column (bottom -> top)
	5, 6, 10, 9 // inner square, continuing the spiral
};

// The map has to be a permutation of 0..15 whose first 12 entries are exactly the outer ring,
// otherwise ring-animations would be drawn wrongly (or a pixel would be written twice)
static constexpr bool Trellis_SpiralMapIsValid(void) {
	uint16_t seen = 0;
	for (uint8_t i = 0; i < NEO_TRELLIS_NUM_KEYS; i++) {
		uint8_t const key = Trellis_SpiralMap[i];
		if (key >= NEO_TRELLIS_NUM_KEYS || (seen & (1u << key))) {
			return false;
		}
		seen |= (1u << key);
		bool const isInnerPixel = (key == 5 || key == 6 || key == 9 || key == 10);
		if (isInnerPixel != (i >= 12)) {
			return false;
		}
	}
	return true;
}
static_assert(Trellis_SpiralMapIsValid(), "Trellis_SpiralMap must be a permutation of 0..15 with the four inner pixels last");
	#endif

static int16_t Trellis_GetActiveKey(void);

// Brightness is quantized so slowly changing scenes don't rewrite every pixel on every refresh
// (each changed pixel is one i2c-transaction, and too much traffic makes the pad flicker)
static uint8_t Trellis_Quantize(const uint8_t _value) {
	if (neoTrellisBrightnessStep <= 1 || _value == 0) {
		return _value;
	}
	return (uint8_t) ((_value / neoTrellisBrightnessStep) * neoTrellisBrightnessStep);
}

// Fixed rainbow color of a key at the given brightness
static CRGB Trellis_KeyColor(const uint8_t _key, const uint8_t _value) {
	CRGB color;
	color.setHSV(_key * Trellis_HueStep, 255, Trellis_Quantize(_value));
	return color;
}

// Triangle wave between _min and _max with the given period (used for breathing/pulsing)
static uint8_t Trellis_Wave(const uint32_t _now, const uint16_t _periodMs, const uint8_t _min, const uint8_t _max) {
	uint32_t const half = _periodMs / 2;
	uint32_t const phase = _now % _periodMs;
	uint32_t const ratio = (phase < half) ? (phase * 255u / half) : (255u - ((phase - half) * 255u / half));
	return _min + (uint8_t) (((uint32_t) (_max - _min) * ratio) / 255u);
}

static void Trellis_RefreshAssignedMask(void) {
	uint16_t mask = 0;
	for (uint8_t key = 0; key < NEO_TRELLIS_NUM_KEYS; key++) {
		char rfidId[cardIdStringSize];
		snprintf(rfidId, sizeof(rfidId), BUTTON_MATRIX_RFID_PREFIX "%02u%02u", (unsigned) ((key % BUTTON_MATRIX_SIZE_X) + 1u), (unsigned) ((key / BUTTON_MATRIX_SIZE_X) + 1u));
		if (gPrefsRfid.isKey(rfidId)) {
			mask |= (1u << key);
		}
	}
	Trellis_AssignedMask = mask;

	// Same NVS-keys as Led_LoadSettings(); it also writes them with defaults on boot
	Trellis_IdleBright = gPrefsSettings.getUChar("iLedBrightness", Trellis_IdleBright);
	Trellis_OthersBright = gPrefsSettings.getUChar("aLedBrightness", Trellis_OthersBright);
	Trellis_NightBright = gPrefsSettings.getUChar("nLedBrightness", Trellis_NightBright);
}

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
		Trellis_HighlightKey = evt.bit.NUM;
		Trellis_HighlightStartTimestamp = millis();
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

	Trellis_Device.pixels.setBrightness(neoTrellisBrightness);
	for (uint8_t key = 0; key < NEO_TRELLIS_NUM_KEYS; key++) {
		Trellis_Device.activateKey(key, SEESAW_KEYPAD_EDGE_RISING);
		Trellis_Device.activateKey(key, SEESAW_KEYPAD_EDGE_FALLING);
		Trellis_Device.registerCallback(key, Trellis_KeyCallback);
		Trellis_Device.pixels.setPixelColor(key, 0);
	}
	Trellis_Device.pixels.show();

	Trellis_RefreshAssignedMask();
	Trellis_AssignedRefreshTimestamp = millis();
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

	#ifdef NEOTRELLIS_RING_OVERLAY
// Transient animations are always mirrored. Playback-animations are mirrored only while the content
// was *not* started from a pad-button (NEOTRELLIS_RING_FALLBACK): then there is no button to
// represent it, so the pad simply acts as the Neopixel-ring it replaced. If a pad-button is the
// source, its own scene (pulsing key) wins instead.
static bool Trellis_IsMirroredAnimation(const LedAnimationType _animation) {
	switch (_animation) {
		case LedAnimationType::Boot:
		case LedAnimationType::Shutdown:
		case LedAnimationType::Error:
		case LedAnimationType::Ok:
		case LedAnimationType::Volume:
		case LedAnimationType::VoltageWarning:
		case LedAnimationType::BatteryMeasurement:
		case LedAnimationType::Rewind:
		case LedAnimationType::Busy:
		case LedAnimationType::Download: // MediaHub file-sync progress
			return true;

		// The rotary-encoder's seek-preview (yellow ring + blue target-cursor) is drawn by the progress-
		// animation. It is an interactive, short-lived display, so it has to reach the pad even while a
		// pad-button is playing - otherwise seeking would happen blind.
		case LedAnimationType::Progress:
			if (AudioPlayer_IsSeekPreviewActive()) {
				return true;
			}
	#ifdef NEOTRELLIS_RING_FALLBACK
			return Trellis_GetActiveKey() < 0;
	#else
			return false;
	#endif

	#ifdef NEOTRELLIS_RING_FALLBACK
		case LedAnimationType::Playlist:
		case LedAnimationType::Webstream:
		case LedAnimationType::Speech:
		case LedAnimationType::Pause:
			return Trellis_GetActiveKey() < 0;
	#endif

		default:
			return false;
	}
}

void Trellis_MirrorFromLedTask(const CRGB *frame, const int16_t count, const LedAnimationType animation) {
	if (!Trellis_Available) {
		return;
	}

	// Remember what kind of animation Led_Task is currently showing (called on every animation-step)
	bool const isTransient = Trellis_IsMirroredAnimation(animation);
	if (!isTransient) {
		uint32_t const endTimestamp = millis();
		portENTER_CRITICAL(&Trellis_MirrorMux);
		if (Trellis_MirrorAnimationActive) {
			// The animation just ended: start the hold-time from here, not from the last frame it drew
			Trellis_MirrorAnimationActive = false;
			Trellis_MirrorTimestamp = endTimestamp;
		}
		portEXIT_CRITICAL(&Trellis_MirrorMux);
		return;
	}

	if (frame == nullptr || count <= 0) {
		return;
	}

	// Copy at most as many source-pixels as we can map (larger rings get sampled down below)
	uint16_t const copyCount = (count < NEO_TRELLIS_NUM_KEYS) ? (uint16_t) count : NEO_TRELLIS_NUM_KEYS;
	CRGB scaled[NEO_TRELLIS_NUM_KEYS];
	for (uint16_t i = 0; i < copyCount; i++) {
		uint16_t const src = (count <= NEO_TRELLIS_NUM_KEYS) ? i : (uint16_t) (((uint32_t) i * count) / NEO_TRELLIS_NUM_KEYS);
		scaled[i] = frame[src];
	}

	uint32_t const now = millis();

	portENTER_CRITICAL(&Trellis_MirrorMux);
	for (uint16_t i = 0; i < copyCount; i++) {
		Trellis_MirrorFrame[i] = scaled[i];
	}
	Trellis_MirrorCount = copyCount;
	Trellis_MirrorTimestamp = now;
	Trellis_MirrorValid = true;
	Trellis_MirrorAnimationActive = true;
	portEXIT_CRITICAL(&Trellis_MirrorMux);
}

// Draws the mirrored ring-frame as spiral; returns false once the hold-time has elapsed and the
// pad-scene takes over again. The switch back is deliberately a hard cut: cross-fading would change
// all 16 pixels on every refresh, which is exactly the i2c-load that makes the pad flicker.
static bool Trellis_DrawOverlay(CRGB *_frame, const uint32_t _now) {
	CRGB mirror[NEO_TRELLIS_NUM_KEYS];
	uint16_t count;

	portENTER_CRITICAL(&Trellis_MirrorMux);
	bool valid = Trellis_MirrorValid;
	count = Trellis_MirrorCount;
	// The hold-time only starts counting once Led_Task has moved on to a non-transient animation
	if (valid && !Trellis_MirrorAnimationActive && ((_now - Trellis_MirrorTimestamp) >= Trellis_OverlayHold)) {
		Trellis_MirrorValid = false;
		valid = false;
	}
	if (valid) {
		for (uint16_t i = 0; i < count; i++) {
			mirror[i] = Trellis_MirrorFrame[i];
		}
	}
	portEXIT_CRITICAL(&Trellis_MirrorMux);

	if (!valid) {
		return false;
	}

	for (uint8_t key = 0; key < NEO_TRELLIS_NUM_KEYS; key++) {
		_frame[key] = CRGB(0, 0, 0);
	}
	for (uint16_t i = 0; i < count; i++) {
		_frame[Trellis_SpiralMap[i]] = mirror[i];
	}
	return true;
}
	#else
void Trellis_MirrorFromLedTask(const CRGB *frame, const int16_t count, const LedAnimationType animation) {
	(void) frame;
	(void) count;
	(void) animation;
}
	#endif

	#ifdef NEOTRELLIS_IDLE_DIP
// Advances the dip-state-machine: ends a running dip and schedules the next one on a random key
static void Trellis_UpdateIdleDip(const uint32_t _now) {
	if (Trellis_DipKey >= 0) {
		if ((_now - Trellis_DipStartTimestamp) >= neoTrellisDipDurationMs) {
			Trellis_DipKey = -1;
			Trellis_NextDipTimestamp = _now + neoTrellisDipMinIntervalMs + (uint32_t) (rand() % (neoTrellisDipMaxIntervalMs - neoTrellisDipMinIntervalMs + 1));
		}
		return;
	}

	if ((int32_t) (_now - Trellis_NextDipTimestamp) < 0) {
		return; // still waiting for the next dip
	}

	// Only assigned buttons wink - an empty pad stays calm
	uint8_t const assignedCount = __builtin_popcount(Trellis_AssignedMask);
	if (assignedCount == 0) {
		Trellis_NextDipTimestamp = _now + neoTrellisDipMinIntervalMs;
		return;
	}

	uint8_t nth = (uint8_t) (rand() % assignedCount);
	for (uint8_t key = 0; key < NEO_TRELLIS_NUM_KEYS; key++) {
		if (!(Trellis_AssignedMask & (1u << key))) {
			continue;
		}
		if (nth == 0) {
			Trellis_DipKey = key;
			Trellis_DipStartTimestamp = _now;
			break;
		}
		nth--;
	}
}

// Brightness of an assigned button in idle: steady, except while it is dipping
static uint8_t Trellis_IdleValue(const uint8_t _key, const uint32_t _now) {
	if (_key != Trellis_DipKey) {
		return Trellis_IdleBright;
	}

	uint32_t const elapsed = _now - Trellis_DipStartTimestamp;
	if (elapsed >= neoTrellisDipDurationMs) {
		return Trellis_IdleBright;
	}

	// Down to neoTrellisDipFloorPercent of the idle-brightness and back up again
	uint32_t const half = neoTrellisDipDurationMs / 2;
	uint32_t const ratio = (elapsed < half) ? (elapsed * 255u / half) : (255u - ((elapsed - half) * 255u / half));
	uint8_t const floor = (uint8_t) (((uint32_t) Trellis_IdleBright * neoTrellisDipFloorPercent) / 100u);
	return (uint8_t) (Trellis_IdleBright - (((uint32_t) (Trellis_IdleBright - floor) * ratio) / 255u));
}
	#else
// Alternative idle-pattern: all assigned buttons breathe in sync
static uint8_t Trellis_IdleValue(const uint8_t _key, const uint32_t _now) {
	(void) _key;
	return Trellis_Wave(_now, neoTrellisIdleBreathMs, (uint8_t) (((uint32_t) Trellis_IdleBright * neoTrellisDipFloorPercent) / 100u), Trellis_IdleBright);
}
	#endif

// Idle / playback / pause scene: every key keeps its fixed rainbow-hue, only brightness varies
static void Trellis_DrawScene(CRGB *_frame, const uint32_t _now, const int16_t _activeKey) {
	bool const paused = gPlayProperties.pausePlay;

	for (uint8_t key = 0; key < NEO_TRELLIS_NUM_KEYS; key++) {
		bool const assigned = (Trellis_AssignedMask & (1u << key)) != 0;
		uint8_t value;

		if (_activeKey < 0) {
			// Idle: assigned keys show the idle-pattern, unassigned ones just glow faintly
			value = assigned ? Trellis_IdleValue(key, _now) : neoTrellisIdleUnassignedDim;
		} else if (key == _activeKey) {
			// Playing: pulse gently. Paused: static, but clearly brighter than the other keys.
			value = paused ? neoTrellisPauseActiveBright : Trellis_Wave(_now, neoTrellisPulseMs, neoTrellisPulseFloor, 255);
		} else {
			value = assigned ? Trellis_OthersBright : 0;
		}

		_frame[key] = (value > 0) ? Trellis_KeyColor(key, value) : CRGB(0, 0, 0);
	}
}

void Trellis_Cyclic(void) {
	if (!Trellis_Available) {
		return;
	}

	static uint32_t lastReadTimestamp = 0;
	static uint32_t lastLedTimestamp = 0;
	static CRGB lastSent[NEO_TRELLIS_NUM_KEYS];
	static bool lastSentValid = false;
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

	if (currentTimestamp - lastLedTimestamp < neoTrellisLedIntervalMs) {
		return;
	}
	lastLedTimestamp = currentTimestamp;

	if (currentTimestamp - Trellis_AssignedRefreshTimestamp >= Trellis_AssignedRefreshInterval) {
		Trellis_AssignedRefreshTimestamp = currentTimestamp;
		Trellis_RefreshAssignedMask();
	}

	int16_t const activeKey = Trellis_GetActiveKey();

	#ifdef NEOTRELLIS_IDLE_DIP
	if (activeKey < 0) {
		Trellis_UpdateIdleDip(currentTimestamp);
	} else {
		Trellis_DipKey = -1;
	}
	#endif

	// Expire the press-highlight once its content actually plays (or it never started)
	if (Trellis_HighlightKey >= 0 && (activeKey == Trellis_HighlightKey || (currentTimestamp - Trellis_HighlightStartTimestamp) >= Trellis_HighlightTimeout)) {
		Trellis_HighlightKey = -1;
	}
	if (Trellis_BlinkKey >= 0 && (currentTimestamp - Trellis_BlinkStartTimestamp) >= Trellis_BlinkDuration) {
		Trellis_BlinkKey = -1;
	}

	// Build the frame layer by layer (top layer wins)
	CRGB frame[NEO_TRELLIS_NUM_KEYS];
	bool overlayActive = false;
	#ifdef NEOTRELLIS_RING_OVERLAY
	// A transient ring-animation covers the whole pad while it is held
	overlayActive = Trellis_DrawOverlay(frame, currentTimestamp);
	#endif
	if (!overlayActive) {
		Trellis_DrawScene(frame, currentTimestamp, activeKey);
		if (Trellis_HighlightKey >= 0) {
			frame[Trellis_HighlightKey] = Trellis_KeyColor(Trellis_HighlightKey, 255);
		}
		if (Trellis_BlinkKey >= 0) {
			bool const blinkOn = (((currentTimestamp - Trellis_BlinkStartTimestamp) / Trellis_BlinkInterval) % 2) == 0;
			frame[Trellis_BlinkKey] = blinkOn ? CRGB(255, 0, 0) : CRGB(0, 0, 0);
		}
	}

	// Night-mode dims the whole pad (scene and ring-overlay alike) with the night-mode-slider, just
	// like it dims the Neopixel-ring
	if (System_GetNightmode()) {
		for (uint8_t key = 0; key < NEO_TRELLIS_NUM_KEYS; key++) {
			frame[key].nscale8(Trellis_NightBright);
		}
	}

	// Only push pixels that actually changed (keeps i2c-traffic low; audio has priority) and at most
	// neoTrellisMaxWritesPerRefresh of them, so a slowly drifting scene can't stall the main loop.
	// The cursor makes the next refresh continue where this one stopped.
	// Switching between the pad-scene and the ring-overlay changes *every* pixel at once, though: that
	// has to go out in one piece, otherwise leftovers of the previous image stay mixed into the new
	// one (and with a running animation pushing new frames it would never converge at all).
	static uint8_t writeCursor = 0;
	static bool lastOverlayActive = false;
	bool const sourceChanged = (overlayActive != lastOverlayActive);
	lastOverlayActive = overlayActive;

	uint8_t const startCursor = writeCursor; // fixed for this pass; writeCursor is advanced below
	uint8_t writesLeft = (neoTrellisMaxWritesPerRefresh == 0 || sourceChanged) ? NEO_TRELLIS_NUM_KEYS : neoTrellisMaxWritesPerRefresh;
	bool changed = false;

	for (uint8_t i = 0; i < NEO_TRELLIS_NUM_KEYS && writesLeft > 0; i++) {
		uint8_t const key = (uint8_t) ((startCursor + i) % NEO_TRELLIS_NUM_KEYS);
		if (lastSentValid && lastSent[key].r == frame[key].r && lastSent[key].g == frame[key].g && lastSent[key].b == frame[key].b) {
			continue;
		}
		Trellis_Device.pixels.setPixelColor(key, seesaw_NeoPixel::Color(frame[key].r, frame[key].g, frame[key].b));
		lastSent[key] = frame[key];
		writesLeft--;
		changed = true;
		writeCursor = (uint8_t) ((key + 1) % NEO_TRELLIS_NUM_KEYS);
	}
	lastSentValid = true;
	if (changed) {
		Trellis_Device.pixels.show();
	}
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

void Trellis_MirrorFromLedTask(const CRGB *frame, const int16_t count, const LedAnimationType animation) {
	(void) frame;
	(void) count;
	(void) animation;
}

#endif
