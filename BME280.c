#include "BME280.h"
#include "I2C.h"

/*==============================================================================*/

/* BME280 - Variable */
static int32_t raw_Temp = 0U; /**< uncompensated temperature value */

static uint16_t dig_T1 = 0U; /**< first Compensation word  */
static int16_t dig_T2 = 0U;	/**< second Compensation word  */
static int16_t dig_T3 = 0U;	/**< third Compensation word  */

static int32_t t_fine; /**< Stores temperature for the calculation formula  */
static int32_t Temp = 0U; /**< Temperature in Celsius */

/* Buffer for read bytes  */
static uint8_t temp_Buffer[3U]; 	/**< Buffer for 3 Bytes (MSB; LSB, XLSB) */
static uint8_t dig_T_Buffer[6U];	/**< Buffer for 6 Bytes (Compensation words dig_T#) */

/*==============================================================================*/

/**
 * @brief Temperature reading and store in global variable dig_Tx
 * 
 * @return Status error code
 */
static int32_t BME280_Temp_Comp(void)
{

	uint8_t dig_T_Bytes = sizeof(dig_T_Buffer);
	
	int32_t bus_Status = I2C_ReadBurst(I2C_0, BME280_ADDR, BME280_REG__DIG_T1, dig_T_Buffer, dig_T_Bytes);
	
	if(bus_Status != I2C_OK)
	{
		return bus_Status;
	}
	/*
	Compensation words are named dig_T# for temperature compensation related values:
	0x88 / 0x89 dig_T1 [7:0] / [15:8] unsigned short
	0x8A / 0x8B dig_T2 [7:0] / [15:8] signed short
	0x8C / 0x8D dig_T3 [7:0] / [15:8] signed short
  	*/
	dig_T1 = (uint16_t)(((uint16_t) dig_T_Buffer[1U] << 8U) | ((uint16_t) dig_T_Buffer[0U]));
	dig_T2 = (int16_t)(((int16_t) dig_T_Buffer[3U] << 8U) | ((int16_t) dig_T_Buffer[2U]));
	dig_T3 = (int16_t)(((int16_t) dig_T_Buffer[5U] << 8U) | ((int16_t) dig_T_Buffer[4U]));
	
	return 0;
}

/*==============================================================================*/
/**
 * @brief Configure the temperature sensor
 *
 * @return Status error code
 *
 * @note Register 0xF4 �ctrl_meas�: 101(osrs_t = oversampling �16) 000(osrs_p) 11(Normal mode)
 */
static int32_t BME280_Temp_Config(void)
{
	/**<  Register 0xF4 �ctrl_meas�: 101(osrs_t = oversampling �16) 000(osrs_p) 11(Normal mode)*/
	uint8_t data2 = 0xA3;
	int32_t bus_Status = 0U;
	
	bus_Status = I2C_WriteReg(I2C_0, BME280_ADDR, BME280_CTRL_MEAS, data2);
	
	if(bus_Status != I2C_OK)
	{		
		return bus_Status;
	}
	return 0;
}

/*==============================================================================*/

/**
 * @brief Call sensor configuration and compansation 
 *
 * @returns Status error code
 *
 */
int32_t BME280_Init(void)
{
	int32_t bus_Status = 0U;
	
	bus_Status = BME280_Temp_Config();
	
	if( bus_Status != I2C_OK)
	{
		return bus_Status; 
	}
	
	bus_Status = BME280_Temp_Comp();
	
	if( bus_Status != I2C_OK)
	{
		return bus_Status; 
	}
	
	return 0;
}

/*==============================================================================*/

/**
 * @brief Compensate the temperature reading
 * @param adc_T The raw temperature value
 * @return The compensated temperature value
 * @note Returns temperature in DegC, resolution is 0.01 DegC. Output value of �5123� equals 51.23 DegC.
 */
static int32_t BME280_compensate_T(int32_t adc_T)
{
	int32_t var1, var2, T = 0U;
	/** Calculate the fine temperature value - datasheet */
	var1 = ((((adc_T>>3) - ((int32_t)dig_T1<<1))) * ((int32_t)dig_T2)) >> 11;
	
	var2 = (((((adc_T>>4) - ((int32_t)dig_T1)) * ((adc_T>>4) - ((int32_t)dig_T1))) >> 12) * ((int32_t)dig_T3)) >> 14;
	
	t_fine = var1 + var2; /**< Store the fine temperature value in global variable */
	T = (t_fine * 5 + 128) >> 8;
	return T;
}

/*==============================================================================*/
/**
 * @brief Read the temperature from the BME280 sensor
 * @return The temperature value in DegC / Status Error Code
 * @return Status error code
 */
int32_t BME280_Temp(void)
{
	uint8_t temp_Bytes = sizeof(temp_Buffer);
	int32_t status_read = I2C_ReadBurst(I2C_0, BME280_ADDR, BME280_MSB_T, temp_Buffer, temp_Bytes);
	
	if(status_read != I2C_OK)
	{		
		return status_read;
	}
	/* 0xFA ut[19:12] | 0xFB ut[11:4] | 0xFC ut[3:0] */
	raw_Temp = (((int32_t)temp_Buffer[0] << 12U) | ((int32_t)temp_Buffer[1] << 4U) | ((int32_t)temp_Buffer[2] >> 4U));	
	
	Temp = (BME280_compensate_T(raw_Temp) / 100);
	
	return Temp;
	
}

/*==============================================================================*/
