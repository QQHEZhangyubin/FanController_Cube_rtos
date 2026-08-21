#ifndef BSP_LOG_H
#define BSP_LOG_H

#include "stm32f1xx_hal.h"

#include <stdbool.h>
#include <stdint.h>

void BSP_Log_Init(UART_HandleTypeDef *uart);
bool BSP_Log_Write(const char *message);
bool BSP_Log_Printf(const char *format, ...);

/* Used only by the dedicated LogTask after it dequeues a complete line. */
bool BSP_Log_TransmitQueued(const char *data, uint16_t length);

#endif /* BSP_LOG_H */
