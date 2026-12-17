#include "st7789/st7789-driver.h"

#define ST7789_RDDMADCTL 0x0B
#define ST7789_MADCTL 0x36
#define ST7789_RDID4 0xD3
#define ST7789_READ_INDEX 0xD9
#define ST7789_ID_FIRST_INDEX 0x12

#define ST7789_SLPOUT 0x11
#define ST7789_DISPON 0x29
#define ST7789_CASET 0x2A
#define ST7789_PASET 0x2B
#define ST7789_RAMWR 0x2C
#define ST7789_COLMOD 0x3A
#define ST7789_PORTRAIT_BGR 0x48
#define ST7789_RGB565 0x55
#define ST7789_PIXELS_PER_WRITE 64

// переводит цвет из формата RGB888 (32-битное значение вида 0xRRGGBB) в RGB565 (16 бит)
static uint16_t rgb565(uint32_t color)
{
    return (uint16_t)(((color >> 8) & 0xF800u) | // Красный: сдвиг на 8 ставит старший байт на место битов 15–8, маска 0xF800 (11111 000000 00000) оставляет верхние 5 бит красного на позициях 15–11
                      ((color >> 5) & 0x07E0u) | // Зелёный: сдвиг на 5 и маска 0x07E0 (00000 111111 00000) оставляют верхние 6 бит зелёного на позициях 10–5
                      ((color >> 3) & 0x001Fu)); // Синий: сдвиг на 3 и маска 0x001F оставляют верхние 5 бит синего на позициях 4–0.
    // Затем всё склеивается через OR в одно 16-битное слово.
}

static void pack_pixel(uint8_t *bytes, uint16_t pixel)
{
    bytes[0] = (uint8_t)(pixel >> 8);
    bytes[1] = (uint8_t)pixel;
}

static bool set_range(const st7789_driver_t *driver, uint8_t command,
                      uint16_t start, uint16_t stop)
{
    uint8_t bytes[4];
    pack_pixel(bytes, start);
    pack_pixel(bytes + 2, stop);
    return st7789_write_command(driver, command, bytes, sizeof bytes);
}

void st7789_init(st7789_driver_t *driver, display_mif_t *display_mif,
                 spi_pif_t *spi, gpio_pif_t *cs, gpio_pif_t *dc,
                 gpio_pif_t *reset, gpio_pif_t *backlight, time_pif_t *time)
{
    driver->bus.spi = spi;
    driver->bus.cs = cs;
    driver->bus.dc = dc;

    driver->reset = reset;
    driver->backlight = backlight;
    driver->time = time;

    // настройка интерфейса дисплея
    display_mif->context = driver;
    display_mif->width = ST7789_WIDTH;
    display_mif->height = ST7789_HEIGHT;
    display_mif->write = st7789_display_write;
    display_mif->fill = st7789_display_fill;
}

static void st7789_reset(const st7789_driver_t *driver)
{
    driver->reset->set(driver->reset->context, false);
    driver->time->delay_ms(driver->time->context, 20);
    driver->reset->set(driver->reset->context, true);
    driver->time->delay_ms(driver->time->context, 150);
}

bool st7789_start(const st7789_driver_t *driver)
{
    const uint8_t format = ST7789_RGB565, orientation = ST7789_PORTRAIT_BGR;

    // Сделайте аппаратный сброс.
    // st7789_set_backlight(driver, false);
    st7789_reset(driver);
    if (!st7789_write_command(driver, ST7789_SLPOUT, NULL, 0))
        return false;

    // После SLPOUT выдержите 120 мс.
    driver->time->delay_ms(driver->time->context, 120);

    if (!st7789_write_command(driver, ST7789_COLMOD, &format, 1) ||      // формат RGB565
        !st7789_write_command(driver, ST7789_MADCTL, &orientation, 1) || // ориентация 0x48
        !st7789_write_command(driver, ST7789_DISPON, NULL, 0))           // включение вывода изображения командой DISPON
        return false;

    // st7789_set_backlight(driver, true);
    return true;
}

// void st7789_set_backlight(const st7789_driver_t *driver, bool enabled)
// {
//     driver->backlight->set(driver->backlight->context, enabled);
// }

bool st7789_write_command(const st7789_driver_t *driver, uint8_t command,
                          const uint8_t *data, size_t size)
{
    return st7789_bus_write_command(&driver->bus, command, data, size);
}

/*
    CASET задаёт диапазон столбцов, PASET — диапазон строк.
    Концы обоих диапазонов входят в окно. Для ширины 2 при X = 2 это столбцы 2 и 3.
    Координаты передаются парами байтов в том же порядке. - set_range()
*/
static bool write_area(const st7789_driver_t *driver,
                       uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                       const uint32_t *pixels, uint32_t color)
{
    // Проверьте границы
    if (width == 0 || height == 0 ||
        (uint32_t)x + width > ST7789_WIDTH ||
        (uint32_t)y + height > ST7789_HEIGHT)
        return false;

    // и задайте столбцы и строки.
    const st7789_bus_t *bus = &driver->bus;
    if (!set_range(driver, ST7789_CASET, x, x + width - 1) ||
        !set_range(driver, ST7789_PASET, y, y + height - 1) ||
        !st7789_bus_begin_write(bus, ST7789_RAMWR))
        return false;

    // После RAMWR отправьте пиксели порциями до 64 (ILI9341_PIXELS_PER_WRITE), удерживая CS активным.
    uint8_t bytes[2 * ST7789_PIXELS_PER_WRITE];
    uint32_t remaining = (uint32_t)width * height;
    uint16_t fill = rgb565(color); // Каждый цвет преобразуется в RGB565.
    if (pixels == NULL)
        for (size_t i = 0; i < ST7789_PIXELS_PER_WRITE; ++i)
            pack_pixel(bytes + 2 * i, fill);

    bool ok = true;
    while (ok && remaining != 0)
    {
        size_t count = remaining < ST7789_PIXELS_PER_WRITE ? remaining : ST7789_PIXELS_PER_WRITE;
        if (pixels != NULL)
            for (size_t i = 0; i < count; ++i)
                pack_pixel(bytes + 2 * i, rgb565(*pixels++));
        ok = st7789_bus_write_data(bus, bytes, 2 * count);
        remaining -= count;
    }

    // При короткой записи (записано не все) функция возвращает false (ok == false) и освобождает шину.
    st7789_bus_end(bus);
    return ok;
}

bool st7789_display_write(void *context, uint16_t x, uint16_t y,
                          uint16_t width, uint16_t height, const uint32_t *pixels)
{
    return pixels != NULL && write_area(context, x, y, width, height, pixels, 0);
}

bool st7789_display_fill(void *context, uint16_t x, uint16_t y,
                         uint16_t width, uint16_t height, uint32_t color)
{
    return write_area(context, x, y, width, height, NULL, color);
}
