#include "drivers/pcf8574.h"
#include "main.h"

extern I2C_HandleTypeDef hi2c1;

bool Pcf8574_Read(uint8_t address, uint8_t *value)
{
    return HAL_I2C_Master_Receive(&hi2c1, address << 1, value, 1, 3) == HAL_OK;
}

bool Pcf8574_Write(uint8_t address, uint8_t value)
{
    return HAL_I2C_Master_Transmit(&hi2c1, address << 1, &value, 1, 3) == HAL_OK;
}

bool Pcf8574_Probe(uint8_t address)
{
    return HAL_I2C_IsDeviceReady(&hi2c1, address << 1, 1, 2) == HAL_OK;
}
