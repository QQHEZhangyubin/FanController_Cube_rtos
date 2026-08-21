#ifndef APP_FAN_H
#define APP_FAN_H

#include <stdint.h>

#define APP_FAN_MAX_GEAR 10U

void AppFan_Init(void);
void AppFan_SetGear(uint8_t gear);
uint8_t AppFan_GetGear(void);
void AppFan_On100usTick(void);

#endif /* APP_FAN_H */
