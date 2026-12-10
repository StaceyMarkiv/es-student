#pragma once

#include <stdbool.h>
#include <stdint.h> 

void platform_master_init(void);

// чтение и запись регистра по i2c
bool platform_i2c_read(uint8_t address, uint8_t reg, uint8_t *value);
bool platform_i2c_write(uint8_t address, uint8_t reg, uint8_t value);
