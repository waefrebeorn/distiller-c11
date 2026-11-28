/* camfeed_capture.c — the capture thread and the once-a-second measurement.
 *
 * Owns no Media Foundation types: it asks camfeed_device.c for frames
 * (camfeed_grab) and hands pixels to camfeed_pix.c for measurement. The only
 * shared state is the frame buffer behind a critical section, plus the stats
 * the window paints.
 *
 * Frame accounting: the newest frame is copied into g_fb and the window is
 * nudged; about once a second the measurement runs over that frame and the
 * stats message repaints the HUD.
 */

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "camfeed_rig.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

frame_buf g_fb;
stats_t g_st;
HWND g_hwnd;
volatile LONG g_quit;
char g_device[128] = "onn";

void camfeed_log(const char *fmt, ...)
{
    const char *path = getenv("CAMFEED_LOG");
    if (path == NULL) {
        path = "C:\\Users\\eman5\\hermes-reports\\qa\\camfeed.log";
    }
    FILE *f = fopen(path, "a");
    if (f == NULL) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

/* Copy a converted frame into the shared buffer, growing it as needed. */
static void publish_frame(const BYTE *px, int w, int h)
{
    EnterCriticalSection(&g_fb.lock);
    if (g_fb.pixels == NULL || g_fb.w != w || g_fb.h != h) {
        free(g_fb.pixels);
        g_fb.w = w;
        g_fb.h = h;
        g_fb.pixels = malloc((size_t)w * (size_t)h * 4);
        g_fb.bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        g_fb.bmi.bmiHeader.biWidth = (LONG)w;
        g_fb.bmi.bmiHeader.biHeight = -(LONG)h;
        g_fb.bmi.bmiHeader.biPlanes = 1;
        g_fb.bmi.bmiHeader.biBitCount = 32;
        g_fb.bmi.bmiHeader.biCompression = BI_RGB;
    }
    if (g_fb.pixels != NULL) {
        memcpy(g_fb.pixels, px, (size_t)w * (size_t)h * 4);
        g_fb.dirty = 1;
    }
    LeaveCriticalSection(&g_fb.lock);
}

/* One measurement pass over the newest frame. */
static void measure_tick(DWORD now, DWORD last_report, int frames_since)
{
    EnterCriticalSection(&g_fb.lock);
    const int w = g_fb.w, h = g_fb.h;
    if (g_fb.pixels != NULL && w > 0 && h > 0) {
        rig_measure(g_fb.pixels, w * 4, w, h, &g_st.panel_p95, &g_st.card_p95,
                    &g_st.ratio_pct);
        g_st.fps = (double)frames_since * 1000.0 / (double)(now - last_report);
    }
    g_st.frames += frames_since;
    g_st.seq++;
    LeaveCriticalSection(&g_fb.lock);
    if (g_hwnd != NULL) {
        PostMessageA(g_hwnd, WM_APP + 2, 0, 0); /* WM_APP_STATS */
    }
}

DWORD WINAPI camfeed_capture_thread(LPVOID arg)
{
    (void)arg;
    void *dev = camfeed_open_device();
    if (dev == NULL) {
        camfeed_log("camfeed_open_device failed");
        return 1;
    }
    DWORD last_report = GetTickCount();
    int frames_since = 0;
    int logged_first = 0;

    while (!g_quit) {
        BYTE *frame = NULL;
        int w = 0, h = 0;
        int rc = camfeed_grab(dev, &frame, &w, &h);
        if (rc == -1 || rc == -2) {
            break;
        }
        if (rc == 0 || frame == NULL) {
            Sleep(1);
            continue;
        }
        if (!logged_first) {
            camfeed_log("first frame %dx%d", w, h);
            logged_first = 1;
        }
        publish_frame(frame, w, h);
        free(frame);

        frames_since++;
        DWORD now = GetTickCount();
        if (now - last_report >= 1000) {
            measure_tick(now, last_report, frames_since);
            frames_since = 0;
            last_report = now;
        }
        if (g_hwnd != NULL) {
            PostMessageA(g_hwnd, WM_APP + 1, 0, 0); /* WM_APP_FRAME */
        }
    }
    camfeed_close_device(dev);
    return 0;
}
