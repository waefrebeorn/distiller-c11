#ifndef MENU_ROUTES_H
#define MENU_ROUTES_H

/* menu_routes.h - the button vocabulary, shared by the dashboard and the SAM path.
 *
 * Both inputs call into the same handler, so "what does SELECT do" has exactly
 * one answer. The routes own whether the hardware buttons are currently being
 * monitored, because a launch has to stop that first.
 */

#include "menu_http.h"

/* Remember which SAM device to restart after an app exits (NULL = none). */
struct launch_task;
/* The launch worker both launch paths submit to (and whose state /status reports). */
void menu_routes_set_launch(struct launch_task *t);

void menu_routes_set_buttons(const char *dev);
void menu_routes_set_buttons_state(int on);

/* HTTP handler: btn == NULL means "write status JSON". 0 = accepted. */
int menu_routes_handle(void *ud, menu_req *r);

/* SAM callback: one key bit per press. */
void menu_routes_on_key(void *ud, int key);

#endif /* MENU_ROUTES_H */
