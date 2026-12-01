#!/bin/bash
# Flash ZG-205Z-c (bin/ZG205Z.bin) onto the ZG-205Z V3.0 over SWire from the Mac (CH340: TX->1k->SWS, RX->SWS).
# Halts the running CPU over SWire first (stock runs at 48 MHz -> -c 54). ERASE_NV=1 when coming from stock.
# MAC (0x76000) and RF calibration (0x77000) are never written; checked against the stock backup afterwards.
set -u
IMG=${IMG:-$(cd "$(dirname "$0")" && pwd)/bin/ZG205Z.bin}
# FLASHER_DIR: folder with backup/TLSR825xComFlasher-macos.py (pvvx's TLSR825xComFlasher.py with macOS fixes)
cd "${FLASHER_DIR:-$HOME/homeassistant/fortify-soil-sensor-zs-304z}"
# REF: this unit's stock dump (only 0x76000..0x77FFF, MAC + RF calibration, is compared; the dump itself is private)
REF=${REF:-$HOME/homeassistant/zg205z-backup/stock_full.bin}
W=$(mktemp -d)
P=${P:-/dev/cu.usbserial-120}
C=${C:-54}
swire() { P="$P" C="$C" uv run -q --with pyserial python - "$@" <<'PY'
import importlib.util, os, serial, sys, time
spec = importlib.util.spec_from_file_location('fl', 'backup/TLSR825xComFlasher-macos.py')
fl = importlib.util.module_from_spec(spec); spec.loader.exec_module(fl)
s = serial.Serial(os.environ['P'], 921600, timeout=0.1); fl.drain_input(s)
assert fl.set_sws_speed(s, int(os.environ['C']) * 1_000_000), 'no SWire answer'
for a in sys.argv[1:]:
    addr, val = (int(x, 0) for x in a.split('='))
    fl.rd_sws_wr_addr_usbcom(s, addr, bytearray([val]))
    time.sleep(0.05)
print('cpu [0x602] =', fl.sws_read_data(s, 0x602, 1))
PY
}
fl() { uv run -q --with pyserial python -u backup/TLSR825xComFlasher-macos.py -p "$P" -t 0 -c "$C" "$@" 2>&1 \
       | perl -pe 'BEGIN { $/ = "\r"; $| = 1 } s/\r/\n/' | grep --line-buffered -v -E '^\s*$' \
       | perl -ne 'BEGIN { $| = 1 } if (/(Read from|Write to|Erase Sector at) 0x([0-9a-f]+)/i) { print "progress: $1 0x$2\n" if ++$n % 16 == 1; next } print'; return "${PIPESTATUS[0]}"; }
fail() { echo "FLASH_FAILED: $*"; exit 1; }
SIZE=$(stat -f %z "$IMG")

echo "=== ZG-205Z-c: flash $IMG ($SIZE bytes, sha256 $(shasum -a 256 "$IMG" | cut -c1-16)) via $P at -c $C, $(date +%T)"
echo "--- 0/5 halt CPU"
swire 0x0602=0x05 || fail "halt"
if [ "${ERASE_NV:-0}" = 1 ]; then
  echo "--- 1/5 erase stock NV 0x34000-0x3FFFF and 0x7A000-0x7FFFF"
  fl es 0x34000 0xC000 || fail "erase 0x34000"
  fl es 0x7A000 0x6000 || fail "erase 0x7A000"
else
  echo "--- 1/5 keep NV"
fi
echo "--- 2/5 write image at 0 (with sector erase)"
fl wf 0 "$IMG" || fail "write"
echo "--- 3/5 read back image"
command rm -f $W/readback.bin $W/maccal.bin
fl rf 0 "$SIZE" $W/readback.bin || fail "readback"
cmp $W/readback.bin "$IMG" || fail "image readback differs"
echo "VERIFY image: identical"
echo "--- 4/5 check MAC/calibration against the stock backup"
fl rf 0x76000 0x2000 $W/maccal.bin || fail "read mac/cal"
python3 -c "
import sys; a=open('$W/maccal.bin','rb').read(); b=open('$REF','rb').read()[0x76000:0x78000]
print('MAC/cal unchanged:', a==b); sys.exit(a!=b)" || fail "MAC/cal differs"
if [ "${NO_RESET:-0}" = 1 ]; then echo "--- 5/5 no reset (NO_RESET=1)"; else
echo "--- 5/5 restart chip (SWire soft reset)"
swire 0x006f=0x20 || true   # reset only: resuming the halted CPU first runs stale RAM code against the new flash
fi
echo "FLASH_DONE $(date +%T)"
