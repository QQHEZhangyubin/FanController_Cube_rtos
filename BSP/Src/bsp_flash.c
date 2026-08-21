#include "bsp_flash.h"

#include "app_config.h"
#include "stm32f1xx_hal.h"

#define FLASH_PAGE_HALFWORD_COUNT (APP_FLASH_PAGE_SIZE_BYTES / sizeof(uint16_t))

static uint16_t s_flash_page_buffer[FLASH_PAGE_HALFWORD_COUNT];

static bool BSP_FlashRangeIsValid(uint32_t address, size_t halfword_count)
{
  const uint32_t page_end =
      APP_FLASH_PAGE_ADDRESS + APP_FLASH_PAGE_SIZE_BYTES;
  size_t byte_count;

  if (halfword_count > FLASH_PAGE_HALFWORD_COUNT)
  {
    return false;
  }

  byte_count = halfword_count * sizeof(uint16_t);

  if ((address & 1U) != 0U)
  {
    return false;
  }

  if ((address < APP_FLASH_PAGE_ADDRESS) || (address > page_end))
  {
    return false;
  }

  return (byte_count <= APP_FLASH_PAGE_SIZE_BYTES) &&
         (address <= (page_end - byte_count));
}

bool BSP_FlashReadHalfWords(uint32_t address, uint16_t *data,
                            size_t halfword_count)
{
  size_t index;

  if ((halfword_count > 0U) && (data == NULL))
  {
    return false;
  }

  if (!BSP_FlashRangeIsValid(address, halfword_count))
  {
    return false;
  }

  for (index = 0U; index < halfword_count; ++index)
  {
    data[index] = *(const volatile uint16_t *)address;
    address += sizeof(uint16_t);
  }

  return true;
}

bool BSP_FlashUpdateHalfWords(uint32_t address, const uint16_t *data,
                              size_t halfword_count)
{
  FLASH_EraseInitTypeDef erase = {0};
  uint32_t page_error = 0U;
  size_t destination_index;
  size_t index;
  bool unchanged = true;
  bool success = true;

  if ((halfword_count > 0U) && (data == NULL))
  {
    return false;
  }

  if (!BSP_FlashRangeIsValid(address, halfword_count))
  {
    return false;
  }

  if (halfword_count == 0U)
  {
    return true;
  }

  destination_index =
      (address - APP_FLASH_PAGE_ADDRESS) / sizeof(uint16_t);

  if (!BSP_FlashReadHalfWords(APP_FLASH_PAGE_ADDRESS, s_flash_page_buffer,
                              FLASH_PAGE_HALFWORD_COUNT))
  {
    return false;
  }

  for (index = 0U; index < halfword_count; ++index)
  {
    if (s_flash_page_buffer[destination_index + index] != data[index])
    {
      unchanged = false;
    }
    s_flash_page_buffer[destination_index + index] = data[index];
  }

  if (unchanged)
  {
    return true;
  }

  if (HAL_FLASH_Unlock() != HAL_OK)
  {
    return false;
  }

  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR |
                         FLASH_FLAG_WRPERR);

  erase.TypeErase = FLASH_TYPEERASE_PAGES;
  erase.PageAddress = APP_FLASH_PAGE_ADDRESS;
  erase.NbPages = 1U;

  if (HAL_FLASHEx_Erase(&erase, &page_error) != HAL_OK)
  {
    success = false;
  }

  for (index = 0U; success && (index < FLASH_PAGE_HALFWORD_COUNT); ++index)
  {
    if (s_flash_page_buffer[index] == UINT16_MAX)
    {
      continue;
    }

    if (HAL_FLASH_Program(
            FLASH_TYPEPROGRAM_HALFWORD,
            APP_FLASH_PAGE_ADDRESS + (index * sizeof(uint16_t)),
            s_flash_page_buffer[index]) != HAL_OK)
    {
      success = false;
    }
  }

  if (HAL_FLASH_Lock() != HAL_OK)
  {
    success = false;
  }

  if (!success)
  {
    return false;
  }

  for (index = 0U; index < halfword_count; ++index)
  {
    const uint16_t written =
        *(const volatile uint16_t *)(address + (index * sizeof(uint16_t)));

    if (written != data[index])
    {
      return false;
    }
  }

  return true;
}
