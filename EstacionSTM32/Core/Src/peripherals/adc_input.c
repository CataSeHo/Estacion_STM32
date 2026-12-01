#include "peripherals/adc_input.h"
#include "config/station_config.h"
#include "main.h"

extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim3;

void AdcInput_Init(void)
{
    if (HAL_ADC_Start_IT(&hadc1) != HAL_OK) Error_Handler();
    AdcInput_SetRate(STATION_ADC_IDLE_HZ);
}

void AdcInput_StopTimer(void)
{
    CLEAR_BIT(htim3.Instance->CR1, TIM_CR1_CEN);
}

void AdcInput_SetRate(uint32_t rate)
{
    AdcInput_StopTimer();
    __HAL_TIM_SET_AUTORELOAD(&htim3, STATION_ADC_COUNTER_HZ / rate - 1u);
    __HAL_TIM_SET_COUNTER(&htim3, 0);
    SET_BIT(htim3.Instance->CR1, TIM_CR1_CEN);
}

bool AdcInput_Rearm(void)
{
    AdcInput_StopTimer();
    return HAL_ADC_Stop_IT(&hadc1) == HAL_OK && HAL_ADC_Start_IT(&hadc1) == HAL_OK;
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *adc)
{
    if (adc == &hadc1) AdcAcq_OnSample((uint16_t)HAL_ADC_GetValue(adc));
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *adc)
{
    if (adc == &hadc1) AdcAcq_OnFault();
}
