// Minimal Preferences stub for host-side syntax-checking
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

class Preferences {
public:
	uint8_t getUChar(const char *key, uint8_t defaultValue = 0);
	int16_t getShort(const char *key, int16_t defaultValue = 0);
	bool isKey(const char *key);
	size_t putUChar(const char *key, uint8_t value);
	bool getBool(const char *key, bool defaultValue = false);
	std::string getString(const char *key, const char *defaultValue = "");
};
