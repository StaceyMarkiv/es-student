#pragma once

#include "interfaces/pif.h"
#include "ili9341/ili9341-driver.h"
#include "st7789/st7789-driver.h"

typedef struct
{
    ili9341_driver_t ili9341;
    display_mif_t display;
} middleware_t;

// typedef struct
// {
//     st7789_driver_t st7789;
//     display_mif_t display;
// } middleware_t;

middleware_t *middleware_init(pif_t *pif);
