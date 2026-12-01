#!/usr/bin/env python3
"""Read TLSR8258 GPIO / pin-mux / UART registers from a *running* chip over SWire (no halt).

  uv run --with pyserial python -u swire_regs.py [-p PORT] [-c MHz] dump
  uv run --with pyserial python -u swire_regs.py watch        # print GPIO input/output changes live
Wiring: CH340 TX -> 1k -> SWS, RX -> SWS, GND common.
"""
import argparse, importlib.util, sys, time
from pathlib import Path

spec = importlib.util.spec_from_file_location(
    "fl", Path.home() / "homeassistant/fortify-soil-sensor-zs-304z/backup/TLSR825xComFlasher-macos.py")
fl = importlib.util.module_from_spec(spec); spec.loader.exec_module(fl)
import serial

PORTS = "ABCDE"
FIELDS = ["in", "ie", "oen", "out", "pol", "ds", "gpio", "irq"]


def rd(sp, addr, n):
    for _ in range(5):
        r = fl.sws_read_data(sp, addr, n)
        if r is not None:
            return bytes(r)
    raise IOError(f"read 0x{addr:x} failed")


def gpio_block(sp):
    b = rd(sp, 0x580, 0x28)          # 0x580..0x5a7: 5 ports x 8 regs
    mux = rd(sp, 0x5a8, 8)           # PA..PD 2 bits per pin
    return {p: dict(zip(FIELDS, b[i * 8:i * 8 + 8])) for i, p in enumerate(PORTS)}, mux


def dump(sp):
    g, mux = gpio_block(sp)
    print("pin   func         dir  out in  pol  irq")
    for i, p in enumerate(PORTS):
        r = g[p]
        for bit in range(8):
            m = 1 << bit
            if r["gpio"] & m:
                func = "GPIO"
            else:
                func = f"mux{(mux[i * 2 + bit // 4] >> ((bit % 4) * 2)) & 3}" if i < 4 else "special"
            d = "in " if r["oen"] & m else "OUT"
            print(f"P{p}{bit}   {func:<12} {d}  {int(bool(r['out'] & m))}   {int(bool(r['in'] & m))}   "
                  f"{int(bool(r['pol'] & m))}    {int(bool(r['irq'] & m))}")
    print("raw 0x580..0x5a7:", " | ".join(" ".join(f"{g[p][f]:02x}" for f in FIELDS) for p in PORTS))
    print("mux 0x5a8..0x5af:", mux.hex(" "))
    print("uart 0x090..0x09f:", rd(sp, 0x90, 16).hex(" "))
    print("i2c/spi 0x5b6..0x5b7:", rd(sp, 0x5b6, 2).hex(" "))


def watch(sp):
    prev = None
    while True:
        g, _ = gpio_block(sp)
        cur = {(p, f): g[p][f] for p in PORTS[:4] for f in ("in", "out", "oen")}
        if prev:
            for k, v in cur.items():
                x = v ^ prev[k]
                for bit in range(8):
                    if x >> bit & 1:
                        print(f"{time.strftime('%H:%M:%S')} P{k[0]}{bit} {k[1]} -> {v >> bit & 1}", flush=True)
        prev = cur


ap = argparse.ArgumentParser()
ap.add_argument("-p", default="/dev/cu.usbserial-120")
ap.add_argument("-c", type=int, default=54)
ap.add_argument("op", choices=["dump", "watch"])
a = ap.parse_args()
sp = serial.Serial(a.p, 921600, timeout=0.1)
fl.drain_input(sp)
assert fl.set_sws_speed(sp, a.c * 1_000_000), "no SWire answer"
print("chip id 0x7e:", rd(sp, 0x7e, 2).hex(" "), " cpu 0x602:", rd(sp, 0x602, 1).hex())
dump(sp) if a.op == "dump" else watch(sp)
