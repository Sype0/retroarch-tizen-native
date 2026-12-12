/*  RetroArch for Tizen - gamepads through Ecore joystick events
 *  Copyright (C) 2010-2014 - Hans-Kristian Arntzen
 *  Copyright (C) 2011-2017 - Daniel De Matteis
 *  Copyright (C) 2013-2014 - CatalystG
 *
 *  Adapted from RetroArch's input/drivers_joypad/ps4_joypad.c.
 *
 *  RetroArch is free software: you can redistribute it and/or modify it under the terms
 *  of the GNU General Public License as published by the Free Software Found-
 *  ation, either version 3 of the License, or (at your option) any later version.
 *
 *  RetroArch is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 *  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
 *  PURPOSE.  See the GNU General Public License for more details.
 *
 *  Button numbers are the RetroPad ids (see enum tizen_pad_button), axes are
 *  0/1 left stick, 2/3 right stick. The matching autoconfig profile is
 *  res/autoconfig/tizen/Tizen_Gamepad.cfg.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../input_driver.h"
#include "../../tasks/tasks_internal.h"

#include "../../tizen/tizen_platform.h"

static tizen_pad_state_t tz_pads[TIZEN_MAX_PADS];
static char tz_pad_names[TIZEN_MAX_PADS][64];

extern input_device_driver_t tizen_joypad;

static const char *tizen_joypad_name(unsigned pad)
{
   if (pad >= TIZEN_MAX_PADS || !tz_pads[pad].connected)
      return NULL;
   return tz_pads[pad].name;
}

static void tizen_joypad_poll(void)
{
   unsigned i;
   unsigned changed = tizen_platform_get_pads(tz_pads);

   for (i = 0; i < TIZEN_MAX_PADS; i++)
   {
      if (!(changed & (1u << i)))
         continue;
      if (tz_pads[i].connected)
      {
         memcpy(tz_pad_names[i], tz_pads[i].name, sizeof(tz_pad_names[i]));
         input_autoconfigure_connect(tz_pads[i].name, NULL, NULL,
               tizen_joypad.ident, i, 0, 0);
      }
      else
         input_autoconfigure_disconnect(i, tz_pad_names[i]);
   }
}

static void *tizen_joypad_init(void *data)
{
   memset(tz_pads, 0, sizeof(tz_pads));
   tizen_joypad_poll();
   return (void*)-1;
}

static bool tizen_joypad_query_pad(unsigned pad)
{
   return pad < TIZEN_MAX_PADS && tz_pads[pad].connected;
}

static void tizen_joypad_destroy(void) { }

static int32_t tizen_joypad_button(unsigned port, uint16_t joykey)
{
   if (port >= TIZEN_MAX_PADS || joykey >= TIZEN_BTN_COUNT)
      return 0;
   return (tz_pads[port].buttons >> joykey) & 1;
}

static int16_t tizen_joypad_axis_state(unsigned port, uint32_t joyaxis)
{
   if (AXIS_NEG_GET(joyaxis) < TIZEN_PAD_AXES)
   {
      int16_t val = tz_pads[port].axes[AXIS_NEG_GET(joyaxis)];
      if (val < 0)
         return val;
   }
   else if (AXIS_POS_GET(joyaxis) < TIZEN_PAD_AXES)
   {
      int16_t val = tz_pads[port].axes[AXIS_POS_GET(joyaxis)];
      if (val > 0)
         return val;
   }
   return 0;
}

static int16_t tizen_joypad_axis(unsigned port, uint32_t joyaxis)
{
   if (port >= TIZEN_MAX_PADS || joyaxis == AXIS_NONE)
      return 0;
   return tizen_joypad_axis_state(port, joyaxis);
}

static int16_t tizen_joypad_state(
      rarch_joypad_info_t *joypad_info,
      const struct retro_keybind *binds,
      unsigned port)
{
   unsigned i;
   int16_t ret       = 0;
   uint16_t port_idx = joypad_info->joy_idx;

   if (port_idx >= TIZEN_MAX_PADS)
      return 0;

   for (i = 0; i < RARCH_FIRST_CUSTOM_BIND; i++)
   {
      /* Auto-binds are per joypad, not per user. */
      const uint64_t joykey  = (binds[i].joykey  != NO_BTN)
         ? binds[i].joykey  : joypad_info->auto_binds[i].joykey;
      const uint32_t joyaxis = (binds[i].joyaxis != AXIS_NONE)
         ? binds[i].joyaxis : joypad_info->auto_binds[i].joyaxis;

      if (     (uint16_t)joykey != NO_BTN
            && tizen_joypad_button(port_idx, (uint16_t)joykey))
         ret |= (1 << i);
      else if (joyaxis != AXIS_NONE
            && ((float)abs(tizen_joypad_axis_state(port_idx, joyaxis))
               / 0x8000) > joypad_info->axis_threshold)
         ret |= (1 << i);
   }

   return ret;
}

static void tizen_joypad_get_buttons(unsigned port, input_bits_t *state)
{
   if (port < TIZEN_MAX_PADS)
   {
      BITS_COPY32_PTR(state, tz_pads[port].buttons);
   }
   else
      BIT256_CLEAR_ALL_PTR(state);
}

input_device_driver_t tizen_joypad = {
   tizen_joypad_init,
   tizen_joypad_query_pad,
   tizen_joypad_destroy,
   tizen_joypad_button,
   tizen_joypad_state,
   tizen_joypad_get_buttons,
   tizen_joypad_axis,
   tizen_joypad_poll,
   NULL, /* set_rumble */
   NULL, /* set_rumble_gain */
   NULL, /* set_sensor_state */
   NULL, /* get_sensor_input */
   tizen_joypad_name,
   "tizen",
};
