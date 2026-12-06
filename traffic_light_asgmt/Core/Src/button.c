#include "button.h"
#include "main.h"
#include "scheduler.h"

enum { DEBOUNCE_SAMPLES = 3 };

typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
    GPIO_PinState idle;
    uint8_t samples;
} Button;

static Button buttons[] = {
    {.port = BTN_1_GPIO_Port, .pin = BTN_1_Pin},
    {.port = BTN_2_GPIO_Port, .pin = BTN_2_Pin},
    {.port = BTN_3_GPIO_Port, .pin = BTN_3_Pin},
    {.port = BTN_4_GPIO_Port, .pin = BTN_4_Pin},
};

static ButtonEvents events;

void button_init(void)
{
    events = (ButtonEvents){0};
    for (unsigned i = 0; i < sizeof buttons / sizeof buttons[0]; ++i) {
        Button *button = &buttons[i];
        button->idle = HAL_GPIO_ReadPin(button->port, button->pin);
        button->samples = 0;
    }
}

void button_reading(void)
{
    for (unsigned i = 0; i < sizeof buttons / sizeof buttons[0]; ++i) {
        Button *button = &buttons[i];
        uint8_t mask = (uint8_t)(1U << i);

        if (HAL_GPIO_ReadPin(button->port, button->pin) == button->idle) {
            button->samples = 0;
            events.down &= (uint8_t)~mask;
        } else if (button->samples < DEBOUNCE_SAMPLES) {
            if (++button->samples == DEBOUNCE_SAMPLES) {
                events.down |= mask;
                events.pressed |= mask;
            }
        }
    }
}

ButtonEvents button_take_events(void)
{
    ButtonEvents result = events;
    events.pressed = 0;
    return result;
}
