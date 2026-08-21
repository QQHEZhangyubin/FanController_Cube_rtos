#include "app_settings.h"

#include "app_config.h"
#include "bsp_flash.h"

#include <stdbool.h>
#include <stddef.h>

#define SETTINGS_BLOCK_HALFWORD_COUNT 10U
#define SETTINGS_TEMP_INDEX           8U
#define SETTINGS_COLOR_INDEX          9U

/* "FDYDZ\0" stored as little-endian halfwords for legacy compatibility. */
#define SETTINGS_MAGIC_0 0x4446U
#define SETTINGS_MAGIC_1 0x4459U
#define SETTINGS_MAGIC_2 0x005AU

static bool AppSettings_AreValid(const AppSettings *settings)
{
  return (settings != NULL) &&
         (settings->temp_max_c <= 99U) &&
         (settings->color_index < APP_COLOR_COUNT);
}

void AppSettings_SetDefaults(AppSettings *settings)
{
  if (settings == NULL)
  {
    return;
  }

  settings->temp_max_c = APP_DEFAULT_TEMP_MAX_C;
  settings->color_index = APP_DEFAULT_COLOR_INDEX;
}

AppSettingsStatus AppSettings_Save(const AppSettings *settings)
{
  uint16_t settings_block[SETTINGS_BLOCK_HALFWORD_COUNT];

  if (!AppSettings_AreValid(settings))
  {
    return APP_SETTINGS_STATUS_ERROR;
  }

  if (!BSP_FlashReadHalfWords(APP_FLASH_MAGIC_ADDRESS, settings_block,
                              SETTINGS_BLOCK_HALFWORD_COUNT))
  {
    return APP_SETTINGS_STATUS_ERROR;
  }

  settings_block[0] = SETTINGS_MAGIC_0;
  settings_block[1] = SETTINGS_MAGIC_1;
  settings_block[2] = SETTINGS_MAGIC_2;
  settings_block[SETTINGS_TEMP_INDEX] = settings->temp_max_c;
  settings_block[SETTINGS_COLOR_INDEX] = settings->color_index;

  return BSP_FlashUpdateHalfWords(APP_FLASH_MAGIC_ADDRESS, settings_block,
                                  SETTINGS_BLOCK_HALFWORD_COUNT)
             ? APP_SETTINGS_STATUS_LOADED
             : APP_SETTINGS_STATUS_ERROR;
}

AppSettingsStatus AppSettings_Load(AppSettings *settings)
{
  uint16_t settings_block[SETTINGS_BLOCK_HALFWORD_COUNT];
  bool magic_is_valid;

  if (settings == NULL)
  {
    return APP_SETTINGS_STATUS_ERROR;
  }

  /* Keep a valid RAM configuration even if the Flash read itself fails. */
  AppSettings_SetDefaults(settings);

  if (!BSP_FlashReadHalfWords(APP_FLASH_MAGIC_ADDRESS, settings_block,
                              SETTINGS_BLOCK_HALFWORD_COUNT))
  {
    return APP_SETTINGS_STATUS_ERROR;
  }

  magic_is_valid = (settings_block[0] == SETTINGS_MAGIC_0) &&
                   (settings_block[1] == SETTINGS_MAGIC_1) &&
                   (settings_block[2] == SETTINGS_MAGIC_2);

  if (magic_is_valid &&
      (settings_block[SETTINGS_TEMP_INDEX] <= 99U) &&
      (settings_block[SETTINGS_COLOR_INDEX] < APP_COLOR_COUNT))
  {
    settings->temp_max_c = (uint8_t)settings_block[SETTINGS_TEMP_INDEX];
    settings->color_index = (uint8_t)settings_block[SETTINGS_COLOR_INDEX];
    return APP_SETTINGS_STATUS_LOADED;
  }

  return (AppSettings_Save(settings) == APP_SETTINGS_STATUS_LOADED)
             ? APP_SETTINGS_STATUS_DEFAULTED
             : APP_SETTINGS_STATUS_ERROR;
}
