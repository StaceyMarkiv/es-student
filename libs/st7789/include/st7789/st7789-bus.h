#pragma once

#include "pif/gpio-pif.h"
#include "pif/spi-pif.h"

typedef struct
{
    spi_pif_t *spi;
    gpio_pif_t *cs;
    gpio_pif_t *dc;
} st7789_bus_t;

bool st7789_bus_write_command(const st7789_bus_t *bus, uint8_t command, const uint8_t *data, size_t size);
// st7789_bus_read_command здесь нет, т.к. данный дисплей работает только на прием информации
bool st7789_bus_begin_write(const st7789_bus_t *bus, uint8_t command);
bool st7789_bus_write_data(const st7789_bus_t *bus, const uint8_t *data, size_t size);
void st7789_bus_end(const st7789_bus_t *bus);
