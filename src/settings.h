// clang-format off

#ifndef __ESPUINO_SETTINGS_H__
    	#define __ESPUINO_SETTINGS_H__
        #include "Arduino.h"
        #include "values.h"
#if __has_include("settings-override.h")
    	#include "settings-override.h"
#else
	//######################### INFOS ####################################
	// This is the general configfile for ESPuino-configuration.

	//################## HARDWARE-PLATFORM ###############################
	/* Make sure to also edit the configfile, that is specific for your platform.
	If in doubts (your board is not listed) use HAL 7

	!!!Only ESP32 with PSRAM are supported!!!

	HAL 4: Wemos Lolin D32 pro                  => settings-lolin_D32_pro.h
	HAL 5: Lilygo T8 (V1.7)                     => settings-ttgo_t8.h
	HAL 6: ESPuino complete                     => settings-complete.h
	HAL 7: Lolin D32 pro SDMMC Port-Expander    => settings-lolin_d32_pro_sdmmc_pe.h
	HAL 99: custom                              => settings-custom.h
	*/
	#ifndef HAL             // Will be set by platformio.ini. There's no need to adjust this manually right here
		#define HAL 7
	#endif

	// Enforce port expander for some HALs because it's mandatory for those and users constantly forget it. Endless story...
	#if (HAL == 6) || (HAL == 7)
		#define PORT_EXPANDER_ENABLE 
	#endif

	//########################## MODULES #################################
	//#define PORT_EXPANDER_ENABLE          // When enabled, buttons can be connected via port-expander PCA9555 (https://forum.espuino.de/t/einsatz-des-port-expanders-pca9555/306)
	//#define I2S_COMM_FMT_LSB_ENABLE       // Enables FMT instead of MSB for I2S-communication-format. Used e.g. by PT2811. Don't enable for MAX98357a, AC101 or PCM5102A)
	#define MDNS_ENABLE                     // When enabled, you don't have to handle with ESPuino's IP-address. If hostname is set to "ESPuino", you can reach it via ESPuino.local
	#define MQTT_ENABLE                     // Make sure to configure mqtt-server and (optionally) username+pwd
	#define FTP_ENABLE                      // Enables FTP-server; DON'T FORGET TO ACTIVATE AFTER BOOT BY PRESSING PAUSE + NEXT-BUTTONS (IN PARALLEL)!
	#define NEOPIXEL_ENABLE                 // Don't forget configuration of NUM_LEDS if enabled
	//#define NEOPIXEL_REVERSE_ROTATION     // Some Neopixels are adressed/soldered counter-clockwise. This can be configured here.
	#define LANGUAGE DE                     // DE = deutsch; EN = english: FR = french
	//#define STATIC_IP_ENABLE              // DEPRECATED: Enables static IP-configuration (change static ip-section accordingly)
	#define HEADPHONE_ADJUST_ENABLE         // Used to adjust (lower) volume for optional headphone-pcb (refer maxVolumeSpeaker / maxVolumeHeadphone) and to enable stereo (if PLAY_MONO_SPEAKER is set)
	//#define PLAY_MONO_SPEAKER             // If only one speaker is used enabling mono should make sense. Please note: headphones is always stereo (if HEADPHONE_ADJUST_ENABLE is active)
	#define SHUTDOWN_IF_SD_BOOT_FAILS       // Will put ESP to deepsleep if boot fails due to SD. Really recommend this if there's in battery-mode no other way to restart ESP! Interval adjustable via deepsleepTimeAfterBootFails.
	#define MEASURE_BATTERY_VOLTAGE         // Enables battery-measurement via GPIO (ADC) and voltage-divider
	//#define SHUTDOWN_ON_BAT_CRITICAL      // Whether to turn off on critical battery-level (only used if MEASURE_BATTERY_VOLTAGE is active)
	//#define PLAY_LAST_RFID_AFTER_REBOOT   // When restarting ESPuino, the last RFID that was active before, is recalled and played
	#define USEROTARY_ENABLE                // If rotary-encoder is used (don't forget to review WAKEUP_BUTTON if you disable this feature!)
	#define BLUETOOTH_ENABLE                // If enabled and bluetooth-mode is active, you can stream to your ESPuino or to a headset via bluetooth (a2dp-sink & a2dp-source). Note: This feature consumes a lot of resources and the available flash/ram might not be sufficient.
	//#define IR_CONTROL_ENABLE             // Enables remote control (https://forum.espuino.de/t/neues-feature-fernsteuerung-per-infrarot-fernbedienung/265)
	//#define PAUSE_WHEN_RFID_REMOVED       // Playback starts when card is applied and pauses automatically, when card is removed (https://forum.espuino.de/t/neues-feature-pausieren-wenn-rfid-karte-entfernt-wurde/541)
	//#define DONT_ACCEPT_SAME_RFID_TWICE   // RFID-reader doesn't accept the same RFID-tag twice in a row (unless it's a modification-card or RFID-tag is unknown in NVS). Flag will be ignored silently if PAUSE_WHEN_RFID_REMOVED is active. (https://forum.espuino.de/t/neues-feature-dont-accept-same-rfid-twice/1247)
	//#define RESUME_ON_SAME_RFID          // If playback is paused and the same RFID is detected again, playback resumes (only in combination with DONT_ACCEPT_SAME_RFID_TWICE)
	//#define HALLEFFECT_SENSOR_ENABLE      // Support for hallsensor. For fine-tuning please adjust HallEffectSensor.h Please note: only user-support provided (https://forum.espuino.de/t/magnetische-hockey-tags/1449/35)

	//################## set PAUSE_WHEN_RFID_REMOVED behaviour #############################
	#ifdef PAUSE_WHEN_RFID_REMOVED
		#define ACCEPT_SAME_RFID_AFTER_TRACK_END           // Accepts same RFID after playback has ended (https://forum.espuino.de/t/neues-feature-pausieren-wenn-rfid-karte-entfernt-wurde/541/2)
	#endif

	//################## select SD card mode #############################
	#define SD_MMC_1BIT_MODE              // run SD card in SD-MMC 1Bit mode (using GPIOs 15 + 14 + 2 is mandatory!)
	//#define SINGLE_SPI_ENABLE             // If only one SPI-instance should be used instead of two (not yet working!)
	//#define NO_SDCARD                     // enable to start without any SD card, e.g. for a webplayer only. SD card Settings above will be ignored


	//################## select RFID reader ##############################
	// Runtime RFID reader selection is now supported via web interface
	// Runtime RFID reader type configuration
	// 0 = Auto-detect
	// 1 = MFRC522 (SPI)
	// 2 = MFRC522 (I2C)
	// 3 = PN5180
	#define RFID_READER_TYPE_RUNTIME 0    // Default to Auto-detect

	#if defined(RFID_READER_TYPE_RUNTIME)
		#define MFRC522_ADDR 0x28           // default I2C-address of MFRC522
	#endif

	//############# Port-expander-configuration ######################
	#ifdef PORT_EXPANDER_ENABLE
		constexpr uint8_t expanderI2cAddress = 0x20;  // I2C-address of PCA9555 (0x20 is true if PCA's pins A0+A1+A2 are pulled to GND)
	#endif

	//############# Button-matrix-configuration ######################
	// Optional: a second PCA9555 with up to 16 directly attached buttons (no matrix-scanning; every button
	// is wired to its own channel against GND). Buttons are arranged logically as a matrix of up to 4x4 and
	// every press triggers a virtual RFID-card named after its x/y-coordinate (id-scheme: 90010000XXYY).
	// Playback per button is assigned via the normal RFID-assignment in the webinterface.
	//#define BUTTON_MATRIX_ENABLE
	#ifdef BUTTON_MATRIX_ENABLE
		constexpr uint8_t matrixExpanderI2cAddress = 0x21;    // I2C-address of the matrix-PCA9555 (0x21 => A0 pulled to VCC, A1+A2 to GND); fixed in hardware
		#define BUTTON_MATRIX_SIZE_X 4                        // Number of columns (1..4)
		#define BUTTON_MATRIX_SIZE_Y 4                        // Number of rows (1..4)
		// Channel (200..215) for every coordinate [y][x]; 200 => port 0 channel 0 ... 215 => port 1 channel 7
		constexpr uint8_t buttonMatrixChannels[BUTTON_MATRIX_SIZE_Y][BUTTON_MATRIX_SIZE_X] = {
			{200, 201, 202, 203},
			{204, 205, 206, 207},
			{208, 209, 210, 211},
			{212, 213, 214, 215}
		};
		// Interrupt-wiring of the matrix-PCA9555's (open-drain, active-low) INT-line. Choose ONE option;
		// if neither is enabled, the matrix-expander is polled cyclically (not recommended, costs i2c-traffic).
		// Option A: INT wired to a GPIO of the ESP32. Please note: only RTC-GPIOs can wake up ESP32 from
		//           deepsleep (e.g. GPIO 5 can't).
		// Option B (default): INT chained to a free input-channel (100..115) of the first port-expander.
		//           No external parts needed (PCA9555 has internal pullups) + matrix-buttons can wake up
		//           ESPuino from deepsleep via PE_INTERRUPT_PIN. Requires PORT_EXPANDER_ENABLE. Make sure
		//           the matrix-PCA9555 is powered from permanent 3.3V (not from the switched
		//           peripheral-rail) if wakeup should work. The channel configured here is only the
		//           default; it can be changed at runtime via webinterface.
		//#define BM_INTERRUPT_PIN 5
		#define BM_INTERRUPT_CHANNEL 104

		// Enable this if the second expander is a PCAL9555A (pin/register-compatible successor of the
		// PCA9555 with "Agile I/O"-extensions). Its input-latch then retains a short button-press during
		// deepsleep until ESP32 has booted, so the pressed button reliably triggers its virtual
		// RFID-card after wakeup - even if it was released while booting. With a plain PCA9555 the
		// button has to be kept pressed (~0.5s) while waking up instead. The PCAL9555A's internal
		// pull-ups are off by default; the firmware enables them automatically if this flag is set.
		//#define BUTTON_MATRIX_PCAL9555A
	#endif

	//############# NeoTrellis-configuration ######################
	// Optional: Adafruit NeoTrellis (4x4 silicone-buttons with NeoPixels, seesaw-driven via i2c) as
	// alternative to the PCA9555-button-matrix (https://learn.adafruit.com/adafruit-neotrellis).
	// Every press triggers the same virtual RFID-cards (id-scheme 90010000XXYY; assignment via the
	// normal RFID-assignment in the webinterface). While an assigned content is playing, the pressed
	// button's NeoPixel is lit; its color follows the playback-position with the same hue-range as the
	// Neopixel-ring (hueStart/hueEnd). On every change all pixels are cleared and only the active one
	// is lit. Mutually exclusive with BUTTON_MATRIX_ENABLE. Wakeup from deepsleep is not supported.
	//#define NEOTRELLIS_ENABLE
	#ifdef NEOTRELLIS_ENABLE
		constexpr uint8_t neoTrellisI2cAddress = 0x2E;    // I2C-address (0x2E is NeoTrellis-default; changeable via solder-jumpers A0..A4)
		constexpr uint8_t neoTrellisBrightness = 60;      // Overall brightness of the NeoPixels (0..255)
		#define BUTTON_MATRIX_SIZE_X 4                    // NeoTrellis is 4x4 (multi-board-tiling not supported)
		#define BUTTON_MATRIX_SIZE_Y 4

		// Use the NeoTrellis as replacement for the Neopixel-ring: transient ring-animations (volume,
		// shutdown-countdown, error/ok, battery, boot) are mirrored onto the 12 outer pixels; if the
		// animation uses more than 12 LEDs, the 4 inner ones continue that spiral. Requires
		// NEOPIXEL_ENABLE (the animation-engine); LED_PIN may stay unconnected. Set the LED-count in
		// the webinterface to 12 (or 16) so the ring-geometry matches.
		#define NEOTRELLIS_RING_OVERLAY
		// Playback that was *not* started from a pad-button (a physical RFID-card, MQTT, the web
		// interface, ...) has no button to represent it. With NEOTRELLIS_RING_FALLBACK the pad then
		// shows the playback-animations (progress, playlist, webstream, pause) as well and simply
		// behaves like the Neopixel-ring it replaced. As soon as a pad-button is the source again,
		// its own scene takes over. Comment out to keep the pad-scene in that case.
		#define NEOTRELLIS_RING_FALLBACK
		constexpr uint16_t neoTrellisOverlayHoldMs = 1500;    // How long the last transient frame stays visible (ms, min. 500), then the pad-scene returns

		// Idle/playback-scene: every button keeps a fixed rainbow-hue (so content can be learned by
		// color), only brightness changes.
		// Idle-pattern: with NEOTRELLIS_IDLE_DIP single random buttons briefly dip in brightness
		// ("winking") while all others stay put - that keeps the pad alive while touching only one
		// pixel at a time. Comment it out to let all assigned buttons breathe in sync instead
		// (prettier, but every refresh rewrites every pixel).
		#define NEOTRELLIS_IDLE_DIP
		constexpr uint8_t neoTrellisIdleBaseBright = 128;      // Steady idle-brightness of assigned buttons
		constexpr uint8_t neoTrellisDipFloor = 30;             // Brightness at the deepest point of a dip
		constexpr uint16_t neoTrellisDipDurationMs = 700;      // Duration of one dip (ms)
		constexpr uint16_t neoTrellisDipMinIntervalMs = 500;   // Shortest pause between two dips (ms)
		constexpr uint16_t neoTrellisDipMaxIntervalMs = 3000;  // Longest pause between two dips (ms)
		constexpr uint16_t neoTrellisIdleBreathMs = 4000;    // Period of the idle "breathing" (ms, only without NEOTRELLIS_IDLE_DIP)
		constexpr uint16_t neoTrellisPulseMs = 3200;         // Period of the pulsing while playing (ms)
		constexpr uint8_t neoTrellisPulseFloor = 170;        // Dimmest point of that pulsing (255 = no pulsing at all)
		constexpr uint8_t neoTrellisIdleUnassignedDim = 8;   // Idle-glow of buttons without assignment (0 = off)
		constexpr uint8_t neoTrellisPlayOthersDim = 51;      // Brightness of the other assigned buttons while playing (0 = off)
		constexpr uint8_t neoTrellisPauseActiveBright = 153; // Brightness of the active button while paused (static, no pulsing)

		// Every changed pixel costs one i2c-transaction (plus one for show()), so a scene that changes
		// many pixels at once floods the bus and makes the pad flicker. Refreshes where nothing changed
		// are skipped entirely, which is why the idle- and playback-scenes (one moving pixel) can run
		// at a high refresh-rate. To keep a full-frame change (ring-overlay) from blocking the main
		// loop for ~15ms, at most neoTrellisMaxWritesPerRefresh pixels are pushed per refresh; the
		// remaining ones follow on the next refreshes (round-robin, so no pixel starves).
		constexpr uint16_t neoTrellisLedIntervalMs = 16;     // Min. time between two pad-refreshes (ms)
		constexpr uint8_t neoTrellisBrightnessStep = 4;      // Brightness is quantized to this step (1 = off)
		constexpr uint8_t neoTrellisMaxWritesPerRefresh = 6; // Max. pixels written per refresh (0 = unlimited); switching between pad-scene and ring-overlay always goes out in one piece
	#endif

	#if defined(BUTTON_MATRIX_ENABLE) || defined(NEOTRELLIS_ENABLE)
		// Pressing the button whose content is currently playing doesn't restart the playlist; instead
		// these actions are triggered (all actions from values.h can be used; short press fires on
		// release, long press fires after intervalToLongPress while still pressed):
		#define BUTTON_MATRIX_ACTIVE_SHORT CMD_NEXTTRACK  // short press on active button => next track
		#define BUTTON_MATRIX_ACTIVE_LONG  CMD_FIRSTTRACK // long press on active button => first track / start over
	#endif

	//################## BUTTON-Layout ##################################
	/* German documentation: https://forum.espuino.de/t/das-dynamische-button-layout/224
	Please note the following numbers as you need to know them in order to define actions for buttons.
	Even if you don't use all of them, their numbers won't change
		0: NEXT_BUTTON
		1: PREVIOUS_BUTTON
		2: PAUSEPLAY_BUTTON
		3: ROTARYENCODER_BUTTON
		4: BUTTON_4
		5: BUTTON_5

	Don't forget to enable/configure those buttons you want to use in your develboard-specific config (e.g. settings-custom.h)

	Single-buttons [can be long or short] (examples):
		BUTTON_0_SHORT => Button 0 (NEXT_BUTTON) pressed shortly
		BUTTON_3_SHORT => Button 3 (ROTARYENCODER_BUTTON) pressed shortly
		BUTTON_4_LONG => Button 4 (BUTTON_4) pressed long

	Multi-buttons [short only] (examples):
		BUTTON_MULTI_01 => Buttons 0+1 (NEXT_BUTTON + PREVIOUS_BUTTON) pressed in parallel
		BUTTON_MULTI_12 => Buttons 1+2 (PREV_BUTTON + PAUSEPLAY_BUTTON) pressed in parallel

	Actions:
		To all of those buttons, an action can be assigned freely.
		Please have a look at values.h to look up actions available (>=100 can be used)
		If you don't want to assign an action or you don't use a given button: CMD_NOTHING has to be set
	*/
	// *****BUTTON*****        *****ACTION*****
	#define BUTTON_0_SHORT    CMD_NEXTTRACK
	#define BUTTON_1_SHORT    CMD_PREVTRACK
	#define BUTTON_2_SHORT    CMD_PLAYPAUSE
	#define BUTTON_3_SHORT    CMD_MEASUREBATTERY
	#define BUTTON_4_SHORT    CMD_SEEK_BACKWARDS
	#define BUTTON_5_SHORT    CMD_SEEK_FORWARDS

	#define BUTTON_0_LONG     CMD_LASTTRACK
	#define BUTTON_1_LONG     CMD_FIRSTTRACK
	#define BUTTON_2_LONG     CMD_PLAYPAUSE
	#define BUTTON_3_LONG     CMD_SLEEPMODE
	#define BUTTON_4_LONG     CMD_VOLUMEUP
	#define BUTTON_5_LONG     CMD_VOLUMEDOWN

	// Rotary gestures: hold the button, turn the encoder. CMD_NOTHING disables the button as a modifier.
	// A modifier button keeps its normal short/long action when it is pressed *without* turning the encoder.
	#define BUTTON_0_ROTARY_CW   CMD_SEEK_FORWARDS   // hold NEXT + turn: seek within the track
	#define BUTTON_0_ROTARY_CCW  CMD_SEEK_BACKWARDS
	#define BUTTON_1_ROTARY_CW   CMD_NOTHING
	#define BUTTON_1_ROTARY_CCW  CMD_NOTHING
	#define BUTTON_2_ROTARY_CW   CMD_BRIGHTNESS_UP   // hold PLAY/PAUSE + turn: LED brightness
	#define BUTTON_2_ROTARY_CCW  CMD_BRIGHTNESS_DOWN
	#define BUTTON_3_ROTARY_CW   CMD_NOTHING         // rotary push: short=play/pause, long=sleep -- left free on purpose
	#define BUTTON_3_ROTARY_CCW  CMD_NOTHING
	#define BUTTON_4_ROTARY_CW   CMD_NOTHING
	#define BUTTON_4_ROTARY_CCW  CMD_NOTHING
	#define BUTTON_5_ROTARY_CW   CMD_NOTHING
	#define BUTTON_5_ROTARY_CCW  CMD_NOTHING

	#define BUTTON_MULTI_01   CMD_NOTHING   //CMD_TOGGLE_WIFI_STATUS (disabled now to prevent children from unwanted WiFi-disable)
	#define BUTTON_MULTI_02   CMD_ENABLE_FTP_SERVER
	#define BUTTON_MULTI_03   CMD_NOTHING
	#define BUTTON_MULTI_04   CMD_NOTHING
	#define BUTTON_MULTI_05   CMD_NOTHING
	#define BUTTON_MULTI_12   CMD_TELL_IP_ADDRESS
	#define BUTTON_MULTI_13   CMD_NOTHING
	#define BUTTON_MULTI_14   CMD_NOTHING
	#define BUTTON_MULTI_15   CMD_NOTHING
	#define BUTTON_MULTI_23   CMD_NOTHING
	#define BUTTON_MULTI_24   CMD_NOTHING
	#define BUTTON_MULTI_25   CMD_NOTHING
	#define BUTTON_MULTI_34   CMD_NOTHING
	#define BUTTON_MULTI_35   CMD_NOTHING
	#define BUTTON_MULTI_45   CMD_NOTHING

	//#################### Various settings ##############################

	// Serial-logging-configuration
	#define SERIAL_LOGLEVEL LOGLEVEL_DEBUG              // Current loglevel for serial console

    // DEPRECATED: This is now done using dynamic network configuration.
    //              If left, it is used for the automatic migration exactly once
	// Static ip-configuration
	#ifdef STATIC_IP_ENABLE
		#define LOCAL_IP   192,168,2,100                // ESPuino's IP
		#define GATEWAY_IP 192,168,2,1                  // IP of the gateway/router
		#define SUBNET_IP  255,255,255,0                // Netmask of your network (/24 => 255.255.255.0)
		#define DNS_IP     192,168,2,1                  // DNS-server of your network; in private networks it's usually the gatewy's IP
	#endif

	// Buttons (better leave unchanged if in doubts :-))
	constexpr uint8_t buttonDebounceInterval = 50;                // Interval in ms to software-debounce buttons
	constexpr uint16_t intervalToLongPress = 700;                 // Interval in ms to distinguish between short and long press of buttons

	// Buttons active state: Default 0 for active LOW, 1 for active HIGH e.g. for TTP223 Capacitive Touch Switch Button (FinnBox)
	#define BUTTON_0_ACTIVE_STATE 0
	#define BUTTON_1_ACTIVE_STATE 0
	#define BUTTON_2_ACTIVE_STATE 0
	#define BUTTON_3_ACTIVE_STATE 0
	#define BUTTON_4_ACTIVE_STATE 0
	#define BUTTON_5_ACTIVE_STATE 0

	//#define CONTROLS_LOCKED_BY_DEFAULT			// If set the controls are locked at boot
	#define INCLUDE_ROTARY_IN_CONTROLS_LOCK			// If set the rotary encoder is locked if controls are locked

	// RFID-RC522
	#define RFID_SCAN_INTERVAL 100                      // Interval-time in ms (how often is RFID read?)

	// Automatic restart
	#ifdef SHUTDOWN_IF_SD_BOOT_FAILS
		constexpr uint32_t deepsleepTimeAfterBootFails = 20;      // Automatic restart takes place if boot was not successful after this period (in seconds)
	#endif

	// FTP
	// Nothing to be configured here...
	// Default user/password is esp32/esp32 but can be changed via webgui

	// timezone
	// see list of valid timezones: https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv
	// example for Europe/Berlin:	"CET-1CEST,M3.5.0,M10.5.0/3"
	// example for America/Toronto:	"EST5EDT,M3.2.0,M11.1.0"
	constexpr const char timeZone[] = "CET-1CEST,M3.5.0,M10.5.0/3"; // Europe/Berlin

	// Bluetooth
	constexpr const char nameBluetoothSinkDevice[] = "ESPuino";        // Name of your ESPuino as Bluetooth-device

	// Where to store the backup-file for NVS-records
	constexpr const char backupFile[] = "/backup.txt"; // File is written every time a (new) RFID-assignment via GUI is done

	//#################### Settings for optional Modules##############################
	// (optinal) Neopixel
	#ifdef NEOPIXEL_ENABLE
		#define NUM_INDICATOR_LEDS		24          	// number of Neopixel LEDs (formerly NUM_LEDS)
		#define NUM_CONTROL_LEDS		0		// optional control leds (https://forum.espuino.de/t/statische-ws2812-leds/1703)
                #define CONTROL_LEDS_COLORS		{}		// Colors for the control LEDs. Make sure it lists at least NUM_CONTROL_LEDS colors, e.g. for three control LEDs define: CONTROL_LEDS_COLORS {CRGB::Yellow, CRGB::Blue, 0xFFFFFF} (predefined colors: http://fastled.io/docs/3.1/struct_c_r_g_b.html)
		#define CHIPSET					WS2812B     	// type of Neopixel
		#define COLOR_ORDER				GRB
		#define NUM_LEDS_IDLE_DOTS		4           	// count of LEDs, which are shown when Idle
		#define OFFSET_PAUSE_LEDS		false		// if true the pause-leds are centered in the mid of the LED-Strip
		#define PROGRESS_HUE_START		85          	// Start and end hue of mulitple-LED progress indicator. Hue ranges from basically 0 - 255, but you can also set numbers outside this range to get the desired effect (e.g. 85-215 will go from green to purple via blue, 341-215 start and end at exactly the same color but go from green to purple via yellow and red)
		#define PROGRESS_HUE_END		-1
		#define ATMO_HUE				10
		#define ATMO_SATURATION			180
		#define DIMMABLE_STATES			50		// Number of dimmed values between two full LEDs (https://forum.espuino.de/t/led-verbesserungen-rework/1739)
		//#define LED_OFFSET                		0           	// shifts the starting LED in the original direction of the neopixel ring
	#endif

	#ifdef MEASURE_BATTERY_VOLTAGE
		#define BATTERY_MEASURE_ENABLE                 // Don't change. Set automatically if any method of battery monitoring is selected.
		constexpr uint8_t s_batteryCheckInterval = 10; // How often battery is measured (in minutes) (can be changed via GUI!)

		// (optional) Default-voltages for battery-monitoring via Neopixel; can be changed later via WebGUI
		constexpr float s_warningLowVoltage = 3.0;                      // If battery-voltage is <= this value, a cyclic warning will be indicated by Neopixel (can be changed via GUI!)
		constexpr float s_warningCriticalVoltage = 2.9;                 // If battery-voltage is <= this value, assume battery near-empty. Set to 0V to disable.
		constexpr float s_voltageIndicatorLow = 2.9;                    // Lower range for Neopixel-voltage-indication (0 leds) (can be changed via GUI!)
		constexpr float s_voltageIndicatorHigh = 3.3;                   // Upper range for Neopixel-voltage-indication (all leds) (can be changed via GUI!)
	#endif

	// enable I2C if necessary
	#if defined(RFID_READER_TYPE_RUNTIME) || defined(PORT_EXPANDER_ENABLE) || defined(BUTTON_MATRIX_ENABLE) || defined(NEOTRELLIS_ENABLE)
		#define I2C_2_ENABLE
	#endif

	// (optinal) Headphone-detection (leave unchanged if in doubts...)
	#ifdef HEADPHONE_ADJUST_ENABLE
		constexpr uint16_t headphoneLastDetectionDebounce = 1000; // Debounce-interval in ms when plugging in headphone
	#endif

	// Seekmode-configuration
	constexpr uint8_t jumpOffset = 30;                            // Offset in seconds to jump for commands CMD_SEEK_FORWARDS / CMD_SEEK_BACKWARDS
	#define JUMP_OFFSET_ROTARY 10                                 // Offset in seconds per encoder-detent when seeking via a rotary gesture. A button press is a
	                                                              // deliberate act and can afford jumpOffset; a flick of the encoder is many detents at once, so
	                                                              // reusing jumpOffset there scrubs minutes at a time. Overridable at runtime via NVS "rotSeekStep".
	                                                              // A macro (not constexpr) so Button/RotaryEncoder can #ifndef-default it for older overrides.

	// Topics for MQTT: used to build actual topics in webinterface. So normally there's no need to apply any changes here 
	// MQTT configuration available via webinterface: https://forum.espuino.de/t/dokumentation-webinterface/2807.
	#ifdef MQTT_ENABLE
		constexpr const char base_topic[] = "";
		constexpr const char device_id[] = "ESPuino-<MAC>";        // Name that is used for MQTT
		constexpr const char setter_token[] = "set";        		// Word to identify command-topics
		// Topics (settable)
		constexpr const char topicSleep[] = "sleep";           // Cmnd/State: power off (Cmnd '0' or 'OFF' to shutdown), State: ON/OFF
		constexpr const char topicRfid[] = "rfid";            // Cmnd/State: emulate an RFID tag (Cmnd: 12-digit id), State: current RFID tag id
		constexpr const char topicTrackControl[] = "trackcontrol"; // Cmnd: playback control (1=stop,3=play/pause,4=next,5=prev,6=first,7=last,8=next folder,9=prev folder)
		constexpr const char topicLoudness[] = "loudness";    // Cmnd/State: set / report volume (numeric)
		constexpr const char topicSleepTimer[] = "sleep_timer"; // Cmnd/State: sleep timer commands (EOP/EOT/EO5T, minutes, or 0 to deactivate)
		constexpr const char topicLockControls[] ="lock_controls"; // Cmnd/State: lock or unlock physical controls (ON/OFF)
		constexpr const char topicRepeatMode[] = "repeatmode"; // Cmnd/State: set repeat mode (0=no,1=track,2=playlist,3=both)
		constexpr const char topicLedBrightness[] = "led_brightness"; // Cmnd/State: set LED brightness 0..255
		constexpr const char topicAmbientLight[] = "ambient_light"; // Cmnd/State: set ambient light (ON/OFF)

		// Topics (state only)
		constexpr const char topicTrack[] = "track";          // State: current track info (e.g. "(2/10) /mp3/.../file.mp3")
		constexpr const char topicCoverChanged[] = "cover_changed"; // State: indicates cover image may have changed
		constexpr const char topicState[] = "state";         // State: 'Online' when powering on, 'Offline' when powering off
		constexpr const char topicCurrentIPv4IP[] = "ipv4";  // State: sends current IPv4 address
		constexpr const char topicPausePlay[] = "pauseplay"; // State: playback state: 'idle', 'play', 'pause'
		constexpr const char topicPlaymode[] = "playmode";  // State: numeric playmode
		constexpr const char topicWiFiRssi[] = "wifi_rssi"; // State: WiFi signal strength (dBm)
		constexpr const char topicSRevision[] = "software_revision"; // State: software revision string
		#ifdef BATTERY_MEASURE_ENABLE
		constexpr const char topicBatteryVoltage[] = "battery_voltage"; // State: battery voltage float (e.g. 3.81)
		constexpr const char topicBatterySOC[]     = "battery_soc"; // State: battery charge percent (e.g. 83.0)
		#endif
	#endif

	// !!! MAKE SURE TO EDIT PLATFORM SPECIFIC settings-****.h !!!
	#if (HAL == 4)
		#include "settings-lolin_d32_pro.h"                 // Contains all user-relevant settings for Wemos Lolin D32 pro
	#elif (HAL == 5)
		#include "settings-ttgo_t8.h"                       // Contains all user-relevant settings for Lilygo TTGO T8 1.7
	#elif (HAL == 6)
		#include "settings-complete.h"                      // Contains all user-relevant settings for ESPuino complete
	#elif (HAL == 7)
		#include "settings-lolin_d32_pro_sdmmc_pe.h"        // Pre-configured settings for ESPuino Lolin D32 pro with SDMMC + port-expander (https://forum.espuino.de/t/espuino-minid32pro-lolin-d32-pro-mit-sd-mmc-und-port-expander-smd/866)
	#elif (HAL == 99)
		#include "settings-custom.h"                        // Contains all user-relevant settings custom-board
	#endif

	#endif //settings_override
#endif
