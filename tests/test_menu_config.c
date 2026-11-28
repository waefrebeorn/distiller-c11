/* test_menu_config.c — registry/labels to menu rows, on the host.
 *
 * This is the mapping that has actually failed on the device: web-only apps
 * showed up as rows the panel could not launch, and the order has to match the
 * web UI or a press selects something else. It needs no panel, no thread and no
 * socket, so it belongs here rather than in a camera test.
 *
 * The fixture is a byte copy of the device's own
 * /home/distiller/cohesive-update/apps.json (10 apps, 2 of them web-only).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "menu_config.h"

static int failures;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            printf("FAIL: %s\n", msg);                                         \
            failures++;                                                        \
        }                                                                      \
    } while (0)

static void write_text(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        printf("FAIL: cannot write %s\n", path);
        failures++;
        return;
    }
    fputs(text, f);
    fclose(f);
}

static void test_defaults(void)
{
    menu_config c;
    menu_config_default(&c);
    CHECK(c.port == 8001, "default port");
    CHECK(c.idle_quality_ms == 8000, "default idle quality");
    CHECK(c.count == 8, "default label count");
    CHECK(c.scripts[0] == NULL, "default rows have no local script");

    const size_t before = c.count;
    CHECK(menu_config_resolve(&c) == before, "resolve keeps the built-in list");
}

static void test_csv(void)
{
    menu_config c;
    menu_config_default(&c);
    char csv[] = "ALPHA,BETA,GAMMA";
    char *argv[] = {"menu_daemon", "--labels", csv, "--port", "9001", "--no-quality", NULL};
    CHECK(menu_config_parse(&c, 6, argv) == 0, "csv argv parses");
    CHECK(c.port == 9001, "--port honoured");
    CHECK(c.idle_quality_ms == 0, "--no-quality honoured");
    CHECK(menu_config_resolve(&c) == 3, "--labels gives three rows");
    CHECK(strcmp(c.labels[0], "ALPHA") == 0 && strcmp(c.labels[2], "GAMMA") == 0,
          "--labels order preserved");
    CHECK(c.scripts[0] == NULL, "--labels rows have no script");
}

static void test_launch_args(void)
{
    menu_config c;
    menu_config_default(&c);
    char *argv[] = {"menu_daemon", "--apps-dir", "/tmp/apps", "--cmd-prefix", "",
                    "--python", "/tmp/py", "--launch-timeout", "60", NULL};
    CHECK(menu_config_parse(&c, 9, argv) == 0, "launch argv parses");
    CHECK(strcmp(c.apps_dir, "/tmp/apps") == 0, "--apps-dir honoured");
    CHECK(strcmp(c.cmd_prefix, "") == 0, "--cmd-prefix honoured (empty = bare path)");
    CHECK(strcmp(c.python, "/tmp/py") == 0, "--python honoured");
    CHECK(c.launch_timeout_ms == 60000, "--launch-timeout is seconds");
}

/* The device's real registry: 10 apps, only the 8 with a local script become
 * rows, in file order, with the script text carried through. */
static void test_real_registry(void)
{
    menu_config c;
    menu_config_default(&c);
    char *argv[] = {"menu_daemon", "--registry", "tests/fixtures/apps_real.json", NULL};
    CHECK(menu_config_parse(&c, 3, argv) == 0, "registry argv parses");
    const size_t n = menu_config_resolve(&c);
    CHECK(n == 8, "real registry gives 8 local rows");
    if (n != 8) {
        return;
    }
    CHECK(strcmp(c.labels[0], "WIFI_SETTING") == 0, "first row is WIFI_SETTING");
    CHECK(strcmp(c.scripts[0], "app_wifi_setting.py") == 0,
          "first row carries its local script");
    CHECK(strcmp(c.labels[7], "TRANSCRIPTION") == 0, "last row is TRANSCRIPTION");

    /* webui and device-apps are web-only and must never appear. */
    int leaked = 0;
    for (size_t i = 0; i < n; i++) {
        if (c.scripts[i] == NULL || c.scripts[i][0] == 0) {
            leaked++;
        }
        if (strcmp(c.labels[i], "WEBUI") == 0 || strcmp(c.labels[i], "DEVICE-APPS") == 0) {
            leaked++;
        }
    }
    CHECK(leaked == 0, "web-only apps are excluded from the panel menu");
}

/* More apps than the panel can show: the cap must hold, without overflow. */
static void test_cap(void)
{
    char json[4096];
    size_t used = (size_t)snprintf(json, sizeof(json), "{\"schema\":\"x\",\"apps\":[");
    for (int i = 0; i < 40; i++) {
        used += (size_t)snprintf(json + used, sizeof(json) - used,
                                 "%s{\"id\":\"a%d\",\"name\":\"APP_%d\",\"local\":\"a%d.py\"}",
                                 (i == 0) ? "" : ",", i, i, i);
    }
    snprintf(json + used, sizeof(json) - used, "]}");
    write_text("menu_cap_test.json", json);

    menu_config c;
    menu_config_default(&c);
    char *argv[] = {"menu_daemon", "--registry", "menu_cap_test.json", NULL};
    CHECK(menu_config_parse(&c, 3, argv) == 0, "cap argv parses");
    CHECK(menu_config_resolve(&c) == MENU_CONFIG_MAX_ITEMS,
          "the row cap holds at MENU_CONFIG_MAX_ITEMS");
    CHECK(strcmp(c.labels[MENU_CONFIG_MAX_ITEMS - 1], "APP_15") == 0,
          "cap keeps file order, not the last entries");
    (void)unlink("menu_cap_test.json");
}

/* An unreadable registry must fall back, not produce an empty menu. */
static void test_missing_registry(void)
{
    menu_config c;
    menu_config_default(&c);
    char *argv[] = {"menu_daemon", "--registry", "no_such_registry.json", NULL};
    CHECK(menu_config_parse(&c, 3, argv) == 0, "missing registry argv parses");
    CHECK(menu_config_resolve(&c) == 8, "missing registry falls back to built-in labels");
}

int main(void)
{
    test_defaults();
    test_csv();
    test_launch_args();
    test_real_registry();
    test_cap();
    test_missing_registry();
    if (failures == 0) {
        printf("test_menu_config: ALL PASS\n");
        return 0;
    }
    printf("test_menu_config: %d FAILURES\n", failures);
    return 1;
}
