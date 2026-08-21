#ifndef BSP_FLASH_H
#define BSP_FLASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool BSP_FlashReadHalfWords(uint32_t address, uint16_t *data,
                            size_t halfword_count);
bool BSP_FlashUpdateHalfWords(uint32_t address, const uint16_t *data,
                              size_t halfword_count);

#endif /* BSP_FLASH_H */
