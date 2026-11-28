/* camfeed.c — C11 live e-ink rig feed (Win32 + Media Foundation, no deps).
 *
 * Replaces the shell/ffplay preview: one C11 process owns the webcam through
 * Media Foundation, decodes to RGB32, and paints a live window with GDI.
 * It is also a measuring instrument, not just a viewer — every second it
 * computes the two numbers the QA procedure needs, straight from the pixels:
 *
 *   panel white  (p95 luma inside the panel box)
 *   card  white  (p95 luma inside the ColorChecker white step bar)
 *   ratio        (linear light, (v/255)^2.2, panel/card) — the "is the screen
 *                 dirty or is the room blue" number
 *
 * Overlay: RED = where the 240x416 panel's active screen belongs,
 *          GREEN = where the card's white step bar belongs.
 *
 * Build (mingw-w64, UCRT, static):
 *   gcc -std=c11 -O2 -Wall -Wextra -municode tools/camfeed.c -o build-native/camfeed.exe \
 *       -lmfplat -lmfreadwrite -lmfuuid -lole32 -luuid -lgdi32 -luser32 -lshlwapi -static
 *
 * Usage: camfeed.exe [device-substring]
 */

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Framing targets, in sensor coordinates (2592x1944 native, 4:3). */
#define SENSOR_W 2592.0f
#define SENSOR_H 1944.0f
#define PANEL_X  620.0f
#define PANEL_Y  300.0f
#define PANEL_W  560.0f
#define PANEL_H  820.0f
#define CARD_X   1192.0f
#define CARD_Y   340.0f
#define CARD_W   124.0f
#define CARD_H   660.0f

#define WM_APP_FRAME (WM_APP + 1)
#define WM_APP_STATS (WM_APP + 2)

typedef struct {
    BITMAPINFO bmi;
    BYTE *pixels;      /* top-down RGB32 */
    int w, h;
    CRITICAL_SECTION lock;
    int dirty;
} frame_buf;

typedef struct {
    double fps;
    double panel_p95, card_p95, ratio_pct;
    double frame_mean;
    int frames;
    int seq;           /* bumped per delivered frame, for repaint detection */
} stats_t;

static frame_buf g_fb;
static stats_t g_st;
static HWND g_hwnd;
static volatile LONG g_quit;
static char g_device[128] = "onn";

/* ---------- diagnostics ----------
 * The window cannot show why capture failed, and a detached GUI process has
 * no console, so every stage of the MF bring-up writes to this log. */
static void logf_(const char *fmt, ...)
{
    FILE *f = fopen("C:\\Users\\eman5\\hermes-reports\\qa\\camfeed.log", "a");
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

/* ---------- pixel formats ----------
 * The camera's native type is NV12 (the RGB32 request comes back
 * MF_E_INVALIDMEDIATYPE at 2592x1944), so the feed converts in-process
 * instead of depending on an MF video processor being registered. */
typedef enum { PIX_RGB32 = 0, PIX_NV12 = 1, PIX_UNKNOWN = 2 } pix_fmt;

static pix_fmt g_fmt = PIX_UNKNOWN;
static int g_fmt_stride = 0;

static inline BYTE clamp_u8(int v)
{
    return (BYTE)(v < 0 ? 0 : (v > 255 ? 255 : v));
}

/* BT.601 limited-range NV12 -> top-down BGRX32 */
static void nv12_to_rgb32(const BYTE *src, DWORD len, int w, int h, int stride, BYTE *dst)
{
    if (stride <= 0) {
        stride = (int)(((unsigned long long)len * 2ull) / (3ull * (unsigned)h));
        if (stride < w) {
            stride = w;
        }
    }
    const BYTE *yp = src;
    const BYTE *uv = src + (size_t)stride * (size_t)h;
    for (int y = 0; y < h; y++) {
        const BYTE *yr = yp + (size_t)y * (size_t)stride;
        const BYTE *ur = uv + (size_t)(y / 2) * (size_t)stride;
        BYTE *o = dst + (size_t)y * (size_t)w * 4;
        for (int x = 0; x < w; x++) {
            int c = (int)yr[x] - 16;
            int d = (int)ur[(x / 2) * 2] - 128;
            int e = (int)ur[(x / 2) * 2 + 1] - 128;
            if (c < 0) {
                c = 0;
            }
            int r = (298 * c + 409 * e + 128) >> 8;
            int g = (298 * c - 100 * d - 208 * e + 128) >> 8;
            int b = (298 * c + 516 * d + 128) >> 8;
            o[x * 4 + 0] = clamp_u8(b);
            o[x * 4 + 1] = clamp_u8(g);
            o[x * 4 + 2] = clamp_u8(r);
            o[x * 4 + 3] = 255;
        }
    }
}

/* RGB32 -> top-down BGRX32, honouring a negative (bottom-up) stride */
static void rgb32_to_rgb32(const BYTE *src, int w, int h, int stride, BYTE *dst)
{
    if (stride == 0) {
        stride = w * 4;
    }
    for (int y = 0; y < h; y++) {
        int sy = (stride < 0) ? (h - 1 - y) : y;
        const BYTE *s = src + (size_t)sy * (size_t)(stride < 0 ? -stride : stride);
        memcpy(dst + (size_t)y * (size_t)w * 4, s, (size_t)w * 4);
    }
}

/* ---------- percentile helpers (256-bin histogram, exact) ---------- */

static double pct_from_hist(const unsigned *hist, unsigned total, double p)
{
    if (total == 0) {
        return 0.0;
    }
    unsigned target = (unsigned)(p * (double)total);
    unsigned acc = 0;
    for (int v = 0; v < 256; v++) {
        acc += hist[v];
        if (acc >= target) {
            return (double)v;
        }
    }
    return 255.0;
}

static void luma_hist(const BYTE *px, int stride, int x, int y, int w, int h,
                      unsigned *hist, unsigned *total, double *sum)
{
    memset(hist, 0, 256 * sizeof(unsigned));
    *total = 0;
    *sum = 0.0;
    for (int r = y; r < y + h; r++) {
        const BYTE *p = px + (size_t)r * (size_t)stride + (size_t)x * 4;
        for (int c = 0; c < w; c++, p += 4) {
            /* RGB32 little-endian: B,G,R,A */
            unsigned l = (unsigned)((p[2] * 77 + p[1] * 150 + p[0] * 29) >> 8);
            if (l > 255) {
                l = 255;
            }
            hist[l]++;
            (*sum) += (double)l;
            (*total)++;
        }
    }
}

static double lin(double v)
{
    return pow(v / 255.0, 2.2);
}

/* ---------- capture thread ---------- */

static int keep_device(IMFActivate *act)
{
    LPWSTR name = NULL;
    UINT32 len = 0;
    if (FAILED(IMFActivate_GetAllocatedString(act, &MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME,
                                             &name, &len))) {
        return 0;
    }
    char narrow[256] = {0};
    WideCharToMultiByte(CP_UTF8, 0, name, -1, narrow, sizeof(narrow) - 1, NULL, NULL);
    CoTaskMemFree(name);
    CharLowerA(narrow);
    char want[128];
    snprintf(want, sizeof(want), "%s", g_device);
    CharLowerA(want);
    return strstr(narrow, want) != NULL;
}

static IMFSourceReader *open_reader(void)
{
    IMFAttributes *attr = NULL;
    if (FAILED(MFCreateAttributes(&attr, 1))) {
        return NULL;
    }
    IMFAttributes_SetGUID(attr, &MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,
                          &MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID);
    IMFActivate **devs = NULL;
    UINT32 count = 0;
    HRESULT hr = MFEnumDeviceSources(attr, &devs, &count);
    logf_("MFEnumDeviceSources hr=0x%08lx count=%u", (unsigned long)hr, (unsigned)count);
    if (FAILED(hr) || count == 0) {
        IMFAttributes_Release(attr);
        return NULL;
    }
    IMFActivate *chosen = NULL;
    for (UINT32 i = 0; i < count; i++) {
        if (chosen == NULL && keep_device(devs[i])) {
            chosen = devs[i];
            IMFActivate_AddRef(chosen);
        }
    }
    if (chosen == NULL) {
        chosen = devs[0];
        IMFActivate_AddRef(chosen);
    }
    for (UINT32 i = 0; i < count; i++) {
        IMFActivate_Release(devs[i]);
    }
    CoTaskMemFree(devs);

    IMFMediaSource *src = NULL;
    IMFSourceReader *reader = NULL;
    HRESULT hr2 = IMFActivate_ActivateObject(chosen, &IID_IMFMediaSource, (void **)&src);
    logf_("ActivateObject hr=0x%08lx src=%p", (unsigned long)hr2, (void *)src);
    if (SUCCEEDED(hr2)) {
        HRESULT hr3 = MFCreateSourceReaderFromMediaSource(src, NULL, &reader);
        logf_("MFCreateSourceReader hr=0x%08lx reader=%p", (unsigned long)hr3, (void *)reader);
        if (FAILED(hr3)) {
            reader = NULL;
        }
        IMFMediaSource_Release(src);
    }
    IMFActivate_Release(chosen);

    if (reader != NULL) {
        IMFMediaType *mt = NULL;
        MFCreateMediaType(&mt);
        IMFMediaType_SetGUID(mt, &MF_MT_MAJOR_TYPE, &MFMediaType_Video);
        IMFMediaType_SetGUID(mt, &MF_MT_SUBTYPE, &MFVideoFormat_RGB32);
        HRESULT hr4 = IMFSourceReader_SetCurrentMediaType(reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM,
                                                          NULL, mt);
        logf_("SetCurrentMediaType(RGB32) hr=0x%08lx", (unsigned long)hr4);
        IMFMediaType_Release(mt);
        if (FAILED(hr4)) {
            /* fall back to the first native type and let MF convert */
            IMFMediaType *native = NULL;
            HRESULT hr5 = IMFSourceReader_GetNativeMediaType(
                reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &native);
            logf_("GetNativeMediaType hr=0x%08lx", (unsigned long)hr5);
            if (SUCCEEDED(hr5) && native != NULL) {
                HRESULT hr6 = IMFSourceReader_SetCurrentMediaType(
                    reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, native);
                logf_("SetCurrentMediaType(native) hr=0x%08lx", (unsigned long)hr6);
                IMFMediaType_Release(native);
            }
        }
        /* what did we actually get? */
        IMFMediaType *cur = NULL;
        if (SUCCEEDED(IMFSourceReader_GetCurrentMediaType(
                reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, &cur))) {
            UINT64 fs = 0;
            IMFAttributes_GetUINT64((IMFAttributes *)cur, &MF_MT_FRAME_SIZE, &fs);
            GUID g = {0};
            IMFAttributes_GetGUID((IMFAttributes *)cur, &MF_MT_SUBTYPE, &g);
            logf_("current type %ux%u subtype %08lx-%04x",
                  (unsigned)(fs >> 32), (unsigned)(fs & 0xFFFFFFFFu),
                  (unsigned long)g.Data1, (unsigned)g.Data2);
            IMFMediaType_Release(cur);
        }
    }
    IMFAttributes_Release(attr);
    return reader;
}

static DWORD WINAPI capture_thread(LPVOID arg)
{
    (void)arg;
    IMFSourceReader *reader = open_reader();
    if (reader == NULL) {
        return 1;
    }
    DWORD last_report = GetTickCount();
    int frames_since = 0;

    while (!g_quit) {
        DWORD flags = 0;
        LONGLONG ts = 0;
        DWORD stream = 0;
        IMFSample *sample = NULL;
        HRESULT rhr = IMFSourceReader_ReadSample(reader,
                                                 (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM,
                                                 0, &stream, &flags, &ts, &sample);
        if (frames_since == 0 && g_st.frames == 0) {
            logf_("first ReadSample hr=0x%08lx flags=%lu sample=%p",
                  (unsigned long)rhr, (unsigned long)flags, (void *)sample);
        }
        if (FAILED(rhr)) {
            logf_("ReadSample failed hr=0x%08lx", (unsigned long)rhr);
            break;
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
            if (sample) {
                IMFSample_Release(sample);
            }
            break;
        }
        if (sample == NULL) {
            Sleep(1);
            continue;
        }
        IMFMediaBuffer *buf = NULL;
        if (SUCCEEDED(IMFSample_ConvertToContiguousBuffer(sample, &buf))) {
            BYTE *data = NULL;
            DWORD maxlen = 0, curlen = 0;
            if (SUCCEEDED(IMFMediaBuffer_Lock(buf, &data, &maxlen, &curlen))) {
                IMFMediaType *cur = NULL;
                UINT32 w = 0, h = 0;
                if (SUCCEEDED(IMFSourceReader_GetCurrentMediaType(
                        reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, &cur))) {
                    UINT64 fs = 0;
                    if (SUCCEEDED(IMFAttributes_GetUINT64((IMFAttributes *)cur,
                                                          &MF_MT_FRAME_SIZE, &fs))) {
                        w = (UINT32)(fs >> 32);
                        h = (UINT32)(fs & 0xFFFFFFFFu);
                    }
                    GUID sub = {0};
                    IMFAttributes_GetGUID((IMFAttributes *)cur, &MF_MT_SUBTYPE, &sub);
                    if (IsEqualGUID(&sub, &MFVideoFormat_NV12)) {
                        g_fmt = PIX_NV12;
                    } else if (IsEqualGUID(&sub, &MFVideoFormat_RGB32) ||
                               IsEqualGUID(&sub, &MFVideoFormat_ARGB32)) {
                        g_fmt = PIX_RGB32;
                    } else {
                        g_fmt = PIX_UNKNOWN;
                    }
                    INT32 st = 0;
                    if (SUCCEEDED(IMFAttributes_GetUINT32((IMFAttributes *)cur,
                                                          &MF_MT_DEFAULT_STRIDE,
                                                          (UINT32 *)&st))) {
                        g_fmt_stride = (int)st;
                    }
                    IMFMediaType_Release(cur);
                }
                if (w == 0 || h == 0) {
                    w = 1280;
                    h = 960;
                }
                EnterCriticalSection(&g_fb.lock);
                if (g_fb.pixels == NULL || g_fb.w != (int)w || g_fb.h != (int)h) {
                    free(g_fb.pixels);
                    g_fb.w = (int)w;
                    g_fb.h = (int)h;
                    g_fb.pixels = malloc((size_t)w * h * 4);
                    g_fb.bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                    g_fb.bmi.bmiHeader.biWidth = (LONG)w;
                    g_fb.bmi.bmiHeader.biHeight = -(LONG)h;
                    g_fb.bmi.bmiHeader.biPlanes = 1;
                    g_fb.bmi.bmiHeader.biBitCount = 32;
                    g_fb.bmi.bmiHeader.biCompression = BI_RGB;
                }
                if (g_fb.pixels != NULL) {
                    size_t need = (size_t)w * h * 4;
                    if (g_fmt == PIX_NV12 && curlen >= (size_t)w * h * 3 / 2) {
                        nv12_to_rgb32(data, curlen, (int)w, (int)h, g_fmt_stride,
                                      g_fb.pixels);
                        g_fb.dirty = 1;
                    } else if (g_fmt == PIX_RGB32 && curlen >= need) {
                        rgb32_to_rgb32(data, (int)w, (int)h, g_fmt_stride, g_fb.pixels);
                        g_fb.dirty = 1;
                    } else if (g_st.frames == 0 && g_st.seq == 0) {
                        logf_("no usable conversion: fmt=%d curlen=%lu need=%zu stride=%d",
                              (int)g_fmt, (unsigned long)curlen, need, g_fmt_stride);
                    }
                }
                LeaveCriticalSection(&g_fb.lock);
                IMFMediaBuffer_Unlock(buf);
            }
            IMFMediaBuffer_Release(buf);
        }
        IMFSample_Release(sample);

        frames_since++;
        DWORD now = GetTickCount();
        if (now - last_report >= 1000) {
            /* measurement pass over the latest frame */
            EnterCriticalSection(&g_fb.lock);
            int w = g_fb.w, h = g_fb.h;
            if (g_fb.pixels != NULL && w > 0 && h > 0) {
                float sx = (float)w / SENSOR_W, sy = (float)h / SENSOR_H;
                unsigned hist[256];
                unsigned total = 0;
                double sum = 0;
                int px = (int)(PANEL_X * sx), py = (int)(PANEL_Y * sy);
                int pw = (int)(PANEL_W * sx), ph = (int)(PANEL_H * sy);
                luma_hist(g_fb.pixels, w * 4, px, py, pw, ph, hist, &total, &sum);
                double p95 = pct_from_hist(hist, total, 0.95);
                int cx = (int)(CARD_X * sx), cy = (int)(CARD_Y * sy);
                int cw = (int)(CARD_W * sx), ch = (int)(CARD_H * sy);
                luma_hist(g_fb.pixels, w * 4, cx, cy, cw, ch, hist, &total, &sum);
                double c95 = pct_from_hist(hist, total, 0.95);
                g_st.panel_p95 = p95;
                g_st.card_p95 = c95;
                g_st.ratio_pct = (c95 > 1.0) ? 100.0 * lin(p95) / lin(c95) : 0.0;
                g_st.fps = (double)frames_since * 1000.0 / (double)(now - last_report);
            }
            g_st.frames += frames_since;
            g_st.seq++;
            LeaveCriticalSection(&g_fb.lock);
            frames_since = 0;
            last_report = now;
            if (g_hwnd) {
                PostMessageA(g_hwnd, WM_APP_STATS, 0, 0);
            }
        }
        if (g_hwnd) {
            PostMessageA(g_hwnd, WM_APP_FRAME, 0, 0);
        }
    }
    IMFSourceReader_Release(reader);
    return 0;
}

/* ---------- window ---------- */

static void paint(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    FillRect(dc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));

    EnterCriticalSection(&g_fb.lock);
    if (g_fb.pixels != NULL) {
        int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
        StretchDIBits(dc, 0, 0, cw, ch, 0, 0, g_fb.w, g_fb.h, g_fb.pixels, &g_fb.bmi,
                      DIB_RGB_COLORS, SRCCOPY);
        g_fb.dirty = 0;

        float sx = (float)cw / SENSOR_W, sy = (float)ch / SENSOR_H;
        HPEN red = CreatePen(PS_SOLID, 3, RGB(255, 40, 40));
        HPEN green = CreatePen(PS_SOLID, 3, RGB(60, 255, 60));
        HGDIOBJ old = SelectObject(dc, red);
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, (int)(PANEL_X * sx), (int)(PANEL_Y * sy),
                  (int)((PANEL_X + PANEL_W) * sx), (int)((PANEL_Y + PANEL_H) * sy));
        SelectObject(dc, green);
        Rectangle(dc, (int)(CARD_X * sx), (int)(CARD_Y * sy),
                  (int)((CARD_X + CARD_W) * sx), (int)((CARD_Y + CARD_H) * sy));
        SelectObject(dc, old);
        DeleteObject(red);
        DeleteObject(green);

        char hud[256];
        snprintf(hud, sizeof(hud),
                 "%.1f fps   panel_white(p95) %3.0f   card_white(p95) %3.0f   "
                 "ratio %4.1f%%   %s",
                 g_st.fps, g_st.panel_p95, g_st.card_p95, g_st.ratio_pct,
                 g_st.ratio_pct < 45.0 ? "SUSPECT: panel not reaching white"
                                       : "plausible");
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(0, 255, 128));
        TextOutA(dc, 10, 10, hud, (int)strlen(hud));
        SetTextColor(dc, RGB(220, 220, 220));
        TextOutA(dc, 10, 30, "red = panel screen must fill this   green = card white bar", 56);
    }
    LeaveCriticalSection(&g_fb.lock);
    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_APP_FRAME:
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_APP_STATS:
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_PAINT:
        paint(hwnd);
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            DestroyWindow(hwnd);
        }
        return 0;
    case WM_DESTROY:
        InterlockedExchange(&g_quit, 1);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(hwnd, msg, wp, lp);
    }
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        snprintf(g_device, sizeof(g_device), "%s", argv[1]);
    }
    InitializeCriticalSection(&g_fb.lock);
    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) {
        fprintf(stderr, "CoInitializeEx failed\n");
        return 1;
    }
    if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) {
        fprintf(stderr, "MFStartup failed\n");
        return 1;
    }

    WNDCLASSA wc = {0};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "CamFeedWnd";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    g_hwnd = CreateWindowExA(WS_EX_TOPMOST, "CamFeedWnd",
                             "DISTILLER rig feed (C11 / Media Foundation)",
                             WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 1000, 800,
                             NULL, NULL, wc.hInstance, NULL);
    if (g_hwnd == NULL) {
        fprintf(stderr, "CreateWindow failed\n");
        return 1;
    }

    HANDLE th = CreateThread(NULL, 0, capture_thread, NULL, 0, NULL);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    InterlockedExchange(&g_quit, 1);
    if (th) {
        WaitForSingleObject(th, 3000);
        CloseHandle(th);
    }
    EnterCriticalSection(&g_fb.lock);
    free(g_fb.pixels);
    LeaveCriticalSection(&g_fb.lock);
    MFShutdown();
    CoUninitialize();
    return 0;
}
