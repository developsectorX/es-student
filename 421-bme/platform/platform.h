#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t address;
} platform_bme_bus_t;

void platform_init(void);
bool platform_bme_read(void *iface, uint8_t reg, uint8_t *buf, size_t len);
bool platform_bme_write(void *iface, uint8_t reg, const uint8_t *data, size_t len);
uint64_t platform_time_us(void *iface);
void platform_bme_log(void *iface, const char *message);
