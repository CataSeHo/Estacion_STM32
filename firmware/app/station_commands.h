#ifndef APP_STATION_COMMANDS_H
#define APP_STATION_COMMANDS_H

#include <stdbool.h>
#include "config/station_config.h"

void StationCommands_Execute(char *line, char reply[STATION_REPLY_SIZE]);
bool StationCommands_ScanTask(char reply[STATION_REPLY_SIZE]);

#endif
