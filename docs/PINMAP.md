# ZG-205Z V3.0 (HOBEIAN ZG-205Z/A) — TLSR8258 pin map

Read live from the running stock firmware 0x10013001 over SWire (`swire_regs.py dump` / `watch`), 2026-11-30.

| Pin | Stock config | Function | How identified |
|---|---|---|---|
| PD7 | mux 2 = UART TX | → radar RX-PM7 | pin mux + sniffed commands |
| PA0 | mux 2 = UART RX | ← radar TX-PM6 | pin mux, toggles with radar traffic |
| PD3 | GPIO input, idle 1 | button, active low (pull-up) | went 0 while pressed |
| PC0 | GPIO output, idle 1 | LED, active low | went 0 while button pressed (LED on) |
| PB1 | GPIO output, 1 | stock debug UART TX (bit-banged; toggles only when the firmware prints) | disassembly 2026-12-01 |
| PB6 | GPIO output, 1 | radar module power: stock switches it low for 1 s to restart the radar | disassembly 2026-12-01 |
| PB7 | GPIO input, reads 1 (10k pull-up) | factory-test input: low → prints `@@\|ZG-205Z\|...` and checks light ≥ 800 (not radar OUT) | disassembly 2026-12-01 |
| PB5 | ADC input | light sensor (always powered), 1.2 V ref, 1/8 prescaler: mV = lux | disassembly + 10 days of HA data |
| PA7 | SWS | debug | |
| PE0–PE3 | special | SPI flash | |

UART: 0x94 = 0x8019 (div 25), 0x96 bwpc 15, sysclk 48 MHz → 48e6/26/16 = 115385 baud (115200).
Radar OUT pin: not read by the stock firmware (no GPIO changed across occupied → unoccupied).
For a port: keep PB1/PB6 as outputs driven high like stock.
Light sensor on PB5 (corrected 2026-12-01: the earlier note "no light sensor" was wrong — stock reported illuminance
as Tuya DP106 and ZCL 0x0400; lux = PB5 mV, 0 below 20 mV, sampled every 5 s).
Radar UART protocol: ~/homeassistant/zg205z-radar/PROTOCOL.md
