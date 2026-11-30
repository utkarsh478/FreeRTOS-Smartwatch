#ifndef I2C_BUS_H
#define I2C_BUS_H

#include <stdbool.h>
#include <stdint.h>

/*
 * One I2C bus (I2C1), two users: the OLED and the MAX30102.
 */
void i2c_bus_init(void);
void i2c_bus_lock(void);
void i2c_bus_unlock(void);

//address = 0x3C (OLED) and 0x57 (MAX30102).


void i2c_bus_check(void);    // with the lock held:

/* read to access the reg of max(heart beat) sensor
 * addr = 7-bit address. Return true on success. */

bool i2c_read(uint8_t addr, uint8_t reg, uint8_t *buf, uint16_t len);
bool i2c_write(uint8_t addr, uint8_t reg, uint8_t value);

#endif
