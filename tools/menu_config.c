/* menu_config.c — argv and apps.json to a list of menu rows.
 *
 * Kept free of panel, thread and socket symbols on purpose: the registry
 * mapping is the part that has actually broken (web-only apps appearing as
 * unlaunchable rows), so it is the part that must be testable on the host.
 */

#include "menu_config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/registry/registry.h"

static const char *DEFAULT_ITEMS[] = {
    "WIFI_SETTING", "TINY_DIFFUSION", "EBOOK_HID", "CAMERA_PRINT",
    "GALLERY",      "GAME_ENGINE",    "SOUL",      "TRANSCRIPTION",
};

void menu_config_default(menu_config *c)
{
    if (c == NULL) {
        return;
    }
    memset(c, 0, sizeof(*c));
    c->port = 8001;
    c->idle_quality_ms = 8000;
    c->buttons_dev = NULL;
    c->apps_dir = "/home/distiller/DistillerSDK";
    c->cmd_prefix = "examples/";
    c->python = "/home/distiller/DistillerSDK/venv/bin/python";
    c->launch_timeout_ms = 300000; /* v1 LAUNCH_TIMEOUT = 300 s */
    const size_t n = sizeof(DEFAULT_ITEMS) / sizeof(DEFAULT_ITEMS[0]);
    c->count = n;
    for (size_t i = 0; i < n; i++) {
        c->labels[i] = DEFAULT_ITEMS[i];
        c->scripts[i] = NULL;
    }
}

int menu_config_parse(menu_config *c, int argc, char **argv)
{
    if (c == NULL || argv == NULL) {
        return -1;
    }
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        const int has_next = (i + 1 < argc);
        if (strcmp(a, "--port") == 0 && has_next) {
            c->port = atoi(argv[++i]);
        } else if (strcmp(a, "--idle-quality") == 0 && has_next) {
            c->idle_quality_ms = atol(argv[++i]);
        } else if (strcmp(a, "--labels") == 0 && has_next) {
            c->labels_csv = argv[++i];
        } else if (strcmp(a, "--registry") == 0 && has_next) {
            c->registry_path = argv[++i];
        } else if (strcmp(a, "--apps-dir") == 0 && has_next) {
            c->apps_dir = argv[++i];
        } else if (strcmp(a, "--cmd-prefix") == 0 && has_next) {
            c->cmd_prefix = argv[++i];
        } else if (strcmp(a, "--python") == 0 && has_next) {
            c->python = argv[++i];
        } else if (strcmp(a, "--launch-timeout") == 0 && has_next) {
            c->launch_timeout_ms = atoi(argv[++i]) * 1000;
        } else if (strcmp(a, "--buttons") == 0 && has_next) {
            c->buttons_dev = argv[++i];
        } else if (strcmp(a, "--no-quality") == 0) {
            c->idle_quality_ms = 0;
        }
    }
    return 0;
}

/* Registry rows: keep the local ones in file order, capped at MAX_ITEMS. */
static size_t from_registry(menu_config *c)
{
    registry *reg = registry_load_file(c->registry_path);
    if (reg == NULL) {
        fprintf(stderr, "registry: %s unreadable, using built-in labels\n",
                c->registry_path);
        return 0;
    }
    size_t kept = 0;
    for (size_t i = 0; i < registry_count(reg) && kept < MENU_CONFIG_MAX_ITEMS; i++) {
        const registry_app *a = registry_get(reg, i);
        if (a->local[0] == 0) {
            continue; /* web-only app: nothing for this panel to launch */
        }
        snprintf(c->labelbuf[kept], sizeof(c->labelbuf[kept]), "%s", a->name);
        c->labels[kept] = c->labelbuf[kept];
        snprintf(c->scriptbuf[kept], sizeof(c->scriptbuf[kept]), "%s", a->local);
        c->scripts[kept] = c->scriptbuf[kept];
        kept++;
    }
    registry_free(reg);
    if (kept == 0) {
        fprintf(stderr, "registry: no local apps, using built-in labels\n");
    }
    return kept;
}

/* --labels a,b,c: split in place, no copies. */
static size_t from_csv(menu_config *c)
{
    size_t n = 0;
    char *save = NULL;
    for (char *tok = strtok_r(c->labels_csv, ",", &save);
         tok != NULL && n < MENU_CONFIG_MAX_ITEMS;
         tok = strtok_r(NULL, ",", &save)) {
        c->labels[n] = tok;
        c->scripts[n] = NULL;
        n++;
    }
    c->labels_csv = NULL;
    return n;
}

size_t menu_config_resolve(menu_config *c)
{
    if (c == NULL) {
        return 0;
    }
    size_t n = 0;
    if (c->registry_path != NULL) {
        n = from_registry(c);
    } else if (c->labels_csv != NULL) {
        n = from_csv(c);
    }
    if (n > 0) {
        c->count = n;
    }
    if (c->count == 0) {
        menu_config_default(c);
    }
    return c->count;
}
