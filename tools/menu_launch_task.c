/* menu_launch_task.c — the launch worker and the hand-over it performs.
 *
 * One persistent thread, one job slot. The hand-over policy lives here once: stop
 * the SAM monitor, run the child (which itself releases and retakes the panel),
 * restart the monitor. Both callers — the dashboard's /app/N and the SAM select
 * key — submit and then answer, instead of doing this inline.
 *
 * The worker holds no lock while the child runs, so presses keep landing in the
 * state machine during a 12-second app; only the panel itself is unavailable, and
 * the dirty flag already knows to wait for that.
 */

#define _POSIX_C_SOURCE 200809L

#include "menu_launch_task_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void run_job(launch_task *t)
{
    /* v1 stops SAM monitoring before hand-off: the child opens the same UART, and
     * two readers split the byte stream. */
    const int buttons = (t->buttons_dev[0] != '\0' && t->on_key != NULL);
    if (buttons) {
        menu_buttons_stop();
    }
    const int rc = menu_launch_selected(t->m);
    if (buttons) {
        (void)menu_buttons_start(t->buttons_dev, 9600, t->on_key, t->user);
    }
    pthread_mutex_lock(&t->mu);
    t->state = (rc >= 0) ? LAUNCH_IDLE : LAUNCH_FAILED;
    pthread_mutex_unlock(&t->mu);
    fprintf(stderr, "launch %s -> %d\n", menu_label(t->m, menu_selected(t->m)), rc);
}

static void *worker(void *ud)
{
    launch_task *t = (launch_task *)ud;
    pthread_mutex_lock(&t->mu);
    for (;;) {
        while (!t->pending && !t->quit) {
            pthread_cond_wait(&t->cv, &t->mu);
        }
        if (t->quit) {
            break;
        }
        t->pending = 0;
        t->state = LAUNCH_RUNNING;
        pthread_mutex_unlock(&t->mu);
        run_job(t);
        pthread_mutex_lock(&t->mu);
    }
    pthread_mutex_unlock(&t->mu);
    return NULL;
}

launch_task *launch_task_create(menu_state *m, const char *buttons_dev)
{
    if (m == NULL) {
        return NULL;
    }
    launch_task *t = calloc(1, sizeof(*t));
    if (t == NULL) {
        return NULL;
    }
    t->m = m;
    if (buttons_dev != NULL) {
        snprintf(t->buttons_dev, sizeof(t->buttons_dev), "%s", buttons_dev);
    }
    pthread_mutex_init(&t->mu, NULL);
    pthread_cond_init(&t->cv, NULL);
    if (pthread_create(&t->th, NULL, worker, t) != 0) {
        pthread_mutex_destroy(&t->mu);
        pthread_cond_destroy(&t->cv);
        free(t);
        return NULL;
    }
    return t;
}

void launch_task_destroy(launch_task *t)
{
    if (t == NULL) {
        return;
    }
    pthread_mutex_lock(&t->mu);
    t->quit = 1;
    pthread_cond_signal(&t->cv);
    pthread_mutex_unlock(&t->mu);
    pthread_join(t->th, NULL);
    pthread_mutex_destroy(&t->mu);
    pthread_cond_destroy(&t->cv);
    free(t);
}
