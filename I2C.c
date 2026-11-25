#include "I2C.h"
#include "TM4C123GH6PM.h"       // TI - MCU - CMSIS - Hardware 
#include "GPIO.h"
#include "SysTick.h"

/*==============================================================================*/

/* Base-Address: I2C0 - I2C3 -> Datasheet */
uint32_t I2C_Base[] = {
	I2C_0_BASE,	
	I2C_1_BASE,	
	I2C_2_BASE,	
	I2C_3_BASE,	
};

/*==============================================================================*/


/**
 * @brief Check the status of the I2C bus
 * @param module The I2C module to check
 * @return The status of the I2C bus
 */
int32_t I2C_Bus_Status_Check(uint8_t module)
{	
	/**< Address of the I2C module and register */
	uint32_t I2C_Module = I2C_Base[module]; /**< Get the base-address of used I2C-module */

	uint32_t I2C_Bus_Monitor = I2C_Module + I2C_MBMON_OFFSET; /**< I2C Master Bus Monitor - I2CMBMON */

	uint32_t I2C_MCS = I2C_Module + I2C_MCS_OFFSET; /**< I2C Master Control/Status - I2CMCS */

	/**< Pointers to I2C registers */
	volatile uint32_t  *mbmon; 	/**< Pointer to I2C Master Bus Monitor */
	volatile uint32_t  *mcs; 	/**< Pointer to I2C Master Control/Status */

	/**< safe address of the registers */
	mbmon = (volatile uint32_t *)(I2C_Bus_Monitor);
	mcs = (volatile uint32_t *)(I2C_MCS);

	/**< local variable to prevend multiple dereferences */
	uint32_t Bus_Monitor = *mbmon;

	/**< Check SDA, SCL and BUSY */
	if((Bus_Monitor & (1U << I2C_SCL_PIN)) == 0U) 
	{
		return I2C_E_SCL_LOW; /**< SCL is low - slave is holding the bus */
	}

	
	if((Bus_Monitor & (1U << I2C_SDA_PIN)) == 0U) 
	{
		return I2C_E_SDA_LOW; /**< SDA is low - bus is busy */
	}


	if(((*mcs) & I2C_MCS_BUSBSY) != 0U) 
	{
		return I2C_E_BUSBSY; /**< BUSY bit is set - bus is busy */
	}

	return I2C_OK; /**< Bus is free - no errors */
}


/*==============================================================================*/

int32_t I2C_Bus_Recovery(uint8_t module)
{	
			/* 1. Count var up --> if reached limit return bus-timeout */
		
		/* 2. Manually reconfigure pins to GPIO */
		
		/* 3. Control SCL manually max. 9 ticks:
						low - high - SDA high/low? - high end
					If SDA still low - hard error - return error code */
		
		/* 4. Force SDA to low - SCL high --> SDA - high
					--> SDA on HIGH SCL from low to high  */
		
		/*  5. Reconfigute Pins back to I2C - reinitialize modul */
}

/**
*@brief Bus busy loop + Communication Error check 
*
*@param	mcs		Master Control/Status mcs
*
*@note ERROR => ARBLST | ADRACK | DATACK | 
*/
int32_t I2C_Bus_Busy_Wait(volatile uint32_t *mcs)
{	
	/* Insert counter var to track time spend waiting */
	uint32_t timeout_Start = GetTickCounter();
	
	/* Wait until I2C controller is not busy (BUSY bit = 0) */
	while((*mcs & I2C_MCS_BUSY) != 0U)
	{
		/* Busy � wait */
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
		if((status_E & I2C_MCS_ARBLST) != 0) /**< Abritation failed - Bus conection lost */
		{
			return I2C_E_ARBLST;
		} 
		if((status_E & I2C_MCS_ADRACK) != 0) /**< Address not aknowledged */
		{
			return I2C_E_ADRACK;
		} 
		if((status_E & I2C_MCS_DATACK) != 0)	/**< Data not aknowledged */
		{
			return I2C_E_DATACK;
		}
		if((status_E & I2C_MCS_ERROR) != 0) /**< Some Error accured */
		{
			return I2C_E_ERROR;
		}
	}

	return I2C_OK;
}
/*==============================================================================*/

/**
*@brief Light up LED's if error accured
*
*@param I2C_Status_Read 	I2C-Bus Status from I2C_Bus_Busy_Wait
*
*@note ARBLST(Green) | ADRACK (Red) | DATACK (Blue)
*/
void I2C_Status_Handler(int32_t I2C_Status_Read)
{
	if((I2C_Status_Read) != 0)
	{
		switch(I2C_Status_Read)
		{
			case I2C_E_ARBLST: /*< Abritation failed - Bus conection lost */
				GPIO_WritePin(GPIO_PORTF, GREEN_LED, ON);
				break;
			
			case I2C_E_ADRACK: /*< Address not aknowledged */
				GPIO_WritePin(GPIO_PORTF, RED_LED, ON);
				break;
			
			case I2C_E_DATACK: /*< Data not aknowledged */
				GPIO_WritePin(GPIO_PORTF, BLUE_LED, ON);
				break;
			case I2C_E_ERROR: /*< Some Error accured */
				GPIO_WritePin(GPIO_PORTF, RED_LED, ON);
				GPIO_WritePin(GPIO_PORTF, GREEN_LED, ON);
				GPIO_WritePin(GPIO_PORTF, BLUE_LED, ON);
				break;
			case I2C_E_TIMEOUT: /*< Bus timeout - wait for BUSY = 0 */
				GPIO_WritePin(GPIO_PORTF, RED_LED, ON);
				GPIO_WritePin(GPIO_PORTF, GREEN_LED, ON);
				break;
			case I2C_E_SCL_LOW: /*< SCL is stuck low - slave holds SCL low */
				GPIO_WritePin(GPIO_PORTF, GREEN_LED, ON);
				GPIO_WritePin(GPIO_PORTF, BLUE_LED, ON);
				break;
			case I2C_E_SDA_LOW: /*< SDA is stuck low  */
				GPIO_WritePin(GPIO_PORTF, RED_LED, ON);
				GPIO_WritePin(GPIO_PORTF, BLUE_LED, ON);
				break;
			case I2C_E_BUSBSY: /*< BUSY bit is set - bus is busy */
				GPIO_WritePin(GPIO_PORTF, RED_LED, ON);
				break;
		}
	}
}
/*==============================================================================*/

/**
*@brief Initialize the I2C-BUS
*@param module 		Used I2C - module (0-3)
*@param port		GPIO-Port used for I2C
*@param pin_I2CSCL	I2C SCL pin
*@param pin_I2CSDA	I2C SDA pin	
*/
void I2C_Init(uint8_t module, uint8_t port, uint8_t pin_I2CSCL, uint8_t pin_I2CSDA)
{	
		volatile uint32_t *mcr; 	/* I2C Master Configuration */
		volatile uint32_t *mtpr;	/* I2C Master Timer Period*/
		
		/* Get the base-address of used I2C-module */
		uint32_t base = I2C_Base[module];
	
		/* 	Calculate value for I2CMTPR 

				I2CMTPR register represents the number of system clock periods
				in one SCL clock period.	
				TPR = (System Clock/(2*(SCL_LP + SCL_HP)*SCL_CLK))-1;
				TPR = (20MHz/(2*(6+4)*100000))-1;
				TPR = 9
		*/
		uint32_t TPR = (SystemCoreClock / (2U * (SCL_LP + SCL_HP) *SCL_CLK)) - 1U;
	
		/* I2C0 Clock enable */
	  SYSCTL->RCGCI2C |= (1U << module); // I2C0 Clock enable
	
		/* Wait until change took place */
		while((SYSCTL->PRI2C & (1U << module)) == 0U){}
		
		/* GPIOB - Pin-Mux */
		GPIO_ConfigureI2C(port, pin_I2CSCL, pin_I2CSDA);
		
		/* Address - Pointer - Arithmetik */
		mcr = (volatile uint32_t *)(base + I2C_MCR_OFFSET);
		mtpr = (volatile uint32_t *)(base + I2C_MTPR_OFFSET);
	
		/* Initialize the I2C Master by writing the I2CMCR register with a value of 0x0000.0010. */
    *mcr = I2C_MCR_MASTER; 
	
		/* Write the I2CMTPR register with the value of TPR */
    *mtpr = TPR;    // f�r 20 MHz SCL = 100 kHz
}

/*==============================================================================*/

/** @brief Write data to a slave register
 * @param module Used I2C module (0-3)
 * @param devSlave Slave device address (7-bit)
 * @param reg Slave device register to write to
 * @param data Data to write
 * @return Returns 0 on success, specific error code if an error occurs
 */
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
		
	/* Pointer to registers */
	volatile uint32_t *msa; 	/* I2C Master Slave Address */
	volatile uint32_t *mdr;		/* I2C Master Data */
	volatile uint32_t *mcs;		/* I2C Master Control/Status */


	/* Get the base-address of used I2C-module */
	uint32_t base = I2C_Base[module];
	int32_t status = 0U;
	
	/* Address - Pointer - Arithmetik */
	msa = (volatile uint32_t*)(base + I2C_MSA_OFFSET);
	mdr = (volatile uint32_t*)(base + I2C_MDR_OFFSET);
	mcs = (volatile uint32_t*)(base + I2C_MCS_OFFSET);

	/**< Check the status of the I2C bus */
	I2C_Bus_Status_Check(module);
	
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
	status = I2C_Bus_Busy_Wait(mcs);
	
	if(status != 0) 
	{
		return status;
	}
	
	/* Send send data to slave-register */
	*mdr = data;
	
	/* Master writes 0x5 to the I2CMCS register to stop a transfer */ 
	*mcs = RUN_STOP;
	
	/* Wait until I2C controller is not busy (BUSY bit = 0) and check for error */
	/* If error accured reeturn -1 */
	status = I2C_Bus_Busy_Wait(mcs);
	
	if(status != 0) 
	{
		return status;
	}
	
	/* No errors accured succeded! */
	return 0;
}
/*==============================================================================*/

/**
*@brief Read from slave data in a register
*
*@param module 		Used I2C - module (0-3)
*@param devSlave	Slave device address (7-bit)
*@param reg 			Slave device register to writ to
*
*@return		Returns the data from the slave data-register
*@return		Returns specific Error-Code if an error accures 
*/
int32_t I2C_ReadReg(uint8_t module, uint8_t devSlave, uint8_t reg, uint8_t* data)
{
	/* Pointer to registers */
	volatile uint32_t *msa; 	/* I2C Master Slave Address */
	volatile uint32_t *mdr;		/* I2C Master Data */
	volatile uint32_t *mcs;		/* I2C Master Control/Status */
	
	/* Get the base-address of used I2C-module */
	uint32_t base = I2C_Base[module];
	int32_t status = 0U;
	
	/* Address - Pointer - Arithmetik */
	msa = (volatile uint32_t*)(base + I2C_MSA_OFFSET);
	mdr = (volatile uint32_t*)(base + I2C_MDR_OFFSET);
	mcs = (volatile uint32_t*)(base + I2C_MCS_OFFSET);
	
	I2C_Bus_Status_Check(module); /**< Check if bus is free - if not return error code */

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
	status = I2C_Bus_Busy_Wait(mcs);
	
	if(status != 0) 
	{
		return status;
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
	status = I2C_Bus_Busy_Wait(mcs);
	
	if(status != 0) 
	{
		return status;
	}
	
	/* write data from I2CNDR register to *data - use only the lower 8 bits */
	*data = (uint8_t)(*mdr & 0xFF);

	return 0;
}
/*==============================================================================*/

/**
*@brief Read multible times from slave data in a register
*
*@param module 		Used I2C - module (0-3)
*@param devSlave	Slave device address (7-bit)
*@param reg 			Slave device register to read from
*@param buffer		Buffer to store read data bytes 
*@param len				How many registers to read 
*
*@return	Returns the data from the slave data-registers or errors
*/
int32_t I2C_ReadBurst(uint8_t module, uint8_t devSlave, uint8_t reg, uint8_t* buffer, uint8_t length)
{
	/* Check for valid length */
	if(length == 0U)
	{
		return I2C_E_NOLEN;
	}

	I2C_Bus_Status_Check(module); /**< Check if bus is free - if not return error code */
	
	/* Pointer to registers */
	volatile uint32_t *msa; 	/* I2C Master Slave Address */
	volatile uint32_t *mdr;		/* I2C Master Data */
	volatile uint32_t *mcs;		/* I2C Master Control/Status */
	
	/* Get the base-address of used I2C-module */
	uint32_t base = I2C_Base[module];
	int32_t status = 0U;
	
	/* Address - Pointer - Arithmetik */
	msa = (volatile uint32_t*)(base + I2C_MSA_OFFSET);
	mdr = (volatile uint32_t*)(base + I2C_MDR_OFFSET);
	mcs = (volatile uint32_t*)(base + I2C_MCS_OFFSET);
	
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
	status = I2C_Bus_Busy_Wait(mcs);
	
	if(status != 0) 
	{
		return status;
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
		status = I2C_Bus_Busy_Wait(mcs);
	
		if(status != 0) 
		{
			return status;
		}
		
		/* write data from I2CNDR register to *data - use only the lower 8 bits */
		buffer[i] = (uint8_t)(*mdr & 0xFF);
	}
	
	return 0;
}

/*==============================================================================*/
