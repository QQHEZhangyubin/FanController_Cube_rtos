#include "app_led.h"

#include "bsp_gpio.h"

#define LED_PWM_STEP_COUNT       100U
#define LED_PWM_STEPS_PER_LEVEL  (LED_PWM_STEP_COUNT / APP_LED_MAX_BRIGHTNESS)

/* PWM duty cycle expressed as active steps within one PWM period. */
static volatile uint8_t s_duty_steps;

/* Enables PWM output during the active half of the 500 ms blink cycle. */
static volatile bool s_blink_phase_enabled;

/* Current software PWM step, advanced by the 100 us timer interrupt. */
static uint8_t s_pwm_step;

/**
 * @brief Initializes the LED state and software PWM variables.
 */
void AppLed_Init(void)
{
  s_duty_steps = LED_PWM_STEP_COUNT;
  s_blink_phase_enabled = false;
  s_pwm_step = 0U;
  BSP_LedWrite(false);
}

/**
 * @brief Sets the LED brightness level.
 * @param brightness Brightness from 0 (off) to APP_LED_MAX_BRIGHTNESS.
 */
void AppLed_SetBrightness(uint8_t brightness)
{
  if (brightness > APP_LED_MAX_BRIGHTNESS)
  {
    brightness = APP_LED_MAX_BRIGHTNESS;
  }

  s_duty_steps = (uint8_t)(brightness * LED_PWM_STEPS_PER_LEVEL);
  if (brightness == 0U)
  {
    BSP_LedWrite(false);
  }
}

/**
 * @brief Enables or disables the visible phase of the LED blink cycle.
 * @param enabled True to allow PWM output, false to force the LED off.
 */
void AppLed_SetBlinkPhase(bool enabled)
{
  s_blink_phase_enabled = enabled;
  if (!enabled)
  {
    BSP_LedWrite(false);
  }
}

/**
 * @brief Toggles the visible phase of the LED blink cycle.
 */
void AppLed_ToggleBlinkPhase(void)
{
  AppLed_SetBlinkPhase(!s_blink_phase_enabled);
}

/**
 * @brief Advances the LED software PWM state by one 100 us timer tick.
 * @note This function is called from the TIM2 interrupt context.
 */
void AppLed_On100usTick(void)
{
  const bool led_on =
      s_blink_phase_enabled && (s_pwm_step < s_duty_steps);

  BSP_LedWrite(led_on);
  ++s_pwm_step;
  if (s_pwm_step >= LED_PWM_STEP_COUNT)
  {
    s_pwm_step = 0U;
  }
}
