#include "TM4C123GH6PM.h"       // TI - MCU - CMSIS - Hardware 
#include "system_TM4C123.h"     // TI - Board - CMSIS - start up code
#include "core_cm4.h"           // CMSIS Header __disable_irq(), ...
#include "SysTick.h"
#include "GPIO.h"
#include "I2C.h"
#include "BME280.h"

/**< 50 MHz frequency */

int main(void) {
		SystemCoreClockUpdate();
    __disable_irq();
	
			SysTick_Init();
    /* GPIO - Initialization */
    GPIO_EnablePort(GPIO_PORTF); /**< Enable clock for Port F - AHB */
		
    I2C_Init(I2C_0, GPIO_PORTB, 2U, 3U);
	
    /* Configure pins as outputs */
    GPIO_ConfigureOutput(GPIO_PORTF, RED_LED);  
    GPIO_ConfigureOutput(GPIO_PORTF, BLUE_LED); 
    GPIO_ConfigureOutput(GPIO_PORTF, GREEN_LED);
	
    /* defined state == 0 */
    GPIO_WritePin(GPIO_PORTF, RED_LED, OFF); 
    GPIO_WritePin(GPIO_PORTF, BLUE_LED, OFF);
    GPIO_WritePin(GPIO_PORTF, GREEN_LED, OFF);
	
    BME280_Init();

    __enable_irq();

    while(1) 
    {
			
			int32_t Temperature = BME280_Temp();
			if (Temperature >= 29)
			{
				GPIO_WritePin(GPIO_PORTF, GREEN_LED, ON);
			}
			else 
			{
				GPIO_WritePin(GPIO_PORTF, GREEN_LED, OFF);
			}
			SysTick_Delay(2000U);	
//			for (uint32_t i = 0U; i <= 12000; i++)
//			{}
    }  
}
