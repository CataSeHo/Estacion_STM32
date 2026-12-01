#include "peripherals/pwm_out.h"
#include "config/station_config.h"
#include "main.h"

extern TIM_HandleTypeDef htim2;

void PwmOut_Init(void)
{
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, 0);
    if (HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2) != HAL_OK) Error_Handler();
}

void PwmOut_Set(unsigned hz, unsigned duty)
{
    uint32_t ticks = (STATION_TIMER_HZ + hz / 2u) / hz;
    CLEAR_BIT(htim2.Instance->CR1, TIM_CR1_CEN);
    __HAL_TIM_SET_AUTORELOAD(&htim2, ticks - 1u);
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, (ticks * duty + 50u) / 100u);
    htim2.Instance->EGR = TIM_EGR_UG;
    SET_BIT(htim2.Instance->CR1, TIM_CR1_CEN);
}

