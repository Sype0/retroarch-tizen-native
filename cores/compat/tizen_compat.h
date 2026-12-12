/* Force-included into every core build (see cores/build-core.sh). */
#ifndef TIZEN_COMPAT_H
#define TIZEN_COMPAT_H

#include "../../native/tizen/glibc_compat.h"

/* The Tizen 6.0 rootstrap's kernel headers predate these ARM32 AT_HWCAP2
 * bits, which LZMA/7-Zip's CpuArch.c uses. Values from linux
 * arch/arm/include/uapi/asm/hwcap.h. */
#if defined(__arm__) && defined(__linux__)
#ifndef HWCAP2_AES
#define HWCAP2_AES   (1 << 0)
#endif
#ifndef HWCAP2_PMULL
#define HWCAP2_PMULL (1 << 1)
#endif
#ifndef HWCAP2_SHA1
#define HWCAP2_SHA1  (1 << 2)
#endif
#ifndef HWCAP2_SHA2
#define HWCAP2_SHA2  (1 << 3)
#endif
#ifndef HWCAP2_CRC32
#define HWCAP2_CRC32 (1 << 4)
#endif
#endif

#endif
