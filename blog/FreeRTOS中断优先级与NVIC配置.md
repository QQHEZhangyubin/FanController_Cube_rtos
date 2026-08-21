# FreeRTOS 中断优先级、NVIC 分组与 BASEPRI 配置

本文以 STM32F103（Cortex-M3）和 FreeRTOS 为例，说明以下问题：

- `NVIC_PRIORITYGROUP_4` 配置的到底是什么；
- 抢占优先级和子优先级分别有什么作用；
- 为什么 FreeRTOS 项目通常不使用子优先级；
- `configPRIO_BITS` 等五个 FreeRTOS 中断优先级宏有什么意义；
- HAL 使用的优先级数值和 FreeRTOS 使用的硬件优先级数值如何转换；
- 哪些中断可以调用 FreeRTOS 的 `FromISR` API。

## 1. 首先区分两种“优先级”

FreeRTOS 项目中同时存在两套完全不同的优先级：

1. **任务优先级**：用于决定哪个 FreeRTOS 任务获得 CPU，例如
   `xTaskCreateStatic()` 中的任务优先级。
2. **中断优先级**：由 Cortex-M NVIC 管理，通过
   `HAL_NVIC_SetPriority()` 配置。

本文讨论的是第二种，即 NVIC 中断优先级。

Cortex-M 的中断优先级数值与紧急程度的关系容易混淆：

```text
优先级数值越小，中断越紧急；
优先级数值越大，中断越不紧急。
```

对于 STM32F103：

```text
优先级 0  = 最高中断优先级
优先级 15 = 最低中断优先级
```

## 2. STM32F103 实现了多少个中断优先级

NVIC 为每个中断提供一个 8 位优先级寄存器，但 Cortex-M 允许芯片厂商只实现
其中一部分高位。STM32F103 实现了 4 位：

```text
bit 7 6 5 4 | bit 3 2 1 0
有效优先级   | 未实现
```

因此 STM32F103 共有：

```text
2^4 = 16 个中断优先级
```

HAL/CMSIS 接口使用的逻辑优先级范围为：

```text
0～15
```

这也是下面配置的来源：

```c
#define configPRIO_BITS 4
```

`configPRIO_BITS` 应当与 CMSIS 设备头文件中的 `__NVIC_PRIO_BITS` 一致。

## 3. 优先级分组配置了什么

下面的代码并没有给某个具体中断设置优先级：

```c
HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
```

它设置的是一个全局规则：把已经实现的 4 个优先级位如何划分为：

- 抢占优先级；
- 子优先级，也叫响应优先级。

在 STM32 HAL 的命名中，`NVIC_PRIORITYGROUP_4` 表示：

| 类型 | 位数 | 范围 |
| --- | ---: | ---: |
| 抢占优先级 | 4 位 | 0～15 |
| 子优先级 | 0 位 | 只能是 0 |

因此它的结构是：

```text
[ P P P P ]
```

4 位全部用于抢占优先级，没有子优先级。

具体中断的优先级仍然要另外设置：

```c
HAL_NVIC_SetPriority(TIM2_IRQn, 5, 0);
HAL_NVIC_SetPriority(USART1_IRQn, 6, 0);

HAL_NVIC_EnableIRQ(TIM2_IRQn);
HAL_NVIC_EnableIRQ(USART1_IRQn);
```

这里 TIM2 的优先级数值为 5，USART1 为 6，所以 TIM2 可以抢占 USART1。

在 `NVIC_PRIORITYGROUP_4` 下，第三个子优先级参数没有有效位，应统一写成
`0`。

## 4. 抢占优先级和子优先级的区别

### 4.1 抢占优先级

抢占优先级决定：

> 一个中断能否打断当前正在执行的另一个中断。

例如：

```c
HAL_NVIC_SetPriority(TIM2_IRQn, 5, 0);
HAL_NVIC_SetPriority(USART1_IRQn, 6, 0);
```

TIM2 比 USART1 更紧急，所以 TIM2 可以打断 USART1。

### 4.2 子优先级

子优先级不决定抢占，只在下面这种情况下决定排队顺序：

- 多个中断已经同时处于 pending 状态；
- 它们的抢占优先级相同；
- CPU 正准备从这些 pending 中断中选择一个响应。

假设优先级字段被划分成 2 位抢占优先级和 2 位子优先级：

```text
[ P P | S S ]
```

有三个中断：

```text
中断 A：抢占优先级 1，子优先级 0
中断 B：抢占优先级 1，子优先级 1
中断 C：抢占优先级 1，子优先级 2
```

它们的抢占优先级相同，因此不能相互抢占。子优先级只负责在它们同时
pending 时决定先服务谁。

## 5. FreeRTOS 如何使用 BASEPRI

Cortex-M3 提供 `BASEPRI` 寄存器。FreeRTOS 进入内核临界区时，通常不会像
`PRIMASK` 那样关闭所有可屏蔽中断，而是给 `BASEPRI` 设置一个优先级门槛。

在本文所用配置中：

```c
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5
#define configMAX_SYSCALL_INTERRUPT_PRIORITY         0x50
```

进入临界区时，可以简化理解为：

```c
BASEPRI = 0x50;
```

此时：

```text
逻辑优先级 0～4  ：不被屏蔽，可以继续响应
逻辑优先级 5～15 ：被暂时屏蔽
```

退出临界区时，FreeRTOS 把 `BASEPRI` 恢复为 0，解除该门槛。

这样做的意义是：

- 与 FreeRTOS 内核共享数据的普通中断会在临界区期间被延迟；
- 真正紧急且完全不调用 FreeRTOS API 的中断仍然可以立即响应。

## 6. 为什么 FreeRTOS 通常不使用子优先级

严格来说，不能简单地说“`BASEPRI` 完全看不到子优先级”。`BASEPRI` 使用的是
NVIC 中编码后的优先级数值，并据此建立屏蔽门槛。

真正的问题在于：

1. FreeRTOS 关心的是中断能否抢占内核临界区；
2. 子优先级只决定相同抢占等级的 pending 中断的排队顺序；
3. 子优先级不能让两个相同抢占等级的中断相互抢占；
4. FreeRTOS 的 `BASEPRI` 配置需要一条清晰的优先级数值边界。

如果把 4 位字段拆成抢占优先级和子优先级：

```text
[ 抢占字段 | 子优先级字段 ]
```

那么一个最终编码值将同时包含两种含义。此时
`configMAX_SYSCALL_INTERRUPT_PRIORITY` 的边界不再能直接理解成一个简单的
抢占优先级编号，还必须同时考虑：

- 当前 NVIC 分组；
- 抢占优先级占几位；
- 子优先级占几位；
- HAL 把两个参数编码后得到什么数值；
- 编码值位于 FreeRTOS 屏蔽门槛的哪一侧。

这会增加配置错误的可能性，却没有给 FreeRTOS 的临界区保护带来明显收益。

因此 Cortex-M + FreeRTOS 项目通常采用：

```c
HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
```

也就是把全部优先级位用于抢占优先级，并把所有
`HAL_NVIC_SetPriority()` 的第三个参数设置为 0。

这不是说 FreeRTOS 在理论上绝对禁止子优先级，而是：

> 全部使用抢占优先级，可以让 FreeRTOS API 调用边界、BASEPRI 屏蔽边界和
> HAL 中断优先级数值保持一一对应，是最清晰、最不容易出错的方案。

## 7. 五个 FreeRTOS 优先级宏

项目中的配置如下：

```c
#define configPRIO_BITS                          4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY  15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5

#define configKERNEL_INTERRUPT_PRIORITY \
    (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << \
     (8 - configPRIO_BITS))

#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
    (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << \
     (8 - configPRIO_BITS))
```

这五个宏分成两层：

| 层次 | 宏 | 表示方式 |
| --- | --- | --- |
| HAL/库层 | `configLIBRARY_LOWEST_INTERRUPT_PRIORITY` | 未移位的 0～15 |
| HAL/库层 | `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY` | 未移位的 0～15 |
| FreeRTOS/硬件层 | `configKERNEL_INTERRUPT_PRIORITY` | 已移到优先级寄存器高位 |
| FreeRTOS/硬件层 | `configMAX_SYSCALL_INTERRUPT_PRIORITY` | 已移到优先级寄存器高位 |

`configPRIO_BITS` 是这两种表示方式之间的转换依据。

### 7.1 `configPRIO_BITS`

```c
#define configPRIO_BITS 4
```

表示芯片实现了 4 个 NVIC 优先级位，因此逻辑优先级范围为 0～15。

### 7.2 `configLIBRARY_LOWEST_INTERRUPT_PRIORITY`

```c
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY 15
```

表示 HAL/CMSIS 数值体系中的最低中断优先级。

它通常应当满足：

```c
configLIBRARY_LOWEST_INTERRUPT_PRIORITY =
    (1U << configPRIO_BITS) - 1U;
```

代入 4 位：

```text
(1 << 4) - 1 = 15
```

### 7.3 `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY`

```c
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5
```

它定义了允许调用 FreeRTOS 中断 API 的最高紧急程度。

因为 Cortex-M 的数值越小越紧急，所以名字中的 `MAX` 不是“最大数值”，而是：

> 允许调用 FreeRTOS API 的最高中断紧急程度。

当前允许范围为：

```text
优先级 5～15：可以调用 FreeRTOS FromISR API
优先级 0～4 ：不能调用 FreeRTOS API
```

### 7.4 `configKERNEL_INTERRUPT_PRIORITY`

```c
#define configKERNEL_INTERRUPT_PRIORITY \
    (15 << (8 - 4))
```

计算结果：

```text
15 << 4 = 0xF0
```

这是最低优先级 15 的硬件寄存器表示。FreeRTOS 用它把 PendSV、SysTick 等
内核异常设置到最低紧急程度，让任务切换等待更紧急的外设中断执行完毕。

### 7.5 `configMAX_SYSCALL_INTERRUPT_PRIORITY`

```c
#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
    (5 << (8 - 4))
```

计算结果：

```text
5 << 4 = 0x50
```

这是逻辑优先级 5 的硬件表示，主要用于设置 `BASEPRI`，形成 FreeRTOS 临界区
的中断屏蔽边界。

## 8. 为什么要左移

STM32F103 的优先级寄存器虽然宽 8 位，但只实现最高 4 位：

```text
逻辑优先级 5 = 二进制 0101
```

写入 NVIC 寄存器时应位于高 4 位：

```text
0101 0000 = 0x50
```

因此转换公式为：

```c
硬件优先级 = 逻辑优先级 << (8 - configPRIO_BITS)
```

当前左移位数为：

```text
8 - 4 = 4
```

常用值的映射如下：

| HAL 逻辑优先级 | NVIC/FreeRTOS 硬件值 |
| ---: | ---: |
| 0 | `0x00` |
| 1 | `0x10` |
| 4 | `0x40` |
| 5 | `0x50` |
| 6 | `0x60` |
| 15 | `0xF0` |

## 9. 两套数值分别在哪里使用

HAL 会负责移位，所以调用 HAL 接口时使用未移位的逻辑值：

```c
HAL_NVIC_SetPriority(USART1_IRQn, 5, 0);
HAL_NVIC_SetPriority(TIM2_IRQn, 6, 0);
```

不要把已经移位的 FreeRTOS 硬件值直接传给 HAL：

```c
/* 错误：0x50 已经是硬件表示，HAL 还会再次处理它。 */
HAL_NVIC_SetPriority(USART1_IRQn,
                     configMAX_SYSCALL_INTERRUPT_PRIORITY,
                     0);
```

FreeRTOS 内核直接操作 NVIC/BASEPRI 时，使用已经移位的值：

```text
configKERNEL_INTERRUPT_PRIORITY      = 0xF0
configMAX_SYSCALL_INTERRUPT_PRIORITY = 0x50
```

## 10. 中断能否调用 FreeRTOS API

在当前配置中，中断分成两类。

### 10.1 优先级 0～4

```c
HAL_NVIC_SetPriority(EXTI0_IRQn, 3, 0);
```

特点：

- 比 `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY` 更紧急；
- FreeRTOS 临界区不会屏蔽它；
- 不得调用任何 FreeRTOS API，包括 `FromISR` API；
- 适合极低延迟、完全独立于 RTOS 内核的中断。

### 10.2 优先级 5～15

```c
HAL_NVIC_SetPriority(USART1_IRQn, 5, 0);
HAL_NVIC_SetPriority(TIM2_IRQn, 6, 0);
```

特点：

- 在 FreeRTOS 临界区期间可能被暂时屏蔽；
- 可以调用 FreeRTOS 专门提供的 `FromISR` API；
- 不能在 ISR 中调用普通任务版本 API。

正确示例：

```c
BaseType_t higher_priority_task_woken = pdFALSE;

xQueueSendFromISR(queue_handle,
                  &value,
                  &higher_priority_task_woken);

portYIELD_FROM_ISR(higher_priority_task_woken);
```

错误示例：

```c
/* ISR 中不能调用任务版本。 */
xQueueSend(queue_handle, &value, 0);
```

## 11. 五个宏的整体关系

```text
STM32F103 实现 4 位优先级
              │
              ▼
configPRIO_BITS = 4
              │
              ├── 最低优先级 = 15
              │      │
              │      ├── HAL 格式：configLIBRARY_LOWEST... = 15
              │      └── 硬件格式：configKERNEL... = 15 << 4 = 0xF0
              │
              └── FreeRTOS API 边界 = 5
                     │
                     ├── HAL 格式：configLIBRARY_MAX_SYSCALL... = 5
                     └── 硬件格式：configMAX_SYSCALL... = 5 << 4 = 0x50
```

最终得到三个区域：

```text
优先级数值      0──────4 | 5────────────14 | 15
中断紧急程度    高                         低

FreeRTOS API    禁止      允许 FromISR       允许 FromISR
临界区屏蔽      不屏蔽    屏蔽               屏蔽
典型用途        极紧急ISR 普通外设ISR        PendSV/SysTick
```

宏之间应满足：

```c
0 < configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY
  <= configLIBRARY_LOWEST_INTERRUPT_PRIORITY
```

当前配置满足：

```text
0 < 5 <= 15
```

`configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY` 不能设置为 0，因为
`BASEPRI = 0` 表示解除优先级屏蔽，无法形成 FreeRTOS 所需的临界区保护。

## 12. 完整配置示例

```c
/* FreeRTOSConfig.h */
#define configPRIO_BITS                          4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY  15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5

#define configKERNEL_INTERRUPT_PRIORITY \
    (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << \
     (8 - configPRIO_BITS))

#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
    (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << \
     (8 - configPRIO_BITS))
```

```c
/* 全部 4 位用于抢占优先级。 */
HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);

/* 极高优先级，不能调用 FreeRTOS API。 */
HAL_NVIC_SetPriority(EXTI0_IRQn, 3, 0);
HAL_NVIC_EnableIRQ(EXTI0_IRQn);

/* 可以调用 FromISR API。 */
HAL_NVIC_SetPriority(USART1_IRQn, 5, 0);
HAL_NVIC_EnableIRQ(USART1_IRQn);

HAL_NVIC_SetPriority(TIM2_IRQn, 6, 0);
HAL_NVIC_EnableIRQ(TIM2_IRQn);
```

## 13. 常见错误

### 13.1 忘记给中断设置优先级

Cortex-M 中断的默认优先级通常是 0，也就是最高紧急程度。未配置的中断如果
调用 FreeRTOS API，可能破坏内核数据。

### 13.2 在高优先级中断中调用 `FromISR` API

优先级 0～4 不会被 FreeRTOS 的 `BASEPRI` 临界区屏蔽，因此不能访问可能正被
内核修改的数据结构。

### 13.3 在 ISR 中调用普通 FreeRTOS API

ISR 必须调用名称带 `FromISR` 的版本，不能调用可能阻塞的任务版本。

### 13.4 把 `0x50` 传给 HAL

HAL 接口需要的是逻辑值 5，不是硬件值 `0x50`。

### 13.5 改变优先级分组

如果某个库在初始化过程中重新设置 NVIC priority grouping，原来的 FreeRTOS
优先级边界可能不再具有预期含义。完成基础库初始化后，应确保最终分组仍为：

```c
HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
```

### 13.6 数值方向理解反了

必须始终记住：

```text
0 最紧急，15 最不紧急。
```

## 14. 总结

对于 STM32F103 + FreeRTOS，可以记住以下规则：

1. STM32F103 实现 4 个 NVIC 优先级位，共 16 级。
2. 使用 `NVIC_PRIORITYGROUP_4`，全部 4 位作为抢占优先级。
3. 子优先级统一设置为 0。
4. HAL 使用 0～15 的未移位逻辑值。
5. FreeRTOS 内核使用左移后的硬件值。
6. `configKERNEL_INTERRUPT_PRIORITY = 0xF0`，对应最低优先级 15。
7. `configMAX_SYSCALL_INTERRUPT_PRIORITY = 0x50`，对应 API 边界 5。
8. 优先级 0～4 不得调用 FreeRTOS API。
9. 优先级 5～15 可以调用 `FromISR` API。
10. ISR 中只能调用 `FromISR` 版本，不能调用普通任务 API。

## 参考资料

- [FreeRTOS：Running the RTOS on an ARM Cortex-M Core](https://www.freertos.org/Documentation/02-Kernel/03-Supported-devices/04-Demos/ARM-Cortex/RTOS-Cortex-M3-M4)
- [Arm：Cutting through the confusion with Cortex-M interrupt priorities](https://developer.arm.com/community/arm-community-blogs/b/embedded-and-microcontrollers-blog/posts/cutting-through-the-confusion-with-arm-cortex-m-interrupt-priorities)
