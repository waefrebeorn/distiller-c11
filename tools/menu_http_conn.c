/* menu_http_conn.c — one connection: read the head, route, answer, close.
 *
 * Deliberately minimal HTTP/1.0: no keep-alive, no chunking, no dependency. The
 * client is a phone browser on the same LAN and the payloads are tiny.
 *
 * This file is now only the socket half plus the three handlers: the request
 * grammar (which path, which app index, which button name) lives in
 * menu_http_parse.c where it can be tested without a socket, and the page lives
 * in menu_http_page.c.
 *
 * The handler owns the truth, so this file keeps no state: /btn/<name> calls it
 * with the name, /status calls it with btn == NULL and a buffer to fill.
 */

#define _POSIX_C_SOURCE 200809L

#include "menu_http_internal.h"
#include "menu_http_parse.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define REQ_MAX 4096
#define NAME_MAX 32

static void send_all(int fd, const char *buf, size_t len)
{
    size_t off = 0;
    while (off < len) {
        const ssize_t n = send(fd, buf + off, len - off, MSG_NOSIGNAL);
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
    const int n = snprintf(head, sizeof(head),
                           "HTTP/1.0 %d %s\r\nContent-Type: %s\r\n"
                           "Content-Length: %zu\r\n"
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
        const ssize_t n = recv(fd, buf + used, cap - 1 - used, 0);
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
    return menu_http_request_path(buf);
}

static void handle_app(menu_http_conn *c, const char *path)
{
    unsigned index = 0;
    if (menu_http_app_index(path, &index) != 0) {
        respond(c->fd, 400, "text/plain", "no app index");
        return;
    }
    char name[NAME_MAX];
    snprintf(name, sizeof(name), "app%u", index);
    menu_req req = { .btn = name, .out = NULL, .cap = 0 };
    if (c->fn(c->ud, &req) == 0) {
        respond(c->fd, 200, "text/plain", "ok");
    } else {
        respond(c->fd, 400, "text/plain", "rejected");
    }
}

static void handle_button(menu_http_conn *c, const char *path)
{
    char name[NAME_MAX];
    const size_t n = menu_http_button_name(path, name, sizeof(name));
    menu_req req = { .btn = name, .out = NULL, .cap = 0 };
    if (n == 0) {
        respond(c->fd, 400, "text/plain", "no button");
    } else if (c->fn(c->ud, &req) == 0) {
        respond(c->fd, 200, "text/plain", "ok");
    } else {
        respond(c->fd, 400, "text/plain", "rejected");
    }
}

static void handle_status(menu_http_conn *c)
{
    char body[512];
    body[0] = 0;
    menu_req req = { .btn = NULL, .out = body, .cap = sizeof(body) };
    if (c->fn(c->ud, &req) == 0) {
        respond(c->fd, 200, "application/json", body);
    } else {
        respond(c->fd, 400, "application/json", "{\"ok\":false}");
    }
}

void *menu_http_conn_main(void *arg)
{
    menu_http_conn *c = (menu_http_conn *)arg;
    char buf[REQ_MAX];
    char *path = read_request(c->fd, buf, sizeof(buf));
    if (path == NULL) {
        respond(c->fd, 400, "text/plain", "bad request");
    } else if (strncmp(path, "/btn/", 5) == 0) {
        handle_button(c, path);
    } else if (strncmp(path, "/app/", 5) == 0) {
        handle_app(c, path);
    } else if (strncmp(path, "/status", 7) == 0) {
        handle_status(c);
    } else {
        respond(c->fd, 200, "text/html; charset=utf-8", menu_http_page());
    }
    close(c->fd);
    free(c);
    return NULL;
}
