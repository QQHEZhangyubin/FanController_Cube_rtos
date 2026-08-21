#include "stm32f1xx_hal.h"

TIM_HandleTypeDef htim4;

#define HAL_TIMEBASE_TIM4_PRIORITY 14U

HAL_StatusTypeDef HAL_InitTick(uint32_t TickPriority)
{
  RCC_ClkInitTypeDef clock_config;
  uint32_t flash_latency;
  uint32_t timer_clock;
  uint32_t prescaler;

  (void)TickPriority;
  if (HAL_TIMEBASE_TIM4_PRIORITY >= (1UL << __NVIC_PRIO_BITS))
  {
    return HAL_ERROR;
  }

  __HAL_RCC_TIM4_CLK_ENABLE();
  if (htim4.State != HAL_TIM_STATE_RESET)
  {
    (void)HAL_TIM_Base_Stop_IT(&htim4);
    (void)HAL_TIM_Base_DeInit(&htim4);
  }

  HAL_RCC_GetClockConfig(&clock_config, &flash_latency);
  timer_clock = HAL_RCC_GetPCLK1Freq();
  if (clock_config.APB1CLKDivider != RCC_HCLK_DIV1)
  {
    timer_clock *= 2U;
  }
  prescaler = timer_clock / 1000000U;
  if (prescaler == 0U)
  {
    return HAL_ERROR;
  }

  htim4.Instance = TIM4;
  htim4.Init.Prescaler = prescaler - 1U;
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.Period = 1000U - 1U;
  htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim4) != HAL_OK)
  {
    return HAL_ERROR;
  }

  uwTickPrio = HAL_TIMEBASE_TIM4_PRIORITY;
  HAL_NVIC_SetPriority(TIM4_IRQn, HAL_TIMEBASE_TIM4_PRIORITY, 0U);
  HAL_NVIC_EnableIRQ(TIM4_IRQn);
  return HAL_TIM_Base_Start_IT(&htim4);
}

void HAL_SuspendTick(void)
{
  __HAL_TIM_DISABLE_IT(&htim4, TIM_IT_UPDATE);
}

void HAL_ResumeTick(void)
{
  __HAL_TIM_ENABLE_IT(&htim4, TIM_IT_UPDATE);
}
