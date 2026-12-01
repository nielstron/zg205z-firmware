# custom firmware for the HOBEIAN ZG-205Z/A

This is custom firmware for the mentioned Zigbee presence and light detector. You can find below a tutorial to flash it. 

> Everything below this paragraph is AI generated.

## Hardware

| Board front | Back of the board in the housing |
|---|---|
| ![ZG-205Z V3.0 board, component side](docs/images/board-front.jpg) | ![ZG-205Z V3.0 board, back, in the housing](docs/images/board-back-in-housing.jpg) |

Left: TLSR8258 (centre left, 24 MHz crystal), USB-C power, button, the 24 GHz radar module (right, header
`VIN GND OUT TX-PM6 RX-PM7`), and the light pipe (loose clear part). The 5-pin programming header is at the bottom
left; pin 1 is the square pad: **VCC, GND, SWS**, then two more signals.

**Opening the case**
1. Remove the rubber feet on the back.
2. Remove the screws below them.
3. Lift off the plastic cover.

**Flashing** (SWire): connect GND and SWS (CH340 TX → 1 kΩ → SWS, RX → SWS) and power the board via USB-C;
a 3.3 V adapter supply is too weak once the radar runs. Then run `./flash_mac.sh` (see [below](#build--flash--ota)).
Back up the stock flash first: it holds the MAC address and calibration at 0x76000, and also your
Zigbee network key, so never publish such a dump.

## Behaviour
- Polls the radar (`58 30`, default every 300 ms), parses the report (`59 30`).
- Occupancy = target present; cleared after *hold time* (0x0010, default 30 s) without a target.
- Motion state from the radar's motion class: moving (large, held for the moving hold time) / medium / still (small) / none.
  Target distance in cm.
- Radar settings are sent at boot and on change (ack + tries), then `d1 00`, `d1 01` like stock.
  No radar report for the silence time → radar power-cycled via PB6 (like stock) and configured again.
- Light: PB5 voltage in mV = lux (like stock), 0 below the zero point, measured every 5 s;
  ZCL value `10000·log10(lux)+1`; default reporting on ~10 % change.
- **Heartbeat**: every 300 s one report (occupancy, distance, motion state, uptime) straight to the coordinator with APS ack,
  independent of bindings, so ZHA never marks the device unavailable. After 3 unacknowledged heartbeats in a row the chip
  resets (on 2026-12-01 the radio stopped delivering frames for ~3 h while CPU and radar kept running; a reset fixed it).
- Button: short = blink (or join when not joined); 5 s = leave + factory new.
- LED (active low): join/identify blinks, optional flash on motion.
- CPU at 48 MHz like stock (a 24 MHz build stopped answering ZCL). Watchdog on. Do **not** build with `-Os`
  (tc32-gcc switch-table bug, see `makefile`).


## Identity
Board "ZG-205Z V3.0" (Tuya `_TZE200_crq3r3la`, TS0225 family), TLSR8258F512, MoreSense 24 GHz radar daughter
board, light sensor on PB5. Mains powered (USB-C), so this is a **Zigbee router** (Telink SDK `libzb_router`),
based on Telink's `sampleLight` with the light control replaced by an occupancy + illuminance sensor.
Every setting is a Zigbee attribute (stored in NV), exposed in Home Assistant by the ZHA quirk in `quirk/`.

| | value |
|---|---|
| Manufacturer code | `0x1141` (Telink) |
| Image type | `0x0246` = pvvx numbering `0x02nn`: `02` TLSR825x, `nn` hardware ID 70, assigned by pvvx ([pvvx.github.io#48](https://github.com/pvvx/pvvx.github.io/issues/48), [ID table](https://github.com/pvvx/pvvx.github.io#id-numbers-of-alternative-firmware)). Builds 1.1 to 1.3 used `0x023F` (ID 63, since given to another device), builds before 1.1 `0x0205` |
| File version | `0x01043001` = app 1.4, Zigbee stack 3.0.01 |
| Basic cluster | manufacturer `HOBEIAN`, model `ZG-205Z-c` |


## Attributes

Occupancy Sensing 0x0406 (no manufacturer code):

| id | type | meaning | default |
|---|---|---|---|
| 0x0000 | bitmap8 | occupancy | |
| 0x0010 | u16 s | hold time | 30 |
| 0x5200 | u16 cm | target distance | |
| 0x5201 | enum8 | motion state 0 none / 1 still (small) / 2 moving (large) / 3 medium | |
| 0x5202 | u16 cm | motion (large) max range, radar `d2` | 600 |
| 0x5203 | u8 1..10 | motion sensitivity, radar `35` = 10 − x | 3 |
| 0x5204 | u16 cm | small motion max range, radar `39` | 450 |
| 0x5205 | u8 1..10 | small motion sensitivity, radar `3b` = 10 − x | 5 |
| 0x5206 | u16 cm | motion (large) **minimum** range, radar `34` | 0 |
| 0x5207 | u16 cm | small motion minimum range, radar `3a` | 0 |
| 0x5208 | u16 s | radar's own hold time, radar `04` (stock sends its fading time) | 10 |
| 0x5210 | bool | LED flash on motion | off |
| 0x5211 | u8 | radar commands without ack in the last configuration | |
| 0x5212 | u16 | radar restarts after silence | |
| 0x5213 | u8 | write 1: all settings to defaults | |
| 0x5220 | u16 s | heartbeat interval (0 = off, 10..7000) | 300 |
| 0x5221 | u8 | unacknowledged heartbeats in a row before a reset (0 = never) | 3 |
| 0x5222 | u16 ms | radar poll period (100..5000, multiple of 50) | 300 |
| 0x5223 | u16 ms | moving hold time | 1500 |
| 0x5224 | u16 s | radar restart after this long without a report (0 = never) | 10 |
| 0x5225 | u16 ms | radar ack timeout | 300 |
| 0x5226 | u8 | tries per radar command | 3 |
| 0x5227 | u16 s | OTA query interval (0 = off, ≥ 60) | 300 |
| 0x5230 | u8 | unacknowledged heartbeats in a row | |
| 0x5231 | u32 s | uptime | |
| 0x5232 | u16 | boot count (NV) | |

Illuminance Measurement 0x0400:

| id | type | meaning | default |
|---|---|---|---|
| 0x0000 | u16 | measured value `10000·log10(lux)+1`, 0 = dark | |
| 0x5000 | u16 s | measurement interval (0 = off) | 5 |
| 0x5001 | u16 mV | zero point: readings below are 0 lx | 20 |
| 0x5002 | u16 | coefficient: lux = mV × coef / 1000 | 1000 |
| 0x5003 | u16 lx | linear lux (read only) | |
| 0x5004 | u16 mV | raw PB5 voltage (read only) | |
| 0x5005 | u16 lx | write the true illuminance → coefficient = ref × 1000 / mV | |

The radar ignores the medium class (`36`/`37`/`38` are never acked), so it is not exposed.
Settings v1 (firmware 1.0) are migrated on the first boot of 1.1: radar settings kept, new fields get defaults.

## Build / flash / OTA
    tools/fetch_sdk.sh     # once: Telink SDK + tc32 + pvvx helpers from pvvx/ZigbeeTLc@c249d8a (sha256-checked) into sdk/
    ./build.sh             # Docker image fortify-arteco-build -> bin/ZG205Z.bin, bin/1141-0246-<ver>-ZG205Z.zigbee
                           # and bin/1141-023f-<ver>-ZG205Z-to-id70.zigbee (see below)
    ./flash_mac.sh         # SWire (CH340: TX->1k->SWS, RX->SWS), halts the CPU, keeps NV; ERASE_NV=1 coming from stock
OTA: copy the `.zigbee` next to HA's local zigpy index (`/config/zigpy_ota/index.json`, model `ZG-205Z-c`), reload ZHA,
`update_entity`, `update.install`.

**Devices on 1.1 to 1.3 (image type `0x023F`)** ask for updates with that image type, and the OTA client only accepts
an image whose header carries the type it asked for. `1141-023f-<ver>-ZG205Z-to-id70.zigbee` is the same firmware with
a `0x023F` header (index entry `image_type` 575): install it once; from then on the device asks for `0x0246`.

## Tools
- `tools/radar-logger/`: serial logger with a click-to-label web page for sniffing the radar UART.
- `tools/swire_regs.py`: dump/watch GPIO, pin-mux and UART registers of a running chip over SWire.
