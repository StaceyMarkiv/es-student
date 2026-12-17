#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef uint32_t display_mif_color_t;

typedef bool (*display_mif_write_t)(void *context, uint16_t x, uint16_t y,
                                    uint16_t width, uint16_t height,
                                    const display_mif_color_t *pixels);

typedef bool (*display_mif_fill_t)(void *context, uint16_t x, uint16_t y,
                                   uint16_t width, uint16_t height,
                                   display_mif_color_t color);

typedef struct
{
    void *context;
    uint16_t width;
    uint16_t height;
    display_mif_write_t write; // принимает координаты и размеры прямоугольника отдельными аргументами, затем массив цветов RGB888 в порядке строк
    display_mif_fill_t fill;   // принимает те же координаты и размеры и один цвет
} display_mif_t;
