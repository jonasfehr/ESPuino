// Minimal TwoWire stub for host-side syntax-checking
#pragma once
#include <cstddef>
#include <cstdint>

class TwoWire {
public:
	void begin(int sda, int scl);
	void beginTransmission(uint8_t address);
	size_t write(uint8_t data);
	size_t write(const uint8_t *data, size_t quantity);
	uint8_t endTransmission(bool sendStop = true);
	uint8_t requestFrom(uint8_t address, size_t quantity, bool sendStop = true);
	int available();
	int read();
};

extern TwoWire Wire;
