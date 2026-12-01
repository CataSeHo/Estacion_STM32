#ifndef STATION_H
#define STATION_H
#include <stdint.h>

void Station_Init(void);
void Station_Task(void);
void Station_UsbRx(const uint8_t *data, uint32_t length);

#endif
