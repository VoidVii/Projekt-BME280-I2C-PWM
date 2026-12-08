#ifndef I2C_H_
#define I2C_H_

#include <stdint.h>

/*============================== I2C Module Registers and Definitions ==============================*/
/* Array for module selection */
extern uint32_t I2C_Base[];

#define I2C_TIMEOUT_MS	2U /* Timeout in milliseconds */


/*==============================================================================*/

/* Base-Address: I2C0 - I2C3 -> Datasheet */
#define I2C_0_BASE		0x40020000U
#define I2C_1_BASE		0x40021000U
#define I2C_2_BASE		0x40022000U
#define I2C_3_BASE		0x40023000U

/*==============================================================================*/

/*==============================================================================*/

/* START and STOP Conditions - STOP=1, START=1, and RUN=1 */
#define START_RUN		0x03U
#define RUN_STOP		0x05U
#define START_RUN_STOP	0x07U
#define START_RUN_ACK	0x0BU
#define RUN_ACK			0x09U

/*==============================================================================*/

/* I2C_MCS (Master Control/Status) bits */
#define I2C_MCS_BUSY 	(1U << 0U) /**< Bus is busy */
#define I2C_MCS_ERROR 	(1U << 1U) /**< Some Error accured */
#define I2C_MCS_ADRACK 	(1U << 2U) /**< Address not aknowledged */
#define I2C_MCS_DATACK 	(1U << 3U) /**< Data not aknowledged */
#define I2C_MCS_ARBLST 	(1U << 4U) /**< Abritation failed - Bus conection lost */
#define I2C_MCS_BUSBSY 	(1U << 6U) /**< Bus busy - 1 = busy / 0 =idle */
#define I2C_MCS_CLKTO 	(1U << 7U) /**< Clock out low timeout - slave is holding the bus */
/*==============================================================================*/


/* Bus error return values*/
#define I2C_OK			 0	/**< No error */
#define I2C_E_ERROR		-1	/**< General error */
#define I2C_E_ADRACK	-2	/**< Address not acknowledged */
#define I2C_E_DATACK	-3	/**< Data not acknowledged */
#define I2C_E_ARBLST	-4	/**< Arbitration lost */
#define I2C_E_BUSBSY	-6 	/**< Bus busy */
#define I2C_E_CLKTO		-7	/**< Clock out low timeout - slave is holding the bus */

#define I2C_E_NOLEN		-5	/**< No length specified (buffer) */
#define I2C_E_TIMEOUT	-8	/**< Bus timeout - wait for BUSY = 0 */
#define I2C_E_SDA_LOW	-9 	/**< SDA is low - bus is busy */
#define I2C_E_SCL_LOW	-10 	/**< SCL is low - slave is holding the bus */
#define I2C_E_NOT_INIT	-11	/**< I2C module not initialized */
#define I2C_E_MODULE 	-12 /**< No valid modul selection */

/* All Bus-Communication Errors  */
#define I2C_MCS_ALL_ERRORS (I2C_MCS_ARBLST | I2C_MCS_ERROR | I2C_MCS_ADRACK | I2C_MCS_DATACK | I2C_MCS_CLKTO)


/*==============================================================================*/

/* TPR - Value - Calculation - Datasheet - "normal speed" values*/
#define SCL_LP		6U
#define SCL_HP		4U
#define SCL_CLK 	100000U /**< 100KHz */

/*==============================================================================*/

/* I2CMCR Vlaue to set I2C Master */
#define I2C_MCR_MASTER		0x10U

/*==============================================================================*/
/* I2C - Module */
#define I2C_0 0U 
#define I2C_1 1U 
#define I2C_2 2U 
#define I2C_3 3U 

/*==============================================================================*/

/*
	Base:
	I2C 0: 0x4002.0000
	I2C 1: 0x4002.1000
	I2C 2: 0x4002.2000
	I2C 3: 0x4002.3000 
*/				
#define I2C_MSA_OFFSET		0x000U /* I2C Master Slave Address */
#define I2C_MCS_OFFSET		0x004U /* I2C Master Control/Status */
#define I2C_MDR_OFFSET		0x008U /* I2C Master Data */
#define I2C_MTPR_OFFSET		0x00CU /* I2C Master Timer Period */
#define I2C_MCR_OFFSET		0x020U /* I2C Master Configuration */
#define I2C_MBMON_OFFSET	0x02CU /* I2C Master Bus Monitor  */


/*==============================================================================*/

/* I2C Master Bus Monitor (I2CMBMON) bits */
#define I2C_SDA_PIN		1U /* I2C-SDA Pin in I2CMBMON*/
#define I2C_SCL_PIN		0U /* I2C-SCL Pin in I2CMBMON */

/*==============================================================================
 *                                FUNCTION PROTOTYPES
 *==============================================================================*/

/**< Check the status of the I2C bus */
int32_t I2C_Bus_Status_Check(uint8_t module);


/**
*@brief Initialize the I2C-BUS
*
*@param module 		Used I2C - module (0-3) 
*@param port		GPIO-Port used for I2C
*@param pin_I2CSCL 	GPIO-Pin used for I2C-SCL
*@param pin_I2CSDA	GPIO-Pin used for I2C-SDA
*/
int32_t I2C_Init(uint8_t module, uint8_t port, uint8_t pin_I2CSCL, uint8_t pin_I2CSDA);

/*==============================================================================*/

/*==============================================================================*/
/**
*@brief Bus transfer status monitor and error detection
*
*@param	mcs		Master Control/Status mcs
*
*@note Transfer: ERROR => ARBLST | ERROR | ADRACK | DATACK | LKTO
*/
int32_t I2C_Bus_Busy_Wait(volatile uint32_t* mcs);

/*==============================================================================*/
/**
*@brief Error handling including feedbeck over LEDs (GPIO)
*
*@param I2C_Status_Read I2C-Bus Status from I2C_Bus_Busy_Wait
*/
int32_t I2C_Status_Handler(uint8_t module, int32_t I2C_Status_Read);

/*==============================================================================*/
/**
*@brief Write to slave in register with data
*
*@param module 		Used I2C - module (0-3) 
*@param devSlave	Slave device address (7-bit)
*@param reg 		Slave device register to write to
*@param data 		data to write in register
*
*@return	Returns specific Error-Code if an error accures 
*/
int32_t I2C_WriteReg(uint8_t module, uint8_t devSlave, uint8_t reg, uint8_t data);

/*==============================================================================*/
/**
*@brief Read from slave data in a register
*
*@param module 		Used I2C - module (0-3)
*@param devSlave	Slave device address (7-bit)
*@param reg 		Slave device register to writ to
*
*@return	Returns specific Error-Code if an error accures 
*/
int32_t I2C_ReadReg(uint8_t module, uint8_t devSlave, uint8_t reg , uint8_t* data);

/*==============================================================================*/
/**
*@brief Read multible times from slave data in a register
*
*@param module 		Used I2C - module (0-3)
*@param devSlave	Slave device address (7-bit)
*@param reg 		Slave device register to read from
*@param buffer		Buffer to store read data bytes 
*@param len			How many registers to read 
*
*@return	Returns the data from the slave data-registers or errors
*/
int32_t I2C_ReadBurst(uint8_t module, uint8_t devSlave, uint8_t reg, uint8_t* buffer, uint8_t len);

/*==============================================================================*/
#endif // I2C_H_
