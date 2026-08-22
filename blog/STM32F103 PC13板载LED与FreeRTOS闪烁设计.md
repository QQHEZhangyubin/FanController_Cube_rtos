# STM32F103 PC13 板载 LED 与 FreeRTOS 闪烁设计

## 1. 需求说明

计划在当前项目中增加一个 LED 状态指示功能：

- 使用 STM32F103C8T6 开发板的 PC13 板载 LED；
- PC13 板载 LED 为低电平点亮；
- LED 初始保持熄灭；
- 每隔 500 ms 翻转一次状态；
- LED 点亮 500 ms、熄灭 500 ms，完整闪烁周期为 1 s；
- 使用 FreeRTOS 任务实现，不占用新的硬件定时器。

本文记录 GPIO 参数选择、CubeMX 配置、FreeRTOS 实现方案以及工程重新生成时的注意事项。

## 2. PC13 板载 LED 的工作方式

常见 STM32F103C8T6 Blue Pill 开发板将 LED 和限流电阻连接在 3.3 V 与 PC13 之间。因此，PC13 主要通过灌电流驱动 LED：

| PC13 输出 | LED 状态 |
| --- | --- |
| 高电平 | 熄灭 |
| 低电平 | 点亮 |

这属于低电平有效设计。初始化 GPIO 前应先把输出数据寄存器设置为高电平，再将 PC13 切换为输出模式，以减少初始化过程中的短暂闪烁。

## 3. CubeMX 推荐配置

PC13 推荐配置如下：

```text
Signal       : GPIO_Output
GPIO label   : LED
Output level : High
Output type  : Push-Pull
Pull-up/down : No pull-up and no pull-down
Speed        : Low
```

### 3.1 为什么使用推挽输出

推挽输出能够主动输出高电平和低电平：

- 输出高电平时关闭 LED；
- 输出低电平时点亮 LED。

它不依赖额外上拉电阻，适合直接控制带有限流电阻的板载 LED。此处不需要使用开漏输出。

### 3.2 为什么不配置内部上拉或下拉

PC13 处于推挽输出模式后，引脚电平已经由输出驱动电路确定，不存在普通输入引脚的悬空问题，因此不需要内部上下拉。

额外配置上下拉没有实际收益，还可能产生不必要的内部电流：

- 输出低电平时，内部上拉会与输出驱动形成额外电流路径；
- 输出高电平时，内部下拉会与输出驱动形成额外电流路径。

上下拉更适用于以下场景：

- 按键等数字输入需要确定默认状态；
- 开漏输出需要上拉；
- 输入引脚在外部信号未连接时需要避免悬空。

因此，板载 LED 的推挽输出应选择 `No Pull`。

### 3.3 为什么选择低速

STM32 GPIO 的速度配置描述的是输出边沿速度和驱动能力，不是应用层的 LED 闪烁频率。

STM32F1 系列常见的输出速度等级为：

| CubeMX 配置 | 典型最大输出速度 |
| --- | ---: |
| Low | 2 MHz |
| Medium | 10 MHz |
| High | 50 MHz |

LED 每 500 ms 才翻转一次，GPIO 实际只需处理约 1 Hz 的状态变化。即使选择 2 MHz 低速档，也已经远高于需求。

低速输出还具有以下优点：

- 降低电磁干扰；
- 减少切换瞬间的电流尖峰；
- 减少线路过冲和振铃；
- 更符合 PC13、PC14、PC15 驱动能力受限的特点。

因此，LED 这类低频负载没有必要使用中速或高速 GPIO。

## 4. 软件分层设计

建议保持当前项目的分层方式：

```text
CubeMX/Core GPIO 配置
        ↓
BSP LED 写入与翻转接口
        ↓
FreeRTOS 静态 LED 任务
```

### 4.1 Core 层

CubeMX 生成的 GPIO 配置应完成：

- 启用 GPIOC 外设时钟；
- 定义 `LED_Pin` 和 `LED_GPIO_Port`；
- 预置 PC13 为高电平；
- 将 PC13 配置为低速推挽输出、无上下拉。

预期涉及：

- `FanController_RTOS.ioc`
- `Core/Inc/main.h`
- `Core/Src/gpio.c`

### 4.2 BSP 层

建议在 `BSP/Inc/bsp_gpio.h` 中提供 LED 接口，并在接口内部处理低电平有效逻辑：

```c
static inline void BSP_LedWrite(bool enabled)
{
  HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin,
                    enabled ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static inline void BSP_LedToggle(void)
{
  HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
}
```

业务代码只表达“打开、关闭、翻转 LED”，不需要关心实际有效电平。

### 4.3 FreeRTOS 层

当前项目采用全静态分配，并且未启用 FreeRTOS 软件定时器。建议增加一个独立静态任务：

- 栈大小：128 words；
- 任务优先级：1；
- 使用 `xTaskCreateStatic()` 创建；
- 每次延时 500 ms 后翻转 LED。

任务核心逻辑为：

```c
static void LedTask(void *argument)
{
  (void)argument;

  for (;;)
  {
    vTaskDelay(pdMS_TO_TICKS(500U));
    BSP_LedToggle();
  }
}
```

这样不需要增加硬件定时器、中断或 FreeRTOS 软件定时器，也不会阻塞已有的 `AppTask`。

使用 `vTaskDelay()` 时，任务每次从实际恢复运行的时间继续计算下一次延时，长期运行可能存在很小的累计漂移。LED 仅作为状态指示时通常无需更高精度。如果以后需要严格固定周期，可以启用并使用 `xTaskDelayUntil()`。

## 5. CubeMX 重新生成代码的风险

当前工程的 FreeRTOS 为手工集成，并非 CubeMX 生成的 CMSIS-RTOS 工程。CubeMX 可以用于配置 PC13，但重新生成后必须审查代码差异。

通常不会被 CubeMX 管理的文件包括：

- `App/` 下的业务和 RTOS 封装；
- `BSP/` 下的板级接口；
- `Assets/` 下的字体和图片资源。

可能被重新生成或修改的内容包括：

- `Core/Inc/main.h`
- `Core/Src/gpio.c`
- `Core/Src/main.c`
- `Core/Src/stm32f1xx_it.c`
- `.cproject`
- HAL 时基及其他外设初始化文件

操作前应确保已有功能已提交到 Git。生成代码时应启用 `Keep User Code when re-generating`，并且不要在 CubeMX 中重新启用或重新配置 FreeRTOS。

生成后重点检查：

1. FreeRTOS 源码目录和 include 路径是否仍然存在；
2. 链接脚本是否仍为 `STM32F103C8TX_FLASH_APP.ld`；
3. HAL 1 ms 时基是否仍由 TIM4 提供；
4. SysTick 是否仍专用于 FreeRTOS；
5. SVC、PendSV、SysTick 异常映射是否保持不变；
6. `main.c` 是否仍然创建静态 RTOS 对象并启动调度器；
7. `AppController_Init()` 是否仍在调度器启动后的 `AppTask` 中执行。

对于本次 PC13 配置，理想情况下主要差异应集中在 `.ioc`、`main.h` 和 `gpio.c`。

## 6. 验证要点

实现后应完成以下验证：

1. 上电初始化期间 LED 不出现异常常亮；
2. 调度器启动约 500 ms 后 LED 第一次翻转；
3. LED 点亮 500 ms、熄灭 500 ms；
4. LCD 显示和按键操作保持正常；
5. DHT11 读取不受影响；
6. 风扇软件 PWM 不受影响；
7. UART 日志任务保持正常；
8. Debug 和 Release 配置均能完成 clean build。

## 7. 总结

PC13 板载 LED 是低电平有效的低频负载，推荐使用低速推挽输出、无内部上下拉，并以高电平作为初始状态。软件上使用独立的 FreeRTOS 静态任务，每隔 500 ms 调用一次 GPIO 翻转接口，即可在不增加硬件定时器的情况下实现稳定闪烁。

由于当前工程包含手工维护的 FreeRTOS、HAL 时基和链接配置，CubeMX 重新生成代码后必须通过 Git 差异逐项审查，不能直接覆盖后提交。
