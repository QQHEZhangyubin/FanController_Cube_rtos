#ifndef APP_SETTINGS_H
#define APP_SETTINGS_H

#include <stdint.h>

typedef struct
{
  uint8_t temp_max_c;
  uint8_t color_index;
} AppSettings;

typedef enum
{
  APP_SETTINGS_STATUS_LOADED = 0,
  APP_SETTINGS_STATUS_DEFAULTED,
  APP_SETTINGS_STATUS_ERROR
} AppSettingsStatus;

AppSettingsStatus AppSettings_Load(AppSettings *settings);
AppSettingsStatus AppSettings_Save(const AppSettings *settings);
void AppSettings_SetDefaults(AppSettings *settings);

#endif /* APP_SETTINGS_H */
