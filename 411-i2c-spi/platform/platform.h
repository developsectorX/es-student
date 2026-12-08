#pragma once

#include <stdbool.h>
#include <stdint.h>

void platform_init(void);

bool platform_i2c_write_reg(uint8_t addr, uint8_t reg, uint8_t value);
bool platform_i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *value);

enum { PLATFORM_SPI_CS_MAX = 2 };

void platform_spi_write_reg(uint8_t cs, uint8_t reg, uint8_t value);
uint8_t platform_spi_read_reg(uint8_t cs, uint8_t reg, uint8_t pause_us);

void platform_run_on_core1(void (*entry)(void));

typedef uint8_t (*platform_reg_read_fn)(uint8_t reg);
typedef void (*platform_reg_write_fn)(uint8_t reg, uint8_t value);

void platform_slave_setup(uint8_t i2c_addr, platform_reg_read_fn on_read, platform_reg_write_fn on_write);
void platform_spi_slave_begin(void);
bool platform_spi_slave_is_selected(void);
bool platform_spi_slave_try_read(uint8_t *byte);
void platform_spi_slave_put(uint8_t byte);

void platform_led(bool on);
