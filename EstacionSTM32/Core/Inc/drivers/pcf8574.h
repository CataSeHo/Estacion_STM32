#ifndef DRIVERS_PCF8574_H
#define DRIVERS_PCF8574_H

#include <stdbool.h>
#include <stdint.h>

/* Addresses use the 7-bit representation used in the GUI. */
bool Pcf8574_Read(uint8_t address, uint8_t *value);
bool Pcf8574_Write(uint8_t address, uint8_t value);
bool Pcf8574_Probe(uint8_t address);

#endif
