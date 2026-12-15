#include "ili9341/ili9341-driver.h"

#define ILI9341_RDDMADCTL 0x0B
#define ILI9341_MADCTL 0x36
#define ILI9341_RDID4 0xD3
#define ILI9341_READ_INDEX 0xD9
#define ILI9341_ID_FIRST_INDEX 0x12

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

    (void)display_mif;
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
    ili9341_reset(driver);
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
        uint8_t madctl_1 = 0x48;
        uint8_t madctl_2 = 0xA8;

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
