# FanController_RTOS 工程维护说明

本工程的 FreeRTOS 接入由工程手工管理，不是 CubeMX 生成的 CMSIS-RTOS 工程。不要在未审查差异的情况下直接执行 CubeMX 全量重新生成。

当前内核只 vendor 了 `Middlewares/Third_Party/FreeRTOS-Kernel` 中的 `tasks.c`、`list.c`、`queue.c`、公共头文件和 GCC Cortex-M3 port；禁止加入 `heap_x.c` 或 `timers.c`。来源版本记录在 `VENDOR_VERSION.md`。

重新生成后必须检查并保留：

- `Core/Inc/FreeRTOSConfig.h` 的全静态分配、中断优先级和 SVC/PendSV/SysTick 异常映射。
- `App/Src/app_rtos.c`、`App/Inc/app_rtos.h` 的静态 AppTask、LogTask、Idle 内存和日志队列。
- `Core/Src/stm32f1xx_hal_timebase_tim.c` 的 TIM4 1 ms HAL tick；SysTick 仅供 FreeRTOS 使用。
- `Core/Src/stm32f1xx_it.c` 中不定义 SVC/PendSV/SysTick，且 TIM4 IRQ 直接调用 `HAL_IncTick()`。
- `.cproject` 中 FreeRTOS source entry、两个 vendor include path，以及 63 KB `STM32F103C8TX_FLASH_APP.ld`。
- `main.c` 只创建静态 RTOS 对象并启动调度器；`AppController_Init()` 必须在 `AppTask` 开始运行后执行，避免在创建任务后、启动调度器前调用依赖中断时基的 HAL 延时；TIM2 100 us PWM 启动；TIM3 不得恢复为 DHT 调度源。
- `bsp_log.c`、`bsp_delay.c`、`app_timer.c` 的RTOS适配。

若必须重新生成，先备份上述文件，生成后逐项审查和恢复，再执行 Debug/Release clean build。
