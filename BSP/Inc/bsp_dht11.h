#ifndef BSP_DHT11_H
#define BSP_DHT11_H

#include <stdbool.h>
#include <stdint.h>

bool BSP_DHT11_Init(void);
bool BSP_DHT11_Read(uint8_t *temperature_c, uint8_t *humidity_percent);

#endif /* BSP_DHT11_H */
