/* Force-included into RetroArch and every core.
 *
 * glibc 2.27 / 2.28 / 2.29 added new versions of the functions below. Binaries
 * linked against the Tizen 6.0 rootstrap (glibc 2.30) pick the new ones
 * and then fail to load on Tizen 5.0 / 5.5 TVs (glibc 2.24 / 2.28). The
 * old versions are still exported by every glibc, so bind to those. */
#ifndef TIZEN_GLIBC_COMPAT_H
#define TIZEN_GLIBC_COMPAT_H
#if defined(__arm__) && defined(__linux__) && !defined(__ASSEMBLER__)
__asm__(".symver exp,exp@GLIBC_2.4");
__asm__(".symver exp2,exp2@GLIBC_2.4");
__asm__(".symver log,log@GLIBC_2.4");
__asm__(".symver log2,log2@GLIBC_2.4");
__asm__(".symver pow,pow@GLIBC_2.4");
__asm__(".symver expf,expf@GLIBC_2.4");
__asm__(".symver exp2f,exp2f@GLIBC_2.4");
__asm__(".symver logf,logf@GLIBC_2.4");
__asm__(".symver log2f,log2f@GLIBC_2.4");
__asm__(".symver powf,powf@GLIBC_2.4");
/* With _FILE_OFFSET_BITS=64, glibc 2.28+ headers turn fcntl() into fcntl64().
 * Only F_GETFL/F_SETFL/F_SETFD style calls are made (no record locks, whose
 * struct layout differs), for which the old fcntl is identical. */
__asm__(".symver fcntl64,fcntl@GLIBC_2.4");
#endif
#endif
