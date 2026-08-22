#ifndef APP_LED_H
#define APP_LED_H

#include <stdbool.h>
#include <stdint.h>

#define APP_LED_MAX_BRIGHTNESS 10U

void AppLed_Init(void);
void AppLed_SetBrightness(uint8_t brightness);
void AppLed_SetBlinkPhase(bool enabled);
void AppLed_ToggleBlinkPhase(void);
void AppLed_On100usTick(void);

#endif /* APP_LED_H */
