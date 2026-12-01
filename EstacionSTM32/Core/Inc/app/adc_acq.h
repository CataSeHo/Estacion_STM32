#ifndef APP_ADC_ACQ_H
#define APP_ADC_ACQ_H

#include "config/station_config.h"

void AdcAcq_Stop(char reply[STATION_REPLY_SIZE]);
void AdcAcq_Read(char reply[STATION_REPLY_SIZE]);
void AdcAcq_Stream(unsigned interval, unsigned rate, char reply[STATION_REPLY_SIZE]);
void AdcAcq_Block(unsigned count, unsigned rate, char reply[STATION_REPLY_SIZE]);
void AdcAcq_Task(char reply[STATION_REPLY_SIZE]);

#endif
