#include "bsp_log.h"

#include "FreeRTOS.h"
#include "app_rtos.h"
#include "task.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define BSP_LOG_UART_TIMEOUT_MS      100U
#define BSP_LOG_TRUNCATION_TEXT      "...[truncated]"
#define BSP_LOG_TRUNCATION_TEXT_SIZE (sizeof(BSP_LOG_TRUNCATION_TEXT) - 1U)

static UART_HandleTypeDef *s_log_uart;

static bool SchedulerIsRunning(void)
{
  return xTaskGetSchedulerState() == taskSCHEDULER_RUNNING;
}

bool BSP_Log_TransmitQueued(const char *data, uint16_t length)
{
  if ((s_log_uart == NULL) || (data == NULL) ||
      (length > APP_RTOS_LOG_LINE_SIZE))
  {
    return false;
  }
  return HAL_UART_Transmit(s_log_uart, (uint8_t *)data, length,
                           BSP_LOG_UART_TIMEOUT_MS) == HAL_OK;
}

static bool DispatchLine(char *buffer, size_t content_length, bool truncated)
{
  size_t line_length = content_length;
  while ((line_length > 0U) &&
         ((buffer[line_length - 1U] == '\r') ||
          (buffer[line_length - 1U] == '\n')))
  {
    --line_length;
  }
  if (truncated)
  {
    const size_t start = APP_RTOS_LOG_LINE_SIZE - 2U -
                         BSP_LOG_TRUNCATION_TEXT_SIZE;
    memcpy(&buffer[start], BSP_LOG_TRUNCATION_TEXT,
           BSP_LOG_TRUNCATION_TEXT_SIZE);
    line_length = start + BSP_LOG_TRUNCATION_TEXT_SIZE;
  }
  buffer[line_length++] = '\r';
  buffer[line_length++] = '\n';

  if (SchedulerIsRunning())
  {
    return AppRTOS_EnqueueLogLine(buffer, (uint16_t)line_length);
  }
  return BSP_Log_TransmitQueued(buffer, (uint16_t)line_length);
}

void BSP_Log_Init(UART_HandleTypeDef *uart)
{
  s_log_uart = uart;
}

bool BSP_Log_Write(const char *message)
{
  char buffer[APP_RTOS_LOG_LINE_SIZE];
  size_t length;
  const size_t capacity = APP_RTOS_LOG_LINE_SIZE - 2U;
  bool truncated;
  if (message == NULL)
  {
    return false;
  }
  length = strlen(message);
  truncated = length > capacity;
  if (truncated)
  {
    length = capacity;
  }
  memcpy(buffer, message, length);
  return DispatchLine(buffer, length, truncated);
}

bool BSP_Log_Printf(const char *format, ...)
{
  char buffer[APP_RTOS_LOG_LINE_SIZE];
  va_list arguments;
  int formatted_length;
  bool truncated;
  if (format == NULL)
  {
    return false;
  }
  va_start(arguments, format);
  formatted_length = vsnprintf(buffer, APP_RTOS_LOG_LINE_SIZE - 1U, format,
                               arguments);
  va_end(arguments);
  if (formatted_length < 0)
  {
    return false;
  }
  truncated = (size_t)formatted_length >= (APP_RTOS_LOG_LINE_SIZE - 1U);
  return DispatchLine(buffer,
                      truncated ? (APP_RTOS_LOG_LINE_SIZE - 2U)
                                : (size_t)formatted_length,
                      truncated);
}
