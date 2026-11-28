/* badapple.c — play packed 1-bpp frames on the panel and report fps.
 *
 * No Python, no image decoding: the frames are already packed the way the
 * controller wants them, so this only times einkdrv_pi_display_partial(). The
 * frame source (scan, sort, load) is badapple_frames.c.
 *
 * usage: badapple [dir] [--loops N] [--max N] [--rearm 0|1] [--pll 0xNN]
 *   dir default /home/distiller/badapple_frames
 *   --rearm/--pll leave the driver default unless given (measure the lever, do
 *   not silently change it)
 *
 * exit: 0 ok, 1 no frames, 2 panel error
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "badapple_frames.h"
#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"

static long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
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

    badapple_set set;
    if (badapple_load(dir, max_frames, EPD_FRAME_BYTES, &set) != 0) {
        return 1;
    }

    if (einkdrv_pi_open() != 0) {
        fprintf(stderr, "panel open failed\n");
        badapple_set_free(&set);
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
        badapple_set_free(&set);
        return 2;
    }
    if (pll >= 0) {
        einkdrv_pi_set_pll((uint8_t)pll);
    }

    long shown = 0;
    const long t_start = now_ms();
    long worst = 0, best = 1L << 30;
    long sum = 0;
    for (long l = 0; l < loops; l++) {
        for (size_t i = 0; i < set.count; i++) {
            const long t0 = now_ms();
            const int rc = einkdrv_pi_display_partial(set.data + i * set.frame_bytes);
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
    badapple_set_free(&set);
    return 0;
}
