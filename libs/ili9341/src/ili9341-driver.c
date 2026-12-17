#include "ili9341/ili9341-driver.h"

#define ILI9341_RDDMADCTL 0x0B
#define ILI9341_MADCTL 0x36
#define ILI9341_RDID4 0xD3
#define ILI9341_READ_INDEX 0xD9
#define ILI9341_ID_FIRST_INDEX 0x12

#define ILI9341_SLPOUT 0x11
#define ILI9341_DISPON 0x29
#define ILI9341_CASET 0x2A
#define ILI9341_PASET 0x2B
#define ILI9341_RAMWR 0x2C
#define ILI9341_COLMOD 0x3A
#define ILI9341_PORTRAIT_BGR 0x48
#define ILI9341_RGB565 0x55 // задаёт формат RGB565
#define ILI9341_PIXELS_PER_WRITE 64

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

static bool set_range(const ili9341_driver_t *driver, uint8_t command,
                      uint16_t start, uint16_t stop)
{
    uint8_t bytes[4];
    pack_pixel(bytes, start);
    pack_pixel(bytes + 2, stop);
    return ili9341_write_command(driver, command, bytes, sizeof bytes);
}

void ili9341_init(ili9341_driver_t *driver, display_mif_t *display_mif,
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
    display_mif->width = ILI9341_WIDTH;
    display_mif->height = ILI9341_HEIGHT;
    display_mif->write = ili9341_display_write;
    display_mif->fill = ili9341_display_fill;
}

static void ili9341_reset(const ili9341_driver_t *driver)
{
    driver->reset->set(driver->reset->context, false);
    driver->time->delay_ms(driver->time->context, 20);
    driver->reset->set(driver->reset->context, true);
    driver->time->delay_ms(driver->time->context, 150);
}

bool ili9341_start(const ili9341_driver_t *driver)
{
    const uint8_t format = ILI9341_RGB565, orientation = ILI9341_PORTRAIT_BGR;

    // Сделайте аппаратный сброс.
    ili9341_set_backlight(driver, false);
    ili9341_reset(driver);
    if (!ili9341_write_command(driver, ILI9341_SLPOUT, NULL, 0))
        return false;

    // После SLPOUT выдержите 120 мс.
    driver->time->delay_ms(driver->time->context, 120);

    if (!ili9341_write_command(driver, ILI9341_COLMOD, &format, 1) ||      // формат RGB565
        !ili9341_write_command(driver, ILI9341_MADCTL, &orientation, 1) || // ориентация 0x48
        !ili9341_write_command(driver, ILI9341_DISPON, NULL, 0))           // включение вывода изображения командой DISPON
        return false;

    // После успешного запуска включите подсветку.
    ili9341_set_backlight(driver, true);

    return true;
}

bool ili9341_read_id(const ili9341_driver_t *driver, uint16_t *id)
{
    uint8_t reply[2];
    for (size_t i = 0; i < sizeof reply; ++i)
    {
        uint8_t index = (uint8_t)(ILI9341_ID_FIRST_INDEX + i);
        if (!ili9341_write_command(driver, ILI9341_READ_INDEX, &index, 1) ||
            !ili9341_read_command(driver, ILI9341_RDID4, &reply[i], 1))
            return false;
    }

    uint16_t value = (uint16_t)((uint16_t)reply[0] << 8) | reply[1];
    if (value == 0 || value == UINT16_MAX)
        return false;

    *id = value;
    return true;
}

void ili9341_set_backlight(const ili9341_driver_t *driver, bool enabled)
{
    driver->backlight->set(driver->backlight->context, enabled);
}

bool ili9341_write_command(const ili9341_driver_t *driver, uint8_t command,
                           const uint8_t *data, size_t size)
{
    return ili9341_bus_write_command(&driver->bus, command, data, size);
}

bool ili9341_read_command(const ili9341_driver_t *driver, uint8_t command,
                          uint8_t *buffer, size_t length)
{
    return ili9341_bus_read_command(&driver->bus, command, buffer, length);
}

bool ili9341_bus_test(const ili9341_driver_t *driver)
{
    bool test_success_1 = false;
    bool test_success_2 = false;
    bool test_success_final = false;

    // Сначала прочитайте исходное значение регистра.
    uint8_t init_val;
    bool init_read_success = ili9341_read_command(driver, ILI9341_RDDMADCTL, &init_val, 1);
    if (init_read_success)
    {
        // Для каждого из двух шаблонов запишите байт и сравните его с ответом на 0x0B.
        uint8_t madctl_1 = ILI9341_PORTRAIT_BGR; // портретная ориентация дисплея
        uint8_t madctl_2 = 0xA8;                 // альбомная ориентация дисплея

        bool write_success_1 = ili9341_write_command(driver, ILI9341_MADCTL, &madctl_1, 1);
        if (write_success_1)
        {
            uint8_t read_val_1;
            bool read_success_1 = ili9341_read_command(driver, ILI9341_RDDMADCTL, &read_val_1, 1);
            if (read_success_1 && read_val_1 == madctl_1)
                test_success_1 = true;
        }

        bool write_success_2 = ili9341_write_command(driver, ILI9341_MADCTL, &madctl_2, 1);
        if (write_success_2)
        {
            uint8_t read_val_2;
            bool read_success_2 = ili9341_read_command(driver, ILI9341_RDDMADCTL, &read_val_2, 1);
            if (read_success_2 && read_val_2 == madctl_2)
                test_success_2 = true;
        }

        // После успешного исходного чтения попытайтесь вернуть сохранённое значение даже при ошибке шаблона.
        bool write_success_final = ili9341_write_command(driver, ILI9341_MADCTL, &init_val, 1);
        if (write_success_final)
        {
            // Проверьте восстановление чтением.
            uint8_t read_val_final;
            bool read_success_final = ili9341_read_command(driver, ILI9341_RDDMADCTL, &read_val_final, 1);
            if (read_success_final && read_val_final == init_val)
                test_success_final = true;
        }
    }

    // Возвращайте успех, когда совпали оба шаблона и восстановлен исходный байт.
    return test_success_1 && test_success_2 && test_success_final;
}

/*
    CASET задаёт диапазон столбцов, PASET — диапазон строк.
    Концы обоих диапазонов входят в окно. Для ширины 2 при X = 2 это столбцы 2 и 3.
    Координаты передаются парами байтов в том же порядке. - set_range()
*/
static bool write_area(const ili9341_driver_t *driver,
                       uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                       const uint32_t *pixels, uint32_t color)
{
    // Проверьте границы
    if (width == 0 || height == 0 ||
        (uint32_t)x + width > ILI9341_WIDTH ||
        (uint32_t)y + height > ILI9341_HEIGHT)
        return false;

    // и задайте столбцы и строки.
    const ili9341_bus_t *bus = &driver->bus;
    if (!set_range(driver, ILI9341_CASET, x, x + width - 1) ||
        !set_range(driver, ILI9341_PASET, y, y + height - 1) ||
        !ili9341_bus_begin_write(bus, ILI9341_RAMWR))
        return false;

    // После RAMWR отправьте пиксели порциями до 64 (ILI9341_PIXELS_PER_WRITE), удерживая CS активным.
    uint8_t bytes[2 * ILI9341_PIXELS_PER_WRITE];
    uint32_t remaining = (uint32_t)width * height;
    uint16_t fill = rgb565(color); // Каждый цвет преобразуется в RGB565.
    if (pixels == NULL)
        for (size_t i = 0; i < ILI9341_PIXELS_PER_WRITE; ++i)
            pack_pixel(bytes + 2 * i, fill);

    bool ok = true;
    while (ok && remaining != 0)
    {
        size_t count = remaining < ILI9341_PIXELS_PER_WRITE ? remaining : ILI9341_PIXELS_PER_WRITE;
        if (pixels != NULL)
            for (size_t i = 0; i < count; ++i)
                pack_pixel(bytes + 2 * i, rgb565(*pixels++));
        ok = ili9341_bus_write_data(bus, bytes, 2 * count);
        remaining -= count;
    }

    // При короткой записи (записано не все) функция возвращает false (ok == false) и освобождает шину.
    ili9341_bus_end(bus);
    return ok;
}

bool ili9341_display_write(void *context, uint16_t x, uint16_t y,
                           uint16_t width, uint16_t height, const uint32_t *pixels)
{
    return pixels != NULL && write_area(context, x, y, width, height, pixels, 0);
}

bool ili9341_display_fill(void *context, uint16_t x, uint16_t y,
                          uint16_t width, uint16_t height, uint32_t color)
{
    return write_area(context, x, y, width, height, NULL, color);
}
