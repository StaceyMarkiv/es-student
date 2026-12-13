#include "api/api-commands.h"
#include "bme280-driver.h"
#include "platform/platform.h"
#include "logic.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

static platform_bme_bus_t bus = {.address = 0x76};
static bme280_t sensor = {
    .interface = &bus,
    .read = platform_bme_read,
    .log = platform_bme_log,
    .write = platform_bme_write,
    .time_us = platform_time_us,
};

static uint32_t period_ms = 0;
static uint64_t next_poll_us = 0;
static bool telemetry_needs_init = true;

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F')
    {
        return c - 'A' + 10;
    }
    return -1;
}

// разбор байта
static bool read_byte(const char *text, uint8_t *byte)
{
    if (strlen(text) != 4 || text[0] != '0' || text[1] != 'x')
    {
        return false;
    }

    int high = hex_digit(text[2]);
    int low = hex_digit(text[3]);
    if (high < 0 || low < 0)
    {
        return false;
    }

    *byte = (uint8_t)(high * 16 + low);
    return true;
}

// десятичное число
static bool read_decimal(const char *text, uint32_t max, uint32_t *value)
{
    if (*text == '+' || *text == '-')
        return false;

    char *end;
    errno = 0;
    unsigned long result = strtoul(text, &end, 10);
    if (end == text || *end != '\0' || errno == ERANGE || result > max)
        return false;

    *value = (uint32_t)result;
    return true;
}

// имя статуса
static const char *status_name(bme280_status_t status)
{
    static const char *const names[] = {
        [BME280_OK] = "BME280_OK",
        [BME280_BAD_ARGUMENT] = "BME280_BAD_ARGUMENT",
        [BME280_IO_ERROR] = "BME280_IO_ERROR",
        [BME280_WRONG_DEVICE] = "BME280_WRONG_DEVICE",
        [BME280_TIMEOUT] = "BME280_TIMEOUT",
        [BME280_UNIMPLEMENTED] = "BME280_UNIMPLEMENTED",
        [BME280_NOT_INITIALIZED] = "BME280_NOT_INITIALIZED",
    };
    return names[status];
}

static void bme_init(const command_t *command)
{
    // без аргументов взять адрес из bus.address: после запуска там 0x76,
    // а после команды с явным адресом — последний сохранённый адрес
    uint8_t address;
    bool isCorrect = true;
    if (command->argc == 1)
    {
        address = bus.address;
    }
    else if (command->argc == 2)
    {
        // при одном аргументе разобрать его через read_byte() и проверить, что это 0x76 или 0x77
        bool isParsed = read_byte(command->argv[0], &address);
        isCorrect = isParsed && (address == 0x76 || address == 0x77);
    }
    else
    {
        isCorrect = false;
    }

    bme280_status_t status;
    if (isCorrect)
    {
        // сохранить адрес в bus.address
        bus.address = address;
        // вызвать bme280_init() и напечатать имя статуса
        status = bme280_init(&sensor);
        telemetry_needs_init = status != BME280_OK;
    }
    else
    {
        // если аргументов больше одного, разбор не удался или указан другой адрес,
        // напечатать BME280_BAD_ARGUMENT и выйти
        status = BME280_BAD_ARGUMENT;
    }

    puts(status_name(status));
    return;
}

static void bme_id(const command_t *command)
{
    // без аргументов напечатать статус bme280_check_id(), иначе BME280_BAD_ARGUMENT
    bme280_status_t status;
    if (command->argc == 1)
        status = bme280_check_id(&sensor);
    else
        status = BME280_BAD_ARGUMENT;

    puts(status_name(status));
    return;
}

static void read_regs(const command_t *command)
{
    uint8_t reg;
    uint32_t length;
    bool isCorrect = true;
    if (command->argc == 3)
    {
        // разобрать номер регистра через read_byte()
        bool isParsedReg = read_byte(command->argv[0], &reg);

        if (isParsedReg)
        {
            // разобрать число байтов length через read_decimal()
            // с пределом 256 - reg, нулевое число байтов не принимать
            uint32_t maxLength = 256 - reg;
            bool isParsedLength = read_decimal(command->argv[1], maxLength, &length);

            isCorrect = isParsedLength && length != 0;
        }
        else
        {
            isCorrect = false;
        }
    }
    else
    {
        isCorrect = false;
    }

    if (isCorrect)
    {
        uint8_t buffer[256];

        // вызвать bme280_read_reg(&sensor, reg, buffer, length) и напечатать имя статуса без перевода строки
        bme280_status_t status = bme280_read_reg(&sensor, reg, buffer, length);
        printf("%s", status_name(status));

        // при BME280_OK напечатать каждый байт через " 0x%02X"
        if (status == BME280_OK)
        {
            for (uint32_t i = 0; i < length; i++)
            {
                printf(" 0x%02X", buffer[i]);
            }
        }
        puts("");
    }
    else
    {
        puts(status_name(BME280_BAD_ARGUMENT));
        return;
    }
}

static void write_reg(const command_t *command)
{
    uint8_t reg;
    uint8_t value;
    bool isCorrect = true;
    if (command->argc == 3)
    {
        // разобрать номер регистра и значение через read_byte()
        bool isParsedReg = read_byte(command->argv[0], &reg);
        bool isParsedVal = read_byte(command->argv[1], &value);

        isCorrect = isParsedReg && isParsedVal;
    }
    else
    {
        isCorrect = false;
    }

    if (isCorrect)
    {
        bme280_status_t status = bme280_write_reg(&sensor, reg, value);
        puts(status_name(status));
    }
    else
    {
        puts(status_name(BME280_BAD_ARGUMENT));
        return;
    }
}

static void bme_raw(const command_t *command)
{
    bme280_raw_t raw;

    // без аргументов вызвать bme280_measure_raw(), иначе BME280_BAD_ARGUMENT
    if (command->argc == 1)
    {
        bme280_status_t status = bme280_measure_raw(&sensor, &raw);

        // напечатать имя статуса
        printf("%s", status_name(status));

        // при BME280_OK три отсчёта через пробел в порядке температура, давление, влажность
        if (status == BME280_OK)
        {
            printf(" %" PRIu32, raw.temperature);
            printf(" %" PRIu32, raw.pressure);
            printf(" %" PRIu16, raw.humidity);
        }
        puts("");
    }
    else
    {
        puts(status_name(BME280_BAD_ARGUMENT));
        return;
    }
}

static void print_sample(bme280_status_t status, const bme280_sample_t *sample)
{
    printf("%s", status_name(status));
    if (status == BME280_OK)
    {
        int32_t t = sample->temperature_centi_c;
        uint32_t magnitude = (uint32_t)(t < 0 ? -(int64_t)t : t);
        uint32_t h = sample->humidity_milli_pct;

        printf(" %s%" PRIu32 ".%02" PRIu32 " °C, %" PRIu32
               " Pa, %" PRIu32 ".%03" PRIu32 " %%RH",
               t < 0 ? "-" : "", magnitude / 100, magnitude % 100,
               sample->pressure_pa, h / 1000, h % 1000);
    }

    puts("");
}

static void measure(const command_t *command)
{
    bme280_sample_t sample;

    // без аргументов вызвать bme280_measure(), иначе BME280_BAD_ARGUMENT
    if (command->argc == 1)
    {
        bme280_status_t status = bme280_measure(&sensor, &sample);

        // напечатать результат через print_sample()
        print_sample(status, &sample);
    }
    else
    {
        puts(status_name(BME280_BAD_ARGUMENT));
        return;
    }
}

static void bme_tm(const command_t *command)
{
    uint32_t requested;
    bool isCorrect = true;

    // разобрать один аргумент через read_decimal() с пределом UINT32_MAX
    if (command->argc == 2)
        isCorrect = read_decimal(command->argv[0], UINT32_MAX, &requested);
    else
        isCorrect = false;

    // при ошибке напечатать BME280_BAD_ARGUMENT и оставить прежний период
    if (!isCorrect)
    {
        puts("BME280_BAD_ARGUMENT");
        return;
    }

    period_ms = requested;
    next_poll_us = platform_time_us(NULL) + (uint64_t)period_ms * 1000;
    puts("BME280_OK");
}

void logic_handle(void)
{
    // при нулевом периоде вернуться
    if (period_ms == 0 || next_poll_us == 0)
        return;

    uint64_t now = platform_time_us(NULL);

    // если срок next_poll_us не наступил, вернуться
    if (now < next_poll_us)
        return;

    next_poll_us = now + (uint64_t)period_ms * 1000;

    // опросить датчик, как в шаге 3
    bme280_status_t status = BME280_OK;
    if (telemetry_needs_init)
        status = bme280_init(&sensor);

    bme280_sample_t sample;
    if (status == BME280_OK)
        status = bme280_measure(&sensor, &sample);

    telemetry_needs_init = status != BME280_OK;
    printf("TM ");
    print_sample(status, &sample);
}

const api_command_t api_commands[] = {
    {"bme_init", "[address]", bme_init},
    {"bme_id", "check chip ID", bme_id},
    {"read_regs", "<register> <count>", read_regs},
    {"write_reg", "<register> <value>", write_reg},
    {"bme_raw", "raw T, P and H", bme_raw},
    {"measure", "T, P and H", measure},
    {"bme_tm", "<period_ms>", bme_tm},
};

const uint32_t api_command_count = sizeof(api_commands) / sizeof(api_commands[0]);
