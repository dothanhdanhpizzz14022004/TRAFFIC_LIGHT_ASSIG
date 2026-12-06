#ifndef DHT20_H
#define DHT20_H

#include <stdbool.h>
#include <stdint.h>

#define DHT20_I2C_ADDR (0x38U << 1)

typedef struct {
    int16_t temperature_x10;
    uint16_t humidity_x10;
    bool valid;
} Dht20Reading;

void dht20_init(void);
void dht20_read(void);
Dht20Reading dht20_latest(void);

#endif
