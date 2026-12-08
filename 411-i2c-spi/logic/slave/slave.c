#include "slave.h"

#include "platform/platform.h"
#include <stdatomic.h>

static atomic_uchar g_led;

static uint8_t reg_read(uint8_t reg)
{
    if (reg == SLAVE_REG_STATE)
    {
        return atomic_load(&g_led) ? 1 : 0;
    }
    return 0xFF;
}

static void reg_write(uint8_t reg, uint8_t value)
{
    if (reg == SLAVE_REG_CMD)
    {
        if (value == 'e')
        {
            atomic_store(&g_led, 1);
        }
        else if (value == 'd')
        {
            atomic_store(&g_led, 0);
        }
    }
    else if (reg == SLAVE_REG_STATE)
    {
        if (value == 0 || value == 1)
        {
            atomic_store(&g_led, value);
        }
    }
}

static enum {
    SPI_WAIT_CMD,
    SPI_WAIT_DATA,
    SPI_DONE
} spi_state;

static uint8_t spi_reg;
static bool spi_is_read;

static void spi_handle_byte(uint8_t byte)
{
    if (spi_state == SPI_WAIT_CMD)
    {
        spi_reg = (uint8_t)(byte & 0x7Fu);
        spi_is_read = (byte & 0x80u) != 0;
        if (spi_is_read)
        {
            platform_spi_slave_put(reg_read(spi_reg));
        }
        else
        {
            platform_spi_slave_put(0x00);
        }
        spi_state = SPI_WAIT_DATA;
    }
    else if (spi_state == SPI_WAIT_DATA)
    {
        if (!spi_is_read)
        {
            reg_write(spi_reg, byte);
        }
        spi_state = SPI_DONE;
    }
    /* SPI_DONE: ignore until deselect */
}

void slave_init(void)
{
    atomic_store(&g_led, 0);
    spi_state = SPI_WAIT_CMD;
    spi_reg = 0;
    spi_is_read = false;
    platform_slave_setup(SLAVE_ADDR, reg_read, reg_write);
}

void slave_poll(void)
{
    uint8_t b;
    while (platform_spi_slave_try_read(&b))
    {
        spi_handle_byte(b);
    }

    if (spi_state != SPI_WAIT_CMD && !platform_spi_slave_is_selected())
    {
        platform_spi_slave_begin();
        spi_state = SPI_WAIT_CMD;
    }

    platform_led(atomic_load(&g_led) != 0);
}
