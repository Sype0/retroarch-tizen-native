#!/bin/bash
# Builds one libretro core from cores/cores.txt with the Tizen toolchain.
#
# usage: cores/build-core.sh <name> <out-dir>
#
# Needs TIZEN_TOOLCHAIN (directory with bin/arm-linux-gnueabi-gcc) and
# TIZEN_SYSROOT (a Tizen rootstrap) in the environment.
#
# The makefile column is either a makefile name (built with
# "make platform=unix", the extra arguments are make variables and may
# override platform) or "cmake" (the extra arguments are -D options).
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
tc="$TIZEN_TOOLCHAIN/bin/arm-linux-gnueabi-"

# EGL: Khronos headers, plus a stub libEGL.so.1 to link against (the
# rootstrap has none; the TV's real one is used at run time).
mkdir -p "$work/egl/include/EGL" "$work/egl/lib"
for h in egl.h eglext.h eglplatform.h; do
  curl -fsSL --retry 3 -o "$work/egl/include/EGL/$h" \
    "https://raw.githubusercontent.com/KhronosGroup/EGL-Registry/main/api/EGL/$h"
done
"${tc}gcc" --sysroot="$TIZEN_SYSROOT" -shared -fPIC -Wl,-soname,libEGL.so.1 \
  -o "$work/egl/lib/libEGL.so" "$here/compat/egl_stub.c"

git clone --depth 1 --recursive --shallow-submodules "$repo" "$work/src"

flags="-march=armv7-a -mtune=cortex-a15 -mfpu=neon -mfloat-abi=softfp"
flags+=" -include $here/compat/tizen_compat.h -I$work/egl/include -DEGL_NO_X11"
ldflags="-L$work/egl/lib -Wl,-rpath-link=$TIZEN_SYSROOT/usr/lib"

cd "$work/src/$subdir"

if [ "$makefile" = cmake ]; then
  # shellcheck disable=SC2086
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=arm \
    -DCMAKE_C_COMPILER="${tc}gcc" -DCMAKE_CXX_COMPILER="${tc}g++" \
    -DCMAKE_AR="${tc}ar" -DCMAKE_SYSROOT="$TIZEN_SYSROOT" \
    -DCMAKE_FIND_ROOT_PATH="$TIZEN_SYSROOT" \
    -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
    -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY \
    -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
    -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
    -DCMAKE_C_FLAGS="--sysroot=$TIZEN_SYSROOT $flags" \
    -DCMAKE_CXX_FLAGS="--sysroot=$TIZEN_SYSROOT $flags" \
    -DCMAKE_SHARED_LINKER_FLAGS="--sysroot=$TIZEN_SYSROOT $ldflags -static-libstdc++ -static-libgcc" \
    -DCMAKE_EXE_LINKER_FLAGS="--sysroot=$TIZEN_SYSROOT $ldflags" \
    $extra
  cmake --build build -j"$(nproc)"
else
  # Flags go into CC/CXX themselves: libretro makefiles append to CFLAGS,
  # and a CFLAGS given on the command line would replace all of theirs.
  cc="${tc}gcc --sysroot=$TIZEN_SYSROOT $flags $ldflags"
  cxx="${tc}g++ --sysroot=$TIZEN_SYSROOT $flags $ldflags -static-libstdc++ -static-libgcc"
  # shellcheck disable=SC2086
  make -f "$makefile" -j"$(nproc)" platform=unix \
    CC="$cc" CXX="$cxx" AR="${tc}ar" $extra
fi

so=$(find . -maxdepth 3 -name "${name}_libretro.so" | head -1)
if [ -z "$so" ]; then
  echo "build produced no ${name}_libretro.so:" >&2
  find . -maxdepth 3 -name '*_libretro.so' >&2
  exit 1
fi
mkdir -p "$out"
"${tc}strip" --strip-unneeded -o "$out/${name}_libretro.so" "$so"
ls -la "$out/${name}_libretro.so"
