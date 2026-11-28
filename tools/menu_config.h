#ifndef MENU_CONFIG_H
#define MENU_CONFIG_H

/* menu_config.h — what the daemon was asked to show, decided before any panel
 * or socket exists.
 *
 * The menu is either the shared apps.json (only apps with a local script, i.e.
 * the ones this panel can actually launch) or a --labels list. That choice used
 * to live inline in main() next to the panel setup, which meant the one piece
 * with real logic — registry to menu rows — could not be tested without a
 * device. It lives here now: no panel, no threads, no sockets.
 *
 * Strings point either into argv or into this struct's own buffers, so a
 * menu_config is self-contained and stays valid as long as it does.
 */

#include <stddef.h>

#define MENU_CONFIG_MAX_ITEMS 16

typedef struct {
    int port;
    long idle_quality_ms;
    const char *buttons_dev; /* NULL = no SAM listener */

    /* launch contract, mirrors v1's Popen([venv_python, app_path]) */
    const char *apps_dir;
    const char *cmd_prefix;
    const char *python;
    int launch_timeout_ms;

    /* where the rows come from */
    const char *registry_path; /* --registry */
    char *labels_csv;          /* --labels, split in place */

    size_t count;
    const char *labels[MENU_CONFIG_MAX_ITEMS];
    const char *scripts[MENU_CONFIG_MAX_ITEMS]; /* NULL = no local script */
    char labelbuf[MENU_CONFIG_MAX_ITEMS][96];
    char scriptbuf[MENU_CONFIG_MAX_ITEMS][128];
} menu_config;

void menu_config_default(menu_config *c);

/* 0 on success; unknown options are ignored so a unit file can carry flags for
 * a newer build without failing to start. */
int menu_config_parse(menu_config *c, int argc, char **argv);

/* Fill labels/scripts from the registry when one was given, else from
 * --labels, else from the built-in list. Always leaves count >= 1. */
size_t menu_config_resolve(menu_config *c);

#endif /* MENU_CONFIG_H */
