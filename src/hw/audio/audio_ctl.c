/* audio_ctl.c — WM8960 sysfs controls (v2 truth).
 *
 * Volume and input gain live as sysfs attributes under the codec's i2c node, so
 * this path needs no ALSA and no libasound: it works as soon as the WM8960
 * driver is bound. Values are percentages, clamped by the caller-visible
 * contract (0..100) rather than silently coerced.
 */

#define _POSIX_C_SOURCE 200809L

#include "audio_internal.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Discover the WM8960 sysfs dir: match "1-0018" under i2c. */
static void find_codec_dir(char *out, size_t outsz)
{
    const char *base = "/sys/devices/platform/axi";
    DIR *d = opendir(base);
    if (d == NULL) {
        out[0] = '\0';
        return;
    }
    struct dirent *e;
    char cand[512];
    while ((e = readdir(d)) != NULL) {
        if (strstr(e->d_name, "i2c") == NULL) {
            continue;
        }
        snprintf(cand, sizeof(cand), "%s/%s/1-0018", base, e->d_name);
        DIR *dd = opendir(cand);
        if (dd != NULL) {
            closedir(dd);
            snprintf(out, outsz, "%s", cand);
            closedir(d);
            return;
        }
    }
    closedir(d);
    out[0] = '\0';
}

audio_ctl *audio_ctl_open(const char *base_path)
{
    audio_ctl *c = calloc(1, sizeof(*c));
    if (c == NULL) {
        return NULL;
    }
    if (base_path != NULL) {
        snprintf(c->dir, sizeof(c->dir), "%s", base_path);
    } else {
        find_codec_dir(c->dir, sizeof(c->dir));
    }
    if (c->dir[0] == '\0') {
        free(c);
        return NULL;
    }
    return c;
}

void audio_ctl_close(audio_ctl *c)
{
    free(c);
}

static int read_int(const char *path)
{
    char buf[64];
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return -1;
    }
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) {
        return -1;
    }
    buf[n] = '\0';
    return atoi(buf);
}

static int write_int(const char *path, int val)
{
    char buf[64];
    int fd = open(path, O_WRONLY);
    if (fd < 0) {
        return -1;
    }
    int n = snprintf(buf, sizeof(buf), "%d\n", val);
    ssize_t w = write(fd, buf, (size_t)n);
    close(fd);
    return w == n ? 0 : -1;
}

int audio_ctl_set_input_gain(audio_ctl *c, int percent)
{
    if (c == NULL || percent < 0 || percent > 100) {
        return -1;
    }
    char p[640];
    snprintf(p, sizeof(p), "%s/input_gain", c->dir);
    return write_int(p, percent);
}

int audio_ctl_set_volume(audio_ctl *c, int percent)
{
    if (c == NULL || percent < 0 || percent > 100) {
        return -1;
    }
    char p[640];
    snprintf(p, sizeof(p), "%s/volume_level", c->dir);
    return write_int(p, percent);
}

int audio_ctl_get_input_gain(audio_ctl *c)
{
    if (c == NULL) {
        return -1;
    }
    char p[640];
    snprintf(p, sizeof(p), "%s/input_gain", c->dir);
    return read_int(p);
}

int audio_ctl_get_volume(audio_ctl *c)
{
    if (c == NULL) {
        return -1;
    }
    char p[640];
    snprintf(p, sizeof(p), "%s/volume_level", c->dir);
    return read_int(p);
}
