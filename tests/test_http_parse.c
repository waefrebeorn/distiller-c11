/* test_http_parse.c — the dashboard's route grammar, without a socket.
 *
 * The routes are addressed by position ("/app/" is five bytes then digits), so
 * the failure mode is silent: an off-by-one launches the wrong app or 400s a
 * request the browser really sends. These are the shapes a phone actually sends,
 * plus the malformed ones that must be refused rather than guessed at.
 */

#include <stdio.h>
#include <string.h>

#include "menu_http_parse.h"

static int failures;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            printf("FAIL: %s\n", msg);                                         \
            failures++;                                                        \
        }                                                                      \
    } while (0)

/* The path is extracted in place, so each case needs its own buffer. */
static char *path_of(const char *head)
{
    static char buf[256];
    snprintf(buf, sizeof(buf), "%s", head);
    return menu_http_request_path(buf);
}

int main(void)
{
    /* request line -> path */
    CHECK(strcmp(path_of("GET /btn/up HTTP/1.1\r\nHost: x\r\n\r\n"), "/btn/up") == 0,
          "GET path");
    CHECK(strcmp(path_of("POST /app/3 HTTP/1.0\r\n\r\n"), "/app/3") == 0, "POST path");
    CHECK(strcmp(path_of("GET /status HTTP/1.1\r\n\r\n"), "/status") == 0, "status path");
    CHECK(strcmp(path_of("GET / HTTP/1.1\r\n\r\n"), "/") == 0, "root path");
    CHECK(menu_http_request_path(NULL) == NULL, "null head");
    CHECK(path_of("nonsense\r\n\r\n") == NULL, "no request line -> null");

    /* /app/<n> */
    {
        unsigned idx = 999;
        CHECK(menu_http_app_index("/app/0", &idx) == 0 && idx == 0, "app 0");
        CHECK(menu_http_app_index("/app/3", &idx) == 0 && idx == 3, "app 3");
        CHECK(menu_http_app_index("/app/12", &idx) == 0 && idx == 12, "app 12");
        CHECK(menu_http_app_index("/app/12?x=1", &idx) == 0 && idx == 12,
              "app with query");
        CHECK(menu_http_app_index("/app/12/", &idx) == 0 && idx == 12,
              "app with trailing slash");
        CHECK(menu_http_app_index("/app/", &idx) == -1, "app with no number");
        CHECK(menu_http_app_index("/app/abc", &idx) == -1, "app with letters");
        CHECK(menu_http_app_index("/app/12abc", &idx) == -1, "app number then letters");
        CHECK(menu_http_app_index("/btn/up", &idx) == -1, "button is not an app");
        CHECK(menu_http_app_index("/app/1234567", &idx) == -1, "app number too long");
        CHECK(menu_http_app_index(NULL, &idx) == -1, "app null path");
        CHECK(menu_http_app_index("/app/1", NULL) == -1, "app null out");
    }

    /* /btn/<name> */
    {
        char name[32];
        CHECK(menu_http_button_name("/btn/up", name, sizeof(name)) == 2 &&
                  strcmp(name, "up") == 0, "btn up");
        CHECK(menu_http_button_name("/btn/select", name, sizeof(name)) == 6 &&
                  strcmp(name, "select") == 0, "btn select");
        CHECK(menu_http_button_name("/btn/down?v=1", name, sizeof(name)) == 4 &&
                  strcmp(name, "down") == 0, "btn with query");
        CHECK(menu_http_button_name("/btn/up/extra", name, sizeof(name)) == 2 &&
                  strcmp(name, "up") == 0, "btn stops at slash");
        CHECK(menu_http_button_name("/btn/", name, sizeof(name)) == 0 &&
                  name[0] == '\0', "btn with no name");
        CHECK(menu_http_button_name("/status", name, sizeof(name)) == 0 &&
                  name[0] == '\0', "status is not a button");
        CHECK(menu_http_button_name("/btn/up", name, 3) == 2 && strcmp(name, "up") == 0,
              "btn respects a small buffer");
        CHECK(menu_http_button_name("/btn/abcdefgh", name, 4) == 3 &&
                  strcmp(name, "abc") == 0, "btn truncates instead of overflowing");
    }

    if (failures == 0) {
        printf("test_http_parse: ALL PASS\n");
        return 0;
    }
    printf("test_http_parse: %d FAILURES\n", failures);
    return 1;
}
