#ifndef BUTTON_H
#define BUTTON_H

#include <stdint.h>

enum {
    BTN_MODE = 1U << 0,
    BTN_INC  = 1U << 1,
    BTN_DEC  = 1U << 2,
    BTN_SET  = 1U << 3
};

typedef struct {
    uint8_t pressed;
    uint8_t repeated;
    uint8_t down;
} ButtonEvents;

void button_init(void);
void button_reading(void);
ButtonEvents button_take_events(void);

#endif
