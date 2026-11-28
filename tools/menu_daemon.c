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
 * the web UI cannot drift apart.
 */
#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "menu_buttons.h"
#include "menu_routes.h"
#include "menu_http.h"
#include "menu_state.h"
#include "tool_time.h"
#include "ui/registry/registry.h"

#define MAX_ITEMS 16

static const char *DEFAULT_ITEMS[] = {
    "WIFI_SETTING", "TINY_DIFFUSION", "EBOOK_HID", "CAMERA_PRINT",
    "GALLERY",      "GAME_ENGINE",    "SOUL",      "TRANSCRIPTION",
};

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
    long last_quality = tool_now_ms();
    long last_status = tool_now_ms();
    while (!g_stop) {
        struct timespec ts = {.tv_sec = 0, .tv_nsec = 250 * 1000000L};
        nanosleep(&ts, NULL);
        if (tool_now_ms() - last_status >= 15000) {
            if (menu_refresh_status(m)) {
                menu_apply(m);
            }
            last_status = tool_now_ms();
        }
        if (idle_quality_ms > 0 && menu_quality_due(m) &&
            menu_idle_ms(m) >= idle_quality_ms &&
            tool_now_ms() - last_quality >= idle_quality_ms) {
            if (menu_quality(m) == 0) {
                fprintf(stderr, "idle quality refresh done\n");
            }
            last_quality = tool_now_ms();
        }
    }
}

int main(int argc, char **argv)
{
    int port = 8001;
    const char *buttons_dev = NULL;
    long idle_quality_ms = 8000;
    const char *labels[MAX_ITEMS];
    static char labelbuf[MAX_ITEMS][96];
    const char *registry_path = NULL;
    const char *apps_dir = "/home/distiller/DistillerSDK";
    const char *cmd_prefix = "examples/";
    const char *python = "/home/distiller/DistillerSDK/venv/bin/python";
    int launch_timeout_ms = 300000; /* v1 LAUNCH_TIMEOUT = 300 s */
    const char *scripts[MAX_ITEMS];
    static char scriptbuf[MAX_ITEMS][128];
    size_t count = sizeof(DEFAULT_ITEMS) / sizeof(DEFAULT_ITEMS[0]);
    for (size_t i = 0; i < count; i++) {
        labels[i] = DEFAULT_ITEMS[i];
    }
    char *split = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            port = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--idle-quality") == 0 && i + 1 < argc) {
            idle_quality_ms = atol(argv[++i]);
        } else if (strcmp(argv[i], "--labels") == 0 && i + 1 < argc) {
            split = argv[++i];
        } else if (strcmp(argv[i], "--registry") == 0 && i + 1 < argc) {
            registry_path = argv[++i];
        } else if (strcmp(argv[i], "--apps-dir") == 0 && i + 1 < argc) {
            apps_dir = argv[++i];
        } else if (strcmp(argv[i], "--cmd-prefix") == 0 && i + 1 < argc) {
            cmd_prefix = argv[++i];
        } else if (strcmp(argv[i], "--python") == 0 && i + 1 < argc) {
            python = argv[++i];
        } else if (strcmp(argv[i], "--launch-timeout") == 0 && i + 1 < argc) {
            launch_timeout_ms = atoi(argv[++i]) * 1000;
        } else if (strcmp(argv[i], "--buttons") == 0 && i + 1 < argc) {
            buttons_dev = argv[++i];
        } else if (strcmp(argv[i], "--no-quality") == 0) {
            idle_quality_ms = 0;
        }
    }
    if (registry_path != NULL) {
        registry *reg = registry_load_file(registry_path);
        if (reg == NULL) {
            fprintf(stderr, "registry: %s unreadable, using built-in labels\n",
                    registry_path);
        } else {
            size_t kept = 0;
            for (size_t i = 0; i < registry_count(reg) && kept < MAX_ITEMS; i++) {
                const registry_app *a = registry_get(reg, i);
                if (a->local[0] == 0) {
                    continue; /* web-only app: nothing for this panel to launch */
                }
                snprintf(labelbuf[kept], sizeof(labelbuf[kept]), "%s", a->name);
                labels[kept] = labelbuf[kept];
                snprintf(scriptbuf[kept], sizeof(scriptbuf[kept]), "%s", a->local);
                scripts[kept] = scriptbuf[kept];
                kept++;
            }
            registry_free(reg);
            if (kept > 0) {
                count = kept;
            } else {
                fprintf(stderr, "registry: no local apps, using built-in labels\n");
            }
        }
    } else if (split != NULL) { /* comma separated */
        count = 0;
        char *save = NULL;
        for (char *tok = strtok_r(split, ",", &save);
             tok != NULL && count < MAX_ITEMS;
             tok = strtok_r(NULL, ",", &save)) {
            labels[count++] = tok;
        }
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    menu_state *m = menu_open(labels, count, 0);
    if (m == NULL) {
        fprintf(stderr, "menu_open failed (panel busy?)\n");
        return 1;
    }
    menu_set_apps(m, scripts, apps_dir, cmd_prefix, python, launch_timeout_ms);
    fprintf(stderr, "menu daemon: %zu items, port %d, idle quality %ld ms\n", count,
            port, idle_quality_ms);
    if (menu_apply(m) != 0) {
        fprintf(stderr, "first paint failed\n");
    }
    if (buttons_dev != NULL) {
        if (menu_buttons_start(buttons_dev, 9600, menu_routes_on_key, m) == 0) {
            fprintf(stderr, "buttons: %s @9600\n", buttons_dev);
        } else {
            fprintf(stderr, "buttons: %s unavailable (v1 menu still owns it?)\n",
                    buttons_dev);
        }
    }

    /* The dashboard and the idle policy are both always on: an earlier version
     * made them alternatives, so a unit started with --idle-quality served
     * nothing on its port. */
    serve_args sa = {.port = port, .m = m};
    pthread_t th;
    if (pthread_create(&th, NULL, serve_thread, &sa) != 0) {
        fprintf(stderr, "cannot start the dashboard thread\n");
        menu_close(m);
        return 1;
    }
    idle_loop(m, idle_quality_ms);
    /* The server thread sits in accept(): joining it would hang shutdown until
     * systemd's SIGKILL. Detach and let process exit take it. */
    pthread_detach(th);
    menu_close(m);
    return 0;
}
