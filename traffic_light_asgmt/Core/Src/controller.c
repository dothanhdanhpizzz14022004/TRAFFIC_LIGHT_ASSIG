#include "controller.h"
#include "button.h"
#include "dht20.h"
#include "lcd.h"
#include "scheduler.h"
#include "traffic_light.h"

#include <stdbool.h>
#include <stdio.h>

enum {
    TICKS_PER_SECOND = 1000U / SCH_TICK_MS,
    SAFE_TICKS = 2U * TICKS_PER_SECOND,
};

typedef enum { AUTO, MANUAL } Mode;
typedef enum { RED_TIME, YELLOW_TIME, GREEN_TIME, TIME_FIELDS } Field;
typedef enum { ROAD1_GREEN, ROAD1_YELLOW, ROAD2_GREEN, ROAD2_YELLOW, PHASE_COUNT } Phase;

typedef struct {
    Lamp road1;
    Lamp road2;
    Field duration;
} SignalPhase;

static const SignalPhase phases[PHASE_COUNT] = {
    [ROAD1_GREEN]  = {LAMP_GREEN,  LAMP_RED,    GREEN_TIME},
    [ROAD1_YELLOW] = {LAMP_YELLOW, LAMP_RED,    YELLOW_TIME},
    [ROAD2_GREEN]  = {LAMP_RED,    LAMP_GREEN,  GREEN_TIME},
    [ROAD2_YELLOW] = {LAMP_RED,    LAMP_YELLOW, YELLOW_TIME},
};


static struct {
    uint8_t seconds[TIME_FIELDS];
    Mode mode;
    Phase phase;
    uint32_t phase_started;
    bool manual_wait;
} controller = {.seconds = {8, 3, 5}};

static void show_phase(Phase phase, uint32_t now)
{
    controller.phase = phase;
    controller.phase_started = now;
    traffic_show(phases[phase].road1, phases[phase].road2);
}

static Phase next_phase(Phase phase)
{
    return (phase + 1U) % PHASE_COUNT;
}

static void start_auto(uint32_t now)
{
    controller.mode = AUTO;
    show_phase(ROAD1_GREEN, now);
}

void controller_start(void)
{
    (void)button_take_events();
    start_auto(SCH_Now());
}

static void run_auto(uint32_t now)
{
    uint32_t duration = controller.seconds[phases[controller.phase].duration] * TICKS_PER_SECOND;
    if (now - controller.phase_started >= duration) {
        show_phase(next_phase(controller.phase), now);
    }
}

static void run_manual(ButtonEvents buttons, uint32_t now)
{
    if (controller.manual_wait) {
        if (now - controller.phase_started >= SAFE_TICKS) {
            controller.manual_wait = false;
            show_phase(ROAD1_GREEN, now);
        }
        return;
    }

    if (buttons.pressed & BTN_INC) {
        show_phase(next_phase(controller.phase), now);
    } else if (controller.phase == ROAD2_YELLOW && (buttons.pressed & BTN_SET)) {
        show_phase(ROAD1_GREEN, now);
    } else if (buttons.pressed & BTN_DEC) {
        show_phase((controller.phase + PHASE_COUNT - 1U) % PHASE_COUNT, now);
    } else if (buttons.pressed & BTN_SET) {
        if (controller.phase == ROAD2_GREEN) {
            controller.manual_wait = true;
            show_phase(ROAD2_YELLOW, now);
        } else if (controller.phase != ROAD1_GREEN) {
            show_phase(ROAD1_GREEN, now);
        }
    }
}

void controller_update(void)
{
    ButtonEvents buttons = button_take_events();
    uint32_t now = SCH_Now();

    if (buttons.pressed & BTN_MODE) {
        switch (controller.mode) {
        case AUTO:
            controller.mode = MANUAL;
            controller.manual_wait = false;
            break;
        case MANUAL:
            start_auto(now);
            break;
        }
        return;
    }

    switch (controller.mode) {
    case AUTO:   run_auto(now); break;
    case MANUAL: run_manual(buttons, now); break;
    }
}
