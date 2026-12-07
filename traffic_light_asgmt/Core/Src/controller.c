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
static const char *const tuning_labels[TIME_FIELDS] = {"RED", "YELLOW", "GREEN"};
static const char *const lamp_names[] = {"OFF", "GRN", "YEL", "RED"};
static const char lamp_letters[] = "-GYR";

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
    bool sensor_page;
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
    controller.sensor_page = false;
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

static void run_auto(ButtonEvents buttons, uint32_t now)
{
    if (buttons.pressed & BTN_SET) {
        controller.sensor_page = !controller.sensor_page;
    }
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
    case AUTO:   run_auto(buttons, now); break;
    case MANUAL: run_manual(buttons, now); break;
    case TUNING: run_tuning(buttons, now); break;
    }
}

static void display_auto(const SignalPhase *phase, char *top, char *bottom, size_t size)
{
    Dht20Reading sensor = dht20_latest();
    int temperature = sensor.temperature_x10;
    const char *sign = temperature < 0 ? "-" : "";
    unsigned magnitude = (unsigned)(temperature < 0 ? -temperature : temperature);
    unsigned humidity = sensor.humidity_x10;

    if (controller.sensor_page) {
        if (sensor.valid) {
            snprintf(top, size, "TEMP: %s%02u.%u C", sign, magnitude / 10U, magnitude % 10U);
            snprintf(bottom, size, "HUMI: %02u.%u %%RH", humidity / 10U, humidity % 10U);
        } else {
            snprintf(top, size, "DHT20 SENSOR");
            snprintf(bottom, size, "READING...");
        }
        return;
    }

    if (sensor.valid) {
        snprintf(top, size, "AUTO %s%02u.%uC %02u%%", sign, magnitude / 10U,
                 magnitude % 10U, humidity / 10U);
    } else {
        snprintf(top, size, "AUTO --.-C --%%");
    }

    uint32_t elapsed_s = (SCH_Now() - controller.phase_started) / TICKS_PER_SECOND;
    unsigned duration = controller.seconds[phase->duration];
    unsigned remaining = elapsed_s < duration ? duration - (unsigned)elapsed_s : 1U;
    unsigned red_remaining = remaining;
    if (phase->duration == GREEN_TIME) {
        red_remaining += controller.seconds[YELLOW_TIME];
    }
    unsigned road1 = phase->road1 == LAMP_RED ? red_remaining : remaining;
    unsigned road2 = phase->road2 == LAMP_RED ? red_remaining : remaining;
    snprintf(bottom, size, "L1:%c%02u   L2:%c%02u", lamp_letters[phase->road1], road1,
             lamp_letters[phase->road2], road2);
}

void controller_display(void)
{
    const SignalPhase *phase = &phases[controller.phase];
    char top[LCD_COLUMNS + 1U];
    char bottom[LCD_COLUMNS + 1U];

    switch (controller.mode) {
    case AUTO:
        display_auto(phase, top, bottom, sizeof top);
        break;
    case MANUAL:
        snprintf(top, sizeof top, "%s", controller.manual_wait ? "MANUAL SAFE..." : "MODE: MANUAL");
        snprintf(bottom, sizeof bottom, "L1:%s   L2:%s", lamp_names[phase->road1],
                 lamp_names[phase->road2]);
        break;
    case TUNING:
        if (controller.error != NULL) {
            snprintf(top, sizeof top, "CONFIG ERR");
            snprintf(bottom, sizeof bottom, "%s", controller.error);
        } else {
            snprintf(top, sizeof top, "CONFIG %s", tuning_labels[controller.field]);
            snprintf(bottom, sizeof bottom, "TIME = %02us", (unsigned)controller.draft[controller.field]);
        }
        break;
    default:
        return;
    }

    lcd_write_line(0U, top);
    lcd_write_line(1U, bottom);
}
