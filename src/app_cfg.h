#pragma once
/* ZG-205Z-c application configuration (Zigbee router, mains powered). */

#define UART_PRINTF_MODE            0
#define USB_PRINTF_MODE             0
#define ZBHCI_UART                  0
#define TOUCHLINK_SUPPORT           0
#define FIND_AND_BIND_SUPPORT       0
#define VOLTAGE_DETECT_ENABLE       0
#define FLASH_PROTECT_ENABLE        1
#define MODULE_WATCHDOG_ENABLE      1
#define MODULE_UART_ENABLE          1   // radar UART (DMA)

#define CLOCK_SYS_CLOCK_HZ          48000000    // as sampleLight and stock; at 24 MHz the device stopped answering ZCL

#include "version_cfg.h"
#include "board_zg205z.h"
#include "stack_cfg.h"

#define ZCL_GROUP_SUPPORT               0   // not needed for a sensor
#define ZCL_OCCUPANCY_SENSING_SUPPORT   1
#define ZCL_ILLUMINANCE_MEASUREMENT_SUPPORT 1
#define ZCL_OTA_SUPPORT                 1
#define ZCL_GP_SUPPORT                  0
#define ZCL_WWAH_SUPPORT                0

typedef enum {
    EV_POLL_ED_DETECT,
    EV_POLL_HCI,
    EV_POLL_IDLE,
    EV_POLL_MAX,
} ev_poll_e;
