#include "ili9341/ili9341-bus.h"

#include <stddef.h>

static void begin_command(const ili9341_bus_t *bus, bool command)
{
    bus->cs->set(bus->cs->context, false);
    bus->dc->set(bus->dc->context, !command);
}

void ili9341_bus_end(const ili9341_bus_t *bus)
{
    bus->cs->set(bus->cs->context, true);
}

bool ili9341_bus_write_command(const ili9341_bus_t *bus, uint8_t command, const uint8_t *data, size_t size)
{
    begin_command(bus, true);
    if (bus->spi->write(bus->spi->context, &command, 1) != 1)
    {
        ili9341_bus_end(bus);
        return false;
    }

    if (size > 0)
    {
        bus->dc->set(bus->dc->context, true);
        if (bus->spi->write(bus->spi->context, data, size) != size)
        {
            ili9341_bus_end(bus);
            return false;
        }
    }

    ili9341_bus_end(bus);
    return true;
}

bool ili9341_bus_begin_write(const ili9341_bus_t *bus, uint8_t command)
{
    begin_command(bus, true);
    if (bus->spi->write(bus->spi->context, &command, 1) != 1)
    {
        ili9341_bus_end(bus);
        return false;
    }
    bus->dc->set(bus->dc->context, true);
    return true;
}

bool ili9341_bus_write_data(const ili9341_bus_t *bus, const uint8_t *data, size_t size)
{
    if (size == 0)
        return true;
    return bus->spi->write(bus->spi->context, data, size) == size;
}

bool ili9341_bus_read_command(const ili9341_bus_t *bus, uint8_t command, uint8_t *buffer, size_t length)
{
    if (buffer == NULL || length == 0)
        return false;

    begin_command(bus, true);
    if (bus->spi->write(bus->spi->context, &command, 1) != 1)
    {
        ili9341_bus_end(bus);
        return false;
    }

    /* switch to data/input phase for read */
    bus->dc->set(bus->dc->context, true);

    size_t received = bus->spi->read(bus->spi->context, buffer, length);
    ili9341_bus_end(bus);
    return received == length;
}
