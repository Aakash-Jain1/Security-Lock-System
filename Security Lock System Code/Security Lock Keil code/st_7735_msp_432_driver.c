// ST7735 MSP432E401Y TFT Setup for 1.44" 128x128 Display using SSI2 on PD1(MOSI), PD3(CLK)
// Control pins (manually assigned): CS=PL0, DC=PL1, RST=PL2

#include <stdint.h>
#include "tm4c1294ncpdt.h"
#include "SysTick.h"
#include "ST7735.h"

// Control pin masks
#define CS_MASK   0x01  // PL0
#define DC_MASK   0x02  // PL1
#define RST_MASK  0x04  // PL2

void PortD_Init(void) {
    SYSCTL_RCGCGPIO_R |= 0x08; // Activate Port D clock
    while((SYSCTL_PRGPIO_R & 0x08) == 0) {};
    GPIO_PORTD_AFSEL_R |= 0x0A;  // PD1, PD3 for SSI2
    GPIO_PORTD_DEN_R |= 0x0A;
    GPIO_PORTD_AMSEL_R &= ~0x0A;
		//configure the alternate functions of Port D pins PD1 and PD3 so that they work as SPI (SSI2) instead of normal GPIO
		GPIO_PORTD_PCTL_R &= ~0x0000F0F0; // clear bits for PD1 and PD3
		GPIO_PORTD_PCTL_R |=  0x00002020; // set function 2 for PD1 and PD3

}

void PortL_Init(void) {
    SYSCTL_RCGCGPIO_R |= 0x400;  // Activate Port L clock
    while((SYSCTL_PRGPIO_R & 0x400) == 0) {};
    GPIO_PORTL_DIR_R |= (CS_MASK | DC_MASK | RST_MASK);   // PL0, PL1, PL2 as outputs
    GPIO_PORTL_DEN_R |= (CS_MASK | DC_MASK | RST_MASK);
    GPIO_PORTL_AFSEL_R &= ~(CS_MASK | DC_MASK | RST_MASK);
    GPIO_PORTL_AMSEL_R &= ~(CS_MASK | DC_MASK | RST_MASK);
}

void SSI2_Init(void) {
    SYSCTL_RCGCSSI_R |= 0x04;    // Enable SSI2 clock
    while((SYSCTL_PRSSI_R & 0x04) == 0) {};
    SSI2_CR1_R = 0x00000000;     // Disable SSI2 for config
    SSI2_CC_R = 0x00;            // Use system clock
    SSI2_CPSR_R = 4;             // Clock prescale (depends on wiring quality)
    //SSI2_CR0_R = 0x0000;         // SPI Mode 0: SPO=0, SPH=0
		SSI2_CR0_R = 0x07; // 8-bit, SPI mode 0

    SSI2_CR1_R |= 0x02;          // Enable SSI2
}

void SSI2_Write(uint8_t data) {
    while((SSI2_SR_R & 0x02) == 0) {};
    SSI2_DR_R = data;
    while((SSI2_SR_R & 0x04) == 0) {};
}

void ST7735_Command(uint8_t cmd) {
    GPIO_PORTL_DATA_R &= ~DC_MASK;  // DC = 0
    GPIO_PORTL_DATA_R &= ~CS_MASK;  // CS = 0
    SSI2_Write(cmd);
    GPIO_PORTL_DATA_R |= CS_MASK;   // CS = 1
}

void ST7735_Data(uint8_t data) {
    GPIO_PORTL_DATA_R |= DC_MASK;   // DC = 1
    GPIO_PORTL_DATA_R &= ~CS_MASK;  // CS = 0
    SSI2_Write(data);
    GPIO_PORTL_DATA_R |= CS_MASK;   // CS = 1
}

void ST7735_Reset(void) {
    GPIO_PORTL_DATA_R &= ~RST_MASK;
    SysTick_Wait10ms(10);
    GPIO_PORTL_DATA_R |= RST_MASK;
    SysTick_Wait10ms(10);
}
/*
void ST7735_Init(void) {
    ST7735_Reset();
    ST7735_Command(0x01); // Software reset
    SysTick_Wait10ms(5);
    ST7735_Command(0x11); // Sleep out
    SysTick_Wait10ms(5);

    ST7735_Command(0x3A); // Interface pixel format
    ST7735_Data(0x05);    // 16-bit color

    ST7735_Command(0x36); // MADCTL: row/col order
    ST7735_Data(0xC8);

    ST7735_Command(0x29); // Display ON
    SysTick_Wait10ms(5);
}
*/
void ST7735_Init(void) {
    ST7735_Reset();
    
    // Software reset
    ST7735_Command(0x01); 
    SysTick_Wait10ms(150);

    // Sleep out
    ST7735_Command(0x11); 
    SysTick_Wait10ms(255);

    // Frame rate control (normal mode)
    ST7735_Command(0xB1);
    ST7735_Data(0x01);
    ST7735_Data(0x2C);
    ST7735_Data(0x2D);

    // Frame rate control (idle)
    ST7735_Command(0xB2);
    ST7735_Data(0x01);
    ST7735_Data(0x2C);
    ST7735_Data(0x2D);

    // Frame rate control (partial)
    ST7735_Command(0xB3);
    ST7735_Data(0x01);
    ST7735_Data(0x2C);
    ST7735_Data(0x2D);
    ST7735_Data(0x01);
    ST7735_Data(0x2C);
    ST7735_Data(0x2D);

    // Display inversion control
    ST7735_Command(0xB4);
    ST7735_Data(0x07);

    // Power control 1
    ST7735_Command(0xC0);
    ST7735_Data(0xA2);
    ST7735_Data(0x02);
    ST7735_Data(0x84);

    // Power control 2
    ST7735_Command(0xC1);
    ST7735_Data(0xC5);

    // Power control 3
    ST7735_Command(0xC2);
    ST7735_Data(0x0A);
    ST7735_Data(0x00);

    // Power control 4
    ST7735_Command(0xC3);
    ST7735_Data(0x8A);
    ST7735_Data(0x2A);

    // Power control 5
    ST7735_Command(0xC4);
    ST7735_Data(0x8A);
    ST7735_Data(0xEE);

    // VCOM control 1
    ST7735_Command(0xC5);
    ST7735_Data(0x0E);

    // Memory access control
    ST7735_Command(0x36);
    ST7735_Data(0xC8); // MX, MY, RGB mode

    // Color mode
    ST7735_Command(0x3A);
    ST7735_Data(0x05); // 16-bit color

    // Column address set
    ST7735_Command(0x2A);
    ST7735_Data(0x00);
    ST7735_Data(0x00); // XSTART
    ST7735_Data(0x00);
    ST7735_Data(0x7F); // XEND (127)

    // Row address set
    ST7735_Command(0x2B);
    ST7735_Data(0x00);
    ST7735_Data(0x00); // YSTART
    ST7735_Data(0x00);
    ST7735_Data(0x7F); // YEND (127)

    // Gamma correction positive
    ST7735_Command(0xE0);
    ST7735_Data(0x02); ST7735_Data(0x1c); ST7735_Data(0x07); ST7735_Data(0x12);
    ST7735_Data(0x37); ST7735_Data(0x32); ST7735_Data(0x29); ST7735_Data(0x2d);
    ST7735_Data(0x29); ST7735_Data(0x25); ST7735_Data(0x2B); ST7735_Data(0x39);
    ST7735_Data(0x00); ST7735_Data(0x01); ST7735_Data(0x03); ST7735_Data(0x10);

    // Gamma correction negative
    ST7735_Command(0xE1);
    ST7735_Data(0x03); ST7735_Data(0x1d); ST7735_Data(0x07); ST7735_Data(0x06);
    ST7735_Data(0x2E); ST7735_Data(0x2C); ST7735_Data(0x29); ST7735_Data(0x2D);
    ST7735_Data(0x2E); ST7735_Data(0x2E); ST7735_Data(0x37); ST7735_Data(0x3F);
    ST7735_Data(0x00); ST7735_Data(0x00); ST7735_Data(0x02); ST7735_Data(0x10);

    // Normal display on
    ST7735_Command(0x13);
    SysTick_Wait10ms(10);

    // Display on
    ST7735_Command(0x29);
    SysTick_Wait10ms(100);
}

void ST7735_DrawPixel(uint8_t x, uint8_t y, uint16_t color) {
    ST7735_Command(0x2A); // Column addr
    ST7735_Data(0);
    ST7735_Data(x);
    ST7735_Data(0);
    ST7735_Data(127);

    ST7735_Command(0x2B); // Row addr
    ST7735_Data(0);
    ST7735_Data(y);
    ST7735_Data(0);
    ST7735_Data(127);

    ST7735_Command(0x2C); // RAM write
    ST7735_Data(color >> 8);
    ST7735_Data(color & 0xFF);
}

void ST7735_FillScreen(uint16_t color) {
    ST7735_Command(0x2A);
    ST7735_Data(0); ST7735_Data(0);
    ST7735_Data(0); ST7735_Data(127);
    ST7735_Command(0x2B);
    ST7735_Data(0); ST7735_Data(0);
    ST7735_Data(0); ST7735_Data(127);
    ST7735_Command(0x2C);
    for (int i = 0; i < 128 * 128; i++) {
        ST7735_Data(color >> 8);
        ST7735_Data(color & 0xFF);
    }
}
