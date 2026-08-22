#ifndef BSP_GPIO_H
#define BSP_GPIO_H

#include "main.h"

#include <stdbool.h>

static inline bool BSP_Key1IsPressed(void)
{
  return HAL_GPIO_ReadPin(KEY1_GPIO_Port, KEY1_Pin) == GPIO_PIN_RESET;
}

static inline bool BSP_Key2IsPressed(void)
{
  return HAL_GPIO_ReadPin(KEY2_GPIO_Port, KEY2_Pin) == GPIO_PIN_RESET;
}

static inline bool BSP_Key3IsPressed(void)
{
  return HAL_GPIO_ReadPin(KEY3_GPIO_Port, KEY3_Pin) == GPIO_PIN_RESET;
}

static inline bool BSP_Key4IsPressed(void)
{
  return HAL_GPIO_ReadPin(KEY4_GPIO_Port, KEY4_Pin) == GPIO_PIN_RESET;
}

static inline bool BSP_Key5IsPressed(void)
{
  return HAL_GPIO_ReadPin(KEY5_GPIO_Port, KEY5_Pin) == GPIO_PIN_RESET;
}

static inline void BSP_FanWrite(bool enabled)
{
  HAL_GPIO_WritePin(FAN_GPIO_Port, FAN_Pin,
                    enabled ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static inline void BSP_LedWrite(bool enabled)
{
  HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin,
                    enabled ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static inline void BSP_LedToggle(void)
{
  HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
}

#endif /* BSP_GPIO_H */
