/* audio_pcm.c — the PCM path, deliberately a stub.
 *
 * Capture/playback need the ALSA uapi ioctls (SNDRV_PCM_IOCTL_*) which are
 * Linux-headers-only; the Distiller's production audio path is the WM8960 sysfs
 * controls in audio_ctl.c. These functions therefore refuse cleanly rather than
 * half-working: a caller that ignores the NULL learns at open time, not when the
 * first buffer of silence arrives on the panel's PCM playback.
 *
 * Kept as its own file so that "PCM is stubbed" is visible in the file list
 * rather than buried at the bottom of the controls module.
 */

#include "audio_internal.h"

#include <stdlib.h>

audio_pcm *audio_capture_open(const audio_format *fmt)
{
    (void)fmt;
    return NULL; /* requires ALSA uapi; sysfs path is primary */
}

audio_pcm *audio_playback_open(const audio_format *fmt)
{
    (void)fmt;
    return NULL;
}

int audio_read(audio_pcm *p, int16_t *buf, size_t nframes)
{
    (void)p;
    (void)buf;
    (void)nframes;
    return -1;
}

int audio_write(audio_pcm *p, const int16_t *buf, size_t nframes)
{
    (void)p;
    (void)buf;
    (void)nframes;
    return -1;
}

void audio_close(audio_pcm *p)
{
    free(p);
}
