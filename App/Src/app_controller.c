#include "app_controller.h"

#include "app_config.h"
#include "app_fan.h"
#include "app_led.h"
#include "app_settings.h"
#include "app_timer.h"
#include "app_ui.h"
#include "bsp_dht11.h"
#include "bsp_gpio.h"
#include "bsp_lcd.h"
#include "bsp_log.h"
#include "stm32f1xx_hal.h"
#include "tim.h"

#include <stddef.h>
#include <stdint.h>

#define KEY_COUNT             5U
#define KEY_DEBOUNCE_MS       20U
#define KEY_REPEAT_PERIOD_MS  80U
#define FAN_ANIMATION_PERIOD_MS 50U

typedef bool (*KeyReadFunction)(void);

typedef struct
{
  bool raw_pressed;
  bool stable_pressed;
  uint32_t raw_changed_at_ms;
  uint32_t next_repeat_at_ms;
} KeyState;

typedef enum
{
  APP_SCREEN_MAIN = 0,
  APP_SCREEN_SETTINGS
} AppScreen;

static const KeyReadFunction s_key_readers[KEY_COUNT] = {
    BSP_Key1IsPressed, BSP_Key2IsPressed, BSP_Key3IsPressed,
    BSP_Key4IsPressed, BSP_Key5IsPressed};

static AppSettings s_settings;
static AppUiState s_ui;
static KeyState s_keys[KEY_COUNT];
static AppScreen s_screen;
static uint32_t s_handled_refresh_sequence;
static uint8_t s_temperature_c;
static uint8_t s_humidity_percent;
static uint8_t s_manual_gear;
static uint8_t s_fan_animation_frame;
static uint32_t s_next_fan_animation_at_ms;
static bool s_sensor_data_valid;
static bool s_initial_dht_attempt_pending;

static bool TimeReached(uint32_t now_ms, uint32_t deadline_ms)
{
  return (int32_t)(now_ms - deadline_ms) >= 0;
}

static void Keys_Init(uint32_t now_ms)
{
  uint8_t index;

  for (index = 0U; index < KEY_COUNT; ++index)
  {
    s_keys[index].raw_pressed = s_key_readers[index]();
    s_keys[index].stable_pressed = false;
    s_keys[index].raw_changed_at_ms = now_ms;
    s_keys[index].next_repeat_at_ms = now_ms;
  }
}

static bool Key_Poll(uint8_t index, uint32_t now_ms)
{
  KeyState *key = &s_keys[index];
  const bool raw_pressed = s_key_readers[index]();
  const bool repeats = (index == 1U) || (index == 2U);

  if (raw_pressed != key->raw_pressed)
  {
    key->raw_pressed = raw_pressed;
    key->raw_changed_at_ms = now_ms;
  }

  if (key->stable_pressed != key->raw_pressed)
  {
    if ((uint32_t)(now_ms - key->raw_changed_at_ms) < KEY_DEBOUNCE_MS)
    {
      return false;
    }

    key->stable_pressed = key->raw_pressed;
    if (key->stable_pressed)
    {
      key->next_repeat_at_ms = now_ms + KEY_REPEAT_PERIOD_MS;
      return true;
    }
    return false;
  }

  if (repeats && key->stable_pressed &&
      TimeReached(now_ms, key->next_repeat_at_ms))
  {
    key->next_repeat_at_ms = now_ms + KEY_REPEAT_PERIOD_MS;
    return true;
  }

  return false;
}

static uint8_t Keys_GetEvent(uint32_t now_ms)
{
  uint8_t index;

  for (index = 0U; index < KEY_COUNT; ++index)
  {
    if (Key_Poll(index, now_ms))
    {
      return (uint8_t)(index + 1U);
    }
  }
  return 0U;
}

static uint8_t AutomaticGear(void)
{
  uint8_t difference;

  if (!s_sensor_data_valid ||
      (s_temperature_c <= s_ui.temperature_limit_c))
  {
    return 0U;
  }

  difference = (uint8_t)(s_temperature_c - s_ui.temperature_limit_c);
  return (difference > APP_FAN_MAX_GEAR) ? APP_FAN_MAX_GEAR : difference;
}

static void ApplyGear(uint8_t gear)
{
  AppLed_SetBrightness((s_ui.mode == APP_UI_MODE_AUTOMATIC)
                           ? APP_LED_MAX_BRIGHTNESS
                           : gear);

  if (gear == s_ui.fan_gear)
  {
    return;
  }

  s_ui.fan_gear = gear;
  AppFan_SetGear(gear);
  if (s_screen == APP_SCREEN_MAIN)
  {
    AppUi_DrawGear(&s_ui);
  }
  (void)BSP_Log_Printf("[FAN] gear=%u mode=%s", (unsigned int)gear,
                      (s_ui.mode == APP_UI_MODE_AUTOMATIC) ? "auto" : "manual");
}

static void RefreshAutomaticGear(void)
{
  if (s_ui.mode == APP_UI_MODE_AUTOMATIC)
  {
    ApplyGear(AutomaticGear());
  }
}

static void DrawCurrentMeasurements(void)
{
  if (!s_sensor_data_valid)
  {
    return;
  }

  AppUi_DrawTemperature(s_temperature_c,
                        s_temperature_c > s_ui.temperature_limit_c);
  AppUi_DrawHumidity(s_humidity_percent);
}

static void DrawCompleteMainScreen(void)
{
  AppUi_DrawMain(&s_ui);
  s_fan_animation_frame = 0U;
  s_next_fan_animation_at_ms = HAL_GetTick() + FAN_ANIMATION_PERIOD_MS;
  DrawCurrentMeasurements();
  AppUi_DrawGear(&s_ui);
}

static void UpdateFanAnimation(uint32_t now_ms)
{
  if (s_screen != APP_SCREEN_MAIN)
  {
    return;
  }

  if (s_ui.fan_gear == 0U)
  {
    if (s_fan_animation_frame != 0U)
    {
      s_fan_animation_frame = 0U;
      AppUi_DrawFanFrame(s_fan_animation_frame);
    }
    s_next_fan_animation_at_ms = now_ms + FAN_ANIMATION_PERIOD_MS;
    return;
  }

  if (!TimeReached(now_ms, s_next_fan_animation_at_ms))
  {
    return;
  }

  s_fan_animation_frame =
      (uint8_t)((s_fan_animation_frame + 1U) % APP_UI_FAN_FRAME_COUNT);
  AppUi_DrawFanFrame(s_fan_animation_frame);
  s_next_fan_animation_at_ms = now_ms + FAN_ANIMATION_PERIOD_MS;
}

static void ReadDhtIfDue(void)
{
  const uint32_t refresh_sequence = AppTimer_GetDhtRefreshSequence();
  uint8_t temperature_c;
  uint8_t humidity_percent;

  /* Match the legacy menu: suspend sensor/UI work until settings is closed. */
  if (s_screen != APP_SCREEN_MAIN)
  {
    return;
  }

  if (!s_initial_dht_attempt_pending &&
      (refresh_sequence == s_handled_refresh_sequence))
  {
    return;
  }

  s_initial_dht_attempt_pending = false;
  s_handled_refresh_sequence = refresh_sequence;

  if (!BSP_DHT11_Read(&temperature_c, &humidity_percent))
  {
    (void)BSP_Log_Write("[DHT11] read failed");
    return;
  }

  (void)BSP_Log_Printf("[DHT11] temperature=%uC humidity=%u%%",
                      (unsigned int)temperature_c,
                      (unsigned int)humidity_percent);

  if (s_sensor_data_valid &&
      (temperature_c == s_temperature_c) &&
      (humidity_percent == s_humidity_percent))
  {
    return;
  }

  s_temperature_c = temperature_c;
  s_humidity_percent = humidity_percent;
  s_sensor_data_valid = true;
  RefreshAutomaticGear();

  if (s_screen == APP_SCREEN_MAIN)
  {
    DrawCurrentMeasurements();
  }
}

static void EnterSettings(void)
{
  s_screen = APP_SCREEN_SETTINGS;
  AppUi_DrawSettings(&s_ui);
  (void)BSP_Log_Printf("[UI] enter settings limit=%uC",
                      (unsigned int)s_ui.temperature_limit_c);
}

static void SaveSettings(void)
{
  AppSettingsStatus save_status;

  s_settings.temp_max_c = s_ui.temperature_limit_c;
  s_settings.color_index = s_ui.color_index;
  save_status = AppSettings_Save(&s_settings);
  (void)BSP_Log_Printf("[FLASH] save %s limit=%uC color=%u",
                      (save_status == APP_SETTINGS_STATUS_LOADED) ? "ok" : "failed",
                      (unsigned int)s_settings.temp_max_c,
                      (unsigned int)s_settings.color_index);
}

static void LeaveSettings(void)
{
  SaveSettings();
  s_screen = APP_SCREEN_MAIN;
  RefreshAutomaticGear();
  DrawCompleteMainScreen();
  (void)BSP_Log_Write("[UI] exit settings");
}

static void AdjustUp(void)
{
  if (s_screen == APP_SCREEN_SETTINGS)
  {
    if (s_ui.temperature_limit_c < 99U)
    {
      ++s_ui.temperature_limit_c;
      AppUi_DrawSettingsValue(&s_ui);
    }
  }
  else if ((s_ui.mode == APP_UI_MODE_MANUAL) &&
           (s_manual_gear < APP_FAN_MAX_GEAR))
  {
    ++s_manual_gear;
    ApplyGear(s_manual_gear);
  }
}

static void AdjustDown(void)
{
  if (s_screen == APP_SCREEN_SETTINGS)
  {
    if (s_ui.temperature_limit_c > 0U)
    {
      --s_ui.temperature_limit_c;
      AppUi_DrawSettingsValue(&s_ui);
    }
  }
  else if ((s_ui.mode == APP_UI_MODE_MANUAL) && (s_manual_gear > 0U))
  {
    --s_manual_gear;
    ApplyGear(s_manual_gear);
  }
}

static void HandleKey4(void)
{
  if (s_screen == APP_SCREEN_SETTINGS)
  {
    LeaveSettings();
    return;
  }

  if (s_ui.mode == APP_UI_MODE_AUTOMATIC)
  {
    s_ui.mode = APP_UI_MODE_MANUAL;
    ApplyGear(s_manual_gear);
    (void)BSP_Log_Write("[MODE] manual");
  }
  else
  {
    s_ui.mode = APP_UI_MODE_AUTOMATIC;
    RefreshAutomaticGear();
    (void)BSP_Log_Write("[MODE] automatic");
  }
  AppUi_DrawMode(&s_ui);
}

static void CycleBackground(void)
{
  if (s_screen != APP_SCREEN_MAIN)
  {
    return;
  }

  s_ui.color_index = (uint8_t)((s_ui.color_index + 1U) % APP_COLOR_COUNT);
  AppUi_SetBackgroundFromIndex(&s_ui);
  (void)BSP_Log_Printf("[UI] background color=%u",
                      (unsigned int)s_ui.color_index);
  SaveSettings();
  DrawCompleteMainScreen();
}

static void HandleKey(uint8_t key)
{
  switch (key)
  {
    case 1U:
      if (s_screen == APP_SCREEN_MAIN)
      {
        EnterSettings();
      }
      break;
    case 2U:
      AdjustUp();
      break;
    case 3U:
      AdjustDown();
      break;
    case 4U:
      HandleKey4();
      break;
    case 5U:
      CycleBackground();
      break;
    default:
      break;
  }
}

bool AppController_Init(void)
{
  const uint32_t now_ms = HAL_GetTick();
  AppSettingsStatus settings_status;

  settings_status = AppSettings_Load(&s_settings);
  if (settings_status == APP_SETTINGS_STATUS_LOADED)
  {
    (void)BSP_Log_Printf("[SETTINGS] loaded limit=%uC color=%u",
                        (unsigned int)s_settings.temp_max_c,
                        (unsigned int)s_settings.color_index);
  }
  else if (settings_status == APP_SETTINGS_STATUS_DEFAULTED)
  {
    (void)BSP_Log_Printf("[SETTINGS] defaults stored limit=%uC color=%u",
                        (unsigned int)s_settings.temp_max_c,
                        (unsigned int)s_settings.color_index);
  }
  else
  {
    (void)BSP_Log_Printf("[SETTINGS] load failed, using defaults limit=%uC color=%u",
                        (unsigned int)s_settings.temp_max_c,
                        (unsigned int)s_settings.color_index);
  }
  AppUi_InitState(&s_ui, &s_settings);
  BSP_LCD_Init();
  if (!BSP_DHT11_Init())
  {
    (void)BSP_Log_Write("[DHT11] init failed");
    return false;
  }

  AppFan_Init();
  AppTimer_Init();
  s_screen = APP_SCREEN_MAIN;
  s_temperature_c = 0U;
  s_humidity_percent = 0U;
  s_manual_gear = 0U;
  AppLed_SetBrightness(APP_LED_MAX_BRIGHTNESS);
  s_sensor_data_valid = false;
  s_initial_dht_attempt_pending = true;
  s_handled_refresh_sequence = AppTimer_GetDhtRefreshSequence();
  Keys_Init(now_ms);
  DrawCompleteMainScreen();

  if (HAL_TIM_Base_Start_IT(&htim2) != HAL_OK)
  {
    (void)BSP_Log_Write("[TIMER] TIM2 start failed");
    return false;
  }
  /* TIM3 is retained only as an unstarted Cube-generated configuration. */

  (void)BSP_Log_Write("[APP] initialization complete");
  return true;
}

void AppController_RunOnce(void)
{
  const uint32_t now_ms = HAL_GetTick();

  HandleKey(Keys_GetEvent(now_ms));
  ReadDhtIfDue();
  UpdateFanAnimation(now_ms);
}
