#pragma once

#include <cstdint>

struct CRGB;
enum class LedAnimationType;

void Trellis_Init(void);
void Trellis_Cyclic(void);
void Trellis_Exit(void);

// Called from Led_Task after every rendered indicator-frame. If the animation is a transient one
// (volume, shutdown, error/ok, battery, ...), the frame is shown on the NeoTrellis' outer 12 pixels
// as replacement for the Neopixel-ring (NEOTRELLIS_RING_OVERLAY). Runs in Led-task-context: the
// frame is only buffered here; all i2c happens in Trellis_Cyclic() (loop-task).
void Trellis_MirrorFromLedTask(const CRGB *frame, int16_t count, LedAnimationType animation);
