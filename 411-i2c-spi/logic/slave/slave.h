#pragma once

#include <stdint.h>

enum
{
    SLAVE_ADDR = 0x42,
    SLAVE_REG_CMD = 0x00,
    SLAVE_REG_STATE = 0x01
};

void slave_init(void);
void slave_poll(void);
