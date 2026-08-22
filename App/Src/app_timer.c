#include "app_timer.h"

#include "FreeRTOS.h"
#include "app_fan.h"
#include "app_led.h"
#include "stm32f1xx_hal.h"
#include "task.h"

void AppTimer_Init(void)
{
  /* DHT scheduling is derived from the RTOS tick; TIM3 is intentionally unused. */
}

uint32_t AppTimer_GetDhtRefreshSequence(void)
{
  return (uint32_t)(xTaskGetTickCount() / pdMS_TO_TICKS(1000U));
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM2)
  {
    AppFan_On100usTick();
    AppLed_On100usTick();
  }
}
