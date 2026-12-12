/*  RetroArch for Tizen - EGL and wayland-egl loader
 *
 *  RetroArch is free software: you can redistribute it and/or modify it under the terms
 *  of the GNU General Public License as published by the Free Software Found-
 *  ation, either version 3 of the License, or (at your option) any later version.
 *
 *  The Tizen native rootstrap has no libEGL (apps are meant to go through
 *  Evas GL), but every TV has one. RetroArch calls EGL directly, so this file
 *  provides those functions inside libretroarch.so and forwards them to the
 *  system library. They are hidden so they never shadow the real EGL for the
 *  other libraries loaded in the app process.
 */
#include <dlfcn.h>
#include <stdio.h>
#include <stddef.h>
#include <pthread.h>

#include <EGL/egl.h>
#include <dlog.h>

#include "tizen_egl.h"

#define HIDDEN __attribute__((visibility("hidden")))

static void *egl_lib;
static void *wl_egl_lib;
static pthread_once_t egl_once = PTHREAD_ONCE_INIT;

static void *open_first(const char *const *names)
{
   for (; *names; names++)
   {
      void *h = dlopen(*names, RTLD_NOW | RTLD_LOCAL);
      if (h)
      {
         dlog_print(DLOG_INFO, "RetroArch", "loaded %s", *names);
         return h;
      }
   }
   dlog_print(DLOG_ERROR, "RetroArch", "cannot load %s: %s", names[-1], dlerror());
   return NULL;
}

static void load_libs(void)
{
   static const char *const egl_names[] = {
      "libEGL.so.1", "libEGL.so", "/usr/lib/libEGL.so.1", "/usr/lib/driver/libEGL.so", NULL };
   static const char *const wl_names[] = {
      "libwayland-egl.so.1", "libwayland-egl.so", "libwayland-egl-tizen.so.1", NULL };
   egl_lib    = open_first(egl_names);
   wl_egl_lib = open_first(wl_names);
}

static void *egl_sym(const char *name)
{
   void *p;
   pthread_once(&egl_once, load_libs);
   if (!egl_lib)
      return NULL;
   p = dlsym(egl_lib, name);
   if (!p)
      dlog_print(DLOG_ERROR, "RetroArch", "missing EGL symbol %s", name);
   return p;
}

static void *wl_sym(const char *name)
{
   pthread_once(&egl_once, load_libs);
   return wl_egl_lib ? dlsym(wl_egl_lib, name) : NULL;
}

bool tizen_egl_available(void)
{
   pthread_once(&egl_once, load_libs);
   return egl_lib && wl_egl_lib;
}

/* --- wayland-egl --- */

void *tizen_wl_egl_window_create(void *surface, int width, int height)
{
   static void *(*fn)(void*, int, int);
   if (!fn)
      fn = (void *(*)(void*, int, int))wl_sym("wl_egl_window_create");
   return fn ? fn(surface, width, height) : NULL;
}

void tizen_wl_egl_window_resize(void *win, int width, int height)
{
   static void (*fn)(void*, int, int, int, int);
   if (!fn)
      fn = (void (*)(void*, int, int, int, int))wl_sym("wl_egl_window_resize");
   if (fn && win)
      fn(win, width, height, 0, 0);
}

void tizen_wl_egl_window_destroy(void *win)
{
   static void (*fn)(void*);
   if (!fn)
      fn = (void (*)(void*))wl_sym("wl_egl_window_destroy");
   if (fn && win)
      fn(win);
}

/* --- EGL --- */

#define FWD(ret, name, params, args, fail)                       \
   HIDDEN ret EGLAPIENTRY name params                            \
   {                                                             \
      static ret (EGLAPIENTRY *fn) params;                       \
      if (!fn)                                                   \
         fn = (ret (EGLAPIENTRY *) params)egl_sym(#name);        \
      return fn ? fn args : fail;                                \
   }

FWD(EGLint, eglGetError, (void), (), EGL_NOT_INITIALIZED)
FWD(EGLDisplay, eglGetDisplay, (EGLNativeDisplayType d), (d), EGL_NO_DISPLAY)
FWD(EGLBoolean, eglInitialize, (EGLDisplay d, EGLint *ma, EGLint *mi), (d, ma, mi), EGL_FALSE)
FWD(EGLBoolean, eglTerminate, (EGLDisplay d), (d), EGL_FALSE)
FWD(const char *, eglQueryString, (EGLDisplay d, EGLint n), (d, n), NULL)
FWD(EGLBoolean, eglGetConfigs, (EGLDisplay d, EGLConfig *c, EGLint s, EGLint *n), (d, c, s, n), EGL_FALSE)
FWD(EGLBoolean, eglChooseConfig, (EGLDisplay d, const EGLint *a, EGLConfig *c, EGLint s, EGLint *n), (d, a, c, s, n), EGL_FALSE)
FWD(EGLBoolean, eglGetConfigAttrib, (EGLDisplay d, EGLConfig c, EGLint a, EGLint *v), (d, c, a, v), EGL_FALSE)
FWD(EGLSurface, eglCreateWindowSurface, (EGLDisplay d, EGLConfig c, EGLNativeWindowType w, const EGLint *a), (d, c, w, a), EGL_NO_SURFACE)
FWD(EGLBoolean, eglDestroySurface, (EGLDisplay d, EGLSurface s), (d, s), EGL_FALSE)
FWD(EGLBoolean, eglQuerySurface, (EGLDisplay d, EGLSurface s, EGLint a, EGLint *v), (d, s, a, v), EGL_FALSE)
FWD(EGLBoolean, eglBindAPI, (EGLenum api), (api), EGL_FALSE)
FWD(EGLContext, eglCreateContext, (EGLDisplay d, EGLConfig c, EGLContext s, const EGLint *a), (d, c, s, a), EGL_NO_CONTEXT)
FWD(EGLBoolean, eglDestroyContext, (EGLDisplay d, EGLContext c), (d, c), EGL_FALSE)
FWD(EGLBoolean, eglMakeCurrent, (EGLDisplay d, EGLSurface dr, EGLSurface rd, EGLContext c), (d, dr, rd, c), EGL_FALSE)
FWD(EGLContext, eglGetCurrentContext, (void), (), EGL_NO_CONTEXT)
FWD(EGLSurface, eglGetCurrentSurface, (EGLint r), (r), EGL_NO_SURFACE)
FWD(EGLDisplay, eglGetCurrentDisplay, (void), (), EGL_NO_DISPLAY)
FWD(EGLBoolean, eglSwapBuffers, (EGLDisplay d, EGLSurface s), (d, s), EGL_FALSE)
FWD(EGLBoolean, eglSwapInterval, (EGLDisplay d, EGLint i), (d, i), EGL_FALSE)
FWD(EGLBoolean, eglWaitGL, (void), (), EGL_FALSE)
FWD(EGLBoolean, eglReleaseThread, (void), (), EGL_FALSE)

typedef void (*egl_proc_t)(void);
HIDDEN __eglMustCastToProperFunctionPointerType EGLAPIENTRY eglGetProcAddress(const char *name)
{
   static __eglMustCastToProperFunctionPointerType (EGLAPIENTRY *fn)(const char *);
   void *p;
   if (!fn)
      fn = (__eglMustCastToProperFunctionPointerType (EGLAPIENTRY *)(const char *))
         egl_sym("eglGetProcAddress");
   if (fn)
   {
      __eglMustCastToProperFunctionPointerType r = fn(name);
      if (r)
         return r;
   }
   /* Some drivers only return extensions from eglGetProcAddress: look the
    * core GLES functions up in the already loaded libraries as well. */
   p = dlsym(RTLD_DEFAULT, name);
   return (__eglMustCastToProperFunctionPointerType)p;
}
