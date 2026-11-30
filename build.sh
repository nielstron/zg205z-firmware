#!/bin/sh
# Build ZG-205Z-c in the fortify-arteco-build Docker image (tc32 toolchain). Output: bin-local/ZG205Z.bin
set -eu
cd "$(dirname "$0")/.."
echo "build ZG-205Z-c from $(pwd) ($(git rev-parse --short HEAD)$(git diff --quiet || echo '+dirty')) -> bin-local/"
docker run --rm --platform linux/amd64 -v "$(pwd):/w" fortify-arteco-build sh -c '
  set -e; cd /w
  [ -x tools/linux/tc32/bin/tc32-elf-gcc ] || tar -xjf tools/linux/tc32_gcc_v2.0.tar.bz2 -C tools/linux
  make -f zg205z/makefile -j8 "$@"
' sh "$@"
echo "build done"
