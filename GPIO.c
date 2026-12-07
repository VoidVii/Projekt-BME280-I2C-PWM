/**
 * @file GPIO.c
 * @brief GPIO (General Purpose Input/Output) hardware abstraction layer
 * 
 * This module provides low-level access to the GPIO peripherals on the
 * TM4C123GH6PM microcontroller. It handles port enabling, pin configuration,
 * and digital read/write operations using the AHB (Advanced High-performance
 * Bus) for faster access.
 */

#include "GPIO.h"
#include "TM4C123GH6PM.h"


/**
 * @brief Enable clock and AHB for a GPIO port
 * 
 * @param port Port number (GPIO_PORTA through GPIO_PORTF)
 * 
 * @note Must be called before any other GPIO operations on that port
 * @note Without clock enable, register writes will have no effect
 * @see GPIO_AHB_BASE definition in GPIO.h for AHB base addresses
 */
void GPIO_EnablePort(uint8_t port)
{
    /*
     * Activate AHB (Advanced High-performance Bus)
     * GPIO High-Performance Bus Control (GPIOHBCTL)
     */
    SYSCTL->GPIOHBCTL |= (1U << port);
    
    /*
     * Enable clock for the specified GPIO port
     * RCGCGPIO = Run Mode Clock Gating Control for GPIO
     * Base: 0x400FE000, Offset: 0x608
     */
    
    //SYSCTL_RCGCGPIO_R |= (1U << port);
    SYSCTL->RCGCGPIO |= (1U << port);
    
    /*
     * Wait for the port to be ready
     * PRGPIO = Peripheral Ready GPIO
     * Base: 0x400FE000, Offset: 0xA08
     */
    
    while ((SYSCTL->PRGPIO & (1U << port)) == 0U) {}
}

/**
 * @brief Configure a GPIO pin as digital output
 * 
 * @param port Port number (GPIO_PORTA through GPIO_PORTF)
 * @param pin  Pin number (0-7) to configure as output
 * 
 * @note GPIO_EnablePort() must be called first for this port
 * @note Pins default to input after reset
 * 
 * @see GPIO_ConfigureInput() for input configuration
 */
void GPIO_ConfigureOutput(uint8_t port, uint32_t pin)
{
    volatile uint32_t* lock;  /* Pointer to GPIOLOCK register */
    volatile uint32_t* cr;    /* Pointer to GPIOCR (Commit) register */
    volatile uint32_t* dir;  /* Pointer to GPIODIR register */
    volatile uint32_t* den;  /* Pointer to GPIODEN register */
    
    /* 
     * Calculate register addresses
     * GPIO Port A (AHB) base: 0x4005.8000
     * GPIO Port B (AHB) base: 0x4005.9000 
     */
		uint32_t base = GPIO_AHB_BASE + (port * 0x1000U);

    /*
     * Calculate register addresses
     * Protected pins (like PF0) require unlocking before configuration
     */
    lock = (volatile uint32_t*)(base + GPIO_LOCK_OFFSET);

    cr = (volatile uint32_t*)(base + GPIO_CR_OFFSET);
    
    dir = (volatile uint32_t*)(base + GPIO_DIR_OFFSET);

    den = (volatile uint32_t*)(base + GPIO_DEN_OFFSET);
    
     /*
     * Unlock the pin if it's protected
     * The GPIOLOCK register enables write access to GPIOCR.
     * Writing the magic key 0x4C4F434B ("LOCK") unlocks it.
     */
    *lock = 0x4C4F434BU;
    *cr |= (1U << pin);        /* Allow configuration changes */

    /* Configure pin as output (1 = output) */
    *dir |= (1U << pin);
    
    /* Enable digital functionality for this pin */
    *den |= (1U << pin);
}

/**
 * @brief Configure a GPIO pin as digital input with pull-up
 *  
 * @param port Port number (GPIO_PORTA through GPIO_PORTF)
 * @param pin  Pin number (0-7) to configure as input
 * 
 * @note Some pins (like PF0) are locked by default and need unlocking
 * @note Pull-up is enabled for use with switches (active low)
 * @warning For PF0, the unlock sequence is critical - see datasheet
 */
void GPIO_ConfigureInput(uint8_t port, uint32_t pin)
{
    volatile uint32_t* dir;   /* Pointer to GPIODIR register */
    volatile uint32_t* den;   /* Pointer to GPIODEN register */
    volatile uint32_t* lock;  /* Pointer to GPIOLOCK register */
    volatile uint32_t* cr;    /* Pointer to GPIOCR (Commit) register */
    volatile uint32_t* pur;   /* Pointer to GPIOPUR (Pull-Up) register */

		uint32_t base = GPIO_AHB_BASE + (port * 0x1000U);

    /*
     * Calculate register addresses
     * Protected pins (like PF0) require unlocking before configuration
     */
    lock = (volatile uint32_t*)(base + GPIO_LOCK_OFFSET);

    cr = (volatile uint32_t*)(base + GPIO_CR_OFFSET);

    dir = (volatile uint32_t*)(base + GPIO_DIR_OFFSET);

    den = (volatile uint32_t*)(base + GPIO_DEN_OFFSET);
    
    pur = (volatile uint32_t*)(base + GPIO_PUR_OFFSET);

    /*
     * Unlock the pin if it's protected
     * The GPIOLOCK register enables write access to GPIOCR.
     * Writing the magic key 0x4C4F434B ("LOCK") unlocks it.
     */
    *lock = 0x4C4F434BU;
    *cr |= (1U << pin);        /* Allow configuration changes */
    
    /* Enable internal pull-up resistor */
    *pur |= (1U << pin);
    
    /* Configure pin as input (0 = input) */
    *dir &= ~(1U << pin);
    
    /* Enable digital functionality */
    *den |= (1U << pin);
}

/**
 * @brief Write a digital value to a GPIO pin
 * 
 * @param port  Port number (GPIO_PORTA through GPIO_PORTF)
 * @param pin   Pin number (0-7) to write to
 * @param value 1 = HIGH, 0 = LOW
 * 
 * @note Pin must be configured as output first
 * @note Uses bit-specific addressing for atomic operations
 * 
 * @see GPIO_ConfigureOutput() to set up the pin first
 */
void GPIO_WritePin(uint8_t port, uint32_t pin, uint8_t value)
{
    volatile uint32_t* data;
    
		uint32_t base = GPIO_AHB_BASE + (port * 0x1000U);
		uint32_t pinmask = ((1U << pin) << 2U);

    data = (volatile uint32_t*)(base + GPIO_DATA_OFFSET + pinmask);
      
    if(value)
    {
        *data = (1U << pin);   /* Set pin HIGH */
    }
    else
    {
        *data = 0U;             /* Set pin LOW */
    }
}

/**
 * @brief Read the digital value from a GPIO pi
 * @param port Port number (GPIO_PORTA through GPIO_PORTF)
 * @param pin  Pin number (0-7) to read from
 * 
 * @return 1 if pin is HIGH, 0 if pin is LOW
 * 
 * @see GPIO_ConfigureInput() to set up the pin first
 */
uint32_t GPIO_ReadPin(uint8_t port, uint32_t pin)
{
    volatile uint32_t* data;
    
		uint32_t base = GPIO_AHB_BASE + (port * 0x1000U);
		uint32_t pinmask = ((1U << pin) << 2U);
    /*
     * Calculate address using bit-specific addressing
     * Same addressing scheme as GPIO_WritePin()
     */
    data = (volatile uint32_t*)
        (base + GPIO_DATA_OFFSET + pinmask);
      
    /* Read the register and return 1 if any bit is set */
    return ((*data) ? 1U : 0U);
}


/**
 * @brief Configure the GPIO Pin-Mux for I2C
 *
 * @param port Port number (GPIO_PORTA through GPIO_PORTF)
 * @param pin  Pin number (0-7) for I2CSCL
 * @param pin  Pin number (0-7) for I2CSDA
 *
 * @note Study Datasheet for which pin to use for I2C-Bus
 */
void GPIO_ConfigureI2C(uint8_t port, uint8_t pin_I2CSCL, uint8_t pin_I2CSDA)
{
		volatile uint32_t* afsel; /* Pointer to GPIOAFSEL */
    volatile uint32_t* den;   /* Pointer to GPIODEN */
		volatile uint32_t* odr;   /* Pointer to GPIOODR (Open Drain) */
		volatile uint32_t* pctl; 	/* Pointer to GPIOPCTL Port Control*/
		volatile uint32_t* pur; 	/* Pointer to GPIOPUR (Pull-Up) */
		
		/* calculatetd base address */
		uint32_t base = GPIO_AHB_BASE + (port * 0x1000U);
			
		/* PCTL I2C Pin Mask */
		uint32_t i2cpinmask = (1 << pin_I2CSCL) | (1 << pin_I2CSDA);
	
		/* Enable GPIO-Port for I2C */
		GPIO_EnablePort(port);
	
		/**** Pointer-Arithmetik for registers ****/
		/* Alternate Function Selec register */ 
		afsel =	(volatile uint32_t*)(base + GPIO_AFSEL_OFFSET);
	
		/* Port Control register */
		pctl = (volatile uint32_t*)(base + GPIO_PCTL_OFFSET);
	
	  /* Open Drain register */
		odr = (volatile uint32_t*)(base + GPIO_ODR_OFFSET);
	
			
		/* Pull-up resistor register */
		pur = (volatile uint32_t*)(base + GPIO_PUR_OFFSET);
	
		/* Digital enable register */
    den = (volatile uint32_t*)(base + GPIO_DEN_OFFSET);
		
		
		/* Alternate Function for SCL and SDA */
		*afsel |= i2cpinmask;
		
		/* Clear Port Control register - defined state (defensive) - pin mux 4 bits for each pin */
		*pctl &=	~((0xFU << (pin_I2CSCL * 4U)) | (0xFU << (pin_I2CSDA * 4U)));
		
		/* Set Port Control register */
		*pctl |= (PCTL_VALUE_I2C << (pin_I2CSCL * 4U)) | (PCTL_VALUE_I2C << (pin_I2CSDA * 4U));
		
		/* Opden Drain for SDA */
		*odr   |= (1U << pin_I2CSDA);
		
		/* Activate Pull-Up resistor */
		*pur |= i2cpinmask;
		
    /* Enable digital functionality */
    *den |= i2cpinmask;
}

void GPIO_AFSEL_Configure(uint8_t port, uint8_t pin, uint8_t enable)
{
  volatile uint32_t* afsel; /* Pointer to GPIOAFSEL */
  uint32_t base = GPIO_AHB_BASE + (port * 0x1000U);
  afsel = (volatile uint32_t*)(base + GPIO_AFSEL_OFFSET);

  if (enable)
  {
    *afsel |= (1U << pin);  /* Enable alternate function */
  }
  else
  {
    *afsel &= ~(1U << pin); /* Disable alternate function */
  }

}

void GPIO_Pin_Release_High(uint8_t port, uint8_t pin)
{
 
  volatile uint32_t* dir; /**< Pointer to GPIO DIR register */

  uint32_t base = GPIO_AHB_BASE + (port * 0x1000U); /**< Calculate base address */

  dir = (volatile uint32_t*)(base + GPIO_DIR_OFFSET); /**< Load pointer with base address */

  GPIO_WritePin(port, pin, OFF); /**< defined state for the pin */

  *dir &= ~(1U << pin); /**< Set direction to input (0) */
}

void GPIO_Pin_Drive_Low(uint8_t port, uint8_t pin)
{

  volatile uint32_t* dir; /**< Pointer to GPIO DIR register */
  uint32_t base = GPIO_AHB_BASE + (port * 0x1000U); /**< Calculate base address */

  dir = (volatile uint32_t*)(base + GPIO_DIR_OFFSET); /**< Load pointer with base address */

  GPIO_WritePin(port, pin, OFF); /**< Data must be 0 before switching to output to avoid bus conflicts */

  *dir |= (1U << pin); /**< Set direction to output (1) */
  
}
