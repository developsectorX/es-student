#include "platform/platform.h"

#include "hardware/i2c.h"
#include "hardware/spi.h"
#include "pico/i2c_slave.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"

#define I2C_MASTER i2c0
#define I2C_SLAVE  i2c1
#define SPI_MASTER spi0
#define SPI_SLAVE  spi1

#define I2C_MASTER_SDA 8
#define I2C_MASTER_SCL 9
#define I2C_SLAVE_SDA  6
#define I2C_SLAVE_SCL  7

#define SPI_MASTER_SCK  2
#define SPI_MASTER_MOSI 3
#define SPI_MASTER_MISO 4

#define SPI_SLAVE_SCK  10
#define SPI_SLAVE_MOSI 11
#define SPI_SLAVE_MISO 12
#define SPI_SLAVE_CS   13

#define BUS_HZ 100000
#define I2C_TIMEOUT_US 10000
#define SPI_CS_HOLD_US 2

static const uint cs_pins[PLATFORM_SPI_CS_MAX] = {16u, 5u};

static platform_reg_read_fn slave_read;
static platform_reg_write_fn slave_write;
static volatile uint8_t slave_reg;
static volatile uint8_t slave_phase; /* 0=wait reg, 1=wait value, 2=done */

static void i2c_slave_handler(i2c_inst_t *i2c, i2c_slave_event_t event)
{
    switch (event)
    {
    case I2C_SLAVE_RECEIVE:
        while (i2c_get_read_available(i2c))
        {
            uint8_t b = i2c_read_byte_raw(i2c);
            if (slave_phase == 0)
            {
                slave_reg = b;
                slave_phase = 1;
            }
            else if (slave_phase == 1)
            {
                if (slave_write)
                {
                    slave_write(slave_reg, b);
                }
                slave_phase = 2;
            }
        }
        break;
    case I2C_SLAVE_REQUEST:
        i2c_write_byte_raw(i2c, slave_read ? slave_read(slave_reg) : 0xFF);
        break;
    case I2C_SLAVE_FINISH:
        slave_phase = 0;
        break;
    default:
        break;
    }
}

void platform_init(void)
{
    stdio_init_all();

    i2c_init(I2C_MASTER, BUS_HZ);
    gpio_set_function(I2C_MASTER_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_MASTER_SCL, GPIO_FUNC_I2C);
    gpio_disable_pulls(I2C_MASTER_SDA);
    gpio_disable_pulls(I2C_MASTER_SCL);

    for (uint i = 0; i < PLATFORM_SPI_CS_MAX; i++)
    {
        gpio_init(cs_pins[i]);
        gpio_put(cs_pins[i], 1);
        gpio_set_dir(cs_pins[i], GPIO_OUT);
    }

    spi_init(SPI_MASTER, BUS_HZ);
    spi_set_format(SPI_MASTER, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
    gpio_set_function(SPI_MASTER_SCK, GPIO_FUNC_SPI);
    gpio_set_function(SPI_MASTER_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(SPI_MASTER_MISO, GPIO_FUNC_SPI);
    gpio_pull_down(SPI_MASTER_MISO);
}

bool platform_i2c_write_reg(uint8_t addr, uint8_t reg, uint8_t value)
{
    uint8_t buf[2] = {reg, value};
    int r = i2c_write_timeout_us(I2C_MASTER, addr, buf, 2, false, I2C_TIMEOUT_US);
    return r == 2;
}

bool platform_i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *value)
{
    int w = i2c_write_timeout_us(I2C_MASTER, addr, &reg, 1, true, I2C_TIMEOUT_US);
    if (w != 1)
    {
        return false;
    }
    int r = i2c_read_timeout_us(I2C_MASTER, addr, value, 1, false, I2C_TIMEOUT_US);
    return r == 1;
}

void platform_spi_write_reg(uint8_t cs, uint8_t reg, uint8_t value)
{
    uint8_t buf[2] = {reg, value};
    gpio_put(cs_pins[cs], 0);
    spi_write_blocking(SPI_MASTER, buf, 2);
    busy_wait_us_32(SPI_CS_HOLD_US);
    gpio_put(cs_pins[cs], 1);
}

uint8_t platform_spi_read_reg(uint8_t cs, uint8_t reg, uint8_t pause_us)
{
    uint8_t value = 0;
    gpio_put(cs_pins[cs], 0);
    spi_write_blocking(SPI_MASTER, &reg, 1);
    if (pause_us > 0)
    {
        busy_wait_us_32(pause_us);
    }
    spi_read_blocking(SPI_MASTER, 0x00, &value, 1);
    busy_wait_us_32(SPI_CS_HOLD_US);
    gpio_put(cs_pins[cs], 1);
    return value;
}

void platform_run_on_core1(void (*entry)(void))
{
    multicore_launch_core1(entry);
}

void platform_slave_setup(uint8_t i2c_addr, platform_reg_read_fn on_read, platform_reg_write_fn on_write)
{
    slave_read = on_read;
    slave_write = on_write;
    slave_phase = 0;
    slave_reg = 0;

    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
    gpio_put(PICO_DEFAULT_LED_PIN, 0);

    platform_spi_slave_begin();
    gpio_set_function(SPI_SLAVE_SCK, GPIO_FUNC_SPI);
    gpio_set_function(SPI_SLAVE_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(SPI_SLAVE_MISO, GPIO_FUNC_SPI);
    gpio_set_function(SPI_SLAVE_CS, GPIO_FUNC_SPI);
    gpio_pull_up(SPI_SLAVE_CS);

    i2c_init(I2C_SLAVE, BUS_HZ);
    gpio_set_function(I2C_SLAVE_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SLAVE_SCL, GPIO_FUNC_I2C);
    gpio_disable_pulls(I2C_SLAVE_SDA);
    gpio_disable_pulls(I2C_SLAVE_SCL);
    i2c_slave_init(I2C_SLAVE, i2c_addr, i2c_slave_handler);
}

void platform_spi_slave_begin(void)
{
    spi_init(SPI_SLAVE, BUS_HZ);
    spi_set_format(SPI_SLAVE, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
    spi_set_slave(SPI_SLAVE, true);
    spi_get_hw(SPI_SLAVE)->dr = 0x00;
}

bool platform_spi_slave_is_selected(void)
{
    return !gpio_get(SPI_SLAVE_CS);
}

bool platform_spi_slave_try_read(uint8_t *byte)
{
    if (!spi_is_readable(SPI_SLAVE))
    {
        return false;
    }
    *byte = (uint8_t)spi_get_hw(SPI_SLAVE)->dr;
    return true;
}

void platform_spi_slave_put(uint8_t byte)
{
    spi_get_hw(SPI_SLAVE)->dr = byte;
}

void platform_led(bool on)
{
    gpio_put(PICO_DEFAULT_LED_PIN, on);
}
