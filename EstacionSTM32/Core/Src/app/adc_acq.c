#include "app/adc_acq.h"
#include "peripherals/adc_input.h"
#include "main.h"
#include <stdio.h>
#include <string.h>

static uint16_t samples[STATION_ADC_MAX_SAMPLES];
static volatile uint16_t sample_count, sample_target, latest_adc;
static volatile uint32_t first_ms, last_ms;
static volatile uint8_t adc_ready, adc_fault;
static uint16_t send_index;
static uint8_t capture, block_header, stream;
static uint32_t stream_period, stream_next, sample_hz, capture_deadline;

void AdcAcq_OnSample(uint16_t value)
{
    latest_adc = value;
    adc_ready = 1;
    uint16_t i = sample_count;
    if (i < sample_target) {
        if (i == 0) first_ms = HAL_GetTick();
        samples[i] = value;
        if (i + 1u == sample_target) {
            last_ms = HAL_GetTick();
            AdcInput_StopTimer();
        }
        __DMB();
        sample_count = i + 1u;
    }
}

void AdcAcq_OnFault(void)
{
    adc_fault = 1;
}

static void format_adc(const char *prefix, char *reply)
{
    unsigned raw = latest_adc;
    unsigned mv = (raw * STATION_ADC_REFERENCE_MV + 2047u) / 4095u;
    snprintf(reply, STATION_REPLY_SIZE, "%s %u %u.%03u\n", prefix, raw, mv / 1000u, mv % 1000u);
}


/* Reject new acquisition requests while the previous block is queued for USB. */
static int acquisition_available(char *reply)
{
    if (capture) strcpy(reply, "ERR ADC_OCUPADO\n");
    else if (adc_fault) strcpy(reply, "ERR ADC_FALLO\n");
    else return 1;
    return 0;
}

void AdcAcq_Stop(char reply[STATION_REPLY_SIZE])
{
    stream = 0;
    sample_target = 0;
    capture = 0;
    adc_fault = 0;
    if (!AdcInput_Rearm()) {
        adc_fault = 1;
        strcpy(reply, "ERR ADC_FALLO\n");
        return;
    }
    AdcInput_SetRate(STATION_ADC_IDLE_HZ);
    strcpy(reply, "OK STOP\n");
}

void AdcAcq_Read(char reply[STATION_REPLY_SIZE])
{
    if (!acquisition_available(reply)) return;
    if (adc_ready) format_adc("OK ADC 0", reply);
    else strcpy(reply, "ERR ADC_SIN_MUESTRAS\n");
}

void AdcAcq_Stream(unsigned interval, unsigned rate, char reply[STATION_REPLY_SIZE])
{
    if (!acquisition_available(reply)) return;

    /* Restart conversions so the stream only reports samples from the new rate. */
    stream = 0;
    if (!AdcInput_Rearm()) {
        adc_fault = 1;
        strcpy(reply, "ERR ADC_FALLO\n");
        return;
    }
    adc_ready = 0;
    AdcInput_SetRate(rate ? rate : STATION_ADC_IDLE_HZ);
    stream_period = interval;
    stream_next = HAL_GetTick() + interval;
    stream = 1;

    if (rate) {
        snprintf(reply, STATION_REPLY_SIZE, "OK STREAM %u %u\n", interval, rate);
    } else {
        snprintf(reply, STATION_REPLY_SIZE, "OK STREAM %u\n", interval);
    }
}

void AdcAcq_Block(unsigned count, unsigned rate, char reply[STATION_REPLY_SIZE])
{
    if (!acquisition_available(reply)) return;
    /* Re-arm with the timer stopped to exclude an earlier conversion. */
    if (!AdcInput_Rearm()) {
        adc_fault = 1;
        strcpy(reply, "ERR ADC_FALLO\n");
        return;
    }
    sample_count = send_index = 0;
    block_header = stream = 0;
    sample_hz = rate;
    capture_deadline = HAL_GetTick() + 1000u + count * 1000u / rate;
    capture = 1;
    sample_target = count;
    AdcInput_SetRate(rate);
    strcpy(reply, "OK BLOCK\n");
}

static void capture_step(char *reply)
{
    if (adc_fault) {
        capture = 0;
        sample_target = 0;
        strcpy(reply, "ERR ADC_FALLO\n");
        return;
    }
    if (sample_count != sample_target) {
        if ((int32_t)(HAL_GetTick() - capture_deadline) >= 0) {
            capture = 0;
            sample_target = 0;
            adc_fault = 1;
            strcpy(reply, "ERR ADC_FALLO\n");
        }
        return;
    }
    if (!block_header) {
        snprintf(reply, STATION_REPLY_SIZE, "DATA %u %lu %lu\n", (unsigned)sample_target,
                 (unsigned long)sample_hz, (unsigned long)(last_ms - first_ms));
        block_header = 1;
    } else if (send_index < sample_target) {
        int n = snprintf(reply, STATION_REPLY_SIZE, "S %u", (unsigned)send_index);
        for (unsigned i = 0; i < 16 && send_index < sample_target; i++)
            n += snprintf(reply + n, STATION_REPLY_SIZE - (size_t)n, " %u", (unsigned)samples[send_index++]);
        strcpy(reply + n, "\n");
    } else {
        strcpy(reply, "END\n");
        sample_target = capture = 0;
        AdcInput_SetRate(STATION_ADC_IDLE_HZ);
    }
}


void AdcAcq_Task(char reply[STATION_REPLY_SIZE])
{
    if (capture) {
        capture_step(reply);
    } else if (stream && (int32_t)(HAL_GetTick() - stream_next) >= 0) {
        stream_next = HAL_GetTick() + stream_period;
        if (adc_ready && !adc_fault) format_adc("ADC 0", reply);
    }
}
