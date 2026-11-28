#ifndef AUDIO_INTERNAL_H
#define AUDIO_INTERNAL_H

/* audio_internal.h — private to src/hw/audio/. NOT a public header.
 *
 * File map:
 *   audio_ctl.c  WM8960 sysfs controls (the production audio path)
 *   audio_pcm.c  raw ALSA PCM path (stub: needs the Linux uapi headers)
 *
 * The two halves share nothing but the header's opaque types, which is why they
 * are separate files: one works on any system with the codec driver loaded, the
 * other cannot work where /dev/snd and the ALSA ioctls are absent.
 */

#include "audio.h"

struct audio_ctl {
    char dir[512];
};

struct audio_pcm {
    int fd;
    audio_format fmt;
    int dir; /* 0 = capture, 1 = playback */
};

#endif /* AUDIO_INTERNAL_H */
