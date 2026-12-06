#ifndef LCD_H
#define LCD_H

#define SLAVE_ADDRESS_LCD (0x21U << 1)
#define LCD_COLUMNS 16U

void lcd_init(void);
void lcd_write_line(unsigned row, const char *text);

#endif
