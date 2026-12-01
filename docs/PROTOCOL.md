# ZG-205Z/A radar module UART protocol (sniffed 2026-11-30)

Radar daughter board pins: VIN, GND, OUT, TX-PM6 (radar → main chip), RX-PM7 (main chip → radar).
UART 115200 8N1. Module: MoreSense SDK 0.2.0.2, customer firmware "zhongguan-20241216-ljh"
(MoreSense MS24-family 24 GHz FMCW; its datasheets put UART on PB6/PB7).
The radar prints an ASCII boot log on TX at power-up (includes "radar init fail! PMU_MODE_SEL does
not match pmu_mode from efuse!" — appears on every boot and after d1, the module works anyway).

## Frame format (both directions)

    DIR  CMD  LEN  payload[LEN]  SUM16-LE
    DIR = 0x58 main chip → radar, 0x59 radar → main chip
    SUM16 = (sum of all preceding bytes) & 0xFFFF, little-endian

## Host → radar commands

| CMD | LEN | payload | meaning (HA entity) | boot value |
|---|---|---|---|---|
| 30 | 0 | – | poll, sent every ~300 ms; answered by the 59 30 report | |
| 34 | 2 | u16 cm | large-motion **minimum** distance (Tuya DP3) | 0 |
| d2 | 2 | u16 cm | motion_detection_distance | 600 |
| 35 | 1 | u8 = 10 − HA | motion_detection_sensitivity | 7 (HA 3) |
| 36 | 2 | u16 cm | medium_motion_detection_distance — **radar does not ack** | 600 |
| 37 | 2 | u16 cm | medium-motion minimum distance (DP110) — **radar does not ack** | 0 |
| 38 | 1 | u8 = 10 − HA | medium_motion_detection_sensitivity — **radar does not ack** | 5 |
| 39 | 2 | u16 cm | small_motion_detection_distance | 450 |
| 3a | 2 | u16 cm | small-motion minimum distance (DP111) | 0 |
| 3b | 1 | u8 = 10 − HA | small_motion_detection_sensitivity | 5 |
| 04 | 2 | u16 s | radar hold time: stock sends its fading_time (DP102) with every full configuration, not on a runtime change | 10 |
| 33 | 0 | – | read config back | |
| d1 | 1 | 00 / 01 | radar off / on (restart); the radar re-prints its init error after it | |

Boot order: d1 01, 34, 35, d2, 36, 37, 38, 39, 3a, 3b, 04, 33, d1 00, d1 01, 33.
Runtime HA change: the one setting command, then d1 00, d1 01, 33.
Main-chip-only settings (never sent to the radar): fading_time, occupied↔unoccupied delays, LED.

## Radar → host

Ack: `59 CMD 01 00 SUM` (status 00 = OK) for 34 35 d2 39 3a 3b 04 d1. No reply at all to 36/37/38.

Config readback `59 33 12 …` (18 bytes), seen: `00 00 58 02 07 00 00 00 00 00 ff 00 00 00 c2 01 05 00`
= [large min u16][large max u16][large sens] (0, 600, 7) … [small min u16 @12][small max u16 @14][small sens @16] (0, 450, 5).
The stock parser ignores bytes 5–11 and 17 (no medium block: this radar ignores 36/37/38).

Report `59 30 14` (answer to the poll, every ~300 ms):

| byte | meaning |
|---|---|
| 3 | 01 target present, 00 no target (then all fields are 0) |
| 4 | motion class: 04 large, 08 medium, 10 small (stock DP101 = 1/2/3); distance live for large, held otherwise |
| 5–6 | u16 distance in mm, multiples of 88 mm (range bin) |
| 7–16 | always 0 so far |
| 17 | 10 normally, 11 during some long still stretches, 08 seen once just before a boot |
| 18 | 0 |
| 19–22 | u32 counter, +12/13 per report (~24 ms tick) |

Covering the radar with the person nearby kept byte 3 = 01 with a held distance; HA occupancy stayed on.

Stock DP123 "minimum_range" writes 34, 3a, 37 together (accepted only below both the large and small max distance).
Meanings from the stock firmware disassembly (2026-12-01; DP dispatch table at 0x2c074, sender functions 0xf1f4–0xf3a4).

## Tools

- `radar_logger.py` + `radar_logger.html`: serial logger with click-to-label web page (http://localhost:8765),
  writes `captures/<time>/{frames,raw,labels}.jsonl`. Run: `uv run --with pyserial python -u radar_logger.py`.
- `analyze_raw.py captures/<dir>`: re-parse raw.jsonl offline, interleaved with label events.
