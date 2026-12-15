#include "pico/stdlib.h"
#include "hardware/spi.h"

#define ST7789_WIDTH 240
#define ST7789_HEIGHT 320

#define SPI_PORT spi0
#define PIN_SCK 18
#define PIN_MOSI 19
#define PIN_CS 20
#define PIN_DC 21
#define PIN_RST 22
#define SPI_FREQ 12500000u // безопасный старт; потом можно поднять до 40 МГц

static inline void cs_select(void) { gpio_put(PIN_CS, 0); }
static inline void cs_deselect(void) { gpio_put(PIN_CS, 1); }

// Команда: DC = 0
static void st7789_write_cmd(uint8_t cmd)
{
    gpio_put(PIN_DC, 0);
    cs_select();
    spi_write_blocking(SPI_PORT, &cmd, 1);
    cs_deselect();
}

// Данные: DC = 1
static void st7789_write_data(const uint8_t *data, size_t len)
{
    gpio_put(PIN_DC, 1);
    cs_select();
    spi_write_blocking(SPI_PORT, data, len);
    cs_deselect();
}

static void st7789_write_cmd_data(uint8_t cmd, const uint8_t *data, size_t len)
{
    st7789_write_cmd(cmd);
    if (len)
        st7789_write_data(data, len);
}

// Задать окно записи в видеопамять
static void st7789_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint8_t buf[4];
    buf[0] = x0 >> 8;
    buf[1] = x0 & 0xFF;
    buf[2] = x1 >> 8;
    buf[3] = x1 & 0xFF;
    st7789_write_cmd_data(0x2A, buf, 4); // CASET
    buf[0] = y0 >> 8;
    buf[1] = y0 & 0xFF;
    buf[2] = y1 >> 8;
    buf[3] = y1 & 0xFF;
    st7789_write_cmd_data(0x2B, buf, 4); // RASET
    st7789_write_cmd(0x2C);              // RAMWR — дальше идут пиксели
}

// Залить экран цветом RGB565
void st7789_fill(uint16_t color)
{
    uint8_t line[ST7789_WIDTH * 2];
    for (int i = 0; i < ST7789_WIDTH; i++)
    {
        line[2 * i] = color >> 8;
        line[2 * i + 1] = color & 0xFF;
    }
    st7789_set_window(0, 0, ST7789_WIDTH - 1, ST7789_HEIGHT - 1);
    gpio_put(PIN_DC, 1);
    cs_select();
    for (int y = 0; y < ST7789_HEIGHT; y++)
    {
        spi_write_blocking(SPI_PORT, line, sizeof line);
    }
    cs_deselect();
}

void st7789_init(void)
{
    // GPIO и SPI
    spi_init(SPI_PORT, SPI_FREQ);
    gpio_set_function(PIN_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_MOSI, GPIO_FUNC_SPI);

    gpio_init(PIN_CS);
    gpio_set_dir(PIN_CS, GPIO_OUT);
    gpio_put(PIN_CS, 1);
    gpio_init(PIN_DC);
    gpio_set_dir(PIN_DC, GPIO_OUT);
    gpio_init(PIN_RST);
    gpio_set_dir(PIN_RST, GPIO_OUT);

    // Аппаратный сброс
    gpio_put(PIN_RST, 1);
    sleep_ms(50);
    gpio_put(PIN_RST, 0);
    sleep_ms(20);
    gpio_put(PIN_RST, 1);
    sleep_ms(150);

    // Программная инициализация
    st7789_write_cmd_data(0x01, NULL, 0);
    sleep_ms(150); // SWRESET
    st7789_write_cmd_data(0x11, NULL, 0);
    sleep_ms(120); // SLPOUT — выход из сна

    uint8_t colmod = 0x55; // 16 бит/пиксель, RGB565
    st7789_write_cmd_data(0x3A, &colmod, 1);

    uint8_t madctl = 0x00; // ориентация: 0x00/0x60/0xC0/0xA0
    st7789_write_cmd_data(0x36, &madctl, 1);

    st7789_write_cmd_data(0x20, NULL, 0); // INVOFF; если цвета инвертированы — заменить на 0x21 (INVON)
    st7789_write_cmd_data(0x13, NULL, 0); // NORON — обычный режим
    st7789_write_cmd_data(0x29, NULL, 0); // DISPON — включить дисплей
    sleep_ms(50);
}

int main(void)
{
    st7789_init();
    st7789_fill(0xF800); // красный
    sleep_ms(1000);
    st7789_fill(0x07E0); // зелёный
    sleep_ms(1000);
    st7789_fill(0x001F); // синий
    while (true)
        tight_loop_contents();
}
