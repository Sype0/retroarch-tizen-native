#ifndef TIZEN_EGL_H__
#define TIZEN_EGL_H__

#include <stdbool.h>

bool  tizen_egl_available(void);
void *tizen_wl_egl_window_create(void *surface, int width, int height);
void  tizen_wl_egl_window_resize(void *win, int width, int height);
void  tizen_wl_egl_window_destroy(void *win);

#endif
