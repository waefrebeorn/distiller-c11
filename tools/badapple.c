/* badapple.c — C11 e-ink animation benchmark over the packed Bad Apple frames.
 *
 * The frames in /home/distiller/badapple_frames are f*.bin, 12480 bytes each:
 * already packed 1-bit MSB-first, which is exactly EPD_FRAME_BYTES. So the
 * player is a loop, a read, and a drive — no decoder, no Python, no PIL.
 *
 * This is the frame-rate benchmark: same frames, same panel, two policies.
 *   --rearm 0   fastest (~430 ms/frame): one-pass partial, leaves residue
 *   --rearm 1   clean (~610 ms/frame): re-arm the partial waveform per frame
 *
 * usage: badapple [dir] [--rearm 0|1] [--pll N] [--loops N] [--max N]
 */
#define _POSIX_C_SOURCE 200809L

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"

#define MAX_FRAMES 4096

static long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

int main(int argc, char **argv)
{
    const char *dir = "/home/distiller/badapple_frames";
    int rearm = -1; /* -1 = leave the driver default */
    int pll = -1;
    long loops = 1;
    long max_frames = 0; /* 0 = all */

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--rearm") == 0 && i + 1 < argc) {
            rearm = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--pll") == 0 && i + 1 < argc) {
            pll = (int)strtol(argv[++i], NULL, 0);
        } else if (strcmp(argv[i], "--loops") == 0 && i + 1 < argc) {
            loops = atol(argv[++i]);
        } else if (strcmp(argv[i], "--max") == 0 && i + 1 < argc) {
            max_frames = atol(argv[++i]);
        } else if (argv[i][0] != '-') {
            dir = argv[i];
        }
    }

    DIR *d = opendir(dir);
    if (d == NULL) {
        fprintf(stderr, "cannot open %s\n", dir);
        return 1;
    }
    char *names[MAX_FRAMES];
    size_t n = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && n < MAX_FRAMES) {
        size_t len = strlen(de->d_name);
        if (len > 4 && strcmp(de->d_name + len - 4, ".bin") == 0) {
            char path[512];
            snprintf(path, sizeof(path), "%s/%s", dir, de->d_name);
            names[n] = strdup(path);
            if (names[n] != NULL) {
                n++;
            }
        }
    }
    closedir(d);
    if (n == 0) {
        fprintf(stderr, "no .bin frames in %s\n", dir);
        return 1;
    }
    qsort(names, n, sizeof(names[0]), cmp_str);
    if (max_frames > 0 && (size_t)max_frames < n) {
        n = (size_t)max_frames;
    }

    /* Load once: the whole point is to time the panel, not the filesystem. */
    uint8_t *frames = malloc(n * EPD_FRAME_BYTES);
    if (frames == NULL) {
        fprintf(stderr, "alloc failed for %zu frames\n", n);
        return 1;
    }
    size_t loaded = 0;
    for (size_t i = 0; i < n; i++) {
        FILE *f = fopen(names[i], "rb");
        if (f == NULL) {
            continue;
        }
        size_t rd = fread(frames + loaded * EPD_FRAME_BYTES, 1, EPD_FRAME_BYTES, f);
        fclose(f);
        if (rd == EPD_FRAME_BYTES) {
            loaded++;
        } else {
            fprintf(stderr, "short frame %s (%zu bytes)\n", names[i], rd);
        }
        free(names[i]);
    }
    if (loaded == 0) {
        fprintf(stderr, "no valid frames loaded\n");
        free(frames);
        return 1;
    }
    fprintf(stderr, "loaded %zu frames from %s\n", loaded, dir);

    if (einkdrv_pi_open() != 0) {
        fprintf(stderr, "panel open failed\n");
        free(frames);
        return 2;
    }
    if (rearm >= 0) {
        einkdrv_pi_set_rearm(rearm);
    }
    /* Session bring-up: full init + one genuine white refresh + partial mode.
     * Must happen before the clock starts; it is a one-time ~6 s. */
    if (einkdrv_pi_boot() != 0) {
        fprintf(stderr, "panel boot failed\n");
        einkdrv_pi_close();
        free(frames);
        return 2;
    }
    if (pll >= 0) {
        einkdrv_pi_set_pll((uint8_t)pll);
    }

    long shown = 0;
    long t_start = now_ms();
    long worst = 0, best = 1L << 30;
    long sum = 0;
    for (long l = 0; l < loops; l++) {
        for (size_t i = 0; i < loaded; i++) {
            const long t0 = now_ms();
            int rc = einkdrv_pi_display_partial(frames + i * EPD_FRAME_BYTES);
            const long dt = now_ms() - t0;
            if (rc != 0) {
                fprintf(stderr, "display failed at frame %zu\n", i);
                break;
            }
            sum += dt;
            if (dt > worst) {
                worst = dt;
            }
            if (dt < best) {
                best = dt;
            }
            shown++;
            if ((shown % 24) == 0) {
                const long el = now_ms() - t_start;
                printf("%4ld frames  %6.2f fps  %4ld ms mean  %4ld/%4ld min/max\n",
                       shown, el > 0 ? (double)shown * 1000.0 / (double)el : 0.0,
                       sum / shown, best, worst);
                fflush(stdout);
            }
        }
    }
    const long total = now_ms() - t_start;
    printf("done: %ld frames in %ld ms -> %.2f fps (mean %ld ms, min %ld, max %ld)\n",
           shown, total, shown ? (double)shown * 1000.0 / (double)total : 0.0,
           shown ? sum / shown : 0L, best, worst);

    einkdrv_pi_close();
    free(frames);
    return 0;
}
