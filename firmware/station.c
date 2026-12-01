#include "station.h"
#include "app/adc_acq.h"
#include "app/station_commands.h"
#include "peripherals/adc_input.h"
#include "peripherals/gpio_out.h"
#include "peripherals/pwm_out.h"
#include "transport/usb_cdc_transport.h"
#include <string.h>

static char pending[STATION_REPLY_SIZE];

void Station_Init(void)
{
    GpioOut_Init();
    PwmOut_Init();
    AdcInput_Init();
}

void Station_Task(void)
{
    if (pending[0]) {
        if (!UsbCdc_TrySend(pending)) return;
        pending[0] = 0;
    }
    if (StationCommands_ScanTask(pending)) return;

    char line[STATION_LINE_SIZE];
    if (UsbCdc_TakeLine(line)) {
        StationCommands_Execute(line, pending);
    } else if (UsbCdc_TakeError()) {
        strcpy(pending, "ERR LINEA_O_COLA\n");
    } else {
        AdcAcq_Task(pending);
    }
}
