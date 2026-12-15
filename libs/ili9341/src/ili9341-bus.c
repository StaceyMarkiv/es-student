#include "ili9341/ili9341-bus.h"

void ili9341_bus_end(const ili9341_bus_t *bus)
{
    bus->cs->set(bus->cs->context, true);
}

bool ili9341_bus_write_data(const ili9341_bus_t *bus, const uint8_t *data, size_t size)
{
    return bus->spi->write(bus->spi->context, data, size) == size;
}

static bool begin_command(const ili9341_bus_t *bus, uint8_t command)
{
    bus->cs->set(bus->cs->context, false);
    bus->dc->set(bus->dc->context, false);
    if (ili9341_bus_write_data(bus, &command, 1))
        return true;

    ili9341_bus_end(bus);
    return false;
}

bool ili9341_bus_begin_write(const ili9341_bus_t *bus, uint8_t command)
{
    if (!begin_command(bus, command))
        return false;

    bus->dc->set(bus->dc->context, true);
    return true;
}

bool ili9341_bus_write_command(const ili9341_bus_t *bus, uint8_t command, const uint8_t *data, size_t size)
{
    if (data == NULL)
    {
        // при записи без параметров вызовите begin_command
        if (!begin_command(bus, command))
            return false;

        // и закончите транзакцию через ili9341_bus_end
        ili9341_bus_end(bus);
        return true;
    }
    else
    {
        // если есть данные, используйте ili9341_bus_begin_write
        if (!ili9341_bus_begin_write(bus, command))
            return false;

        // передайте буфер через ili9341_bus_write_data
        size_t writen_size = ili9341_bus_write_data(bus, data, size);

        // и поднимите CS перед возвратом результата
        ili9341_bus_end(bus);

        return writen_size == size;
    }
}

bool ili9341_bus_read_command(const ili9341_bus_t *bus, uint8_t command, uint8_t *buffer, size_t length)
{
    // вызовите begin_command
    if (!begin_command(bus, command))
        return false;

    // После успешной записи поднимите D/C
    bus->dc->set(bus->dc->context, true);

    // и прочитайте указанный объём данных через bus->spi->read
    size_t read_length = bus->spi->read(bus->spi->context, buffer, length);

    // поднимите CS
    ili9341_bus_end(bus);

    // и верните результат сравнения числа прочитанных байтов с запрошенным
    return read_length == length;
}
