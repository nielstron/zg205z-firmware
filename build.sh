#!/bin/sh
# Build ZG-205Z-c in the fortify-arteco-build Docker image (linux/amd64, python3, make). Output: bin/ZG205Z.bin
# and the Zigbee OTA file bin/*.zigbee.   ./build.sh [clean]
set -eu
cd "$(dirname "$0")"
[ -d sdk/SDK_z ] || tools/fetch_sdk.sh
echo "build ZG-205Z-c from $(pwd) ($(git rev-parse --short HEAD)$(git diff --quiet HEAD || echo '+dirty')) -> bin/"
docker run --rm --platform linux/amd64 -v "$(pwd):/w" fortify-arteco-build sh -c '
  set -e; cd /w
  [ -x sdk/tc32/bin/tc32-elf-gcc ] || tar -xjf sdk/dl/tc32_gcc_v2.0.tar.bz2 -C sdk
  make -j8 "$@"
' sh "$@"
echo "build done"
