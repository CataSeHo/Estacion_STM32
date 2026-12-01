#ifndef PERIPHERALS_GPIO_OUT_H
#define PERIPHERALS_GPIO_OUT_H

#include <stdbool.h>

/* The protocol uses channels 1 and 2. */
void GpioOut_Init(void);
void GpioOut_Set(unsigned channel, bool on);
bool GpioOut_Get(unsigned channel);

#endif
