#ifndef TRANSPORT_USB_CDC_TRANSPORT_H
#define TRANSPORT_USB_CDC_TRANSPORT_H

#include <stdbool.h>
#include "config/station_config.h"

bool UsbCdc_TrySend(const char *line);
bool UsbCdc_TakeLine(char line[STATION_LINE_SIZE]);
bool UsbCdc_TakeError(void);

#endif
