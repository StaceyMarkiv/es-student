#include "edge-task.h"
#include "systime/systime.h"
#include <string.h>

// пороги
#define EMPTY_V 0.05f
#define RISE_V 2.0f
#define FULL_V 3.2f
#define FALL_V 1.3f
#define TIMEOUT_US 2000000

typedef enum
{
    IDLE,
    DISCHARGE,
    RISE,
    CHARGE,
    FALL,
} edge_state_t;

static edge_state_t edge_state;           // состояние
static platform_line_mode_t line_mode;    // режим линии
static edge_task_callback_t on_done_func; // функция результата
static uint64_t phase_start;              // начало фазы
static uint32_t front_rise_us;            // время фронта вверх

// уровень на линии через platform_line_set(), начало фазы — сейчас, новое состояние
static void enter(bool high, edge_state_t new_state)
{
    platform_line_set(line_mode, high);
    phase_start = systime_us();
    edge_state = new_state;
}

// состояние IDLE, затем вызов функции результата
static void finish(bool ok, uint32_t front_fall_us)
{
    edge_state = IDLE;
    if (on_done_func != NULL)
    {
        on_done_func(line_mode, ok, front_rise_us, front_fall_us);
    }
}

bool edge_task_start(platform_line_mode_t mode, edge_task_callback_t on_done)
{
    // замер уже идёт — false
    if (edge_state != IDLE)
        return false;

    // запомнить режим и функцию
    line_mode = mode;
    on_done_func = on_done;
    // front_rise_us = 0;
    // phase_start = 0;

    // ноль на линии, состояние DISCHARGE
    enter(false, DISCHARGE);

    return true;
}

// в IDLE ничего; иначе прошедшее время фазы и напряжение узла, переходы по таблице, фаза дольше TIMEOUT_US — finish(false, 0)
void edge_task_handle(void)
{
    if (edge_state == IDLE)
    {
        return;
    }
    else
    {
        // читаем часы
        uint64_t now_us = systime_us();
        if (now_us - phase_start > TIMEOUT_US)
        {
            finish(false, 0);
            return;
        }

        float voltage = platform_voltage_read();

        // переходы по таблице
        switch (edge_state)
        {
        case DISCHARGE:
            if (voltage < EMPTY_V)
            {
                enter(true, RISE);
            }
            break;
        case RISE:
            if (voltage > RISE_V)
            {
                front_rise_us = now_us - phase_start;
                edge_state = CHARGE;
            }
            break;
        case CHARGE:
            if (voltage > FULL_V)
            {
                enter(false, FALL);
            }
            break;
        case FALL:
            if (voltage < FALL_V)
            {
                finish(true, now_us - phase_start);
            }
            break;
        case IDLE:
        default:
            break;
        }
    }
}
