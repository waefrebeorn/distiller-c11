/* test_menu_launch_cmd.c — the registry-to-command rules, tested without launching.
 *
 * These rules used to be unreachable except by starting a real app on the device,
 * so a wrong prefix was found by watching a 12-second launch fail. They are pure
 * string policy: assert them directly.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <string.h>

#include "menu_launch_cmd.h"

#include "test_harness.h"

/* This suite's only bespoke assertion: build a command line and compare it, with
 * the call site reporting itself on failure. */
#define CHECK_CMD(script, prefix, python, want)                                \
    do {                                                                       \
        char out_[512] = "";                                                   \
        const int rc_ = menu_launch_cmd_build(out_, sizeof(out_), script,       \
                                             prefix, python);                  \
        if (rc_ != 0 || strcmp(out_, want) != 0) {                             \
            printf("FAIL %s:%d: %s -> '%s' (want '%s', rc=%d)\n", __FILE__,     \
                   __LINE__, script, out_, want, rc_);                         \
            failures++;                                                        \
        }                                                                      \
    } while (0)

int main(void)
{
    /* a bare name gets "./" so sh does not have to search PATH for it */
    CHECK_CMD("app_gallery.py", NULL, NULL, "./app_gallery.py");
    CHECK_CMD("app_gallery.py", "", NULL, "./app_gallery.py");

    /* a configured prefix replaces "./" (that is how the SDK's examples dir is
     * reached) */
    CHECK_CMD("app_gallery.py", "examples/", NULL, "examples/app_gallery.py");

    /* a path is already a path: the prefix must not be glued in front */
    CHECK_CMD("/opt/x/app.py", "examples/", NULL, "/opt/x/app.py");
    CHECK_CMD("./run.sh", "examples/", NULL, "./run.sh");

    /* python is used for .py only, and only when configured */
    CHECK_CMD("app_gallery.py", "", "/venv/bin/python", "/venv/bin/python ./app_gallery.py");
    CHECK_CMD("app_gallery.py", "examples/", "/venv/bin/python",
              "/venv/bin/python examples/app_gallery.py");
    CHECK_CMD("run.sh", "examples/", "/venv/bin/python", "examples/run.sh");
    CHECK_CMD("app_gallery.py", "examples/", "", "examples/app_gallery.py");

    /* refusals */
    {
        char out[8] = "";
        if (menu_launch_cmd_build(out, sizeof(out), "app_gallery.py", NULL, NULL) == 0) {
            printf("FAIL: a short buffer must fail, not truncate\n");
            failures++;
        }
        if (menu_launch_cmd_build(out, sizeof(out), NULL, NULL, NULL) == 0) {
            printf("FAIL: null script must fail\n");
            failures++;
        }
        if (menu_launch_cmd_build(out, sizeof(out), "", NULL, NULL) == 0) {
            printf("FAIL: empty script must fail\n");
            failures++;
        }
        if (menu_launch_cmd_build(NULL, 32, "a.py", NULL, NULL) == 0) {
            printf("FAIL: null out must fail\n");
            failures++;
        }
    }

    return TEST_END("test_menu_launch_cmd");
}
