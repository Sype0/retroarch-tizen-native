#!/bin/bash
# Reports the newest glibc / libstdc++ symbol versions the given ARM
# binaries need, and which libraries they link against. Older TVs ship
# older glibc (Tizen 5.0: 2.24, 5.5: 2.28, 6.0: 2.30), so this tells which
# Tizen versions a build can run on.
#
# usage: ci/check-abi.sh <readelf> <file>...
set -uo pipefail

readelf=$1
shift

for f in "$@"; do
  glibc=$("$readelf" -V "$f" 2>/dev/null | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)
  cxx=$("$readelf" -V "$f" 2>/dev/null | grep -o 'GLIBCXX_[0-9.]*' | sort -uV | tail -1)
  needed=$("$readelf" -d "$f" 2>/dev/null | sed -n 's/.*Shared library: \[\(.*\)\]/\1/p' | tr '\n' ' ')
  printf '%-40s %-12s %-16s %s\n' "$(basename "$f")" "${glibc:--}" "${cxx:--}" "$needed"
done
