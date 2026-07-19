// Minimal FastLED stub for host-side syntax-checking (only CHSV -> CRGB conversion used)
#pragma once
#include <cstdint>

struct CHSV {
	uint8_t h, s, v;
	CHSV(uint8_t ih, uint8_t is, uint8_t iv) :
		h(ih), s(is), v(iv) { }
};

struct CRGB {
	uint8_t r, g, b;
	CRGB() :
		r(0), g(0), b(0) { }
	CRGB(const CHSV &hsv) :
		r(hsv.h), g(hsv.s), b(hsv.v) { }
};
