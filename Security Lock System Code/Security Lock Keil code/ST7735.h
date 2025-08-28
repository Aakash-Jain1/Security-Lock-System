#ifndef ST7735_H_
#define ST7735_H_

#include <stdint.h>

// Color definitions (RGB565)
#define ST7735_BLACK   0x0000
#define ST7735_BLUE    0x001F
#define ST7735_RED     0xF800
#define ST7735_GREEN   0x07E0
#define ST7735_CYAN    0x07FF
#define ST7735_MAGENTA 0xF81F
#define ST7735_YELLOW  0xFFE0
#define ST7735_WHITE   0xFFFF

// Initialization and basic graphics API
void ST7735_Init(void);
void ST7735_Command(uint8_t cmd);
void ST7735_Data(uint8_t data);
void ST7735_Reset(void);
void ST7735_DrawPixel(uint8_t x, uint8_t y, uint16_t color);
void ST7735_FillScreen(uint16_t color);

// Hardware setup
void PortD_Init(void);  // SPI3 on PD1(MOSI) and PD3(CLK)
void PortL_Init(void);  // CS (PE0), DC (PE1), RST (PE2)
void SSI2_Init(void);   // SPI configuration for SSI3
void SSI2_Write(uint8_t data);

#endif // ST7735_H_
