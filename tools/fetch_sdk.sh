#!/bin/sh
# Fetch the Telink Zigbee SDK, the tc32 toolchain and two pvvx helper scripts from pvvx/ZigbeeTLc at a pinned
# commit into sdk/ (gitignored), checking sha256. Run once before building.
set -eu
cd "$(dirname "$0")/.."
PVVX=c249d8a7caddb5012d06aba580d4a53d1957f9c1
BASE=https://raw.githubusercontent.com/pvvx/ZigbeeTLc/$PVVX
mkdir -p sdk/dl
get() {  # path sha256
  f=sdk/dl/$(basename "$1")
  [ -f "$f" ] || { echo "download $1"; curl -fsSL -o "$f.part" "$BASE/$1"; mv "$f.part" "$f"; }
  echo "$2  $f" | shasum -a 256 -c - >/dev/null || { echo "checksum mismatch: $f"; exit 1; }
}
get tools/SDK_z.zip 1fb716a029e31b652325bc56f9a76ad2d47a406eed356a1154fb5d6d6942636b
get tools/linux/tc32_gcc_v2.0.tar.bz2 33b854be3e3db3dba4b4dacdda2cd4ea1c94dfd4d562864a095956de7991b430
get make_z/tl_check_fw.py 05897ff84cd1b4f796bd1c3dee90636dac80ceedaddffc7264985a4b4bf7a0d3
get make_z/zigbee_ota.py 679313f833d8b5616d56b620349e2e0f570119b5e5a622cd0390acb59635d059
[ -d sdk/SDK_z ] || { echo "unpack SDK_z"; unzip -q sdk/dl/SDK_z.zip -d sdk/SDK_z; }
cp sdk/dl/tl_check_fw.py sdk/dl/zigbee_ota.py sdk/
echo "sdk ready (pvvx/ZigbeeTLc@${PVVX%"${PVVX#???????}"}); tc32 is unpacked inside the build container"
