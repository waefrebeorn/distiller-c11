/* camfeed_view.c — the GDI window: live frame, framing targets, stats HUD.
 *
 * Draws in two layers so "what you see" is also "what I measure":
 *   the newest frame, scaled to the client rect
 *   the RED panel target and GREEN card target, from the same rig_rect values
 *     camfeed_pix.c measures with
 *   a HUD line with fps, both p95s and the panel/card ratio
 */

#include "camfeed_rig.h"

#include <stdio.h>
#include <string.h>

#define WM_APP_FRAME (WM_APP + 1)
#define WM_APP_STATS (WM_APP + 2)

static void draw_rect(HDC dc, HPEN pen, const rig_rect *r, float sx, float sy)
{
    HGDIOBJ old = SelectObject(dc, pen);
    Rectangle(dc, (int)(r->x * sx), (int)(r->y * sy), (int)((r->x + r->w) * sx),
              (int)((r->y + r->h) * sy));
    SelectObject(dc, old);
}

static void paint(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    FillRect(dc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));

    EnterCriticalSection(&g_fb.lock);
    if (g_fb.pixels != NULL) {
        const int cw = rc.right - rc.left;
        const int ch = rc.bottom - rc.top;
        StretchDIBits(dc, 0, 0, cw, ch, 0, 0, g_fb.w, g_fb.h, g_fb.pixels, &g_fb.bmi,
                      DIB_RGB_COLORS, SRCCOPY);
        g_fb.dirty = 0;

        const float sx = (float)cw / SENSOR_W;
        const float sy = (float)ch / SENSOR_H;
        HPEN red = CreatePen(PS_SOLID, 3, RGB(255, 40, 40));
        HPEN green = CreatePen(PS_SOLID, 3, RGB(60, 255, 60));
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        const rig_rect panel = RIG_PANEL;
        const rig_rect card = RIG_CARD;
        draw_rect(dc, red, &panel, sx, sy);
        draw_rect(dc, green, &card, sx, sy);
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
        const char *key = "red = panel screen must fill this   green = card white bar";
        TextOutA(dc, 10, 30, key, (int)strlen(key));
    }
    LeaveCriticalSection(&g_fb.lock);
    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_APP_FRAME:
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

int camfeed_create_window(HINSTANCE inst)
{
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.lpszClassName = "CamFeedWnd";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    g_hwnd = CreateWindowExA(WS_EX_TOPMOST, "CamFeedWnd",
                             "DISTILLER rig feed (C11 / Media Foundation)",
                             WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 1000, 800, NULL,
                             NULL, inst, NULL);
    return g_hwnd != NULL ? 0 : -1;
}
