// Minimal Adafruit_NeoTrellis/seesaw stub for host-side syntax-checking.
// Mirrors the API-shape used by the official NeoTrellis examples (seesaw library 1.7.x).
#pragma once
#include <cstdint>

class TwoWire;

#define NEO_TRELLIS_ADDR	 0x2E
#define NEO_TRELLIS_NUM_KEYS 16

#define SEESAW_KEYPAD_EDGE_HIGH	   0
#define SEESAW_KEYPAD_EDGE_LOW	   1
#define SEESAW_KEYPAD_EDGE_FALLING 2
#define SEESAW_KEYPAD_EDGE_RISING  3

union keyEvent {
	struct {
		uint8_t EDGE : 2;
		uint8_t NUM : 6;
	} bit;
	uint8_t reg;
};

typedef void (*TrellisCallback)(keyEvent);

class seesaw_NeoPixel {
public:
	void setBrightness(uint8_t);
	void setPixelColor(uint16_t n, uint32_t c);
	void show();
	uint16_t numPixels();
	static uint32_t Color(uint8_t r, uint8_t g, uint8_t b);
};

class Adafruit_NeoTrellis {
public:
	Adafruit_NeoTrellis(uint8_t addr = NEO_TRELLIS_ADDR, TwoWire *i2c_bus = nullptr);
	bool begin(uint8_t addr = NEO_TRELLIS_ADDR, int8_t flow = -1);
	void activateKey(uint8_t key, uint8_t edge, bool enable = true);
	void registerCallback(uint8_t key, TrellisCallback (*cb)(keyEvent));
	void unregisterCallback(uint8_t key);
	void read(bool polling = true);
	seesaw_NeoPixel pixels;
};
