#ifndef MENU_ROUTE_NAMES_H
#define MENU_ROUTE_NAMES_H

/* menu_route_names.h — what a button *name* means, as a pure mapping.
 *
 * The names are not ours alone: v1's phone remote (input_bridge.py) sends them, and
 * it accepted more than one spelling for the same gesture — "select"/"ok"/"enter",
 * plus "shutdown", which injects the same code as the hardware power key. A C menu
 * that only accepted "select" answered 400 to v1's own buttons, so the mapping is
 * pulled out here where it can be checked against v1's list without a socket, a
 * panel or a thread.
 */

typedef enum {
    MENU_ROUTE_NONE = 0,
    MENU_ROUTE_UP,
    MENU_ROUTE_DOWN,
    MENU_ROUTE_SELECT,
    MENU_ROUTE_BACK,      /* accepted; at menu level it has nothing to go back to */
    MENU_ROUTE_SHUTDOWN,  /* v1's key 8: leave the panel in a clean state */
    MENU_ROUTE_APP        /* "app<N>", handled by the caller because it carries N */
} menu_route_kind;

/* Never NULL, never a guess: an unknown name is MENU_ROUTE_NONE. */
menu_route_kind menu_route_kind_of(const char *btn);

#endif /* MENU_ROUTE_NAMES_H */
