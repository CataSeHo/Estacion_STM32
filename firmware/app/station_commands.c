#include "app/station_commands.h"
#include "app/adc_acq.h"
#include "drivers/pcf8574.h"
#include "peripherals/gpio_out.h"
#include "peripherals/pwm_out.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t scan_addr;
static char scan_result[561];
static unsigned scan_used;

static int number(const char *s, unsigned lo, unsigned hi, unsigned *value)
{
    if (!s || *s < '0' || *s > '9') return 0;
    char *end;
    unsigned long n = strtoul(s, &end, s[0] == '0' && (s[1] == 'x' || s[1] == 'X') ? 16 : 10);
    if (*end || n < lo || n > hi) return 0;
    *value = (unsigned)n;
    return 1;
}

static int pcf_address(unsigned a)
{
    return a == 0x20 || a == 0x21 || a == 0x38 || a == 0x39;
}

void StationCommands_Execute(char *line, char reply[STATION_REPLY_SIZE])
{
    char *args[7];
    unsigned count = 0, a, b, c;
    for (char *s = strtok(line, " "); s; s = strtok(NULL, " ")) {
        if (count == 7) { strcpy(reply, "ERR SINTAXIS\n"); return; }
        args[count++] = s;
    }
    if (!count) return;
#define IS(i, s) ((i) < count && strcmp(args[i], s) == 0)
    strcpy(reply, "ERR SINTAXIS\n");
    if (count == 1 && IS(0, "PING")) {
        strcpy(reply, "OK PONG\n");
    } else if (count == 2 && IS(0, "I2C") && IS(1, "SCAN")) {
        scan_addr = 8;
        scan_used = 0;
        reply[0] = 0;
    } else if (IS(0, "PCF") && number(count >= 3 ? args[2] : NULL, 8, 119, &a) && pcf_address(a)) {
        uint8_t value;
        if (count == 3 && IS(1, "RD")) {
            if (Pcf8574_Read(a, &value))
                snprintf(reply, STATION_REPLY_SIZE, "OK PCF 0x%02X 0x%02X\n", a, (unsigned)value);
            else snprintf(reply, STATION_REPLY_SIZE, "ERR PCF 0x%02X SIN_RESPUESTA\n", a);
        } else if (count == 4 && IS(1, "WR") && number(args[3], 0, 255, &b)) {
            if (Pcf8574_Write(a, b))
                snprintf(reply, STATION_REPLY_SIZE, "OK WR 0x%02X 0x%02X\n", a, b);
            else snprintf(reply, STATION_REPLY_SIZE, "ERR PCF 0x%02X SIN_RESPUESTA\n", a);
        }
    } else if (count == 3 && IS(0, "OUT") && number(args[1], 1, 2, &a)) {
        if (IS(2, "ON")) GpioOut_Set(a, true);
        else if (IS(2, "OFF")) GpioOut_Set(a, false);
        else if (IS(2, "TOGGLE")) GpioOut_Set(a, !GpioOut_Get(a));
        else if (!IS(2, "RD")) return;
        snprintf(reply, STATION_REPLY_SIZE, "OK OUT %u %u\n", a, (unsigned)GpioOut_Get(a));
    } else if (count == 6 && IS(0, "PWM") && IS(1, "1") && IS(2, "FREQ") &&
               number(args[3], 10, 20000, &a) && IS(4, "DUTY") && number(args[5], 0, 100, &b)) {
        PwmOut_Set(a, b);
        snprintf(reply, STATION_REPLY_SIZE, "OK PWM %u %u\n", a, b);
    } else if (IS(0, "ADC")) {
        if (count == 2 && IS(1, "STOP")) {
            AdcAcq_Stop(reply);
        } else if (IS(2, "0")) {
            if (count == 3 && IS(1, "RD")) {
                AdcAcq_Read(reply);
            } else if (IS(1, "STREAM") && count == 4 && number(args[3], 20, 5000, &a)) {
                AdcAcq_Stream(a, 0, reply);
            } else if (IS(1, "STREAM") && count == 5 && number(args[3], 20, 5000, &a) &&
                       number(args[4], 250, 4000, &c) && STATION_ADC_COUNTER_HZ % c == 0) {
                AdcAcq_Stream(a, c, reply);
            } else if (count == 5 && IS(1, "BLOCK") &&
                       number(args[3], 256, STATION_ADC_MAX_SAMPLES, &b) && !(b & (b - 1u)) &&
                       number(args[4], 250, 4000, &c) && STATION_ADC_COUNTER_HZ % c == 0) {
                AdcAcq_Block(b, c, reply);
            }
        }
    }
#undef IS
}

bool StationCommands_ScanTask(char reply[STATION_REPLY_SIZE])
{
    if (!scan_addr) return false;
    unsigned a = scan_addr++;
    if (Pcf8574_Probe(a) &&
        scan_used + 6 <= sizeof scan_result)
        scan_used += (unsigned)snprintf(scan_result + scan_used, sizeof scan_result - scan_used, " 0x%02X", a);
    if (scan_addr == 120) {
        scan_addr = 0;
        snprintf(reply, STATION_REPLY_SIZE, "OK I2C%s\n", scan_used ? scan_result : " NONE");
    }
    return true;
}
