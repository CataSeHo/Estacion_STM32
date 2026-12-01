#include "transport/usb_cdc_transport.h"
#include "station.h"
#include "main.h"
#include "usb_device.h"
#include "usbd_cdc_if.h"
#include "usbd_cdc.h"
#include <string.h>

extern USBD_HandleTypeDef hUsbDeviceFS;

#define RX_SLOTS 8u
#define LINE_SIZE STATION_LINE_SIZE

/* USB callback produces complete lines. The main loop consumes them. */
static char rx[RX_SLOTS][LINE_SIZE];
static volatile uint8_t rx_head, rx_tail;
static volatile uint8_t rx_error;
static uint8_t rx_length, discard;
static char tx[STATION_REPLY_SIZE];

void Station_UsbRx(const uint8_t *data, uint32_t length)
{
    while (length--) {
        uint8_t c = *data++;
        if (c == '\r') continue;
        if (c == '\n') {
            uint8_t next = (rx_head + 1u) % RX_SLOTS;
            if (discard || (rx_length && next == rx_tail)) {
                rx_error = 1;
            } else if (rx_length) {
                rx[rx_head][rx_length] = 0;
                __DMB();
                rx_head = next;
            }
            rx_length = discard = 0;
        } else if (c < 32 || c > 126 || rx_length >= LINE_SIZE - 1) {
            discard = 1;
        } else if (!discard) {
            rx[rx_head][rx_length++] = (char)c;
        }
    }
}

/* Keep the CDC transmit buffer alive until the USB stack releases it. */
bool UsbCdc_TrySend(const char *line)
{
    bool sent = false;
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    USBD_CDC_HandleTypeDef *cdc = hUsbDeviceFS.pClassData;
    if (hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED && cdc && !cdc->TxState) {
        strcpy(tx, line);
        if (CDC_Transmit_FS((uint8_t *)tx, (uint16_t)strlen(tx)) == USBD_OK)
            sent = true;
    }
    __set_PRIMASK(mask);
    return sent;
}

bool UsbCdc_TakeLine(char line[STATION_LINE_SIZE])
{
    if (rx_head == rx_tail) return false;
    __DMB();
    strcpy(line, rx[rx_tail]);
    __DMB();
    rx_tail = (rx_tail + 1u) % RX_SLOTS;
    return true;
}

bool UsbCdc_TakeError(void)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    bool error = rx_error != 0;
    rx_error = 0;
    __set_PRIMASK(mask);
    return error;
}
