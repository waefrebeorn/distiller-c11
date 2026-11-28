/* camfeed.c — main for the C11 live e-ink rig feed (Win32 + Media Foundation).
 *
 * One process owns the webcam, decodes to BGRX32, and paints a live window with
 * GDI. It is also a measuring instrument: about once a second it reports
 *
 *   panel white  (p95 luma inside the panel target)
 *   card  white  (p95 luma inside the ColorChecker white step bar)
 *   ratio        (linear light, (v/255)^2.2, panel/card) — the "is the screen
 *                 dirty or is the room blue" number
 *
 * Overlay: RED = where the 240x416 panel's active screen belongs,
 *          GREEN = where the card's white step bar belongs.
 *
 * This file is only orchestration: bring-up order, thread start, message pump,
 * teardown. Capture lives in camfeed_capture.c, pixels and measurement in
 * camfeed_pix.c, drawing in camfeed_view.c.
 *
 * Build (mingw-w64, UCRT, static):
 *   gcc -std=c11 -O2 -Wall -Wextra tools/camfeed.c tools/camfeed_capture.c
 *       tools/camfeed_pix.c tools/camfeed_view.c -o build-native/camfeed.exe
 *       -lmfplat -lmfreadwrite -lmfuuid -lmf -lole32 -luuid -lgdi32
 *       -luser32 -lshlwapi -static
 *
 * Usage: camfeed.exe [device-substring]
 */

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "camfeed_rig.h"

#include <mfapi.h>

#include <stdio.h>
#include <stdlib.h>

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
    if (camfeed_create_window(GetModuleHandleA(NULL)) != 0) {
        fprintf(stderr, "CreateWindow failed\n");
        MFShutdown();
        CoUninitialize();
        return 1;
    }

    HANDLE th = CreateThread(NULL, 0, camfeed_capture_thread, NULL, 0, NULL);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    InterlockedExchange(&g_quit, 1);
    if (th != NULL) {
        WaitForSingleObject(th, 3000);
        CloseHandle(th);
    }
    EnterCriticalSection(&g_fb.lock);
    free(g_fb.pixels);
    g_fb.pixels = NULL;
    LeaveCriticalSection(&g_fb.lock);
    MFShutdown();
    CoUninitialize();
    return 0;
}
