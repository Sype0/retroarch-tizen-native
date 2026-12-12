/*  RetroArch for Tizen - platform glue
 *
 *  RetroArch is free software: you can redistribute it and/or modify it under the terms
 *  of the GNU General Public License as published by the Free Software Found-
 *  ation, either version 3 of the License, or (at your option) any later version.
 *
 *  RetroArch is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 *  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
 *  PURPOSE.  See the GNU General Public License for more details.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/resource.h>

#include <Ecore.h>
#include <Ecore_Input.h>
#include <dlog.h>

/* The few ecore_wl2 calls used here. Ecore_Wl2.h itself needs the Wayland
 * client headers, which the Tizen rootstrap does not ship. Declarations
 * match EFL 1.25 as shipped in Tizen 6.0 (ABI-stable since Tizen 5.0). */
typedef struct _Ecore_Wl2_Window  Ecore_Wl2_Window;
typedef struct _Ecore_Wl2_Display Ecore_Wl2_Display;

typedef struct
{
   unsigned int win;
   int          fully_obscured;
} Ecore_Wl2_Event_Window_Visibility_Change;

#define ECORE_WL2_WINDOW_TYPE_TOPLEVEL   1
#define ECORE_WL2_WINDOW_KEYGRAB_TOPMOST 2

extern int ECORE_WL2_EVENT_FOCUS_IN;
extern int ECORE_WL2_EVENT_FOCUS_OUT;
extern int ECORE_WL2_EVENT_WINDOW_VISIBILITY_CHANGE;

int                ecore_wl2_init(void);
Ecore_Wl2_Display *ecore_wl2_connected_display_get(const char *name);
void              *ecore_wl2_display_get(Ecore_Wl2_Display *display);
void               ecore_wl2_display_screen_size_get(Ecore_Wl2_Display *display, int *w, int *h);
Ecore_Wl2_Window  *ecore_wl2_window_new(Ecore_Wl2_Display *display, Ecore_Wl2_Window *parent, int x, int y, int w, int h);
int                ecore_wl2_window_id_get(Ecore_Wl2_Window *window);
void               ecore_wl2_window_type_set(Ecore_Wl2_Window *window, int type);
void               ecore_wl2_window_title_set(Ecore_Wl2_Window *window, const char *title);
void               ecore_wl2_window_class_set(Ecore_Wl2_Window *window, const char *clas);
void               ecore_wl2_window_alpha_set(Ecore_Wl2_Window *window, Eina_Bool alpha);
void               ecore_wl2_window_fullscreen_set(Ecore_Wl2_Window *window, Eina_Bool fullscreen);
void               ecore_wl2_window_show(Ecore_Wl2_Window *window);
void               ecore_wl2_window_activate(Ecore_Wl2_Window *window);
void              *ecore_wl2_window_surface_get(Ecore_Wl2_Window *window);
Eina_Bool          ecore_wl2_window_keygrab_set(Ecore_Wl2_Window *win, const char *key, int mod, int not_mod, int priority, int grab_mode);

#include <libretro.h>

#include "tizen_platform.h"

#define TZ_TAG "RetroArch"
#define TLOG(...) dlog_print(DLOG_INFO, TZ_TAG, __VA_ARGS__)
#define TERR(...) dlog_print(DLOG_ERROR, TZ_TAG, __VA_ARGS__)

int rarch_main(int argc, char *argv[], void *data);

#define KEYQ_SIZE 256

static struct
{
   pthread_mutex_t lock;

   Ecore_Wl2_Display *ecore_display;
   Ecore_Wl2_Window  *window;
   void              *wl_display;
   void              *wl_surface;
   unsigned           width;
   unsigned           height;

   volatile bool      focus;
   volatile bool      quit;
   volatile bool      running;

   tizen_key_event_t  keyq[KEYQ_SIZE];
   unsigned           keyq_head;
   unsigned           keyq_tail;

   tizen_pad_state_t  pads[TIZEN_MAX_REAL_PADS];
   uint32_t           remote_buttons;

   Ecore_Event_Handler *handlers[8];
   pthread_t          thread;
   ra_tizen_exit_cb   on_exit;
   int                exit_code;

   char               data_dir[1024];
   char               res_dir[1024];
   char               lib_dir[1024];
   char               core_path[1024];
   char               content_path[2048];
   char               config_path[1100];
   char               append_path[1100];
} g_tz = { PTHREAD_MUTEX_INITIALIZER };

/* ------------------------------------------------------------------ */
/* Remote control keys                                                 */
/* ------------------------------------------------------------------ */

/* The remote shows up in RetroArch as a gamepad ("Tizen Remote", see
 * res/autoconfig/tizen/Tizen_Remote.cfg). OK is RetroPad B and Back is
 * RetroPad A: RetroArch's menu confirms with B and cancels with A by default
 * (menu_swap_ok_cancel_buttons), the same as the bottom and right buttons of
 * a gamepad. Keys with a global job become the keyboard keys
 * RetroArch binds those hotkeys to by default, which work whatever device
 * is player 1: F1 = menu, F2/F4 = save/load state,
 * l = fast forward (hold), r = rewind (hold). */
struct tv_key { const char *name; int btn; uint16_t rk; };

static const struct tv_key tv_keys[] = {
   { "Up",                TIZEN_BTN_UP,     0 },
   { "Down",              TIZEN_BTN_DOWN,   0 },
   { "Left",              TIZEN_BTN_LEFT,   0 },
   { "Right",             TIZEN_BTN_RIGHT,  0 },
   { "Return",            TIZEN_BTN_B,      0 },
   { "KP_Enter",          TIZEN_BTN_B,      0 },
   { "Select",            TIZEN_BTN_B,      0 },
   { "XF86Back",          TIZEN_BTN_A,      0 },
   /* Second Back key: Pause, for TVs where the Return key does not reach
    * the app. The single Play/Pause key of the smart remote counts as
    * Pause. */
   { "XF86AudioPause",    TIZEN_BTN_A,      0 },
   { "XF86PlayBack",      TIZEN_BTN_A,      0 },
   /* Start: Play, next to Pause, and Green for remotes without it. */
   { "XF86AudioPlay",     TIZEN_BTN_START,  0 },
   { "XF86Green",         TIZEN_BTN_START,  0 },
   { "XF86Yellow",        TIZEN_BTN_SELECT, 0 },
   { "XF86Blue",          TIZEN_BTN_X,      0 },
   { "2",                 TIZEN_BTN_Y,      0 },
   { "1",                 TIZEN_BTN_L,      0 },
   { "3",                 TIZEN_BTN_R,      0 },
   { "4",                 TIZEN_BTN_L2,     0 },
   { "6",                 TIZEN_BTN_R2,     0 },
   { "XF86Red",           -1, RETROK_F1 },
   { "0",                 -1, RETROK_F1 },
   { "XF86Info",          -1, RETROK_F1 },
   { "XF86SysMenu",       -1, RETROK_F1 },
   { "XF86RaiseChannel",  -1, RETROK_F2 },
   { "XF86LowerChannel",  -1, RETROK_F4 },
   { "XF86AudioForward",  -1, RETROK_l },
   { "XF86AudioRewind",   -1, RETROK_r },
};

/* Keys a TV app has to grab to receive them at all. */
static const char *grab_keys[] = {
   "XF86Back", "XF86Red", "XF86Green", "XF86Yellow", "XF86Blue",
   "XF86RaiseChannel", "XF86LowerChannel",
   "XF86AudioPlay", "XF86AudioPause", "XF86PlayBack", "XF86AudioStop",
   "XF86AudioForward", "XF86AudioRewind", "XF86AudioNext", "XF86AudioPrev",
   "XF86Info", "XF86SysMenu",
   "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "minus",
};

static const struct tv_key *tv_key_lookup(const char *keyname)
{
   unsigned i;
   if (!keyname)
      return NULL;
   for (i = 0; i < sizeof(tv_keys) / sizeof(tv_keys[0]); i++)
      if (!strcmp(tv_keys[i].name, keyname))
         return &tv_keys[i];
   return NULL;
}

static uint32_t utf8_first(const char *s)
{
   const unsigned char *u = (const unsigned char*)s;
   if (!u || !*u)
      return 0;
   if (u[0] < 0x80)
      return u[0] >= 0x20 && u[0] != 0x7f ? u[0] : 0;
   if ((u[0] & 0xe0) == 0xc0 && u[1])
      return ((u[0] & 0x1f) << 6) | (u[1] & 0x3f);
   if ((u[0] & 0xf0) == 0xe0 && u[1] && u[2])
      return ((u[0] & 0x0f) << 12) | ((u[1] & 0x3f) << 6) | (u[2] & 0x3f);
   if ((u[0] & 0xf8) == 0xf0 && u[1] && u[2] && u[3])
      return ((u[0] & 0x07) << 18) | ((u[1] & 0x3f) << 12)
           | ((u[2] & 0x3f) << 6) | (u[3] & 0x3f);
   return 0;
}

static void push_key(const tizen_key_event_t *ev)
{
   unsigned next;
   pthread_mutex_lock(&g_tz.lock);
   next = (g_tz.keyq_head + 1) % KEYQ_SIZE;
   if (next != g_tz.keyq_tail)
   {
      g_tz.keyq[g_tz.keyq_head] = *ev;
      g_tz.keyq_head            = next;
   }
   pthread_mutex_unlock(&g_tz.lock);
}

static void set_bit(uint32_t *v, int bit, bool on);

static Eina_Bool on_key(void *data, int type, void *event)
{
   const Ecore_Event_Key *k = (const Ecore_Event_Key*)event;
   const struct tv_key *tv  = tv_key_lookup(k->keyname);
   bool pressed             = (type == ECORE_EVENT_KEY_DOWN);
   tizen_key_event_t ev;

   if (tv && tv->btn >= 0)
   {
      pthread_mutex_lock(&g_tz.lock);
      set_bit(&g_tz.remote_buttons, tv->btn, pressed);
      pthread_mutex_unlock(&g_tz.lock);
      return ECORE_CALLBACK_PASS_ON;
   }

   memset(&ev, 0, sizeof(ev));
   ev.pressed    = pressed;
   ev.rk         = tv ? tv->rk : 0;
   ev.linux_code = k->keycode >= 8 ? (uint16_t)(k->keycode - 8) : 0;
   ev.mod        = (uint16_t)(k->modifiers & 0x0f); /* same bits as RETROKMOD */
   if (!tv && pressed)
      ev.utf32   = utf8_first(k->string);

   push_key(&ev);
   return ECORE_CALLBACK_PASS_ON;
}

/* ------------------------------------------------------------------ */
/* Gamepads (Ecore joystick events)                                    */
/* ------------------------------------------------------------------ */

static int joy_button_map(int b)
{
   switch (b)
   {
      case ECORE_EVENT_JOYSTICK_BUTTON_FACE_0:         return TIZEN_BTN_B;  /* bottom */
      case ECORE_EVENT_JOYSTICK_BUTTON_FACE_1:         return TIZEN_BTN_A;  /* right */
      case ECORE_EVENT_JOYSTICK_BUTTON_FACE_2:         return TIZEN_BTN_Y;  /* left */
      case ECORE_EVENT_JOYSTICK_BUTTON_FACE_3:         return TIZEN_BTN_X;  /* top */
      case ECORE_EVENT_JOYSTICK_BUTTON_LEFT_SHOULDER:  return TIZEN_BTN_L;
      case ECORE_EVENT_JOYSTICK_BUTTON_RIGHT_SHOULDER: return TIZEN_BTN_R;
      case ECORE_EVENT_JOYSTICK_BUTTON_SELECT:         return TIZEN_BTN_SELECT;
      case ECORE_EVENT_JOYSTICK_BUTTON_START:          return TIZEN_BTN_START;
      case ECORE_EVENT_JOYSTICK_BUTTON_LEFT_ANALOG_STICK:  return TIZEN_BTN_L3;
      case ECORE_EVENT_JOYSTICK_BUTTON_RIGHT_ANALOG_STICK: return TIZEN_BTN_R3;
      case ECORE_EVENT_JOYSTICK_BUTTON_META:           return TIZEN_BTN_GUIDE;
      default: break;
   }
   return -1;
}

static void set_bit(uint32_t *v, int bit, bool on)
{
   if (on)
      *v |=  (1u << bit);
   else
      *v &= ~(1u << bit);
}

static int16_t to_s16(double v)
{
   if (v >  1.0) v =  1.0;
   if (v < -1.0) v = -1.0;
   return (int16_t)(v * 32767.0);
}

static Eina_Bool on_joystick(void *data, int type, void *event)
{
   const Ecore_Event_Joystick *j = (const Ecore_Event_Joystick*)event;
   tizen_pad_state_t *p;

   if (j->index >= TIZEN_MAX_REAL_PADS)
      return ECORE_CALLBACK_PASS_ON;

   pthread_mutex_lock(&g_tz.lock);
   p = &g_tz.pads[j->index];

   switch (j->type)
   {
      case ECORE_EVENT_JOYSTICK_EVENT_TYPE_CONNECTED:
         p->connected = true;
         snprintf(p->name, sizeof(p->name), "Tizen Gamepad");
         break;
      case ECORE_EVENT_JOYSTICK_EVENT_TYPE_DISCONNECTED:
         memset(p, 0, sizeof(*p));
         break;
      case ECORE_EVENT_JOYSTICK_EVENT_TYPE_BUTTON:
      {
         int b = joy_button_map(j->button.index);
         if (!p->connected)
         {
            /* Some firmwares never send CONNECTED: treat the first input
             * as the connection. */
            p->connected = true;
            snprintf(p->name, sizeof(p->name), "Tizen Gamepad");
            }
         if (b >= 0)
            set_bit(&p->buttons, b, j->button.value > 0.5);
         break;
      }
      case ECORE_EVENT_JOYSTICK_EVENT_TYPE_AXIS:
         if (!p->connected)
         {
            p->connected = true;
            snprintf(p->name, sizeof(p->name), "Tizen Gamepad");
            }
         switch (j->axis.index)
         {
            case ECORE_EVENT_JOYSTICK_AXIS_HAT_X:
               set_bit(&p->buttons, TIZEN_BTN_LEFT,  j->axis.value < -0.5);
               set_bit(&p->buttons, TIZEN_BTN_RIGHT, j->axis.value >  0.5);
               break;
            case ECORE_EVENT_JOYSTICK_AXIS_HAT_Y:
               set_bit(&p->buttons, TIZEN_BTN_UP,    j->axis.value < -0.5);
               set_bit(&p->buttons, TIZEN_BTN_DOWN,  j->axis.value >  0.5);
               break;
            case ECORE_EVENT_JOYSTICK_AXIS_LEFT_SHOULDER:
               set_bit(&p->buttons, TIZEN_BTN_L2, j->axis.value > 0.5);
               break;
            case ECORE_EVENT_JOYSTICK_AXIS_RIGHT_SHOULDER:
               set_bit(&p->buttons, TIZEN_BTN_R2, j->axis.value > 0.5);
               break;
            case ECORE_EVENT_JOYSTICK_AXIS_LEFT_ANALOG_HOR:
               p->axes[0] = to_s16(j->axis.value);
               break;
            case ECORE_EVENT_JOYSTICK_AXIS_LEFT_ANALOG_VER:
               p->axes[1] = to_s16(j->axis.value);
               break;
            case ECORE_EVENT_JOYSTICK_AXIS_RIGHT_ANALOG_HOR:
               p->axes[2] = to_s16(j->axis.value);
               break;
            case ECORE_EVENT_JOYSTICK_AXIS_RIGHT_ANALOG_VER:
               p->axes[3] = to_s16(j->axis.value);
               break;
            default:
               break;
         }
         break;
      default:
         break;
   }
   pthread_mutex_unlock(&g_tz.lock);
   return ECORE_CALLBACK_PASS_ON;
}

/* ------------------------------------------------------------------ */
/* Window focus                                                        */
/* ------------------------------------------------------------------ */

static Eina_Bool on_focus_in(void *data, int type, void *event)
{
   g_tz.focus = true;
   return ECORE_CALLBACK_PASS_ON;
}

static Eina_Bool on_focus_out(void *data, int type, void *event)
{
   g_tz.focus = false;
   return ECORE_CALLBACK_PASS_ON;
}

static Eina_Bool on_visibility(void *data, int type, void *event)
{
   const Ecore_Wl2_Event_Window_Visibility_Change *v =
      (const Ecore_Wl2_Event_Window_Visibility_Change*)event;
   if (g_tz.window && v->win == (unsigned)ecore_wl2_window_id_get(g_tz.window))
      g_tz.focus = !v->fully_obscured;
   return ECORE_CALLBACK_PASS_ON;
}

/* ------------------------------------------------------------------ */
/* Accessors for the drivers                                           */
/* ------------------------------------------------------------------ */

void *tizen_platform_wl_display(void) { return g_tz.wl_display; }
void *tizen_platform_wl_surface(void) { return g_tz.wl_surface; }
bool  tizen_platform_has_focus(void)  { return g_tz.focus; }
bool  tizen_platform_quit_requested(void) { return g_tz.quit; }
const char *tizen_platform_lib_dir(void) { return g_tz.lib_dir; }

void tizen_platform_screen_size(unsigned *width, unsigned *height)
{
   *width  = g_tz.width;
   *height = g_tz.height;
}

bool tizen_platform_pop_key(tizen_key_event_t *ev)
{
   bool ok = false;
   pthread_mutex_lock(&g_tz.lock);
   if (g_tz.keyq_tail != g_tz.keyq_head)
   {
      *ev            = g_tz.keyq[g_tz.keyq_tail];
      g_tz.keyq_tail = (g_tz.keyq_tail + 1) % KEYQ_SIZE;
      ok             = true;
   }
   pthread_mutex_unlock(&g_tz.lock);
   return ok;
}

unsigned tizen_platform_get_pads(tizen_pad_state_t pads[TIZEN_MAX_PADS])
{
   /* Which device each port showed last time: -2 none, -1 remote, n pad n. */
   static int last_src[TIZEN_MAX_PADS] = { -2, -2, -2, -2, -2 };
   unsigned i, port = 0, changed = 0;
   int src[TIZEN_MAX_PADS];

   memset(pads, 0, sizeof(tizen_pad_state_t) * TIZEN_MAX_PADS);
   for (i = 0; i < TIZEN_MAX_PADS; i++)
      src[i] = -2;

   pthread_mutex_lock(&g_tz.lock);
   for (i = 0; i < TIZEN_MAX_REAL_PADS; i++)
   {
      if (!g_tz.pads[i].connected)
         continue;
      pads[port] = g_tz.pads[i];
      src[port]  = (int)i;
      port++;
   }
   pads[port].connected = true;
   pads[port].buttons   = g_tz.remote_buttons;
   snprintf(pads[port].name, sizeof(pads[port].name), "Tizen Remote");
   src[port]            = -1;
   pthread_mutex_unlock(&g_tz.lock);

   for (i = 0; i < TIZEN_MAX_PADS; i++)
   {
      if (src[i] != last_src[i])
         changed |= 1u << i;
      last_src[i] = src[i];
   }
   return changed;
}

/* ------------------------------------------------------------------ */
/* Start-up                                                            */
/* ------------------------------------------------------------------ */

static void mkdir_p(const char *path)
{
   char tmp[1200];
   char *p;
   snprintf(tmp, sizeof(tmp), "%s", path);
   for (p = tmp + 1; *p; p++)
   {
      if (*p == '/')
      {
         *p = '\0';
         mkdir(tmp, 0755);
         *p = '/';
      }
   }
   mkdir(tmp, 0755);
}

static void strip_slash(char *s)
{
   size_t n = strlen(s);
   while (n > 1 && s[n - 1] == '/')
      s[--n] = '\0';
}

/* Paths and drivers are rewritten on every start (install paths can change
 * between versions); everything else lives in the user's retroarch.cfg. */
static bool write_tizen_config(void)
{
   const char *d = g_tz.data_dir, *r = g_tz.res_dir, *l = g_tz.lib_dir;
   FILE *f;
   char sub[1200];
   static const char *dirs[] = {
      "saves", "states", "system", "screenshots", "playlists", "downloads",
      "thumbnails", "remaps", "config", "logs", "cheats", "database",
      "cache", "recordings", "shaders", "overlays", "database/rdb",
   };
   unsigned i;

   for (i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++)
   {
      snprintf(sub, sizeof(sub), "%s/%s", d, dirs[i]);
      mkdir_p(sub);
   }

   if (!(f = fopen(g_tz.append_path, "w")))
   {
      TERR("cannot write %s: %s", g_tz.append_path, strerror(errno));
      return false;
   }

   fprintf(f, "# Written by the Tizen launcher on every start, do not edit.\n");
   fprintf(f, "video_driver = \"gl\"\n");
   fprintf(f, "video_context_driver = \"tizen\"\n");
   fprintf(f, "input_driver = \"tizen\"\n");
   fprintf(f, "input_joypad_driver = \"tizen\"\n");
   fprintf(f, "audio_driver = \"tizen\"\n");
   fprintf(f, "video_fullscreen = \"true\"\n");
   fprintf(f, "video_windowed_fullscreen = \"true\"\n");
   fprintf(f, "libretro_directory = \"%s/cores\"\n", l);
   fprintf(f, "libretro_info_path = \"%s/info\"\n", r);
   /* Unpacked from res/assets.zip by the C# host; writable for Update Assets. */
   fprintf(f, "assets_directory = \"%s/assets\"\n", d);
   fprintf(f, "joypad_autoconfig_dir = \"%s/autoconfig\"\n", r);
   /* Not shipped (too big): filled by Online Updater, so they are writable. */
   fprintf(f, "video_shader_dir = \"%s/shaders\"\n", d);
   fprintf(f, "overlay_directory = \"%s/overlays\"\n", d);
   fprintf(f, "content_database_path = \"%s/database/rdb\"\n", d);
   fprintf(f, "system_directory = \"%s/system\"\n", d);
   fprintf(f, "savefile_directory = \"%s/saves\"\n", d);
   fprintf(f, "savestate_directory = \"%s/states\"\n", d);
   fprintf(f, "screenshot_directory = \"%s/screenshots\"\n", d);
   fprintf(f, "playlist_directory = \"%s/playlists\"\n", d);
   fprintf(f, "core_assets_directory = \"%s/downloads\"\n", d);
   fprintf(f, "thumbnails_directory = \"%s/thumbnails\"\n", d);
   fprintf(f, "input_remapping_directory = \"%s/remaps\"\n", d);
   fprintf(f, "rgui_config_directory = \"%s/config\"\n", d);
   fprintf(f, "cheat_database_path = \"%s/cheats\"\n", d);
   fprintf(f, "cache_directory = \"%s/cache\"\n", d);
   fprintf(f, "log_dir = \"%s/logs\"\n", d);
   fprintf(f, "recording_output_directory = \"%s/recordings\"\n", d);
   /* Cores are built for Tizen and shipped in the package: the buildbot's
    * Linux cores use a different float ABI and would not load. */
   /* The remote comes after any gamepad, so let every port drive the menu. */
   fprintf(f, "all_users_control_menu = \"true\"\n");
   fprintf(f, "menu_show_core_updater = \"false\"\n");
   fprintf(f, "core_updater_buildbot_cores_url = \"\"\n");
   fclose(f);

   /* First start: a few TV friendly defaults the user can change later. */
   if (access(g_tz.config_path, F_OK) != 0 && (f = fopen(g_tz.config_path, "w")))
   {
      fprintf(f, "menu_driver = \"xmb\"\n");
      fprintf(f, "rgui_browser_directory = \"/opt/media\"\n");
      fprintf(f, "pause_nonactive = \"true\"\n");
      fprintf(f, "video_vsync = \"true\"\n");
      fprintf(f, "video_threaded = \"false\"\n");
      fprintf(f, "audio_out_rate = \"48000\"\n");
      fprintf(f, "audio_latency = \"64\"\n");
      fprintf(f, "menu_mouse_enable = \"false\"\n");
      fprintf(f, "menu_pointer_enable = \"false\"\n");
      fprintf(f, "config_save_on_exit = \"true\"\n");
      fprintf(f, "input_autodetect_enable = \"true\"\n");
      fprintf(f, "log_to_file = \"true\"\n");
      fprintf(f, "log_to_file_timestamp = \"false\"\n");
      fprintf(f, "frontend_log_level = \"1\"\n");
      fclose(f);
   }
   return true;
}

static void notify_exit(void *data)
{
   if (g_tz.on_exit)
      g_tz.on_exit(g_tz.exit_code);
}

static void *retroarch_thread(void *arg)
{
   char *argv[12];
   int   argc = 0;

   argv[argc++] = (char*)"retroarch";
   argv[argc++] = (char*)"--config";
   argv[argc++] = g_tz.config_path;
   argv[argc++] = (char*)"--appendconfig";
   argv[argc++] = g_tz.append_path;
   if (g_tz.core_path[0])
   {
      argv[argc++] = (char*)"-L";
      argv[argc++] = g_tz.core_path;
   }
   if (g_tz.content_path[0])
      argv[argc++] = g_tz.content_path;
   else if (!g_tz.core_path[0])
      argv[argc++] = (char*)"--menu";
   argv[argc] = NULL;

   TLOG("starting RetroArch");
   g_tz.exit_code = rarch_main(argc, argv, NULL);
   TLOG("RetroArch exited with %d", g_tz.exit_code);
   g_tz.running = false;

   ecore_main_loop_thread_safe_call_async(notify_exit, NULL);
   return NULL;
}

int ra_tizen_start(const char *data_dir, const char *res_dir,
      const char *lib_dir, const char *core_path, const char *content_path,
      ra_tizen_exit_cb on_exit)
{
   int w = 0, h = 0;
   unsigned i;
   pthread_attr_t attr;
   char log_path[1200];

   if (g_tz.running)
      return 0;

   snprintf(g_tz.data_dir, sizeof(g_tz.data_dir), "%s", data_dir ? data_dir : "/tmp");
   snprintf(g_tz.res_dir,  sizeof(g_tz.res_dir),  "%s", res_dir  ? res_dir  : "");
   snprintf(g_tz.lib_dir,  sizeof(g_tz.lib_dir),  "%s", lib_dir  ? lib_dir  : "");
   snprintf(g_tz.core_path, sizeof(g_tz.core_path), "%s", core_path ? core_path : "");
   snprintf(g_tz.content_path, sizeof(g_tz.content_path), "%s", content_path ? content_path : "");
   strip_slash(g_tz.data_dir);
   strip_slash(g_tz.res_dir);
   strip_slash(g_tz.lib_dir);
   snprintf(g_tz.config_path, sizeof(g_tz.config_path), "%s/retroarch.cfg", g_tz.data_dir);
   snprintf(g_tz.append_path, sizeof(g_tz.append_path), "%s/tizen-paths.cfg", g_tz.data_dir);
   g_tz.on_exit = on_exit;

   mkdir_p(g_tz.data_dir);
   setenv("HOME", g_tz.data_dir, 1);
   setenv("XDG_CONFIG_HOME", g_tz.data_dir, 1);
   setenv("EGL_PLATFORM", "wayland", 0);

   /* Messages from before the log file is opened end up here. */
   snprintf(log_path, sizeof(log_path), "%s/stderr.log", g_tz.data_dir);
   freopen(log_path, "w", stderr);
   setvbuf(stderr, NULL, _IONBF, 0);

   if (!write_tizen_config())
      return -1;

   ecore_wl2_init();
   g_tz.ecore_display = ecore_wl2_connected_display_get(NULL);
   if (!g_tz.ecore_display)
   {
      TERR("no Wayland display");
      return -2;
   }
   g_tz.wl_display = ecore_wl2_display_get(g_tz.ecore_display);
   ecore_wl2_display_screen_size_get(g_tz.ecore_display, &w, &h);
   if (w <= 0 || h <= 0)
   {
      w = 1920;
      h = 1080;
   }
   g_tz.width  = (unsigned)w;
   g_tz.height = (unsigned)h;
   TLOG("screen %dx%d", w, h);

   g_tz.window = ecore_wl2_window_new(g_tz.ecore_display, NULL, 0, 0, w, h);
   if (!g_tz.window)
   {
      TERR("cannot create window");
      return -3;
   }
   ecore_wl2_window_type_set(g_tz.window, ECORE_WL2_WINDOW_TYPE_TOPLEVEL);
   ecore_wl2_window_title_set(g_tz.window, "RetroArch");
   ecore_wl2_window_class_set(g_tz.window, "RetroArch");
   ecore_wl2_window_alpha_set(g_tz.window, EINA_FALSE);
   ecore_wl2_window_fullscreen_set(g_tz.window, EINA_TRUE);
   ecore_wl2_window_show(g_tz.window);
   ecore_wl2_window_activate(g_tz.window);
   g_tz.wl_surface = ecore_wl2_window_surface_get(g_tz.window);
   if (!g_tz.wl_surface || !g_tz.wl_display)
   {
      TERR("no wl_surface");
      return -4;
   }

   for (i = 0; i < sizeof(grab_keys) / sizeof(grab_keys[0]); i++)
      if (!ecore_wl2_window_keygrab_set(g_tz.window, grab_keys[i], 0, 0, 0,
               ECORE_WL2_WINDOW_KEYGRAB_TOPMOST))
         TLOG("keygrab %s failed", grab_keys[i]);

   i = 0;
   g_tz.handlers[i++] = ecore_event_handler_add(ECORE_EVENT_KEY_DOWN, on_key, NULL);
   g_tz.handlers[i++] = ecore_event_handler_add(ECORE_EVENT_KEY_UP,   on_key, NULL);
   g_tz.handlers[i++] = ecore_event_handler_add(ECORE_EVENT_JOYSTICK, on_joystick, NULL);
   g_tz.handlers[i++] = ecore_event_handler_add(ECORE_WL2_EVENT_FOCUS_IN,  on_focus_in, NULL);
   g_tz.handlers[i++] = ecore_event_handler_add(ECORE_WL2_EVENT_FOCUS_OUT, on_focus_out, NULL);
   g_tz.handlers[i++] = ecore_event_handler_add(ECORE_WL2_EVENT_WINDOW_VISIBILITY_CHANGE,
         on_visibility, NULL);

   g_tz.focus   = true;
   g_tz.quit    = false;
   g_tz.running = true;

   /* Cores (and RetroArch's menu with large thumbnails) like big stacks. */
   pthread_attr_init(&attr);
   pthread_attr_setstacksize(&attr, 16 * 1024 * 1024);
   if (pthread_create(&g_tz.thread, &attr, retroarch_thread, NULL) != 0)
   {
      pthread_attr_destroy(&attr);
      g_tz.running = false;
      TERR("cannot start RetroArch thread");
      return -5;
   }
   pthread_attr_destroy(&attr);
   return 0;
}

void ra_tizen_pause(void)  { g_tz.focus = false; }
void ra_tizen_resume(void) { g_tz.focus = true;  }

void ra_tizen_quit(void)
{
   struct timespec ts;
   unsigned i;

   g_tz.quit = true;
   if (g_tz.running)
   {
      /* Give RetroArch a few seconds to write SRAM and the config. */
      clock_gettime(CLOCK_REALTIME, &ts);
      ts.tv_sec += 4;
      pthread_timedjoin_np(g_tz.thread, NULL, &ts);
   }
   for (i = 0; i < sizeof(g_tz.handlers) / sizeof(g_tz.handlers[0]); i++)
      if (g_tz.handlers[i])
      {
         ecore_event_handler_del(g_tz.handlers[i]);
         g_tz.handlers[i] = NULL;
      }
}
