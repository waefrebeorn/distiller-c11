#ifndef MENU_HTTP_H
#define MENU_HTTP_H

/* menu_http.h — the dashboard's wire contract, same shape the v1 exposes.
 *
 *   GET  /                 button page (the thing you actually use)
 *   GET  /status           JSON, produced by the handler (btn == NULL)
 *   GET  /btn/<name>       act, then answer "ok"
 *   POST /btn/<name>       same
 *
 * One handler covers both actions and status so the server keeps no state of
 * its own: `btn == NULL` means "write your status JSON into out", otherwise the
 * named button was pressed. Return 0 for accepted, non-zero for rejected (400).
 *
 * Serving is threaded: a 600 ms panel drive must not block a page load.
 */

#include <stddef.h>

typedef struct {
    const char *btn; /* NULL = status request */
    char *out;       /* status buffer (ignored for buttons) */
    size_t cap;      /* status buffer size */
} menu_req;

typedef int (*menu_btn_fn)(void *ud, menu_req *r);

/* Blocks for the life of the process. Returns -1 if the port cannot bind. */
int menu_http_serve(int port, menu_btn_fn fn, void *ud);

#endif /* MENU_HTTP_H */
