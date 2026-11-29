/* menu_launch_query.c — asking the worker questions, and queueing one job.
 *
 * Kept apart from the worker loop because these are the only functions other TUs
 * call, and because submit is where single-flight is enforced: a second tap while
 * an app runs is a double tap, not a request for two children on one panel.
 */

#define _POSIX_C_SOURCE 200809L

#include "menu_launch_task_internal.h"

#include <time.h>

#include "port/now.h"

int launch_task_submit(launch_task *t)
{
    if (t == NULL) {
        return -1;
    }
    pthread_mutex_lock(&t->mu);
    int rc = 0;
    if (t->pending || t->state == LAUNCH_RUNNING) {
        rc = -1;
    } else {
        t->pending = 1;
        pthread_cond_signal(&t->cv);
    }
    pthread_mutex_unlock(&t->mu);
    return rc;
}

int launch_task_state(launch_task *t)
{
    if (t == NULL) {
        return LAUNCH_IDLE;
    }
    pthread_mutex_lock(&t->mu);
    const int s = t->state;
    pthread_mutex_unlock(&t->mu);
    return s;
}

const char *launch_task_state_name(launch_task *t)
{
    switch (launch_task_state(t)) {
    case LAUNCH_RUNNING:
        return "running";
    case LAUNCH_FAILED:
        return "failed";
    default:
        return "idle";
    }
}

int launch_task_wait(launch_task *t, int timeout_ms)
{
    if (t == NULL) {
        return 0;
    }
    const long deadline = now_ms() + timeout_ms;
    for (;;) {
        if (launch_task_state(t) != LAUNCH_RUNNING) {
            return 0;
        }
        if (now_ms() >= deadline) {
            return -1;
        }
        struct timespec ts = { .tv_sec = 0, .tv_nsec = 20 * 1000000L };
        nanosleep(&ts, NULL);
    }
}

void launch_task_set_key_handler(launch_task *t, menu_key_fn fn, void *user)
{
    if (t == NULL) {
        return;
    }
    pthread_mutex_lock(&t->mu);
    t->on_key = fn;
    t->user = user;
    pthread_mutex_unlock(&t->mu);
}
