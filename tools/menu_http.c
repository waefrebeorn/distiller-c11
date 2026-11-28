/* menu_http.c — the dashboard server: accept, parse one request, answer.
 *
 * Deliberately minimal HTTP/1.0: read the request line and headers, route on the
 * path, write a response with Connection: close, drop the socket. No keep-alive,
 * no chunking, no external dependency — the client is a phone browser on the
 * same LAN and the payloads are tiny.
 *
 * Thread per connection, so a button press that spends 600 ms in the panel does
 * not stop the page from loading or a second press from queueing.
 */

#define _POSIX_C_SOURCE 200809L

#include "menu_http.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define REQ_MAX 4096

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

typedef struct {
    int fd;
    menu_btn_fn fn;
    void *ud;
} conn_ctx;

static void send_all(int fd, const char *buf, size_t len)
{
    size_t off = 0;
    while (off < len) {
        ssize_t n = send(fd, buf + off, len - off, MSG_NOSIGNAL);
        if (n <= 0) {
            return;
        }
        off += (size_t)n;
    }
}

static void respond(int fd, int code, const char *ctype, const char *body)
{
    char head[256];
    const size_t blen = strlen(body);
    int n = snprintf(head, sizeof(head),
                     "HTTP/1.0 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
                     "Access-Control-Allow-Origin: *\r\n"
                     "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
                     "Cache-Control: no-store\r\nConnection: close\r\n\r\n",
                     code, code == 200 ? "OK" : "Bad Request", ctype, blen);
    if (n > 0) {
        send_all(fd, head, (size_t)n);
    }
    send_all(fd, body, blen);
}

/* Read the request head; returns the path (mutable, inside buf). */
static char *read_request(int fd, char *buf, size_t cap)
{
    size_t used = 0;
    while (used < cap - 1) {
        ssize_t n = recv(fd, buf + used, cap - 1 - used, 0);
        if (n <= 0) {
            break;
        }
        used += (size_t)n;
        buf[used] = '\0';
        if (strstr(buf, "\r\n\r\n") != NULL || strstr(buf, "\n\n") != NULL) {
            break;
        }
    }
    buf[cap - 1] = '\0';
    char *sp1 = strchr(buf, ' ');
    if (sp1 == NULL) {
        return NULL;
    }
    char *path = sp1 + 1;
    char *sp2 = strchr(path, ' ');
    if (sp2 != NULL) {
        *sp2 = '\0';
    }
    return path;
}

static void *conn_main(void *arg)
{
    conn_ctx *c = (conn_ctx *)arg;
    char buf[REQ_MAX];
    char *path = read_request(c->fd, buf, sizeof(buf));
    if (path == NULL) {
        respond(c->fd, 400, "text/plain", "bad request");
        goto done;
    }
    menu_req req = {NULL, NULL, 0};
    if (strncmp(path, "/btn/", 5) == 0) {
        const char *btn = path + 5;
        char name[32];
        size_t n = 0;
        while (btn[n] != '\0' && btn[n] != '?' && btn[n] != '/' && n < sizeof(name) - 1) {
            name[n] = btn[n];
            n++;
        }
        name[n] = '\0';
        req.btn = name;
        if (n == 0) {
            respond(c->fd, 400, "text/plain", "no button");
        } else if (c->fn(c->ud, &req) == 0) {
            respond(c->fd, 200, "text/plain", "ok");
        } else {
            respond(c->fd, 400, "text/plain", "rejected");
        }
    } else if (strncmp(path, "/status", 7) == 0) {
        char body[512];
        body[0] = 0;
        req.out = body;
        req.cap = sizeof(body);
        if (c->fn(c->ud, &req) == 0) {
            respond(c->fd, 200, "application/json", body);
        } else {
            respond(c->fd, 400, "application/json", "{\"ok\":false}");
        }
    } else {
        respond(c->fd, 200, "text/html; charset=utf-8", PAGE);
    }
done:
    close(c->fd);
    free(c);
    return NULL;
}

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
        conn_ctx *c = malloc(sizeof(*c));
        if (c == NULL) {
            close(fd);
            continue;
        }
        c->fd = fd;
        c->fn = fn;
        c->ud = ud;
        pthread_t th;
        if (pthread_create(&th, NULL, conn_main, c) != 0) {
            close(fd);
            free(c);
            continue;
        }
        pthread_detach(th);
    }
}
