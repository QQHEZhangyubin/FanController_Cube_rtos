#include "app_rtos.h"

#include "FreeRTOS.h"
#include "app_controller.h"
#include "app_led.h"
#include "bsp_gpio.h"
#include "bsp_log.h"
#include "queue.h"
#include "task.h"

#include <string.h>

#define APP_TASK_STACK_WORDS 512U
#define LOG_TASK_STACK_WORDS 256U
#define LED_TASK_STACK_WORDS 128U
#define IDLE_TASK_STACK_WORDS 128U
#define LOG_QUEUE_LENGTH       8U

typedef struct
{
  uint16_t length;
  char data[APP_RTOS_LOG_LINE_SIZE];
} AppLogMessage;

static StaticTask_t s_app_task_tcb;
static StackType_t s_app_task_stack[APP_TASK_STACK_WORDS];
static StaticTask_t s_log_task_tcb;
static StackType_t s_log_task_stack[LOG_TASK_STACK_WORDS];
static StaticTask_t s_led_task_tcb;
static StackType_t s_led_task_stack[LED_TASK_STACK_WORDS];
static StaticTask_t s_idle_task_tcb;
static StackType_t s_idle_task_stack[IDLE_TASK_STACK_WORDS];
static StaticQueue_t s_log_queue_control;
static uint8_t s_log_queue_storage[LOG_QUEUE_LENGTH * sizeof(AppLogMessage)];
static QueueHandle_t s_log_queue;
static volatile uint32_t s_dropped_log_count;

static void AppTask(void *argument)
{
  (void)argument;
  AppLed_Init();
  if (!AppController_Init())
  {
    BSP_FanWrite(false);
    (void)BSP_Log_Write("[APP] controller initialization failed");
    for (;;)
    {
      vTaskSuspend(NULL);
    }
  }

  for (;;)
  {
    AppController_RunOnce();
    vTaskDelay(pdMS_TO_TICKS(5U));
  }
}

static void LogTask(void *argument)
{
  AppLogMessage message;
  (void)argument;
  for (;;)
  {
    if (xQueueReceive(s_log_queue, &message, portMAX_DELAY) == pdPASS)
    {
      (void)BSP_Log_TransmitQueued(message.data, message.length);
    }
  }
}

static void LedTask(void *argument)
{
  (void)argument;

  for (;;)
  {
    vTaskDelay(pdMS_TO_TICKS(500U));
    AppLed_ToggleBlinkPhase();
  }
}

bool AppRTOS_CreateObjects(void)
{
  s_dropped_log_count = 0U;
  s_log_queue = xQueueCreateStatic(LOG_QUEUE_LENGTH, sizeof(AppLogMessage),
                                   s_log_queue_storage, &s_log_queue_control);
  if (s_log_queue == NULL)
  {
    return false;
  }

  if (xTaskCreateStatic(AppTask, "AppTask", APP_TASK_STACK_WORDS, NULL, 2U,
                        s_app_task_stack, &s_app_task_tcb) == NULL)
  {
    return false;
  }
  if (xTaskCreateStatic(LogTask, "LogTask", LOG_TASK_STACK_WORDS, NULL, 1U,
                        s_log_task_stack, &s_log_task_tcb) == NULL)
  {
    return false;
  }
  if (xTaskCreateStatic(LedTask, "LedTask", LED_TASK_STACK_WORDS, NULL, 1U,
                        s_led_task_stack, &s_led_task_tcb) == NULL)
  {
    return false;
  }
  return true;
}

bool AppRTOS_EnqueueLogLine(const char *data, uint16_t length)
{
  AppLogMessage message;
  if ((s_log_queue == NULL) || (data == NULL) ||
      (length > APP_RTOS_LOG_LINE_SIZE))
  {
    return false;
  }
  message.length = length;
  memcpy(message.data, data, length);
  if (xQueueSendToBack(s_log_queue, &message, 0U) != pdPASS)
  {
    ++s_dropped_log_count;
    return false;
  }
  return true;
}

uint32_t AppRTOS_GetDroppedLogCount(void)
{
  return s_dropped_log_count;
}

void vApplicationGetIdleTaskMemory(StaticTask_t **task_tcb,
                                   StackType_t **task_stack,
                                   uint32_t *stack_size)
{
  *task_tcb = &s_idle_task_tcb;
  *task_stack = s_idle_task_stack;
  *stack_size = IDLE_TASK_STACK_WORDS;
}

static void SafeHalt(void)
{
  __disable_irq();
  BSP_FanWrite(false);
  BSP_LedWrite(false);
  for (;;)
  {
    __NOP();
  }
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *task_name)
{
  (void)task;
  (void)task_name;
  SafeHalt();
}

void vApplicationAssertHook(const char *file, int line)
{
  (void)file;
  (void)line;
  SafeHalt();
}
