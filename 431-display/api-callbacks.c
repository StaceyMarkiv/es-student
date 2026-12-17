#include "api/api-commands.h"
#include "api-callbacks.h"
#include "api-parser/api-parser.h"

#include "display/display.h"
#include "middleware/middleware.h"

#include <stdio.h>

static const ili9341_driver_t *ili9341 = NULL;
// static const st7789_driver_t *st7789 = NULL;
static const display_mif_t *display = NULL;

bool api_init(void *context)
{
    if (context == NULL)
    {
        return false;
    }

    const middleware_t *middleware = context;
    ili9341 = &middleware->ili9341;

    if (!ili9341_bus_test(ili9341))
        return false;

    // Указатель на интерфейс сохраняется после успешной проверки шины
    display = &middleware->display;

    return true;
}

// bool api_init(void *context)
// {
//     if (context == NULL)
//         return false;

//     const middleware_t *middleware = context;
//     st7789 = &middleware->st7789;

//     display = &middleware->display;

//     return true;
// }

static void version_command(const command_t *command)
{
    if (command->argc != 0)
    {
        puts("ERR_ARGS");
        return;
    }

    puts("OK 431-display");
}

static void test_bus_command(const command_t *command)
{
    // При успешной проверке команда disp_test_bus отвечает OK MADCTL 0x48 0xA8 RESTORED.
    if (command->argc != 0)
    {
        puts("ERR_ARGS");
        return;
    }

    if (!ili9341_bus_test(ili9341))
    {
        puts("ERR_DISPLAY");
        return;
    }

    puts("OK MADCTL 0x48 0xA8 RESTORED");
}

static void read_id_command(const command_t *command)
{
    /*
        Для диагностики ili9341_read_id читает два байта модели через индекс 0x12 и следующий. При сбое
        чтения, 0x0000 или 0xFFFF функция возвращает false, а команда disp_id отвечает ERR_DISPLAY.
    */
    if (command->argc != 0)
    {
        puts("ERR_ARGS");
        return;
    }

    uint16_t id;

    if (!ili9341_read_id(ili9341, &id))
    {
        puts("ERR_DISPLAY");
        return;
    }

    printf("OK ID 0x%04X\n", (unsigned)id);
}

static void backlight_command(const command_t *command)
{
    bool enabled;

    if (!api_parse_backlight(command, &enabled))
    {
        puts("ERR_ARGS");
        return;
    }

    ili9341_set_backlight(ili9341, enabled);
    puts("OK");
}

static void size_command(const command_t *command)
{
    if (command->argc != 0)
    {
        puts("ERR_ARGS");
        return;
    }

    if (display == NULL)
    {
        puts("ERR_DISPLAY");
        return;
    }

    printf("OK %u %u\n", display->width, display->height);
}

static void screen_command(const command_t *command)
{
    display_mif_color_t rgb;

    if (!api_parse_screen(command, &rgb))
    {
        puts("ERR_ARGS");
        return;
    }

    // printf("%x6\n", (unsigned)rgb);

    if (display == NULL)
    {
        puts("ERR_DISPLAY");
        return;
    }

    if (!display_screen(display, rgb))
    {
        puts("ERR_DISPLAY");
        return;
    }

    puts("OK");
}

const api_command_t api_commands[] = {
    {"version", "show firmware name", version_command},
    {"disp_test_bus", "check SPI connection", test_bus_command},
    {"disp_id", "read controller ID", read_id_command},
    {"disp_size", "show screen size", size_command},
    {"disp_backlight", "<0|1>", backlight_command},
    {"disp_screen", "<color>", screen_command},
};

const uint32_t api_command_count = sizeof api_commands / sizeof api_commands[0];
