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
    BLINK_TICKS = TICKS_PER_SECOND / 2U,
    COMBO_TICKS = TICKS_PER_SECOND / 2U,
    MIN_SECONDS = 1,
    MAX_SECONDS = 99
};

typedef enum { AUTO, MANUAL, TUNING } Mode;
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

static const Lamp tuning_lamps[TIME_FIELDS] = {LAMP_RED, LAMP_YELLOW, LAMP_GREEN};

static struct {
    uint8_t seconds[TIME_FIELDS];
    uint8_t draft[TIME_FIELDS];
    Mode mode;
    Phase phase;
    Field field;
    uint32_t phase_started;
    uint32_t tuning_started;
    uint32_t combo_started;
    const char *error;
    bool manual_wait;
    bool combo_active;
    bool combo_done;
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

static void start_tuning(uint32_t now)
{
    for (unsigned i = 0; i < TIME_FIELDS; ++i) {
        controller.draft[i] = controller.seconds[i];
    }
    controller.mode = TUNING;
    controller.field = RED_TIME;
    controller.error = NULL;
    controller.tuning_started = now;
    controller.combo_active = false;
    controller.combo_done = false;
    traffic_show(LAMP_OFF, LAMP_OFF);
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

static void edit_duration(ButtonEvents buttons, uint32_t now)
{
    const uint8_t pair = BTN_INC | BTN_DEC;
    uint8_t down = buttons.down & pair;
    uint8_t *value = &controller.draft[controller.field];

    if (down == 0U) {
        controller.combo_done = false;
    }
    if (controller.combo_done) {
        return;
    }
    if (down == pair) {
        if (!controller.combo_active) {
            controller.combo_started = now;
            controller.combo_active = true;
        } else if (now - controller.combo_started >= COMBO_TICKS) {
            *value = MIN_SECONDS;
            controller.combo_done = true;
        }
        return;
    }

    controller.combo_active = false;
    uint8_t step = buttons.pressed | buttons.repeated;
    if (step & BTN_INC) {
        *value = (*value == MAX_SECONDS) ? MIN_SECONDS : *value + 1U;
    } else if (step & BTN_DEC) {
        *value = (*value == MIN_SECONDS) ? MAX_SECONDS : *value - 1U;
    }
}

static const char *duration_error(void)
{
    unsigned red = controller.draft[RED_TIME];
    unsigned yellow = controller.draft[YELLOW_TIME];
    unsigned green = controller.draft[GREEN_TIME];
    if (red <= yellow) {
        return "RED <= YELLOW";
    }
    if (red <= green) {
        return "RED <= GREEN";
    }
    return red == yellow + green ? NULL : "R != Y + G";
}

static void run_tuning(ButtonEvents buttons, uint32_t now)
{
    if (controller.error != NULL) {
        if (buttons.pressed & BTN_SET) {
            start_tuning(now);
        }
    } else {
        edit_duration(buttons, now);
        if (buttons.pressed & BTN_SET) {
            if (controller.field < GREEN_TIME) {
                ++controller.field;
            } else {
                controller.error = duration_error();
                if (controller.error == NULL) {
                    for (unsigned i = 0; i < TIME_FIELDS; ++i) {
                        controller.seconds[i] = controller.draft[i];
                    }
                    start_auto(now);
                    return;
                }
            }
        }
    }

    Lamp color = LAMP_OFF;
    if (((now - controller.tuning_started) / BLINK_TICKS) & 1U) {
        color = controller.error != NULL ? LAMP_RED : tuning_lamps[controller.field];
    }
    traffic_show(color, color);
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
            start_tuning(now);
            break;
        case TUNING:
            start_auto(now);
            break;
        }
        return;
    }

    switch (controller.mode) {
    case AUTO:   run_auto(now); break;
    case MANUAL: run_manual(buttons, now); break;
    case TUNING: run_tuning(buttons, now); break;
    }
}
