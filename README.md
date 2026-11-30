# ZG-205Z-c — router firmware for the HOBEIAN ZG-205Z/A (24 GHz presence)

Board "ZG-205Z V3.0" (Tuya `_TZE200_crq3r3la`), TLSR8258F512, MoreSense 24 GHz radar daughter board.
Mains powered (USB-C), so this is a **Zigbee router** (Telink SDK `libzb_router`), based on Telink's
`sampleLight` app with the light control replaced by an occupancy sensor.

- Pins (read live from stock over SWire): `../../zg205z-backup/PINMAP.md`
- Radar UART protocol (sniffed): `../../zg205z-radar/PROTOCOL.md`
- Quirk: `quirk/zg205z_c.py` (manufacturer `HOBEIAN`, model `ZG-205Z-c`)

## Behaviour
- Polls the radar every 300 ms (`58 30`), parses the report (`59 30`, 20 bytes).
- Occupancy = target present; cleared after *hold time* (0x0010, default 30 s) without a target.
- Motion state: moving (held 1.5 s after the last moving frame) / still / none. Target distance in cm.
- Settings are sent to the radar at boot and on change (with ack + 3 tries), then `d1 00`, `d1 01` like stock.
- No report for 10 s → radar reconfigured, counter 0x5212.
- Button: short = blink (or start joining when not joined); 5 s = leave + factory new.
- LED (active low): join/identify blinks, optional flash on motion (0x5210, default off).
- CPU at 48 MHz like stock and sampleLight (a 24 MHz build booted and read the radar, but stopped answering ZCL).

## Attributes (cluster 0x0406, no manufacturer code)
| id | type | meaning |
|---|---|---|
| 0x0000 | bitmap8 | occupancy |
| 0x0010 | u16 s | hold time |
| 0x5200 | u16 cm | target distance |
| 0x5201 | enum8 | motion state 0 none / 1 still / 2 moving |
| 0x5202 | u16 cm | motion range (radar d2), default 600 |
| 0x5203 | u8 1..10 | motion sensitivity (radar 35 = 10 − x), default 3 |
| 0x5204 | u16 cm | small motion range (radar 39), default 450 |
| 0x5205 | u8 1..10 | small motion sensitivity (radar 3b), default 5 |
| 0x5206/0x5207 | u16 | radar 34 / 3a (stock 0, meaning unknown) |
| 0x5208 | u16 | radar 04 (stock 10, meaning unknown) |
| 0x5210 | bool | LED on motion |
| 0x5211 | u8 | radar commands without ack in the last configuration |
| 0x5212 | u16 | radar reconfigurations after silence |
| 0x5213 | u8 | write 1: settings to defaults |

## Build / flash
    zg205z/build.sh                      # Docker tc32 toolchain -> bin-local/ZG205Z.bin
    ERASE_NV=1 zg205z/flash_mac.sh       # SWire, halts the running CPU (-c 54 for stock at 48 MHz)
OTA image: `python3 make_z/zigbee_ota.py bin-local/ZG205Z.bin -p bin-local -n ZG205Z`
