#include "peripherals/gpio_out.h"
#include "config/station_config.h"
#include "main.h"

static bool state[2];

void GpioOut_Set(unsigned channel, bool on)
{
    state[channel - 1] = on;
    if (channel == 1) {
        /* PC13 sinks current to illuminate the on-board LED. */
        HAL_GPIO_WritePin(STATION_LED1_PORT, STATION_LED1_PIN, on ? GPIO_PIN_RESET : GPIO_PIN_SET);
    } else {
        HAL_GPIO_WritePin(STATION_LED2_PORT, STATION_LED2_PIN, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
}

bool GpioOut_Get(unsigned channel)
{
    return state[channel - 1];
}

void GpioOut_Init(void)
{
    GpioOut_Set(1, false);
    GpioOut_Set(2, false);
}
