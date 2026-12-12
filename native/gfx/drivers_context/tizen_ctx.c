/*  RetroArch for Tizen - EGL context on the app's Wayland window
 *  Copyright (C) 2010-2014 - Hans-Kristian Arntzen
 *  Copyright (C) 2011-2017 - Daniel De Matteis
 *
 *  Adapted from RetroArch's gfx/drivers_context/android_ctx.c.
 *
 *  RetroArch is free software: you can redistribute it and/or modify it under the terms
 *  of the GNU General Public License as published by the Free Software Found-
 *  ation, either version 3 of the License, or (at your option) any later version.
 *
 *  RetroArch is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 *  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
 *  PURPOSE.  See the GNU General Public License for more details.
 */
#include <stdint.h>
#include <stdlib.h>

#ifdef HAVE_CONFIG_H
#include "../../config.h"
#endif

#include "../common/egl_common.h"

#include "../../verbosity.h"
#include "../../configuration.h"
#include "../video_driver.h"
#include "../../input/input_driver.h"

#include "../../tizen/tizen_platform.h"
#include "../../tizen/tizen_egl.h"

#ifndef EGL_OPENGL_ES3_BIT_KHR
#define EGL_OPENGL_ES3_BIT_KHR 0x0040
#endif

typedef struct
{
   egl_ctx_data_t egl;     /* must stay first */
   void          *native;  /* struct wl_egl_window* */
   unsigned       width;
   unsigned       height;
} tizen_ctx_data_t;

static enum gfx_ctx_api tizen_api = GFX_CTX_NONE;
static bool tizen_es3             = false;

extern input_driver_t input_tizen;

static void tizen_ctx_destroy(void *data)
{
   tizen_ctx_data_t *tz = (tizen_ctx_data_t*)data;
   if (!tz)
      return;
   egl_destroy(&tz->egl);
   if (tz->native)
      tizen_wl_egl_window_destroy(tz->native);
   free(tz);
}

static void *tizen_ctx_init(void *video_driver)
{
   EGLint n, major, minor;
   EGLint attribs[] = {
      EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
      EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
      EGL_RED_SIZE,        8,
      EGL_GREEN_SIZE,      8,
      EGL_BLUE_SIZE,       8,
      EGL_ALPHA_SIZE,      0,
      EGL_DEPTH_SIZE,      0,
      EGL_NONE
   };
   tizen_ctx_data_t *tz;

   if (!tizen_platform_wl_surface() || !tizen_egl_available())
   {
      RARCH_ERR("[Tizen] No window or no EGL.\n");
      return NULL;
   }

   if (!(tz = (tizen_ctx_data_t*)calloc(1, sizeof(*tz))))
      return NULL;

   if (tizen_es3)
      attribs[1] = EGL_OPENGL_ES3_BIT_KHR;

   if (!egl_init_context(&tz->egl, EGL_NONE, tizen_platform_wl_display(),
            &major, &minor, &n, attribs, NULL))
   {
      egl_report_error();
      /* Try again without asking for GLES3. */
      if (tizen_es3)
      {
         tizen_es3  = false;
         attribs[1] = EGL_OPENGL_ES2_BIT;
         if (egl_init_context(&tz->egl, EGL_NONE, tizen_platform_wl_display(),
                  &major, &minor, &n, attribs, NULL))
            goto ok;
      }
      tizen_ctx_destroy(tz);
      return NULL;
   }
ok:
   RARCH_LOG("[Tizen] EGL %d.%d, GLES %d.\n", major, minor, tizen_es3 ? 3 : 2);
   return tz;
}

static void tizen_ctx_get_video_size(void *data,
      unsigned *width, unsigned *height)
{
   tizen_ctx_data_t *tz = (tizen_ctx_data_t*)data;
   if (tz && tz->width && tz->height)
   {
      *width  = tz->width;
      *height = tz->height;
      return;
   }
   tizen_platform_screen_size(width, height);
}

static void tizen_ctx_check_window(void *data, bool *quit,
      bool *resize, unsigned *width, unsigned *height)
{
   unsigned w = 0, h = 0;
   tizen_ctx_get_video_size(data, &w, &h);

   *quit = tizen_platform_quit_requested();
   if (w != *width || h != *height)
   {
      *width  = w;
      *height = h;
      *resize = true;
   }
}

static bool tizen_ctx_set_resize(void *data, unsigned width, unsigned height)
{
   tizen_ctx_data_t *tz = (tizen_ctx_data_t*)data;
   if (!tz || !tz->native)
      return false;
   tizen_wl_egl_window_resize(tz->native, (int)width, (int)height);
   tz->width  = width;
   tz->height = height;
   return true;
}

static bool tizen_ctx_set_video_mode(void *data,
      unsigned width, unsigned height, bool fullscreen)
{
   tizen_ctx_data_t *tz = (tizen_ctx_data_t*)data;
   EGLint ctx_attribs[] = {
      EGL_CONTEXT_CLIENT_VERSION, tizen_es3 ? 3 : 2,
      EGL_NONE
   };

   /* Always cover the whole screen: the TV has no windows. */
   tizen_platform_screen_size(&tz->width, &tz->height);

   if (tizen_api != GFX_CTX_OPENGL_ES_API)
      return false;

   if (!tz->egl.ctx && !egl_create_context(&tz->egl, ctx_attribs))
   {
      egl_report_error();
      return false;
   }

   if (!tz->native)
   {
      tz->native = tizen_wl_egl_window_create(tizen_platform_wl_surface(),
            (int)tz->width, (int)tz->height);
      if (!tz->native)
      {
         RARCH_ERR("[Tizen] wl_egl_window_create failed.\n");
         return false;
      }
      if (!egl_create_surface(&tz->egl, tz->native))
      {
         egl_report_error();
         return false;
      }
   }
   else
      tizen_wl_egl_window_resize(tz->native, (int)tz->width, (int)tz->height);

   RARCH_LOG("[Tizen] Video mode %ux%u.\n", tz->width, tz->height);
   return true;
}

static void tizen_ctx_input_driver(void *data, const char *joypad_name,
      input_driver_t **input, void **input_data)
{
   void *tzinput = input_driver_init_wrap(&input_tizen, joypad_name);
   *input        = tzinput ? &input_tizen : NULL;
   *input_data   = tzinput;
}

static enum gfx_ctx_api tizen_ctx_get_api(void *data) { return tizen_api; }

static bool tizen_ctx_bind_api(void *data,
      enum gfx_ctx_api api, unsigned major, unsigned minor)
{
   tizen_api = api;
   if (api != GFX_CTX_OPENGL_ES_API)
      return false;
   tizen_es3 = (major * 100 + minor) >= 300;
   return egl_bind_api(EGL_OPENGL_ES_API);
}

static bool tizen_ctx_has_focus(void *data)
{
   return tizen_platform_has_focus();
}

static bool tizen_ctx_suppress_screensaver(void *data, bool enable)
{
   return false;
}

static void tizen_ctx_swap_buffers(void *data)
{
   tizen_ctx_data_t *tz = (tizen_ctx_data_t*)data;
   egl_swap_buffers(&tz->egl);
}

static void tizen_ctx_set_swap_interval(void *data, int interval)
{
   tizen_ctx_data_t *tz = (tizen_ctx_data_t*)data;
   egl_set_swap_interval(&tz->egl, interval);
}

static void tizen_ctx_bind_hw_render(void *data, bool enable)
{
   tizen_ctx_data_t *tz = (tizen_ctx_data_t*)data;
   egl_bind_hw_render(&tz->egl, enable);
}

static bool tizen_ctx_get_metrics(void *data,
      enum display_metric_types type, float *value)
{
   unsigned w = 0, h = 0;
   tizen_platform_screen_size(&w, &h);
   switch (type)
   {
      case DISPLAY_METRIC_MM_WIDTH:
         *value = 1210.0f; /* ~55" panel; only used for scaling hints */
         return true;
      case DISPLAY_METRIC_MM_HEIGHT:
         *value = 680.0f;
         return true;
      case DISPLAY_METRIC_DPI:
         *value = h ? (float)h / 680.0f * 25.4f : 40.0f;
         return true;
      default:
         break;
   }
   return false;
}

static uint32_t tizen_ctx_get_flags(void *data)
{
   uint32_t flags = 0;
#ifdef HAVE_GLSL
   BIT32_SET(flags, GFX_CTX_FLAGS_SHADERS_GLSL);
#endif
   return flags;
}

static void tizen_ctx_set_flags(void *data, uint32_t flags) { }

const gfx_ctx_driver_t gfx_ctx_tizen = {
   tizen_ctx_init,
   tizen_ctx_destroy,
   tizen_ctx_get_api,
   tizen_ctx_bind_api,
   tizen_ctx_set_swap_interval,
   tizen_ctx_set_video_mode,
   tizen_ctx_get_video_size,
   NULL, /* get_refresh_rate */
   NULL, /* get_video_output_size */
   NULL, /* get_video_output_prev */
   NULL, /* get_video_output_next */
   tizen_ctx_get_metrics,
   NULL, /* translate_aspect */
   NULL, /* update_title */
   tizen_ctx_check_window,
   tizen_ctx_set_resize,
   tizen_ctx_has_focus,
   tizen_ctx_suppress_screensaver,
   false, /* has_windowed */
   tizen_ctx_swap_buffers,
   tizen_ctx_input_driver,
   egl_get_proc_address,
   NULL, /* image_buffer_init */
   NULL, /* image_buffer_write */
   NULL, /* show_mouse */
   "tizen",
   tizen_ctx_get_flags,
   tizen_ctx_set_flags,
   tizen_ctx_bind_hw_render,
   NULL, /* get_context_data */
   NULL  /* make_current */
};
