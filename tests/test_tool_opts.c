/* test_tool_opts.c — the argument parsers of the two panel tools, on the host.
 *
 * Both tools own a real panel session and so cannot be run here; their parsers
 * were split out precisely so the flags can be. The rules worth pinning:
 *
 *   - after a bare "--" everything is a label, even "-s"
 *   - no labels at all means the built-in menu (never an empty menu)
 *   - selected is clamped, because -s past the end used to index out of bounds
 *   - ".bin" means packed bytes, anything else is a PGM
 */

#include <stdio.h>
#include <string.h>

#include "dump_frame_opts.h"
#include "panel_menu_opts.h"

static int failures;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            printf("FAIL: %s\n", msg);                                         \
            failures++;                                                        \
        }                                                                      \
    } while (0)

static void test_panel_menu(void)
{
    panel_menu_opts o;
    panel_menu_opts_default(&o);
    CHECK(o.count == 8, "default menu is the eight built-in apps");
    CHECK(strcmp(o.labels[0], "WIFI_SETTING") == 0, "first default label");
    CHECK(o.bench.repeat == 1 && o.bench.dwell_ms == 700, "default repeat and dwell");
    CHECK(!o.sweep && !o.probe && !o.boot && !o.quality, "no mode by default");

    /* four labels after "--" so the -s 3 below is not clamped away */
    char *argv[] = {"panel_menu", "--sweep", "-s", "3", "-d", "250", "-r", "4",
                    "--rearm", "--quality", "--",
                    "-s", "not-a-flag", "L3", "L4", NULL};
    panel_menu_opts_parse(&o, 15, argv); /* program name + 14 args */
    CHECK(o.sweep && o.quality, "flags set");
    CHECK(o.bench.sel == 3, "-s honoured");
    CHECK(o.bench.dwell_ms == 250, "-d honoured");
    CHECK(o.bench.repeat == 4, "-r honoured");
    CHECK(o.bench.rearm == 1, "--rearm honoured");
    CHECK(o.count == 4, "labels after -- are taken as labels");
    CHECK(strcmp(o.labels[0], "-s") == 0, "a flag after -- is a label");
    CHECK(strcmp(o.labels[1], "not-a-flag") == 0, "second label after --");

    char *past[] = {"panel_menu", "-s", "99", NULL};
    panel_menu_opts_default(&o);
    panel_menu_opts_parse(&o, 3, past);
    CHECK(o.bench.sel == o.count - 1, "-s past the end is clamped");
}

static void test_dump_frame(void)
{
    dump_frame_opts d;
    dump_frame_opts_default(&d);
    CHECK(d.width == 240 && d.height == 416, "default surface is the panel");
    CHECK(d.count == 5, "default sample menu");
    CHECK(strcmp(d.out_path, "frame.pgm") == 0, "default output");

    char *argv[] = {"dump_frame", "-w", "120", "-h", "200", "-s", "1",
                    "-o", "x.bin", "A", "B", NULL};
    dump_frame_opts_parse(&d, 11, argv); /* program name + 10 args */
    CHECK(d.width == 120 && d.height == 200, "surface flags honoured");
    CHECK(d.selected == 1, "-s honoured");
    CHECK(strcmp(d.out_path, "x.bin") == 0, "-o honoured");
    CHECK(d.count == 2 && strcmp(d.labels[1], "B") == 0, "labels replace the sample");

    char *past[] = {"dump_frame", "-s", "42", NULL};
    dump_frame_opts_default(&d);
    dump_frame_opts_parse(&d, 3, past);
    CHECK(d.selected == d.count - 1, "selected clamped to the label count");
}

int main(void)
{
    test_panel_menu();
    test_dump_frame();
    if (failures == 0) {
        printf("test_tool_opts: ALL PASS\n");
        return 0;
    }
    printf("test_tool_opts: %d FAILURES\n", failures);
    return 1;
}
