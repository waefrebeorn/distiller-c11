#ifndef CAMFEED_RIG_H
#define CAMFEED_RIG_H

/* camfeed_rig.h — shared contract for the C11 rig feed tool.
 *
 * File map:
 *   camfeed.c          main: args, COM/MF bring-up, message loop, teardown
 *   camfeed_device.c   Media Foundation device/reader behind an opaque handle
 *   camfeed_capture.c  capture thread: grab -> publish -> measure -> repaint
 *   camfeed_pix.c      pixel conversion (NV12/RGB32 -> BGRX32) and measurement
 *   camfeed_view.c     GDI window: live frame, framing boxes, stats HUD
 *
 * The rig targets live in SENSOR coordinates (the camera's native 2592x1944),
 * so one set of numbers serves any negotiated frame size: everything is scaled
 * by (frame_w / SENSOR_W). Measurement and overlay therefore always agree.
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define SENSOR_W 2592.0f
#define SENSOR_H 1944.0f

/* Framing target: where a rectangle should sit, in sensor space. */
typedef struct {
    float x, y, w, h;
} rig_rect;

/* RED box: the 240x416 panel's ACTIVE SCREEN should fill this. */
#define RIG_PANEL ((rig_rect){620.0f, 300.0f, 560.0f, 820.0f})
/* GREEN box: the ColorChecker card's white step bar. */
#define RIG_CARD ((rig_rect){1192.0f, 340.0f, 124.0f, 660.0f})

typedef struct {
    BITMAPINFO bmi;
    BYTE *pixels; /* top-down BGRX32 */
    int w, h;
    CRITICAL_SECTION lock;
    int dirty;
} frame_buf;

typedef struct {
    double fps;
    double panel_p95, card_p95, ratio_pct;
    int frames;
    int seq; /* bumped per delivered frame, for repaint detection */
} stats_t;

/* --- globals owned by camfeed_capture.c, read by camfeed_view.c --- */
extern frame_buf g_fb;
extern stats_t g_st;
extern HWND g_hwnd;
extern volatile LONG g_quit;
extern char g_device[128];

/* --- diagnostics (camfeed_capture.c) ---
 * The window cannot show why capture failed and a detached GUI process has no
 * console, so every stage of the MF bring-up is appended to this log. */
void camfeed_log(const char *fmt, ...);

/* --- pixel conversion + measurement (camfeed_pix.c) --- */
void nv12_to_rgb32(const BYTE *src, DWORD len, int w, int h, int stride, BYTE *dst);
void rgb32_to_rgb32(const BYTE *src, int w, int h, int stride, BYTE *dst);

/* p95 luma of one rectangle, exact via a 256-bin histogram. */
double luma_p95(const BYTE *px, int stride_bytes, int x, int y, int w, int h);

/* (v/255)^2.2 — the linear-light basis for the panel/card ratio. */
double lin_light(double v);

/* Measure both rig regions from one frame. ratio_pct is 0 when the card is
 * unusably dark. All three outputs are optional (NULL is fine). */
void rig_measure(const BYTE *px, int stride_bytes, int w, int h,
                 double *panel_p95, double *card_p95, double *ratio_pct);

/* --- device (camfeed_device.c): Media Foundation behind an opaque handle ---
 * camfeed_grab returns 1 with a malloc'd top-down BGRX32 frame, 0 when no
 * frame is ready, -1 at end of stream, -2 on error. */
void *camfeed_open_device(void);
void camfeed_close_device(void *handle);
int camfeed_grab(void *handle, BYTE **out, int *ow, int *oh);
int camfeed_stream_info(void *handle, unsigned *w, unsigned *h, int *fmt, int *stride);

/* --- capture thread entry (camfeed_capture.c) --- */
DWORD WINAPI camfeed_capture_thread(LPVOID arg);

/* --- window (camfeed_view.c) --- */
int camfeed_create_window(HINSTANCE inst);

#endif /* CAMFEED_RIG_H */
