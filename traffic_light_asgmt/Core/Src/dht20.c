#include "dht20.h"
#include "main.h"

extern I2C_HandleTypeDef hi2c1;

static Dht20Reading latest;
static bool awaiting_sample;

static uint8_t dht20_crc8(const uint8_t *data, uint8_t len) {
    uint8_t crc = 0xFFU;
    for (uint8_t i = 0U; i < len; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0U; bit < 8U; bit++) {
            if (crc & 0x80U) {
                crc = (uint8_t)((crc << 1) ^ 0x31U);
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

static void dht20_reset_reg(uint8_t reg) {
    uint8_t tx[3] = { reg, 0x00U, 0x00U };
    uint8_t rx[3] = { 0U, 0U, 0U };

    if (HAL_I2C_Master_Transmit(&hi2c1, DHT20_I2C_ADDR, tx, 3U, 50U) != HAL_OK) {
        return;
    }
    HAL_Delay(5);
    if (HAL_I2C_Master_Receive(&hi2c1, DHT20_I2C_ADDR, rx, 3U, 50U) != HAL_OK) {
        return;
    }
    HAL_Delay(10);

    tx[0] = (uint8_t)(0xB0U | reg);
    tx[1] = rx[1];
    tx[2] = rx[2];
    HAL_I2C_Master_Transmit(&hi2c1, DHT20_I2C_ADDR, tx, 3U, 50U);
}

void dht20_init(void) {
    /* Startup calibration check runs once before scheduler loop */
    HAL_Delay(100);

    uint8_t cmd    = 0x71U;
    uint8_t status = 0U;
    if (HAL_I2C_Master_Transmit(&hi2c1, DHT20_I2C_ADDR, &cmd, 1U, 50U) == HAL_OK &&
        HAL_I2C_Master_Receive(&hi2c1, DHT20_I2C_ADDR, &status, 1U, 50U) == HAL_OK) {
        if ((status & 0x18U) != 0x18U) {
            dht20_reset_reg(0x1BU);
            dht20_reset_reg(0x1CU);
            dht20_reset_reg(0x1EU);
        }
    }

    latest = (Dht20Reading){0};
    awaiting_sample = false;
}

void dht20_read(void)
{
    if (!awaiting_sample) {
        uint8_t command[] = {0xACU, 0x33U, 0x00U};
        awaiting_sample = HAL_I2C_Master_Transmit(&hi2c1, DHT20_I2C_ADDR, command,
                                                  sizeof command, 20U) == HAL_OK;
        latest.valid = latest.valid && awaiting_sample;
        return;
    }

    uint8_t frame[7];
    awaiting_sample = false;
    if (HAL_I2C_Master_Receive(&hi2c1, DHT20_I2C_ADDR, frame, sizeof frame, 20U) != HAL_OK) {
        latest.valid = false;
        return;
    }
    if (frame[0] & 0x80U) {
        return;
    }

    if (dht20_crc8(frame, 6U) != frame[6]) {
        latest.valid = false;
        return;
    }

    uint32_t humidity = ((uint32_t)frame[1] << 12)
                      | ((uint32_t)frame[2] << 4) | (frame[3] >> 4);
    uint32_t temperature = ((uint32_t)(frame[3] & 0x0FU) << 16)
                         | ((uint32_t)frame[4] << 8) | frame[5];
    /* 20-bit samples multiplied by 2000 still fit in uint32_t. */
    latest = (Dht20Reading){
        .humidity_x10 = (uint16_t)((humidity * 1000U) >> 20),
        .temperature_x10 = (int16_t)((int32_t)((temperature * 2000U) >> 20) - 500),
        .valid = true
    };
}

Dht20Reading dht20_latest(void)
{
    return latest;
}
