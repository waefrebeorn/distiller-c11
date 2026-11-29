#ifndef MENU_LAUNCH_TASK_H
#define MENU_LAUNCH_TASK_H

/* menu_launch_task.h — one app launch at a time, off the request path.
 *
 * A launch is not a fast operation: it hands the panel to a child, waits for the
 * child to exit, takes the panel back and repaints. Measured on TINY_DIFFUSION
 * that is 12.8 s, and until now the HTTP handler did all of it inline, so the
 * dashboard's POST sat there for the whole run.
 *
 * This module owns a single worker thread and the hand-over policy that used to be
 * duplicated in two places (the SAM select key and the dashboard's /app/N): stop
 * the button monitor, release the panel, run, take the panel back, repaint,
 * restart the monitor. Callers submit and answer immediately.
 *
 * Single-flight by design: a second submit while one is running is refused, because
 * two children cannot both own the panel and the second press is almost always a
 * double tap, not a request to run two apps.
 */

#include "menu_state.h"

typedef struct launch_task launch_task;

/* 0 idle, 1 running, 2 the last run failed. */
enum launch_state { LAUNCH_IDLE = 0, LAUNCH_RUNNING = 1, LAUNCH_FAILED = 2 };

launch_task *launch_task_create(menu_state *m, const char *buttons_dev);
void launch_task_destroy(launch_task *t);

/* Queue the currently selected row. 0 = queued, -1 = busy, -2 = nothing to run. */
int launch_task_submit(launch_task *t);

/* For /status and for a shutdown that must not cut a child mid-refresh. */
int launch_task_state(launch_task *t);
const char *launch_task_state_name(launch_task *t);

/* Who to call when the SAM monitor is restarted after the child exits. */
void launch_task_set_key_handler(launch_task *t, void (*fn)(void *, int), void *user);

/* 0 when the worker is idle, -1 on timeout. Used by tests and by shutdown. */
int launch_task_wait(launch_task *t, int timeout_ms);

#endif /* MENU_LAUNCH_TASK_H */
