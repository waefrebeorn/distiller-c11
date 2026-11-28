#ifndef MENU_HTTP_INTERNAL_H
#define MENU_HTTP_INTERNAL_H

/* menu_http_internal.h — private to the three menu_http TUs. NOT a public header.
 *
 * File map:
 *   menu_http.c        the listener: socket, bind, accept, detached thread
 *   menu_http_conn.c   one request -> route -> response, then close
 *   menu_http_page.c   the button page the phone loads
 */

#include "menu_http.h"

/* One accepted connection, handed to its own thread. */
typedef struct {
    int fd;
    menu_btn_fn fn;
    void *ud;
} menu_http_conn;

/* Serves the connection and frees `arg`. Thread entry point. */
void *menu_http_conn_main(void *arg);

/* The dashboard page (static, never freed). */
const char *menu_http_page(void);

#endif /* MENU_HTTP_INTERNAL_H */
