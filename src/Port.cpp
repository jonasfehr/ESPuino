#include <Arduino.h>
#include "settings.h"

#include "Port.h"

#include "Log.h"
#include "System.h"

#include <Wire.h>

// Infos:
// PCA9555 has 16 channels that are subdivided into 2 ports with 8 channels each.
// Every channels is represented by a bit.
// Examples for ESPuino-configuration:
// 100 => port 0 channel/bit 0
// 107 => port 0 channel/bit 7
// 108 => port 1 channel/bit 0
// 115 => port 1 channel/bit 7

#if defined(PORT_EXPANDER_ENABLE) || defined(BUTTON_MATRIX_ENABLE)
extern TwoWire i2cBusTwo;
#endif

#ifdef PORT_EXPANDER_ENABLE
uint8_t Port_ExpanderPortsInputChannelStatus[2];
static uint8_t Port_ExpanderPortsOutputChannelStatus[2]; // Stores current configuration of output-channels locally
void Port_ExpanderHandler(void);
uint8_t Port_ChannelToBit(const uint8_t _channel);
void Port_WriteInitMaskForOutputChannels(void);
void Port_Test(void);

	#if (PE_INTERRUPT_PIN >= 0 && PE_INTERRUPT_PIN <= MAX_GPIO)
		#define PE_INTERRUPT_PIN_ENABLE
void IRAM_ATTR PORT_ExpanderISR(void);
bool Port_AllowReadFromPortExpander = false;
	#endif
#endif

#ifdef BUTTON_MATRIX_ENABLE
uint8_t Port_MatrixInputChannelStatus[2] = {0xFF, 0xFF}; // 0xFF => nothing pressed (until first readout)
void Port_MatrixExpanderHandler(void);
void Port_MatrixTest(void);

	#if defined(BM_INTERRUPT_PIN) && (BM_INTERRUPT_PIN >= 0 && BM_INTERRUPT_PIN <= MAX_GPIO)
		#define BM_INTERRUPT_PIN_ENABLE
void IRAM_ATTR PORT_MatrixExpanderISR(void);
bool Port_AllowReadFromMatrixExpander = false;
	#endif

	#ifdef BM_INTERRUPT_CHANNEL
// Channel (100..115) of the first port-expander the matrix-PCA9555's INT-line is chained to.
// BM_INTERRUPT_CHANNEL is only the default; can be changed at runtime via webinterface (stored in NVS).
static uint8_t Port_MatrixInterruptChannel = BM_INTERRUPT_CHANNEL;
	#endif

	#ifdef BUTTON_MATRIX_PCAL9555A
static void Port_MatrixConfigurePcal9555a(void);
	#endif

	#if defined(BM_INTERRUPT_PIN_ENABLE) && defined(BM_INTERRUPT_CHANNEL)
		#error "BM_INTERRUPT_PIN and BM_INTERRUPT_CHANNEL are mutually exclusive - please enable only one of them"
	#endif
	#if defined(BM_INTERRUPT_CHANNEL) && !defined(PORT_EXPANDER_ENABLE)
		#error "BM_INTERRUPT_CHANNEL requires PORT_EXPANDER_ENABLE (INT-line is chained to the first port-expander)"
	#endif
#endif

void Port_Init(void) {
#ifdef PORT_EXPANDER_ENABLE
	Port_Test();
	Port_WriteInitMaskForOutputChannels();
#endif

#ifdef BUTTON_MATRIX_ENABLE
	Port_MatrixTest();
	#ifdef BUTTON_MATRIX_PCAL9555A
	Port_MatrixConfigurePcal9555a();
	#endif
#endif

#ifdef PE_INTERRUPT_PIN_ENABLE
	pinMode(PE_INTERRUPT_PIN, INPUT_PULLUP);
	// ISR gets enabled in Port_ExpanderHandler()
	Log_Println(portExpanderInterruptEnabled, LOGLEVEL_NOTICE);
#endif

#ifdef BM_INTERRUPT_PIN_ENABLE
	pinMode(BM_INTERRUPT_PIN, INPUT_PULLUP);
	// ISR gets enabled in Port_MatrixExpanderHandler()
	Log_Println(buttonMatrixInterruptEnabled, LOGLEVEL_NOTICE);
#endif

#ifdef PORT_EXPANDER_ENABLE
	Port_AllowReadFromPortExpander = true;
	Port_ExpanderHandler();
#endif

#ifdef BUTTON_MATRIX_ENABLE
	#ifdef BM_INTERRUPT_PIN_ENABLE
	Port_AllowReadFromMatrixExpander = true;
	#endif
	#ifdef BM_INTERRUPT_CHANNEL
	Port_SetMatrixInterruptChannel(gPrefsSettings.getUChar("matrixIntCh", BM_INTERRUPT_CHANNEL));
	Log_Println(buttonMatrixInterruptEnabled, LOGLEVEL_NOTICE);
	#endif
	Port_MatrixExpanderHandler();
#endif
}

void Port_Cyclic(void) {
#ifdef PORT_EXPANDER_ENABLE
	Port_ExpanderHandler();
#endif

#ifdef BUTTON_MATRIX_ENABLE
	Port_MatrixExpanderHandler();
#endif
}

// Wrapper: reads from GPIOs (via digitalRead()) or from port-expander (if enabled)
// Behaviour like digitalRead(): returns true if not pressed and false if pressed
bool Port_Read(const uint8_t _channel) {
	switch (_channel) {
		case 0 ... MAX_GPIO: // GPIO
			return digitalRead(_channel);

#ifdef PORT_EXPANDER_ENABLE
		case 100 ... 107: // Port-expander (port 0)
			return (Port_ExpanderPortsInputChannelStatus[0] & (1 << (_channel - 100))); // Remove offset 100 (return false if pressed)

		case 108 ... 115: // Port-expander (port 1)
			return (Port_ExpanderPortsInputChannelStatus[1] & (1 << (_channel - 108))); // Remove offset 100 + 8 (return false if pressed)

#endif

#ifdef BUTTON_MATRIX_ENABLE
		case 200 ... 207: // Button-matrix-expander (port 0)
			return (Port_MatrixInputChannelStatus[0] & (1 << (_channel - 200)));

		case 208 ... 215: // Button-matrix-expander (port 1)
			return (Port_MatrixInputChannelStatus[1] & (1 << (_channel - 208)));

#endif

		default: // Everything else (doesn't make sense at all) isn't supposed to be pressed
			return true;
	}
}

// Configures OUTPUT-mode for GPIOs (non port-expander)
// Output-mode for port-channels is done via Port_WriteInitMaskForOutputChannels()
void Port_Write(const uint8_t _channel, const bool _newState, const bool _initGpio) {
#ifdef GPIO_PA_EN
	if (_channel == GPIO_PA_EN) {
		if (_newState) {
			Log_Println(paOn, LOGLEVEL_NOTICE);
		} else {
			Log_Println(paOff, LOGLEVEL_NOTICE);
		}
	}
#endif

#ifdef GPIO_HP_EN
	if (_channel == GPIO_HP_EN) {
		if (_newState) {
			Log_Println(hpOn, LOGLEVEL_NOTICE);
		} else {
			Log_Println(hpOff, LOGLEVEL_NOTICE);
		}
	}
#endif

	// Make init only for GPIO but not for PE (because PE is already done earlier)
	if (_initGpio) {
		if (_channel <= MAX_GPIO) {
			pinMode(_channel, OUTPUT);
		}
	}

	switch (_channel) {
		case 0 ... MAX_GPIO: { // GPIO
			digitalWrite(_channel, _newState);
			break;
		}

#ifdef PORT_EXPANDER_ENABLE
		case 100 ... 115: {
			uint8_t portOffset = 0;
			if (_channel >= 108 && _channel <= 115) {
				portOffset = 1;
			}

			uint8_t oldPortBitmask = Port_ExpanderPortsOutputChannelStatus[portOffset];
			uint8_t newPortBitmask;

			i2cBusTwo.beginTransmission(expanderI2cAddress);
			i2cBusTwo.write(0x02); // Pointer to output configuration-register
			if (_newState) {
				newPortBitmask = (oldPortBitmask | (1 << Port_ChannelToBit(_channel)));
				Port_ExpanderPortsOutputChannelStatus[portOffset] = newPortBitmask; // Write back new status
			} else {
				newPortBitmask = (oldPortBitmask & ~(1 << Port_ChannelToBit(_channel)));
				Port_ExpanderPortsOutputChannelStatus[portOffset] = newPortBitmask; // Write back new status
			}
			i2cBusTwo.write(Port_ExpanderPortsOutputChannelStatus[0]);
			i2cBusTwo.write(Port_ExpanderPortsOutputChannelStatus[1]);
			i2cBusTwo.endTransmission();
			break;
		}
#endif

		default: {
			break;
		}
	}
}

#ifdef PORT_EXPANDER_ENABLE
// Translates digitalWrite-style "GPIO" to bit
uint8_t Port_ChannelToBit(const uint8_t _channel) {
	if (_channel >= 100 && _channel <= 115) {
		return (_channel - 100) % 8;
	} else {
		return 255; // not valid!
	}
}

// Writes initial port-configuration (I/O) for port-expander PCA9555
// If no output-channel is necessary, nothing has to be configured as all channels are in input-mode as per default (255)
// So every bit representing an output-channel needs to be set to 0.
void Port_WriteInitMaskForOutputChannels(void) {
	const uint8_t portBaseValueBitMask = 255;
	const uint8_t portsToWrite = 2;
	uint8_t OutputBitMaskInOutAsPerPort[portsToWrite] = {portBaseValueBitMask, portBaseValueBitMask}; // 255 => all channels set to input; [0]: port0, [1]: port1

	// init status cache with values from HW
	i2cBusTwo.beginTransmission(expanderI2cAddress);
	i2cBusTwo.write(0x02); // Pointer to first output-register
	i2cBusTwo.endTransmission(false);
	i2cBusTwo.requestFrom(expanderI2cAddress, static_cast<size_t>(portsToWrite), true); // ...and read the contents
	if (i2cBusTwo.available() == portsToWrite) {
		for (uint8_t i = 0; i < portsToWrite; i++) {
			Port_ExpanderPortsOutputChannelStatus[i] = i2cBusTwo.read();
		}
	}

	#ifdef GPIO_PA_EN // Set as output to enable/disable amp for loudspeaker
	if (GPIO_PA_EN >= 100 && GPIO_PA_EN <= 107) {
		// Bits of channels to be configured as input are 1 by default.
		// So in order to change I/O-direction to output we need to set those bits to 0.
		OutputBitMaskInOutAsPerPort[0] &= ~(1 << Port_ChannelToBit(GPIO_PA_EN));
	} else if (GPIO_PA_EN >= 108 && GPIO_PA_EN <= 115) {
		OutputBitMaskInOutAsPerPort[1] &= ~(1 << Port_ChannelToBit(GPIO_PA_EN));
	}
	#endif

	#ifdef GPIO_HP_EN // Set as output to enable/disable amp for headphones
	if (GPIO_HP_EN >= 100 && GPIO_HP_EN <= 107) {
		OutputBitMaskInOutAsPerPort[0] &= ~(1 << Port_ChannelToBit(GPIO_HP_EN));
	} else if (GPIO_HP_EN >= 108 && GPIO_HP_EN <= 115) {
		OutputBitMaskInOutAsPerPort[1] &= ~(1 << Port_ChannelToBit(GPIO_HP_EN));
	}
	#endif

	#ifdef POWER // Set as output to trigger mosfet/power-pin for powering peripherals. Hint: logic is inverted if INVERT_POWER is enabled.
	if (POWER >= 100 && POWER <= 107) {
		OutputBitMaskInOutAsPerPort[0] &= ~(1 << Port_ChannelToBit(POWER));
	} else if (POWER >= 108 && POWER <= 115) {
		OutputBitMaskInOutAsPerPort[1] &= ~(1 << Port_ChannelToBit(POWER));
	}
	#endif

	#ifdef BUTTONS_LED
	if (BUTTONS_LED >= 100 && BUTTONS_LED <= 107) {
		OutputBitMaskInOutAsPerPort[0] &= ~(1 << Port_ChannelToBit(BUTTONS_LED));
	} else if (BUTTONS_LED >= 108 && BUTTONS_LED <= 115) {
		OutputBitMaskInOutAsPerPort[1] &= ~(1 << Port_ChannelToBit(BUTTONS_LED));
	}
	#endif

	// Only change port-config if necessary (at least bitmask changed from base-default for one port)
	if ((OutputBitMaskInOutAsPerPort[0] != portBaseValueBitMask) || (OutputBitMaskInOutAsPerPort[1] != portBaseValueBitMask)) {
		// all outputs to LOW
		Port_ExpanderPortsOutputChannelStatus[0] &= OutputBitMaskInOutAsPerPort[0];
		Port_ExpanderPortsOutputChannelStatus[1] &= OutputBitMaskInOutAsPerPort[1];

		i2cBusTwo.beginTransmission(expanderI2cAddress);
		i2cBusTwo.write(0x06); // Pointer to configuration of input/output
		for (uint8_t i = 0; i < portsToWrite; i++) {
			i2cBusTwo.write(OutputBitMaskInOutAsPerPort[i]);
			// Serial.printf("Register %u - Mask: %u\n", 0x06+i, OutputBitMaskInOutAsPerPort[i]);
		}
		i2cBusTwo.endTransmission();

		// Write low/high-config to all output-channels. Channels that are configured as input are silently/automatically ignored by PCA9555
		i2cBusTwo.beginTransmission(expanderI2cAddress);
		i2cBusTwo.write(0x02); // Pointer to configuration of output-channels (high/low)
		i2cBusTwo.write(Port_ExpanderPortsOutputChannelStatus, static_cast<size_t>(portsToWrite));
		i2cBusTwo.endTransmission();
	}
}

// Some channels are configured as output before shutdown in order to avoid unwanted interrupts while ESP32 sleeps
void Port_MakeSomeChannelsOutputForShutdown(void) {
	const uint8_t portBaseValueBitMask = 255;
	const uint8_t portsToWrite = 2;
	uint8_t OutputBitMaskInOutAsPerPort[portsToWrite] = {portBaseValueBitMask, portBaseValueBitMask}; // 255 => all channels set to input; [0]: port0, [1]: port1
	uint8_t OutputBitMaskLowHighAsPerPort[portsToWrite] = {0x00, 0x00};

	#ifdef HP_DETECT // https://forum.espuino.de/t/lolin-d32-pro-mit-sd-mmc-pn5180-max-fuenf-buttons-und-port-expander-smd/638/33
	if (HP_DETECT >= 100 && HP_DETECT <= 107) {
		OutputBitMaskInOutAsPerPort[0] &= ~(1 << Port_ChannelToBit(HP_DETECT));
	} else if (HP_DETECT >= 108 && HP_DETECT <= 115) {
		OutputBitMaskInOutAsPerPort[1] &= ~(1 << Port_ChannelToBit(HP_DETECT));
	}
	#endif

	// There's no possibility to get current I/O-status from PCA9555. So we just re-set it again for OUTPUT-pins.
	#ifdef GPIO_PA_EN
	if (GPIO_PA_EN >= 100 && GPIO_PA_EN <= 107) {
		OutputBitMaskInOutAsPerPort[0] &= ~(1 << Port_ChannelToBit(GPIO_PA_EN));
	} else if (GPIO_PA_EN >= 108 && GPIO_PA_EN <= 115) {
		OutputBitMaskInOutAsPerPort[1] &= ~(1 << Port_ChannelToBit(GPIO_PA_EN));
	}
	#endif

	#ifdef GPIO_HP_EN
	if (GPIO_HP_EN >= 100 && GPIO_HP_EN <= 107) {
		OutputBitMaskInOutAsPerPort[0] &= ~(1 << Port_ChannelToBit(GPIO_HP_EN));
	} else if (GPIO_HP_EN >= 108 && GPIO_HP_EN <= 115) {
		OutputBitMaskInOutAsPerPort[1] &= ~(1 << Port_ChannelToBit(GPIO_HP_EN));
	}
	#endif

	#ifdef POWER // Set as output to trigger mosfet/power-pin for powering peripherals. Hint: logic is inverted if INVERT_POWER is enabled.
	if (POWER >= 100 && POWER <= 107) {
		#ifdef INVERT_POWER
		OutputBitMaskLowHighAsPerPort[0] |= (1 << Port_ChannelToBit(POWER));
		#else
		OutputBitMaskInOutAsPerPort[0] &= ~(1 << Port_ChannelToBit(POWER));
		#endif
	} else if (POWER >= 108 && POWER <= 115) {
		#ifdef INVERT_POWER
		OutputBitMaskLowHighAsPerPort[1] |= (1 << Port_ChannelToBit(POWER));
		#else
		OutputBitMaskInOutAsPerPort[1] &= ~(1 << Port_ChannelToBit(POWER));
		#endif
	}
	#endif

	#ifdef BUTTONS_LED
	if (BUTTONS_LED >= 100 && BUTTONS_LED <= 107) {
		OutputBitMaskInOutAsPerPort[0] &= ~(1 << Port_ChannelToBit(BUTTONS_LED));
	} else if (BUTTONS_LED >= 108 && BUTTONS_LED <= 115) {
		OutputBitMaskInOutAsPerPort[1] &= ~(1 << Port_ChannelToBit(BUTTONS_LED));
	}
	#endif

	// Only change port-config if necessary (at least bitmask changed from base-default for one port)
	if ((OutputBitMaskInOutAsPerPort[0] != portBaseValueBitMask) || (OutputBitMaskInOutAsPerPort[1] != portBaseValueBitMask)) {
		i2cBusTwo.beginTransmission(expanderI2cAddress);
		i2cBusTwo.write(0x06); // Pointer to configuration of input/output
		for (uint8_t i = 0; i < portsToWrite; i++) {
			i2cBusTwo.write(OutputBitMaskInOutAsPerPort[i]);
		}
		i2cBusTwo.endTransmission();

		// Write low/high-config to all output-channels. Channels that are configured as input are silently/automatically ignored by PCA9555
		i2cBusTwo.beginTransmission(expanderI2cAddress);
		i2cBusTwo.write(0x02); // Pointer to configuration of output-channels (high/low)
		i2cBusTwo.write(OutputBitMaskLowHighAsPerPort[0]); // port0
		i2cBusTwo.write(OutputBitMaskLowHighAsPerPort[1]); // port1
		i2cBusTwo.endTransmission();
	}
}

// Reads input-registers from port-expander and writes output into global cache-array
// Datasheet: https://www.nxp.com/docs/en/data-sheet/PCA9555.pdf
void Port_ExpanderHandler(void) {
	static uint32_t inputChanged = 0; // Used to debounce once in case of register-change
	static uint32_t inputPrev = 0;

	// If interrupt-handling is active, only read port-expander's registers if interrupt was fired
	// or the next time if there was a change
	#ifdef PE_INTERRUPT_PIN_ENABLE
	if (Port_AllowReadFromPortExpander) {
		Port_AllowReadFromPortExpander = false;
	} else if (!inputChanged) {
		return;
	}
	#endif

	i2cBusTwo.beginTransmission(expanderI2cAddress);
	i2cBusTwo.write(0x00); // Pointer to input-register...
	uint8_t error = i2cBusTwo.endTransmission(false);
	if (error != 0) {
		Log_Printf(LOGLEVEL_ERROR, "Error in endTransmission(): %d", error);
		i2cBusTwo.endTransmission(true);

	#ifdef PE_INTERRUPT_PIN_ENABLE
		Port_AllowReadFromPortExpander = true;
	#endif

		return;
	}
	i2cBusTwo.requestFrom(expanderI2cAddress, 2u); // ...and read its bytes

	if (i2cBusTwo.available() == 2) {
		uint32_t inputCurr = 0;
		for (uint8_t i = 0; i < 2; i++) {
			inputCurr |= i2cBusTwo.read() << 8 * i; // Cache current readout
		}

		// Check if input-register changed. If so, don't use the changed bits immediately
		// but wait another cycle instead (=> rudimentary debounce).
		// Added because there've been "ghost"-events occasionally with Arduino2 (https://forum.espuino.de/t/aktueller-stand-esp32-arduino-2/1389/55)
		inputChanged = inputPrev ^ inputCurr;

		uint32_t inputStable = 0;
		for (uint8_t i = 0; i < 2; i++) {
			inputStable |= Port_ExpanderPortsInputChannelStatus[i] << 8 * i;
		}

		// update bits that were stable since the last run
		inputStable &= inputChanged;
		inputStable |= (~inputChanged & inputCurr);

		for (uint8_t i = 0; i < 2; i++) {
			Port_ExpanderPortsInputChannelStatus[i] = (inputStable >> 8 * i) & 0xff;
			// Serial.printf("%u Debug: PE-Port: %u  Status: %u\n", millis(), i, Port_ExpanderPortsInputChannelStatus[i]);
		}

		inputPrev = inputCurr;
	}

	#ifdef PE_INTERRUPT_PIN_ENABLE
	// input is stable; go back to interrupt mode
	if (!inputChanged) {
		attachInterrupt(digitalPinToInterrupt(PE_INTERRUPT_PIN), PORT_ExpanderISR, ONLOW);
	}
	#endif
}

// Tests if port-expander can be detected at address configured
void Port_Test(void) {
	i2cBusTwo.beginTransmission(expanderI2cAddress);
	i2cBusTwo.write(0x02);
	if (!i2cBusTwo.endTransmission()) {
		Log_Println(portExpanderFound, LOGLEVEL_NOTICE);
	} else {
		Log_Println(portExpanderNotFound, LOGLEVEL_ERROR);
	}
}

	#ifdef PE_INTERRUPT_PIN_ENABLE
		#if (defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR < 3))
void IRAM_ATTR PORT_ExpanderISR(void) {
		#else
void PORT_ExpanderISR(void) {
		#endif
	// check if the interrupt pin is actually low and only if it is
	// trigger the handler (there are a lot of false calls to this ISR
	// where the interrupt pin isn't low...)
	Port_AllowReadFromPortExpander = !digitalRead(PE_INTERRUPT_PIN);
	// until the interrupt is handled we don't need any more ISR calls
	if (Port_AllowReadFromPortExpander) {
		detachInterrupt(digitalPinToInterrupt(PE_INTERRUPT_PIN));
	}
}
	#endif
#endif

#ifdef BUTTON_MATRIX_ENABLE
// Reads input-registers from button-matrix-expander and writes result into cache-array.
// Same approach (incl. rudimentary debounce) as Port_ExpanderHandler(); the matrix-PCA9555 is input-only,
// so no output-configuration is necessary (all channels are inputs as per default).
void Port_MatrixExpanderHandler(void) {
	static uint32_t inputChanged = 0; // Used to debounce once in case of register-change
	static uint32_t inputPrev = 0;
	static bool initialReadDone = false;

	// If interrupt-handling via GPIO is active, only read matrix-expander's registers if interrupt
	// was fired or the next time if there was a change
	#ifdef BM_INTERRUPT_PIN_ENABLE
	if (Port_AllowReadFromMatrixExpander) {
		Port_AllowReadFromMatrixExpander = false;
	} else if (!inputChanged && initialReadDone) {
		return;
	}
	#endif

	#ifdef BM_INTERRUPT_CHANNEL
	// INT-line of matrix-expander is chained to an input-channel of the first port-expander.
	// Port_ExpanderHandler() runs first in Port_Cyclic(), so this cached channel-state is up to date.
	// Reading the matrix-expander's input-registers below releases its INT-line again.
	if (Port_Read(Port_MatrixInterruptChannel) && !inputChanged && initialReadDone) {
		return;
	}
	#endif

	i2cBusTwo.beginTransmission(matrixExpanderI2cAddress);
	i2cBusTwo.write(0x00); // Pointer to input-register...
	uint8_t error = i2cBusTwo.endTransmission(false);
	if (error != 0) {
		Log_Printf(LOGLEVEL_ERROR, "Error in endTransmission(): %d", error);
		i2cBusTwo.endTransmission(true);

	#ifdef BM_INTERRUPT_PIN_ENABLE
		Port_AllowReadFromMatrixExpander = true;
	#endif

		return;
	}
	i2cBusTwo.requestFrom(matrixExpanderI2cAddress, 2u); // ...and read its bytes

	if (i2cBusTwo.available() == 2) {
		uint32_t inputCurr = 0;
		for (uint8_t i = 0; i < 2; i++) {
			inputCurr |= i2cBusTwo.read() << 8 * i; // Cache current readout
		}

		// Check if input-register changed. If so, don't use the changed bits immediately
		// but wait another cycle instead (=> rudimentary debounce).
		inputChanged = inputPrev ^ inputCurr;

		uint32_t inputStable = 0;
		for (uint8_t i = 0; i < 2; i++) {
			inputStable |= Port_MatrixInputChannelStatus[i] << 8 * i;
		}

		// update bits that were stable since the last run
		inputStable &= inputChanged;
		inputStable |= (~inputChanged & inputCurr);

		for (uint8_t i = 0; i < 2; i++) {
			Port_MatrixInputChannelStatus[i] = (inputStable >> 8 * i) & 0xff;
		}

		inputPrev = inputCurr;
		initialReadDone = true;
	}

	#ifdef BM_INTERRUPT_PIN_ENABLE
	// input is stable; go back to interrupt mode
	if (!inputChanged) {
		attachInterrupt(digitalPinToInterrupt(BM_INTERRUPT_PIN), PORT_MatrixExpanderISR, ONLOW);
	}
	#endif
}

	#ifdef BM_INTERRUPT_CHANNEL
// Sets the channel (100..115) of the first port-expander the matrix-PCA9555's INT-line is chained to.
// Invalid values fall back to the compile-time-default BM_INTERRUPT_CHANNEL.
void Port_SetMatrixInterruptChannel(const uint8_t _channel) {
	if (_channel >= 100 && _channel <= 115) {
		Port_MatrixInterruptChannel = _channel;
	} else {
		Log_Printf(LOGLEVEL_ERROR, "Invalid matrix-interrupt-channel: %u (using default %u)", _channel, BM_INTERRUPT_CHANNEL);
		Port_MatrixInterruptChannel = BM_INTERRUPT_CHANNEL;
	}
}
	#endif

	#ifdef BUTTON_MATRIX_PCAL9555A
// Configures the "Agile I/O"-extensions of the PCAL9555A (registers beyond the PCA9555-compatible set).
// Datasheet: https://www.nxp.com/docs/en/data-sheet/PCAL9555A.pdf
// - internal pull-ups get enabled explicitly (unlike PCA9555, the PCAL9555A's pulls default to off!)
// - input-latch gets enabled: a short button-press during deepsleep is retained in the input-registers
//   (and keeps INT asserted) until they are read after boot - that way the wake-press survives even if
//   the button was released while ESP32 was still booting
// - interrupts get unmasked explicitly for all channels
// Note: register-pairs are written with auto-increment (port 0 + port 1 in one transmission).
static void Port_MatrixConfigurePcal9555a(void) {
	i2cBusTwo.beginTransmission(matrixExpanderI2cAddress);
	i2cBusTwo.write(0x46); // Pointer to pull-up/pull-down enable-register (port 0)
	i2cBusTwo.write(0xFF); // port 0: enable pulls on all channels
	i2cBusTwo.write(0xFF); // port 1: enable pulls on all channels
	i2cBusTwo.endTransmission();

	i2cBusTwo.beginTransmission(matrixExpanderI2cAddress);
	i2cBusTwo.write(0x48); // Pointer to pull-up/pull-down selection-register (port 0)
	i2cBusTwo.write(0xFF); // port 0: select pull-up on all channels
	i2cBusTwo.write(0xFF); // port 1: select pull-up on all channels
	i2cBusTwo.endTransmission();

	i2cBusTwo.beginTransmission(matrixExpanderI2cAddress);
	i2cBusTwo.write(0x44); // Pointer to input-latch-register (port 0)
	i2cBusTwo.write(0xFF); // port 0: latch all inputs
	i2cBusTwo.write(0xFF); // port 1: latch all inputs
	i2cBusTwo.endTransmission();

	i2cBusTwo.beginTransmission(matrixExpanderI2cAddress);
	i2cBusTwo.write(0x4A); // Pointer to interrupt-mask-register (port 0)
	i2cBusTwo.write(0x00); // port 0: unmask interrupts on all channels
	i2cBusTwo.write(0x00); // port 1: unmask interrupts on all channels
	i2cBusTwo.endTransmission();
}
	#endif

// Tests if button-matrix-expander can be detected at address configured
void Port_MatrixTest(void) {
	i2cBusTwo.beginTransmission(matrixExpanderI2cAddress);
	i2cBusTwo.write(0x00);
	if (!i2cBusTwo.endTransmission()) {
		Log_Println(buttonMatrixFound, LOGLEVEL_NOTICE);
	} else {
		Log_Println(buttonMatrixNotFound, LOGLEVEL_ERROR);
	}
}

	#ifdef BM_INTERRUPT_PIN_ENABLE
		#if (defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR < 3))
void IRAM_ATTR PORT_MatrixExpanderISR(void) {
		#else
void PORT_MatrixExpanderISR(void) {
		#endif
	// check if the interrupt pin is actually low and only if it is trigger the handler
	Port_AllowReadFromMatrixExpander = !digitalRead(BM_INTERRUPT_PIN);
	// until the interrupt is handled we don't need any more ISR calls
	if (Port_AllowReadFromMatrixExpander) {
		detachInterrupt(digitalPinToInterrupt(BM_INTERRUPT_PIN));
	}
}
	#endif

#endif

#if defined(PORT_EXPANDER_ENABLE) || defined(BUTTON_MATRIX_ENABLE)
// Make sure ports are read finally at shutdown in order to clear any active IRQs that could cause re-wakeup immediately
void Port_Exit(void) {
	#ifdef BUTTON_MATRIX_ENABLE
	// Read matrix-expander's input-registers first in order to clear any pending IRQ. If its INT-line is
	// chained to a channel of the first port-expander (BM_INTERRUPT_CHANNEL), this read releases the line
	// and must therefore happen *before* the first port-expander is read below.
	i2cBusTwo.beginTransmission(matrixExpanderI2cAddress);
	i2cBusTwo.write(0x00); // Pointer to input-registers...
	i2cBusTwo.endTransmission();
	i2cBusTwo.requestFrom(matrixExpanderI2cAddress, 2u); // ...and read its bytes

	if (i2cBusTwo.available() == 2) {
		for (uint8_t i = 0; i < 2; i++) {
			Port_MatrixInputChannelStatus[i] = i2cBusTwo.read();
		}
	}
	#endif

	#ifdef PORT_EXPANDER_ENABLE
	Port_MakeSomeChannelsOutputForShutdown();
	i2cBusTwo.beginTransmission(expanderI2cAddress);
	i2cBusTwo.write(0x00); // Pointer to input-registers...
	i2cBusTwo.endTransmission();
	i2cBusTwo.requestFrom(expanderI2cAddress, 2u); // ...and read its bytes

	if (i2cBusTwo.available() == 2) {
		for (uint8_t i = 0; i < 2; i++) {
			Port_ExpanderPortsInputChannelStatus[i] = i2cBusTwo.read();
		}
	}
	#endif
}
#endif
