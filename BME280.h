#ifndef BME280_H_
#define BME280_H_
#include <stdint.h>

/* 
	Connecting SDO to GND results in slave address 1110110 (0x76) 
*/
//#define BME280_ADDR 0x76
#define BME280_ADDR 0x76

/* 5.4.1 Register 0xD0 �id�
The �id� register contains the chip identification number chip_id[7:0]V*/
#define BME280_REG__DIG_T1	0x88 /**< dig_T# for temperature compensation */
#define BME280_CTRL_MEAS	0xF4 /**< pressure and temperature data acquisition options of the device */
#define BME280_MSB_T		0xFA /**< MSB part ut[19:12] of the raw temperature */
#define BME280_LSB_T		0xFB /**< LSB part ut[11:4] of the raw temperature */
#define BME280_XLSB_T 		0xFC /**< XLSB part ut[3:0] of the raw temperature */



/**
 * @brief Initialize the BME280 sensor
 *
 *	@return Status error code
 */
int32_t BME280_Init(void);


/**
 * @brief Read the temperature from the BME280 sensor
 *
 * @return The temperature value in DegC
 * @return Status error code 
 */
int32_t BME280_Temp(void);

#endif /* BME280_H_ */
