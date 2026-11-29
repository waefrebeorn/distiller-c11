/* menu_daemon.c — C11 menu + dashboard daemon (no Python).
 *
 * Owns the panel, renders with the shared C11 renderer, and serves the same
 * /btn/<name> routes the v1 dashboard uses, so a phone remote keeps working
 * unchanged. Two threads: the HTTP server (one thread per connection) and this
 * one, which runs the idle policy — when the screen has been untouched for a
 * while, it re-draws the current frame on the 4G waveform so contrast comes
 * back without flashing the content away.
 *
 * usage: menu_daemon [--port 8001] [--idle-quality 8000] [--labels a,b,c]
 *                    [--registry /home/distiller/cohesive-update/apps.json]
 *                    [--buttons /dev/ttyAMA3]
 *
 * With --registry the menu IS the shared apps.json (only apps that have a local
 * script, i.e. the ones this panel can actually launch), so the device menu and
 * the web UI cannot drift apart. That decision lives in menu_config.c; this
 * file only starts threads and owns the panel.
 */
#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

#include "menu_buttons.h"
#include "menu_config.h"
#include "menu_http.h"
#include "menu_launch_task.h"
#include "menu_routes.h"
#include "menu_state.h"
#include "port/now.h"

static volatile sig_atomic_t g_stop;

static void on_signal(int sig)
{
    (void)sig;
    g_stop = 1;
}

typedef struct {
    int port;
    menu_state *m;
} serve_args;

static void *serve_thread(void *arg)
{
    serve_args *a = (serve_args *)arg;
    menu_http_serve(a->port, menu_routes_handle, a->m);
    return NULL;
}

/* Idle policy: refresh vitals, and press the 4G quality redraw once per quiet
 * period. Runs on the main thread while the server owns its own. */
static void idle_loop(menu_state *m, long idle_quality_ms)
{
    long last_quality = now_ms();
    long last_status = now_ms();
    while (!g_stop) {
        struct timespec ts = {.tv_sec = 0, .tv_nsec = 50 * 1000000L};
        nanosleep(&ts, NULL);
        /* Presses only mark the glass stale; this thread owns the drive, so a
         * press lands within one tick instead of waiting behind a 4G refresh. */
        if (menu_take_dirty(m)) {
            menu_apply(m);
        }
        if (now_ms() - last_status >= 15000) {
            if (menu_refresh_status(m)) {
                menu_apply(m);
            }
            last_status = now_ms();
        }
        if (idle_quality_ms > 0 && menu_quality_due(m) &&
            menu_idle_ms(m) >= idle_quality_ms &&
            now_ms() - last_quality >= idle_quality_ms) {
            if (menu_quality(m) == 0) {
                fprintf(stderr, "idle quality refresh done\n");
            }
            last_quality = now_ms();
        }
    }
}

int main(int argc, char **argv)
{
    menu_config cfg;
    menu_config_default(&cfg);
    menu_config_parse(&cfg, argc, argv);
    menu_config_resolve(&cfg);

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    menu_state *m = menu_open(cfg.labels, cfg.count, 0);
    if (m == NULL) {
        fprintf(stderr, "menu_open failed (panel busy?)\n");
        return 1;
    }
    menu_set_apps(m, cfg.scripts, cfg.apps_dir, cfg.cmd_prefix, cfg.python,
                  cfg.launch_timeout_ms);
    fprintf(stderr, "menu daemon: %zu items, port %d, idle quality %ld ms\n", cfg.count,
            cfg.port, cfg.idle_quality_ms);
    /* Probe the vitals before the first paint, not on the first 15 s tick: the header
     * shows the device's address, and a page that says DISTILLER for the first
     * quarter-minute tells a phone user nothing about where to point their browser.
     * Measured on the glass: the address only appeared after the first refresh, which
     * is exactly this call moving earlier. */
    (void)menu_refresh_status(m);
    if (menu_apply(m) != 0) {
        fprintf(stderr, "first paint failed\n");
    }
    if (cfg.buttons_dev != NULL) {
        if (menu_buttons_start(cfg.buttons_dev, 9600, menu_routes_on_key, m) == 0) {
            fprintf(stderr, "buttons: %s @9600\n", cfg.buttons_dev);
        } else {
            fprintf(stderr, "buttons: %s unavailable (v1 menu still owns it?)\n",
                    cfg.buttons_dev);
        }
    }

    /* One worker owns the launch hand-over. Both the dashboard's /app/N and the
     * SAM select key submit to it and answer immediately, so a 12-second app no
     * longer holds a request open. */
    launch_task *launch = launch_task_create(m, cfg.buttons_dev);
    if (launch == NULL) {
        fprintf(stderr, "launch worker unavailable, apps cannot start\n");
    } else {
        launch_task_set_key_handler(launch, menu_routes_on_key, m);
        menu_routes_set_launch(launch);
    }

    /* The dashboard and the idle policy are both always on: an earlier version
     * made them alternatives, so a unit started with --idle-quality served
     * nothing on its port. */
    serve_args sa = {.port = cfg.port, .m = m};
    pthread_t th;
    if (pthread_create(&th, NULL, serve_thread, &sa) != 0) {
        fprintf(stderr, "cannot start the dashboard thread\n");
        menu_close(m);
        return 1;
    }
    idle_loop(m, cfg.idle_quality_ms);
    /* The server thread sits in accept(): joining it would hang shutdown until
     * systemd's SIGKILL. Detach and let process exit take it. */
    pthread_detach(th);
    menu_close(m);
    return 0;
}
