#ifndef APP_UI_H
#define APP_UI_H

#include "app_settings.h"

#include <stdint.h>

#define APP_UI_FAN_FRAME_COUNT 6U

typedef enum
{
  APP_UI_MODE_AUTOMATIC = 0,
  APP_UI_MODE_MANUAL
} AppUiMode;

typedef struct
{
  uint8_t temperature_limit_c;
  uint8_t color_index;
  uint16_t background_color;
  AppUiMode mode;
  uint8_t fan_gear;
} AppUiState;

void AppUi_InitState(AppUiState *state, const AppSettings *settings);
void AppUi_SetBackgroundFromIndex(AppUiState *state);
void AppUi_DrawMain(const AppUiState *state);
void AppUi_DrawFanFrame(uint8_t frame_index);
void AppUi_DrawMode(const AppUiState *state);
void AppUi_DrawGear(const AppUiState *state);
void AppUi_DrawTemperature(uint8_t temperature_c, uint8_t over_limit);
void AppUi_DrawHumidity(uint8_t humidity_percent);
void AppUi_DrawSettings(const AppUiState *state);
void AppUi_DrawSettingsValue(const AppUiState *state);

#endif /* APP_UI_H */
