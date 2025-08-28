#include <stdint.h>
#include "tm4c1294ncpdt.h"
#include "PLL.h"
#include "SysTick.h"
#include "onboardLEDs.h"
#include "VL53L1X_api.h"
#include "uart.h"


// lock combo
#define COMBINATION_LENGTH 4
uint8_t combination[COMBINATION_LENGTH] = {1, 2, 3, 4};
uint8_t current_index = 0;


uint8_t entered_code[COMBINATION_LENGTH] = {};
	
uint8_t binary_key_value;
uint8_t output;
uint8_t input;
uint8_t input_output;
	
	
	
#define I2C_MCS_ACK 0x00000008    // Data Acknowledge Enable
#define I2C_MCS_DATACK 0x00000008 // Acknowledge Data
#define I2C_MCS_ADRACK 0x00000004 // Acknowledge Address
#define I2C_MCS_STOP 0x00000004   // Generate STOP
#define I2C_MCS_START 0x00000002  // Generate START
#define I2C_MCS_ERROR 0x00000002  // Error
#define I2C_MCS_RUN 0x00000001    // I2C Master Enable
#define I2C_MCS_BUSY 0x00000001   // I2C Busy
#define I2C_MCR_MFE 0x00000010    // I2C Master Function Enable

#define MAXRETRIES 5 // number of receive attempts before giving up

void I2C_Init(void)
{
    SYSCTL_RCGCI2C_R |= SYSCTL_RCGCI2C_R0;   // activate I2C0
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R1; // activate port B
    while ((SYSCTL_PRGPIO_R & 0x0002) == 0) //wait for port B to be ready
    {
    }; 

    GPIO_PORTB_AFSEL_R |= 0x0C; // 3) enable alt funct on PB2,3  0b00001100 SCL
    GPIO_PORTB_ODR_R |= 0x08;   // 4) enable open drain on PB3 only    SDA

    GPIO_PORTB_DEN_R |= 0x0C; // 5) enable digital I/O on PB2,3
                              //    GPIO_PORTB_AMSEL_R &= ~0x0C;           // 7) disable analog functionality on PB2,3

    // 6) configure PB2,3 as I2C
    //  GPIO_PORTB_PCTL_R = (GPIO_PORTB_PCTL_R&0xFFFF00FF)+0x00003300;
    GPIO_PORTB_PCTL_R = (GPIO_PORTB_PCTL_R & 0xFFFF00FF) + 0x00002200; // TED The register is bitwise-cleared for the relevant bits (0xFFFF00FF), 
																																			 //and then it is updated to select the I2C functions (0x00002200 for PB2 and PB3).
    I2C0_MCR_R = I2C_MCR_MFE;                                          // 9) master function enable
    //    I2C0_MTPR_R = 0x3B;                                         
		I2C0_MTPR_R = 0x06; // 8) configure for 100 kbps clock 10u = 2 * (1+TIMER_PRD) * 10 * 71.4ns --- MTPR is 6 (timer prescaler) this effects the SCL clock signal
		//standard mode
}

// The VL53L1X needs to be reset using XSHUT.  We will use PG0
void PortG_Init(void)
{
    // Use PortG0
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R6; // activate clock for Port N
    while ((SYSCTL_PRGPIO_R & SYSCTL_PRGPIO_R6) == 0)
    {
    };                           // allow time for clock to stabilize
    GPIO_PORTG_DIR_R &= 0x00;    // make PG0 in (HiZ)
    GPIO_PORTG_AFSEL_R &= ~0x01; // disable alt funct on PG0
    GPIO_PORTG_DEN_R |= 0x01;    // enable digital I/O on PG0
                                 // configure PG0 as GPIO
    GPIO_PORTG_AMSEL_R &= ~0x01; // disable analog functionality on PN0

    return;
}

// XSHUT. This pin is an active-low shutdown input;
//  the board pulls it up to VDD to enable the sensor by default.
//  Driving this pin low puts the sensor into hardware standby. This input is not level-shifted.
void VL53L1X_XSHUT(void)
{
    GPIO_PORTG_DIR_R |= 0x01;        // make PG0 out
    GPIO_PORTG_DATA_R &= 0b11111110; // PG0 = 0
    FlashAllLEDs();
    SysTick_Wait10ms(100);
    GPIO_PORTG_DIR_R &= ~0x01; // make PG0 input (HiZ)
}



void PortE_Init(void)
{
    // activate the clock for Port E
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R4;
    // allow time for clock to stabilize
    while ((SYSCTL_PRGPIO_R & SYSCTL_PRGPIO_R4) == 0)
    {
    };

    // Enable ports E0 - E3 for output
    GPIO_PORTE_DEN_R = 0b00001111;
    GPIO_PORTE_DIR_R = 0b00001111;

    // set pull-up resistors for the input
    GPIO_PORTE_PUR_R = 0b00001111;

    return;
}

void PortM_Init(void)
{
    // activate the clock for Port M
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R11;
    // allow time for clock to stabilize
    while ((SYSCTL_PRGPIO_R & SYSCTL_PRGPIO_R11) == 0)
    {
    };

    // Enable ports M0 - M3 for input
    GPIO_PORTM_DIR_R = 0b00000000;
    GPIO_PORTM_DEN_R = 0b00001111;

    // set pull-up resistors
    GPIO_PORTM_PUR_R = 0b00001111;
    return;
}

void PortL_Init(void)
{
    // activate the clock for Port M
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R10;
    // allow time for clock to stabilize
    while ((SYSCTL_PRGPIO_R & SYSCTL_PRGPIO_R10) == 0)
    {
    };

    // Enable ports L0 for OUTPUT only and L1
    GPIO_PORTL_DIR_R = 0b00000111;
    GPIO_PORTL_DEN_R = 0b00000111;

    // set pull-up resistors NOT NEEDED FOR OUPUT
    //GPIO_PORTL_PUR_R = 0b00001111;
    return;
}

void PortN_Init(void){
	SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R12;                 // Activate the clock for Port N
	while((SYSCTL_PRGPIO_R&SYSCTL_PRGPIO_R12) == 0){};				// Allow time for clock to stabilize
		
	GPIO_PORTN_DIR_R=0b00000011;															// Enable PN0 and PN1 as outputs													
	GPIO_PORTN_DEN_R=0b00000011;															// Enable PN0 and PN1 as digital pins
	return;
}

//Enable LED D3, D4. Remember D3 is connected to PF4 and D4 is connected to PF0
void PortF_Init(void){
  SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R5;                 	// Activate the clock for Port F
	while((SYSCTL_PRGPIO_R&SYSCTL_PRGPIO_R5) == 0){};					// Allow time for clock to stabilize
		
	GPIO_PORTF_DIR_R=0b00010001;															// Enable PF0 and PF4 as outputs
	GPIO_PORTF_DEN_R=0b00010001;															// Enable PF0 and PF4 as digital pins
	return;
}

void DriveRow(uint8_t row) {
    GPIO_PORTE_DIR_R |= 0x0F;                  // Make all rows output
    GPIO_PORTE_DATA_R |= 0x0F;                 // Set all rows high
    GPIO_PORTE_DATA_R &= ~(1 << row);          // Drive only selected row low
}

void ClearEnterCode(void){

		for (int i = 0; i < COMBINATION_LENGTH; i++) {
			 entered_code[i] = 0;
		}
		current_index = 0;
		
}

void AppendKeyEnterCode(void){

		if (binary_key_value <= 9 && current_index < COMBINATION_LENGTH) {
				entered_code[current_index++] = binary_key_value;
		}
		
}

void CheckCombinationAndFlash(void) {
    int match = 1;
    for (int i = 0; i < COMBINATION_LENGTH; i++) {
        if (entered_code[i] != combination[i]) {
            match = 0;
						GPIO_PORTL_DATA_R &= ~0x01;   // 0x01 = bit 0, PL0 LOW for locked
            break;
        }
    }
		ClearEnterCode();

    if (match) {
        // Flash LEDs 3 times
        for (int i = 0; i < 3; i++) {
            GPIO_PORTN_DATA_R = 0b00000011; // Turn on PN0 and PN1
            GPIO_PORTF_DATA_R = 0b00010001; // Turn on PF0 and PF4
            SysTick_Wait10ms(50);           // Delay 0.5s
            GPIO_PORTN_DATA_R = 0;
            GPIO_PORTF_DATA_R = 0;
            SysTick_Wait10ms(50);           // Delay 0.5s
						// Set PL0 HIGH
						GPIO_PORTL_DATA_R |= 0x01;   // 0x01 = bit 0

        }
        // Clear the code and reset index
				ClearEnterCode();
    }
}
void RunKeypad(void){
        // Row 1
        {
            // drive low for scanning
						DriveRow(0);

            output = 0b0001;

            // Column 1 - Button 1
            if ((GPIO_PORTM_DATA_R & 0b00000001) == 0 && (output == 0b0001))
            {
                binary_key_value = 1;

                input = 0b0001;
                input_output = 0b00010001;
							  GPIO_PORTN_DATA_R = 0b00000010;
							
								AppendKeyEnterCode();
								
								while ((GPIO_PORTM_DATA_R & 0b00000001) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;

            // Column 2 - Button 2
            if ((GPIO_PORTM_DATA_R & 0b00000010) == 0 && (output == 0b0001))
            {
                binary_key_value = 2;
							
								AppendKeyEnterCode();
								
                input = 0b0010;
                input_output = 0b00100001;
								GPIO_PORTN_DATA_R = 0b00000001;		
								while ((GPIO_PORTM_DATA_R & 0b00000010) == 0);

            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;
						
            // Column 3 - Button 3
            if ((GPIO_PORTM_DATA_R & 0b00000100) == 0 && (output == 0b0001))
            {
                binary_key_value = 3;
								AppendKeyEnterCode();
                input = 0b0100;
                input_output = 0b01000001;
							  GPIO_PORTN_DATA_R = 0b00000011;
								while ((GPIO_PORTM_DATA_R & 0b00000100) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;
						
            // Column 4 - Button 4
            if ((GPIO_PORTM_DATA_R & 0b00001000) == 0 && (output == 0b0001))
            {
                binary_key_value = 10;
                input = 0b1000;
                input_output = 0b10000001;
							  GPIO_PORTN_DATA_R = 0b00000001;
						   	GPIO_PORTF_DATA_R = 0b00000001;
								while ((GPIO_PORTM_DATA_R & 0b00001000) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000; 
				}

        // Row 2
        {
						DriveRow(1);
            output = 0b0010;

            // Column 1 - Button 5
            if ((GPIO_PORTM_DATA_R & 0b00000001) == 0 && (output == 0b0010))
            {
                // 4
                binary_key_value = 4;
								AppendKeyEnterCode();
                input = 0b0001;
                input_output = 0b00010010;
						   	GPIO_PORTF_DATA_R = 0b00010000;
								while ((GPIO_PORTM_DATA_R & 0b00000001) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;
						
            // Column 2 - Button 6
            if ((GPIO_PORTM_DATA_R & 0b00000010) == 0 && (output == 0b0010))
            {
                // 5
                binary_key_value = 5;
								AppendKeyEnterCode();
                input = 0b0010;
                input_output = 0b00100010;
						  	GPIO_PORTF_DATA_R = 0b00010000;
						  	GPIO_PORTN_DATA_R = 0b00000010;
								while ((GPIO_PORTM_DATA_R & 0b00000010) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;						

            // Column 3 - Button 7
            if ((GPIO_PORTM_DATA_R & 0b00000100) == 0 && (output == 0b0010))
            {
                // 6
                binary_key_value = 6;
								AppendKeyEnterCode();
                input = 0b0100;
                input_output = 0b01000010;
						  	GPIO_PORTF_DATA_R = 0b00010000;
							  GPIO_PORTN_DATA_R = 0b00000001;
								while ((GPIO_PORTM_DATA_R & 0b00000100) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;						

            // Column 4 - Button 8
            if ((GPIO_PORTM_DATA_R & 0b00001000) == 0 && (output == 0b0010))
            {
                // B
                binary_key_value = 11;
                input = 0b1000;
                input_output = 0b10000010;
						  	GPIO_PORTF_DATA_R = 0b00000001;
							  GPIO_PORTN_DATA_R = 0b00000011;
								while ((GPIO_PORTM_DATA_R & 0b00001000) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;						
        }

        // Row 3
        {
						DriveRow(2);

            output = 0b0100;

            // Column 1 - Button 9
            if ((GPIO_PORTM_DATA_R & 0b00000001) == 0 && output == 0b0100)
            {
                // 7
                binary_key_value = 7;
								AppendKeyEnterCode();
                input = 0b0001;
                input_output = 0b00010100;
							  GPIO_PORTF_DATA_R = 0b00010000;
							  GPIO_PORTN_DATA_R = 0b00000011;
								while ((GPIO_PORTM_DATA_R & 0b00000001) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;
						
            // Column 2 - Button 10
            if ((GPIO_PORTM_DATA_R & 0b00000010) == 0 && output == 0b0100)
            {
                // 8
                binary_key_value = 8;
								AppendKeyEnterCode();
                input = 0b0010;
                input_output = 0b00100100;
						   	GPIO_PORTF_DATA_R = 0b00000001;
								while ((GPIO_PORTM_DATA_R & 0b00000010) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;
						
            // Column 3 - Button 11
            if ((GPIO_PORTM_DATA_R & 0b00000100) == 0 && output == 0b0100)
            {
                // 9
                binary_key_value = 9;
								AppendKeyEnterCode();
                input = 0b0100;
                input_output = 0b01000100;
						  	GPIO_PORTF_DATA_R = 0b00000001;
							  GPIO_PORTN_DATA_R = 0b00000010;
								while ((GPIO_PORTM_DATA_R & 0b00000100) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;
						
            // Column 4 - Button 12
            if ((GPIO_PORTM_DATA_R & 0b00001000) == 0 && output == 0b0100)
            {
                // C
                binary_key_value = 12;
                input = 0b1000;
                input_output = 0b10000100;
							  GPIO_PORTF_DATA_R = 0b00010001;
								while ((GPIO_PORTM_DATA_R & 0b00001000) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;						
        }

        // Row 4
        {
						DriveRow(3);

            output = 0b1000;

            // Column 1 - Button 13
            if ((GPIO_PORTM_DATA_R & 0b00000001) == 0 && (output == 0b1000)) 
            {
                //*
                binary_key_value = 14;
                input = 0b0001;
                input_output = 0b00011000;
					  		GPIO_PORTF_DATA_R = 0b00010001;
							  GPIO_PORTN_DATA_R = 0b00000001;
								// Clear the entered_code array and reset index
								ClearEnterCode();
								GPIO_PORTL_DATA_R &= ~ 0x01;
								while ((GPIO_PORTM_DATA_R & 0b00000001) == 0);
								
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;
						
            // Column 2 - Button 14
            if ((GPIO_PORTM_DATA_R & 0b00000010) == 0 && (output == 0b1000))
            {
                // 0
                binary_key_value = 0;
								AppendKeyEnterCode();
                input = 0b0010;
                input_output = 0b00101000;
								while ((GPIO_PORTM_DATA_R & 0b00000010) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;
						
            // Column 3 - Button 15
            if ((GPIO_PORTM_DATA_R & 0b00000100) == 0 && (output == 0b1000))
            {
                // #
                binary_key_value = 15;
                input = 0b0100;
                input_output = 0b01001000;
						  	GPIO_PORTF_DATA_R = 0b00010001;
							  GPIO_PORTN_DATA_R = 0b00000011;
								// Check combination if full code entered
								if (current_index == COMBINATION_LENGTH) {
										CheckCombinationAndFlash();
								}
								while ((GPIO_PORTM_DATA_R & 0b00000100) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;
            // Column 4 - Button 16
            if ((GPIO_PORTM_DATA_R & 0b00001000) == 0 && (output == 0b1000))
            {
                // D
                binary_key_value = 13;
                input = 0b1000;
                input_output = 0b10001000;
					  		GPIO_PORTF_DATA_R = 0b00010001;
							  GPIO_PORTN_DATA_R = 0b00000010;
								while ((GPIO_PORTM_DATA_R & 0b00001000) == 0);
            }
						GPIO_PORTN_DATA_R = 0b00000000;
						GPIO_PORTF_DATA_R = 0b00000000;						
        }
}

uint16_t dev = 0x29; // address of the ToF sensor as an I2C slave peripheral
int status = 0;

int main(void)
{
		// byteData: used to store a single byte of data temporarily during I2C communication or sensor reading
		// sensorState: stores the state of the sensor, initialized to 0 (used to track the current sensor status or state)
		// myByteArray: an array of 10 bytes, initialized with all values set to 0xFF,  used to store data received from the sensor 
    uint8_t byteData, sensorState = 0, myByteArray[10] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, i = 0;
    uint16_t wordData;
    uint16_t Distance;
    uint16_t SignalRate;
    uint16_t AmbientRate;
    uint16_t SpadNum;
    uint8_t RangeStatus;
    uint8_t dataReady;
		
    // initialize
    PLL_Init();
    SysTick_Init();
    onboardLEDs_Init();
    I2C_Init();
		UART_Init();
		PortE_Init();
	  PortM_Init();
    PortN_Init();
    PortF_Init();	
		PortL_Init();	


    // Wait for sensor TOF to boot and keep checking until it does
    while (sensorState == 0)
    {
        status = VL53L1X_BootState(dev, &sensorState);
        SysTick_Wait10ms(10);

    }

    status = VL53L1X_ClearInterrupt(dev); /* clear interrupt has to be called to enable next interrupt*/

    /* 2 Initialize the sensor with the default setting  */
    status = VL53L1X_SensorInit(dev);
		FlashLED1(1); //Flash LED D1 PN1 when data get transmitted through UART to pc - Design Spec PN1 for digit 9
		
		//already long mode by default but explicity setting to long
		status = VL53L1X_SetDistanceMode(dev, 2); // 2 is long mode so measurements up to 4m which is needed for hallway scan, short can do max 1.3m
		
		status = VL53L1X_StartRanging(dev); // start the sensor in continuous mode

    // main loop
    while(1)
    {			
			  status = VL53L1X_GetDistance(dev, &Distance); // Extacted value in Python to get distance for scan --- time taken/2 * speed of light
        status = VL53L1X_ClearInterrupt(dev); /* 8 clear interrupt has to be called to enable next interrupt*/
			  
        SysTick_Wait10ms(5); 
			
				if (Distance < 1000){
					
					RunKeypad();
					GPIO_PORTL_DATA_R |= 0x02; //PL1 high for tft display
					GPIO_PORTL_DATA_R |= 0x04;				}
				else{
					GPIO_PORTL_DATA_R &= ~0x02; //PL1 low for tft display
					GPIO_PORTL_DATA_R &= ~0x04; 

				}
				//VL53L1X_StopRanging(dev);


	  }
}