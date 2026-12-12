#!/bin/bash
# Builds one libretro core from cores/cores.txt with the Tizen toolchain.
#
# usage: cores/build-core.sh <name> <out-dir>
#
# Needs TIZEN_TOOLCHAIN (directory with bin/arm-linux-gnueabi-gcc) and
# TIZEN_SYSROOT (a Tizen rootstrap) in the environment.
set -euo pipefail

name=$1
out=$(realpath -m "$2")
here=$(cd "$(dirname "$0")" && pwd)

: "${TIZEN_TOOLCHAIN:?}" "${TIZEN_SYSROOT:?}"

line=$(grep -E "^${name}[[:space:]]*\|" "$here/cores.txt" || true)
if [ -z "$line" ]; then
  echo "unknown core: $name" >&2
  exit 1
fi
IFS='|' read -r _ repo subdir makefile extra <<<"$line"
trim() { sed -e 's/^[[:space:]]*//' -e 's/[[:space:]]*$//' <<<"$1"; }
repo=$(trim "$repo"); subdir=$(trim "$subdir"); makefile=$(trim "$makefile"); extra=$(trim "$extra")

work=$(mktemp -d)
git clone --depth 1 --recursive --shallow-submodules "$repo" "$work/src"

# Flags go into CC/CXX themselves: libretro makefiles append to CFLAGS, and
# a CFLAGS given on the command line would replace all of theirs.
arch="--sysroot=$TIZEN_SYSROOT -march=armv7-a -mtune=cortex-a15 -mfpu=neon -mfloat-abi=softfp"
export CC="$TIZEN_TOOLCHAIN/bin/arm-linux-gnueabi-gcc $arch"
export CXX="$TIZEN_TOOLCHAIN/bin/arm-linux-gnueabi-g++ $arch -static-libstdc++ -static-libgcc"
export AR="$TIZEN_TOOLCHAIN/bin/arm-linux-gnueabi-ar"
export STRIP="$TIZEN_TOOLCHAIN/bin/arm-linux-gnueabi-strip"

cd "$work/src/$subdir"
# shellcheck disable=SC2086
make -f "$makefile" -j"$(nproc)" platform=unix \
  CC="$CC" CXX="$CXX" AR="$AR" $extra

so=$(find . -maxdepth 2 -name "${name}_libretro.so" | head -1)
if [ -z "$so" ]; then
  echo "build produced no ${name}_libretro.so:" >&2
  find . -maxdepth 2 -name '*_libretro.so' >&2
  exit 1
fi
mkdir -p "$out"
"$STRIP" --strip-unneeded -o "$out/${name}_libretro.so" "$so"
ls -la "$out/${name}_libretro.so"
