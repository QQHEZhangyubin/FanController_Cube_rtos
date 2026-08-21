#ifndef APP_TIMER_H
#define APP_TIMER_H

#include <stdint.h>

void AppTimer_Init(void);

/*
 * The sequence advances once per one-second refresh request. Stage 4 can keep
 * its last handled value and compare it with this atomic 32-bit snapshot.
 */
uint32_t AppTimer_GetDhtRefreshSequence(void);

#endif /* APP_TIMER_H */
