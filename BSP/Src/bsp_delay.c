#include "bsp_delay.h"

#include "FreeRTOS.h"
#include "stm32f1xx_hal.h"
#include "task.h"

#include <limits.h>

static uint32_t s_cycles_per_microsecond;

void BSP_Delay_Init(void)
{
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  s_cycles_per_microsecond = SystemCoreClock / 1000000U;
}

void BSP_DelayUs(uint32_t microseconds)
{
  uint32_t maximum_chunk;
  if ((microseconds == 0U) || (s_cycles_per_microsecond == 0U))
  {
    return;
  }
  maximum_chunk = UINT32_MAX / s_cycles_per_microsecond;
  while (microseconds > 0U)
  {
    const uint32_t chunk =
        (microseconds > maximum_chunk) ? maximum_chunk : microseconds;
    const uint32_t required_cycles = chunk * s_cycles_per_microsecond;
    const uint32_t start_cycles = DWT->CYCCNT;
    while ((uint32_t)(DWT->CYCCNT - start_cycles) < required_cycles)
    {
    }
    microseconds -= chunk;
  }
}

void BSP_DelayMs(uint32_t milliseconds)
{
  if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
  {
    if (milliseconds > 0U)
    {
      vTaskDelay(pdMS_TO_TICKS(milliseconds));
    }
  }
  else
  {
    HAL_Delay(milliseconds);
  }
}
