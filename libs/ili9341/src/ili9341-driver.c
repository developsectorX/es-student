#include "ili9341/ili9341-driver.h"

#include <stddef.h>

#define ILI9341_CMD_SLPOUT 0x11
#define ILI9341_CMD_DISPON 0x29
#define ILI9341_CMD_CASET  0x2A
#define ILI9341_CMD_PASET  0x2B
#define ILI9341_CMD_RAMWR  0x2C
#define ILI9341_CMD_MADCTL 0x36
#define ILI9341_CMD_COLMOD 0x3A
#define ILI9341_CMD_RDDID  0x04
#define ILI9341_CMD_RDID4  0xD3

static void ili9341_write_u16be(uint8_t out[2], uint16_t value)
{
    out[0] = (uint8_t)(value >> 8);
    out[1] = (uint8_t)(value & 0xFF);
}

static uint16_t rgb888_to_rgb565(display_mif_color_t color)
{
    uint8_t r = (uint8_t)((color >> 16) & 0xFF);
    uint8_t g = (uint8_t)((color >> 8) & 0xFF);
    uint8_t b = (uint8_t)(color & 0xFF);
    return (uint16_t)(((r & 0xF8u) << 8) | ((g & 0xFCu) << 3) | (b >> 3));
}

static bool ili9341_set_window(const ili9341_driver_t *driver,
                               uint16_t x, uint16_t y,
                               uint16_t width, uint16_t height)
{
    uint16_t x1 = (uint16_t)(x + width - 1);
    uint16_t y1 = (uint16_t)(y + height - 1);
    uint8_t caset[4];
    uint8_t paset[4];
    ili9341_write_u16be(&caset[0], x);
    ili9341_write_u16be(&caset[2], x1);
    ili9341_write_u16be(&paset[0], y);
    ili9341_write_u16be(&paset[2], y1);

    if (!ili9341_bus_write_command(&driver->bus, ILI9341_CMD_CASET, caset, sizeof(caset)))
        return false;
    if (!ili9341_bus_write_command(&driver->bus, ILI9341_CMD_PASET, paset, sizeof(paset)))
        return false;
    return true;
}

void ili9341_init(ili9341_driver_t *driver, display_mif_t *display,
                  spi_pif_t *spi, gpio_pif_t *cs, gpio_pif_t *dc,
                  gpio_pif_t *reset, gpio_pif_t *backlight, time_pif_t *time)
{
    driver->bus.spi = spi;
    driver->bus.cs = cs;
    driver->bus.dc = dc;
    driver->reset = reset;
    driver->backlight = backlight;
    driver->time = time;

    if (display != NULL)
    {
        display->context = driver;
        display->width = ILI9341_WIDTH;
        display->height = ILI9341_HEIGHT;
        display->write = ili9341_display_write;
        display->fill = ili9341_display_fill;
    }
}

bool ili9341_start(const ili9341_driver_t *driver)
{
    /* Backlight off during init */
    ili9341_set_backlight(driver, false);

    /* Hardware reset */
    driver->reset->set(driver->reset->context, false);
    driver->time->delay_ms(driver->time->context, 20);
    driver->reset->set(driver->reset->context, true);
    driver->time->delay_ms(driver->time->context, 150);

    /* Sleep out */
    if (!ili9341_bus_write_command(&driver->bus, ILI9341_CMD_SLPOUT, NULL, 0))
        return false;
    driver->time->delay_ms(driver->time->context, 120);

    /* Pixel format: RGB565 */
    uint8_t colmod = 0x55;
    if (!ili9341_bus_write_command(&driver->bus, ILI9341_CMD_COLMOD, &colmod, 1))
        return false;

    /* Memory access control: MX | BGR (0x48) as required by task */
    uint8_t madctl = 0x48;
    if (!ili9341_bus_write_command(&driver->bus, ILI9341_CMD_MADCTL, &madctl, 1))
        return false;

    /* Display on */
    if (!ili9341_bus_write_command(&driver->bus, ILI9341_CMD_DISPON, NULL, 0))
        return false;
    driver->time->delay_ms(driver->time->context, 20);

    ili9341_set_backlight(driver, true);
    return true;
}

bool ili9341_read_id(const ili9341_driver_t *driver, uint16_t *id)
{
    uint8_t buf[3] = {0};
    /* RDID4 (0xD3) returns: dummy, ID1, ID2, ID3 in some impls; we read 3 bytes after dummy */
    if (!ili9341_bus_read_command(&driver->bus, ILI9341_CMD_RDID4, buf, 3))
        return false;
    /* buf[0]=0x00, buf[1]=0x93, buf[2]=0x41 typically -> combine last two as 0x9341 */
    uint16_t val = (uint16_t)(((uint16_t)buf[1] << 8) | buf[2]);
    if (val == 0x0000 || val == 0xFFFF)
        return false;
    if (id)
        *id = val;
    return true;
}

bool ili9341_bus_test(const ili9341_driver_t *driver)
{
    /* Read MADCTL (0x0B read display status / or use 0x0B RDDMADCTL actually 0x0B is RDMADCTL) */
    uint8_t madctl_before = 0;
    if (!ili9341_bus_read_command(&driver->bus, 0x0B, &madctl_before, 1))
        return false;

    /* Write different value 0xA8 */
    uint8_t alt = 0xA8;
    if (!ili9341_bus_write_command(&driver->bus, ILI9341_CMD_MADCTL, &alt, 1))
        return false;

    uint8_t madctl_readback = 0;
    if (!ili9341_bus_read_command(&driver->bus, 0x0B, &madctl_readback, 1))
        return false;

    /* Restore 0x48 */
    uint8_t restore = 0x48;
    if (!ili9341_bus_write_command(&driver->bus, ILI9341_CMD_MADCTL, &restore, 1))
        return false;

    /* Verify: readback should be 0xA8 (the value we wrote) and before should have been 0x48 */
    (void)madctl_before;
    return madctl_readback == 0xA8;
}

void ili9341_set_backlight(const ili9341_driver_t *driver, bool enabled)
{
    driver->backlight->set(driver->backlight->context, enabled);
}

bool ili9341_write_command(const ili9341_driver_t *driver, uint8_t command, const uint8_t *data, size_t size)
{
    return ili9341_bus_write_command(&driver->bus, command, data, size);
}

bool ili9341_read_command(const ili9341_driver_t *driver, uint8_t command, uint8_t *buffer, size_t length)
{
    return ili9341_bus_read_command(&driver->bus, command, buffer, length);
}

static bool ili9341_write_area(const ili9341_driver_t *driver,
                               uint16_t x, uint16_t y,
                               uint16_t width, uint16_t height,
                               const display_mif_color_t *pixels,
                               display_mif_color_t solid_color,
                               bool use_solid)
{
    if (width == 0 || height == 0)
        return false;
    if ((uint32_t)x + width > ILI9341_WIDTH || (uint32_t)y + height > ILI9341_HEIGHT)
        return false;
    if (!ili9341_set_window(driver, x, y, width, height))
        return false;
    if (!ili9341_bus_begin_write(&driver->bus, ILI9341_CMD_RAMWR))
        return false;

    uint32_t total = (uint32_t)width * (uint32_t)height;
    uint8_t buf[128 * 2];
    const size_t chunk_pixels = sizeof(buf) / 2;

    if (use_solid)
    {
        uint16_t c = rgb888_to_rgb565(solid_color);
        for (size_t i = 0; i < chunk_pixels; i++)
        {
            buf[2 * i] = (uint8_t)(c >> 8);
            buf[2 * i + 1] = (uint8_t)(c & 0xFF);
        }
        uint32_t remaining = total;
        while (remaining > 0)
        {
            size_t n = remaining > chunk_pixels ? chunk_pixels : remaining;
            if (!ili9341_bus_write_data(&driver->bus, buf, n * 2))
            {
                ili9341_bus_end(&driver->bus);
                return false;
            }
            remaining -= (uint32_t)n;
        }
    }
    else
    {
        uint32_t offset = 0;
        while (offset < total)
        {
            size_t n = total - offset;
            if (n > chunk_pixels)
                n = chunk_pixels;
            for (size_t i = 0; i < n; i++)
            {
                uint16_t c = rgb888_to_rgb565(pixels[offset + i]);
                buf[2 * i] = (uint8_t)(c >> 8);
                buf[2 * i + 1] = (uint8_t)(c & 0xFF);
            }
            if (!ili9341_bus_write_data(&driver->bus, buf, n * 2))
            {
                ili9341_bus_end(&driver->bus);
                return false;
            }
            offset += (uint32_t)n;
        }
    }

    ili9341_bus_end(&driver->bus);
    return true;
}

bool ili9341_display_write(void *context, uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                           const uint32_t *pixels)
{
    const ili9341_driver_t *driver = context;
    if (pixels == NULL)
        return false;
    return ili9341_write_area(driver, x, y, width, height, pixels, 0, false);
}

bool ili9341_display_fill(void *context, uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                          uint32_t color)
{
    const ili9341_driver_t *driver = context;
    return ili9341_write_area(driver, x, y, width, height, NULL, color, true);
}
