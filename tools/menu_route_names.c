/* menu_route_names.c — the name table, and nothing else.
 *
 * v1's input_bridge.py is the reference (`_handle`): "up", "down",
 * "select" | "ok" | "enter", "back", "shutdown". v1 also matched substrings
 * ("up" in payload), which meant a name like "startup" pressed UP; exact names
 * are strictly better and every name v1's page actually sends still works.
 */

#include "menu_route_names.h"

#include <string.h>

menu_route_kind menu_route_kind_of(const char *btn)
{
    if (btn == NULL || btn[0] == '\0') {
        return MENU_ROUTE_NONE;
    }
    if (strcmp(btn, "up") == 0) {
        return MENU_ROUTE_UP;
    }
    if (strcmp(btn, "down") == 0) {
        return MENU_ROUTE_DOWN;
    }
    /* one gesture, three spellings: v1's page sends "select", its own keyboard
     * binding sends "enter", and a borderless button sends "ok". */
    if (strcmp(btn, "select") == 0 || strcmp(btn, "ok") == 0 ||
        strcmp(btn, "enter") == 0) {
        return MENU_ROUTE_SELECT;
    }
    if (strcmp(btn, "back") == 0) {
        return MENU_ROUTE_BACK;
    }
    if (strcmp(btn, "shutdown") == 0) {
        return MENU_ROUTE_SHUTDOWN;
    }
    if (strncmp(btn, "app", 3) == 0 && btn[3] >= '0' && btn[3] <= '9') {
        return MENU_ROUTE_APP;
    }
    return MENU_ROUTE_NONE;
}
