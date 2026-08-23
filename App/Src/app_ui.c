#include "app_ui.h"

#include "FanFrames.h"
#include "Picture.h"
#include "app_config.h"
#include "bsp_lcd.h"

#include <stdbool.h>
#include <stddef.h>

static const uint16_t s_background_colors[APP_COLOR_COUNT] = {
    0xC0B0U, 0xFA20U, 0xE000U, 0xA145U, 0xFDE0U, 0x0400U, 0xFB56U,
    0x8010U, 0x001FU, 0x4208U, 0x0000U, 0x49C0U, 0x050BU};

static const uint8_t *const s_fan_frames[APP_UI_FAN_FRAME_COUNT] = {
    gImage_fan,    gImage_fan_20, gImage_fan_40,
    gImage_fan_60, gImage_fan_80, gImage_fan_100};

_Static_assert(APP_UI_FAN_FRAME_COUNT == FAN_ANIMATION_FRAMES,
               "Fan frame count mismatch");

/* GBK bytes are explicit so the build is independent of host source encoding. */
static const uint8_t s_text_temperature[] = {0xCEU, 0xC2U, 0xB6U, 0xC8U, 0U};
static const uint8_t s_text_humidity[] = {0xCAU, 0xAAU, 0xB6U, 0xC8U, 0U};
static const uint8_t s_text_fan_gear[] = {
    0xB7U, 0xE7U, 0xC9U, 0xC8U, 0xB5U, 0xB2U, 0xCEU, 0xBBU, 0U};
static const uint8_t s_text_auto_mode[] = {
    0xD7U, 0xD4U, 0xB6U, 0xAFU, 0xB5U, 0xB2U, 0U};
static const uint8_t s_text_manual_mode[] = {
    0xCAU, 0xD6U, 0xB6U, 0xAFU, 0xB5U, 0xB2U, 0U};
static const uint8_t s_text_set_temperature[] = {
    0xC9U, 0xE8U, 0xD6U, 0xC3U, 0xCEU, 0xC2U, 0xB6U, 0xC8U, 0U};
static const uint8_t s_text_celsius[] = {0xA1U, 0xE6U, 0U};
static const uint8_t s_text_percent[] = {'%', 0U};

static void FormatTwoDigits(uint8_t value, uint8_t text[3])
{
  if (value > 99U)
  {
    value = 99U;
  }
  text[0] = (uint8_t)('0' + (value / 10U));
  text[1] = (uint8_t)('0' + (value % 10U));
  text[2] = 0U;
}

void AppUi_InitState(AppUiState *state, const AppSettings *settings)
{
  if ((state == NULL) || (settings == NULL))
  {
    return;
  }

  state->temperature_limit_c = settings->temp_max_c;
  state->color_index =
      (settings->color_index < APP_COLOR_COUNT) ? settings->color_index : 0U;
  state->background_color = s_background_colors[state->color_index];
  state->mode = APP_UI_MODE_AUTOMATIC;
  state->fan_gear = 0U;
}

void AppUi_SetBackgroundFromIndex(AppUiState *state)
{
  if (state == NULL)
  {
    return;
  }

  if (state->color_index >= APP_COLOR_COUNT)
  {
    state->color_index = 0U;
  }
  state->background_color = s_background_colors[state->color_index];
}

void AppUi_DrawMode(const AppUiState *state)
{
  const uint8_t *mode_text;

  if (state == NULL)
  {
    return;
  }

  mode_text = (state->mode == APP_UI_MODE_MANUAL)
                  ? s_text_manual_mode
                  : s_text_auto_mode;
  BSP_LCD_DrawGbk16(56U, 109U, state->background_color, LCD_COLOR_WHITE,
                    mode_text);
}

void AppUi_DrawMain(const AppUiState *state)
{
  if (state == NULL)
  {
    return;
  }

  BSP_LCD_Clear(state->background_color);
  BSP_LCD_Fill(4U, 9U, 94U, 100U, LCD_COLOR_WHITE);
  BSP_LCD_Fill(100U, 9U, 156U, 100U, LCD_COLOR_WHITE);
  BSP_LCD_Fill(4U, 108U, 156U, 126U, LCD_COLOR_WHITE);

  AppUi_DrawFanFrame(0U);
  BSP_LCD_ShowPicture(2U, 14U, 31U, 31U, gImage_temp);
  BSP_LCD_ShowPicture(2U, 64U, 31U, 31U, gImage_humi);

  BSP_LCD_DrawGbk12(34U, 24U, LCD_COLOR_GRAY2, LCD_COLOR_WHITE,
                    s_text_temperature);
  BSP_LCD_DrawGbk12(34U, 73U, LCD_COLOR_GRAY2, LCD_COLOR_WHITE,
                    s_text_humidity);
  BSP_LCD_DrawGbk12(105U, 51U, LCD_COLOR_GRAY2, LCD_COLOR_WHITE,
                    s_text_fan_gear);
  BSP_LCD_DrawGbk12(84U, 72U, LCD_COLOR_GREEN2, LCD_COLOR_WHITE,
                    s_text_percent);
  AppUi_DrawMode(state);
}

void AppUi_DrawFanFrame(uint8_t frame_index)
{
  if (frame_index >= APP_UI_FAN_FRAME_COUNT)
  {
    frame_index = 0U;
  }

  BSP_LCD_ShowPicture(106U, 9U, FAN_FRAME_WIDTH, FAN_FRAME_HEIGHT,
                      s_fan_frames[frame_index]);
}

void AppUi_DrawGear(const AppUiState *state)
{
  uint8_t gear;

  if (state == NULL)
  {
    return;
  }

  gear = (state->fan_gear > 10U) ? 10U : state->fan_gear;
  BSP_LCD_Fill(102U, 65U, 154U, 97U, LCD_COLOR_WHITE);
  if (gear > 9U)
  {
    BSP_LCD_DrawNumber32(100U, 66U, LCD_COLOR_BLUE, LCD_COLOR_WHITE,
                         (uint8_t)(gear / 10U));
    BSP_LCD_DrawNumber32(126U, 66U, LCD_COLOR_BLUE, LCD_COLOR_WHITE,
                         (uint8_t)(gear % 10U));
  }
  else
  {
    BSP_LCD_DrawNumber32(113U, 66U, LCD_COLOR_BLUE, LCD_COLOR_WHITE, gear);
  }
}

void AppUi_DrawTemperature(uint8_t temperature_c, uint8_t over_limit)
{
  uint8_t value[3];
  const uint16_t color = over_limit ? LCD_COLOR_RED : LCD_COLOR_GREEN2;

  FormatTwoDigits(temperature_c, value);
  BSP_LCD_ShowString(57U, 18U, value, color, LCD_COLOR_WHITE, 24U);
  BSP_LCD_DrawGbk12(83U, 21U, color, LCD_COLOR_WHITE, s_text_celsius);
}

void AppUi_DrawHumidity(uint8_t humidity_percent)
{
  uint8_t value[3];

  FormatTwoDigits(humidity_percent, value);
  BSP_LCD_ShowString(57U, 67U, value, LCD_COLOR_GREEN2, LCD_COLOR_WHITE, 24U);
  BSP_LCD_DrawGbk12(84U, 72U, LCD_COLOR_GREEN2, LCD_COLOR_WHITE,
                    s_text_percent);
}

void AppUi_DrawSettingsValue(const AppUiState *state)
{
  uint8_t value[3];

  if (state == NULL)
  {
    return;
  }

  FormatTwoDigits(state->temperature_limit_c, value);
  BSP_LCD_ShowString(60U, 60U, value, LCD_COLOR_BLACK, LCD_COLOR_WHITE, 24U);
}

void AppUi_DrawSettings(const AppUiState *state)
{
  if (state == NULL)
  {
    return;
  }

  BSP_LCD_Clear(LCD_COLOR_WHITE);
  BSP_LCD_Fill(0U, 0U, 160U, 18U, LCD_COLOR_RED);
  BSP_LCD_DrawGbk16(48U, 2U, LCD_COLOR_WHITE, LCD_COLOR_RED,
                    s_text_set_temperature);
  BSP_LCD_DrawGbk12(88U, 68U, LCD_COLOR_BLACK, LCD_COLOR_WHITE,
                    s_text_celsius);
  AppUi_DrawSettingsValue(state);
}
