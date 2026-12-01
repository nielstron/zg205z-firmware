/* HOBEIAN ZG-205Z/A V3.0 (Tuya _TZE200_crq3r3la), TLSR8258F512, MoreSense 24 GHz radar module.
 * Pins read live from the stock firmware 0x10013001 over SWire (zg205z-backup/PINMAP.md):
 *   PD7 UART TX -> radar RX-PM7, PA0 UART RX <- radar TX-PM6 (115200 8N1)
 *   PD3 button (active low), PC0 LED (active low)
 *   PB1, PB6 outputs driven high by the stock firmware (role unknown, kept the same)
 *   PB7 input (unknown, not the radar OUT; radar OUT is not used) */
#pragma once

#define BUTTON_PIN              GPIO_PD3
#define BUTTON_PRESSED          0
#define PD3_FUNC                AS_GPIO
#define PD3_INPUT_ENABLE        1
#define PD3_OUTPUT_ENABLE       0
#define PULL_WAKEUP_SRC_PD3     PM_PIN_PULLUP_10K

#define LED_PIN                 GPIO_PC0
#define LED_ON                  0
#define LED_OFF                 1
#define PC0_FUNC                AS_GPIO
#define PC0_INPUT_ENABLE        0
#define PC0_OUTPUT_ENABLE       1
#define PC0_DATA_OUT            LED_OFF

#define PB1_FUNC                AS_GPIO
#define PB1_INPUT_ENABLE        0
#define PB1_OUTPUT_ENABLE       1
#define PB1_DATA_OUT            1
#define PB6_FUNC                AS_GPIO
#define PB6_INPUT_ENABLE        0
#define PB6_OUTPUT_ENABLE       1
#define PB6_DATA_OUT            1

#define RADAR_UART_TX           UART_TX_PD7
#define RADAR_UART_RX           UART_RX_PA0
#define PULL_WAKEUP_SRC_PA0     PM_PIN_PULLUP_10K
#define RADAR_BAUD              115200

/* Light sensor: analog voltage on PB5 (stock firmware, adc_base_init(GPIO_PB5)); powered all the time. */
#define LIGHT_ADC_PIN           GPIO_PB5
/* PB6 = radar module power (stock switches it off for 1 s to restart the radar); PB1 = stock debug UART TX
   (bit-banged), PB7 = stock factory-test input. */
#define RADAR_POWER_PIN         GPIO_PB6

/* ADC pin for the SDK flash-safety voltage check (drv_platform_init, only used with a Zbit flash; this board
   has a GD 0x1360c8). PC5 as in sampleLight's 8258 boards; unused by the stock firmware (PB1 is driven by it). */
#define VOLTAGE_DETECT_ADC_PIN  GPIO_PC5
