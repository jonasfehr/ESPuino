#pragma once
#include <cstdint>
class TwoWire;
class Adafruit_I2CDevice {
public:
	Adafruit_I2CDevice(uint8_t addr, TwoWire *wire = nullptr);
	bool begin(bool addr_detect = true);
	bool write(const uint8_t *buffer, size_t len, bool stop = true, const uint8_t *prefix_buffer = nullptr, size_t prefix_len = 0);
	bool read(uint8_t *buffer, size_t len, bool stop = true);
	bool write_then_read(const uint8_t *write_buffer, size_t write_len, uint8_t *read_buffer, size_t read_len, bool stop = false);
	bool detected();
	uint8_t address();
	bool setSpeed(uint32_t desiredclk);
};
