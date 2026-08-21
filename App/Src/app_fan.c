#include "app_fan.h"

#include "bsp_gpio.h"

#define FAN_PWM_LEGACY_LAST_COUNT 100U
#define FAN_PWM_OFF_THRESHOLD     UINT8_MAX

static const uint8_t s_gear_thresholds[APP_FAN_MAX_GEAR + 1U] = {
    FAN_PWM_OFF_THRESHOLD, 65U, 60U, 55U, 50U, 45U,
    35U, 25U, 15U, 7U, 0U};

static volatile uint8_t s_pwm_threshold = FAN_PWM_OFF_THRESHOLD;
static volatile uint8_t s_current_gear;
static uint8_t s_pwm_count;

void AppFan_Init(void)
{
  s_pwm_count = 0U;
  s_pwm_threshold = FAN_PWM_OFF_THRESHOLD;
  s_current_gear = 0U;
  BSP_FanWrite(false);
}

void AppFan_SetGear(uint8_t gear)
{
  if (gear > APP_FAN_MAX_GEAR)
  {
    gear = APP_FAN_MAX_GEAR;
  }

  s_pwm_threshold = s_gear_thresholds[gear];
  s_current_gear = gear;

  if (gear == 0U)
  {
    BSP_FanWrite(false);
  }
  else if (gear == APP_FAN_MAX_GEAR)
  {
    BSP_FanWrite(true);
  }
}

uint8_t AppFan_GetGear(void)
{
  return s_current_gear;
}

void AppFan_On100usTick(void)
{
  ++s_pwm_count;
  if (s_pwm_count > FAN_PWM_LEGACY_LAST_COUNT)
  {
    s_pwm_count = 0U;
  }

  BSP_FanWrite(s_pwm_count >= s_pwm_threshold);
}
