#include "I2C.h"
#include "TM4C123GH6PM.h"       // TI - MCU - CMSIS - Hardware 
#include "GPIO.h"
#include "SysTick.h"
#include "stddef.h"

/*==============================================================================*/

/* Base-Address: I2C0 - I2C3 -> Datasheet */
uint32_t I2C_Base[] = 
{
	I2C_0_BASE,	
	I2C_1_BASE,	
	I2C_2_BASE,	
	I2C_3_BASE,	
};



typedef struct
{
	uint8_t I2C_Port;
	uint8_t I2C_SCL_Pin;
	uint8_t I2C_SDA_Pin;
	uint8_t I2C_Module_Initialized;
} I2C_Config_t;

typedef struct
{
	uint32_t start_cycles; /**< Store the start cycle count */
	uint32_t initialized; /**< Flag to indicate if the cycle counter is initialized */

}I2C_CycleCounter_t;

static I2C_CycleCounter_t I2C_CycleCounter[1]; /**< Cycle counter configuration - only one instance */

static I2C_Config_t I2C_Config[4]; /**< I2C configuration structure for modules 0-3 */
/*==============================================================================*/

static void I2C_CycleCounter_Init(void);

static void I2C_Delay_us(uint32_t delay_us);

static int32_t I2C_Bus_Recovery_SDA(uint8_t module);

static int32_t I2C_Bus_Recovery_Release_Reinit_Check(uint8_t module);

static int32_t I2C_Bus_Recovery_Stop_Sequence(uint8_t module);

/**< Recover the I2C bus if it is stuck */
static int32_t I2C_Bus_Recovery(uint8_t module, int32_t bus_Status);

/*==============================================================================*/

static void I2C_CycleCounter_Init(void) {

	/* DWT and CoreDebug Registers from ARMv7 data sheet - core_cm4.h */
	/*
		Debug Exception and Monitor Control Register (DEMCR) 
		Bit 24 TRCENA:
		Global enable for all features configured and controlled by the DWT and ITM blocks. 
	*/
	DCB->DEMCR |= DCB_DEMCR_TRCENA_Msk; 

	/* 
		Cycle Count Register (DWT_CYCCNT)
		32-bit, incrementing (up) cycle counter. When enabled, this
		counter counts the number of core cycles. Counting is suspended
		when the core is halted in Debug state. The counter is UNKNOWN
		on reset.
		CYCCNT wraps to 0 on overflow

		The counter can be used by applications and debuggers to measure elapsed execution time by taking the
		difference between sampled start and stop values within the 2^32 clock tick dynamic range of the counter
	*/
	DWT->CYCCNT = 0U;

	/* 
		Control Register (DWT_CTRL) 
		Bit 0 CYCCNTENA:
		Enable CYCCNT, allowing it to increment and
		generate synchronization and count events
	*/
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

	I2C_CycleCounter[0].initialized = 1U; /**< Set the initialized flag to indicate that the cycle counter is initialized */

	__DSB(); /**< make sure the DWT is enabled - ARM Data Synchronization Barrier instruction*/
	__ISB(); /**< flush and refill pipeline with updated permissions - Instruction Synchronization Barrier*/

}

/*==============================================================================*/

static void I2C_Delay_us(uint32_t delay_us)
{
	uint32_t start_cycles = DWT->CYCCNT; /**< Get the current cycle count */

	if(delay_us > 0U)
	{
		
		/* SystemCoreClock / 1000000U = cycles per microsecond */
		volatile uint32_t cycles_us = (SystemCoreClock / 1000000U) * delay_us; /**< calculate the number of cycles to wait */

		while (((uint32_t)(DWT->CYCCNT) - start_cycles) < cycles_us) /**< Overflow safe thanks to 32-bit arithmetic */
		{
			/* Wait until the required number of cycles has passed */
		}
	}
	
}


int32_t I2C_Init(uint8_t module, uint8_t port, uint8_t pin_I2CSCL, uint8_t pin_I2CSDA)
{	
	if (module >= 4U) /**< Protection agianst out of scope usage */
	{
         return I2C_E_MODULE;
    }

	if (I2C_CycleCounter[0].initialized == 0U) /**< Check if the cycle counter is already initialized */
	{
		I2C_CycleCounter_Init(); /**< Initialize the cycle counter */
	}

		volatile uint32_t *mcr; 	/* I2C Master Configuration */
		volatile uint32_t *mtpr;	/* I2C Master Timer Period*/

		uint32_t timeout = 0U;
		
		/* Get the base-address of used I2C-module */
		uint32_t base = I2C_Base[module];
	
		/* 	Calculate value for I2CMTPR 

				I2CMTPR register represents the number of system clock periods
				in one SCL clock period.	
				TPR = (System Clock/(2*(SCL_LP + SCL_HP)*SCL_CLK))-1;
				TPR = (SystemCoreClock/(2*(6+4)*100000))-1;
				TPR = 24 (50 MHz System Clock)
		*/
		uint32_t TPR = (SystemCoreClock / (2U * (SCL_LP + SCL_HP) *SCL_CLK)) - 1U;
	
		/* I2C0 Clock enable */
	  	SYSCTL->RCGCI2C |= (1U << module); // I2C0 Clock enable
	
		/* Wait until change took place */
		timeout = GetTickCounter();
		while((SYSCTL->PRI2C & (1U << module)) == 0U)
		{
			if((GetTickCounter() - timeout) >= I2C_TIMEOUT_MS)
			{
				return I2C_E_TIMEOUT;
			}
		}
		
		/* GPIOB - Pin-Mux */
		GPIO_ConfigureI2C(port, pin_I2CSCL, pin_I2CSDA);

		I2C_Delay_us(1U);

		/**< Initialize the I2C configuration structure */
		I2C_Config[module].I2C_Port = port;
		I2C_Config[module].I2C_SCL_Pin = pin_I2CSCL;
		I2C_Config[module].I2C_SDA_Pin = pin_I2CSDA;
		I2C_Config[module].I2C_Module_Initialized = 1U;
		
		/* Address - Pointer - Arithmetik */
		mcr = (volatile uint32_t *)(base + I2C_MCR_OFFSET);
		mtpr = (volatile uint32_t *)(base + I2C_MTPR_OFFSET);
	
		/* Initialize the I2C Master by writing the I2CMCR register with a value of 0x0000.0010. */
    *mcr = I2C_MCR_MASTER; 
	
		/* Write the I2CMTPR register with the value of TPR */
    *mtpr = TPR;    // f�r 20 MHz SCL = 100 kHz

	return I2C_OK;
}

/*==============================================================================*/


/* 
	1. Set slave address (WRITE)
	2. Write register address
	3. START + RUN
	4. Wait BUSY = 0
	5. Check ACK

	6. Write data
	7. RUN + STOP
	8. Wait BUSY = 0
	9. Check ACK
*/ 
int32_t I2C_WriteReg(uint8_t module, uint8_t devSlave, uint8_t reg, uint8_t data)
{
	if (module >= 4U)	/**< Protection agianst out of scope usage */
	{
    	return I2C_E_MODULE;;
	}

	if (devSlave > 0x7FU) /**< Check if slave address is in range for 7 bit format */
	{
    	return I2C_E_ERROR;
	}
		
	/* Pointer to registers */
	volatile uint32_t *msa; 	/* I2C Master Slave Address */
	volatile uint32_t *mdr;		/* I2C Master Data */
	volatile uint32_t *mcs;		/* I2C Master Control/Status */


	/* Get the base-address of used I2C-module */
	uint32_t base = I2C_Base[module];
	int32_t status_Transfer = 0U;
	int32_t status_Bus = 0U;
	
	/* Address - Pointer - Arithmetik */
	msa = (volatile uint32_t*)(base + I2C_MSA_OFFSET);
	mdr = (volatile uint32_t*)(base + I2C_MDR_OFFSET);
	mcs = (volatile uint32_t*)(base + I2C_MCS_OFFSET);

	/**< Check the status of the I2C bus */
	status_Bus = I2C_Bus_Status_Check(module);
	
	if(status_Bus != I2C_OK) /**< If bus is busy or error accured */
	{
		return I2C_Status_Handler(module, status_Bus);
	}
	
	/* 	
		Master writes the slave address to the I2CMSA register and configures
		the R/S bit for the desired transfer type.
		
		This address is 7-bits long followed by an eighth bit, which is
		a data direction bit (R/S bit in the I2CMSA register)	
	*/
	*msa = ((uint32_t)devSlave << 1U); /**< 0. Bit = R/S bit ==> Write -> 0 */
	
	/* Data is written to the I2CMDR register - what slave-register to read from */
	*mdr = reg;
	
	/* Master writes 0x3 to the I2CMCS register to initiate a transfer */
	*mcs = START_RUN;

	/* Wait until I2C controller is not busy (BUSY bit = 0) and check for error */
	/* If error accured return ERROR  */
	status_Transfer = I2C_Bus_Busy_Wait(mcs);
	
	if(status_Transfer != I2C_OK) 
	{
		return status_Transfer;
	}
	
	/* Send send data to slave-register */
	*mdr = data;
	
	/* Master writes 0x5 to the I2CMCS register to stop a transfer */ 
	*mcs = RUN_STOP;

	/* Wait until I2C controller is not busy (BUSY bit = 0) and check for error */
	/* If error accured reeturn -1 */
	status_Transfer = I2C_Bus_Busy_Wait(mcs);
	
	if(status_Transfer != I2C_OK) 
	{
		return status_Transfer;
	}
	
	/* No errors accured succeded! */
	return I2C_OK;
}
/*==============================================================================*/


int32_t I2C_ReadReg(uint8_t module, uint8_t devSlave, uint8_t reg, uint8_t* data)
{
	if (module >= 4U) /**< Protection agianst out of scope usage */
	{
    	return I2C_E_MODULE;;
	}
	
	if (data == NULL) /**< Protection against NULL pointer - undefined behaviour */
	{
    	return I2C_E_ERROR;
	}

	if (devSlave > 0x7FU) /**< Check if slave address is in range for 7 bit format */
	{
    	return I2C_E_ERROR;
	}

	/* Pointer to registers */
	volatile uint32_t *msa; 	/* I2C Master Slave Address */
	volatile uint32_t *mdr;		/* I2C Master Data */
	volatile uint32_t *mcs;		/* I2C Master Control/Status */
	
	/* Get the base-address of used I2C-module */
	uint32_t base = I2C_Base[module];
	int32_t status_Transfer = 0U;
	int32_t status_Bus = 0U;
	
	/* Address - Pointer - Arithmetik */
	msa = (volatile uint32_t*)(base + I2C_MSA_OFFSET);
	mdr = (volatile uint32_t*)(base + I2C_MDR_OFFSET);
	mcs = (volatile uint32_t*)(base + I2C_MCS_OFFSET);
	
	/**< Check the status of the I2C bus */
	status_Bus = I2C_Bus_Status_Check(module);
	
	if(status_Bus != I2C_OK) /**< If bus is busy or error accured */
	{
		return I2C_Status_Handler(module, status_Bus);
	}
	

	/* 	
		Master writes the slave address to the I2CMSA register and configures
		the R/S bit for the desired transfer type.
		
		This address is 7-bits long followed by an eighth bit, which is
		a data direction bit (R/S bit in the I2CMSA register)	
	*/
	*msa = ((uint32_t)devSlave << 1U); /**< 0. Bit = R/S bit ==> Write -> 0 */
	
	/* Data is written to the I2CMDR register - what slave-register to read from */
	*mdr = reg;
	
	/* 3. START + RUN */
	/* Master writes 0x3 to the I2CMCS register to initiate a transfer */
	*mcs = START_RUN;
	
	/* Wait until I2C controller is not busy (BUSY bit = 0) and check for error */
	/* If error accured reeturn status */
	status_Transfer = I2C_Bus_Busy_Wait(mcs);
	
	if(status_Transfer != I2C_OK) 
	{
		return status_Transfer;
	}
	
	/* 	
		Master writes the slave address to the I2CMSA register and configures
		the R/S bit for the desired transfer type.
		
		This address is 7-bits long followed by an eighth bit, which is
		a data direction bit (R/S bit in the I2CMSA register)	
	*/
	*msa = ((uint32_t)(devSlave << 1U) | 1U); /**< 0. Bit = R/S bit ==> Write -> 1. */
	
	/* Master writes 0x7 to the I2CMCS register to initiate a transfer */
	*mcs = START_RUN_STOP;
	
	/* Wait until I2C controller is not busy (BUSY bit = 0) and check for error */
	/* If error accured reeturn status */
	status_Transfer = I2C_Bus_Busy_Wait(mcs);
	
	if(status_Transfer != I2C_OK) 
	{
		return status_Transfer;
	}
	
	/* write data from I2CNDR register to *data - use only the lower 8 bits */
	*data = (uint8_t)(*mdr & 0xFF);

	return I2C_OK;
}
/*==============================================================================*/


int32_t I2C_ReadBurst(uint8_t module, uint8_t devSlave, uint8_t reg, uint8_t* buffer, uint8_t length)
{
	if (module >= 4U) /**< Protection agianst out of scope usage */
	{
 	   return I2C_E_MODULE;;
	}

	if(length == 0U)/**< Check for vlaid length */
	{
		return I2C_E_NOLEN;
	}

	if (buffer == NULL) /**< Protection against NULL pointer - undefined behaviour */
	{
    	return I2C_E_ERROR;
	}

	if (devSlave > 0x7FU) /**< Check if slave address is in range for 7 bit format */
	{
    	return I2C_E_ERROR;
	}
	
	/* Pointer to registers */
	volatile uint32_t *msa; 	/* I2C Master Slave Address */
	volatile uint32_t *mdr;		/* I2C Master Data */
	volatile uint32_t *mcs;		/* I2C Master Control/Status */
	
	/* Get the base-address of used I2C-module */
	uint32_t base = I2C_Base[module];
	int32_t status_Transfer = 0U;
	int32_t status_Bus = 0U;
	
	/* Address - Pointer - Arithmetik */
	msa = (volatile uint32_t*)(base + I2C_MSA_OFFSET);
	mdr = (volatile uint32_t*)(base + I2C_MDR_OFFSET);
	mcs = (volatile uint32_t*)(base + I2C_MCS_OFFSET);

	/**< Check the status of the I2C bus */
	status_Bus = I2C_Bus_Status_Check(module);
	
	if(status_Bus != I2C_OK) /**< If bus is busy or error accured */
	{
		status_Bus = I2C_Bus_Recovery(module, status_Bus); /**< Return the bus status error code */
	}
	
	if (status_Bus != I2C_OK) /**< If bus is busy or error accured */
	{
		return status_Bus; /**< Return the bus status error code */
	}
	
	/* 	
		Master writes the slave address to the I2CMSA register and configures
		the R/S bit for the desired transfer type.
		
		This address is 7-bits long followed by an eighth bit, which is
		a data direction bit (R/S bit in the I2CMSA register)	
	*/
	*msa = ((uint32_t)devSlave << 1U); /**< 0. Bit = R/S bit ==> Write -> 0 */
	
	/* Data is written to the I2CMDR register - what slave-register to read from */
	*mdr = reg;
	
	/* 3. START + RUN */
	/* Master writes 0x3 to the I2CMCS register to initiate a transfer */
	*mcs = START_RUN;
	
	/* Wait until I2C controller is not busy (BUSY bit = 0) and check for error */
	/* If error accured reeturn -1 */
	status_Transfer = I2C_Bus_Busy_Wait(mcs);
	
	if(status_Transfer != 0) 
	{
		return status_Transfer;
	}
	
	/* 	
		Master writes the slave address to the I2CMSA register and configures
		the R/S bit for the desired transfer type.
		
		This address is 7-bits long followed by an eighth bit, which is
		a data direction bit (R/S bit in the I2CMSA register)	
	*/
	*msa = ((uint32_t)(devSlave << 1U) | 1U); /**< 0. Bit = R/S bit ==> Write -> 1. */
	
	for(uint8_t i = 0U; i < length; i++)
	{
		if(i == 0U && length == 1U)/**<If ReadBurst ist used for a single regsiter */
		{
			/* Master writes 0x7 to the I2CMCS register to initiate and end a transfer */
			*mcs = START_RUN_STOP;
		}
		else if(i == 0U && length > 1U)
		{
			/* Master writes 0xB to the I2CMCS register to initiate a transfer */
			*mcs = START_RUN_ACK;
		}
		else if(i == (length - 1U))
		{
			/* Master writes 0x5 to the I2CMCS register to end a transfer */
			*mcs = RUN_STOP;
		}
		else
		{
			/* Master writes 0x9 to the I2CMCS register to initiate next transfer */
			*mcs = RUN_ACK;
		}

		/* Wait until I2C controller is not busy (BUSY bit = 0) and check for error */
		/* If error accured return status */
		status_Transfer = I2C_Bus_Busy_Wait(mcs);
	
		if(status_Transfer != 0) 
		{
			return status_Transfer;
		}
		
		/* write data from I2CNDR register to *data - use only the lower 8 bits */
		buffer[i] = (uint8_t)(*mdr & 0xFF);
	}
	
	return I2C_OK;
}

/*==============================================================================*/

int32_t I2C_Bus_Status_Check(uint8_t module)
{	
	if (module >= 4U)
	{
 	   return I2C_E_MODULE;;
	}

	/**< Address of the I2C module and register */
	uint32_t I2C_Module = I2C_Base[module]; 

	uint32_t I2C_Bus_Monitor = I2C_Module + I2C_MBMON_OFFSET; /**< I2C Master Bus Monitor - I2CMBMON */

	uint32_t I2C_MCS = I2C_Module + I2C_MCS_OFFSET; /**< I2C Master Control/Status - I2CMCS */

	/**< Pointers to I2C registers */
	volatile uint32_t  *mbmon; 	/**< Pointer to I2C Master Bus Monitor */
	volatile uint32_t  *mcs; 	/**< Pointer to I2C Master Control/Status */

	/* Assign register addresses */
	mbmon = (volatile uint32_t *)(I2C_Bus_Monitor);
	mcs = (volatile uint32_t *)(I2C_MCS);

	
	uint32_t Bus_Monitor = *mbmon; /**< local variable to prevend multiple dereferences */

	/**< Check SDA, SCL and BUSY */


	if((Bus_Monitor & (1U << I2C_SCL_PIN)) == I2C_OK) 
	{
		return I2C_E_SCL_LOW; /**< SCL is low - slave is holding the bus */
	}

	
	if((Bus_Monitor & (1U << I2C_SDA_PIN)) == I2C_OK) 
	{
		return I2C_E_SDA_LOW; /**< SDA is low - bus is busy */
	}


	if(((*mcs) & I2C_MCS_BUSBSY) != I2C_OK) 
	{
		return I2C_E_BUSBSY; /**< BUSY bit is set - bus is busy */
	}

	return I2C_OK;
}


/*==============================================================================*/


static int32_t I2C_Bus_Recovery_Release_Reinit_Check(uint8_t module)
{
	int32_t new_Status = I2C_OK; /**< Store the new bus status after recovery attempt */
	uint8_t port = I2C_Config[module].I2C_Port;
	uint8_t SCL = I2C_Config[module].I2C_SCL_Pin;
	uint8_t SDA = I2C_Config[module].I2C_SDA_Pin;

	GPIO_Pin_Release_High(port, SCL); /**< release SCL (high) */
	GPIO_Pin_Release_High(port, SDA); /**< release SDA (high) */
	I2C_Delay_us(5U); /**< Wait 5 us to stabilize */

	if (GPIO_ReadPin(port, SCL) == 0U)
    {
		GPIO_AFSEL_Configure(port, SCL, 1U); /**< Set SCL as GPIO */
		GPIO_AFSEL_Configure(port, SDA, 1U); /**< Set SDA as GPIO */
        return I2C_E_SCL_LOW;
    }

    if (GPIO_ReadPin(port, SDA) == 0U)
    {
		GPIO_AFSEL_Configure(port, SCL, 1U); /**< Set SCL as GPIO */
		GPIO_AFSEL_Configure(port, SDA, 1U); /**< Set SDA as GPIO */
        return I2C_E_SDA_LOW;
    }

	new_Status = I2C_Init(module, port, SCL, SDA); /**< Re-initialize the I2C module */

	if (new_Status != I2C_OK)
	{
		return new_Status;
	}

	I2C_Delay_us(5U); /**< Wait 5 us to stabilize */

	new_Status = I2C_Bus_Status_Check(module); /**< Check the status of the I2C bus */

	return new_Status; /**< Bus recovered successfully */

}

/*==============================================================================*/

static int32_t I2C_Bus_Recovery_Stop_Sequence(uint8_t module)
{
	uint8_t port = I2C_Config[module].I2C_Port;
	uint8_t SCL = I2C_Config[module].I2C_SCL_Pin;
	uint8_t SDA = I2C_Config[module].I2C_SDA_Pin;

	uint32_t timeout_Start = GetTickCounter(); /**< Store the start time for timeout */
	/**< SDA is high - STOP condition */

	/*************************** SDA & SCL low ***************************/

	GPIO_Pin_Drive_Low(port, SCL); /**< Drive SCL low */
	GPIO_Pin_Drive_Low(port, SDA); /**< Drive SDA low */
	I2C_Delay_us(5U); /**< Wait 5 us for pins to stabilize */

	/*************************** SCL high - SDA high ***************************/
	
	GPIO_Pin_Release_High(port, SCL); /**< Drive SCL high */
	I2C_Delay_us(5U); /**< Wait 5 us for stable high*/

	while (GPIO_ReadPin(port, SCL) == 0U) /**< if SCL is still low - slave is holding the bus - cannot recover */
	{
		if ((GetTickCounter() - timeout_Start) >= I2C_TIMEOUT_MS)
		{
			return I2C_Bus_Recovery_Release_Reinit_Check(module); /**< Re-initialize the I2C module */
		}
	}

	I2C_Delay_us(5U); /**< Wait 5 us for pins to stabilize */


	GPIO_Pin_Release_High(port, SDA); /**< Drive SDA high */
	I2C_Delay_us(5U); /**< Wait 5 us for pins to stabilize */

	if (GPIO_ReadPin(port, SDA) == 0U) /**< if SDA is still low - slave is holding the bus - cannot recover */
	{
		return I2C_Bus_Recovery_Release_Reinit_Check(module); /**< Re-initialize the I2C module */
	}

	I2C_Delay_us(250U); /**< Wait the recommended delay to get accurate high readings */

	return I2C_Bus_Recovery_Release_Reinit_Check(module); /**< Re-initialize the I2C module */

}					

/*==================================================================================================*/

static int32_t I2C_Bus_Recovery_SDA(uint8_t module)
{
	if (module >= 4U)
	{
		return I2C_E_MODULE;
	}

	if (I2C_Config[module].I2C_Module_Initialized == 0U)
	{
		return I2C_E_NOT_INIT;
	}

	uint8_t port = I2C_Config[module].I2C_Port;
    uint8_t SCL = I2C_Config[module].I2C_SCL_Pin;
    uint8_t SDA = I2C_Config[module].I2C_SDA_Pin;
    uint32_t timeout = 0U;

	/* SDA is low - bus is busy - try to recover by toggling SCL */
	GPIO_AFSEL_Configure(port, SCL, 0U); /**< Set SCL as GPIO */
	GPIO_AFSEL_Configure(port, SDA, 0U); /**< Set SDA as GPIO */

	I2C_Delay_us(5U);

	GPIO_Pin_Release_High(port, SDA);
	GPIO_Pin_Release_High(port, SCL);

	timeout = GetTickCounter();
	while (GPIO_ReadPin(port, SCL) == 0U) /**< if SCL is still low - slave is holding the bus - cannot recover */
	{
		if ((GetTickCounter() - timeout) >= I2C_TIMEOUT_MS)
		{
			GPIO_AFSEL_Configure(port, SCL, 1U); /**< Set SCL as GPIO */
			GPIO_AFSEL_Configure(port, SDA, 1U); /**< Set SDA as GPIO */
			return I2C_E_SCL_LOW;
		}
	}
	
	I2C_Delay_us(5U); /**< least amount time in high-phase */

	for (uint8_t i = 0; i < 9; i++)
	{
		
		/**< SDA is low - bus is busy - toggle SCL */
		GPIO_Pin_Drive_Low(port, SCL); /**< Drive SCL low */
		I2C_Delay_us(5U); /**< Wait the recommended delay to get accurate high readings */


		GPIO_Pin_Release_High(port, SCL); /**< Drive SCL high */
		I2C_Delay_us(5U); /**< Wait the recommended delay to get accurate high readings */
		
		timeout = GetTickCounter();

		while (GPIO_ReadPin(port, SCL) == 0U)
		{	
			if((GetTickCounter() - timeout) >= I2C_TIMEOUT_MS)
			{
				GPIO_AFSEL_Configure(port, SCL, 1U); /**< Set SCL as GPIO */
				GPIO_AFSEL_Configure(port, SDA, 1U); /**< Set SDA as GPIO */
				return I2C_E_SCL_LOW; /**< Re-initialize the I2C module */
			}
		}	


		if (GPIO_ReadPin(port, SDA) == 1U)
		{
			I2C_Delay_us(5U); /**< Wait the recommended delay to get accurate high readings */

			if(GPIO_ReadPin(port, SDA) == 1U) /**< check if SDA still high */
			{
				return I2C_Bus_Recovery_Stop_Sequence(module); /**< Try to send STOP condition */
			}
		}
		
		
	}
	
	return I2C_Bus_Recovery_Release_Reinit_Check(module);
}

/*==================================================================================================*/

static int32_t I2C_Bus_Recovery(uint8_t module, int32_t bus_Status)
{	
	if (module >= 4U)
	{
    	return I2C_E_MODULE;
	}

	if (I2C_Config[module].I2C_Module_Initialized == 0U)
	{
		return I2C_E_NOT_INIT; /**< I2C module not initialized */
	}

	int32_t new_Bus_Status = I2C_OK; /**< Store the new bus status after recovery attempt */
	uint32_t timeout = 0U;
	/**< Port and Pin information */

	uint8_t port = I2C_Config[module].I2C_Port;
	uint8_t SCL = I2C_Config[module].I2C_SCL_Pin;
	uint8_t SDA = I2C_Config[module].I2C_SDA_Pin;

	switch (bus_Status)
	{
		case I2C_E_SCL_LOW:
			/* SCL is low - slave is holding the bus - cannot recover */
			
			timeout = GetTickCounter();
			
			while ((GetTickCounter() - timeout) < I2C_TIMEOUT_MS)
			{
				if(GPIO_ReadPin(port, SCL) == 1U)
				{
					return I2C_Bus_Recovery_Release_Reinit_Check(module); /**< Re-initialize the I2C module */
				}
			}
			
			return I2C_E_SCL_LOW;
		
		case I2C_E_BUSBSY:
			/* BUSY bit is set - bus is busy */
			/* Re-initialize the I2C module */
			

			I2C_Delay_us(5U);

			new_Bus_Status = I2C_Bus_Status_Check(module); /**< Check the status of the I2C bus */

			if(new_Bus_Status == I2C_OK)
			{
				return new_Bus_Status;
			}
			/*==================================================================================================*/

			uint8_t SDA_State = GPIO_ReadPin(port, SDA);
			uint8_t SCL_State = GPIO_ReadPin(port, SCL);


			if(SDA_State && SCL_State)
			{
				new_Bus_Status = I2C_Init(module, port, SCL, SDA);
				if(new_Bus_Status != I2C_OK)
				{
					return new_Bus_Status;
				}

				new_Bus_Status = I2C_Bus_Status_Check(module);
				return new_Bus_Status;
			}

			if((!SDA_State) && SCL_State)
			{
				return I2C_Bus_Recovery_SDA(module);
			}

			if(SCL_State == 0U)
			{
				timeout = GetTickCounter();

				while(GPIO_ReadPin(port, SCL) == 0U)
				{
					if((GetTickCounter() - timeout) >= I2C_TIMEOUT_MS)
					{
						return I2C_E_SCL_LOW;
					}
				}

				return I2C_Bus_Recovery_Release_Reinit_Check(module);
			}

			return I2C_Bus_Recovery_Release_Reinit_Check(module);


		case I2C_E_SDA_LOW:
			return I2C_Bus_Recovery_SDA(module);
			

		default:
			/* Unknown error - try to recover by re-initializing the I2C module */

			return I2C_Bus_Recovery_Release_Reinit_Check(module); /**< Re-initialize the I2C module */
	}
}

/*==============================================================================*/

int32_t I2C_Bus_Busy_Wait(volatile uint32_t *mcs)
{	
	/* Insert counter var to track time spend waiting */
	uint32_t timeout_Start = GetTickCounter();
	
	/* Wait until I2C controller is not busy (BUSY bit = 0) */
	while((*mcs & I2C_MCS_BUSY) != 0U)
	{
		if((GetTickCounter() - timeout_Start) >= I2C_TIMEOUT_MS)
		{
			return I2C_E_TIMEOUT; /**< Bus timeout - return error code */
		}
	}
	
	/* Update status of mcs after bus is done */
	uint32_t status_E = *mcs;
	
	/* Check for communication errors */
	if((status_E & I2C_MCS_ALL_ERRORS) != 0) 
	{
		if ((status_E & I2C_MCS_ARBLST) != 0U)
		{
			return I2C_E_ARBLST;
		}

		if ((status_E & I2C_MCS_ADRACK) != 0U)
		{
			return I2C_E_ADRACK;
		}

		if ((status_E & I2C_MCS_DATACK) != 0U)
		{
			return I2C_E_DATACK;
		}

		if ((status_E & I2C_MCS_CLKTO) != 0U)
		{
			return I2C_E_CLKTO;
		}
		if ((status_E & I2C_MCS_ERROR) != 0U)
		{
   	 		return I2C_E_ERROR;
		}
	}

	return I2C_OK;
}
/*==============================================================================*/


int32_t I2C_Status_Handler(uint8_t module, int32_t I2C_Status_Read)
{
	int32_t status = 0U;
	
	if((I2C_Status_Read) != 0)
	{
		status = I2C_Status_Read;

		if (I2C_E_ARBLST)
		{
			I2C_Bus_Recovery(module, status); /**< Return the bus status error code */
		} 

		if (I2C_E_ADRACK)
		{
		
		} 
		
		if (I2C_E_DATACK)
		{
			
		}

		if (I2C_E_ERROR)
		{
			
		}

		if (I2C_E_TIMEOUT)
		{
			return I2C_E_TIMEOUT;
		}

	
		if (I2C_E_SCL_LOW)
		{
			I2C_Bus_Recovery(module, status); /**< Return the bus status error code */
		}

		if (I2C_E_SDA_LOW)
		{
			I2C_Bus_Recovery(module, status); /**< Return the bus status error code */
		}

		if (I2C_E_BUSBSY)
		{
			I2C_Bus_Recovery(module, status); /**< Return the bus status error code */
		}


		
	}
	
}
/*==============================================================================*/
