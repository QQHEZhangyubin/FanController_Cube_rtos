#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <stdint.h>

/* Application-visible settings retained from the legacy firmware. */
#define APP_DEFAULT_TEMP_MAX_C       30U
#define APP_DEFAULT_COLOR_INDEX      0U
#define APP_COLOR_COUNT              13U

/* STM32F103C8: the final 1 KB page is reserved by the APP linker script. */
#define APP_FLASH_PAGE_ADDRESS       0x0800FC00UL
#define APP_FLASH_PAGE_SIZE_BYTES    1024U
#define APP_FLASH_MAGIC_ADDRESS      0x0800FFB0UL
#define APP_FLASH_PARAM_ADDRESS      0x0800FFC0UL

#endif /* APP_CONFIG_H */
