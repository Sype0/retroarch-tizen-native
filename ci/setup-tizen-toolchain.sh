#!/bin/bash
# Downloads the Tizen ARM cross compiler (gcc 9.2) and the Tizen 6.0 native
# rootstrap straight from Tizen Studio's package server, without installing
# Tizen Studio. Prints the two paths as GitHub Actions env lines.
#
# usage: ci/setup-tizen-toolchain.sh <dir>
set -euo pipefail

dir=$(realpath -m "$1")
base=https://download.tizen.org/sdk/tizenstudio/official/binary
gcc_zip=cross-arm-gcc-9.2_0.1.9_ubuntu-64.zip
rs_zip=mobile-6.0-rs-device.core_0.0.123_ubuntu-64.zip

mkdir -p "$dir"
cd "$dir"

if [ ! -x toolchain/bin/arm-linux-gnueabi-gcc ]; then
  curl -fsSL --retry 3 -o gcc.zip "$base/$gcc_zip"
  unzip -q gcc.zip 'data/tools/*' -d gcc
  rm -rf toolchain
  mv gcc/data/tools/arm-linux-gnueabi-gcc-9.2 toolchain
  rm -rf gcc gcc.zip
fi

if [ ! -d rootstrap/usr/include ]; then
  curl -fsSL --retry 3 -o rs.zip "$base/$rs_zip"
  unzip -q rs.zip 'data/platforms/*' -d rs
  rm -rf rootstrap
  mv rs/data/platforms/tizen-6.0/mobile/rootstraps/mobile-6.0-device.core rootstrap
  rm -rf rs rs.zip
fi

"$dir/toolchain/bin/arm-linux-gnueabi-gcc" --version | head -1 >&2

echo "TIZEN_TOOLCHAIN=$dir/toolchain"
echo "TIZEN_SYSROOT=$dir/rootstrap"
