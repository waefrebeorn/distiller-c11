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

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "menu_buttons.h"
#include "menu_http.h"
#include "menu_state.h"
#include "ui/registry/registry.h"

#define MAX_ITEMS 16

static const char *DEFAULT_ITEMS[] = {
    "WIFI_SETTING", "TINY_DIFFUSION", "EBOOK_HID", "CAMERA_PRINT",
    "GALLERY",      "GAME_ENGINE",    "SOUL",      "TRANSCRIPTION",
};

static volatile sig_atomic_t g_stop;
static const char *g_buttons_dev;   /* NULL when buttons are off */
static int g_buttons_on;

static void on_signal(int sig)
{
    (void)sig;
    g_stop = 1;
}

static long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static void on_key(void *ud, int key); /* hardware buttons, defined below */

/* Buttons the panel understands. Anything else is rejected by the server. */
static int handle(void *ud, menu_req *r)
{
    menu_state *m = (menu_state *)ud;
    if (r->btn == NULL) { /* status */
        const int n = snprintf(r->out, r->cap,
                               "{\"count\":%zu,\"selected\":%zu,\"labels\":[",
                               menu_count(m), menu_selected(m));
        int off = n;
        for (size_t i = 0; i < menu_count(m) && off < (int)r->cap - 8; i++) {
            off += snprintf(r->out + off, r->cap - (size_t)off, "%s\"%s\"",
                            i ? "," : "", menu_label(m, i));
        }
        snprintf(r->out + off, r->cap - (size_t)off, "]}");
        return 0;
    }
    int moved = 0;
    if (strcmp(r->btn, "up") == 0) {
        menu_move(m, -1);
        moved = 1;
    } else if (strcmp(r->btn, "down") == 0) {
        menu_move(m, 1);
        moved = 1;
    } else if (strcmp(r->btn, "select") == 0) {
        /* Launch whatever the registry says this row runs; the panel is handed
         * over and taken back inside menu_launch_selected. */
        if (!menu_selected_launchable(m)) {
            return -1;
        }
        /* v1 stops SAM monitoring before hand-off: the child opens the same
         * UART, and two readers split the byte stream. Restart it after. */
        if (g_buttons_on) {
            menu_buttons_stop();
        }
        const int rc = menu_launch_selected(m);
        if (g_buttons_on) {
            g_buttons_on = (menu_buttons_start(g_buttons_dev, 9600, on_key, m) == 0);
        }
        fprintf(stderr, "launch %s -> %d\n", menu_label(m, menu_selected(m)), rc);
        return rc >= 0 ? 0 : -1;
    } else if (strcmp(r->btn, "back") == 0) {
        moved = 1;
    } else {
        return -1;
    }
    if (!moved) {
        return -1;
    }
    return menu_apply(m) == 0 ? 0 : -1;
}

/* Hardware buttons share the daemon's state machine. */
static void on_key(void *ud, int key)
{
    menu_state *m = (menu_state *)ud;
    if (key == 1 || key == 2) { /* up / down */
        menu_move(m, key == 1 ? -1 : 1);
        menu_apply(m);
    } else if (key == 8) { /* shutdown: leave the panel in a clean state */
        menu_quality(m);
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
        if (menu_buttons_start(buttons_dev, 9600, on_key, m) == 0) {
            fprintf(stderr, "buttons: %s @9600\n", buttons_dev);
        } else {
            fprintf(stderr, "buttons: %s unavailable (v1 menu still owns it?)\n",
                    buttons_dev);
        }
    }

    if (idle_quality_ms > 0) {
        /* Idle policy on this thread: press the quality refresh when the screen
         * has been quiet, then keep quiet until the next action. */
        long last_quality = now_ms();
        long last_status = now_ms();
        while (!g_stop) {
            struct timespec ts = {.tv_sec = 0, .tv_nsec = 250 * 1000000L};
            nanosleep(&ts, NULL);
            /* Vitals every 15 s; a changed battery or link repaints the header
             * on the partial path (0.6 s), which is invisible in use. */
            if (now_ms() - last_status >= 15000) {
                if (menu_refresh_status(m)) {
                    menu_apply(m);
                }
                last_status = now_ms();
            }
            if (menu_quality_due(m) && menu_idle_ms(m) >= idle_quality_ms &&
                now_ms() - last_quality >= idle_quality_ms) {
                if (menu_quality(m) == 0) {
                    fprintf(stderr, "idle quality refresh done\n");
                }
                last_quality = now_ms();
            }
        }
        menu_close(m);
        return 0;
    }

    const int rc = menu_http_serve(port, handle, m); /* blocks */
    menu_close(m);
    return rc == 0 ? 0 : 1;
}
