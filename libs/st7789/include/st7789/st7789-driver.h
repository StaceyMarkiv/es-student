#pragma once

#include "st7789/st7789-bus.h"

#include "pif/time-pif.h"
#include "mif/display-mif.h"

#define st7789_WIDTH 240
#define st7789_HEIGHT 320

typedef struct
{
    st7789_bus_t bus;

    gpio_pif_t *reset;
    gpio_pif_t *backlight;
    time_pif_t *time;
} st7789_driver_t;

void st7789_init(st7789_driver_t *driver, display_mif_t *display,
                  spi_pif_t *spi, gpio_pif_t *cs, gpio_pif_t *dc,
                  gpio_pif_t *reset, gpio_pif_t *backlight, time_pif_t *time);
bool st7789_start(const st7789_driver_t *driver);

bool st7789_read_id(const st7789_driver_t *driver, uint16_t *id);
bool st7789_bus_test(const st7789_driver_t *driver);

void st7789_set_backlight(const st7789_driver_t *driver, bool enabled);
bool st7789_write_command(const st7789_driver_t *driver, uint8_t command, const uint8_t *data, size_t size);
bool st7789_read_command(const st7789_driver_t *driver, uint8_t command, uint8_t *buffer, size_t length);

bool st7789_display_write(void *context, uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                           const uint32_t *pixels);
bool st7789_display_fill(void *context, uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                          uint32_t color);
