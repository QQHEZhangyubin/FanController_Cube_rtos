#ifndef BSP_DELAY_H
#define BSP_DELAY_H

#include <stdint.h>

void BSP_Delay_Init(void);
void BSP_DelayUs(uint32_t microseconds);
void BSP_DelayMs(uint32_t milliseconds);

#endif /* BSP_DELAY_H */
