/* menu_http.c — the listener: socket, bind, accept, one detached thread each.
 *
 * Thread per connection, so a button press that spends 600 ms driving the panel
 * does not stop the page from loading or a second press from queueing.
 *
 * Request handling lives in menu_http_conn.c, the page in menu_http_page.c.
 */

#define _POSIX_C_SOURCE 200809L

#include "menu_http_internal.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int menu_http_serve(int port, menu_btn_fn fn, void *ud)
{
    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) {
        return -1;
    }
    int one = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    sa.sin_port = htons((uint16_t)port);
    if (bind(lfd, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        close(lfd);
        return -1;
    }
    if (listen(lfd, 8) < 0) {
        close(lfd);
        return -1;
    }
    for (;;) {
        int fd = accept(lfd, NULL, NULL);
        if (fd < 0) {
            continue;
        }
        menu_http_conn *c = malloc(sizeof(*c));
        if (c == NULL) {
            close(fd);
            continue;
        }
        c->fd = fd;
        c->fn = fn;
        c->ud = ud;
        pthread_t th;
        if (pthread_create(&th, NULL, menu_http_conn_main, c) != 0) {
            close(fd);
            free(c);
            continue;
        }
        pthread_detach(th);
    }
}
