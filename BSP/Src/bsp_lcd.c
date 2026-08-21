#include "bsp_lcd.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-braces"
#include "Font.h"
#pragma GCC diagnostic pop
#include "bsp_delay.h"
#include "main.h"

#include <stddef.h>

#define LCD_PIN_HIGH(port, pin) HAL_GPIO_WritePin((port), (pin), GPIO_PIN_SET)
#define LCD_PIN_LOW(port, pin)  HAL_GPIO_WritePin((port), (pin), GPIO_PIN_RESET)

static void LCD_WriteByte(uint8_t data)
{
  uint8_t bit;

  for (bit = 0U; bit < 8U; ++bit)
  {
    if ((data & 0x80U) != 0U)
    {
      LCD_PIN_HIGH(LCD_SDA_GPIO_Port, LCD_SDA_Pin);
    }
    else
    {
      LCD_PIN_LOW(LCD_SDA_GPIO_Port, LCD_SDA_Pin);
    }

    LCD_PIN_LOW(LCD_SCL_GPIO_Port, LCD_SCL_Pin);
    LCD_PIN_HIGH(LCD_SCL_GPIO_Port, LCD_SCL_Pin);
    data <<= 1U;
  }
}

static void LCD_WriteCommand(uint8_t command)
{
  LCD_PIN_LOW(LCD_CS_GPIO_Port, LCD_CS_Pin);
  LCD_PIN_LOW(LCD_RS_GPIO_Port, LCD_RS_Pin);
  LCD_WriteByte(command);
  LCD_PIN_HIGH(LCD_CS_GPIO_Port, LCD_CS_Pin);
}

static void LCD_WriteData8(uint8_t data)
{
  LCD_PIN_LOW(LCD_CS_GPIO_Port, LCD_CS_Pin);
  LCD_PIN_HIGH(LCD_RS_GPIO_Port, LCD_RS_Pin);
  LCD_WriteByte(data);
  LCD_PIN_HIGH(LCD_CS_GPIO_Port, LCD_CS_Pin);
}

static void LCD_WriteData16(uint16_t data)
{
  LCD_PIN_LOW(LCD_CS_GPIO_Port, LCD_CS_Pin);
  LCD_PIN_HIGH(LCD_RS_GPIO_Port, LCD_RS_Pin);
  LCD_WriteByte((uint8_t)(data >> 8U));
  LCD_WriteByte((uint8_t)data);
  LCD_PIN_HIGH(LCD_CS_GPIO_Port, LCD_CS_Pin);
}

static void LCD_SetRegion(uint16_t x_start, uint16_t y_start,
                          uint16_t x_end, uint16_t y_end)
{
  LCD_WriteCommand(0x2AU);
  LCD_WriteData8(0x00U);
  LCD_WriteData8((uint8_t)x_start);
  LCD_WriteData8(0x00U);
  LCD_WriteData8((uint8_t)(x_end + 2U));

  LCD_WriteCommand(0x2BU);
  LCD_WriteData8(0x00U);
  LCD_WriteData8((uint8_t)y_start);
  LCD_WriteData8(0x00U);
  LCD_WriteData8((uint8_t)(y_end + 1U));

  LCD_WriteCommand(0x2CU);
}

void BSP_LCD_Init(void)
{
  LCD_PIN_HIGH(LCD_CS_GPIO_Port, LCD_CS_Pin);
  LCD_PIN_HIGH(LCD_SCL_GPIO_Port, LCD_SCL_Pin);
  LCD_PIN_HIGH(LCD_SDA_GPIO_Port, LCD_SDA_Pin);

  LCD_PIN_LOW(LCD_RST_GPIO_Port, LCD_RST_Pin);
  BSP_DelayMs(100U);
  LCD_PIN_HIGH(LCD_RST_GPIO_Port, LCD_RST_Pin);
  BSP_DelayMs(100U);

  LCD_WriteCommand(0x11U);
  BSP_DelayMs(120U);

  LCD_WriteCommand(0xB1U);
  LCD_WriteData8(0x01U);
  LCD_WriteData8(0x2CU);
  LCD_WriteData8(0x2DU);
  LCD_WriteCommand(0xB2U);
  LCD_WriteData8(0x01U);
  LCD_WriteData8(0x2CU);
  LCD_WriteData8(0x2DU);
  LCD_WriteCommand(0xB3U);
  LCD_WriteData8(0x01U);
  LCD_WriteData8(0x2CU);
  LCD_WriteData8(0x2DU);
  LCD_WriteData8(0x01U);
  LCD_WriteData8(0x2CU);
  LCD_WriteData8(0x2DU);
  LCD_WriteCommand(0xB4U);
  LCD_WriteData8(0x07U);

  LCD_WriteCommand(0xC0U);
  LCD_WriteData8(0xA2U);
  LCD_WriteData8(0x02U);
  LCD_WriteData8(0x84U);
  LCD_WriteCommand(0xC1U);
  LCD_WriteData8(0xC5U);
  LCD_WriteCommand(0xC2U);
  LCD_WriteData8(0x0AU);
  LCD_WriteData8(0x00U);
  LCD_WriteCommand(0xC3U);
  LCD_WriteData8(0x8AU);
  LCD_WriteData8(0x2AU);
  LCD_WriteCommand(0xC4U);
  LCD_WriteData8(0x8AU);
  LCD_WriteData8(0xEEU);
  LCD_WriteCommand(0xC5U);
  LCD_WriteData8(0x0EU);

  LCD_WriteCommand(0x36U);
  LCD_WriteData8(0xA0U);

  LCD_WriteCommand(0xE0U);
  {
    static const uint8_t positive_gamma[] = {
        0x0FU, 0x1AU, 0x0FU, 0x18U, 0x2FU, 0x28U, 0x20U, 0x22U,
        0x1FU, 0x1BU, 0x23U, 0x37U, 0x60U, 0x07U, 0x02U, 0x10U};
    uint8_t i;
    for (i = 0U; i < (uint8_t)sizeof(positive_gamma); ++i)
    {
      LCD_WriteData8(positive_gamma[i]);
    }
  }

  LCD_WriteCommand(0xE1U);
  {
    static const uint8_t negative_gamma[] = {
        0x0FU, 0x1BU, 0x0FU, 0x17U, 0x33U, 0x2CU, 0x29U, 0x2EU,
        0x30U, 0x30U, 0x39U, 0x3FU, 0x00U, 0x07U, 0x03U, 0x10U};
    uint8_t i;
    for (i = 0U; i < (uint8_t)sizeof(negative_gamma); ++i)
    {
      LCD_WriteData8(negative_gamma[i]);
    }
  }

  LCD_WriteCommand(0x2AU);
  LCD_WriteData8(0x00U);
  LCD_WriteData8(0x00U);
  LCD_WriteData8(0x00U);
  LCD_WriteData8(0x7FU);
  LCD_WriteCommand(0x2BU);
  LCD_WriteData8(0x00U);
  LCD_WriteData8(0x00U);
  LCD_WriteData8(0x00U);
  LCD_WriteData8(0x9FU);
  LCD_WriteCommand(0xF0U);
  LCD_WriteData8(0x01U);
  LCD_WriteCommand(0xF6U);
  LCD_WriteData8(0x00U);
  LCD_WriteCommand(0x3AU);
  LCD_WriteData8(0x05U);
  LCD_WriteCommand(0x29U);
}

void BSP_LCD_Clear(uint16_t color)
{
  BSP_LCD_Fill(0U, 0U, LCD_WIDTH, LCD_HEIGHT, color);
}

void BSP_LCD_Fill(uint16_t x_start, uint16_t y_start,
                  uint16_t x_end, uint16_t y_end, uint16_t color)
{
  uint32_t pixel_count;

  if ((x_start >= x_end) || (y_start >= y_end) ||
      (x_start >= LCD_WIDTH) || (y_start >= LCD_HEIGHT))
  {
    return;
  }

  if (x_end > LCD_WIDTH)
  {
    x_end = LCD_WIDTH;
  }
  if (y_end > LCD_HEIGHT)
  {
    y_end = LCD_HEIGHT;
  }

  LCD_SetRegion(x_start, y_start, (uint16_t)(x_end - 1U),
                (uint16_t)(y_end - 1U));
  pixel_count = (uint32_t)(x_end - x_start) * (uint32_t)(y_end - y_start);
  while (pixel_count-- > 0U)
  {
    LCD_WriteData16(color);
  }
}

void BSP_LCD_ShowPicture(uint16_t x, uint16_t y, uint16_t width,
                         uint16_t height, const uint8_t *pixels)
{
  uint32_t i;
  const uint32_t pixel_count = (uint32_t)width * (uint32_t)height;

  if ((pixels == NULL) || (width == 0U) || (height == 0U))
  {
    return;
  }

  LCD_SetRegion((uint16_t)(x + 2U), y, (uint16_t)(x + width - 1U),
                (uint16_t)(y + height - 1U));
  for (i = 0U; i < pixel_count; ++i)
  {
    const uint16_t color =
        (uint16_t)(((uint16_t)pixels[(i * 2U) + 1U] << 8U) |
                   pixels[i * 2U]);
    LCD_WriteData16(color);
  }
}

static void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color)
{
  if ((x >= LCD_WIDTH) || (y >= LCD_HEIGHT))
  {
    return;
  }
  LCD_SetRegion(x, y, x, y);
  LCD_WriteData16(color);
}

static void LCD_ShowChar(uint16_t x, uint16_t y, uint8_t character,
                         uint16_t foreground, uint16_t background,
                         uint8_t height)
{
  uint8_t glyph_index;
  uint8_t width;
  uint16_t byte_count;
  uint16_t i;
  uint8_t pixel_in_row = 0U;

  if ((character < (uint8_t)' ') || (height != 24U))
  {
    return;
  }

  width = height / 2U;
  glyph_index = (uint8_t)(character - (uint8_t)' ');
  if (character != (uint8_t)' ')
  {
    glyph_index = (uint8_t)(glyph_index - 13U);
  }
  byte_count = (uint16_t)(((width / 8U) + ((width % 8U) != 0U ? 1U : 0U)) *
                          height);
  LCD_SetRegion((uint16_t)(x + 2U), y, (uint16_t)(x + width - 1U),
                (uint16_t)(y + height - 1U));

  for (i = 0U; i < byte_count; ++i)
  {
    uint8_t bit;
    const uint8_t glyph_byte = ascii_2412[glyph_index][i];
    for (bit = 0U; bit < 8U; ++bit)
    {
      LCD_WriteData16(((glyph_byte & (uint8_t)(1U << bit)) != 0U)
                          ? foreground
                          : background);
      ++pixel_in_row;
      if (pixel_in_row == width)
      {
        pixel_in_row = 0U;
        break;
      }
    }
  }
}

void BSP_LCD_ShowString(uint16_t x, uint16_t y, const uint8_t *text,
                        uint16_t foreground, uint16_t background,
                        uint8_t height)
{
  if (text == NULL)
  {
    return;
  }

  while (*text != 0U)
  {
    LCD_ShowChar(x, y, *text, foreground, background, height);
    x = (uint16_t)(x + (height / 2U));
    ++text;
  }
}

void BSP_LCD_DrawGbk12(uint16_t x, uint16_t y, uint16_t foreground,
                       uint16_t background, const uint8_t *text)
{
  const uint16_t initial_x = x;

  if (text == NULL)
  {
    return;
  }

  while (*text != 0U)
  {
    if (*text < 0x80U)
    {
      uint16_t row;
      uint8_t ascii_index = (*text > 32U) ? (uint8_t)(*text - 32U) : 0U;
      if (*text == 13U)
      {
        x = initial_x;
        y = (uint16_t)(y + 16U);
      }
      else
      {
        for (row = 0U; row < 16U; ++row)
        {
          uint8_t column;
          for (column = 0U; column < 8U; ++column)
          {
            const uint16_t color =
                ((asc16[(ascii_index * 16U) + row] &
                  (uint8_t)(0x80U >> column)) != 0U)
                    ? foreground
                    : background;
            if ((color == foreground) || (foreground != background))
            {
              LCD_DrawPoint((uint16_t)(x + column), (uint16_t)(y + row), color);
            }
          }
        }
        x = (uint16_t)(x + 8U);
      }
      ++text;
    }
    else
    {
      uint16_t glyph;
      for (glyph = 0U; glyph < hz12_num; ++glyph)
      {
        if ((hz12[glyph].Index[0] == text[0]) &&
            (hz12[glyph].Index[1] == text[1]))
        {
          uint8_t row;
          for (row = 0U; row < 12U; ++row)
          {
            uint8_t column;
            for (column = 0U; column < 12U; ++column)
            {
              const uint8_t mask_byte =
                  (uint8_t)hz12[glyph].Msk[(row * 2U) + (column / 8U)];
              const uint16_t color =
                  ((mask_byte & (uint8_t)(0x80U >> (column % 8U))) != 0U)
                      ? foreground
                      : background;
              if ((color == foreground) || (foreground != background))
              {
                LCD_DrawPoint((uint16_t)(x + column), (uint16_t)(y + row),
                              color);
              }
            }
          }
          break;
        }
      }
      text += 2;
      x = (uint16_t)(x + 12U);
    }
  }
}

void BSP_LCD_DrawGbk16(uint16_t x, uint16_t y, uint16_t foreground,
                       uint16_t background, const uint8_t *text)
{
  if (text == NULL)
  {
    return;
  }

  while (*text != 0U)
  {
    if (*text < 0x80U)
    {
      uint8_t row;
      const uint8_t ascii_index = (*text > 32U) ? (uint8_t)(*text - 32U) : 0U;
      for (row = 0U; row < 16U; ++row)
      {
        uint8_t column;
        for (column = 0U; column < 8U; ++column)
        {
          const uint16_t color =
              ((asc16[(ascii_index * 16U) + row] &
                (uint8_t)(0x80U >> column)) != 0U)
                  ? foreground
                  : background;
          if ((color == foreground) || (foreground != background))
          {
            LCD_DrawPoint((uint16_t)(x + column), (uint16_t)(y + row), color);
          }
        }
      }
      ++text;
      x = (uint16_t)(x + 8U);
    }
    else
    {
      uint16_t glyph;
      for (glyph = 0U; glyph < hz16_num; ++glyph)
      {
        if ((hz16[glyph].Index[0] == text[0]) &&
            (hz16[glyph].Index[1] == text[1]))
        {
          uint8_t row;
          for (row = 0U; row < 16U; ++row)
          {
            uint8_t column;
            for (column = 0U; column < 16U; ++column)
            {
              const uint8_t mask_byte =
                  (uint8_t)hz16[glyph].Msk[(row * 2U) + (column / 8U)];
              const uint16_t color =
                  ((mask_byte & (uint8_t)(0x80U >> (column % 8U))) != 0U)
                      ? foreground
                      : background;
              if ((color == foreground) || (foreground != background))
              {
                LCD_DrawPoint((uint16_t)(x + column), (uint16_t)(y + row),
                              color);
              }
            }
          }
          break;
        }
      }
      text += 2;
      x = (uint16_t)(x + 16U);
    }
  }
}

void BSP_LCD_DrawNumber32(uint16_t x, uint16_t y, uint16_t foreground,
                          uint16_t background, uint8_t number)
{
  uint8_t row;

  if (number > 9U)
  {
    return;
  }

  for (row = 0U; row < 32U; ++row)
  {
    uint8_t byte_column;
    for (byte_column = 0U; byte_column < 4U; ++byte_column)
    {
      uint8_t bit;
      const uint8_t glyph_byte =
          sz32[((uint16_t)number * 128U) + ((uint16_t)row * 4U) + byte_column];
      for (bit = 0U; bit < 8U; ++bit)
      {
        const uint16_t color =
            ((glyph_byte & (uint8_t)(0x80U >> bit)) != 0U)
                ? foreground
                : background;
        if ((color == foreground) || (foreground != background))
        {
          LCD_DrawPoint((uint16_t)(x + ((uint16_t)byte_column * 8U) + bit),
                        (uint16_t)(y + row), color);
        }
      }
    }
  }
}
