#include "traffic_light.h"
#include "main.h"

static uint32_t lamp_pins(Lamp color, uint32_t bit1, uint32_t bit0)
{
    return ((color & 2U) ? bit1 : 0U) | ((color & 1U) ? bit0 : 0U);
}

void traffic_show(Lamp road1, Lamp road2)
{
    const uint32_t mask = TL1_A_Pin | TL1_B_Pin | TL2_A_Pin | TL2_B_Pin;
    uint32_t high = lamp_pins(road1, TL1_B_Pin, TL1_A_Pin)
                  | lamp_pins(road2, TL2_B_Pin, TL2_A_Pin);

    /* All four outputs are on GPIOB. Apply both roads in one register write. */
    GPIOB->BSRR = high | ((mask & ~high) << 16);
}
