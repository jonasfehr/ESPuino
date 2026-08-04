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
	CRGB(uint8_t ir, uint8_t ig, uint8_t ib) :
		r(ir), g(ig), b(ib) { }
	// real FastLED converts via hsv2rgb_rainbow(); the values don't matter for a syntax-check
	CRGB(const CHSV &hsv) :
		r(hsv.h), g(hsv.s), b(hsv.v) { }
};
