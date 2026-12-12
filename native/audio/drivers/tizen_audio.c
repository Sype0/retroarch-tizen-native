/*  RetroArch for Tizen - audio through Tizen's audio_out (capi-media-audio-io)
 *
 *  RetroArch is free software: you can redistribute it and/or modify it under the terms
 *  of the GNU General Public License as published by the Free Software Found-
 *  ation, either version 3 of the License, or (at your option) any later version.
 *
 *  RetroArch is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 *  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
 *  PURPOSE.  See the GNU General Public License for more details.
 *
 *  audio_out_write() blocks, so samples go through a ring buffer that a
 *  feeder thread drains. That also lets RetroArch see how full the buffer
 *  is (write_avail) for dynamic rate control.
 */
#include <stdlib.h>
#include <string.h>

#include <media/audio_io.h>

#include <queues/fifo_queue.h>
#include <rthreads/rthreads.h>
#include <retro_miscellaneous.h>

#include "../audio_driver.h"
#include "../../verbosity.h"

typedef struct tizen_audio
{
   audio_out_h    out;
   fifo_buffer_t *fifo;
   slock_t       *lock;
   scond_t       *cond;
   sthread_t     *thread;
   uint8_t       *chunk;
   size_t         chunk_size;
   volatile bool  shutdown;
   volatile bool  running;
   bool           nonblock;
   bool           paused_out;
} tizen_audio_t;

static void tizen_audio_feeder(void *data)
{
   tizen_audio_t *tz = (tizen_audio_t*)data;

   for (;;)
   {
      size_t avail;

      slock_lock(tz->lock);
      while (!tz->shutdown
            && (!tz->running || FIFO_READ_AVAIL(tz->fifo) < tz->chunk_size))
         scond_wait(tz->cond, tz->lock);
      if (tz->shutdown)
      {
         slock_unlock(tz->lock);
         break;
      }
      avail = FIFO_READ_AVAIL(tz->fifo);
      if (avail > tz->chunk_size)
         avail = tz->chunk_size;
      fifo_read(tz->fifo, tz->chunk, avail);
      scond_signal(tz->cond);
      slock_unlock(tz->lock);

      audio_out_write(tz->out, tz->chunk, (unsigned)avail);
   }
}

static void *tizen_audio_init(const char *device, unsigned rate,
      unsigned latency, unsigned block_frames, unsigned *new_rate)
{
   int ret, period = 0;
   size_t fifo_size;
   tizen_audio_t *tz = (tizen_audio_t*)calloc(1, sizeof(*tz));

   if (!tz)
      return NULL;

   /* audio_out accepts 8000 - 48000 Hz */
   if (rate > 48000)
      rate = 48000;
   if (rate < 8000)
      rate = 8000;

   ret = audio_out_create_new((int)rate, AUDIO_CHANNEL_STEREO,
         AUDIO_SAMPLE_TYPE_S16_LE, &tz->out);
   if (ret != AUDIO_IO_ERROR_NONE)
   {
      RARCH_ERR("[Tizen audio] audio_out_create_new(%u) failed: %d.\n", rate, ret);
      free(tz);
      return NULL;
   }
   if ((ret = audio_out_prepare(tz->out)) != AUDIO_IO_ERROR_NONE)
   {
      RARCH_ERR("[Tizen audio] audio_out_prepare failed: %d.\n", ret);
      audio_out_destroy(tz->out);
      free(tz);
      return NULL;
   }

   if (audio_out_get_buffer_size(tz->out, &period) != AUDIO_IO_ERROR_NONE
         || period <= 0)
      period = 1024 * 4;
   tz->chunk_size = (size_t)period;

   if (latency < 32)
      latency = 32;
   fifo_size = (size_t)rate * 4 * latency / 1000;
   if (fifo_size < tz->chunk_size * 3)
      fifo_size = tz->chunk_size * 3;

   tz->fifo     = fifo_new(fifo_size);
   tz->chunk    = (uint8_t*)malloc(tz->chunk_size);
   tz->lock     = slock_new();
   tz->cond     = scond_new();
   tz->running  = true;
   if (!tz->fifo || !tz->chunk || !tz->lock || !tz->cond)
      goto error;

   if (!(tz->thread = sthread_create(tizen_audio_feeder, tz)))
      goto error;

   *new_rate = rate;
   RARCH_LOG("[Tizen audio] %u Hz, period %d bytes, buffer %u bytes.\n",
         rate, period, (unsigned)fifo_size);
   return tz;

error:
   if (tz->fifo)  fifo_free(tz->fifo);
   if (tz->chunk) free(tz->chunk);
   if (tz->lock)  slock_free(tz->lock);
   if (tz->cond)  scond_free(tz->cond);
   audio_out_unprepare(tz->out);
   audio_out_destroy(tz->out);
   free(tz);
   return NULL;
}

static ssize_t tizen_audio_write(void *data, const void *buf, size_t len)
{
   tizen_audio_t *tz  = (tizen_audio_t*)data;
   const uint8_t *src = (const uint8_t*)buf;
   size_t written     = 0;

   slock_lock(tz->lock);
   while (written < len)
   {
      size_t avail = FIFO_WRITE_AVAIL(tz->fifo);
      size_t n     = MIN(avail, len - written);

      if (n)
      {
         fifo_write(tz->fifo, src + written, n);
         written += n;
         scond_signal(tz->cond);
         continue;
      }
      if (tz->nonblock || !tz->running || tz->shutdown)
         break;
      scond_wait(tz->cond, tz->lock);
   }
   slock_unlock(tz->lock);

   return (ssize_t)written;
}

static bool tizen_audio_stop(void *data)
{
   tizen_audio_t *tz = (tizen_audio_t*)data;
   slock_lock(tz->lock);
   tz->running = false;
   scond_signal(tz->cond);
   slock_unlock(tz->lock);
   if (!tz->paused_out)
   {
      audio_out_pause(tz->out);
      tz->paused_out = true;
   }
   return true;
}

static bool tizen_audio_start(void *data, bool is_shutdown)
{
   tizen_audio_t *tz = (tizen_audio_t*)data;
   if (tz->paused_out)
   {
      audio_out_resume(tz->out);
      tz->paused_out = false;
   }
   slock_lock(tz->lock);
   tz->running = true;
   scond_signal(tz->cond);
   slock_unlock(tz->lock);
   return true;
}

static bool tizen_audio_alive(void *data)
{
   tizen_audio_t *tz = (tizen_audio_t*)data;
   return tz && tz->running;
}

static void tizen_audio_set_nonblock_state(void *data, bool state)
{
   tizen_audio_t *tz = (tizen_audio_t*)data;
   tz->nonblock = state;
}

static void tizen_audio_free(void *data)
{
   tizen_audio_t *tz = (tizen_audio_t*)data;
   if (!tz)
      return;

   slock_lock(tz->lock);
   tz->shutdown = true;
   scond_signal(tz->cond);
   slock_unlock(tz->lock);
   /* the feeder may be blocked in a paused stream */
   if (tz->paused_out)
      audio_out_resume(tz->out);
   sthread_join(tz->thread);

   audio_out_unprepare(tz->out);
   audio_out_destroy(tz->out);
   fifo_free(tz->fifo);
   slock_free(tz->lock);
   scond_free(tz->cond);
   free(tz->chunk);
   free(tz);
}

static bool tizen_audio_use_float(void *data) { return false; }

static size_t tizen_audio_write_avail(void *data)
{
   size_t avail;
   tizen_audio_t *tz = (tizen_audio_t*)data;
   slock_lock(tz->lock);
   avail = FIFO_WRITE_AVAIL(tz->fifo);
   slock_unlock(tz->lock);
   return avail;
}

static size_t tizen_audio_buffer_size(void *data)
{
   tizen_audio_t *tz = (tizen_audio_t*)data;
   return tz->fifo->size;
}

audio_driver_t audio_tizen = {
   tizen_audio_init,
   tizen_audio_write,
   tizen_audio_stop,
   tizen_audio_start,
   tizen_audio_alive,
   tizen_audio_set_nonblock_state,
   tizen_audio_free,
   tizen_audio_use_float,
   "tizen",
   NULL, /* device_list_new */
   NULL, /* device_list_free */
   tizen_audio_write_avail,
   tizen_audio_buffer_size,
};
