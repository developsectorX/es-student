#include "platform/platform.h"

#include "hardware/i2c.h"
#include "pico/stdlib.h"

#include <stdio.h>
#include <string.h>

#define BME_I2C i2c0
#define BME_I2C_SDA 8
#define BME_I2C_SCL 9
#define BME_I2C_BAUD 100000
#define BME_I2C_TIMEOUT_US 30000

void platform_init(void)
{
    stdio_init_all();

    i2c_init(BME_I2C, BME_I2C_BAUD);
    gpio_set_function(BME_I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(BME_I2C_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(BME_I2C_SDA);
    gpio_pull_up(BME_I2C_SCL);
}

bool platform_bme_read(void *iface, uint8_t reg, uint8_t *buf, size_t len)
{
    const platform_bme_bus_t *bus = (const platform_bme_bus_t *)iface;
    absolute_time_t deadline = make_timeout_time_us(BME_I2C_TIMEOUT_US);

    int w = i2c_write_blocking_until(BME_I2C, bus->address, &reg, 1, true, deadline);
    if (w != 1)
    {
        return false;
    }

    int r = i2c_read_blocking_until(BME_I2C, bus->address, buf, len, false, deadline);
    return r == (int)len;
}

bool platform_bme_write(void *iface, uint8_t reg, const uint8_t *data, size_t len)
{
    const platform_bme_bus_t *bus = (const platform_bme_bus_t *)iface;
    uint8_t tmp[257];
    if (len == 0 || len > (sizeof(tmp) - 1))
    {
        return false;
    }

    tmp[0] = reg;
    memcpy(&tmp[1], data, len);

    int w = i2c_write_timeout_us(BME_I2C, bus->address, tmp, len + 1, false, BME_I2C_TIMEOUT_US);
    return w == (int)(len + 1);
}

uint64_t platform_time_us(void *iface)
{
    (void)iface;
    return time_us_64();
}

void platform_bme_log(void *iface, const char *message)
{
    (void)iface;
    puts(message);
}
