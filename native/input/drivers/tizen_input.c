/*  RetroArch for Tizen - keyboard / TV remote input driver
 *  Copyright (C) 2010-2014 - Hans-Kristian Arntzen
 *  Copyright (C) 2011-2019 - Daniel De Matteis
 *  Copyright (C) 2012-2015 - Michael Lelli
 *
 *  Adapted from RetroArch's input/drivers/linuxraw_input.c.
 *
 *  RetroArch is free software: you can redistribute it and/or modify it under the terms
 *  of the GNU General Public License as published by the Free Software Found-
 *  ation, either version 3 of the License, or (at your option) any later version.
 *
 *  RetroArch is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 *  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
 *  PURPOSE.  See the GNU General Public License for more details.
 */
#include <stdlib.h>
#include <string.h>

#include <boolean.h>

#include "../input_keymaps.h"
#include "../input_driver.h"
#include "../../verbosity.h"

#include "../../tizen/tizen_platform.h"

typedef struct tizen_input
{
   bool key[RETROK_LAST];
} tizen_input_t;

static void *tizen_input_init(const char *joypad_driver)
{
   tizen_input_t *tz = (tizen_input_t*)calloc(1, sizeof(*tz));
   if (!tz)
      return NULL;
   /* USB keyboards: Wayland keycodes are evdev codes + 8. */
   input_keymaps_init_keyboard_lut(rarch_key_map_linux);
   return tz;
}

static void tizen_input_poll(void *data)
{
   tizen_input_t *tz = (tizen_input_t*)data;
   tizen_key_event_t ev;

   if (!tz)
      return;

   while (tizen_platform_pop_key(&ev))
   {
      unsigned rk = ev.rk;
      if (!rk && ev.linux_code)
         rk = input_keymaps_translate_keysym_to_rk(ev.linux_code);
      if (!rk || rk >= RETROK_LAST)
         continue;
      tz->key[rk] = ev.pressed;
      input_keyboard_event(ev.pressed, rk, ev.utf32, ev.mod,
            RETRO_DEVICE_KEYBOARD);
   }
}

static int16_t tizen_input_state(
      void *data,
      const input_device_driver_t *joypad,
      const input_device_driver_t *sec_joypad,
      rarch_joypad_info_t *joypad_info,
      const retro_keybind_set *binds,
      bool keyboard_mapping_blocked,
      unsigned port,
      unsigned device,
      unsigned idx,
      unsigned id)
{
   tizen_input_t *tz = (tizen_input_t*)data;

   switch (device)
   {
      case RETRO_DEVICE_JOYPAD:
         if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
         {
            unsigned i;
            int16_t ret = 0;

            if (!keyboard_mapping_blocked)
               for (i = 0; i < RARCH_FIRST_CUSTOM_BIND; i++)
                  if (     binds[port][i].valid
                        && binds[port][i].key
                        && binds[port][i].key < RETROK_LAST
                        && tz->key[binds[port][i].key])
                     ret |= (1 << i);
            return ret;
         }

         if (id < RARCH_BIND_LIST_END)
         {
            if (     binds[port][id].valid
                  && binds[port][id].key
                  && binds[port][id].key < RETROK_LAST
                  && tz->key[binds[port][id].key]
                  && (id == RARCH_GAME_FOCUS_TOGGLE || !keyboard_mapping_blocked))
               return 1;
         }
         break;

      case RETRO_DEVICE_ANALOG:
         if (binds)
         {
            unsigned id_minus = 0;
            unsigned id_plus  = 0;
            int16_t  ret      = 0;
            int      key;

            input_conv_analog_id_to_bind_id(idx, id, id_minus, id_plus);

            key = binds[port][id_plus].key;
            if (binds[port][id_plus].valid && key && key < RETROK_LAST && tz->key[key])
               ret = 0x7fff;
            key = binds[port][id_minus].key;
            if (binds[port][id_minus].valid && key && key < RETROK_LAST && tz->key[key])
               ret += -0x7fff;
            return ret;
         }
         break;

      case RETRO_DEVICE_KEYBOARD:
         if (id && id < RETROK_LAST)
            return tz->key[id];
         break;
   }

   return 0;
}

static void tizen_input_free(void *data)
{
   free(data);
}

static uint64_t tizen_input_get_capabilities(void *data)
{
   return (1 << RETRO_DEVICE_JOYPAD)
        | (1 << RETRO_DEVICE_ANALOG)
        | (1 << RETRO_DEVICE_KEYBOARD);
}

input_driver_t input_tizen = {
   tizen_input_init,
   tizen_input_poll,
   tizen_input_state,
   tizen_input_free,
   NULL, /* set_sensor_state */
   NULL, /* get_sensor_input */
   tizen_input_get_capabilities,
   "tizen",
   NULL, /* grab_mouse */
   NULL, /* grab_stdin */
   NULL  /* keypress_vibrate */
};
