// Minimal Arduino/ESP32 stub for host-side syntax-checking of ESPuino sources
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

using String = std::string;

#define IRAM_ATTR
#define INPUT		 0x01
#define OUTPUT		 0x03
#define INPUT_PULLUP 0x05
#define LOW			 0x0
#define HIGH		 0x1
#define ONLOW		 0x04

#define ESP_ARDUINO_VERSION_MAJOR 3
#define ESP_ARDUINO_VERSION_MINOR 3
#define ESP_ARDUINO_VERSION_PATCH 9

typedef bool boolean;
typedef uint8_t byte;

// Deliberately without virtual write-overloads: the real Adafruit_seesaw hides Print::write,
// which would trip -Woverloaded-virtual under -Werror in this host-check
class Print {
public:
	virtual ~Print() { }
};

unsigned long millis();
unsigned long micros();
void delay(unsigned long);
void delayMicroseconds(unsigned int);
void pinMode(uint8_t pin, uint8_t mode);
int digitalRead(uint8_t pin);
void digitalWrite(uint8_t pin, uint8_t val);
#define digitalPinToInterrupt(p) (p)
void attachInterrupt(uint8_t pin, void (*isr)(), int mode);
void detachInterrupt(uint8_t pin);

// freertos / esp32 critical sections
typedef struct {
	int dummy;
} portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED \
	{ 0 }
#define portENTER_CRITICAL(mux) ((void) (mux))
#define portEXIT_CRITICAL(mux)	((void) (mux))

typedef void *QueueHandle_t;
typedef void *SemaphoreHandle_t;
typedef int BaseType_t;
#define pdTRUE 1
#define pdPASS 1
int xQueueSend(QueueHandle_t, const void *, unsigned int);
SemaphoreHandle_t xSemaphoreCreateBinary();
int xSemaphoreTake(SemaphoreHandle_t, unsigned int);
int xSemaphoreGiveFromISR(SemaphoreHandle_t, void *);

// esp32 timers
typedef struct hw_timer_s hw_timer_t;
hw_timer_t *timerBegin(uint32_t frequency);
void timerAttachInterrupt(hw_timer_t *, void (*)());
void timerAlarm(hw_timer_t *, uint64_t, bool, uint64_t);

// sleep/wakeup
typedef int gpio_num_t;
#define ESP_ERR_INVALID_ARG 0x102
int esp_sleep_enable_ext0_wakeup(gpio_num_t, int);
typedef enum { ESP_SLEEP_WAKEUP_UNDEFINED,
	ESP_SLEEP_WAKEUP_ALL,
	ESP_SLEEP_WAKEUP_EXT0,
	ESP_SLEEP_WAKEUP_EXT1,
	ESP_SLEEP_WAKEUP_TIMER } esp_sleep_wakeup_cause_t;
esp_sleep_wakeup_cause_t esp_sleep_get_wakeup_cause();

// adc
typedef enum { ADC_0db,
	ADC_2_5db,
	ADC_6db,
	ADC_11db } adc_attenuation_t;

#define EXT_RAM_BSS_ATTR

// psram
bool psramFound();
void *ps_malloc(size_t size);
