/*  RetroArch for Tizen - platform glue
 *
 *  RetroArch is free software: you can redistribute it and/or modify it under the terms
 *  of the GNU General Public License as published by the Free Software Found-
 *  ation, either version 3 of the License, or (at your option) any later version.
 *
 *  The C# host (app/) calls ra_tizen_start() on the Ecore main thread. That
 *  creates a fullscreen Wayland window with ecore_wl2, hooks the key and
 *  joystick events, and runs rarch_main() on its own thread. The RetroArch
 *  drivers in this tree (tizen_ctx, tizen_input, tizen_joypad, tizen_audio)
 *  read what they need from here.
 */
#ifndef TIZEN_PLATFORM_H__
#define TIZEN_PLATFORM_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Ports seen by RetroArch: the real gamepads first, then the TV remote. */
#define TIZEN_MAX_REAL_PADS 4
#define TIZEN_MAX_PADS      (TIZEN_MAX_REAL_PADS + 1)
#define TIZEN_PAD_AXES   4

/* Joypad button numbers reported by the tizen joypad driver. They follow
 * the RetroPad ids so the autoconfig file stays readable. */
enum tizen_pad_button
{
   TIZEN_BTN_B = 0,
   TIZEN_BTN_Y,
   TIZEN_BTN_SELECT,
   TIZEN_BTN_START,
   TIZEN_BTN_UP,
   TIZEN_BTN_DOWN,
   TIZEN_BTN_LEFT,
   TIZEN_BTN_RIGHT,
   TIZEN_BTN_A,
   TIZEN_BTN_X,
   TIZEN_BTN_L,
   TIZEN_BTN_R,
   TIZEN_BTN_L2,
   TIZEN_BTN_R2,
   TIZEN_BTN_L3,
   TIZEN_BTN_R3,
   TIZEN_BTN_GUIDE,
   TIZEN_BTN_COUNT
};

typedef struct
{
   uint16_t rk;        /* enum retro_key, 0 = use linux_code */
   uint16_t linux_code;/* evdev key code (Wayland keycode - 8) */
   uint32_t utf32;     /* character, 0 if none */
   uint16_t mod;       /* RETROKMOD_* */
   bool     pressed;
} tizen_key_event_t;

typedef struct
{
   bool     connected;
   uint32_t buttons;              /* bit n = enum tizen_pad_button n */
   int16_t  axes[TIZEN_PAD_AXES]; /* LX, LY, RX, RY */
   char     name[64];
} tizen_pad_state_t;

/* ---- used by the RetroArch drivers (RetroArch thread) ---- */

/* wl_display* of the app's Wayland connection */
void *tizen_platform_wl_display(void);
/* wl_surface* of the fullscreen window */
void *tizen_platform_wl_surface(void);
void  tizen_platform_screen_size(unsigned *width, unsigned *height);
bool  tizen_platform_has_focus(void);
bool  tizen_platform_quit_requested(void);

/* Pops one key event; false when the queue is empty. */
bool  tizen_platform_pop_key(tizen_key_event_t *ev);

/* Copies the pad states, gamepads first and the TV remote ("Tizen Remote")
 * after them. Returns a bitmask of ports whose device changed since the
 * last call. */
unsigned tizen_platform_get_pads(tizen_pad_state_t pads[TIZEN_MAX_PADS]);

/* Directory with the bundled native libraries (cores live there too). */
const char *tizen_platform_lib_dir(void);

/* ---- called by the C# host (Ecore main thread) ---- */

typedef void (*ra_tizen_exit_cb)(int code);

int  ra_tizen_start(const char *data_dir, const char *res_dir,
      const char *lib_dir, const char *core_path, const char *content_path,
      ra_tizen_exit_cb on_exit);
void ra_tizen_pause(void);
void ra_tizen_resume(void);
void ra_tizen_quit(void);

#ifdef __cplusplus
}
#endif

#endif
