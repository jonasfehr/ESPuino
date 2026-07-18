#pragma once

#ifdef CONFIG_IDF_TARGET_ESP32S3
	#define MAX_GPIO 47
#else
	#define MAX_GPIO 39
#endif

// Channels of the (optional) button-matrix-expander (second PCA9555)
#define BUTTON_MATRIX_CHANNEL_MIN 200
#define BUTTON_MATRIX_CHANNEL_MAX 215

void Port_Init(void);
void Port_Cyclic(void);
bool Port_Read(const uint8_t _channel);
void Port_Write(const uint8_t _channel, const bool _newState, const bool _initGpio);
void Port_SetMatrixInterruptChannel(const uint8_t _channel);
void Port_Exit(void);
