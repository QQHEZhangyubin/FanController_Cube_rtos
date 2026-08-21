#ifndef APP_RTOS_H
#define APP_RTOS_H

#include <stdbool.h>
#include <stdint.h>

#define APP_RTOS_LOG_LINE_SIZE 160U

bool AppRTOS_CreateObjects(void);
bool AppRTOS_EnqueueLogLine(const char *data, uint16_t length);
uint32_t AppRTOS_GetDroppedLogCount(void);

#endif /* APP_RTOS_H */
