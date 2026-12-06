#include "lcd.h"
#include "main.h"

#include <stdbool.h>
#include <string.h>

extern I2C_HandleTypeDef hi2c1;

enum {
    LCD_ENABLE = 0x04,
    LCD_BACKLIGHT = 0x08,
    LCD_REGISTER_DATA = 0x01,
    LCD_TIMEOUT_MS = 100
};

static char last_line[2][LCD_COLUMNS];
static bool line_known[2];

static void encode_byte(uint8_t *out, uint8_t value, uint8_t flags)
{
    uint8_t upper = (value & 0xF0U) | LCD_BACKLIGHT | flags;
    uint8_t lower = ((value & 0x0FU) << 4) | LCD_BACKLIGHT | flags;
    out[0] = upper | LCD_ENABLE;
    out[1] = upper;
    out[2] = lower | LCD_ENABLE;
    out[3] = lower;
}

void lcd_init(void)
{
    static const uint8_t commands[] = {0x33, 0x32, 0x28, 0x01, 0x06, 0x0C, 0x02, 0x80};
    line_known[0] = false;
    line_known[1] = false;

    for (unsigned i = 0; i < sizeof commands; ++i) {
        uint8_t bytes[4];
        encode_byte(bytes, commands[i], 0);
        HAL_I2C_Master_Transmit(&hi2c1, SLAVE_ADDRESS_LCD, bytes, sizeof bytes, LCD_TIMEOUT_MS);
        if (i > 0U && i + 1U < sizeof commands) {
            HAL_Delay(50);
        }
    }
}

void lcd_write_line(unsigned row, const char *text)
{
    if (row >= 2U) {
        return;
    }

    char line[LCD_COLUMNS];
    for (unsigned i = 0; i < LCD_COLUMNS; ++i) {
        line[i] = *text != '\0' ? *text++ : ' ';
    }
    if (line_known[row] && memcmp(line, last_line[row], sizeof line) == 0) {
        return;
    }

    uint8_t bytes[4U * (LCD_COLUMNS + 1U)];
    encode_byte(bytes, row == 0U ? 0x80U : 0xC0U, 0);
    for (unsigned i = 0; i < LCD_COLUMNS; ++i) {
        encode_byte(&bytes[4U * (i + 1U)], (uint8_t)line[i], LCD_REGISTER_DATA);
    }

    line_known[row] = HAL_I2C_Master_Transmit(&hi2c1, SLAVE_ADDRESS_LCD, bytes,
                                               sizeof bytes, LCD_TIMEOUT_MS) == HAL_OK;
    if (line_known[row]) {
        memcpy(last_line[row], line, sizeof line);
    }
}
