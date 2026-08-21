#ifndef APP_CONTROLLER_H
#define APP_CONTROLLER_H

#include <stdbool.h>

/*
 * Initializes all application-level state and user-visible services.
 * Cube-generated peripheral initialization must be complete before this call.
 */
bool AppController_Init(void);

/* Runs one non-interrupt application iteration. */
void AppController_RunOnce(void);

#endif /* APP_CONTROLLER_H */
