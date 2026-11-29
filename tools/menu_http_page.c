/* menu_http_page.c — the dashboard page.
 *
 * Renders the device's own menu: it polls /status for the label list, draws one
 * row per app with the current selection highlighted, and a tap posts
 * /app/<index> (select + launch) or /btn/<name> for plain movement. No assets,
 * no framework, one file.
 *
 * The panel is the source of truth: the page never assumes what the device is
 * showing, it asks.
 */

#include "menu_http_internal.h"

static const char PAGE[] =
    "<!doctype html><html><head><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'>"
    "<title>Distiller</title><style>"
    "body{background:#111;color:#eee;font-family:system-ui,sans-serif;margin:0;"
    "padding:14px;display:flex;flex-direction:column;gap:10px;min-height:100vh}"
    "h1{font-size:1rem;font-weight:600;letter-spacing:.12em;margin:0 0 4px;"
    "opacity:.65}"
    ".row{display:flex;align-items:center;justify-content:space-between;"
    "padding:18px 16px;border-radius:14px;background:#202020;font-size:1.05rem;"
    "letter-spacing:.06em;border:0;color:#eee;text-align:left;width:100%}"
    ".row.sel{background:#eee;color:#111;font-weight:700}"
    ".nav{display:flex;gap:10px;margin-top:6px}"
    ".nav button{flex:1;padding:20px 0;font-size:1.5rem;border:0;border-radius:14px;"
    "background:#2a2a2a;color:#fff}"
    ".nav button:active{background:#4a4a4a}"
    ".stat{font-size:.75rem;opacity:.55;margin-top:8px}"
    "</style></head><body>"
    "<h1>DISTILLER</h1><div id=list></div>"
    "<div class=nav>"
    "<button onclick=\"p('up')\">&#9650;</button>"
    "<button onclick=\"p('select')\">LAUNCH</button>"
    "<button onclick=\"p('down')\">&#9660;</button>"
    "</div>"
    "<div class=stat id=stat></div>"
    "<script>"
    "function p(n){fetch('/btn/'+n,{method:'POST'}).then(load)}"
    "function tap(i){fetch('/app/'+i,{method:'POST'}).then(load)}"
    "function load(){fetch('/status').then(r=>r.json()).then(s=>{"
    "var h='';"
    "for(var i=0;i<s.labels.length;i++){"
    "h+='<button class=\"row'+(i==s.selected?' sel':'')+'\" onclick=\"tap('+i+')\">'+"
    "s.labels[i]+'</button>';}"
    "document.getElementById('list').innerHTML=h;"
    "document.getElementById('stat').textContent="
    "s.selected+'/'+s.count+' selected'+(s.launch=='running'?' - launching...':"
    "(s.launch=='failed'?' - last launch failed':''));"
    "document.title='Distiller '+s.labels[s.selected];});}"
    "load();setInterval(load,2000);"
    "</script></body></html>";

const char *menu_http_page(void)
{
    return PAGE;
}
