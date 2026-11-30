#include "i2c_bus.h"

#include "main.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include "log.h"

extern I2C_HandleTypeDef hi2c1;

#define I2C_TIMEOUT_MS  50u

static SemaphoreHandle_t s_i2c_mutex;


//i2c mutex
void i2c_bus_init(void)
{

    s_i2c_mutex = xSemaphoreCreateMutex();
    configASSERT(s_i2c_mutex != NULL);

}

//take mutex
void i2c_bus_lock(void)
{
    xSemaphoreTake(s_i2c_mutex, portMAX_DELAY);
}

//release mutex
void i2c_bus_unlock(void)
{
    xSemaphoreGive(s_i2c_mutex);
}

//check if bus is ok to communicate
void i2c_bus_check(void)
{
    uint32_t err = HAL_I2C_GetError(&hi2c1);
    if (err == HAL_I2C_ERROR_NONE) {
        return;
    }

    char line[32];
    snprintf(line, sizeof line, "I2C error: 0x%02lX\r\n", (unsigned long)err);
    log_print(line);
}


bool i2c_read(uint8_t addr, uint8_t reg, uint8_t *buf, uint16_t len)
{
    i2c_bus_lock();
    HAL_StatusTypeDef st = HAL_I2C_Mem_Read(&hi2c1, (uint16_t)(addr << 1), reg,
                                            I2C_MEMADD_SIZE_8BIT, buf, len, I2C_TIMEOUT_MS);
    if (st != HAL_OK) i2c_bus_check();
    i2c_bus_unlock();
    return st == HAL_OK;
}


bool i2c_write(uint8_t addr, uint8_t reg, uint8_t value)
{
    i2c_bus_lock();
    HAL_StatusTypeDef st = HAL_I2C_Mem_Write(&hi2c1, (uint16_t)(addr << 1), reg,
                                             I2C_MEMADD_SIZE_8BIT, &value, 1, I2C_TIMEOUT_MS);
    if (st != HAL_OK) i2c_bus_check();
    i2c_bus_unlock();
    return st == HAL_OK;
}

