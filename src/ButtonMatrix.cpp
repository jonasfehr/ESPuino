#include <Arduino.h>
#include "settings.h"

#include "ButtonMatrix.h"

#ifdef BUTTON_MATRIX_ENABLE

	#include "Log.h"
	#include "Port.h"
	#include "Queues.h"
	#include "Rfid.h"
	#include "System.h"

static_assert(BUTTON_MATRIX_SIZE_X >= 1 && BUTTON_MATRIX_SIZE_X <= 4, "BUTTON_MATRIX_SIZE_X must be 1..4");
static_assert(BUTTON_MATRIX_SIZE_Y >= 1 && BUTTON_MATRIX_SIZE_Y <= 4, "BUTTON_MATRIX_SIZE_Y must be 1..4");

// Every button is wired directly to its own channel of the matrix-PCA9555 (no matrix-scanning),
// so a cell is simply "pressed" if its channel reads LOW. A (debounced) falling edge triggers
// the virtual RFID-card of the cell's coordinate; playback is configured via the normal
// RFID-assignment in the webinterface.
static bool ButtonMatrix_LastState[BUTTON_MATRIX_SIZE_Y][BUTTON_MATRIX_SIZE_X];
static unsigned long ButtonMatrix_LastPressTimestamp[BUTTON_MATRIX_SIZE_Y][BUTTON_MATRIX_SIZE_X];

void ButtonMatrix_Init(void) {
	for (uint8_t y = 0; y < BUTTON_MATRIX_SIZE_Y; y++) {
		for (uint8_t x = 0; x < BUTTON_MATRIX_SIZE_X; x++) {
			ButtonMatrix_LastState[y][x] = true; // true => not pressed (like digitalRead)
			ButtonMatrix_LastPressTimestamp[y][x] = 0;
		}
	}

	// After wakeup from deepsleep: if a matrix-button is (still) pressed, directly trigger its
	// virtual RFID-card. Port_Init() has just read the input-registers, so this catches buttons
	// that are kept pressed while waking up. With a PCAL9555A (BUTTON_MATRIX_PCAL9555A) the press
	// is latched by the chip, so it's even caught if the button was released during boot.
	esp_sleep_wakeup_cause_t const wakeupCause = esp_sleep_get_wakeup_cause();
	if (wakeupCause != ESP_SLEEP_WAKEUP_EXT0 && wakeupCause != ESP_SLEEP_WAKEUP_EXT1) {
		return;
	}

	bool wakePressHandled = false;
	unsigned long currentTimestamp = millis();
	for (uint8_t y = 0; y < BUTTON_MATRIX_SIZE_Y; y++) {
		for (uint8_t x = 0; x < BUTTON_MATRIX_SIZE_X; x++) {
			if (Port_Read(buttonMatrixChannels[y][x])) {
				continue;
			}
			// Mark every pressed cell as already-handled so ButtonMatrix_Cyclic() doesn't fire again
			ButtonMatrix_LastState[y][x] = false;
			ButtonMatrix_LastPressTimestamp[y][x] = currentTimestamp;

			// Only the first pressed cell triggers playback (rfid-queue holds one element anyway)
			if (!wakePressHandled) {
				wakePressHandled = true;
				char rfidId[cardIdStringSize];
				snprintf(rfidId, sizeof(rfidId), BUTTON_MATRIX_RFID_PREFIX "%02u%02u", (unsigned) (x + 1u), (unsigned) (y + 1u));
				Log_Printf(LOGLEVEL_NOTICE, buttonMatrixWakePress, x + 1u, y + 1u, rfidId);
				xQueueSend(gRfidCardQueue, rfidId, 0);
			}
		}
	}
}

void ButtonMatrix_Cyclic(void) {
	if (System_AreControlsLocked()) {
		return;
	}

	unsigned long currentTimestamp = millis();

	for (uint8_t y = 0; y < BUTTON_MATRIX_SIZE_Y; y++) {
		for (uint8_t x = 0; x < BUTTON_MATRIX_SIZE_X; x++) {
			bool const notPressed = Port_Read(buttonMatrixChannels[y][x]);

			if (!notPressed && ButtonMatrix_LastState[y][x] && ((currentTimestamp - ButtonMatrix_LastPressTimestamp[y][x]) > buttonDebounceInterval)) {
				ButtonMatrix_LastPressTimestamp[y][x] = currentTimestamp;

				char rfidId[cardIdStringSize];
				snprintf(rfidId, sizeof(rfidId), BUTTON_MATRIX_RFID_PREFIX "%02u%02u", (unsigned) (x + 1u), (unsigned) (y + 1u));
				Log_Printf(LOGLEVEL_NOTICE, buttonMatrixPressDetected, x + 1u, y + 1u, rfidId);
				xQueueSend(gRfidCardQueue, rfidId, 0);
			}

			ButtonMatrix_LastState[y][x] = notPressed;
		}
	}
}

#else

// Feature disabled: keep no-op stubs so callers don't need #ifdefs
void ButtonMatrix_Init(void) {
}

void ButtonMatrix_Cyclic(void) {
}

#endif
