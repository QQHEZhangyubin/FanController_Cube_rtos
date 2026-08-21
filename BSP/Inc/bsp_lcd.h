#ifndef BSP_LCD_H
#define BSP_LCD_H

#include <stdint.h>

#define LCD_USE_HORIZONTAL 3U
#define LCD_WIDTH          160U
#define LCD_HEIGHT         132U

#define LCD_COLOR_YELLOWGREEN 0x9E66U
#define LCD_COLOR_HOTPINK     0xFB56U
#define LCD_COLOR_CYAN        0x050BU
#define LCD_COLOR_CARMINE     0xE00BU
#define LCD_COLOR_COFFEE      0x49C0U
#define LCD_COLOR_BURGUNDY    0x4004U
#define LCD_COLOR_VIOLETRED   0xC0B0U
#define LCD_COLOR_GREEN2      0x0320U
#define LCD_COLOR_ORANGE      0xFA20U
#define LCD_COLOR_RED         0xF800U
#define LCD_COLOR_GREEN       0x07E0U
#define LCD_COLOR_BLUE        0x001FU
#define LCD_COLOR_BLUE2       0x022FU
#define LCD_COLOR_WHITE       0xFFFFU
#define LCD_COLOR_BLACK       0x0000U
#define LCD_COLOR_YELLOW      0xFFE0U
#define LCD_COLOR_GRAY0       0xEF7DU
#define LCD_COLOR_GRAY1       0x8410U
#define LCD_COLOR_GRAY2       0x4208U

void BSP_LCD_Init(void);
void BSP_LCD_Clear(uint16_t color);
void BSP_LCD_Fill(uint16_t x_start, uint16_t y_start,
                  uint16_t x_end, uint16_t y_end, uint16_t color);
void BSP_LCD_ShowPicture(uint16_t x, uint16_t y, uint16_t width,
                         uint16_t height, const uint8_t *pixels);
void BSP_LCD_ShowString(uint16_t x, uint16_t y, const uint8_t *text,
                        uint16_t foreground, uint16_t background,
                        uint8_t height);
void BSP_LCD_DrawGbk12(uint16_t x, uint16_t y, uint16_t foreground,
                       uint16_t background, const uint8_t *text);
void BSP_LCD_DrawGbk16(uint16_t x, uint16_t y, uint16_t foreground,
                       uint16_t background, const uint8_t *text);
void BSP_LCD_DrawNumber32(uint16_t x, uint16_t y, uint16_t foreground,
                          uint16_t background, uint8_t number);

#endif /* BSP_LCD_H */
