/*  Copyright 2005-2006 Theo Berkau

    This file is part of Yabause.

    Yabause is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    Yabause is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with Yabause; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301  USA
*/

/*! \file sndsdl.c
    \brief SDL sound interface.
*/

#ifdef HAVE_LIBSDL

#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>
#include "error.h"
#include "scsp.h"
#include "sndsdl.h"
#include "debug.h"

static int SNDSDLInit(void);
static void SNDSDLDeInit(void);
static int SNDSDLReset(void);
static int SNDSDLChangeVideoFormat(int vertfreq);
static void SNDSDLUpdateAudio(u32 *leftchanbuffer, u32 *rightchanbuffer, u32 num_samples);
static u32 SNDSDLGetAudioSpace(void);
static void SNDSDLMuteAudio(void);
static void SNDSDLUnMuteAudio(void);
static void SNDSDLSetVolume(int volume);
#ifdef USE_SCSPMIDI
int SNDSDLMidiChangePorts(int inport, int outport);
u8 SNDSDLMidiIn(int *isdata);
int SNDSDLMidiOut(u8 data);
#endif

SoundInterface_struct SNDSDL = {
SNDCORE_SDL,
"SDL Sound Interface",
SNDSDLInit,
SNDSDLDeInit,
SNDSDLReset,
SNDSDLChangeVideoFormat,
SNDSDLUpdateAudio,
SNDSDLGetAudioSpace,
SNDSDLMuteAudio,
SNDSDLUnMuteAudio,
SNDSDLSetVolume,
#ifdef USE_SCSPMIDI
SNDSDLMidiChangePorts,
SNDSDLMidiIn,
SNDSDLMidiOut
#endif
};

#define NUMSOUNDBLOCKS  8
#define FRAMEBYTES      (sizeof(s16) * 2)

// Frames the device takes per callback. At 1024 the Pi 4 ran out of sound when
// a callback came late. Has to stay below the cushion.
#define SOUNDBLOCKSAMPLES "2048"

#define SOUNDMAXVOLUME 128

// Cushion held in the ring, in stereo frames: five video frames, 83 ms.
#define SOUNDPREFILLSAMPLES ((44100 / 60) * 5)

// The emulator makes 44100/60 samples per emulated frame, so its rate follows
// the frame rate, while the device plays at exactly its own 44100 Hz. The two
// always drift apart, so resample by up to 1%, too little to hear, to keep the
// ring at the cushion.
#define SOUNDRATIOMIN   0.99
#define SOUNDRATIOMAX   1.01
#define SOUNDRATIOGAIN  0.10  // ratio trim per unit of fill error
#define SOUNDRATIOSLEW  0.05  // how fast the ratio follows its target

static s16 *stereodata16;
static u32 soundoffset;    // write position in bytes
static u32 soundpos;       // read position in bytes
static u32 soundbuffered;  // bytes written but not played yet
static u32 soundbufsize;
static int soundpriming;   // playing silence until the cushion is back
static SDL_AudioStream *soundstream;
static u8 soundvolume;
static int muted = 0;

// For --check
volatile u32 SNDSDLGaps;   // times the ring ran dry after it had filled
volatile u32 SNDSDLHeard;  // set once anything but silence was made

static double soundratio;  // output frames made per input frame
static double soundfrac;   // read position inside the input block
static s32 soundlastl;     // last input frame, to interpolate across blocks
static s32 soundlastr;

//////////////////////////////////////////////////////////////////////////////

// The audio lock must be held, or the device not running yet.
static void ResetStream(void)
{
   soundpos = 0;
   soundoffset = 0;
   soundbuffered = 0;
   soundpriming = 1;
   soundratio = 1.0;
   soundfrac = 0.0;
   soundlastl = 0;
   soundlastr = 0;
}

//////////////////////////////////////////////////////////////////////////////

// Runs on the SDL audio thread, which holds the stream lock. SDL asks for
// `additional` more bytes; it converts them to what the device plays.
static void SDLCALL MixAudio(UNUSED void *userdata, SDL_AudioStream *stream, int additional, UNUSED int total)
{
   static const u8 silence[4096];
   u32 want = (additional > 0) ? (u32)additional : 0;

   // Whole stereo frames only
   want = (want + FRAMEBYTES - 1) / FRAMEBYTES * FRAMEBYTES;

   if (soundpriming && soundbuffered >= SOUNDPREFILLSAMPLES * FRAMEBYTES)
      soundpriming = 0;

   // Never read past the write position: that replays old sound.
   while (!soundpriming && want > 0 && soundbuffered > 0)
   {
      u32 chunk = want;

      if (chunk > soundbuffered)
         chunk = soundbuffered;
      if (chunk > soundbufsize - soundpos)
         chunk = soundbufsize - soundpos;
      if (muted && chunk > sizeof(silence))
         chunk = sizeof(silence);

      SDL_PutAudioStreamData(stream, muted ? silence : (const u8 *)stereodata16 + soundpos, (int)chunk);

      soundpos += chunk;
      if (soundpos >= soundbufsize)
         soundpos = 0;
      soundbuffered -= chunk;
      want -= chunk;
   }

   // Ran dry. Wait for the whole cushion, so that a hitch is one short gap
   // rather than a click on every callback until the ring has recovered.
   if (want > 0)
   {
      if (!soundpriming)
         SNDSDLGaps++;
      soundpriming = 1;
   }

   while (want > 0)
   {
      u32 chunk = (want > sizeof(silence)) ? sizeof(silence) : want;

      SDL_PutAudioStreamData(stream, silence, (int)chunk);
      want -= chunk;
   }
}

//////////////////////////////////////////////////////////////////////////////

static int SNDSDLInit(void)
{
   const SDL_AudioSpec spec = { SDL_AUDIO_S16, 2, 44100 };

   SDL_InitSubSystem(SDL_INIT_AUDIO);

   // Sized for 50 Hz and kept, so a change of video format never frees a buffer
   // that the audio thread is reading.
   soundbufsize = (spec.freq / 50) * NUMSOUNDBLOCKS * FRAMEBYTES;

   soundvolume = SOUNDMAXVOLUME;

   if ((stereodata16 = (s16 *)calloc(1, soundbufsize)) == NULL)
      return -1;

   ResetStream();

   // Has to be set before the device is opened
   SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, SOUNDBLOCKSAMPLES);

   soundstream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, MixAudio, NULL);
   if (soundstream == NULL)
   {
      YabSetError(YAB_ERR_SDL, (void *)SDL_GetError());
      free(stereodata16);
      stereodata16 = NULL;
      return -1;
   }

   // The stream opens paused
   SDL_ResumeAudioStreamDevice(soundstream);

   return 0;
}

//////////////////////////////////////////////////////////////////////////////

static void SNDSDLDeInit(void)
{
   // Closes the device too
   SDL_DestroyAudioStream(soundstream);
   soundstream = NULL;

   free(stereodata16);
   stereodata16 = NULL;
}

//////////////////////////////////////////////////////////////////////////////

static int SNDSDLReset(void)
{
   return 0;
}

//////////////////////////////////////////////////////////////////////////////

static int SNDSDLChangeVideoFormat(UNUSED int vertfreq)
{
   SDL_LockAudioStream(soundstream);
   ResetStream();
   SDL_UnlockAudioStream(soundstream);

   return 0;
}

//////////////////////////////////////////////////////////////////////////////

static s16 ScaleSample(double sample)
{
   sample = sample * soundvolume / SOUNDMAXVOLUME;
   if (sample > 0x7FFF) return 0x7FFF;
   if (sample < -0x8000) return -0x8000;
   return (s16)sample;
}

static void SNDSDLUpdateAudio(u32 *leftchanbuffer, u32 *rightchanbuffer, u32 num_samples)
{
   const s32 *srcl = (const s32 *)leftchanbuffer;
   const s32 *srcr = (const s32 *)rightchanbuffer;
   double step, err, want;

   SDL_LockAudioStream(soundstream);

   if (stereodata16 == NULL || num_samples == 0)
   {
      SDL_UnlockAudioStream(soundstream);
      return;
   }

   // Walk the input block, making one output frame per step, interpolated
   // between the two input frames around it.
   step = 1.0 / soundratio;

   while (soundfrac < (double)num_samples && soundbuffered + FRAMEBYTES <= soundbufsize)
   {
      u32 i = (u32)soundfrac;
      double f = soundfrac - (double)i;
      double l = (i == 0) ? soundlastl : srcl[i - 1];
      double r = (i == 0) ? soundlastr : srcr[i - 1];
      s16 *dst = stereodata16 + soundoffset / sizeof(s16);

      dst[0] = ScaleSample(l + (srcl[i] - l) * f);
      dst[1] = ScaleSample(r + (srcr[i] - r) * f);
      if (dst[0] | dst[1])
         SNDSDLHeard = 1;

      soundoffset += FRAMEBYTES;
      if (soundoffset >= soundbufsize)
         soundoffset = 0;
      soundbuffered += FRAMEBYTES;
      soundfrac += step;
   }

   soundfrac -= (double)num_samples;
   if (soundfrac < 0.0)
      soundfrac = 0.0; // the ring was full

   soundlastl = srcl[num_samples - 1];
   soundlastr = srcr[num_samples - 1];

   // Steer the ring towards the cushion.
   err = ((double)soundbuffered - SOUNDPREFILLSAMPLES * FRAMEBYTES) / soundbufsize;
   want = 1.0 - SOUNDRATIOGAIN * err;
   if (want > SOUNDRATIOMAX) want = SOUNDRATIOMAX;
   else if (want < SOUNDRATIOMIN) want = SOUNDRATIOMIN;
   soundratio += (want - soundratio) * SOUNDRATIOSLEW;

   SDL_UnlockAudioStream(soundstream);
}

//////////////////////////////////////////////////////////////////////////////

static u32 SNDSDLGetAudioSpace(void)
{
   double space;

   SDL_LockAudioStream(soundstream);
   space = (double)((soundbufsize - soundbuffered) / FRAMEBYTES) / soundratio;
   SDL_UnlockAudioStream(soundstream);

   // In input frames, less one for what soundfrac carries over.
   return (space < 2.0) ? 0 : (u32)space - 1;
}

//////////////////////////////////////////////////////////////////////////////

static void SNDSDLMuteAudio(void)
{
   muted = 1;
}

//////////////////////////////////////////////////////////////////////////////

static void SNDSDLUnMuteAudio(void)
{
   muted = 0;
}

//////////////////////////////////////////////////////////////////////////////

static void SNDSDLSetVolume(int volume)
{
   soundvolume = ( (double)SOUNDMAXVOLUME /(double)100 ) *volume;
}

//////////////////////////////////////////////////////////////////////////////

#ifdef USE_SCSPMIDI
int SNDSDLMidiChangePorts(int inport, int outport)
{
	return 0;
}

//////////////////////////////////////////////////////////////////////////////

u8 SNDSDLMidiIn(int *isdata)
{
	*isdata = 0;
	return 0;
}

//////////////////////////////////////////////////////////////////////////////

int SNDSDLMidiOut(u8 data)
{
	return 1;
}

//////////////////////////////////////////////////////////////////////////////
#endif
#endif
