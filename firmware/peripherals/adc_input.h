#ifndef PERIPHERALS_ADC_INPUT_H
#define PERIPHERALS_ADC_INPUT_H

#include <stdbool.h>
#include <stdint.h>

void AdcInput_Init(void);
bool AdcInput_Rearm(void);
void AdcInput_SetRate(uint32_t rate);
void AdcInput_StopTimer(void);

/* Implemented by the acquisition module and called in the ADC IRQ. */
void AdcAcq_OnSample(uint16_t sample);
void AdcAcq_OnFault(void);

#endif
