// Minimal ESP-IDF SPI-master stub for host-side syntax-checking (only the types LedDriver.h stores)
#pragma once
#include <cstddef>
#include <cstdint>
typedef struct spi_device_t *spi_device_handle_t;
typedef struct {
	uint32_t flags;
	size_t length;
	const void *tx_buffer;
} spi_transaction_t;
