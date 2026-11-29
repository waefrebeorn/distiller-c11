/* test_route_names.c — the button names v1's phone remote sends.
 *
 * The list is not invented: it is transcribed from v1's input_bridge.py `_handle`,
 * which is what a phone browser on this LAN has actually been sending. The C menu
 * answered 400 to "ok" and to "shutdown" for a while because nobody wrote the list
 * down in one place, which is why this test exists rather than a comment.
 */

#include <stdio.h>

#include "menu_route_names.h"

#include "test_harness.h"

int main(void)
{
    /* v1: if "up" in payload -> UP_STATE, if "down" -> DOWN_STATE */
    CHECK_INT(menu_route_kind_of("up"), MENU_ROUTE_UP, "up");
    CHECK_INT(menu_route_kind_of("down"), MENU_ROUTE_DOWN, "down");

    /* v1: if "select" or "ok" or "enter" -> SELECT_STATE */
    CHECK_INT(menu_route_kind_of("select"), MENU_ROUTE_SELECT, "select");
    CHECK_INT(menu_route_kind_of("ok"), MENU_ROUTE_SELECT, "ok is select");
    CHECK_INT(menu_route_kind_of("enter"), MENU_ROUTE_SELECT, "enter is select");

    /* v1: if "back" -> the UP+SELECT gesture (inert at menu level, but accepted) */
    CHECK_INT(menu_route_kind_of("back"), MENU_ROUTE_BACK, "back");

    /* v1: if "shutdown" -> process_button_state(8) */
    CHECK_INT(menu_route_kind_of("shutdown"), MENU_ROUTE_SHUTDOWN, "shutdown");

    /* tap-to-launch rows */
    CHECK_INT(menu_route_kind_of("app0"), MENU_ROUTE_APP, "app0");
    CHECK_INT(menu_route_kind_of("app12"), MENU_ROUTE_APP, "app12");

    /* refusals: v1 matched substrings, so "startup" pressed UP. Exact names are
     * strictly better and nothing v1's page sends is lost. */
    CHECK_INT(menu_route_kind_of("startup"), MENU_ROUTE_NONE, "startup is not up");
    CHECK_INT(menu_route_kind_of("dropdown"), MENU_ROUTE_NONE,
              "dropdown is not down");
    CHECK_INT(menu_route_kind_of("apple"), MENU_ROUTE_NONE, "apple is not app");
    CHECK_INT(menu_route_kind_of(""), MENU_ROUTE_NONE, "empty name");
    CHECK_INT(menu_route_kind_of(NULL), MENU_ROUTE_NONE, "null name");
    CHECK_INT(menu_route_kind_of("UP"), MENU_ROUTE_NONE, "names are lowercase");

    return TEST_END("test_route_names");
}
