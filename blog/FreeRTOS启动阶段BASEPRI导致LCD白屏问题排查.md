# FreeRTOS 启动阶段 BASEPRI 导致 LCD 白屏问题排查

## 1. 问题背景

当前有两个功能基本一致的 STM32F103 工程：

- 裸机工程：`FanController_Cube`；
- FreeRTOS 工程：`rtos`。

裸机工程烧录后能够正常显示并运行，FreeRTOS 工程烧录后 LCD 背光亮起，
但屏幕保持白色，程序没有进入预期的工作状态。

通过对两个工程的启动流程、LCD 初始化、FreeRTOS 任务创建、HAL 时基和中断
优先级进行对比，可以确认 RTOS 工程中存在一条确定的启动阻塞路径：

> 在创建 FreeRTOS 任务之后、启动调度器之前执行 LCD 初始化，会使 LCD 初始化
> 中的 `HAL_Delay()` 因 TIM4 中断被 `BASEPRI` 屏蔽而永久等待。

这个问题与照片中的“背光亮但 LCD 白屏”现象完全吻合。

## 2. 排查结论

问题的核心不是 LCD 驱动代码本身，也不是任务没有获得调度，而是下面这个启动
顺序：

```text
BSP_DelayMs(500)
    ↓
AppRTOS_CreateObjects
    ↓
xTaskCreateStatic
    ↓
FreeRTOS 设置 BASEPRI = 0x50
    ↓
AppController_Init
    ↓
BSP_LCD_Init
    ↓
LCD_RST 拉低
    ↓
BSP_DelayMs(100)
    ↓
HAL_Delay(100)
    ↓
TIM4 中断被 BASEPRI 屏蔽，uwTick 不再递增
    ↓
程序永久停在 HAL_Delay，调度器永远无法启动
```

LCD 复位引脚在延时前已经被拉低，因此程序卡住时 LCD 会一直处于复位状态。
如果 LCD 背光由独立引脚或电源控制，就会出现背光亮、屏幕全白的现象。

## 3. `main()` 中的启动顺序

RTOS 工程在 `Core/Src/main.c` 中的关键代码如下：

```c
BSP_Log_Init(&huart1);
(void)BSP_Log_Write("[BOOT] FanController starting");
BSP_Delay_Init();
BSP_DelayMs(500U);

if (!AppRTOS_CreateObjects())
{
  Error_Handler();
}

if (!AppController_Init())
{
  Error_Handler();
}

vTaskStartScheduler();
Error_Handler();
```

这里需要特别注意三个调用的顺序：

```text
AppRTOS_CreateObjects()
        ↓
AppController_Init()
        ↓
vTaskStartScheduler()
```

`AppRTOS_CreateObjects()` 已经开始调用 FreeRTOS 内核 API，但是
`vTaskStartScheduler()` 还没有执行。`AppController_Init()` 正好被放在了这个特殊
时间窗口内。

## 4. 为什么最开始的 500 ms 延时能够完成

下面的延时发生在创建 FreeRTOS 对象之前：

```c
BSP_DelayMs(500U);
```

此时调度器尚未运行，`BSP_DelayMs()` 会调用 `HAL_Delay()`：

```c
void BSP_DelayMs(uint32_t milliseconds)
{
  if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
  {
    if (milliseconds > 0U)
    {
      vTaskDelay(pdMS_TO_TICKS(milliseconds));
    }
  }
  else
  {
    HAL_Delay(milliseconds);
  }
}
```

在这个时间点还没有执行过 `xTaskCreateStatic()`，`BASEPRI` 没有被 FreeRTOS 设置
为临界区门槛，TIM4 中断可以正常执行，因此 `uwTick` 会继续递增，500 ms 延时
能够正常结束。

这也说明问题不是 TIM4 完全没有启动。如果 TIM4 从一开始就没有产生中断，程序
应该首先卡在这次 500 ms 延时，而不会继续执行到任务创建和 LCD 初始化。

## 5. 创建任务为什么会改变 `BASEPRI`

### 5.1 应用层创建静态任务

`App/Src/app_rtos.c` 中创建了两个静态任务：

```c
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
```

即使只创建一个任务，也足以触发本问题。

### 5.2 `xTaskCreateStatic()` 修改任务就绪链表

FreeRTOS 的 `xTaskCreateStatic()` 最终会调用：

```c
prvAddNewTaskToReadyList(pxNewTCB);
```

修改任务就绪链表时，FreeRTOS 使用临界区保护内核数据：

```c
static void prvAddNewTaskToReadyList(TCB_t *pxNewTCB)
{
  taskENTER_CRITICAL();
  {
    /* 修改任务数量、当前任务和就绪链表。 */
  }
  taskEXIT_CRITICAL();
}
```

在 Cortex-M3 移植层中，`taskENTER_CRITICAL()` 最终调用
`vPortEnterCritical()`：

```c
void vPortEnterCritical(void)
{
  portDISABLE_INTERRUPTS();
  uxCriticalNesting++;
  /* ... */
}
```

这里的 `portDISABLE_INTERRUPTS()` 不是通过 `PRIMASK` 关闭所有中断，而是设置
`BASEPRI`：

```c
portFORCE_INLINE static void vPortRaiseBASEPRI(void)
{
  uint32_t ulNewBASEPRI;

  __asm volatile
  (
    "mov %0, %1       \n"
    "msr basepri, %0  \n"
    "isb              \n"
    "dsb              \n"
    : "=r" (ulNewBASEPRI)
    : "i" (configMAX_SYSCALL_INTERRUPT_PRIORITY)
    : "memory"
  );
}
```

因此，一旦 `xTaskCreateStatic()` 进入临界区，处理器就会执行：

```text
BASEPRI = configMAX_SYSCALL_INTERRUPT_PRIORITY
```

## 6. 为什么退出临界区后 `BASEPRI` 没有恢复为 0

这是本问题最容易忽略的地方。

当前 Cortex-M3 FreeRTOS 移植层把临界区嵌套计数初始化为一个特殊值：

```c
static UBaseType_t uxCriticalNesting = 0xaaaaaaaa;
```

退出临界区时的代码是：

```c
void vPortExitCritical(void)
{
  configASSERT(uxCriticalNesting);
  uxCriticalNesting--;

  if (uxCriticalNesting == 0)
  {
    portENABLE_INTERRUPTS();
  }
}
```

创建任务时，临界区计数的变化过程是：

```text
初始值：       0xAAAAAAAA
进入临界区：   0xAAAAAAAB，同时 BASEPRI 被设置为 0x50
退出临界区：   0xAAAAAAAA
```

退出后计数并不是 0，所以 `portENABLE_INTERRUPTS()` 不会执行，`BASEPRI` 也就
不会被清零。

这是 FreeRTOS Cortex-M3 移植层在调度器启动前的设计行为，不是计数溢出或代码
意外遗漏。调度器启动时，`xPortStartScheduler()` 才会执行：

```c
uxCriticalNesting = 0;
prvPortStartFirstTask();
```

第一个任务通过 SVC 恢复现场时，SVC 处理程序会把 `BASEPRI` 清零：

```asm
mov r0, #0
msr basepri, r0
```

问题在于，当前程序在调用 `vTaskStartScheduler()` 之前就已经进入了一个依赖
中断时基的阻塞延时，所以永远没有机会运行到清除 `BASEPRI` 的阶段。

## 7. `BASEPRI = 0x50` 屏蔽了哪些中断

项目的 `Core/Inc/FreeRTOSConfig.h` 配置如下：

```c
#define configPRIO_BITS                              4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY      15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5

#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
  (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << \
   (8 - configPRIO_BITS))
```

因此：

```text
configMAX_SYSCALL_INTERRUPT_PRIORITY
    = 5 << (8 - 4)
    = 5 << 4
    = 0x50
```

项目采用 `NVIC_PRIORITYGROUP_4`，STM32F103 实现了 4 个中断优先级位，所以可以
简化理解为：

| 逻辑优先级 | 紧急程度 | `BASEPRI = 0x50` 时的状态 |
| ---: | --- | --- |
| 0～4 | 更紧急 | 不被屏蔽，可以响应 |
| 5～15 | 较低 | 被屏蔽，暂时不能响应 |

需要注意，Cortex-M 的优先级数值越小，中断越紧急。

## 8. TIM4 为什么无法继续提供 HAL 时基

FreeRTOS 使用 SysTick 作为内核节拍，因此当前工程把 HAL 的 1 ms 时基迁移到了
TIM4。

`Core/Src/stm32f1xx_hal_timebase_tim.c` 中配置：

```c
#define HAL_TIMEBASE_TIM4_PRIORITY 14U

HAL_NVIC_SetPriority(TIM4_IRQn, HAL_TIMEBASE_TIM4_PRIORITY, 0U);
HAL_NVIC_EnableIRQ(TIM4_IRQn);
```

TIM4 的逻辑优先级为 14，属于 `BASEPRI = 0x50` 会屏蔽的 5～15 范围。

正常情况下，TIM4 每 1 ms 进入一次中断并调用 `HAL_IncTick()`：

```c
void TIM4_IRQHandler(void)
{
  if ((__HAL_TIM_GET_FLAG(&htim4, TIM_FLAG_UPDATE) != RESET) &&
      (__HAL_TIM_GET_IT_SOURCE(&htim4, TIM_IT_UPDATE) != RESET))
  {
    __HAL_TIM_CLEAR_IT(&htim4, TIM_IT_UPDATE);
    HAL_IncTick();
  }
}
```

但 `BASEPRI` 被设置为 `0x50` 后，TIM4 即使已经产生更新事件，也只能进入 pending
状态，CPU 不会执行 `TIM4_IRQHandler()`，所以 `uwTick` 停止递增。

## 9. `HAL_Delay()` 为什么会永久等待

HAL 的默认延时实现依赖 `HAL_GetTick()`：

```c
__weak void HAL_Delay(uint32_t Delay)
{
  uint32_t tickstart = HAL_GetTick();
  uint32_t wait = Delay;

  if (wait < HAL_MAX_DELAY)
  {
    wait += (uint32_t)(uwTickFreq);
  }

  while ((HAL_GetTick() - tickstart) < wait)
  {
  }
}
```

只要 `uwTick` 不再变化，循环条件就永远成立。

LCD 初始化时，`xTaskGetSchedulerState()` 返回
`taskSCHEDULER_NOT_STARTED`，所以 `BSP_DelayMs()` 不会调用 `vTaskDelay()`，而会
进入 `HAL_Delay()`。

因此这里形成了一个闭环：

```text
调度器没有启动
    ↓
BSP_DelayMs 使用 HAL_Delay
    ↓
HAL_Delay 依赖 TIM4 中断更新 uwTick
    ↓
TIM4 被 FreeRTOS 启动前保留的 BASEPRI 屏蔽
    ↓
HAL_Delay 无法结束
    ↓
程序无法继续执行到 vTaskStartScheduler
```

## 10. 为什么最终表现为 LCD 白屏

`BSP_LCD_Init()` 的开头是：

```c
LCD_PIN_HIGH(LCD_CS_GPIO_Port, LCD_CS_Pin);
LCD_PIN_HIGH(LCD_SCL_GPIO_Port, LCD_SCL_Pin);
LCD_PIN_HIGH(LCD_SDA_GPIO_Port, LCD_SDA_Pin);

LCD_PIN_LOW(LCD_RST_GPIO_Port, LCD_RST_Pin);
BSP_DelayMs(100U);
LCD_PIN_HIGH(LCD_RST_GPIO_Port, LCD_RST_Pin);
```

程序卡在第一次 `BSP_DelayMs(100U)` 时：

- LCD_RST 已经被拉低；
- LCD_RST 还没有被重新拉高；
- 睡眠退出命令 `0x11` 还没有发送；
- LCD 控制器初始化命令还没有发送；
- 主界面绘制函数还没有执行；
- `vTaskStartScheduler()` 还没有执行。

所以屏幕无法显示 UI。背光电路仍然上电，最终就表现为白屏。

## 11. 为什么裸机工程没有这个问题

裸机工程不会在 LCD 初始化之前调用 `xTaskCreateStatic()`，也没有 FreeRTOS 内核
临界区在调度器启动前保留 `BASEPRI` 的过程。

因此 LCD 初始化中的毫秒延时可以继续获得 HAL 时基，复位、退出睡眠、寄存器
配置和界面绘制能够依次完成。

对比两个工程后，GPIO、LCD 驱动、主要 UI 代码并不是造成现象差异的关键；真正
改变运行条件的是 RTOS 工程的初始化顺序和 FreeRTOS 临界区行为。

## 12. 使用 STM32CubeIDE 验证结论

在不修改业务逻辑的情况下，可以通过调试器验证这个结论。

### 12.1 推荐断点

依次设置以下断点：

1. `AppRTOS_CreateObjects()` 返回之后；
2. `BSP_LCD_Init()`；
3. LCD 复位拉低后的第一次 `BSP_DelayMs(100U)`；
4. `HAL_Delay()` 的 `while` 循环；
5. `vTaskStartScheduler()`；
6. `TIM4_IRQHandler()`。

### 12.2 预期观察结果

程序暂停在 `HAL_Delay()` 循环时，预计可以看到：

| 检查项 | 预期结果 |
| --- | --- |
| 程序计数器 PC | 位于 `HAL_Delay()` 的等待循环 |
| `uwTick` | 连续观察时数值不变化 |
| `BASEPRI` | `0x50` |
| TIM4 `SR.UIF` | 很可能已经置位 |
| TIM4 NVIC 状态 | pending，但不能进入处理函数 |
| LCD_RST | 低电平 |
| `vTaskStartScheduler()` 断点 | 始终无法命中 |
| `TIM4_IRQHandler()` 断点 | 创建任务后无法继续命中 |

如果使用串口日志，通常可以看到启动日志以及一条设置加载日志，随后不再输出。
这是因为设置加载和日志发送发生在 `BSP_LCD_Init()` 之前，而 LCD 初始化本身没有
新的日志输出。

### 12.3 直接观察 `BASEPRI`

在 STM32CubeIDE 的寄存器窗口中找到 Cortex-M3 特殊寄存器 `BASEPRI`：

```text
调用 AppRTOS_CreateObjects() 前：预计为 0x00
调用 AppRTOS_CreateObjects() 后：预计为 0x50
卡在 HAL_Delay() 时：预计仍为 0x50
```

这是验证本问题最直接的证据。

## 13. 修复方向

下面列出两个可行的修复方向。本工程最终采用了方案二：在调度器启动后，由
`AppTask` 执行 `AppController_Init()`。

### 13.1 方案一：先初始化控制器，再创建 RTOS 对象

调整为：

```text
BSP_DelayMs(500)
    ↓
AppController_Init
    ↓
AppRTOS_CreateObjects
    ↓
vTaskStartScheduler
```

优点：

- 改动较小；
- LCD 初始化期间还没有进入 FreeRTOS 启动前的临界区状态；
- 容易验证和理解。

需要注意，所有控制器初始化仍然发生在调度器启动之前，初始化中的延时属于阻塞
等待。不过系统还没有开始任务调度，这通常可以接受。

### 13.2 方案二：在应用任务内执行控制器初始化

启动流程调整为：

```text
创建 RTOS 对象
    ↓
启动调度器
    ↓
AppTask 开始运行
    ↓
AppController_Init
    ↓
AppController_RunOnce 循环
```

此时调度器已经运行，`BSP_DelayMs()` 会走下面的分支：

```c
vTaskDelay(pdMS_TO_TICKS(milliseconds));
```

优点：

- 更符合 RTOS 应用的初始化模型；
- LCD 初始化延时期间，其他任务仍然可以运行；
- 不依赖调度器启动前 HAL 延时与 FreeRTOS 临界区之间的特殊关系。

需要同时设计好初始化失败后的处理方式，避免 `AppTask` 在控制器初始化失败后仍然
进入正常运行循环。

本工程的实现是在初始化失败时关闭风扇、记录错误日志并挂起 `AppTask`。调度器和
`LogTask` 继续运行，因此已经进入日志队列的错误信息仍有机会通过串口输出。

### 13.3 不推荐的做法

不建议采用以下方式绕过问题：

- 在 `AppRTOS_CreateObjects()` 后手动把 `BASEPRI` 清零；
- 直接修改 FreeRTOS 移植层的 `uxCriticalNesting` 初始值；
- 单纯把 TIM4 优先级提升到 0～4；
- 在不了解临界区语义的情况下强制打开所有中断。

这些做法会破坏或绕开 FreeRTOS 的启动保护逻辑，并可能引入更难定位的中断与内核
数据竞争问题。

## 14. 总结

这次问题可以概括为：

> RTOS 工程在创建任务后、启动调度器前执行了依赖 HAL 中断时基的 LCD 初始化。
> FreeRTOS 创建任务时设置了 `BASEPRI = 0x50`，调度器启动前没有清除该门槛，
> 导致优先级为 14 的 TIM4 时基中断无法响应。`HAL_Delay()` 因 `uwTick` 停止
> 递增而永久等待，LCD 复位引脚保持低电平，最终表现为背光亮但屏幕白屏。

这个案例说明，在 Cortex-M + FreeRTOS 项目中，不仅要关注调度器运行后的任务和
中断关系，还要特别关注：

- 调度器启动前是否调用了 FreeRTOS API；
- 调用 FreeRTOS API 后是否继续使用依赖中断的 HAL 阻塞函数；
- HAL 时基中断是否位于 `BASEPRI` 的屏蔽范围内；
- 外设初始化应当放在创建任务之前，还是放到任务内部执行。

理解这段启动时间窗口，有助于排查 LCD、串口、传感器以及其他依赖 `HAL_Delay()`
或 HAL 超时机制的初始化卡死问题。
