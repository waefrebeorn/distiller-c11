/* menu_http_parse.c — the route grammar, as pure functions.
 *
 * Three routes exist: "/status" (the daemon's own state), "/btn/<name>" (a
 * physical-button equivalent) and "/app/<index>" (tap-to-launch on the
 * dashboard). Everything else is the page. Nothing here allocates, and nothing
 * here talks to a socket, so the whole grammar is exercised by test_http_parse.
 */

#include "menu_http_parse.h"

#include <string.h>

#define ROUTE_APP "/app/"
#define ROUTE_BTN "/btn/"
#define APP_INDEX_MAX 6 /* app0 .. app999999: more than any registry will hold */

char *menu_http_request_path(char *head)
{
    if (head == NULL) {
        return NULL;
    }
    char *sp1 = strchr(head, ' ');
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

int menu_http_app_index(const char *path, unsigned *index)
{
    if (path == NULL || index == NULL) {
        return -1;
    }
    const size_t prefix = sizeof(ROUTE_APP) - 1;
    if (strncmp(path, ROUTE_APP, prefix) != 0) {
        return -1;
    }
    const char *num = path + prefix;
    size_t n = 0;
    unsigned value = 0;
    while (num[n] >= '0' && num[n] <= '9' && n < APP_INDEX_MAX) {
        value = value * 10u + (unsigned)(num[n] - '0');
        n++;
    }
    if (n == 0) {
        return -1; /* "/app/" with no number */
    }
    /* "/app/12abc" is malformed, not app 12: a route either matches or it does
     * not, and guessing is how a wrong app gets launched. */
    if (num[n] != '\0' && num[n] != '?' && num[n] != '/') {
        return -1;
    }
    *index = value;
    return 0;
}

size_t menu_http_button_name(const char *path, char *out, size_t cap)
{
    if (path == NULL || out == NULL || cap == 0) {
        return 0;
    }
    const size_t prefix = sizeof(ROUTE_BTN) - 1;
    if (strncmp(path, ROUTE_BTN, prefix) != 0) {
        out[0] = '\0';
        return 0;
    }
    const char *btn = path + prefix;
    size_t n = 0;
    while (btn[n] != '\0' && btn[n] != '?' && btn[n] != '/' && n < cap - 1) {
        out[n] = btn[n];
        n++;
    }
    out[n] = '\0';
    return n;
}
