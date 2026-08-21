#include "bsp_dht11.h"

#include "bsp_delay.h"
#include "main.h"

#include <stddef.h>

#define DHT11_START_LOW_MS          20U
#define DHT11_RELEASE_HIGH_US       30U
#define DHT11_RESPONSE_TIMEOUT_US  100U
#define DHT11_BIT_TIMEOUT_US       100U
#define DHT11_BIT_SAMPLE_US         40U

static void DHT11_ConfigureOutput(void)
{
  GPIO_InitTypeDef gpio = {0};

  gpio.Pin = DHT11_DATA_Pin;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(DHT11_DATA_GPIO_Port, &gpio);
}

static void DHT11_ConfigureInput(void)
{
  GPIO_InitTypeDef gpio = {0};

  gpio.Pin = DHT11_DATA_Pin;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(DHT11_DATA_GPIO_Port, &gpio);
}

static bool DHT11_WaitForLevel(GPIO_PinState level, uint32_t timeout_us)
{
  const uint32_t cycles_per_us = SystemCoreClock / 1000000U;
  const uint32_t timeout_cycles = timeout_us * cycles_per_us;
  const uint32_t start_cycles = DWT->CYCCNT;

  while (HAL_GPIO_ReadPin(DHT11_DATA_GPIO_Port, DHT11_DATA_Pin) != level)
  {
    if ((uint32_t)(DWT->CYCCNT - start_cycles) >= timeout_cycles)
    {
      return false;
    }
  }

  return true;
}

static bool DHT11_StartAndWaitForResponse(void)
{
  DHT11_ConfigureOutput();
  HAL_GPIO_WritePin(DHT11_DATA_GPIO_Port, DHT11_DATA_Pin, GPIO_PIN_RESET);
  BSP_DelayMs(DHT11_START_LOW_MS);
  HAL_GPIO_WritePin(DHT11_DATA_GPIO_Port, DHT11_DATA_Pin, GPIO_PIN_SET);
  BSP_DelayUs(DHT11_RELEASE_HIGH_US);
  DHT11_ConfigureInput();

  if (!DHT11_WaitForLevel(GPIO_PIN_RESET, DHT11_RESPONSE_TIMEOUT_US))
  {
    return false;
  }
  if (!DHT11_WaitForLevel(GPIO_PIN_SET, DHT11_RESPONSE_TIMEOUT_US))
  {
    return false;
  }
  return DHT11_WaitForLevel(GPIO_PIN_RESET, DHT11_RESPONSE_TIMEOUT_US);
}

static bool DHT11_ReadByte(uint8_t *value)
{
  uint8_t bit_index;
  uint8_t result = 0U;

  if (value == NULL)
  {
    return false;
  }

  for (bit_index = 0U; bit_index < 8U; ++bit_index)
  {
    if (!DHT11_WaitForLevel(GPIO_PIN_SET, DHT11_BIT_TIMEOUT_US))
    {
      return false;
    }

    BSP_DelayUs(DHT11_BIT_SAMPLE_US);
    result <<= 1U;
    if (HAL_GPIO_ReadPin(DHT11_DATA_GPIO_Port, DHT11_DATA_Pin) == GPIO_PIN_SET)
    {
      result |= 1U;
      if (!DHT11_WaitForLevel(GPIO_PIN_RESET, DHT11_BIT_TIMEOUT_US))
      {
        return false;
      }
    }
  }

  *value = result;
  return true;
}

bool BSP_DHT11_Init(void)
{
  DHT11_ConfigureInput();

  return (DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) != 0U;
}

bool BSP_DHT11_Read(uint8_t *temperature_c, uint8_t *humidity_percent)
{
  uint8_t bytes[5];
  uint8_t index;
  uint8_t checksum;

  if ((temperature_c == NULL) || (humidity_percent == NULL))
  {
    return false;
  }

  if (!DHT11_StartAndWaitForResponse())
  {
    DHT11_ConfigureInput();
    return false;
  }

  for (index = 0U; index < (uint8_t)sizeof(bytes); ++index)
  {
    if (!DHT11_ReadByte(&bytes[index]))
    {
      DHT11_ConfigureInput();
      return false;
    }
  }

  checksum = (uint8_t)(bytes[0] + bytes[1] + bytes[2] + bytes[3]);
  if (checksum != bytes[4])
  {
    DHT11_ConfigureInput();
    return false;
  }
  if ((bytes[0] > 100U) || (bytes[2] > 99U))
  {
    DHT11_ConfigureInput();
    return false;
  }

  *humidity_percent = bytes[0];
  *temperature_c = bytes[2];
  DHT11_ConfigureInput();
  return true;
}
