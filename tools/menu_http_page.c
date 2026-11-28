/* menu_http_page.c — the dashboard page.
 *
 * One self-contained document: three buttons, no assets, no framework. It posts
 * to /btn/<name> and polls /status only to keep the tab title in sync, so a
 * phone on the same LAN shows the current selection.
 */

#include "menu_http_internal.h"

static const char PAGE[] =
    "<!doctype html><html><head><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'>"
    "<title>Distiller</title><style>"
    "body{background:#111;color:#eee;font-family:system-ui,sans-serif;margin:0;"
    "display:flex;flex-direction:column;height:100vh;justify-content:center;"
    "align-items:center;gap:14px}"
    "button{font-size:2rem;padding:26px 0;width:70vw;max-width:420px;border:0;"
    "border-radius:16px;background:#2a2a2a;color:#fff}"
    "button:active{background:#4a4a4a}"
    "a{color:#6cf;font-size:.8rem}"
    "</style></head><body>"
    "<button onclick=\"p('up')\">&#9650;</button>"
    "<button onclick=\"p('select')\">SELECT</button>"
    "<button onclick=\"p('down')\">&#9660;</button>"
    "<script>function p(n){fetch('/btn/'+n,{method:'POST'})}"
    "setInterval(()=>fetch('/status').then(r=>r.json()).then(s=>{"
    "document.title='Distiller '+s.selected+'/'+s.count}),2000)</script>"
    "<a href='/status'>status</a></body></html>";

const char *menu_http_page(void)
{
    return PAGE;
}
