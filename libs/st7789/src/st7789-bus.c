#include "st7789/st7789-bus.h"

void st7789_bus_end(const st7789_bus_t *bus)
{
    bus->cs->set(bus->cs->context, true);
}

bool st7789_bus_write_data(const st7789_bus_t *bus, const uint8_t *data, size_t size)
{
    return bus->spi->write(bus->spi->context, data, size) == size;
}

static bool begin_command(const st7789_bus_t *bus, uint8_t command)
{
    bus->cs->set(bus->cs->context, false);
    bus->dc->set(bus->dc->context, false);
    if (st7789_bus_write_data(bus, &command, 1))
        return true;

    st7789_bus_end(bus);
    return false;
}

bool st7789_bus_begin_write(const st7789_bus_t *bus, uint8_t command)
{
    if (!begin_command(bus, command))
        return false;

    bus->dc->set(bus->dc->context, true);
    return true;
}

bool st7789_bus_write_command(const st7789_bus_t *bus, uint8_t command, const uint8_t *data, size_t size)
{
    if (data == NULL)
    {
        // при записи без параметров вызовите begin_command
        if (!begin_command(bus, command))
            return false;

        // и закончите транзакцию через st7789_bus_end
        st7789_bus_end(bus);
        return true;
    }
    else
    {
        // если есть данные, используйте st7789_bus_begin_write
        if (!st7789_bus_begin_write(bus, command))
            return false;

        // передайте буфер через st7789_bus_write_data
        size_t writen_size = st7789_bus_write_data(bus, data, size);

        // и поднимите CS перед возвратом результата
        st7789_bus_end(bus);

        return writen_size == size;
    }
}
