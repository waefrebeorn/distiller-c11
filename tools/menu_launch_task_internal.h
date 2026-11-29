#ifndef MENU_LAUNCH_TASK_INTERNAL_H
#define MENU_LAUNCH_TASK_INTERNAL_H

/* menu_launch_task_internal.h — the worker's state, shared by its two TUs.
 *
 *   menu_launch_task.c    lifecycle: create, destroy, the worker loop, the hand-over
 *   menu_launch_query.c   submit and the questions /status asks about it
 *
 * Split because the hand-over sequence and the queue mechanics change for
 * different reasons; a 186-line file mixing both crossed the budget.
 */

#include <pthread.h>

#include "menu_buttons.h"
#include "menu_launch_task.h"
#include "menu_state.h"

struct launch_task {
    menu_state *m;
    char buttons_dev[64];
    menu_key_fn on_key;
    void *user;
    pthread_t th;
    pthread_mutex_t mu;
    pthread_cond_t cv;
    int pending; /* a job is queued */
    int quit;
    int state; /* enum launch_state */
};

#endif /* MENU_LAUNCH_TASK_INTERNAL_H */
